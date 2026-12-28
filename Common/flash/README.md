# Shared STM32G070RB Flash Driver

## Purpose

`flash_driver.c` is a reusable internal-Flash hardware abstraction for STM32G070RB projects. It contains only physical Flash operations and status reporting; it does not implement OTA, swap, journal, metadata, or boot decision logic.

The module can be reused by the bootloader and by a future application. Each project is responsible for defining its own region access policy.

## Hardware Constraints

- Internal Flash: 128 KB.
- Flash base: `0x08000000`.
- Flash end: `0x08020000`, exclusive.
- Page size: 2048 bytes.
- Double-word programming unit: 8 bytes.
- SRAM: 36 KB.
- One-bank STM32G070 Flash erase/program operations are used.
- `FLASH_TYPEPROGRAM_DOUBLEWORD` is used for programming.
- Page erase is used through `HAL_FLASHEx_Erase()`.
- Mass erase is never used.
- Option bytes and protection configuration are never modified.

## API

- `flash_driver_read()` - reads arbitrary in-range bytes.
- `flash_driver_erase_page()` - erases one 2048-byte page.
- `flash_driver_erase_range()` - erases one or more complete pages.
- `flash_driver_program()` - programs complete 8-byte double words to erased memory.
- `flash_driver_verify()` - compares Flash contents with a source buffer.
- `flash_driver_is_erased()` - checks whether a range contains only `0xFF` bytes.

### Status Codes

- `FLASH_STATUS_OK`
- `FLASH_STATUS_ERROR_INVALID_PARAM`
- `FLASH_STATUS_ERROR_ADDRESS`
- `FLASH_STATUS_ERROR_ALIGNMENT`
- `FLASH_STATUS_ERROR_PROTECTED`
- `FLASH_STATUS_ERROR_NOT_ERASED`
- `FLASH_STATUS_ERROR_HAL`
- `FLASH_STATUS_ERROR_TIMEOUT`
- `FLASH_STATUS_ERROR_VERIFY`
- `FLASH_STATUS_ERROR_LOCK`

Diagnostic APIs describe the latest public operation, including any lock cleanup performed by that operation:

- `flash_driver_get_last_page_error()` returns the page index reported by HAL page erase, or `0xFFFFFFFF` when unavailable.
- `flash_driver_get_last_hal_error()` returns recent HAL Flash error flags.
- `flash_driver_is_locked()` reports the current Flash control-lock state.
- `flash_driver_get_last_lock_failed()` reports whether the latest lock cleanup failed.

The shared driver rejects erase and program ranges overlapping `0x08000000–0x08002FFF` before any Flash unlock or HAL operation.

## Address and Alignment Rules

- Read addresses and lengths must fit completely inside internal Flash.
- Erase addresses must be page-aligned.
- Erase lengths must be multiples of 2048 bytes.
- Programming addresses must be 8-byte aligned.
- Programming lengths must be multiples of 8 bytes.
- Every destination double word must already contain only `0xFF` before programming.
- No address or length arithmetic may overflow the 32-bit address space.

## Flash Locking

All erase and program operations unlock Flash for the operation and lock it on every operation exit. HAL timeout and error paths also attempt to lock Flash. Status flags are checked and cleared around operations.

## Access Policy

The shared driver enforces physical Flash boundaries, alignment rules, and protection of the bootloader region `0x08000000–0x08002FFF`. It does not choose future application-region policies.

For the bootloader project:

| Region | Bootloader access |
|---|---|
| Bootloader | Read only |
| Slot A | Read only |
| Slot B | Read, erase, and program |
| Scratch | Read only |
| Journal | Read only |
| Metadata | Read only |
| Device configuration | Read only |

A bootloader wrapper or policy layer must enforce these region rules before calling the shared driver. The generic driver deliberately does not hardcode that policy so a future application can allow OTA writes to Slot B.

## CubeIDE Integration

Add `Common/flash/flash_driver.c` to the project source list and add `Common/flash/` to the compiler include path. The project should use a repository-relative linked source folder rather than copying or duplicating the implementation.

The existing project-local `.cproject` and `.project` files can use a linked resource and source entry. The linker script and Flash memory layout remain unchanged.

## Flash Busy and Execution Safety

The installed HAL implementation waits for Flash operations using `FLASH_WaitForLastOperation()` with the HAL timeout value and clears/returns Flash error flags. The HAL and hardware remain responsible for the low-level busy state while erase/program procedures execute.

The local source does not include a STM32G070 reference-manual PDF or a complete clock-frequency-dependent timing analysis. Therefore, this module does **not** claim a resolved OTA execution-safety analysis.

Before OTA use, verify the following on the target:

- Whether an erase or program stalls instruction fetch from internal Flash.
- Whether interrupt vector fetches or Cortex-M0+ execution are affected.
- Whether the application must execute erase/program routines from SRAM.
- Whether interrupts must be disabled or reset to a safe exception state during operations.
- Whether watchdog and low-power modes require special handling.

Do not enable OTA writes until these points are resolved with the STM32G070 reference manual and actual hardware testing.

## Hardware Test Procedure

Use only a sacrificial page with no required firmware. Initially use Slot B page 0:

- Address: `0x08010800`
- Size: 2048 bytes

Recommended sequence:

1. Read and identify existing data.
2. Confirm the page can be treated as sacrificial.
3. Erase one page.
4. Verify all bytes are `0xFF`.
5. Program double-word patterns such as `0x1122334455667788`.
6. Program additional patterns such as `0xA5A55A5AF0F00F0F`.
7. Read back and verify.
8. Attempt to program a second value into the same double word and confirm `FLASH_STATUS_ERROR_NOT_ERASED`.
9. Reject misaligned addresses and lengths.
10. Reject bootloader, option-byte, and out-of-range operations at policy level.
11. Confirm lock state after every success and failure.
12. Power-cycle and confirm persistence.

Do not run destructive tests in normal startup or reset paths. Do not erase Slot A or the bootloader region.

## Lock Cleanup Diagnostics

When an erase or program operation fails, the original operation status and HAL error flags are preserved while lock cleanup is reported separately. A lock cleanup failure does not replace the original timeout or HAL failure.
