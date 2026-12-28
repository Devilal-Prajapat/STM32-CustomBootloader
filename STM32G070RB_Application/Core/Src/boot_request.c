#include "boot_request.h"

#include <string.h>

#include "boot_package.h"

static void write_u16_le(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
}

static void write_u32_le(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

static uint16_t read_u16_le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] |
                      ((uint16_t)bytes[1] << 8U));
}

static uint32_t read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8U) |
           ((uint32_t)bytes[2] << 16U) |
           ((uint32_t)bytes[3] << 24U);
}

static uint32_t boot_request_record_crc(const boot_request_record_t *record)
{
    uint8_t buffer[BOOT_REQUEST_CRC_OFFSET];

    memset(buffer, 0xFF, sizeof(buffer));
    memcpy(buffer + BOOT_REQUEST_MAGIC_OFFSET,
           BOOT_REQUEST_MAGIC,
           sizeof(BOOT_REQUEST_MAGIC) - 1U);
    write_u16_le(buffer + BOOT_REQUEST_FORMAT_OFFSET,
                 record->format_version);
    write_u16_le(buffer + BOOT_REQUEST_RECORD_SIZE_OFFSET,
                 record->record_size);
    write_u32_le(buffer + BOOT_REQUEST_STATE_OFFSET,
                 record->state);
    write_u32_le(buffer + BOOT_REQUEST_FIRMWARE_OFFSET,
                 record->firmware_version);
    write_u32_le(buffer + BOOT_REQUEST_APP_SIZE_OFFSET,
                 record->application_size);
    write_u32_le(buffer + BOOT_REQUEST_APP_CRC_OFFSET,
                 record->application_crc32);

    return boot_package_crc32(buffer, BOOT_REQUEST_CRC_OFFSET);
}

boot_request_status_t boot_request_create(
    boot_request_record_t *record,
    const boot_package_identity_t *identity)
{
    uint8_t buffer[BOOT_REQUEST_SIZE];

    if ((record == NULL) || (identity == NULL)) {
        return BOOT_REQUEST_ERR_NULL;
    }

    record->format_version = BOOT_REQUEST_FORMAT_VERSION;
    record->record_size = BOOT_REQUEST_SIZE;
    record->state = BOOT_REQUEST_STATE_PENDING;
    record->firmware_version = identity->firmware_version;
    record->application_size = identity->application_size;
    record->application_crc32 = identity->application_crc32;
    record->reserved = UINT32_MAX;

    memset(buffer, 0xFF, sizeof(buffer));
    memcpy(buffer + BOOT_REQUEST_MAGIC_OFFSET,
           BOOT_REQUEST_MAGIC,
           sizeof(BOOT_REQUEST_MAGIC) - 1U);
    write_u16_le(buffer + BOOT_REQUEST_FORMAT_OFFSET,
                 record->format_version);
    write_u16_le(buffer + BOOT_REQUEST_RECORD_SIZE_OFFSET,
                 record->record_size);
    write_u32_le(buffer + BOOT_REQUEST_STATE_OFFSET,
                 record->state);
    write_u32_le(buffer + BOOT_REQUEST_FIRMWARE_OFFSET,
                 record->firmware_version);
    write_u32_le(buffer + BOOT_REQUEST_APP_SIZE_OFFSET,
                 record->application_size);
    write_u32_le(buffer + BOOT_REQUEST_APP_CRC_OFFSET,
                 record->application_crc32);
    write_u32_le(buffer + BOOT_REQUEST_RESERVED_OFFSET,
                 record->reserved);

    record->record_crc32 = boot_package_crc32(
        buffer,
        BOOT_REQUEST_CRC_OFFSET);
    write_u32_le(buffer + BOOT_REQUEST_CRC_OFFSET,
                 record->record_crc32);

    memcpy(buffer + BOOT_REQUEST_COMMIT_OFFSET,
           BOOT_REQUEST_COMMIT_MARKER,
           BOOT_REQUEST_COMMIT_SIZE);

    return BOOT_REQUEST_OK;
}

boot_request_status_t boot_request_serialize(
    const boot_request_record_t *record,
    uint8_t *buffer,
    size_t capacity)
{
    boot_request_status_t status;

    if ((record == NULL) || (buffer == NULL)) {
        return BOOT_REQUEST_ERR_NULL;
    }
    if (capacity < BOOT_REQUEST_SIZE) {
        return BOOT_REQUEST_ERR_CAPACITY;
    }

    status = boot_request_validate(record);
    if (status != BOOT_REQUEST_OK) {
        return status;
    }

    memset(buffer, 0xFF, BOOT_REQUEST_SIZE);
    memcpy(buffer + BOOT_REQUEST_MAGIC_OFFSET,
           BOOT_REQUEST_MAGIC,
           sizeof(BOOT_REQUEST_MAGIC) - 1U);
    write_u16_le(buffer + BOOT_REQUEST_FORMAT_OFFSET,
                 record->format_version);
    write_u16_le(buffer + BOOT_REQUEST_RECORD_SIZE_OFFSET,
                 record->record_size);
    write_u32_le(buffer + BOOT_REQUEST_STATE_OFFSET,
                 record->state);
    write_u32_le(buffer + BOOT_REQUEST_FIRMWARE_OFFSET,
                 record->firmware_version);
    write_u32_le(buffer + BOOT_REQUEST_APP_SIZE_OFFSET,
                 record->application_size);
    write_u32_le(buffer + BOOT_REQUEST_APP_CRC_OFFSET,
                 record->application_crc32);
    write_u32_le(buffer + BOOT_REQUEST_CRC_OFFSET,
                 record->record_crc32);
    write_u32_le(buffer + BOOT_REQUEST_RESERVED_OFFSET,
                 record->reserved);
    memcpy(buffer + BOOT_REQUEST_COMMIT_OFFSET,
           BOOT_REQUEST_COMMIT_MARKER,
           BOOT_REQUEST_COMMIT_SIZE);

    return BOOT_REQUEST_OK;
}

boot_request_status_t boot_request_parse(
    boot_request_record_t *record,
    const uint8_t *buffer,
    size_t capacity)
{
    boot_request_status_t status;

    if ((record == NULL) || (buffer == NULL)) {
        return BOOT_REQUEST_ERR_NULL;
    }
    if (capacity < BOOT_REQUEST_SIZE) {
        return BOOT_REQUEST_ERR_CAPACITY;
    }
    if (memcmp(buffer + BOOT_REQUEST_MAGIC_OFFSET,
               BOOT_REQUEST_MAGIC,
               sizeof(BOOT_REQUEST_MAGIC) - 1U) != 0) {
        return BOOT_REQUEST_ERR_MAGIC;
    }

    memset(record, 0, sizeof(*record));
    record->format_version =
        read_u16_le(buffer + BOOT_REQUEST_FORMAT_OFFSET);
    record->record_size =
        read_u16_le(buffer + BOOT_REQUEST_RECORD_SIZE_OFFSET);
    record->state =
        read_u32_le(buffer + BOOT_REQUEST_STATE_OFFSET);
    record->firmware_version =
        read_u32_le(buffer + BOOT_REQUEST_FIRMWARE_OFFSET);
    record->application_size =
        read_u32_le(buffer + BOOT_REQUEST_APP_SIZE_OFFSET);
    record->application_crc32 =
        read_u32_le(buffer + BOOT_REQUEST_APP_CRC_OFFSET);
    record->record_crc32 =
        read_u32_le(buffer + BOOT_REQUEST_CRC_OFFSET);
    record->reserved =
        read_u32_le(buffer + BOOT_REQUEST_RESERVED_OFFSET);

    status = boot_request_validate(record);
    if (status != BOOT_REQUEST_OK) {
        return status;
    }

    if (memcmp(buffer + BOOT_REQUEST_COMMIT_OFFSET,
               BOOT_REQUEST_COMMIT_MARKER,
               BOOT_REQUEST_COMMIT_SIZE) != 0) {
        return BOOT_REQUEST_ERR_COMMIT;
    }

    return BOOT_REQUEST_OK;
}

boot_request_status_t boot_request_validate(
    const boot_request_record_t *record)
{
    if (record == NULL) {
        return BOOT_REQUEST_ERR_NULL;
    }
    if (record->format_version != BOOT_REQUEST_FORMAT_VERSION) {
        return BOOT_REQUEST_ERR_FORMAT;
    }
    if (record->record_size != BOOT_REQUEST_SIZE) {
        return BOOT_REQUEST_ERR_RECORD_SIZE;
    }
    if (record->state != BOOT_REQUEST_STATE_PENDING) {
        return BOOT_REQUEST_ERR_STATE;
    }
    if (record->reserved != UINT32_MAX) {
        return BOOT_REQUEST_ERR_RESERVED;
    }
    if (record->record_crc32 != boot_request_record_crc(record)) {
        return BOOT_REQUEST_ERR_CRC;
    }

    return BOOT_REQUEST_OK;
}

bool boot_request_identity_matches(
    const boot_request_record_t *record,
    const boot_package_identity_t *identity)
{
    if ((record == NULL) || (identity == NULL)) {
        return false;
    }

    return (record->firmware_version == identity->firmware_version) &&
           (record->application_size == identity->application_size) &&
           (record->application_crc32 == identity->application_crc32);
}
