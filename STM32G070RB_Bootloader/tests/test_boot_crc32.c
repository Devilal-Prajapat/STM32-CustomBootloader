#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "boot_config.h"
#include "boot_crc32.h"

int main(void)
{
    static const uint8_t check[] = "123456789";
    static uint8_t forty_eight_kib[48U * 1024U];
    static uint8_t random_data[4096U];
    uint32_t state;
    uint32_t value;
    size_t i;

    for (i = 0U; i < sizeof(forty_eight_kib); ++i) {
        forty_eight_kib[i] = (uint8_t)((i * 37U + 11U) & 0xFFU);
    }

    for (i = 0U; i < sizeof(random_data); ++i) {
        random_data[i] = (uint8_t)((i * 37U + 11U) & 0xFFU);
    }

    assert(boot_crc32_calculate(check, 9U) == 0xCBF43926UL);
    assert(boot_crc32_calculate(NULL, 0U) == 0x00000000UL);
    assert(boot_crc32_calculate((const uint8_t *)"\xA5", 1U) == 0x74BEB8EAUL);
    assert(boot_crc32_calculate(forty_eight_kib, sizeof(forty_eight_kib)) == 0x19C5D678UL);
    assert(boot_crc32_calculate(random_data, sizeof(random_data)) == 0xFD7BB204UL);

    boot_crc32_init(&state);
    boot_crc32_update(&state, check, 3U);
    boot_crc32_update(&state, check + 3U, 6U);
    value = boot_crc32_finalize(state);
    assert(value == 0xCBF43926UL);

    boot_crc32_init(&state);
    boot_crc32_update(&state, NULL, 0U);
    assert(boot_crc32_finalize(state) == 0x00000000UL);

    puts("C CRC-32 tests passed");
    return 0;
}
