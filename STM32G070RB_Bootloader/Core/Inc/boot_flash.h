#ifndef BOOT_FLASH_H
#define BOOT_FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32g0xx_hal.h"
#include "boot_config.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOOT_FLASH_BASE_ADDRESS       BOOT_FLASH_BASE
#define BOOT_FLASH_END_ADDRESS        BOOT_FLASH_END
#define BOOT_FLASH_PAGE_SIZE          FLASH_PAGE_SIZE
#define BOOT_FLASH_PROGRAM_UNIT       BOOT_FLASH_PROGRAM_ALIGNMENT
#define BOOT_FLASH_PROTECTED_END      (BOOTLOADER_BASE + BOOTLOADER_SIZE)

typedef enum {
    BOOT_FLASH_OK = 0,
    BOOT_FLASH_ERR_NULL,
    BOOT_FLASH_ERR_RANGE,
    BOOT_FLASH_ERR_PROTECTED,
    BOOT_FLASH_ERR_ALIGNMENT,
    BOOT_FLASH_ERR_LENGTH,
    BOOT_FLASH_ERR_NOT_ERASED,
    BOOT_FLASH_ERR_UNLOCK,
    BOOT_FLASH_ERR_ERASE,
    BOOT_FLASH_ERR_PROGRAM,
    BOOT_FLASH_ERR_VERIFY,
    BOOT_FLASH_ERR_LOCK,
    BOOT_FLASH_ERR_BUSY,
    BOOT_FLASH_ERR_CONTEXT,
    BOOT_FLASH_ERR_INTERRUPTS_DISABLED,
    BOOT_FLASH_ERR_HAL_BUSY
} boot_flash_status_t;

typedef enum {
    BOOT_FLASH_DIAG_NO_OPERATION = 0,
    BOOT_FLASH_DIAG_IN_PROGRESS,
    BOOT_FLASH_DIAG_COMPLETED
} boot_flash_diagnostics_state_t;

typedef struct {
    boot_flash_diagnostics_state_t state;
    boot_flash_status_t result;
    HAL_StatusTypeDef hal_status;
    HAL_StatusTypeDef lock_status;
    uint32_t hal_error_code;
    uint32_t page_error;
    bool lock_attempted;
    bool hal_error_code_valid;
} boot_flash_diagnostics_t;

boot_flash_status_t boot_flash_validate_range(uint32_t address, size_t length);
boot_flash_status_t boot_flash_validate_program_range(uint32_t address,
                                                       size_t length);
boot_flash_status_t boot_flash_read(uint32_t address,
                                    void *destination,
                                    size_t length);
boot_flash_status_t boot_flash_erase_page(uint32_t page_address);
boot_flash_status_t boot_flash_program(uint32_t address,
                                       const uint8_t *data,
                                       size_t length);
boot_flash_status_t boot_flash_verify(uint32_t address,
                                      const uint8_t *expected,
                                      size_t length);
boot_flash_diagnostics_t boot_flash_get_diagnostics(void);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_FLASH_H */
