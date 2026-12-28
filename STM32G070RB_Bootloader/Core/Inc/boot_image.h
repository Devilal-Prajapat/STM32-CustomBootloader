#ifndef BOOT_IMAGE_H
#define BOOT_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_IMAGE_OK = 0,
    BOOT_IMAGE_ERR_NULL,
    BOOT_IMAGE_ERR_ADDRESS,
    BOOT_IMAGE_ERR_MAGIC,
    BOOT_IMAGE_ERR_HEADER_VERSION,
    BOOT_IMAGE_ERR_HEADER_SIZE,
    BOOT_IMAGE_ERR_IMAGE_SIZE,
    BOOT_IMAGE_ERR_RESERVED,
    BOOT_IMAGE_ERR_HEADER_CRC,
    BOOT_IMAGE_ERR_IMAGE_CRC,
    BOOT_IMAGE_ERR_SIGNATURE,
    BOOT_IMAGE_ERR_VECTOR_TABLE
} boot_image_status_t;

boot_image_status_t boot_image_validate_slot(uint32_t slot_base);
boot_image_status_t boot_image_validate(uint32_t slot_base); /* Compatibility alias */
boot_image_status_t boot_image_validate_buffer(const uint8_t *image, size_t length);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_IMAGE_H */
