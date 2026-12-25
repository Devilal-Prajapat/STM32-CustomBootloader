# STM32G070RB CRC-Based Firmware Bootloader — GitHub Copilot Implementation Brief

## 1. Objective

Generate a modular STM32CubeIDE bootloader for the **STM32G070RB** using internal Flash and a two-slot, page-swap update strategy.

The first version is **CRC-based only**. Do not implement SHA-256, Ed25519, signature verification, encryption, or anti-rollback yet. Keep the design modular so those features can be added later.

The most important requirement is **power-failure safety**: if power is lost during a swap or rollback, the bootloader must recover deterministically without losing both firmware images.

This document is the implementation specification for GitHub Copilot. Read the existing STM32CubeIDE project, startup files, linker scripts, HAL version, and device headers before generating MCU-specific code. Do not assume register names or Flash programming details without checking the project/device headers and STM32G070 reference documentation.

---

## 2. Target and implementation constraints

- MCU: STM32G070RB, 128 KB internal Flash, 2 KB Flash pages.
- Development environment: STM32CubeIDE, C, STM32 HAL.
- Initial implementation: internal Flash only.
- Firmware package: complete raw BIN with a 512-byte image header followed by the application binary.
- Application binary maximum: **48 KB**, excluding the 512-byte header.
- CRC: CRC-32/ISO-HDLC (IEEE), software implementation initially for portability.
- Flash programming must use the programming granularity and sequence required by STM32G070. For this MCU, verify the exact double-word programming requirements in the reference manual and HAL.
- Avoid dynamic memory allocation.
- Use fixed-width integer types (`uint8_t`, `uint16_t`, `uint32_t`, `uint64_t`).
- Check every Flash operation result and timeout.
- Do not use `printf`/`vsnprintf` as a required dependency. Use simple UART logging hooks that can be connected to the project's logger.
- Keep hardware-specific Flash access separate from swap/image logic.

---

## 3. Internal Flash layout

Use the following proposed layout. All ranges are inclusive.

| Region | Start | End | Size | Pages |
|---|---:|---:|---:|---:|
| Bootloader | `0x08000000` | `0x08002FFF` | 12 KB | 0–5 |
| Slot A (active/primary) | `0x08003000` | `0x080107FF` | 54 KB | 6–32 |
| Slot B (download/secondary) | `0x08010800` | `0x0801DFFF` | 54 KB | 33–59 |
| Scratch | `0x0801E000` | `0x0801E7FF` | 2 KB | 60 |
| Swap journal | `0x0801E800` | `0x0801EFFF` | 2 KB | 61 |
| Metadata | `0x0801F000` | `0x0801F7FF` | 2 KB | 62 |
| Device configuration | `0x0801F800` | `0x0801FFFF` | 2 KB | 63 |

Constants to define centrally in `boot_config.h`:

```c
#define FLASH_BASE_ADDR          0x08000000UL
#define FLASH_TOTAL_SIZE         (128UL * 1024UL)
#define FLASH_PAGE_SIZE          2048UL

#define BOOTLOADER_BASE          0x08000000UL
#define BOOTLOADER_SIZE          (12UL * 1024UL)

#define SLOT_A_BASE              0x08003000UL
#define SLOT_B_BASE              0x08010800UL
#define SLOT_SIZE                (54UL * 1024UL)
#define SLOT_PAGE_COUNT          27U

#define SCRATCH_BASE             0x0801E000UL
#define JOURNAL_BASE             0x0801E800UL
#define METADATA_BASE            0x0801F000UL
#define DEVICE_CONFIG_BASE       0x0801F800UL

#define IMAGE_HEADER_SIZE        512UL
#define APP_OFFSET_IN_SLOT       IMAGE_HEADER_SIZE
#define APP_MAX_SIZE             (48UL * 1024UL)

#define SLOT_A_APP_BASE          (SLOT_A_BASE + APP_OFFSET_IN_SLOT)
#define SLOT_B_APP_STAGING_BASE  (SLOT_B_BASE + APP_OFFSET_IN_SLOT)
```

Important checks:
- `SLOT_A_BASE` is `0x08003000`, aligned to `0x200` (512 bytes).
- The application vector table is at `SLOT_A_BASE + 0x200 = 0x08003200`.
- The application is linked to execute from `0x08003200`; Slot B contains a staging copy of an image linked for the Slot A execution address.
- Slot A and Slot B must have identical byte layouts, including the header at offset 0 and application at offset `0x200`.
- A slot is 27 pages. The swap engine exchanges all 27 pages, including header and padding.
- Do not erase or write the bootloader region.
- Add compile-time assertions for page alignment, slot boundaries, and image-size limits where practical.
- Confirm the exact Flash capacity and page geometry against the selected STM32G070RB device configuration before enabling writes.

---

## 4. Firmware image format

Each slot begins with a fixed 512-byte header. The application vector table starts 512 bytes after the slot base.

Use a byte-defined serialized header format rather than relying on compiler structure packing or implicit padding.

| Offset | Size | Field | Description |
|---:|---:|---|---|
| 0 | 4 | `magic` | ASCII bytes `FWMG` |
| 4 | 2 | `header_version` | Initially `1`, little-endian |
| 6 | 2 | `header_size` | `512`, little-endian |
| 8 | 4 | `image_size` | Application BIN length, little-endian |
| 12 | 4 | `firmware_version` | Monotonic release number for display/diagnostics only |
| 16 | 4 | `image_crc32` | CRC of application bytes only |
| 20 | 488 | `reserved` | Must be filled with `0xFF` in the package |
| 508 | 4 | `header_crc32` | CRC of header bytes `[0..507]` |

Rules:
- Header magic is the literal four-byte sequence `F`, `W`, `M`, `G`. Do not depend on how a multi-byte integer is displayed in a debugger.
- All multi-byte header fields are little-endian.
- `header_size` must equal 512.
- `image_size` must be greater than zero and no greater than 48 KB.
- `image_crc32` covers exactly `image_size` bytes beginning at `slot_base + 512`. It does not include the header or unused slot padding.
- `header_crc32` covers exactly the first 508 header bytes, including the reserved bytes. The `header_crc32` field itself is excluded.
- Reject unsupported header versions and malformed sizes.
- Do not interpret `firmware_version` as an anti-rollback security counter in this CRC-only version.

The package-generation tool should create:
1. A 512-byte header.
2. The application BIN bytes.
3. Optional `0xFF` padding to a page/slot boundary only if required by the transfer tool. The header's `image_size` remains the exact application BIN length.

---

## 5. CRC-32 specification

Implement a portable software CRC-32 module.

Parameters (CRC-32/ISO-HDLC):
- Width: 32
- Normal polynomial: `0x04C11DB7`
- Reflected polynomial used by the right-shift implementation: `0xEDB88320`
- Initial value: `0xFFFFFFFF`
- RefIn: true
- RefOut: true
- Final XOR: `0xFFFFFFFF`

Required known-answer test:

```text
Input ASCII: 123456789
Expected CRC: 0xCBF43926
```

Suggested API:

```c
void     boot_crc32_init(uint32_t *state);
void     boot_crc32_update(uint32_t *state, const uint8_t *data, size_t length);
uint32_t boot_crc32_finalize(uint32_t state);
uint32_t boot_crc32_calculate(const uint8_t *data, size_t length);
```

If the project's C standard does not support the preferred API, adapt it without changing the CRC result. Check null pointers and zero-length input consistently.

The same CRC implementation and byte coverage rules must be used by the firmware packaging tool and bootloader.

---

## 6. Image validation

Suggested API:

```c
typedef enum {
    BOOT_IMAGE_OK = 0,
    BOOT_IMAGE_ERR_NULL,
    BOOT_IMAGE_ERR_MAGIC,
    BOOT_IMAGE_ERR_HEADER_VERSION,
    BOOT_IMAGE_ERR_HEADER_SIZE,
    BOOT_IMAGE_ERR_IMAGE_SIZE,
    BOOT_IMAGE_ERR_HEADER_CRC,
    BOOT_IMAGE_ERR_IMAGE_CRC,
    BOOT_IMAGE_ERR_VECTOR_TABLE
} boot_image_status_t;

boot_image_status_t boot_image_validate(uint32_t slot_base);
```

Validation must:
1. Check that `slot_base` is exactly Slot A or Slot B.
2. Read and parse the header without unaligned structure access.
3. Validate magic, header version, header size, and image size.
4. Validate header CRC.
5. Calculate application CRC over exactly `image_size` bytes.
6. Validate the vector table:
   - Initial MSP must be within valid SRAM bounds; allow the top-of-SRAM address as the initial stack pointer if the MCU memory map permits it.
   - Reset vector must have the Thumb bit set.
   - Reset handler address, after clearing bit 0 for range checking, must be inside the Slot A application region for an image intended to execute from Slot A.
7. Return a specific error code and log the reason.

For a staged image in Slot B, validate its CRC and header there, but remember its application is linked for Slot A execution. Do not attempt to execute Slot B directly.

Do not accept an image solely because its CRC matches. All header, size, address, and vector checks must pass.

---

## 7. Flash interface

Create a hardware-specific Flash abstraction. Suggested API:

```c
typedef enum {
    BOOT_FLASH_OK = 0,
    BOOT_FLASH_ERR_RANGE,
    BOOT_FLASH_ERR_ALIGNMENT,
    BOOT_FLASH_ERR_BUSY,
    BOOT_FLASH_ERR_TIMEOUT,
    BOOT_FLASH_ERR_PROGRAM,
    BOOT_FLASH_ERR_ERASE,
    BOOT_FLASH_ERR_VERIFY
} boot_flash_status_t;

boot_flash_status_t boot_flash_read(uint32_t address,
                                    void *destination,
                                    size_t length);

boot_flash_status_t boot_flash_erase_page(uint32_t page_address);

boot_flash_status_t boot_flash_program(uint32_t address,
                                       const uint8_t *data,
                                       size_t length);

boot_flash_status_t boot_flash_verify(uint32_t address,
                                      const uint8_t *expected,
                                      size_t length);
```

Requirements:
- Validate every address range before erasing or programming.
- Protect the bootloader region from all erase/program operations.
- Restrict swap writes to Slot A, Slot B, Scratch, Journal, and Metadata regions as appropriate.
- Enforce the STM32G070 Flash programming alignment and length requirements.
- Handle Flash busy state, error flags, lock/unlock, timeouts, and relocking.
- Clear error flags correctly before operations.
- Verify programmed data by reading it back.
- Never assume an erase or program succeeded just because the HAL function returned.
- Do not program the same Flash double-word more than once between erases unless the MCU documentation explicitly permits it.
- Keep interrupt/watchdog considerations explicit. Do not disable the watchdog as a workaround.
- Include comments explaining any RAM-resident Flash routines or interrupt restrictions if required by the selected MCU/HAL.

---

## 8. Swap algorithm and power-failure safety

Use a one-page scratch area to exchange corresponding pages:

For each page index `i` from 0 to 26:
1. Copy Slot A page `i` to Scratch; verify Scratch.
2. Copy Slot B page `i` to Slot A page `i`; verify Slot A.
3. Copy Scratch to Slot B page `i`; verify Slot B.
4. Record durable completion of the page transaction.

**Critical:** A single “page complete” marker written only after all three copies is not sufficient. Power may fail after any erase or program operation. The journal must record enough durable progress to recover from every intermediate state without guessing which copy is valid.

Implement an explicit, documented transaction state machine. At minimum, it must distinguish:
- Page transaction started.
- Slot A page safely backed up to Scratch.
- Slot A page replaced from Slot B.
- Slot B page replaced from Scratch.
- Page transaction completed.

Journal design requirements:
- Use append-only records; do not rewrite an already programmed record.
- Each record must include enough information to identify transaction sequence, page index, state, and record integrity.
- A partially programmed/torn record must be detected and ignored safely.
- Define how the next free journal record is found.
- Prove the 2 KB journal has enough capacity for the complete swap, including record headers and recovery needs.
- Define journal-full handling before starting a swap; never erase the only recovery information.
- Define how a reset during journal erase/initialization is recovered.
- Define the exact recovery action for every state and every possible reset point.
- Make replay/recovery idempotent: repeating a recovery step must not corrupt the only valid copy.
- Do not erase the journal until the swap's completion and metadata transition are durably committed.
- Apply the same recovery guarantees to rollback swaps.
- If the proposed one-page scratch/journal scheme cannot be proven safe, stop and explain the issue rather than generating unsafe code.

Do not implement the swap as a simple loop with a page-complete counter. Include a state-transition table in `README.md`.

Before coding the swap engine, ask Copilot to produce a written reset-point analysis for each Flash erase/program/journal operation. Review that analysis before enabling real Flash writes.

---

## 9. Metadata and update lifecycle

Use explicit states, for example:
- `CONFIRMED`: current Slot A firmware is confirmed.
- `UPDATE_PENDING`: a validated image is staged in Slot B and a swap is requested.
- `TESTING`: new image has been swapped into Slot A and must be confirmed by the application.
- `ROLLBACK_PENDING`: test failed or confirmation timed out; previous image must be restored.
- `SWAP_IN_PROGRESS`: a swap transaction is active and must be recovered.

Metadata must be power-failure-safe. A single metadata structure erased and rewritten in place is not acceptable.

Design a redundant or append-only metadata scheme and explain its power-failure behavior. Do not start a swap unless the metadata and journal transaction can be recovered after reset.

Application confirmation should use a small bootloader API or a defined shared metadata operation. The application must not casually erase or rewrite the metadata page. Define how the application requests confirmation and how the bootloader validates that request.

For the initial prototype, define a clear test policy:
- New firmware boots in `TESTING`.
- Application confirms only after its basic health checks pass.
- If it does not confirm within the configured number of resets/boots, bootloader requests rollback.
- The bootloader must retain the old image until confirmation is durable.

Do not invent application health checks. Provide a configurable hook for the product application.

---

## 10. Boot decision flow

Implement and document a boot decision flow similar to:

1. Initialize minimum hardware required by bootloader.
2. Read and validate metadata and journal.
3. If a swap transaction is incomplete, recover it before any boot decision.
4. Validate Slot A.
5. If an update is pending and Slot B is valid, begin/recover swap.
6. After swap, validate the new Slot A image again.
7. Mark image `TESTING` and boot it.
8. If the application confirms, mark it `CONFIRMED`.
9. If test policy fails, execute a journaled rollback swap.
10. If Slot A is invalid and no safe recovery path exists, remain in bootloader/recovery mode; never jump to an invalid application.

The bootloader must not erase Slot B's old image until the new image is confirmed and the rollback policy allows it.

---

## 11. Application jump

Create a dedicated `boot_jump.c`.

Before jumping:
- Validate the Slot A image and vector table.
- Disable interrupts.
- Stop SysTick.
- Disable and clear NVIC interrupt enables/pending bits as appropriate for the MCU.
- Set `SCB->VTOR` to `SLOT_A_APP_BASE`.
- Execute required data/instruction barriers.
- Load the initial MSP from the application vector table.
- Branch to the reset handler with the Thumb bit set.

Use a carefully reviewed assembly/naked-function approach for setting MSP and branching. Do not set MSP and then continue executing ordinary C code that may use the old/new stack unexpectedly. Do not re-enable interrupts before the branch unless the startup design explicitly requires it.

Ensure the application startup code does not overwrite VTOR with the wrong address. Configure the application linker script and system initialization consistently with `0x08003200`.

---

## 12. Suggested source tree

```text
Core/
├── Inc/
│   ├── boot_config.h
│   ├── boot_types.h
│   ├── boot_log.h
│   ├── boot_flash.h
│   ├── boot_crc32.h
│   ├── boot_image.h
│   ├── boot_swap.h
│   ├── boot_journal.h
│   ├── boot_metadata.h
│   └── boot_jump.h
└── Src/
    ├── boot_main.c
    ├── boot_log.c
    ├── boot_flash.c
    ├── boot_crc32.c
    ├── boot_image.c
    ├── boot_swap.c
    ├── boot_journal.c
    ├── boot_metadata.c
    └── boot_jump.c
```

Adapt file placement to the existing CubeIDE project; do not replace generated startup or HAL files unnecessarily.

---

## 13. Logging

Provide a minimal logging interface with levels:
- ERROR
- WARN
- INFO
- DEBUG

Example messages:
```text
[INFO] Bootloader started
[INFO] Slot A image CRC valid
[INFO] Slot B image CRC valid
[WARN] Update pending
[INFO] Swap page 0 started
[ERROR] Flash verify failed at 0x08003000
```

Keep the logger independent of the swap and CRC modules. If UART is not configured yet, provide weak/no-op hooks or a clearly marked integration point. Do not make the bootloader depend on `printf` or `vsnprintf`.

---

## 14. Host-side firmware package utility

Create a small Python utility (if requested in the project) to:
- Read an application `.bin`.
- Reject files larger than 48 KB.
- Calculate CRC-32/ISO-HDLC over the application bytes.
- Generate the exact 512-byte header described above.
- Fill reserved header bytes with `0xFF`.
- Calculate header CRC over bytes 0 through 507.
- Output a package consisting of header + application bytes.
- Print image size, firmware version, application CRC, and header CRC.
- Optionally verify a generated package by parsing it and recalculating both CRCs.

Add a shared test vector so Python and C implementations must both return `0xCBF43926` for `123456789`.

---

## 15. Test plan — mandatory before field use

### CRC and header
- CRC known-answer test (`123456789`).
- Empty input behavior.
- One-byte and odd-length inputs.
- Header with valid CRC.
- Corrupt each header field and verify rejection.
- Corrupt application data and verify CRC failure.
- Image size 0, 48 KB, and 48 KB + 1.

### Flash
- Erase each permitted page.
- Verify erased bytes are `0xFF`.
- Program aligned and unaligned requests; reject invalid alignment safely.
- Read back and compare.
- Attempt to erase/program bootloader address; must be rejected.

### Swap and recovery
- Swap two test patterns with different content in every page.
- Verify all 27 pages after swap.
- Simulate reset/power loss after every individual erase, program, verify, and journal operation.
- Confirm recovery always preserves at least one valid copy.
- Test torn/corrupt journal records.
- Test journal capacity and journal-full behavior.
- Test reset during rollback.
- Test reset during metadata state changes.
- Do not declare the swap implementation complete until every reset point has a documented and tested recovery outcome.

### Boot and confirmation
- Valid Slot A boots.
- Invalid Slot A does not boot.
- Invalid Slot B is rejected.
- New firmware confirms successfully.
- New firmware fails to confirm and rollback completes.
- Reset repeatedly during testing and rollback.

For early testing, use a debug build and a controlled power-cut/reset test setup. Do not test first on a production device.

---

## 16. Copilot implementation workflow

Generate the project in small, reviewable stages. Do not ask Copilot to generate the entire bootloader in one pass.

### Stage 1 — inspect project and define memory map
- Inspect the CubeIDE project, MCU selection, HAL version, linker scripts, startup code, and Flash definitions.
- Add `boot_config.h` and compile-time layout checks.
- Do not write/erase Flash yet.
- Report any mismatch between this document and the actual MCU/project.

### Stage 2 — CRC module and tests
- Implement `boot_crc32.c/.h`.
- Add the known-answer test.
- Implement the Python package/header generator.
- Verify C and Python produce identical CRC values.

### Stage 3 — image header and validation
- Implement byte-based header parsing.
- Validate header CRC, application CRC, image size, and vector table.
- Add host-side test cases.
- No swap code yet.

### Stage 4 — Flash abstraction
- Implement read/erase/program/verify using the project's STM32G0 HAL.
- Check all address ranges and Flash programming requirements.
- Test only dedicated test pages first.
- Protect bootloader pages.

### Stage 5 — journal and metadata design review
- First produce the complete state machine, record format, capacity calculation, and reset-point recovery table.
- Do not generate active swap code until this design is reviewed.
- If the journal cannot safely support the required transaction, propose a safer layout/record scheme before coding.

### Stage 6 — swap engine
- Implement one-page swap and recovery.
- Add fault-injection hooks so tests can simulate reset after each operation.
- Test all 27 pages.

### Stage 7 — boot lifecycle
- Implement update request, testing state, confirmation, rollback, and application jump.
- Validate linker/startup settings for the application.

### Stage 8 — documentation
- Update `README.md` with memory map, package format, CRC rules, build steps, update procedure, state machine, recovery table, and test results.
- Clearly mark anything not implemented or not yet power-failure tested.

---

## 17. Important rules for Copilot

1. Do not silently change the memory map or image format.
2. Do not use a single page-complete marker as the only swap recovery mechanism.
3. Do not erase the journal or old image before the transaction is durably complete.
4. Do not use a single in-place metadata record that can be lost during erase/program.
5. Do not claim power-failure safety without a reset-point analysis and tests.
6. Do not claim CRC provides firmware authenticity or protection against malicious modification.
7. Do not write to Flash until range checks and the Flash driver have been reviewed.
8. Do not invent HAL APIs, register fields, Flash geometry, or timing values; verify against the selected STM32G070RB device and project.
9. Keep CRC, image parsing, Flash access, journal, metadata, swap, and jump logic in separate modules.
10. Prefer simple, readable C with explicit error returns and comments explaining recovery-critical behavior.

**First deliverable:** Stage 1 and Stage 2 only — memory-map definitions, compile-time checks, CRC-32 C module, CRC test, and the Python package generator. Do not implement the swap engine yet.
