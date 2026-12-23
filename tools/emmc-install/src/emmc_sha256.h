/* SHA-256 (small self-contained implementation; used for eMMC backup/restore integrity). */
#ifndef Z4OS_EMMC_SHA256_H
#define Z4OS_EMMC_SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t state[8];
    uint64_t total;
    uint8_t buf[64];
    size_t buflen;
} Sha256;

void sha256_init(Sha256 *ctx);
void sha256_update(Sha256 *ctx, const void *data, size_t len);
void sha256_final(Sha256 *ctx, uint8_t out[32]);
void sha256_hex(const uint8_t digest[32], char hex[65]);

#endif
