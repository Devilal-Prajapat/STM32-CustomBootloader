#include "boot_crc32.h"

void boot_crc32_init(uint32_t *state)
{
    if (state != NULL) {
        *state = 0xFFFFFFFFUL;
    }
}

void boot_crc32_update(uint32_t *state, const uint8_t *data, size_t length)
{
    uint32_t crc;
    size_t i;
    unsigned int bit;

    if ((state == NULL) || (data == NULL)) {
        return;
    }

    crc = *state;
    for (i = 0U; i < length; ++i) {
        crc ^= (uint32_t)data[i];
        for (bit = 0U; bit < 8U; ++bit) {
            if ((crc & 1UL) != 0UL) {
                crc = (crc >> 1) ^ 0xEDB88320UL;
            } else {
                crc >>= 1;
            }
        }
    }
    *state = crc;
}

uint32_t boot_crc32_finalize(uint32_t state)
{
    return state ^ 0xFFFFFFFFUL;
}

uint32_t boot_crc32_calculate(const uint8_t *data, size_t length)
{
    uint32_t state;

    boot_crc32_init(&state);
    if ((data != NULL) && (length != 0U)) {
        boot_crc32_update(&state, data, length);
    }
    return boot_crc32_finalize(state);
}
