#include "boot_crc32.h"

#include "boot_package.h"

void boot_crc32_init(uint32_t *state)
{
    boot_package_crc32_init(state);
}

void boot_crc32_update(uint32_t *state, const uint8_t *data, size_t length)
{
    boot_package_crc32_update(state, data, length);
}

uint32_t boot_crc32_finalize(uint32_t state)
{
    return boot_package_crc32_finalize(state);
}

uint32_t boot_crc32_calculate(const uint8_t *data, size_t length)
{
    return boot_package_crc32(data, length);
}
