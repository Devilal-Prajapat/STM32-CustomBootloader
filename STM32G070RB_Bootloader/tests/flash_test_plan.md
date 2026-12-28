# STM32G070RB Standalone Flash Driver Test Plan

## Scope

These tests exercise `Common/flash/flash_driver.c` only. They are destructive and must be run manually.

The bootloader must never call these test routines automatically during startup or reset.

The sacrificial test page is Slot B page 0:

- Address: `0x08010800`
- Page size: 2048 bytes
- This page must contain no required firmware, package, or recovery data before testing.

Do not use Slot A or the bootloader region (`0x08000000–0x08002FFF`).

## Test Patterns

- `0x1122334455667788`
- `0xA5A55A5AF0F00F0F`
- `0xFFFFFFFFFFFFFFFF`

## 1. Read Test

1. Call `flash_driver_read()` at `0x08010800` for 64 bytes.
2. Confirm `FLASH_STATUS_OK`.
3. Compare the returned bytes with direct Flash contents.
4. Reject `NULL` destination and zero-length reads.

## 2. Erased-Page Test

1. Call `flash_driver_is_erased(0x08010800, 2048, &erased)` after erase.
2. Confirm `FLASH_STATUS_OK` and `erased == true`.
3. Program one known double word and repeat the test.
4. Confirm `erased == false`.

## 3. Page Erase Test

1. Call `flash_driver_erase_page(0x08010800)`.
2. Confirm `FLASH_STATUS_OK`.
3. Verify all 2048 bytes are `0xFF`.
4. Confirm only the target page is erased by comparing or noting a neighboring page's fingerprint.

## 4. Double-Word Programming Test

1. Erase the sacrificial page.
2. Program `0x1122334455667788` at `0x08010800`.
3. Confirm `FLASH_STATUS_OK`.
4. Read back and compare the complete 8-byte value.

## 5. Read-Back Verification

1. After programming, call `flash_driver_verify()` at the same address.
2. Confirm `FLASH_STATUS_OK`.
3. Modify a local expected buffer and confirm `FLASH_STATUS_ERROR_VERIFY`.

## 6. Multiple Double-Word Programming

1. Erase the sacrificial page.
2. Program `0x1122334455667788` at `0x08010800`.
3. Program `0xA5A55A5AF0F00F0F` at `0x08010808`.
4. Program `0xFFFFFFFFFFFFFFFF` at `0x08010810`.
5. Verify all three values and surrounding data.

## 7. Attempted Programming Without Erase

1. Erase the page and program `0x1122334455667788`.
2. Call `flash_driver_program()` again to write `0xA5A55A5AF0F00F0F` to the same address.
3. Confirm `FLASH_STATUS_ERROR_NOT_ERASED`.
4. Read back the original value and confirm it is unchanged.

## 8. Misaligned Address Rejection

1. Call `flash_driver_erase_page(0x08010804)` and confirm `FLASH_STATUS_ERROR_ALIGNMENT`.
2. Call `flash_driver_program(0x08010804, ...)` and confirm `FLASH_STATUS_ERROR_ALIGNMENT`.
3. Call `flash_driver_read(0x08010801, ...)` and confirm normal byte reads are accepted if the API does not require read alignment.

## 9. Invalid Length Rejection

1. Call `flash_driver_program()` with 7 bytes and confirm `FLASH_STATUS_ERROR_INVALID_PARAM`.
2. Call `flash_driver_erase_range()` with a length that is not 2048-byte aligned and confirm `FLASH_STATUS_ERROR_ALIGNMENT`.
3. Call APIs with `NULL` pointers and zero length and confirm parameter errors.

## 10. Address Outside Flash Rejection

1. Call each write API at `0x07FFFFFF`, page or address-aligned as appropriate.
2. Confirm `FLASH_STATUS_ERROR_ADDRESS` or `FLASH_STATUS_ERROR_INVALID_PARAM` based on the operation.
3. Call page erase at `0x08020000` and confirm an address or alignment rejection.

## 11. Bootloader Protection Test

1. Attempt erase at `0x08000000`.
2. Confirm `FLASH_STATUS_ERROR_PROTECTED`.
3. Attempt erase/program across the bootloader boundary starting in the bootloader and ending in Slot A.
4. Confirm protection rejection before HAL unlock or erase.
5. Attempt direct program at `0x08002FF8` with 8 bytes and confirm protection rejection.

## 12. Erase-Range Boundary Tests

1. Erase exactly one page at `0x08010800` and verify a neighboring page is unchanged.
2. Erase a two-page range `0x08010800–0x08010FFF` and verify both pages are erased.
3. Verify the page after `0x08011000` is unchanged.
4. Attempt an unaligned range start or length and confirm alignment rejection.
5. Attempt a range crossing `0x08020000` and confirm address rejection.

## 13. Flash Lock State

Before destructive testing:

- Record the initial lock state with `flash_driver_is_locked()` before any unlock/erase/program operation.

1. Call `flash_driver_is_locked()`
2. Confirm the result reflects the current Flash control-lock state.
3. Confirm no operation leaves Flash unlocked after success or failure.
4. Record `flash_driver_get_last_hal_error()`, `flash_driver_is_locked()`, and `flash_driver_get_last_lock_failed()` after every failure.

For successful and failed operations:

1. Start with Flash unlocked only by the driver operation.
2. After `flash_driver_erase_page()` or `flash_driver_program()` returns, confirm `HAL_FLASH_Lock()` state or the subsequent operation unlock/lock behavior is correct.
3. Repeat an erase/program after a previous failure.
4. Confirm no operation leaves Flash unlocked.

## 14. Power-Cycle Persistence

1. Erase the sacrificial page.
2. Program several recognizable patterns.
3. Verify them before reset.
4. Reset or power-cycle the board.
5. Read the sacrificial page and confirm the data remains unchanged.

## Diagnostic and Protection Checks

For protection, use `FLASH_STATUS_ERROR_PROTECTED` and confirm no HAL unlock or erase/program operation occurs. Check `flash_driver_get_last_page_error()`, `flash_driver_get_last_hal_error()`, `flash_driver_is_locked()`, and `flash_driver_get_last_lock_failed()` after failures.

## Recovery Procedure

After testing, erase the sacrificial Slot B page and restore all required Slot B data if it existed. Do not run these tests against a production Slot A image or bootloader page.
