#include "boot_image.h"

#include "boot_auth.h"
#include "boot_config.h"
#include "boot_package.h"

static uint32_t read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8U) |
           ((uint32_t)bytes[2] << 16U) |
           ((uint32_t)bytes[3] << 24U);
}

static boot_image_status_t map_package_status(boot_package_status_t status)
{
    switch (status) {
        case BOOT_PACKAGE_OK:
            return BOOT_IMAGE_OK;
        case BOOT_PACKAGE_ERR_NULL:
            return BOOT_IMAGE_ERR_NULL;
        case BOOT_PACKAGE_ERR_MAGIC:
            return BOOT_IMAGE_ERR_MAGIC;
        case BOOT_PACKAGE_ERR_HEADER_VERSION:
            return BOOT_IMAGE_ERR_HEADER_VERSION;
        case BOOT_PACKAGE_ERR_HEADER_SIZE:
        case BOOT_PACKAGE_ERR_HEADER_TRUNCATED:
            return BOOT_IMAGE_ERR_HEADER_SIZE;
        case BOOT_PACKAGE_ERR_APPLICATION_SIZE:
        case BOOT_PACKAGE_ERR_CAPACITY:
        case BOOT_PACKAGE_ERR_LENGTH:
            return BOOT_IMAGE_ERR_IMAGE_SIZE;
        case BOOT_PACKAGE_ERR_RESERVED:
            return BOOT_IMAGE_ERR_RESERVED;
        case BOOT_PACKAGE_ERR_HEADER_CRC:
            return BOOT_IMAGE_ERR_HEADER_CRC;
        case BOOT_PACKAGE_ERR_APPLICATION_CRC:
        case BOOT_PACKAGE_ERR_PAYLOAD_SHA256:
            return BOOT_IMAGE_ERR_IMAGE_CRC;
        case BOOT_PACKAGE_ERR_READER:
        default:
            return BOOT_IMAGE_ERR_IMAGE_SIZE;
    }
}

static boot_image_status_t validate_vector_table(const uint8_t *app,
                                                  uint32_t image_size,
                                                  uint32_t app_base)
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
    if ((reset_handler < app_base) ||
        ((reset_handler - app_base) >= image_size)) {
        return BOOT_IMAGE_ERR_VECTOR_TABLE;
    }

    return BOOT_IMAGE_OK;
}

static boot_image_status_t validate_application_vectors(const uint8_t *app,
                                                        uint32_t image_size,
                                                        uint32_t app_base)
{
    return validate_vector_table(app, image_size, app_base);
}

boot_image_status_t boot_image_validate_buffer(const uint8_t *image, size_t length)
{
    boot_package_reader_t reader;
    boot_package_identity_t identity;
    boot_package_status_t package_status;

    if (image == NULL) {
        return BOOT_IMAGE_ERR_NULL;
    }

    package_status = boot_package_reader_init_memory(&reader,
                                                    image,
                                                    length,
                                                    true);
    if (package_status != BOOT_PACKAGE_OK) {
        return map_package_status(package_status);
    }

    package_status = boot_package_validate(&reader, &identity);
    if (package_status != BOOT_PACKAGE_OK) {
        return map_package_status(package_status);
    }

    if (boot_auth_verify(&identity) != BOOT_AUTH_OK) {
        return BOOT_IMAGE_ERR_SIGNATURE;
    }

    return validate_application_vectors(image + BOOT_PACKAGE_HEADER_SIZE,
                                         identity.application_size,
                                         SLOT_A_APP_BASE);
}

boot_image_status_t boot_image_validate_slot(uint32_t slot_base)
{
    const uint8_t *slot;
    boot_package_reader_t reader;
    boot_package_identity_t identity;
    boot_package_status_t package_status;

    if ((slot_base != SLOT_A_BASE) && (slot_base != SLOT_B_BASE)) {
        return BOOT_IMAGE_ERR_ADDRESS;
    }

    slot = (const uint8_t *)(uintptr_t)slot_base;
    package_status = boot_package_reader_init_memory(&reader,
                                                    slot,
                                                    SLOT_SIZE,
                                                    false);
    if (package_status != BOOT_PACKAGE_OK) {
        return map_package_status(package_status);
    }

    package_status = boot_package_validate(&reader, &identity);
    if (package_status != BOOT_PACKAGE_OK) {
        return map_package_status(package_status);
    }

    if (boot_auth_verify(&identity) != BOOT_AUTH_OK) {
        return BOOT_IMAGE_ERR_SIGNATURE;
    }

    return validate_application_vectors(slot + BOOT_PACKAGE_HEADER_SIZE,
                                         identity.application_size,
                                         SLOT_A_APP_BASE);
}

boot_image_status_t boot_image_validate(uint32_t slot_base)
{
    return boot_image_validate_slot(slot_base);
}
