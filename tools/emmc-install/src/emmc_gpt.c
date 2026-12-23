/* Z4OS eMMC installer — GPT/MBR validation and retargeting. */
#include "emmc_gpt.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define BLK 512

typedef struct {
    const char *name;
    uint64_t start;
    uint64_t sectors;
} ExpectedPart;

/* Z4OS standard layout (see system/docs/flashing.md + system/build/env.sh). */
static const ExpectedPart kExpected[4] = {
    { "boot",   24576ULL,   262144ULL },
    { "system", 286720ULL,  2359296ULL },
    { "apps",   2646016ULL, 3670016ULL },
    { "data",   6316032ULL, 1417183ULL },
};

static void set_err(char *err, size_t errsz, const char *fmt, ...)
{
    if (!err || errsz == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, errsz, fmt, ap);
    va_end(ap);
}

static uint32_t crc_table[256];
static int crc_ready;

static void crc_init(void)
{
    if (crc_ready) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        crc_table[i] = c;
    }
    crc_ready = 1;
}

static uint32_t crc32_ieee(const void *data, size_t len)
{
    crc_init();
    const uint8_t *p = (const uint8_t *)data;
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) c = crc_table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static int pread_full(int fd, void *buf, size_t len, uint64_t off)
{
    uint8_t *p = (uint8_t *)buf;
    while (len) {
        ssize_t n = pread(fd, p, len, (off_t)off);
        if (n < 0) { if (errno == EINTR) continue; return -1; }
        if (n == 0) { errno = EIO; return -1; }
        p += (size_t)n; off += (uint64_t)n; len -= (size_t)n;
    }
    return 0;
}

static int pwrite_full(int fd, const void *buf, size_t len, uint64_t off)
{
    const uint8_t *p = (const uint8_t *)buf;
    while (len) {
        ssize_t n = pwrite(fd, p, len, (off_t)off);
        if (n < 0) { if (errno == EINTR) continue; return -1; }
        if (n == 0) { errno = EIO; return -1; }
        p += (size_t)n; off += (uint64_t)n; len -= (size_t)n;
    }
    return 0;
}

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t rd64(const uint8_t *p)
{
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}
static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void wr64(uint8_t *p, uint64_t v) { wr32(p, (uint32_t)v); wr32(p + 4, (uint32_t)(v >> 32)); }

typedef struct {
    uint64_t backup_lba;
    uint64_t first_usable;
    uint64_t last_usable;
    uint64_t entries_lba;
    uint32_t entries_count;
    uint32_t entry_size;
    uint32_t entries_crc;
    uint8_t disk_guid[16];
} ParsedHeader;

static uint32_t header_crc(const uint8_t *block)
{
    uint8_t tmp[92];
    memcpy(tmp, block, 92);
    memset(tmp + 16, 0, 4);
    return crc32_ieee(tmp, 92);
}

static int parse_header(const uint8_t *block, uint64_t expected_lba, ParsedHeader *h,
                        char *err, size_t errsz, const char *what)
{
    if (memcmp(block, "EFI PART", 8) != 0) { set_err(err, errsz, "%s: GPT 签名缺失", what); return -1; }
    uint32_t rev = rd32(block + 8), hsz = rd32(block + 12), hcrc = rd32(block + 16), res = rd32(block + 20);
    uint64_t cur = rd64(block + 24), bak = rd64(block + 32);
    uint64_t first = rd64(block + 40), last = rd64(block + 48);
    uint64_t entlba = rd64(block + 72);
    uint32_t cnt = rd32(block + 80), esz = rd32(block + 84), ecrc = rd32(block + 88);
    if (rev != 0x10000u || hsz != 92 || res != 0) { set_err(err, errsz, "%s: GPT 头字段不支持", what); return -1; }
    if (cur != expected_lba) { set_err(err, errsz, "%s: GPT current LBA 不对 (%llu != %llu)", what,
                                       (unsigned long long)cur, (unsigned long long)expected_lba); return -1; }
    if (header_crc(block) != hcrc) { set_err(err, errsz, "%s: GPT 头 CRC 不匹配", what); return -1; }
    if (cnt < 4 || cnt > 128 || esz != 128) { set_err(err, errsz, "%s: GPT 表几何异常", what); return -1; }
    if (entlba < 2 || cnt * esz > GPT_MAX_ENTRIES_BYTES) { set_err(err, errsz, "%s: GPT 表位置/长度异常", what); return -1; }
    h->backup_lba = bak; h->first_usable = first; h->last_usable = last;
    h->entries_lba = entlba; h->entries_count = cnt; h->entry_size = esz; h->entries_crc = ecrc;
    memcpy(h->disk_guid, block + 56, 16);
    return 0;
}

static int name_equals(const uint8_t *name128, const char *expected)
{
    size_t n = strlen(expected);
    for (size_t i = 0; i < 72; i += 2) {
        uint16_t c = rd16(name128 + i);
        uint16_t e = (i / 2 < n) ? (uint8_t)expected[i / 2] : 0;
        if (c != e) return 0;
    }
    return 1;
}

/* Parse entries; require the 4 expected Z4OS partitions (name/start/size).
 * 2026-12-24：放宽为允许“标准 4 系统分区 + 系统布局区之外的附加分区”——例如 AIS 扩展 TF 卡
 * 在 7,733,248 之后新增的 p5 Z4OS-ROM（GPT 备份/最后可用 LBA 已挪到盘尾）。附加分区在这里
 * 只跳过不校验；克隆到 eMMC 前由 filter_system_entries() 清零（eMMC 只放 4 系统分区）。
 * 布局区（< Z4OS_LAYOUT_SECTORS）内出现未知/重叠分区仍然拒绝。 */
static int parse_entries(const uint8_t *entries, uint32_t cnt, uint32_t esz,
                         char *err, size_t errsz)
{
    int seen[4] = { 0, 0, 0, 0 };
    int used = 0;
    for (uint32_t i = 0; i < cnt; i++) {
        const uint8_t *e = entries + (size_t)i * esz;
        int empty = 1;
        for (int k = 0; k < 16; k++) if (e[k]) { empty = 0; break; }
        if (empty) continue;
        uint64_t first = rd64(e + 32), last = rd64(e + 40);
        if (last < first) { set_err(err, errsz, "GPT 分区 %u 起止非法", i + 1); return -1; }
        int match = -1;
        for (int k = 0; k < 4; k++) {
            if (name_equals(e + 56, kExpected[k].name)) {
                match = k;
                if (seen[k]) { set_err(err, errsz, "GPT 分区名重复: %s", kExpected[k].name); return -1; }
                break;
            }
        }
        if (match < 0) {
            if (first >= Z4OS_LAYOUT_SECTORS) continue;   /* 布局区外附加分区（如 AIS 扩展卡 p5 ROM）：允许，稍后过滤 */
            set_err(err, errsz, "GPT 出现未知分区（第 %u 项，位于 Z4OS 系统布局区内），不是 Z4OS 标准布局", i + 1);
            return -1;
        }
        used++;
        seen[match] = 1;
        uint64_t sectors = last - first + 1;
        if (first != kExpected[match].start || sectors != kExpected[match].sectors) {
            set_err(err, errsz, "GPT 分区 %s 起止/大小与 Z4OS 标准不符（start=%llu sectors=%llu）",
                    kExpected[match].name, (unsigned long long)first, (unsigned long long)sectors);
            return -1;
        }
    }
    if (used != 4 || !seen[0] || !seen[1] || !seen[2] || !seen[3]) {
        set_err(err, errsz, "GPT 应包含 boot/system/apps/data 四个系统分区（实际 %d 个）", used);
        return -1;
    }
    return 0;
}

/* 只保留 boot/system/apps/data 四个系统分区；把布局区外的附加分区条目清零并重算 entries CRC。
 * 目标 eMMC 只克隆标准 3.77GiB 布局，不能把 p5 ROM 的 LBA 带进更小的 eMMC GPT。 */
static void filter_system_entries(uint8_t *entries, uint32_t cnt, uint32_t esz, uint32_t *new_crc)
{
    for (uint32_t i = 0; i < cnt; i++) {
        uint8_t *e = entries + (size_t)i * esz;
        int empty = 1;
        for (int k = 0; k < 16; k++) if (e[k]) { empty = 0; break; }
        if (empty) continue;
        int match = -1;
        for (int k = 0; k < 4; k++)
            if (name_equals(e + 56, kExpected[k].name)) { match = k; break; }
        if (match < 0) memset(e, 0, esz);
    }
    if (new_crc) *new_crc = crc32_ieee(entries, (size_t)cnt * esz);
}

int gpt_check_source_fd(int fd, uint64_t source_sectors, uint64_t target_sectors,
                        GptInfo *info, char *err, size_t errsz)
{
    /* Target may be larger or smaller than the source TF card; it only has to
     * hold the fixed Z4OS layout (through data partition end + backup GPT). */
    if (source_sectors < Z4OS_LAYOUT_SECTORS || target_sectors < Z4OS_LAYOUT_SECTORS) {
        set_err(err, errsz, "磁盘尺寸不足（源 %llu / 目标 %llu 扇区；Z4OS 布局至少需要 %llu 扇区）",
                (unsigned long long)source_sectors, (unsigned long long)target_sectors,
                (unsigned long long)Z4OS_LAYOUT_SECTORS);
        return -1;
    }
    if (target_sectors > 0x100000000ULL) {
        set_err(err, errsz, "目标 eMMC 容量过大（%llu 扇区），超出支持范围", (unsigned long long)target_sectors);
        return -1;
    }
    uint8_t mbr[512], hdr[512], bhdr[512];
    if (pread_full(fd, mbr, 512, 0) != 0) { set_err(err, errsz, "读源 MBR 失败: %s", strerror(errno)); return -1; }
    if (mbr[510] != 0x55 || mbr[511] != 0xAA) { set_err(err, errsz, "源 MBR 签名缺失"); return -1; }
    if (mbr[446 + 4] != 0xEE) { set_err(err, errsz, "源 MBR 不是保护性 MBR (0xEE)"); return -1; }

    if (pread_full(fd, hdr, 512, 512) != 0) { set_err(err, errsz, "读源主 GPT 失败: %s", strerror(errno)); return -1; }
    ParsedHeader h;
    if (parse_header(hdr, 1, &h, err, errsz, "源主 GPT") != 0) return -1;
    if (h.entries_lba != 2) { set_err(err, errsz, "源主 GPT entries 不在 LBA 2"); return -1; }
    if (h.first_usable != 34) { set_err(err, errsz, "源 GPT first_usable != 34"); return -1; }
    if (h.last_usable != source_sectors - 34) {
        set_err(err, errsz, "源 GPT last_usable 与 TF 尺寸不符 (%llu != %llu)", (unsigned long long)h.last_usable,
                (unsigned long long)(source_sectors - 34)); return -1;
    }
    if (h.backup_lba != source_sectors - 1) { set_err(err, errsz, "源主 GPT 未指向磁盘末尾备份 GPT"); return -1; }
    size_t elen = (size_t)h.entries_count * h.entry_size;
    if (pread_full(fd, info->entries, elen, (uint64_t)h.entries_lba * BLK) != 0) {
        set_err(err, errsz, "读源 GPT 分区表失败: %s", strerror(errno)); return -1;
    }
    if (crc32_ieee(info->entries, elen) != h.entries_crc) { set_err(err, errsz, "源主 GPT 分区表 CRC 不匹配"); return -1; }
    if (parse_entries(info->entries, h.entries_count, h.entry_size, err, errsz) != 0) return -1;

    uint32_t ent_sectors = (uint32_t)((elen + BLK - 1) / BLK);
    uint64_t backup_ent_lba = (source_sectors - 1) - ent_sectors;
    if (h.backup_lba != source_sectors - 1) return -1;
    if (pread_full(fd, bhdr, 512, h.backup_lba * BLK) != 0) { set_err(err, errsz, "读源备份 GPT 失败: %s", strerror(errno)); return -1; }
    ParsedHeader b;
    if (parse_header(bhdr, source_sectors - 1, &b, err, errsz, "源备份 GPT") != 0) return -1;
    if (b.backup_lba != 1) { set_err(err, errsz, "源备份 GPT 未指向主 GPT"); return -1; }
    if (b.entries_lba != backup_ent_lba) { set_err(err, errsz, "源备份 GPT entries LBA 异常"); return -1; }
    if (b.entries_crc != h.entries_crc || b.entries_count != h.entries_count || b.entry_size != h.entry_size ||
        memcmp(b.disk_guid, h.disk_guid, 16) != 0) {
        set_err(err, errsz, "源主/备份 GPT 不一致"); return -1;
    }
    uint8_t *bents = (uint8_t *)malloc(elen);
    if (!bents) { set_err(err, errsz, "内存不足"); return -1; }
    int rc = -1;
    if (pread_full(fd, bents, elen, b.entries_lba * BLK) != 0) { set_err(err, errsz, "读源备份分区表失败: %s", strerror(errno)); }
    else if (memcmp(bents, info->entries, elen) != 0) set_err(err, errsz, "源备份 GPT 分区表与主表不同");
    else if (crc32_ieee(bents, elen) != b.entries_crc) set_err(err, errsz, "源备份 GPT 分区表 CRC 不匹配");
    else rc = 0;
    free(bents);
    if (rc != 0) return -1;

    /* Every expected partition must fit inside the eMMC's usable area. */
    for (int k = 0; k < 4; k++) {
        uint64_t end = kExpected[k].start + kExpected[k].sectors - 1;
        if (kExpected[k].start < 34 || end > target_sectors - 34) {
            set_err(err, errsz, "分区 %s 超出 eMMC 可用范围", kExpected[k].name); return -1;
        }
    }
    /* 源可能是 AIS 扩展 TF 卡（4 系统分区 + 布局区外 p5 ROM 等）：前面已用原始 entries 校验主/备 GPT，
     * 这里把附加分区清零后交给目标 GPT 构建（gpt_build_target_fd / gpt_check_target_fd 使用过滤后的 entries）。 */
    filter_system_entries(info->entries, h.entries_count, h.entry_size, &info->entries_crc);
    memcpy(info->mbr, mbr, 512);
    info->entries_count = h.entries_count;
    info->entry_size = h.entry_size;
    memcpy(info->disk_guid, h.disk_guid, 16);
    info->source_sectors = source_sectors;
    return 0;
}

static void make_header(uint8_t *block, uint64_t current_lba, uint64_t backup_lba, uint64_t last_usable,
                        const uint8_t disk_guid[16], uint64_t entries_lba, uint32_t count,
                        uint32_t esz, uint32_t entries_crc)
{
    memset(block, 0, BLK);
    memcpy(block, "EFI PART", 8);
    wr32(block + 8, 0x10000u);
    wr32(block + 12, 92);
    wr32(block + 20, 0);
    wr64(block + 24, current_lba);
    wr64(block + 32, backup_lba);
    wr64(block + 40, 34);
    wr64(block + 48, last_usable);
    memcpy(block + 56, disk_guid, 16);
    wr64(block + 72, entries_lba);
    wr32(block + 80, count);
    wr32(block + 84, esz);
    wr32(block + 88, entries_crc);
    wr32(block + 16, header_crc(block));
}

static void make_mbr(uint8_t *out, const uint8_t *src_mbr, uint64_t target_sectors)
{
    memcpy(out, src_mbr, 512);
    memset(out + 446, 0, 64);
    out[446] = 0x00;
    out[447] = 0x00; out[448] = 0x02; out[449] = 0x00;
    out[450] = 0xEE;
    out[451] = 0xFF; out[452] = 0xFF; out[453] = 0xFF;
    wr32(out + 454, 1);
    wr32(out + 458, (uint32_t)(target_sectors - 1));
    out[510] = 0x55; out[511] = 0xAA;
}

int gpt_build_target_fd(int dst_fd, const GptInfo *src, uint64_t target_sectors,
                        char *err, size_t errsz)
{
    if (target_sectors < Z4OS_LAYOUT_SECTORS || target_sectors > 0x100000000ULL) {
        set_err(err, errsz, "目标 eMMC 容量不适合 Z4OS 布局（%llu 扇区）", (unsigned long long)target_sectors);
        return -1;
    }
    size_t elen = (size_t)src->entries_count * src->entry_size;
    uint32_t ent_sectors = (uint32_t)((elen + BLK - 1) / BLK);
    uint64_t backup_lba = target_sectors - 1;
    uint64_t backup_ent_lba = backup_lba - ent_sectors;
    if (backup_ent_lba <= 2 + ent_sectors) { set_err(err, errsz, "目标 GPT 几何异常"); return -1; }
    uint32_t ecrc = crc32_ieee(src->entries, elen);
    if (ecrc != src->entries_crc) { set_err(err, errsz, "内存中的源 entries CRC 与头不一致"); return -1; }
    uint8_t mbr[512], hdr[512], bhdr[512];
    make_mbr(mbr, src->mbr, target_sectors);
    make_header(hdr, 1, backup_lba, target_sectors - 34, src->disk_guid, 2,
                src->entries_count, src->entry_size, ecrc);
    make_header(bhdr, backup_lba, 1, target_sectors - 34, src->disk_guid, backup_ent_lba,
                src->entries_count, src->entry_size, ecrc);
    if (pwrite_full(dst_fd, mbr, 512, 0) != 0) { set_err(err, errsz, "写目标 MBR 失败: %s", strerror(errno)); return -1; }
    if (pwrite_full(dst_fd, hdr, 512, 512) != 0) { set_err(err, errsz, "写目标主 GPT 失败: %s", strerror(errno)); return -1; }
    if (pwrite_full(dst_fd, src->entries, elen, 2 * BLK) != 0) { set_err(err, errsz, "写目标分区表失败: %s", strerror(errno)); return -1; }
    if (pwrite_full(dst_fd, src->entries, elen, backup_ent_lba * BLK) != 0) { set_err(err, errsz, "写目标备份分区表失败: %s", strerror(errno)); return -1; }
    if (pwrite_full(dst_fd, bhdr, 512, backup_lba * BLK) != 0) { set_err(err, errsz, "写目标备份 GPT 失败: %s", strerror(errno)); return -1; }
    if (fsync(dst_fd) != 0) { set_err(err, errsz, "fsync 目标 GPT 失败: %s", strerror(errno)); return -1; }
    return 0;
}

int gpt_check_target_fd(int fd, uint64_t target_sectors, const GptInfo *src,
                        char *err, size_t errsz)
{
    if (target_sectors < Z4OS_LAYOUT_SECTORS || target_sectors > 0x100000000ULL) {
        set_err(err, errsz, "目标 eMMC 容量不适合 Z4OS 布局（%llu 扇区）", (unsigned long long)target_sectors);
        return -1;
    }
    size_t elen = (size_t)src->entries_count * src->entry_size;
    uint32_t ent_sectors = (uint32_t)((elen + BLK - 1) / BLK);
    uint64_t backup_lba = target_sectors - 1;
    uint64_t backup_ent_lba = backup_lba - ent_sectors;
    uint8_t exp_mbr[512], exp_hdr[512], exp_bhdr[512], mbr[512], hdr[512], bhdr[512];
    uint32_t ecrc = crc32_ieee(src->entries, elen);
    make_mbr(exp_mbr, src->mbr, target_sectors);
    make_header(exp_hdr, 1, backup_lba, target_sectors - 34, src->disk_guid, 2,
                src->entries_count, src->entry_size, ecrc);
    make_header(exp_bhdr, backup_lba, 1, target_sectors - 34, src->disk_guid, backup_ent_lba,
                src->entries_count, src->entry_size, ecrc);

    if (pread_full(fd, mbr, 512, 0) != 0) { set_err(err, errsz, "回读目标 MBR 失败: %s", strerror(errno)); return -1; }
    if (memcmp(mbr, exp_mbr, 512) != 0) { set_err(err, errsz, "目标保护性 MBR/引导区与预期不一致"); return -1; }
    if (mbr[510] != 0x55 || mbr[511] != 0xAA || mbr[450] != 0xEE || rd32(mbr + 458) != (uint32_t)(target_sectors - 1)) {
        set_err(err, errsz, "目标保护性 MBR 字段不对"); return -1;
    }
    if (pread_full(fd, hdr, 512, 512) != 0) { set_err(err, errsz, "回读目标主 GPT 失败: %s", strerror(errno)); return -1; }
    if (memcmp(hdr, exp_hdr, 512) != 0) { set_err(err, errsz, "目标主 GPT 头与预期不一致（CRC/字段）"); return -1; }
    ParsedHeader h;
    if (parse_header(hdr, 1, &h, err, errsz, "目标主 GPT") != 0) return -1;
    if (h.backup_lba != target_sectors - 1 || h.last_usable != target_sectors - 34 || h.first_usable != 34 ||
        h.entries_lba != 2 || h.entries_crc != ecrc || memcmp(h.disk_guid, src->disk_guid, 16) != 0) {
        set_err(err, errsz, "目标主 GPT 关键字段不对"); return -1;
    }
    uint8_t *ents = (uint8_t *)malloc(elen);
    uint8_t *bents = (uint8_t *)malloc(elen);
    int rc = -1;
    if (!ents || !bents) { set_err(err, errsz, "内存不足"); goto out; }
    if (pread_full(fd, ents, elen, 2 * BLK) != 0) { set_err(err, errsz, "回读目标分区表失败: %s", strerror(errno)); goto out; }
    if (memcmp(ents, src->entries, elen) != 0) { set_err(err, errsz, "目标分区表与源不一致（GUID/布局被改）"); goto out; }
    if (crc32_ieee(ents, elen) != ecrc) { set_err(err, errsz, "目标分区表 CRC 不匹配"); goto out; }
    if (parse_entries(ents, h.entries_count, h.entry_size, err, errsz) != 0) goto out;
    if (pread_full(fd, bhdr, 512, backup_lba * BLK) != 0) { set_err(err, errsz, "回读目标备份 GPT 失败: %s", strerror(errno)); goto out; }
    if (memcmp(bhdr, exp_bhdr, 512) != 0) { set_err(err, errsz, "目标备份 GPT 头与预期不一致"); goto out; }
    ParsedHeader b;
    if (parse_header(bhdr, backup_lba, &b, err, errsz, "目标备份 GPT") != 0) goto out;
    if (b.backup_lba != 1 || b.entries_lba != backup_ent_lba || b.entries_crc != ecrc ||
        b.entries_count != h.entries_count || b.entry_size != h.entry_size || memcmp(b.disk_guid, h.disk_guid, 16) != 0) {
        set_err(err, errsz, "目标备份 GPT 关键字段不对"); goto out;
    }
    if (pread_full(fd, bents, elen, backup_ent_lba * BLK) != 0) { set_err(err, errsz, "回读目标备份分区表失败: %s", strerror(errno)); goto out; }
    if (memcmp(bents, src->entries, elen) != 0) { set_err(err, errsz, "目标备份分区表与源不一致"); goto out; }
    rc = 0;
out:
    free(ents); free(bents);
    return rc;
}
