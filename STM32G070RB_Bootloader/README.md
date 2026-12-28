# STM32G070RB CRC Bootloader

## A. Project Overview

- MCU: STM32G070RB.
- Development environment: STM32CubeIDE.
- Toolchain: ARM GNU Toolchain.
- Implementation language: C.
- Framework: STM32 HAL and Cortex-M CMSIS.
- Storage: internal Flash only.
- Initial validation mechanism: CRC-32/ISO-HDLC.

The bootloader and application share the STM32G070RB's 128 KB internal Flash. The bootloader occupies the lower 12 KB and transfers execution only to a validated application image in Slot A.

CRC-32 is used for accidental-corruption detection. It is not cryptographic authentication and does not provide firmware authenticity or malicious-modification protection.

## B. Flash Memory Layout

| Region | Start | End | Size | Pages |
|---|---:|---:|---:|---:|
| Bootloader | `0x08000000` | `0x08002FFF` | 12 KB | 0–5 |
| Slot A | `0x08003000` | `0x080107FF` | 54 KB | 6–32 |
| Slot B | `0x08010800` | `0x0801DFFF` | 54 KB | 33–59 |
| Scratch | `0x0801E000` | `0x0801E7FF` | 2 KB | 60 |
| Swap journal | `0x0801E800` | `0x0801EFFF` | 2 KB | 61 |
| Metadata | `0x0801F000` | `0x0801F7FF` | 2 KB | 62 |
| Device configuration | `0x0801F800` | `0x0801FFFF` | 2 KB | 63 |

- Total internal Flash: 128 KB.
- Flash page size: 2 KB.
- Slot size: 54 KB, or 27 pages.
- Header size: 512 bytes.
- Maximum application payload: 48 KB.
- Slot A application execution address: `0x08003200`.
- Slot B is reserved for staged-update use.
- Slot B images must be linked for `0x08003200` because they are staged for later use in Slot A.
- The bootloader does not execute Slot B directly.

The memory layout is defined centrally in `Core/Inc/boot_config.h` and checked by compile-time assertions.

## C. Firmware Image Format

A complete package consists of a 512-byte header followed by the raw application binary.

| Offset | Size | Field |
|---:|---:|---|
| `0x000` | 4 | Magic: ASCII `FWMG` |
| `0x004` | 2 | Header version; little-endian `1` |
| `0x006` | 2 | Header size; little-endian `512` |
| `0x008` | 4 | Application payload size; little-endian |
| `0x00C` | 4 | Firmware version; little-endian |
| `0x010` | 4 | Application CRC-32; little-endian |
| `0x014` | 488 | Reserved bytes initialized to `0xFF` |
| `0x1FC` | 4 | Header CRC-32; little-endian |

### CRC-32 parameters

- Normal polynomial: `0x04C11DB7`.
- Reflected polynomial: `0xEDB88320`.
- Initial value: `0xFFFFFFFF`.
- Final XOR: `0xFFFFFFFF`.
- Header CRC: bytes 0 through 507, excluding the header CRC field.
- Application CRC: exactly `image_size` bytes beginning at the application offset of `0x200` in the selected slot.
- Header and application fields are parsed byte-wise and interpreted in little-endian form.

The known-answer test is `crc32("123456789") == 0xCBF43926`.

## D. Image Validation

`boot_image_validate_slot()` currently implements the following checks:

- Slot address is exactly Slot A or Slot B.
- The first four bytes contain `FWMG`.
- Header version is supported.
- Header size equals 512.
- Image size is at least 8 bytes and no larger than 48 KB.
- Header and application fit within the selected slot.
- Reserved header bytes are `0xFF`.
- Header CRC is valid.
- Application CRC is valid for the exact payload length.
- Initial MSP is within SRAM bounds and 8-byte aligned.
- Reset vector has bit 0 set.
- Reset handler, after clearing bit 0, is inside the application payload addressed relative to `0x08003200`.

Slot B may be validated as staged firmware, but the bootloader never branches to it directly.

## E. Application Handover

Before jumping to Slot A, the bootloader:

1. Calls `boot_image_validate_slot(SLOT_A_BASE)`.
2. Reads the initial MSP and reset vector.
3. Rechecks MSP, Thumb bit, and reset-handler range.
4. Disables interrupts.
5. Stops SysTick.
6. Deinitializes bootloader UART and GPIO resources.
7. Calls HAL deinitialization.
8. Clears NVIC enable and pending interrupt state.
9. Sets `SCB->VTOR` to `0x08003200`.
10. Executes DSB and ISB barriers.
11. Sets the application MSP.
12. Branches to the original reset vector with its Thumb bit preserved.

A failed validation returns to the bootloader recovery loop. Slot B is not executable in the current implementation.

Application startup and PA5 LED operation have been verified on STM32G070RB hardware.

## F. UART Logging

- Interface: USART2.
- Baud: 115200.
- Word length: 8 data bits.
- Parity: None.
- Stop bits: 1.
- Transmission: blocking `HAL_UART_Transmit()`.
- Timeout: 100 ms.
- Log levels: INFO, WARN, ERROR.
- Hexadecimal support: fixed 32-bit `0xXXXXXXXX` formatting.
- Terminator: CRLF.
- No `printf`, dynamic allocation, DMA, or RTOS dependency is required.

## G. Hardware Testing Results

Successful application handover:

```text
[INFO] Bootloader startup
[INFO] HAL initialized
[INFO] System clock initialized
[INFO] GPIO initialized
[INFO] USART2 initialized at 115200 8N1
[INFO] Validating Slot A image
[INFO] Slot A validation successful
[INFO] Image size: 0x000016A0
[INFO] Application vector: 0x08003200
[INFO] Initial MSP: 0x20009000
[INFO] Reset vector: 0x08003691
[INFO] Handover to Slot A starting
[APP] Application started
[APP] VTOR=0x08003200
[APP] LED PA5 toggle loop starting
```

Application CRC corruption test:

```text
[INFO] Validating Slot A image
[ERROR] Slot A validation: application CRC mismatch
[ERROR] Slot A image rejected
[WARN] Staying in bootloader recovery mode
```

The corrupted application was rejected and the bootloader did not transfer control to it.

## H. Build Instructions

### Open and build

1. Open STM32CubeIDE.
2. Import or open the `STM32G070RB_Bootloader` project.
3. Verify the target is `STM32G070RBTx`.
4. Build the **Release** configuration.

The project linker script is `STM32G070RBTX_FLASH.ld` and places the bootloader at Flash origin `0x08000000` with length 12 KB.

The CubeIDE release configuration creates the project ELF as `Release/BL_STMG070.elf`. The project also contains HEX and BIN converter configuration. A successful build may produce:

```text
Release/BL_STMG070.elf
Release/BL_STMG070.hex
Release/BL_STMG070.bin
Release/BL_STMG070.map
```

Exact generated products are controlled by the STM32CubeIDE post-build and converter configuration.

### Command-line build with STM32CubeIDE make tools

On Windows, build the Release configuration from the repository root with the make executable packaged by STM32CubeIDE:

```powershell
Set-Location "F:\workspace\stm_ws\STM32-CustomBootloader\STM32G070RB_Bootloader"
$make = Get-ChildItem "C:\ST\STM32CubeIDE_1.16.1\STM32CubeIDE\plugins" -Filter make.exe -Recurse |
        Sort-Object FullName -Descending |
        Select-Object -First 1 -ExpandProperty FullName
& $make -C Release clean all
```

For a shorter build after the generated Release makefiles are already populated:

```powershell
& $make -C Release all
```

The build should generate `Release/BL_STMG070.elf`, `Release/BL_STMG070.map`, and `Release/BL_STMG070.list`. The successful current build reports approximately:

```text
text    data     bss     dec     hex filename
9968       0    1748   11716    2dc4 BL_STMG070.elf
```

### Generate a firmware package

Run from the directory containing `Tools/firmware_package.py`:

```powershell
python Tools/firmware_package.py <application.bin> --firmware-version 1 --verify
```

Supported arguments:

- Positional input: raw application `.bin` file.
- `-o`, `--output`: output package path.
- `-v`, `--firmware-version`: 32-bit firmware version field.
- `--verify`: verify the package before writing and print package verification status.

Default output name:

```text
<input-stem>_slot.bin
```

The output package contains the 512-byte header followed by the application payload and should be downloaded to Slot A base `0x08003000`.

### STM32CubeProgrammer

1. Connect an ST-LINK or another supported programmer through SWD.
2. Open STM32CubeProgrammer and connect to the NUCLEO-G070RB.
3. Download the generated Slot-A package to address `0x08003000`.
4. Reset the board.
5. Connect the USART2 TX and ground to a USB-UART adapter configured for 115200, 8-N-1.

Example CLI form:

```powershell
STM32_Programmer_CLI.exe -c port=SWD -w <Slot-A-package.bin> 0x08003000 -v -rst
```

Use the exact executable path installed on the host. Do not use a full-chip erase unless a separate erase/recovery procedure explicitly requires it.

## I. Current Implementation Status

### Implemented and hardware tested

- Bootloader startup.
- USART2 logging.
- 512-byte header generation and parsing.
- Header CRC and application CRC validation.
- Initial MSP and reset-vector validation.
- Slot A image validation.
- Slot B validation using Slot A execution-address rules.
- Application handover to `0x08003200`.
- Successful application startup and PA5 LED operation.
- Application CRC corruption rejection.

### Not yet implemented

- Internal Flash erase/program/read-verification driver.
- Slot B firmware staging.
- Scratch-based page swap.
- Persistent swap journal.
- Power-failure recovery.
- Rollback mechanism.
- Anti-rollback protection.
- SHA-256 verification.
- Ed25519 signatures.
- Secure boot.

## J. Future Development Roadmap

1. Internal Flash abstraction and programming driver.
2. Verified erase/read/program operations.
3. Slot B staging.
4. Scratch-based page swap.
5. Persistent journal and deterministic reset recovery.
6. Rollback and anti-rollback lifecycle.
7. SHA-256 and digital signature evaluation after the CRC-only stage is complete.

## Shared Flash Module

The reusable STM32G070RB Flash hardware driver is maintained outside the bootloader project at:

```text
Common/flash/
├── flash_driver.h
├── flash_driver.c
└── README.md
```

The STM32CubeIDE bootloader links `flash_driver.c` through a repository-relative linked source folder. The shared module is physical hardware access only; project-specific access policy remains outside the generic driver.

For the bootloader, the policy is:

| Region | Access |
|---|---|
| Bootloader | Read only |
| Slot A | Read only |
| Slot B | Read, erase and program |
| Scratch | Read only |
| Journal | Read only |
| Metadata | Read only |
| Device configuration | Read only |

This policy is documentation for future integration; no OTA or swap implementation is enabled by the shared module in this task.