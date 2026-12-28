#include "boot_install.h"
#include "boot_log.h"

#include <string.h>

#include "boot_config.h"
#include "boot_flash.h"
#include "boot_image.h"
#include "boot_package.h"
#include "boot_request.h"
#include "boot_update.h"

static bool bytes_erased(const uint8_t *bytes, size_t length)
{
    size_t i;
    for (i = 0U; i < length; ++i) {
        if (bytes[i] != 0xFFU) {
            return false;
        }
    }
    return true;
}

static bool read_slot_b_package(void *context,
                                size_t offset,
                                uint8_t *destination,
                                size_t length)
{
    (void)context;
    if ((offset > SLOT_SIZE) || (length > SLOT_SIZE - offset)) {
        return false;
    }
    return boot_flash_read(SLOT_B_BASE + (uint32_t)offset,
                           destination,
                           length) == BOOT_FLASH_OK;
}

static boot_install_status_t persist_installing(
    boot_update_record_t *journal)
{
    uint8_t buffer[BOOT_UPDATE_SIZE];

    if (boot_update_set_state(journal, BOOT_UPDATE_STATE_INSTALLING) != BOOT_UPDATE_OK ||
        boot_update_serialize(journal, buffer, sizeof(buffer)) != BOOT_UPDATE_OK) {
        return BOOT_INSTALL_ERR_JOURNAL;
    }

    if (boot_flash_erase_page(JOURNAL_BASE) != BOOT_FLASH_OK) {
        return BOOT_INSTALL_ERR_FLASH;
    }
    if (boot_flash_program(JOURNAL_BASE,
                           buffer,
                           BOOT_UPDATE_COMMIT_OFFSET) != BOOT_FLASH_OK ||
        boot_flash_program(JOURNAL_BASE + BOOT_UPDATE_COMMIT_OFFSET,
                           buffer + BOOT_UPDATE_COMMIT_OFFSET,
                           BOOT_UPDATE_COMMIT_SIZE) != BOOT_FLASH_OK) {
        return BOOT_INSTALL_ERR_FLASH;
    }

    return BOOT_INSTALL_OK;
}

static boot_install_status_t copy_slot_b_to_slot_a(uint32_t package_size)
{
    uint8_t buffer[128];
    uint32_t offset;
    uint32_t last_logged_offset = 0U;

    for (offset = 0U; offset < SLOT_PAGE_COUNT; ++offset) {
        if (boot_flash_erase_page(SLOT_A_BASE + offset * FLASH_PAGE_SIZE) != BOOT_FLASH_OK) {
            return BOOT_INSTALL_ERR_FLASH;
        }
    }

    offset = 0U;
    while (offset < package_size) {
        uint32_t length = package_size - offset;
        size_t padded_length;

        if (length > sizeof(buffer)) {
            length = sizeof(buffer);
        }
        memset(buffer, 0xFF, sizeof(buffer));

        if (boot_flash_read(SLOT_B_BASE + offset, buffer, length) != BOOT_FLASH_OK) {
            return BOOT_INSTALL_ERR_SLOT_B;
        }

        padded_length = (size_t)((length + BOOT_FLASH_PROGRAM_UNIT - 1U) &
                                 ~(BOOT_FLASH_PROGRAM_UNIT - 1U));
        if (boot_flash_program(SLOT_A_BASE + offset,
                               buffer,
                               padded_length) != BOOT_FLASH_OK) {
            return BOOT_INSTALL_ERR_FLASH;
        }

        offset += length;

        if ((offset - last_logged_offset) >= 8192U) {
            boot_log_hex32(BOOT_LOG_INFO, "[UPDATE] Bytes written: ", offset);
            last_logged_offset = offset;
        }
    }

    if (offset != last_logged_offset) {
        boot_log_hex32(BOOT_LOG_INFO, "[UPDATE] Bytes written: ", offset);
    }

    if (boot_image_validate_slot(SLOT_A_BASE) != BOOT_IMAGE_OK) {
        return BOOT_INSTALL_ERR_SLOT_A;
    }

    boot_log_hex32(BOOT_LOG_INFO, "[UPDATE] Bytes written: ", offset);
    return BOOT_INSTALL_OK;
}

boot_install_status_t boot_install_run(bool *installed)
{
    uint8_t journal_bytes[BOOT_UPDATE_SIZE];
    uint8_t request_bytes[BOOT_REQUEST_SIZE];
    boot_update_record_t journal;
    boot_request_record_t request;
    boot_package_reader_t reader;
    boot_package_identity_t slot_b_identity;
    boot_install_status_t status;

    if (installed == NULL) {
        return BOOT_INSTALL_ERR_REQUEST;
    }
    *installed = false;

    if (boot_flash_read(JOURNAL_BASE, journal_bytes, sizeof(journal_bytes)) != BOOT_FLASH_OK ||
        boot_flash_read(METADATA_BASE, request_bytes, sizeof(request_bytes)) != BOOT_FLASH_OK) {
        return BOOT_INSTALL_ERR_FLASH;
    }

    if (bytes_erased(journal_bytes, sizeof(journal_bytes)) &&
        bytes_erased(request_bytes, sizeof(request_bytes))) {
        return BOOT_INSTALL_NO_REQUEST;
    }

    if (boot_update_parse(&journal, journal_bytes,
                          sizeof(journal_bytes)) != BOOT_UPDATE_OK) {
        return BOOT_INSTALL_ERR_JOURNAL;
    }
    if (boot_request_parse(&request, request_bytes,
                           sizeof(request_bytes)) != BOOT_REQUEST_OK) {
        return BOOT_INSTALL_ERR_REQUEST;
    }

    if (boot_package_reader_init(&reader, read_slot_b_package, NULL,
                                 SLOT_SIZE, false) != BOOT_PACKAGE_OK ||
        boot_package_validate(&reader, &slot_b_identity) != BOOT_PACKAGE_OK) {
        return BOOT_INSTALL_ERR_SLOT_B;
    }

    boot_log_write(BOOT_LOG_INFO, "Slot B package and identity validation passed");

    if (boot_image_validate_slot(SLOT_B_BASE) != BOOT_IMAGE_OK) {
        boot_log_write(BOOT_LOG_ERROR, "Slot B image validation failed");
        return BOOT_INSTALL_ERR_SLOT_B;
    }

    boot_log_write(BOOT_LOG_INFO, "Persisting INSTALLING journal state");
    status = persist_installing(&journal);
    if (status != BOOT_INSTALL_OK) {
        return status;
    }

    if (request.application_size > APP_MAX_SIZE) {
        return BOOT_INSTALL_ERR_SLOT_B;
    }

    {
        uint64_t package_size = (uint64_t)BOOT_PACKAGE_HEADER_SIZE +
                                (uint64_t)request.application_size;
        if (package_size > SLOT_SIZE) {
            return BOOT_INSTALL_ERR_SLOT_B;
        }
    }

    boot_log_write(BOOT_LOG_INFO, "Copying package from Slot B to Slot A");
    status = copy_slot_b_to_slot_a(BOOT_PACKAGE_HEADER_SIZE + request.application_size);
    if (status != BOOT_INSTALL_OK) {
        return status;
    }

    if (boot_flash_erase_page(METADATA_BASE) != BOOT_FLASH_OK ||
        boot_flash_erase_page(JOURNAL_BASE) != BOOT_FLASH_OK) {
        return BOOT_INSTALL_ERR_FLASH;
    }

    boot_log_write(BOOT_LOG_INFO, "Pending Journal and Metadata cleared");

    *installed = true;
    return BOOT_INSTALL_OK;
}
