#include "flash_driver.h"

#include "stm32g0xx_hal.h"

#include <string.h>

#define FLASH_DRIVER_FLASH_BASE        0x08000000UL
#define FLASH_DRIVER_FLASH_SIZE        (128UL * 1024UL)
#define FLASH_DRIVER_FLASH_END         (FLASH_DRIVER_FLASH_BASE + FLASH_DRIVER_FLASH_SIZE)
#define FLASH_DRIVER_PAGE_SIZE         2048UL
#define FLASH_DRIVER_DOUBLEWORD_SIZE   8UL
#define FLASH_DRIVER_BOOTLOADER_END    0x08003000UL

static void flash_wait_complete(void)
{
    while ((FLASH->SR & (FLASH_SR_BSY1 | FLASH_SR_CFGBSY)) != 0U) {
    }
}

static flash_status_t map_hal_status(HAL_StatusTypeDef status)
{
    if (status == HAL_TIMEOUT) {
        return FLASH_STATUS_ERROR_TIMEOUT;
    }
    return (status == HAL_OK) ? FLASH_STATUS_OK : FLASH_STATUS_ERROR_HAL;
}

static bool range_valid(uint32_t address, size_t length)
{
    if (length == 0U || address < FLASH_DRIVER_FLASH_BASE ||
        address >= FLASH_DRIVER_FLASH_END) {
        return false;
    }
    return (uint64_t)length <=
           (uint64_t)(FLASH_DRIVER_FLASH_END - address);
}

static bool overlaps_bootloader(uint32_t address, size_t length)
{
    if (!range_valid(address, length)) {
        return true;
    }
    return address < FLASH_DRIVER_BOOTLOADER_END;
}

flash_status_t flash_driver_read(uint32_t address, void *buffer, size_t length)
{
    if (buffer == NULL) {
        return FLASH_STATUS_ERROR_INVALID_PARAM;
    }
    if (!range_valid(address, length)) {
        return (address < FLASH_DRIVER_FLASH_BASE ||
                address >= FLASH_DRIVER_FLASH_END)
                   ? FLASH_STATUS_ERROR_ADDRESS
                   : FLASH_STATUS_ERROR_INVALID_PARAM;
    }

    memcpy(buffer, (const void *)(uintptr_t)address, length);
    return FLASH_STATUS_OK;
}

static flash_status_t flash_driver_unlock(void)
{
    HAL_StatusTypeDef status;

    flash_wait_complete();
    FLASH->SR = FLASH_SR_CLEAR;
    status = HAL_FLASH_Unlock();
    if (status != HAL_OK) {
        return map_hal_status(status);
    }

    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) {
        return FLASH_STATUS_ERROR_LOCK;
    }

    return FLASH_STATUS_OK;
}

static flash_status_t flash_driver_lock(void)
{
    HAL_StatusTypeDef status;

    flash_wait_complete();
    status = HAL_FLASH_Lock();
    if (status != HAL_OK) {
        return FLASH_STATUS_ERROR_LOCK;
    }

    if ((FLASH->CR & FLASH_CR_LOCK) == 0U) {
        return FLASH_STATUS_ERROR_LOCK;
    }

    return FLASH_STATUS_OK;
}

flash_status_t flash_driver_erase_page(uint32_t address)
{
    return flash_driver_erase_range(address, FLASH_DRIVER_PAGE_SIZE);
}

flash_status_t flash_driver_erase_range(uint32_t address, size_t length)
{
    FLASH_EraseInitTypeDef erase;
    uint32_t page_error = 0xFFFFFFFFU;
    HAL_StatusTypeDef hal_status;

    if (!range_valid(address, length)) {
        return (address < FLASH_DRIVER_FLASH_BASE ||
                address >= FLASH_DRIVER_FLASH_END)
                   ? FLASH_STATUS_ERROR_ADDRESS
                   : FLASH_STATUS_ERROR_INVALID_PARAM;
    }
    if ((address & (FLASH_DRIVER_PAGE_SIZE - 1UL)) != 0U ||
        (length & (FLASH_DRIVER_PAGE_SIZE - 1UL)) != 0U) {
        return FLASH_STATUS_ERROR_ALIGNMENT;
    }
    if (overlaps_bootloader(address, length)) {
        return FLASH_STATUS_ERROR_PROTECTED;
    }

    flash_status_t unlock_status = flash_driver_unlock();
    if (unlock_status != FLASH_STATUS_OK) {
        return unlock_status;
    }

    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.Banks = FLASH_BANK_1;
    erase.Page = (address - FLASH_DRIVER_FLASH_BASE) / FLASH_DRIVER_PAGE_SIZE;
    erase.NbPages = (uint32_t)(length / FLASH_DRIVER_PAGE_SIZE);

    hal_status = HAL_FLASHEx_Erase(&erase, &page_error);
    if (flash_driver_lock() != FLASH_STATUS_OK) {
        return FLASH_STATUS_ERROR_LOCK;
    }

    if (hal_status != HAL_OK) {
        return map_hal_status(hal_status);
    }

    for (uint32_t index = 0U; index < length; ++index) {
        if (*(const uint8_t *)(uintptr_t)(address + index) != 0xFFU) {
            return FLASH_STATUS_ERROR_VERIFY;
        }
    }

    return FLASH_STATUS_OK;
}

flash_status_t flash_driver_program(uint32_t address, const void *data, size_t length)
{
    const uint8_t *source = (const uint8_t *)data;
    HAL_StatusTypeDef hal_status;

    if (source == NULL || length == 0U) {
        return FLASH_STATUS_ERROR_INVALID_PARAM;
    }
    if ((address & (FLASH_DRIVER_DOUBLEWORD_SIZE - 1UL)) != 0U ||
        (length & (FLASH_DRIVER_DOUBLEWORD_SIZE - 1UL)) != 0U) {
        return FLASH_STATUS_ERROR_ALIGNMENT;
    }
    if (!range_valid(address, length)) {
        return (address < FLASH_DRIVER_FLASH_BASE ||
                address >= FLASH_DRIVER_FLASH_END)
                   ? FLASH_STATUS_ERROR_ADDRESS
                   : FLASH_STATUS_ERROR_INVALID_PARAM;
    }
    if (overlaps_bootloader(address, length)) {
        return FLASH_STATUS_ERROR_PROTECTED;
    }

    for (size_t offset = 0U; offset < length; offset += FLASH_DRIVER_DOUBLEWORD_SIZE) {
        for (size_t index = 0U; index < FLASH_DRIVER_DOUBLEWORD_SIZE; ++index) {
            if (*(const uint8_t *)(uintptr_t)(address + offset + index) != 0xFFU) {
                return FLASH_STATUS_ERROR_NOT_ERASED;
            }
        }
    }

    flash_status_t unlock_status = flash_driver_unlock();
    if (unlock_status != FLASH_STATUS_OK) {
        return unlock_status;
    }

    for (size_t offset = 0U; offset < length; offset += FLASH_DRIVER_DOUBLEWORD_SIZE) {
        uint64_t doubleword;
        memcpy(&doubleword, source + offset, sizeof(doubleword));

        if (doubleword != UINT64_MAX) {
            hal_status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD,
                                           address + (uint32_t)offset,
                                           doubleword);
            if (hal_status != HAL_OK) {
                flash_status_t status = map_hal_status(hal_status);
                flash_driver_lock();
                return status;
            }
            flash_wait_complete();
        }
    }

    if (flash_driver_lock() != FLASH_STATUS_OK) {
        return FLASH_STATUS_ERROR_LOCK;
    }

    if (memcmp((const void *)(uintptr_t)address, source, length) != 0) {
        return FLASH_STATUS_ERROR_VERIFY;
    }

    return FLASH_STATUS_OK;
}

flash_status_t flash_driver_verify(uint32_t address, const void *data, size_t length)
{
    if (data == NULL) {
        return FLASH_STATUS_ERROR_INVALID_PARAM;
    }
    if (!range_valid(address, length)) {
        return (address < FLASH_DRIVER_FLASH_BASE ||
                address >= FLASH_DRIVER_FLASH_END)
                   ? FLASH_STATUS_ERROR_ADDRESS
                   : FLASH_STATUS_ERROR_INVALID_PARAM;
    }

    return memcmp((const void *)(uintptr_t)address, data, length) == 0
               ? FLASH_STATUS_OK
               : FLASH_STATUS_ERROR_VERIFY;
}

flash_status_t flash_driver_is_erased(uint32_t address, size_t length, bool *is_erased)
{
    if (is_erased == NULL) {
        return FLASH_STATUS_ERROR_INVALID_PARAM;
    }
    *is_erased = false;

    if (!range_valid(address, length)) {
        return (address < FLASH_DRIVER_FLASH_BASE ||
                address >= FLASH_DRIVER_FLASH_END)
                   ? FLASH_STATUS_ERROR_ADDRESS
                   : FLASH_STATUS_ERROR_INVALID_PARAM;
    }

    for (size_t offset = 0U; offset < length; ++offset) {
        if (*(const uint8_t *)(uintptr_t)(address + offset) != 0xFFU) {
            return FLASH_STATUS_OK;
        }
    }

    *is_erased = true;
    return FLASH_STATUS_OK;
}
