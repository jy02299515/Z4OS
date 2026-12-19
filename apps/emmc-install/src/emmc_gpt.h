/* Z4OS eMMC installer — GPT/MBR validation and retargeting (pure C, host-testable).
 * Ported from the RF45 full-install reference (rf45_emmc_gpt.py) for the Z4OS
 * 4-partition TF layout: boot / system / apps / data.
 */
#ifndef Z4OS_EMMC_GPT_H
#define Z4OS_EMMC_GPT_H

#include <stddef.h>
#include <stdint.h>

#define Z4OS_SECTOR_SIZE 512ULL
/* Z4OS standard partition layout extent = 3776 MiB. The target eMMC must be
 * at least this large; larger eMMC is supported (GPT backup/retarget at its real end). */
#define Z4OS_LAYOUT_SECTORS 7733248ULL
#define Z4OS_COPY_BYTES (Z4OS_LAYOUT_SECTORS * Z4OS_SECTOR_SIZE)
#define GPT_MAX_ENTRIES_BYTES 16384                          /* 128 entries * 128 B */

typedef struct {
    uint8_t mbr[512];
    uint8_t entries[GPT_MAX_ENTRIES_BYTES];
    uint32_t entries_count;
    uint32_t entry_size;
    uint32_t entries_crc;
    uint8_t disk_guid[16];
    uint64_t source_sectors;
} GptInfo;

/* Validate a Z4OS source disk (TF system card): MBR, primary+backup GPT, CRCs,
 * backup entries identical to primary, exact 4-partition layout fitting target. */
int gpt_check_source_fd(int fd, uint64_t source_sectors, uint64_t target_sectors,
                        GptInfo *info, char *err, size_t errsz);

/* Write eMMC-sized MBR / primary GPT / backup GPT to dst (entries/GUIDs preserved,
 * MBR bootstrap + disk signature preserved, only size-dependent fields retargeted). */
int gpt_build_target_fd(int dst_fd, const GptInfo *src, uint64_t target_sectors,
                        char *err, size_t errsz);

/* Read back and validate the retargeted target GPT/MBR against the source info. */
int gpt_check_target_fd(int fd, uint64_t target_sectors, const GptInfo *src,
                        char *err, size_t errsz);

#endif
