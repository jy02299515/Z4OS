/* Host test for emmc_gpt: check real TF GPT -> retarget to eMMC -> validate. */
#include "emmc_gpt.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static uint64_t file_sectors(const char *path)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    off_t sz = lseek(fd, 0, SEEK_END);
    close(fd);
    return sz > 0 ? (uint64_t)sz / 512 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 5) { fprintf(stderr, "usage: %s src.img dst.img src_sectors dst_sectors\n", argv[0]); return 2; }
    uint64_t ss = strtoull(argv[3], NULL, 10), ts = strtoull(argv[4], NULL, 10);
    if (file_sectors(argv[1]) != ss) { fprintf(stderr, "src size mismatch (%llu != %llu)\n", (unsigned long long)file_sectors(argv[1]), (unsigned long long)ss); return 2; }
    if (file_sectors(argv[2]) != ts) { fprintf(stderr, "dst size mismatch (%llu != %llu)\n", (unsigned long long)file_sectors(argv[2]), (unsigned long long)ts); return 2; }
    char err[512] = {0};
    GptInfo info;
    int sfd = open(argv[1], O_RDONLY);
    if (sfd < 0) { perror("open src"); return 2; }
    if (gpt_check_source_fd(sfd, ss, ts, &info, err, sizeof err) != 0) { fprintf(stderr, "CHECK_SOURCE_FAIL: %s\n", err); return 1; }
    printf("CHECK_SOURCE_OK entries=%u entry_size=%u crc=%08x\n", info.entries_count, info.entry_size, info.entries_crc);
    close(sfd);
    int dfd = open(argv[2], O_RDWR);
    if (dfd < 0) { perror("open dst"); return 2; }
    if (gpt_build_target_fd(dfd, &info, ts, err, sizeof err) != 0) { fprintf(stderr, "BUILD_FAIL: %s\n", err); return 1; }
    printf("BUILD_TARGET_OK\n");
    if (gpt_check_target_fd(dfd, ts, &info, err, sizeof err) != 0) { fprintf(stderr, "CHECK_TARGET_FAIL: %s\n", err); return 1; }
    printf("CHECK_TARGET_OK\n");
    /* negative: corrupt one header byte -> must fail */
    uint8_t b[512];
    if (pread(dfd, b, 512, 512) != 512) { perror("pread"); return 2; }
    b[100] ^= 0x80;
    if (pwrite(dfd, b, 512, 512) != 512) { perror("pwrite"); return 2; }
    if (gpt_check_target_fd(dfd, ts, &info, err, sizeof err) == 0) { fprintf(stderr, "NEG_CRC unexpectedly passed\n"); return 1; }
    printf("NEG_CRC_OK (%s)\n", err);
    close(dfd);
    printf("GPT_TEST_PASS\n");
    return 0;
}
