#ifndef BOOT_CONFIG_H
#define BOOT_CONFIG_H

#include <stdint.h>

#define BOOT_FLASH_BASE              0x08000000UL
#define FLASH_BASE_ADDR              BOOT_FLASH_BASE
#define FLASH_TOTAL_SIZE             (128UL * 1024UL)
#ifndef FLASH_PAGE_SIZE
#define FLASH_PAGE_SIZE              2048UL
#endif

#define BOOTLOADER_BASE              0x08000000UL
#define BOOTLOADER_SIZE              (12UL * 1024UL)

#define SLOT_A_BASE                  0x08003000UL
#define SLOT_B_BASE                  0x08010800UL
#define SLOT_SIZE                    (54UL * 1024UL)
#define SLOT_PAGE_COUNT              27U

#define SCRATCH_BASE                 0x0801E000UL
#define JOURNAL_BASE                 0x0801E800UL
#define METADATA_BASE                0x0801F000UL
#define DEVICE_CONFIG_BASE           0x0801F800UL

#define IMAGE_HEADER_SIZE            512UL
#define APP_OFFSET_IN_SLOT           IMAGE_HEADER_SIZE
#define APP_MAX_SIZE                 (48UL * 1024UL)

#define SLOT_A_APP_BASE              (SLOT_A_BASE + APP_OFFSET_IN_SLOT)
#define SLOT_B_APP_STAGING_BASE      (SLOT_B_BASE + APP_OFFSET_IN_SLOT)

#define BOOT_SRAM_BASE               0x20000000UL
#define BOOT_SRAM_SIZE               (36UL * 1024UL)
#define BOOT_SRAM_END                (BOOT_SRAM_BASE + BOOT_SRAM_SIZE)

#define BOOT_FLASH_END               (BOOT_FLASH_BASE + FLASH_TOTAL_SIZE)
#define BOOT_FLASH_PROGRAM_ALIGNMENT 8UL

#define BOOT_IMAGE_MAGIC0            'F'
#define BOOT_IMAGE_MAGIC1            'W'
#define BOOT_IMAGE_MAGIC2            'M'
#define BOOT_IMAGE_MAGIC3            'G'
#define BOOT_IMAGE_HEADER_VERSION    1U

#ifndef BOOT_STATIC_ASSERT
# if defined(__cplusplus)
#  define BOOT_STATIC_ASSERT(condition, name) typedef char boot_static_assert_##name[(condition) ? 1 : -1]
# elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#  define BOOT_STATIC_ASSERT(condition, name) _Static_assert((condition), #name)
# else
#  define BOOT_STATIC_ASSERT(condition, name) typedef char boot_static_assert_##name[(condition) ? 1 : -1]
# endif
#endif

BOOT_STATIC_ASSERT((FLASH_TOTAL_SIZE == 128UL * 1024UL), flash_total_size_mismatch);
BOOT_STATIC_ASSERT((FLASH_PAGE_SIZE == 2048UL), flash_page_size_mismatch);
BOOT_STATIC_ASSERT(((FLASH_TOTAL_SIZE / FLASH_PAGE_SIZE) == 64UL), flash_page_count_mismatch);

BOOT_STATIC_ASSERT(((BOOTLOADER_BASE & (FLASH_PAGE_SIZE - 1UL)) == 0UL), bootloader_not_page_aligned);
BOOT_STATIC_ASSERT((BOOTLOADER_SIZE == 12UL * 1024UL), bootloader_size_mismatch);
BOOT_STATIC_ASSERT(((SLOT_A_BASE & (FLASH_PAGE_SIZE - 1UL)) == 0UL), slot_a_not_page_aligned);
BOOT_STATIC_ASSERT(((SLOT_A_BASE & 0x1FFUL) == 0UL), slot_a_not_header_aligned);
BOOT_STATIC_ASSERT(((SLOT_B_BASE & (FLASH_PAGE_SIZE - 1UL)) == 0UL), slot_b_not_page_aligned);
BOOT_STATIC_ASSERT((SLOT_SIZE == 54UL * 1024UL), slot_size_mismatch);
BOOT_STATIC_ASSERT((SLOT_PAGE_COUNT == (SLOT_SIZE / FLASH_PAGE_SIZE)), slot_page_count_mismatch);

BOOT_STATIC_ASSERT((SLOT_A_BASE == BOOTLOADER_BASE + BOOTLOADER_SIZE), slot_a_not_after_bootloader);
BOOT_STATIC_ASSERT((SLOT_B_BASE == SLOT_A_BASE + SLOT_SIZE), slot_b_layout_mismatch);
BOOT_STATIC_ASSERT((SCRATCH_BASE == SLOT_B_BASE + SLOT_SIZE), scratch_layout_mismatch);
BOOT_STATIC_ASSERT((JOURNAL_BASE == SCRATCH_BASE + FLASH_PAGE_SIZE), journal_layout_mismatch);
BOOT_STATIC_ASSERT((METADATA_BASE == JOURNAL_BASE + FLASH_PAGE_SIZE), metadata_layout_mismatch);
BOOT_STATIC_ASSERT((DEVICE_CONFIG_BASE == METADATA_BASE + FLASH_PAGE_SIZE), config_layout_mismatch);
BOOT_STATIC_ASSERT((DEVICE_CONFIG_BASE + FLASH_PAGE_SIZE == BOOT_FLASH_END), flash_layout_not_full_device);

BOOT_STATIC_ASSERT((IMAGE_HEADER_SIZE == 512UL), header_size_mismatch);
BOOT_STATIC_ASSERT((APP_OFFSET_IN_SLOT == IMAGE_HEADER_SIZE), app_offset_mismatch);
BOOT_STATIC_ASSERT((APP_MAX_SIZE == 48UL * 1024UL), app_max_size_mismatch);
BOOT_STATIC_ASSERT((SLOT_SIZE >= (IMAGE_HEADER_SIZE + APP_MAX_SIZE)), slot_too_small);
BOOT_STATIC_ASSERT(((SLOT_A_APP_BASE & 0x7UL) == 0UL), slot_a_app_not_doubleword_aligned);
BOOT_STATIC_ASSERT(((SLOT_B_APP_STAGING_BASE & 0x7UL) == 0UL), slot_b_app_not_doubleword_aligned);

#endif /* BOOT_CONFIG_H */
