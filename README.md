# STM32-CustomBootloader
Basic Bootloader to run Firmware from Different sectors or Perform OTA or Serial Flash

#### Project
- STM32L073_Bootloader
- STM32L073_Application
- STM32L073_Sim800C
- utility

 #### Related Project 

I have followed this tutorial projects from embetronicx

Web version - https://embetronicx.com/bootloader-tutorials/

Video version - https://www.youtube.com/watch?v=jzo7z2gNBgg&list=PLArwqFvBIlwHRgPtsQAhgZavlp42qpkiG

## STM32G070RB CRC Bootloader

- Project: `STM32G070RB_Bootloader/`
- Target: STM32G070RB
- Bootloader Flash region: `0x08000000–0x08002FFF` (12 KB)
- Slot A: `0x08003000–0x080107FF`
- Slot B: `0x08010800–0x0801DFFF`
- Application execution address: `0x08003200`
- Firmware package format: 512-byte header followed by raw application BIN
- Initial implementation: CRC-32/ISO-HDLC validation and application handover
- Flash programming, swap, journal, rollback, signing, and encryption are not implemented
