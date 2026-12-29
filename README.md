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
  -> journal swap phase + current page index
  -> backup one Slot-A page in Scratch
  -> swap Slot-B page into Slot-A
  -> preserve old Slot-A page in Slot-B
  -> validate swapped Slot A
  -> TESTING
  -> application confirmation
  -> append SUCCESS
```

An erased Journal page is treated as a neutral/clean state. The normal Journal implementation should be append-only: a new 40-byte record is written to the next erased aligned slot instead of erasing and rewriting the page for every state transition. The latest valid record with a matching commit marker and CRC defines the active state. Once the page is full, erase it only after a known valid record is preserved in the first slot.

The 2 KB Journal page provides 51 complete 40-byte slots. It is therefore sufficient for normal update records and swap-progress checkpoints. One 2 KB Scratch page is sufficient because swapping is performed one 2 KB application page at a time.

On reset or power loss:

- `INSTALLING` resumes or restores the interrupted page swap using Scratch and the persisted page index.
- `TESTING` means the application has not yet been confirmed, so the bootloader restores the old Slot-A pages from Slot B.
- `SUCCESS` means the application was confirmed and the bootloader preserves the swapped image.

Rollback is available because the old Slot-A page is saved before it is replaced and remains in Slot B until confirmation. This requires successful source/build and hardware reset-cycle verification before it is considered production-ready.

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
- Persistent `PENDING`, `INSTALLING`, `TESTING`, and `SUCCESS` states are defined.
- Page-granular `Slot B <-> Slot A` swap and old-application backup code are under implementation.
- Scratch and Journal page layouts provide restart-state data for one-page-at-a-time swapping.
- The Journal should use append-only 40-byte slots; the erase-and-rewrite implementation requires power-fail verification or conversion before hardware rollout.
- Application `TESTING -> SUCCESS` confirmation support is implemented in the application working project.
- Rollback, interrupted-swap recovery, and reset/power-loss behavior require source/build and hardware reset-cycle verification.
- No persistent anti-rollback security counter is currently implemented.
- No encryption or persistent boot failure journal is currently implemented.

## Validation Status

- A pre-swap application Release build was verified: text 15,576 bytes.
- A pre-swap bootloader Release build was verified: text 16,996 bytes.
- Signed package generation and package verification have been exercised in the working projects.
- Swap and append-only Journal implementation are under development.
- Swap rollback and reset/power-loss behavior have not yet been hardware-validated.
