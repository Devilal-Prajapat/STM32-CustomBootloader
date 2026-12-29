# STM32-CustomBootloader

Custom bootloader, OTA, serial-update, and firmware-validation experiments for STM32 microcontrollers.

## Repository Projects

### Historical STM32L073 Work

The original STM32L073 work remains preserved:

- `STM32L073_Bootloader` - STM32L073 bootloader project.
- `STM32L073_Application` - STM32L073 application project.
- `STM32L073_Sim800C` - SIM800C-related serial-update work, when present in repository history.
- `crc.c` - CRC utility source.
- `ota_update.h` - OTA update definitions and helpers.
- `packet_test.c` - Firmware packet test utility.

The STM32L073 material originated from the EmbeTronicX bootloader tutorial series:

- [EmbeTronicX bootloader tutorials](https://embetronicx.com/bootloader-tutorials/)
- [Video tutorial playlist](https://www.youtube.com/watch?v=jzo7z2gNBgg&list=PLArwqFvBIlwHRgPtsQAhgZavlp42qpkiG)

## STM32G070RB Signed Internal-Flash OTA

The STM32G070 implementation uses reusable code under `Common/` with STM32CubeIDE projects in the working workspace.

### Implemented Features

- STM32G070RB Cortex-M0+ support.
- Fixed 512-byte `FWMG` firmware package header.
- Version 2 signed package format.
- Header CRC-32 validation.
- Payload CRC-32 validation.
- Payload SHA-256 validation.
- P-256 ECDSA signature verification using uECC.
- Embedded public-key ID and public-key validation adapter.
- 48 KiB Slot A and Slot B application storage.
- Internal-Flash staging through UART.
- Address-aware application validation.
- Initial MSP validation.
- Reset-vector Thumb-bit validation.
- Reset-handler range validation.
- Application handover to `0x08006200`.
- Persistent update request and journal records.
- Update states: `PENDING`, `INSTALLING`, `TESTING`, and `SUCCESS`.
- Copy-based `Slot B -> Slot A` installation.
- Post-copy Slot-A validation before changing the journal to `TESTING`.
- Application confirmation support for `TESTING -> SUCCESS`.
- Compact USART2 diagnostics at 115200 baud.
- Signed package generation and UART upload tools.

### Flash Layout

| Region | Address | Size |
|---|---:|---:|
| Bootloader | `0x08000000` | 24 KiB |
| Slot A | `0x08006000` | 48 KiB |
| Slot B | `0x08012000` | 48 KiB |
| Scratch | `0x0801E000` | 2 KiB |
| Journal | `0x0801E800` | 2 KiB |
| Metadata | `0x0801F000` | 2 KiB |
| Device configuration | `0x0801F800` | 2 KiB |

### Package Format

- Header magic: `FWMG`.
- Header size: 512 bytes.
- Header version: 2.
- Maximum complete package: 48 KiB.
- Maximum application payload: 48 KiB minus the 512-byte header.
- Payload SHA-256 at offset 20.
- P-256 `r || s` signature at offset 52.
- Public-key ID at offset 116.
- Security counter at offset 120.
- Header CRC-32 at offset 508.

The package signer and private signing key are kept outside the firmware source repository. The MCU stores the corresponding P-256 public key and public-key ID.

## Update State Flow

```text
PENDING
  -> INSTALLING
  -> copy Slot B to Slot A
  -> validate Slot A
  -> TESTING
  -> application confirmation
  -> SUCCESS
```

An erased journal is treated as a neutral/clean state. A valid `SUCCESS` journal represents a confirmed update. Confirmation must not be reported as failure on later application resets.

The current implementation confirms a directly copied Slot-A image. It does not maintain a backup copy of the previous application, so it does not currently provide rollback to a previous Slot-A image.

## Shared Repository Structure

```text
Common/
├── boot_format/
│   ├── boot_package.c/.h
│   ├── boot_request.c/.h
│   └── boot_update.c/.h
├── boot_policy/
│   ├── boot_log_callback.h
│   └── flash_ops.h
├── crypto/
│   ├── boot_auth.c/.h
│   ├── boot_sha256.c/.h
│   ├── uECC.c/.h
│   └── uECC_vli.h
└── flash/
    └── flash_driver.c/.h
```

## Development Status

- Signed package parsing, CRC/SHA-256 validation, and P-256 verification are implemented.
- Internal Slot-B staging and UART package upload are implemented.
- Persistent `PENDING`, `INSTALLING`, `TESTING`, and `SUCCESS` states are implemented.
- Slot-B to Slot-A installation and post-copy validation are implemented.
- Application confirmation support is implemented in the application working project.
- Confirmation cleanup and the final erased/SUCCESS state behavior require a confirmed reset-cycle verification before rollback behavior is claimed.
- No actual Rollback/backup Slot A implementation exists.
- No persistent anti-rollback security counter is currently implemented.
- No encryption or persistent boot failure journal is currently implemented.

## Validation Status

- Firmware source builds were verified with the GNU ARM toolchain managed by STM32CubeIDE.
- Application Release build: text 15,576 bytes.
- Bootloader Release build: text 16,996 bytes.
- Signed package generation and package verification have been exercised in the working projects.
- Hardware validation remains separate from source/build validation and should be recorded for every Flash layout or update-state change.
