#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "boot_config.h"
#include "boot_image.h"
#include "boot_package.h"
#include "flash_driver.h"
#include "fw_staging.h"

static uint8_t slot[SLOT_SIZE];
static bool journal_erased = true;
static bool metadata_erased = true;
static bool erase_failure;
static bool program_failure;
static bool invalid_vectors;
static unsigned int erases;
static unsigned int programs;

flash_status_t flash_driver_is_erased(uint32_t address, size_t length, bool *erased)
{
    size_t index;

    if ((address == JOURNAL_BASE) && (length == FLASH_PAGE_SIZE)) {
        *erased = journal_erased;
    } else if ((address == METADATA_BASE) && (length == FLASH_PAGE_SIZE)) {
        *erased = metadata_erased;
    } else {
        assert(address >= SLOT_B_BASE && length <= SLOT_SIZE - (address - SLOT_B_BASE));
        *erased = true;
        for (index = 0U; index < length; ++index) {
            if (slot[address - SLOT_B_BASE + index] != 0xFFU) {
                *erased = false;
                break;
            }
        }
    }
    return FLASH_STATUS_OK;
}

flash_status_t flash_driver_erase_page(uint32_t address)
{
    assert(address >= SLOT_B_BASE && address < SLOT_B_BASE + SLOT_SIZE);
    assert((address - SLOT_B_BASE) % FLASH_PAGE_SIZE == 0U);
    ++erases;
    if (erase_failure) {
        return FLASH_STATUS_ERROR_HAL;
    }
    memset(slot + (address - SLOT_B_BASE), 0xFF, FLASH_PAGE_SIZE);
    return FLASH_STATUS_OK;
}

flash_status_t flash_driver_program(uint32_t address, const void *data, size_t length)
{
    size_t offset;

    assert(address >= SLOT_B_BASE && address < SLOT_B_BASE + SLOT_SIZE);
    offset = address - SLOT_B_BASE;
    assert(length <= SLOT_SIZE - offset);
    assert((address % 8U) == 0U && (length % 8U) == 0U);
    ++programs;
    if (program_failure) {
        return FLASH_STATUS_ERROR_HAL;
    }
    memcpy(slot + offset, data, length);
    return FLASH_STATUS_OK;
}

flash_status_t flash_driver_read(uint32_t address, void *buffer, size_t length)
{
    assert(address >= SLOT_B_BASE && address < SLOT_B_BASE + SLOT_SIZE);
    assert(length <= SLOT_SIZE - (address - SLOT_B_BASE));
    memcpy(buffer, slot + (address - SLOT_B_BASE), length);
    return FLASH_STATUS_OK;
}

boot_image_status_t boot_image_validate_slot(uint32_t address)
{
    assert(address == SLOT_B_BASE);
    return invalid_vectors ? BOOT_IMAGE_ERR_VECTOR_TABLE : BOOT_IMAGE_OK;
}

static void put_u16(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
}

static void put_u32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

static size_t make_package(uint8_t *package, size_t payload_size)
{
    size_t index;

    memset(package, 0xFF, BOOT_PACKAGE_HEADER_SIZE + payload_size);
    memcpy(package, BOOT_PACKAGE_MAGIC, 4U);
    put_u16(package + BOOT_PACKAGE_HEADER_VERSION_OFFSET, BOOT_PACKAGE_HEADER_VERSION);
    put_u16(package + BOOT_PACKAGE_HEADER_SIZE_OFFSET, BOOT_PACKAGE_HEADER_SIZE);
    put_u32(package + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET, (uint32_t)payload_size);
    put_u32(package + BOOT_PACKAGE_FIRMWARE_VERSION_OFFSET, 7U);
    for (index = 0U; index < payload_size; ++index) {
        package[BOOT_PACKAGE_HEADER_SIZE + index] = (uint8_t)index;
    }
    put_u32(package + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
            boot_package_crc32(package + BOOT_PACKAGE_HEADER_SIZE, payload_size));
    put_u32(package + BOOT_PACKAGE_HEADER_CRC_OFFSET,
            boot_package_crc32(package, BOOT_PACKAGE_HEADER_CRC_OFFSET));
    return BOOT_PACKAGE_HEADER_SIZE + payload_size;
}

static void upload(const uint8_t *package, size_t size)
{
    size_t offset = 0U;

    while (offset < size) {
        size_t length = size - offset;
        if (length > FW_STAGING_CHUNK_SIZE) {
            length = FW_STAGING_CHUNK_SIZE;
        }
        assert(fw_staging_write(package + offset, length) == FW_STAGING_OK);
        offset += length;
    }
}

int main(void)
{
    uint8_t package[BOOT_PACKAGE_HEADER_SIZE + 65U];
    size_t size = make_package(package, 65U);

    assert(fw_staging_begin(0U) == FW_STAGING_INVALID_ARGUMENT);
    assert(fw_staging_begin(BOOT_PACKAGE_HEADER_SIZE + BOOT_PACKAGE_MAX_APPLICATION_SIZE + 1U) ==
           FW_STAGING_INVALID_ARGUMENT);
    journal_erased = false;
    assert(fw_staging_begin((uint32_t)size) == FW_STAGING_RECOVERY_STATE);
    journal_erased = true;
    metadata_erased = false;
    assert(fw_staging_begin((uint32_t)size) == FW_STAGING_RECOVERY_STATE);
    metadata_erased = true;
    assert(erases == 0U);

    erase_failure = true;
    assert(fw_staging_begin((uint32_t)size) == FW_STAGING_FLASH_ERROR);
    erase_failure = false;
    assert(fw_staging_begin((uint32_t)size) == FW_STAGING_OK);
    assert(fw_staging_write(package, 7U) == FW_STAGING_INVALID_ARGUMENT);
    assert(fw_staging_finish() == FW_STAGING_INVALID_ARGUMENT);
    upload(package, size);
    assert(fw_staging_finish() == FW_STAGING_OK);
    assert(memcmp(slot, package, size) == 0);
    assert(slot[size] == 0xFFU);
    assert(fw_staging_write(package, 8U) == FW_STAGING_INVALID_ARGUMENT);

    assert(fw_staging_begin((uint32_t)size) == FW_STAGING_OK);
    upload(package, size);
    slot[BOOT_PACKAGE_HEADER_SIZE] ^= 1U;
    assert(fw_staging_finish() == FW_STAGING_INVALID_IMAGE);

    assert(fw_staging_begin((uint32_t)size) == FW_STAGING_OK);
    upload(package, size);
    invalid_vectors = true;
    assert(fw_staging_finish() == FW_STAGING_INVALID_IMAGE);
    invalid_vectors = false;

    assert(fw_staging_begin((uint32_t)size) == FW_STAGING_OK);
    program_failure = true;
    assert(fw_staging_write(package, 8U) == FW_STAGING_FLASH_ERROR);
    program_failure = false;
    assert(fw_staging_finish() == FW_STAGING_INVALID_ARGUMENT);
    assert(programs > 0U);
    puts("Slot B staging tests passed");
    return 0;
}