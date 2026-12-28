## Release baseline v0.1
Target: STM32G070RB
Bootloader Flash allocation: 12 KB
Release Flash usage: 5252 bytes
Remaining Flash: 7036 bytes
Static RAM (data + bss): 1728 bytes


feat(bootloader): implement validated application handover

- Add firmware header and CRC validation
- Validate application vector table
- Configure VTOR for Slot A
- Deinitialize bootloader peripherals before handover
- Add UART bootloader logging
- Verify application startup on STM32G070RB
- Log rejected Slot A images and recovery-mode status separately from generic jump failures