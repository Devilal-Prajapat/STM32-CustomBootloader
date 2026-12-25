#include "boot_image.h"

#include "boot_config.h"
#include "boot_crc32.h"

#define BOOT_HEADER_MAGIC_OFFSET       0U
#define BOOT_HEADER_VERSION_OFFSET     4U
#define BOOT_HEADER_SIZE_OFFSET        6U
#define BOOT_IMAGE_SIZE_OFFSET         8U
#define BOOT_IMAGE_CRC_OFFSET          16U
#define BOOT_RESERVED_OFFSET           20U
#define BOOT_HEADER_CRC_OFFSET         508U

static uint16_t read_u16_le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] |
                      ((uint16_t)bytes[1] << 8U));
}

static uint32_t read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8U) |
           ((uint32_t)bytes[2] << 16U) |
           ((uint32_t)bytes[3] << 24U);
}

static boot_image_status_t validate_header(const uint8_t *header, uint32_t *image_size)
{
    uint16_t header_version;
    uint16_t header_size;
    uint32_t size;
    uint32_t stored_header_crc;
    uint32_t actual_header_crc;
    size_t i;

    if (header == NULL) {
        return BOOT_IMAGE_ERR_NULL;
    }

    if ((header[0] != BOOT_IMAGE_MAGIC0) ||
        (header[1] != BOOT_IMAGE_MAGIC1) ||
        (header[2] != BOOT_IMAGE_MAGIC2) ||
        (header[3] != BOOT_IMAGE_MAGIC3)) {
        return BOOT_IMAGE_ERR_MAGIC;
    }

    header_version = read_u16_le(header + BOOT_HEADER_VERSION_OFFSET);
    header_size = read_u16_le(header + BOOT_HEADER_SIZE_OFFSET);
    if (header_version != BOOT_IMAGE_HEADER_VERSION) {
        return BOOT_IMAGE_ERR_HEADER_VERSION;
    }
    if (header_size != IMAGE_HEADER_SIZE) {
        return BOOT_IMAGE_ERR_HEADER_SIZE;
    }

    size = read_u32_le(header + BOOT_IMAGE_SIZE_OFFSET);
    if ((size < 8UL) || (size > APP_MAX_SIZE)) {
        return BOOT_IMAGE_ERR_IMAGE_SIZE;
    }

    for (i = BOOT_RESERVED_OFFSET; i < BOOT_HEADER_CRC_OFFSET; ++i) {
        if (header[i] != 0xFFU) {
            return BOOT_IMAGE_ERR_RESERVED;
        }
    }

    stored_header_crc = read_u32_le(header + BOOT_HEADER_CRC_OFFSET);
    actual_header_crc = boot_crc32_calculate(header, BOOT_HEADER_CRC_OFFSET);
    if (stored_header_crc != actual_header_crc) {
        return BOOT_IMAGE_ERR_HEADER_CRC;
    }

    *image_size = size;
    return BOOT_IMAGE_OK;
}

static boot_image_status_t validate_vector_table(const uint8_t *app,
                                                  uint32_t image_size)
{
    uint32_t initial_msp;
    uint32_t reset_vector;
    uint32_t reset_handler;

    if (app == NULL) {
        return BOOT_IMAGE_ERR_NULL;
    }

    if (image_size < 8UL) {
        return BOOT_IMAGE_ERR_VECTOR_TABLE;
    }

    initial_msp = read_u32_le(app);
    reset_vector = read_u32_le(app + 4U);

    if ((initial_msp < BOOT_SRAM_BASE) ||
        (initial_msp > BOOT_SRAM_END) ||
        ((initial_msp & 7UL) != 0UL)) {
        return BOOT_IMAGE_ERR_VECTOR_TABLE;
    }

    if ((reset_vector & 1UL) == 0UL) {
        return BOOT_IMAGE_ERR_VECTOR_TABLE;
    }

    reset_handler = reset_vector & ~1UL;
    if ((reset_handler < SLOT_A_APP_BASE) ||
        ((reset_handler - SLOT_A_APP_BASE) >= image_size)) {
        return BOOT_IMAGE_ERR_VECTOR_TABLE;
    }

    return BOOT_IMAGE_OK;
}

static boot_image_status_t validate_application(const uint8_t *header,
                                                const uint8_t *app,
                                                uint32_t image_size)
{
    uint32_t stored_image_crc;
    uint32_t actual_image_crc;

    if ((header == NULL) || (app == NULL)) {
        return BOOT_IMAGE_ERR_NULL;
    }

    stored_image_crc = read_u32_le(header + BOOT_IMAGE_CRC_OFFSET);
    actual_image_crc = boot_crc32_calculate(app, (size_t)image_size);
    if (stored_image_crc != actual_image_crc) {
        return BOOT_IMAGE_ERR_IMAGE_CRC;
    }

    return validate_vector_table(app, image_size);
}

boot_image_status_t boot_image_validate_buffer(const uint8_t *image, size_t length)
{
    boot_image_status_t status;
    uint32_t image_size;

    if (image == NULL) {
        return BOOT_IMAGE_ERR_NULL;
    }

    if (length < IMAGE_HEADER_SIZE) {
        return BOOT_IMAGE_ERR_HEADER_SIZE;
    }

    status = validate_header(image, &image_size);
    if (status != BOOT_IMAGE_OK) {
        return status;
    }

    if (length != (IMAGE_HEADER_SIZE + (size_t)image_size)) {
        return BOOT_IMAGE_ERR_IMAGE_SIZE;
    }

    return validate_application(image, image + IMAGE_HEADER_SIZE, image_size);
}

boot_image_status_t boot_image_validate_slot(uint32_t slot_base)
{
    const uint8_t *slot;
    const uint8_t *app;
    boot_image_status_t status;
    uint32_t image_size;

    if ((slot_base != SLOT_A_BASE) && (slot_base != SLOT_B_BASE)) {
        return BOOT_IMAGE_ERR_ADDRESS;
    }

    slot = (const uint8_t *)(uintptr_t)slot_base;
    status = validate_header(slot, &image_size);
    if (status != BOOT_IMAGE_OK) {
        return status;
    }

    if ((uint64_t)IMAGE_HEADER_SIZE + (uint64_t)image_size > SLOT_SIZE) {
        return BOOT_IMAGE_ERR_IMAGE_SIZE;
    }

    app = slot + IMAGE_HEADER_SIZE;
    return validate_application(slot, app, image_size);
}

boot_image_status_t boot_image_validate(uint32_t slot_base)
{
    return boot_image_validate_slot(slot_base);
}
