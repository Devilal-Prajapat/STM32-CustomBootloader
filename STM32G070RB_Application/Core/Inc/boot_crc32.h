#ifndef BOOT_CRC32_H
#define BOOT_CRC32_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void boot_crc32_init(uint32_t *state);
void boot_crc32_update(uint32_t *state, const uint8_t *data, size_t length);
uint32_t boot_crc32_finalize(uint32_t state);
uint32_t boot_crc32_calculate(const uint8_t *data, size_t length);

/*
 * Null-pointer behavior:
 * - boot_crc32_init(NULL) is a no-op.
 * - boot_crc32_update(NULL,...) and boot_crc32_update(..., NULL, length>0) are no-ops.
 * - boot_crc32_calculate(NULL, 0) returns the standard empty-data CRC (0x00000000).
 * - A zero-length update with a valid state is a no-op.
 */

#ifdef __cplusplus
}
#endif

#endif /* BOOT_CRC32_H */
