# Shared Firmware Package Format

`boot_package.h` and `boot_package.c` are the canonical, hardware-independent
implementation of the `FWMG` package header, bounded package reader, CRC-32/ISO-HDLC,
header/payload validation, and validated package identity extraction.

The `BL_STMG070` and `APP_STMG70` CubeIDE projects link these same files into
their existing `Core/Inc` and `Core/Src` trees using relative Eclipse linked
resources. The link target is `STM32-CustomBootloader/Common/boot_format` beside
both project folders in the `stm_ws` workspace. The linked resources compile
through each project's existing `Core` source entry; there are no local copies
of the package parser or CRC implementation.

`boot_package_reader_t` bounds every callback read by its caller-provided
capacity. Set `require_exact_length` for a complete BIN buffer. Set it to false
for a memory-mapped slot whose capacity includes unused erased bytes after the
declared package. The package module does not perform Flash operations or
MCU-specific vector-table checks.

Host tests are in `tests/test_boot_package.c`. The `BL_STMG070` Python test
compiles and runs that host harness, then validates a package created by the
existing Python generator with the shared C parser.

## Boot-Pending Request Record

`boot_request.h` and `boot_request.c` provide the hardware-independent 40-byte
`BPRQ` record implementation. They serialize and parse the record explicitly,
validate its format/state/reserved fields and CRC, and compare package identity.
They do not erase or program Flash and do not implement Metadata ownership or
an application API.

The record is CRC-covered through offset `0x17`; the commit marker at
`0x20–0x27` is validated only after parsing and is intentionally the last
field in the on-Flash record. Host tests are in `tests/test_boot_request.c`.