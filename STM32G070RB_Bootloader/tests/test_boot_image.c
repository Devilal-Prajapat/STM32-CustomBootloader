#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "boot_config.h"
#include "boot_crc32.h"
#include "boot_image.h"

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

    memset(image, 0xFF, (size_t)IMAGE_HEADER_SIZE + app_size);
    image[0] = 'F'; image[1] = 'W'; image[2] = 'M'; image[3] = 'G';
    write_u16(image + 4U, 1U);
    write_u16(image + 6U, (uint16_t)IMAGE_HEADER_SIZE);
    write_u32(image + 8U, app_size);
    write_u32(image + 12U, 3U);

    for (i = 0U; i < app_size; ++i) {
        image[IMAGE_HEADER_SIZE + i] = (uint8_t)((i * 37U + 11U) & 0xFFU);
    }

    write_u32(image + IMAGE_HEADER_SIZE, BOOT_SRAM_END - 8UL);
    write_u32(image + IMAGE_HEADER_SIZE + 4U, SLOT_A_APP_BASE + 1UL);
    write_u32(image + 16U, boot_crc32_calculate(image + IMAGE_HEADER_SIZE, app_size));
    write_u32(image + 508U, boot_crc32_calculate(image, 508U));
    return (size_t)IMAGE_HEADER_SIZE + app_size;
}

int main(void)
{
    uint8_t image[IMAGE_HEADER_SIZE + 64U];
    uint8_t max_image[IMAGE_HEADER_SIZE + APP_MAX_SIZE];
    uint8_t corrupted[IMAGE_HEADER_SIZE + 64U];
    size_t length;
    size_t max_length;

    length = make_package(image, 64U);
    assert(boot_image_validate_buffer(image, length) == BOOT_IMAGE_OK);
    assert(boot_image_validate_slot(0x08000000UL) == BOOT_IMAGE_ERR_ADDRESS);

    memcpy(corrupted, image, length);
    write_u32(corrupted + 8U, 7U);
    write_u32(corrupted + 508U, boot_crc32_calculate(corrupted, 508U));
    assert(boot_image_validate_buffer(corrupted, 512U + 7U) == BOOT_IMAGE_ERR_IMAGE_SIZE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + IMAGE_HEADER_SIZE, BOOT_SRAM_END);
    write_u32(corrupted + 16U, boot_crc32_calculate(corrupted + IMAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + 508U, boot_crc32_calculate(corrupted, 508U));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_OK);

    memcpy(corrupted, image, length);
    write_u32(corrupted + IMAGE_HEADER_SIZE, BOOT_SRAM_BASE - 1UL);
    write_u32(corrupted + 16U, boot_crc32_calculate(corrupted + IMAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + 508U, boot_crc32_calculate(corrupted, 508U));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + IMAGE_HEADER_SIZE, BOOT_SRAM_BASE + 1UL);
    write_u32(corrupted + 16U, boot_crc32_calculate(corrupted + IMAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + 508U, boot_crc32_calculate(corrupted, 508U));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + IMAGE_HEADER_SIZE + 4U, SLOT_A_APP_BASE + 64UL);
    write_u32(corrupted + 16U, boot_crc32_calculate(corrupted + IMAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + 508U, boot_crc32_calculate(corrupted, 508U));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    write_u32(corrupted + IMAGE_HEADER_SIZE + 4U, SLOT_A_APP_BASE);
    write_u32(corrupted + 16U, boot_crc32_calculate(corrupted + IMAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + 508U, boot_crc32_calculate(corrupted, 508U));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    memcpy(corrupted, image, length);
    corrupted[508] ^= 0x01U;
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_HEADER_CRC);

    memcpy(corrupted, image, length);
    corrupted[IMAGE_HEADER_SIZE] ^= 0x01U;
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_IMAGE_CRC);

    memcpy(corrupted, image, length);
    corrupted[20] = 0x00U;
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_RESERVED);

    memcpy(corrupted, image, length);
    write_u32(corrupted + IMAGE_HEADER_SIZE + 4U, 0xFFFFFFFFUL);
    write_u32(corrupted + 16U, boot_crc32_calculate(corrupted + IMAGE_HEADER_SIZE, 64U));
    write_u32(corrupted + 508U, boot_crc32_calculate(corrupted, 508U));
    assert(boot_image_validate_buffer(corrupted, length) == BOOT_IMAGE_ERR_VECTOR_TABLE);

    max_length = make_package(max_image, APP_MAX_SIZE);
    assert(boot_image_validate_buffer(max_image, max_length) == BOOT_IMAGE_OK);

    puts("C image validation tests passed");
    return 0;
}
