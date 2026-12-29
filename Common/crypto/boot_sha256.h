#ifndef BOOT_SHA256_H
#define BOOT_SHA256_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t state[8];
    uint64_t bit_length;
    uint8_t block[64];
    size_t block_length;
} boot_sha256_ctx_t;

void boot_sha256_init(boot_sha256_ctx_t *ctx);
void boot_sha256_update(boot_sha256_ctx_t *ctx,
                        const uint8_t *data,
                        size_t length);
void boot_sha256_final(boot_sha256_ctx_t *ctx, uint8_t digest[32]);
void boot_sha256(const uint8_t *data, size_t length, uint8_t digest[32]);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_SHA256_H */
