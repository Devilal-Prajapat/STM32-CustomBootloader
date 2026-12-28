#include "boot_flash.h"

#include "flash_driver.h"

static boot_flash_status_t map_status(flash_status_t status)
{
    switch (status) {
        case FLASH_STATUS_OK:
            return BOOT_FLASH_OK;
        case FLASH_STATUS_ERROR_INVALID_PARAM:
            return BOOT_FLASH_ERR_LENGTH;
        case FLASH_STATUS_ERROR_ADDRESS:
            return BOOT_FLASH_ERR_RANGE;
        case FLASH_STATUS_ERROR_ALIGNMENT:
            return BOOT_FLASH_ERR_ALIGNMENT;
        case FLASH_STATUS_ERROR_PROTECTED:
            return BOOT_FLASH_ERR_PROTECTED;
        case FLASH_STATUS_ERROR_NOT_ERASED:
            return BOOT_FLASH_ERR_NOT_ERASED;
        case FLASH_STATUS_ERROR_TIMEOUT:
            return BOOT_FLASH_ERR_HAL_BUSY;
        case FLASH_STATUS_ERROR_VERIFY:
            return BOOT_FLASH_ERR_VERIFY;
        case FLASH_STATUS_ERROR_LOCK:
            return BOOT_FLASH_ERR_LOCK;
        case FLASH_STATUS_ERROR_HAL:
        default:
            return BOOT_FLASH_ERR_ERASE;
    }
}

boot_flash_status_t boot_flash_validate_range(uint32_t address, size_t length)
{
    if ((address < BOOT_FLASH_BASE_ADDRESS) ||
        (address > BOOT_FLASH_END_ADDRESS) ||
        (length > (size_t)(BOOT_FLASH_END_ADDRESS - address))) {
        return BOOT_FLASH_ERR_RANGE;
    }
    return BOOT_FLASH_OK;
}

boot_flash_status_t boot_flash_validate_program_range(uint32_t address,
                                                       size_t length)
{
    boot_flash_status_t status = boot_flash_validate_range(address, length);

    if (status != BOOT_FLASH_OK) {
        return status;
    }
    if ((length == 0U) ||
        ((address & (BOOT_FLASH_PROGRAM_UNIT - 1U)) != 0U) ||
        ((length & (BOOT_FLASH_PROGRAM_UNIT - 1U)) != 0U)) {
        return BOOT_FLASH_ERR_ALIGNMENT;
    }
    if (address < BOOT_FLASH_PROTECTED_END) {
        return BOOT_FLASH_ERR_PROTECTED;
    }

    return BOOT_FLASH_OK;
}

boot_flash_status_t boot_flash_read(uint32_t address,
                                    void *destination,
                                    size_t length)
{
    if ((length != 0U) && (destination == NULL)) {
        return BOOT_FLASH_ERR_NULL;
    }

    return map_status(flash_driver_read(address, destination, length));
}

boot_flash_status_t boot_flash_erase_page(uint32_t page_address)
{
    return map_status(flash_driver_erase_page(page_address));
}

boot_flash_status_t boot_flash_program(uint32_t address,
                                       const uint8_t *data,
                                       size_t length)
{
    if ((data == NULL) && (length != 0U)) {
        return BOOT_FLASH_ERR_NULL;
    }

    return map_status(flash_driver_program(address, data, length));
}

boot_flash_status_t boot_flash_verify(uint32_t address,
                                      const uint8_t *expected,
                                      size_t length)
{
    if ((expected == NULL) && (length != 0U)) {
        return BOOT_FLASH_ERR_NULL;
    }

    return map_status(flash_driver_verify(address, expected, length));
}

boot_flash_diagnostics_t boot_flash_get_diagnostics(void)
{
    boot_flash_diagnostics_t diagnostics;

    diagnostics.state = BOOT_FLASH_DIAG_COMPLETED;
    diagnostics.result = BOOT_FLASH_OK;
    diagnostics.hal_status = HAL_OK;
    diagnostics.lock_status = HAL_OK;
    diagnostics.hal_error_code = 0U;
    diagnostics.page_error = UINT32_MAX;
    diagnostics.lock_attempted = false;
    diagnostics.hal_error_code_valid = false;

    return diagnostics;
}
