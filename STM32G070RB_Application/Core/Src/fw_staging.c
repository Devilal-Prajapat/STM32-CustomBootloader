#include "fw_staging.h"

#include <stdbool.h>
#include <string.h>

#include "boot_config.h"
#include "boot_image.h"
#include "boot_package.h"
#include "boot_request.h"
#include "boot_update.h"
#include "flash_driver.h"

static uint32_t staging_size;
static uint32_t staging_offset;
static bool staging_active;

static bool read_package(void *context, size_t offset, uint8_t *destination, size_t length)
{
    (void)context;
    if ((offset > SLOT_SIZE) || (length > SLOT_SIZE - offset)) {
        return false;
    }
    return flash_driver_read(SLOT_B_BASE + (uint32_t)offset, destination, length) ==
           FLASH_STATUS_OK;
}

static fw_staging_status_t persist_update_request(
    const boot_package_identity_t *identity)
{
    boot_request_record_t request;
    boot_update_record_t journal;
    uint8_t request_bytes[BOOT_REQUEST_SIZE];
    uint8_t journal_bytes[BOOT_UPDATE_SIZE];

    if (boot_request_create(&request, identity) != BOOT_REQUEST_OK ||
        boot_request_serialize(&request, request_bytes,
                               sizeof(request_bytes)) != BOOT_REQUEST_OK) {
        return FW_STAGING_INVALID_ARGUMENT;
    }

    if (boot_update_create_pending(&journal, identity) != BOOT_UPDATE_OK ||
        boot_update_serialize(&journal, journal_bytes,
                              sizeof(journal_bytes)) != BOOT_UPDATE_OK) {
        return FW_STAGING_INVALID_ARGUMENT;
    }

    if (flash_driver_erase_page(METADATA_BASE) != FLASH_STATUS_OK) {
        return FW_STAGING_FLASH_ERROR;
    }
    if (flash_driver_program(METADATA_BASE,
                             request_bytes,
                             BOOT_REQUEST_COMMIT_OFFSET) != FLASH_STATUS_OK ||
        flash_driver_program(METADATA_BASE + BOOT_REQUEST_COMMIT_OFFSET,
                             request_bytes + BOOT_REQUEST_COMMIT_OFFSET,
                             BOOT_REQUEST_COMMIT_SIZE) != FLASH_STATUS_OK) {
        return FW_STAGING_FLASH_ERROR;
    }

    if (flash_driver_erase_page(JOURNAL_BASE) != FLASH_STATUS_OK) {
        return FW_STAGING_FLASH_ERROR;
    }
    if (flash_driver_program(JOURNAL_BASE,
                             journal_bytes,
                             BOOT_UPDATE_COMMIT_OFFSET) != FLASH_STATUS_OK ||
        flash_driver_program(JOURNAL_BASE + BOOT_UPDATE_COMMIT_OFFSET,
                             journal_bytes + BOOT_UPDATE_COMMIT_OFFSET,
                             BOOT_UPDATE_COMMIT_SIZE) != FLASH_STATUS_OK) {
        return FW_STAGING_FLASH_ERROR;
    }

    return FW_STAGING_OK;
}

fw_staging_status_t fw_staging_begin(uint32_t package_size)
{
    bool journal_erased;
    bool metadata_erased;
    uint32_t offset;

    staging_active = false;
    if ((package_size < BOOT_PACKAGE_HEADER_SIZE + 8U) ||
        (package_size > SLOT_SIZE)) {
        return FW_STAGING_INVALID_ARGUMENT;
    }

    if ((flash_driver_is_erased(JOURNAL_BASE, FLASH_PAGE_SIZE, &journal_erased) != FLASH_STATUS_OK) ||
        (flash_driver_is_erased(METADATA_BASE, FLASH_PAGE_SIZE, &metadata_erased) != FLASH_STATUS_OK)) {
        return FW_STAGING_FLASH_ERROR;
    }
    if (!journal_erased || !metadata_erased) {
        return FW_STAGING_RECOVERY_STATE;
    }

    for (offset = 0U; offset < package_size; offset += FLASH_PAGE_SIZE) {
        bool erased;
        uint32_t address = SLOT_B_BASE + offset;

        if ((flash_driver_erase_page(address) != FLASH_STATUS_OK) ||
            (flash_driver_is_erased(address, FLASH_PAGE_SIZE, &erased) != FLASH_STATUS_OK) ||
            !erased) {
            return FW_STAGING_FLASH_ERROR;
        }
    }

    staging_size = package_size;
    staging_offset = 0U;
    staging_active = true;
    return FW_STAGING_OK;
}

fw_staging_status_t fw_staging_write(const uint8_t *data, size_t length)
{
    uint8_t buffer[FW_STAGING_CHUNK_SIZE];
    size_t padded_length;

    if (!staging_active || (data == NULL) || (length == 0U) ||
        (length > sizeof(buffer)) || (length > staging_size - staging_offset) ||
        ((length % BOOT_FLASH_PROGRAM_ALIGNMENT != 0U) &&
         (length != staging_size - staging_offset))) {
        return FW_STAGING_INVALID_ARGUMENT;
    }

    padded_length = (length + BOOT_FLASH_PROGRAM_ALIGNMENT - 1U) &
                    ~(size_t)(BOOT_FLASH_PROGRAM_ALIGNMENT - 1U);
    memset(buffer, 0xFF, padded_length);
    memcpy(buffer, data, length);

    if (flash_driver_program(SLOT_B_BASE + staging_offset, buffer, padded_length) != FLASH_STATUS_OK) {
        staging_active = false;
        return FW_STAGING_FLASH_ERROR;
    }
    staging_offset += (uint32_t)length;
    return FW_STAGING_OK;
}

fw_staging_status_t fw_staging_finish(void)
{
    boot_package_reader_t reader;
    boot_package_identity_t identity;

    if (!staging_active || (staging_offset != staging_size)) {
        return FW_STAGING_INVALID_ARGUMENT;
    }
    staging_active = false;

    if ((boot_package_reader_init(&reader, read_package, NULL, staging_size, false) != BOOT_PACKAGE_OK) ||
        (boot_package_validate(&reader, &identity) != BOOT_PACKAGE_OK) ||
        (boot_image_validate_slot(SLOT_B_BASE) != BOOT_IMAGE_OK)) {
        return FW_STAGING_INVALID_IMAGE;
    }

    return persist_update_request(&identity);
}

void fw_staging_abort(void)
{
    staging_active = false;
}