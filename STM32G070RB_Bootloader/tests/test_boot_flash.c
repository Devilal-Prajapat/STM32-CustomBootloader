#ifndef _WIN32
#define _GNU_SOURCE
#include <sys/mman.h>
#else
#include <windows.h>
#endif

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "boot_flash.h"

static uint32_t mock_primask;
static uint32_t mock_ipsr;
static uint32_t mock_error;
static unsigned int unlock_calls;
static unsigned int lock_calls;
static unsigned int erase_calls;
static unsigned int program_calls;
static HAL_StatusTypeDef unlock_result = HAL_OK;
static HAL_StatusTypeDef lock_result = HAL_OK;
static HAL_StatusTypeDef erase_result = HAL_OK;
static HAL_StatusTypeDef program_result = HAL_OK;
static bool check_contention;
static bool corrupt_program;

uint32_t __get_PRIMASK(void) { return mock_primask; }
uint32_t __get_IPSR(void) { return mock_ipsr; }
void __disable_irq(void) { mock_primask = 1U; }
void __set_PRIMASK(uint32_t primask) { mock_primask = primask; }
void __DMB(void) { }

HAL_StatusTypeDef HAL_FLASH_Unlock(void)
{
    ++unlock_calls;
    if (check_contention) {
        uint8_t byte = 0U;
        boot_flash_diagnostics_t diagnostics = boot_flash_get_diagnostics();
        assert(diagnostics.state == BOOT_FLASH_DIAG_IN_PROGRESS);
        mock_ipsr = 1U;
        assert(boot_flash_read(BOOT_FLASH_BASE_ADDRESS, &byte, 1U) ==
               BOOT_FLASH_ERR_BUSY);
        assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) ==
               BOOT_FLASH_ERR_CONTEXT);
        mock_ipsr = 0U;
        assert(boot_flash_get_diagnostics().state == BOOT_FLASH_DIAG_IN_PROGRESS);
    }
    return unlock_result;
}

HAL_StatusTypeDef HAL_FLASH_Lock(void)
{
    ++lock_calls;
    mock_error = 0U;
    return lock_result;
}

HAL_StatusTypeDef HAL_FLASHEx_Erase(FLASH_EraseInitTypeDef *erase,
                                   uint32_t *page_error)
{
    ++erase_calls;
    assert(erase->TypeErase == FLASH_TYPEERASE_PAGES);
    assert(erase->Banks == FLASH_BANK_1);
    assert(erase->NbPages == 1U);
    if (erase_result != HAL_OK) {
        *page_error = erase->Page;
        return erase_result;
    }
    memset((void *)(uintptr_t)(BOOT_FLASH_BASE_ADDRESS +
                               erase->Page * BOOT_FLASH_PAGE_SIZE),
           0xFF, BOOT_FLASH_PAGE_SIZE);
    *page_error = UINT32_MAX;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_FLASH_Program(uint32_t type, uint32_t address, uint64_t data)
{
    uint8_t *destination = (uint8_t *)(uintptr_t)address;
    unsigned int index;

    ++program_calls;
    assert(type == FLASH_TYPEPROGRAM_DOUBLEWORD);
    if (program_result != HAL_OK) {
        return program_result;
    }
    for (index = 0U; index < BOOT_FLASH_PROGRAM_UNIT; ++index) {
        destination[index] = (uint8_t)(data >> (index * 8U));
    }
    if (corrupt_program) {
        destination[0] ^= 1U;
    }
    return HAL_OK;
}

uint32_t HAL_FLASH_GetError(void) { return mock_error; }

static void *map_simulated_flash(void)
{
#ifdef _WIN32
    return VirtualAlloc((void *)(uintptr_t)BOOT_FLASH_BASE_ADDRESS,
                        FLASH_TOTAL_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
    void *result = mmap((void *)(uintptr_t)BOOT_FLASH_BASE_ADDRESS,
                        FLASH_TOTAL_SIZE, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    return (result == MAP_FAILED) ? NULL : result;
#endif
}

static void test_ranges_and_context(void)
{
    boot_flash_diagnostics_t before = boot_flash_get_diagnostics();
    uint8_t byte = 0U;

    assert(before.state == BOOT_FLASH_DIAG_NO_OPERATION);
    assert(boot_flash_validate_range(BOOT_FLASH_BASE_ADDRESS, FLASH_TOTAL_SIZE) == BOOT_FLASH_OK);
    assert(boot_flash_validate_range(BOOT_FLASH_END_ADDRESS, 0U) == BOOT_FLASH_OK);
    assert(boot_flash_validate_range(BOOT_FLASH_END_ADDRESS, 1U) == BOOT_FLASH_ERR_RANGE);
    assert(boot_flash_validate_range(UINT32_MAX, SIZE_MAX) == BOOT_FLASH_ERR_RANGE);
    assert(boot_flash_validate_program_range(BOOT_FLASH_PROTECTED_END - 8U, 8U) ==
           BOOT_FLASH_ERR_PROTECTED);
    assert(boot_flash_validate_program_range(BOOT_FLASH_PROTECTED_END, 8U) == BOOT_FLASH_OK);
    assert(boot_flash_validate_program_range(BOOT_FLASH_PROTECTED_END + 1U, 8U) ==
           BOOT_FLASH_ERR_ALIGNMENT);
    assert(boot_flash_validate_program_range(BOOT_FLASH_PROTECTED_END, 7U) ==
           BOOT_FLASH_ERR_ALIGNMENT);

    mock_primask = 1U;
    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) ==
           BOOT_FLASH_ERR_INTERRUPTS_DISABLED);
    assert(mock_primask == 1U);
    assert(boot_flash_read(BOOT_FLASH_BASE_ADDRESS, &byte, 1U) == BOOT_FLASH_OK);
    assert(mock_primask == 1U);
    mock_primask = 0U;
    mock_ipsr = 1U;
    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) == BOOT_FLASH_ERR_CONTEXT);
    mock_ipsr = 0U;
    assert(unlock_calls == 0U);
    assert(boot_flash_get_diagnostics().state == BOOT_FLASH_DIAG_NO_OPERATION);

    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END - BOOT_FLASH_PAGE_SIZE) ==
           BOOT_FLASH_ERR_PROTECTED);
    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END + 1U) ==
           BOOT_FLASH_ERR_ALIGNMENT);
    assert(unlock_calls == 0U);
}

static void test_erase_and_diagnostics(void)
{
    boot_flash_diagnostics_t diagnostics;
    uint8_t *page = (uint8_t *)(uintptr_t)BOOT_FLASH_PROTECTED_END;

    memset(page, 0U, BOOT_FLASH_PAGE_SIZE);
    check_contention = true;
    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) == BOOT_FLASH_OK);
    check_contention = false;
    diagnostics = boot_flash_get_diagnostics();
    assert(diagnostics.state == BOOT_FLASH_DIAG_COMPLETED);
    assert(diagnostics.result == BOOT_FLASH_OK);
    assert(diagnostics.lock_attempted && diagnostics.lock_status == HAL_OK);
    assert(page[0] == 0xFFU && page[BOOT_FLASH_PAGE_SIZE - 1U] == 0xFFU);

    erase_result = HAL_ERROR;
    lock_result = HAL_ERROR;
    mock_error = 0x42U;
    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) == BOOT_FLASH_ERR_ERASE);
    diagnostics = boot_flash_get_diagnostics();
    assert(diagnostics.result == BOOT_FLASH_ERR_ERASE);
    assert(diagnostics.hal_status == HAL_ERROR);
    assert(diagnostics.hal_error_code_valid && diagnostics.hal_error_code == 0x42U);
    assert(diagnostics.page_error == 6U);
    assert(diagnostics.lock_attempted && diagnostics.lock_status == HAL_ERROR);

    erase_result = HAL_BUSY;
    lock_result = HAL_OK;
    mock_error = 0x99U;
    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) == BOOT_FLASH_ERR_HAL_BUSY);
    diagnostics = boot_flash_get_diagnostics();
    assert(diagnostics.hal_status == HAL_BUSY && !diagnostics.hal_error_code_valid);

    erase_result = HAL_OK;
    unlock_result = HAL_ERROR;
    lock_result = HAL_ERROR;
    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) == BOOT_FLASH_ERR_UNLOCK);
    diagnostics = boot_flash_get_diagnostics();
    assert(diagnostics.hal_status == HAL_ERROR && diagnostics.lock_status == HAL_ERROR);
    assert(diagnostics.lock_attempted);
    unlock_result = HAL_OK;
    lock_result = HAL_OK;
}

static void test_program_and_readback(void)
{
    uint8_t data[17] = {0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U,
                        9U, 10U, 11U, 12U, 13U, 14U, 15U, 16U};
    uint8_t readback[16];
    uint8_t *page = (uint8_t *)(uintptr_t)BOOT_FLASH_PROTECTED_END;
    boot_flash_diagnostics_t diagnostics;
    unsigned int count;

    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) == BOOT_FLASH_OK);
    assert(boot_flash_program(BOOT_FLASH_PROTECTED_END, data + 1U, 16U) == BOOT_FLASH_OK);
    assert(boot_flash_read(BOOT_FLASH_PROTECTED_END, readback, sizeof(readback)) == BOOT_FLASH_OK);
    assert(memcmp(readback, data + 1U, sizeof(readback)) == 0);
    assert(boot_flash_verify(BOOT_FLASH_PROTECTED_END, data + 1U, 16U) == BOOT_FLASH_OK);
    count = unlock_calls;
    assert(boot_flash_program(BOOT_FLASH_PROTECTED_END, data + 1U, 16U) ==
           BOOT_FLASH_ERR_NOT_ERASED);
    assert(unlock_calls == count);

    assert(boot_flash_erase_page(BOOT_FLASH_PROTECTED_END) == BOOT_FLASH_OK);
    program_result = HAL_ERROR;
    lock_result = HAL_ERROR;
    mock_error = 0x55U;
    assert(boot_flash_program(BOOT_FLASH_PROTECTED_END, data + 1U, 8U) ==
           BOOT_FLASH_ERR_PROGRAM);
    diagnostics = boot_flash_get_diagnostics();
    assert(diagnostics.hal_error_code_valid && diagnostics.hal_error_code == 0x55U);
    assert(diagnostics.lock_status == HAL_ERROR);

    program_result = HAL_OK;
    lock_result = HAL_ERROR;
    assert(boot_flash_program(BOOT_FLASH_PROTECTED_END, data + 1U, 8U) == BOOT_FLASH_ERR_LOCK);
    assert(boot_flash_get_diagnostics().lock_status == HAL_ERROR);

    memset(page, 0xFF, BOOT_FLASH_PAGE_SIZE);
    lock_result = HAL_OK;
    corrupt_program = true;
    assert(boot_flash_program(BOOT_FLASH_PROTECTED_END, data + 1U, 8U) ==
           BOOT_FLASH_ERR_VERIFY);
    corrupt_program = false;
}

int main(void)
{
    void *flash = map_simulated_flash();

    if (flash != (void *)(uintptr_t)BOOT_FLASH_BASE_ADDRESS) {
        fputs("Could not map simulated Flash address\n", stderr);
        return 2;
    }
    memset(flash, 0xFF, FLASH_TOTAL_SIZE);
    test_ranges_and_context();
    test_erase_and_diagnostics();
    test_program_and_readback();
    assert(mock_primask == 0U);
    assert(erase_calls > 0U && program_calls > 0U && lock_calls > 0U);
#ifdef _WIN32
    assert(VirtualFree(flash, 0U, MEM_RELEASE));
#else
    assert(munmap(flash, FLASH_TOTAL_SIZE) == 0);
#endif
    puts("boot_flash mock tests passed");
    return 0;
}