# STM32G070RB Shared Flash Driver — Hardware Test Procedure

## Scope and Safety

This procedure validates the shared Flash driver only.

Execution-safety warning: successful erase, programming, and readback do not validate Flash execution behavior during erase or programming, interrupt behavior, power-loss recovery, or watchdog behavior. A successful result does not establish OTA readiness.

The only destructive test region is Slot B page 33:

- Page: 33
- Start address: `0x08010800`
- End address, exclusive: `0x08011000`
- Size: 2048 bytes

**Stop before testing unless the complete sacrificial page backup has been saved.** Page erase permanently removes all contents currently at `0x08010800–0x08010FFF`.

No test in this procedure:

- Erases or programs the bootloader region `0x08000000–0x08002FFF`.
- Erases or programs Slot A `0x08003000–0x080107FF`.
- Erases or programs Slot B outside the sacrificial page `0x08011000–0x0801DFFF`.
- Erases or programs Scratch `0x0801E000–0x0801E7FF`, Journal `0x0801E800–0x0801EFFF`, Metadata `0x0801F000–0x0801F7FF`, or Device Configuration `0x0801F800–0x0801FFFF`.
- Runs automatically during bootloader startup.
- Uses a UART command or automatic test trigger.

## Required tools

- A powered STM32G070RB target with SWD/ST-LINK access.
- STM32CubeProgrammer or a debugger memory-read/write interface.
- A UART terminal on USART2 at 115200 baud, 8-N-1.
- A verified valid Slot A application and firmware package backup.
- The shared driver test entry function or temporary manually invoked test code in the debugger, if the test is not executed with CubeProgrammer memory operations.

The shared driver is not invoked automatically. Hardware operations must be triggered only by an explicit test entry or debugger action.

## Diagnostics

The shared driver provides:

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

Diagnostic APIs:

- `flash_driver_get_last_page_error()`
- `flash_driver_get_last_hal_error()`
- `flash_driver_is_locked()`
- `flash_driver_get_last_lock_failed()`

Record each returned status and diagnostic value in the test log.

## Test Method Categories

### A. Shared Flash driver API tests

These tests call functions in `Common/flash/flash_driver.c` through a temporary manually invoked test entry or debugger expression:

- `flash_driver_is_erased()`
- `flash_driver_erase_page()`
- `flash_driver_erase_range()`
- `flash_driver_program()`
- `flash_driver_verify()`
- `flash_driver_read()`
- Alignment and protected-region checks
- Lock and diagnostic APIs

These calls require no UART test command and must not run automatically during startup. The test entry remains explicitly controlled by the debugger or a temporary test build.

### B. Direct STM32CubeProgrammer or debugger tests

These operations are independent of the shared driver APIs:

- Read and save exactly 2048 bytes from `0x08010800`.
- Read Flash contents for verification.
- Inspect `FLASH_CR_LOCK` and HAL status if the debugger exposes them.
- Restore the exact saved 2048-byte image after testing.

Use STM32CubeProgrammer GUI memory operations or debugger memory operations only. Do not assume or invent command-line syntax. Direct operations must also be limited to page 33.

These categories must not be combined into one pass/fail result. Record API status separately from direct readback or restore results.

## Test 1 — Backup and initial read

### Precondition

- Slot A firmware is valid and recoverable.
- The sacrificial page is not known to contain required firmware data.
- The complete 2048-byte page has been backed up to the host.

### Operation

1. Read exactly 2048 bytes starting at `0x08010800` using STM32CubeProgrammer GUI memory read or the debugger.
2. Save the original data as a unique binary backup file without adding an offset header or text conversion.
3. Confirm the host file size is exactly 2048 bytes.
4. Calculate and record the SHA-256 checksum of the original backup file.
5. Do not modify or overwrite the original backup file.

A host SHA-256 command may be used for checksum calculation, but it does not perform a Flash operation:

```powershell
Get-FileHash .\slot-b-page33-original.bin -Algorithm SHA256
```

### Expected result

- The backup has exactly 2048 bytes.
- The SHA-256 checksum is recorded with the backup filename.
- The original backup remains unchanged throughout testing.

### Pass/fail

- PASS: complete backup captured, file size is exactly 2048 bytes, and SHA-256 is recorded.
- FAIL: backup is missing, truncated, text-converted, overwritten, or not preserved.

## Test 2 — Initial lock-state inspection

### Precondition

- Target is reset and bootloader startup is complete.
- No Flash operation is active.

### Operation

Inspect `flash_driver_is_locked()` and record the value.

### Expected result

- Flash should normally be locked in the idle state.
- The result must be `true` for locked state and `false` if explicitly unlocked.

### Pass/fail

- PASS: result matches the actual `FLASH_CR_LOCK` state.
- FAIL: `flash_driver_is_locked()` disagrees with the hardware register or returns stale state.

## Test 3 — Check erased state

### Precondition

- Complete page backup exists.

### Operation

Call:

```c
bool erased;
flash_status_t status = flash_driver_is_erased(0x08010800, 2048, &erased);
```

### Expected result

- `status == FLASH_STATUS_OK`
- `erased == true` only if every byte is `0xFF`.

### Pass/fail

- PASS: the returned state matches direct memory contents.
- FAIL: erased state disagrees with readback.

## Test 4 — Erase sacrificial page

### Precondition

- Page backup is complete and validated.
- The page is known to be sacrificial.

### Operation

Call:

```c
flash_status_t status = flash_driver_erase_page(0x08010800);
```

### Expected result

- `status == FLASH_STATUS_OK`
- `flash_driver_get_last_page_error()` is `0xFFFFFFFF` or HAL-defined success indication.
- `flash_driver_is_locked()` reports locked after return.
- Every byte in `0x08010800–0x08010FFF` is `0xFF`.

### Pass/fail

- PASS: only the target page is erased and the page readback is entirely `0xFF`.
- FAIL: another page changes, an error occurs, or Flash remains unlocked.

## Test 5 — Double-word programming

### Precondition

- Page erase test has passed.
- The page contains only `0xFF` bytes.

### Operation

Program this eight-byte pattern at `0x08010800`:

```text
0x1122334455667788
```

Call:

```c
uint64_t pattern = UINT64_C(0x1122334455667788);
flash_status_t status = flash_driver_program(0x08010800, &pattern, 8);
```

### Expected result

- `status == FLASH_STATUS_OK`
- Eight-byte readback equals `0x1122334455667788`.
- `flash_driver_verify()` succeeds for the same address and data.
- Flash is locked after return.

### Pass/fail

- PASS: both readback and verify match.
- FAIL: mismatch, HAL error, lock failure, or timeout.

## Test 6 — Attempted programming without erase

### Precondition

- One 8-byte double word is already programmed at `0x08010800`.

### Operation

Attempt to program a different pattern into the same address:

```text
0xA5A55A5AF0F00F0F
```

### Expected result

- `FLASH_STATUS_ERROR_NOT_ERASED`
- Original programmed bytes remain unchanged.
- Flash is not left unlocked.

### Pass/fail

- PASS: original pattern remains unchanged and status is not-erased.
- FAIL: data changes or Flash remains unlocked.

## Test 7 — Misaligned address rejection

### Operation

Attempt:

```c
flash_status_t erase_status = flash_driver_erase_page(0x08010804);
```

and:

```c
uint64_t pattern = UINT64_C(0x1122334455667788);
flash_status_t program_status = flash_driver_program(0x08010804, &pattern, 8);
```

### Expected result

- Erase status: `FLASH_STATUS_ERROR_ALIGNMENT`.
- Program status: `FLASH_STATUS_ERROR_ALIGNMENT`.
- Neither operation reaches HAL erase/program.
- Flash remains locked.

### Pass/fail

- PASS: both operations are rejected before HAL calls.
- FAIL: an erase or program operation starts or data changes.

## Test 8 — Invalid-length rejection

### Operation

Attempt a 7-byte program call and an unaligned erase range.

### Expected result

- Program status: `FLASH_STATUS_ERROR_INVALID_PARAM`.
- Erase status: `FLASH_STATUS_ERROR_ALIGNMENT`.
- No Flash data changes.

## Test 9 — Bootloader protection

### Operation

Attempt erase and program operations that overlap:

- `0x08000000`
- `0x08002FF8`
- A range crossing `0x08003000`

### Expected result

- `FLASH_STATUS_ERROR_PROTECTED`.
- No HAL unlock or erase/program call occurs.
- Bootloader and Slot A remain unchanged.
- Flash remains locked.

### Pass/fail

- PASS: no protected address is modified.
- FAIL: any bootloader or Slot A content changes.

## Test 10 — Address outside Flash

### Operation

Attempt read/erase/program operations outside `0x08000000–0x0801FFFF`.

### Expected result

- `FLASH_STATUS_ERROR_ADDRESS` or `FLASH_STATUS_ERROR_INVALID_PARAM` as appropriate.
- No operation reaches HAL Flash programming or erase.

## Test 11 — Power-cycle persistence

### Precondition

- Double-word pattern is programmed and verified.

### Operation

1. Record UART or debugger readback.
2. Power-cycle the board or reset it according to the test setup.
3. Read `0x08010800` again.

### Expected result

- The eight-byte pattern persists after reset/power cycle.
- The bootloader and application remain able to start if a valid image remains in Slot A.

### Pass/fail

- PASS: pattern persists and Slot A boots normally.
- FAIL: pattern disappears or Slot A is corrupted.

## Test 12 — Restore sacrificial page

### Preconditions

- The original 2048-byte backup file is unchanged and available.
- Its recorded SHA-256 checksum matches the file before restoration.
- The restoration target is exactly `0x08010800–0x08010FFF`.

### Operation

1. Erase only page 33 at `0x08010800` using the shared API or an explicit direct debugger/CubeProgrammer operation.
2. Verify all exactly 2048 bytes in `0x08010800–0x08010FFF` are `0xFF`.
3. Program the saved 2048-byte backup at `0x08010800` through the appropriate direct hardware operation or temporary test entry.
4. Read exactly 2048 bytes from `0x08010800` back to a host file.
5. Compare the restored host file byte-for-byte against the original backup.
6. Calculate SHA-256 for the restored host file and compare it with the original backup checksum.

Do not restore by adding a text offset header or by programming only a portion of the backup.

### Pass/fail

- PASS: restored file size is exactly 2048 bytes, byte-for-byte readback matches the original backup, and SHA-256 checksums match.
- FAIL: restoration is truncated, mismatched, or changes any bytes outside the target page.

## Final test log format

Record at least:

```text
Test:
Address:
Length:
Requested operation:
Return status:
PageError:
HAL error:
Lock state:
Lock cleanup failed:
Before data:
After data:
Result:
Notes:
```

## Stop conditions

Stop immediately and restore or seek approval if:

- Slot A changes.
- Bootloader flash changes.
- The target page contains unexpected required data.
- `flash_driver_get_last_lock_failed()` reports failure.
- HAL error flags remain set after operation failure.
- UART communication or board reset becomes unreliable.
