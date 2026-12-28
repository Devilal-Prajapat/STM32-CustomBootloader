#ifndef FLASH_DRIVER_H
#define FLASH_DRIVER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FLASH_STATUS_OK = 0,
    FLASH_STATUS_ERROR_INVALID_PARAM,
    FLASH_STATUS_ERROR_ADDRESS,
    FLASH_STATUS_ERROR_ALIGNMENT,
    FLASH_STATUS_ERROR_PROTECTED,
    FLASH_STATUS_ERROR_NOT_ERASED,
    FLASH_STATUS_ERROR_HAL,
    FLASH_STATUS_ERROR_TIMEOUT,
    FLASH_STATUS_ERROR_VERIFY,
    FLASH_STATUS_ERROR_LOCK
} flash_status_t;

flash_status_t flash_driver_read(uint32_t address, void *buffer, size_t length);
flash_status_t flash_driver_erase_page(uint32_t address);
flash_status_t flash_driver_erase_range(uint32_t address, size_t length);
flash_status_t flash_driver_program(uint32_t address, const void *data, size_t length);
flash_status_t flash_driver_verify(uint32_t address, const void *data, size_t length);
flash_status_t flash_driver_is_erased(uint32_t address, size_t length, bool *is_erased);

#ifdef __cplusplus
}
#endif

#endif /* FLASH_DRIVER_H */
