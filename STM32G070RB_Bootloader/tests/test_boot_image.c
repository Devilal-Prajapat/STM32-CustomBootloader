#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "boot_config.h"
#include "boot_crc32.h"
#include "boot_image.h"
#include "boot_package.h"

static void write_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static void write_u16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static size_t make_package(uint8_t *image, uint32_t app_size)
{
    uint32_t i;

    memset(image, 0xFF, (size_t)BOOT_PACKAGE_HEADER_SIZE + app_size);
    memcpy(image + BOOT_PACKAGE_MAGIC_OFFSET,
           BOOT_PACKAGE_MAGIC,
           sizeof(BOOT_PACKAGE_MAGIC) - 1U);
    write_u16(image + BOOT_PACKAGE_HEADER_VERSION_OFFSET,
              BOOT_PACKAGE_HEADER_VERSION);
    write_u16(image + BOOT_PACKAGE_HEADER_SIZE_OFFSET,
              (uint16_t)BOOT_PACKAGE_HEADER_SIZE);
    write_u32(image + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET, app_size);
    write_u32(image + BOOT_PACKAGE_FIRMWARE_VERSION_OFFSET, 3U);

    for (i = 0U; i < app_size; ++i) {
        image[BOOT_PACKAGE_HEADER_SIZE + i] = (uint8_t)((i * 37U + 11U) & 0xFFU);
    }

    write_u32(image + BOOT_PACKAGE_HEADER_SIZE, BOOT_SRAM_END - 8UL);
    write_u32(image + BOOT_PACKAGE_HEADER_SIZE + 4U, SLOT_A_APP_BASE + 1UL);
    write_u32(image + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
              boot_crc32_calculate(image + BOOT_PACKAGE_HEADER_SIZE, app_size));
    write_u32(image + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(image, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    return (size_t)BOOT_PACKAGE_HEADER_SIZE + app_size;
}

int main(void)
{
    uint8_t image[BOOT_PACKAGE_HEADER_SIZE + 64U];
    uint8_t max_image[BOOT_PACKAGE_HEADER_SIZE + APP_MAX_SIZE];
    uint8_t corrupted[BOOT_PACKAGE_HEADER_SIZE + 64U];
    size_t length;
    size_t max_length;

    length = make_package(image, 64U);
    assert(boot_image_validate_buffer(image, length) == BOOT_IMAGE_OK);
    assert(boot_image_validate_slot(0x08000000UL) == BOOT_IMAGE_ERR_ADDRESS);

    memcpy(corrupted, image, length);
    write_u32(corrupted + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET, 7U);
    write_u32(corrupted + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(corrupted, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    assert(boot_image_validate_buffer(corrupted,
                                      BOOT_PACKAGE_HEADER_SIZE + 7U) ==
           BOOT_IMAGE_ERR_IMAGE_SIZE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + BOOT_PACKAGE_HEADER_SIZE, BOOT_SRAM_END);
    write_u32(corrupted + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
              boot_crc32_calculate(corrupted + BOOT_PACKAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(corrupted, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_OK);

    memcpy(corrupted, image, length);
    write_u32(corrupted + BOOT_PACKAGE_HEADER_SIZE, BOOT_SRAM_BASE - 1UL);
    write_u32(corrupted + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
              boot_crc32_calculate(corrupted + BOOT_PACKAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(corrupted, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + BOOT_PACKAGE_HEADER_SIZE, BOOT_SRAM_BASE + 1UL);
    write_u32(corrupted + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
              boot_crc32_calculate(corrupted + BOOT_PACKAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(corrupted, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + BOOT_PACKAGE_HEADER_SIZE + 4U, SLOT_A_APP_BASE + 64UL);
    write_u32(corrupted + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
              boot_crc32_calculate(corrupted + BOOT_PACKAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(corrupted, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + BOOT_PACKAGE_HEADER_SIZE + 4U, SLOT_A_APP_BASE);
    write_u32(corrupted + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
              boot_crc32_calculate(corrupted + BOOT_PACKAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(corrupted, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    corrupted[BOOT_PACKAGE_HEADER_CRC_OFFSET] ^= 0x01U;
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_HEADER_CRC);

    memcpy(corrupted, image, length);
    corrupted[BOOT_PACKAGE_HEADER_SIZE] ^= 0x01U;
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_IMAGE_CRC);

    memcpy(corrupted, image, length);
    corrupted[BOOT_PACKAGE_RESERVED_OFFSET] = 0x00U;
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_RESERVED);

    memcpy(corrupted, image, length);
    write_u32(corrupted + BOOT_PACKAGE_HEADER_SIZE + 4U, 0xFFFFFFFFUL);
    write_u32(corrupted + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
              boot_crc32_calculate(corrupted + BOOT_PACKAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + BOOT_PACKAGE_HEADER_CRC_OFFSET,
              boot_crc32_calculate(corrupted, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    max_length = make_package(max_image, APP_MAX_SIZE);
    assert(boot_image_validate_buffer(max_image, max_length) == BOOT_IMAGE_OK);

    puts("C image validation tests passed");
    return 0;
}
