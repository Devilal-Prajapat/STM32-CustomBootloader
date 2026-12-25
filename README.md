# STM32-CustomBootloader

This repository contains custom bootloader, OTA, serial-update, and firmware-validation experiments for STM32 microcontrollers.

## Repository Projects

### Existing STM32L073 Projects

The original repository work remains preserved:

- **STM32L073_Bootloader** - STM32L073 bootloader implementation.
- **STM32L073_Application** - STM32L073 application project used with the bootloader.
- **STM32L073_Sim800C** - SIM800C-related serial-update work, when present in the repository or project history.
- `crc.c` - CRC utility source.
- `ota_update.h` - OTA update definitions and helpers.
- `packet_test.c` - Firmware packet test utility.

### Historical Documentation

The STM32L073 material originated from the EmbeTronicX bootloader tutorial series:

- [EmbeTronicX bootloader tutorials](https://embetronicx.com/bootloader-tutorials/)
- [Video tutorial playlist](https://www.youtube.com/watch?v=jzo7z2gNBgg&list=PLArwqFvBIlwHRgPtsQAhgZavlp42qpkiG)

### STM32G070RB Bootloader

`STM32G070RB_Bootloader/` is an STM32CubeIDE bootloader project for the STM32G070RB.

It currently implements:

- A fixed 512-byte firmware package header.
- CRC-32/ISO-HDLC header and application validation.
- Slot A and Slot B address-aware image validation.
- Initial MSP, reset-vector Thumb-bit, and reset-handler range checks.
- Application handover from the bootloader to `0x08003200`.
- USART2 diagnostic logging at 115200 baud.
- Hardware-verified application startup and CRC corruption rejection.

Current CRC checking detects accidental or corrupt modifications. CRC-32 is integrity protection only and is **not cryptographic authentication**.

Planned update features, including Flash programming, Slot B staging, swap, journal, rollback, and secure boot, are not claimed as implemented.

Full technical documentation:

- [`STM32G070RB_Bootloader/README.md`](STM32G070RB_Bootloader/README.md)

## Repository Directory Structure

```text
STM32-CustomBootloader/
├── STM32L073_Bootloader/
├── STM32L073_Application/
├── STM32G070RB_Bootloader/
│   ├── Core/
│   │   ├── Inc/
│   │   ├── Src/
│   │   └── Startup/
│   ├── Drivers/
│   ├── Tools/
│   ├── tests/
│   ├── BL_STMG070.ioc
│   ├── STM32G070RBTX_FLASH.ld
│   └── README.md
├── crc.c
├── ota_update.h
├── packet_test.c
└── README.md
```

## Development Status

- The existing STM32L073 work is preserved.
- The STM32G070RB bootloader currently provides validation and application handover.
- Hardware testing has verified application startup and application-CRC rejection.
- Internal Flash update programming, Scratch/swap, journal recovery, rollback, signing, encryption, and secure boot remain future work.
