#include "boot_update.h"

#include <string.h>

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
    return (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8U);
}

static uint32_t read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8U) |
           ((uint32_t)bytes[2] << 16U) |
           ((uint32_t)bytes[3] << 24U);
}

static uint32_t record_crc(const boot_update_record_t *record)
{
    uint8_t buffer[BOOT_UPDATE_SIZE];

    memset(buffer, 0xFF, sizeof(buffer));
    memcpy(buffer + BOOT_UPDATE_MAGIC_OFFSET, BOOT_UPDATE_MAGIC,
           sizeof(BOOT_UPDATE_MAGIC) - 1U);
    write_u16_le(buffer + BOOT_UPDATE_FORMAT_OFFSET, record->format_version);
    write_u16_le(buffer + BOOT_UPDATE_RECORD_SIZE_OFFSET, record->record_size);
    write_u32_le(buffer + BOOT_UPDATE_STATE_OFFSET, record->state);
    write_u32_le(buffer + BOOT_UPDATE_FIRMWARE_OFFSET, record->firmware_version);
    write_u32_le(buffer + BOOT_UPDATE_APP_SIZE_OFFSET, record->application_size);
    write_u32_le(buffer + BOOT_UPDATE_APP_CRC_OFFSET, record->application_crc32);
    write_u32_le(buffer + BOOT_UPDATE_RESERVED_OFFSET, record->reserved);

    return boot_package_crc32(buffer, BOOT_UPDATE_CRC_OFFSET);
}

boot_update_status_t boot_update_create_pending(
    boot_update_record_t *record,
    const boot_package_identity_t *identity)
{
    if ((record == NULL) || (identity == NULL)) {
        return BOOT_UPDATE_ERR_NULL;
    }

    record->format_version = BOOT_UPDATE_FORMAT_VERSION;
    record->record_size = BOOT_UPDATE_SIZE;
    record->state = BOOT_UPDATE_STATE_PENDING;
    record->firmware_version = identity->firmware_version;
    record->application_size = identity->application_size;
    record->application_crc32 = identity->application_crc32;
    record->reserved = UINT32_MAX;
    record->record_crc32 = record_crc(record);

    return BOOT_UPDATE_OK;
}

boot_update_status_t boot_update_set_state(
    boot_update_record_t *record,
    uint32_t state)
{
    if (record == NULL) {
        return BOOT_UPDATE_ERR_NULL;
    }
    if ((state != BOOT_UPDATE_STATE_PENDING) &&
        (state != BOOT_UPDATE_STATE_INSTALLING) &&
        (state != BOOT_UPDATE_STATE_TESTING) &&
        (state != BOOT_UPDATE_STATE_SUCCESS)) {
        return BOOT_UPDATE_ERR_STATE;
    }

    record->state = state;
    record->record_crc32 = record_crc(record);
    return BOOT_UPDATE_OK;
}

boot_update_status_t boot_update_serialize(
    const boot_update_record_t *record,
    uint8_t *buffer,
    size_t capacity)
{
    boot_update_status_t status;

    if ((record == NULL) || (buffer == NULL)) {
        return BOOT_UPDATE_ERR_NULL;
    }
    if (capacity < BOOT_UPDATE_SIZE) {
        return BOOT_UPDATE_ERR_CAPACITY;
    }

    status = boot_update_validate(record);
    if (status != BOOT_UPDATE_OK) {
        return status;
    }

    memset(buffer, 0xFF, BOOT_UPDATE_SIZE);
    memcpy(buffer + BOOT_UPDATE_MAGIC_OFFSET, BOOT_UPDATE_MAGIC,
           sizeof(BOOT_UPDATE_MAGIC) - 1U);
    write_u16_le(buffer + BOOT_UPDATE_FORMAT_OFFSET, record->format_version);
    write_u16_le(buffer + BOOT_UPDATE_RECORD_SIZE_OFFSET, record->record_size);
    write_u32_le(buffer + BOOT_UPDATE_STATE_OFFSET, record->state);
    write_u32_le(buffer + BOOT_UPDATE_FIRMWARE_OFFSET, record->firmware_version);
    write_u32_le(buffer + BOOT_UPDATE_APP_SIZE_OFFSET, record->application_size);
    write_u32_le(buffer + BOOT_UPDATE_APP_CRC_OFFSET, record->application_crc32);
    write_u32_le(buffer + BOOT_UPDATE_CRC_OFFSET, record->record_crc32);
    write_u32_le(buffer + BOOT_UPDATE_RESERVED_OFFSET, record->reserved);
    memcpy(buffer + BOOT_UPDATE_COMMIT_OFFSET, BOOT_UPDATE_COMMIT_MARKER,
           BOOT_UPDATE_COMMIT_SIZE);

    return BOOT_UPDATE_OK;
}

boot_update_status_t boot_update_parse(
    boot_update_record_t *record,
    const uint8_t *buffer,
    size_t capacity)
{
    boot_update_status_t status;

    if ((record == NULL) || (buffer == NULL)) {
        return BOOT_UPDATE_ERR_NULL;
    }
    if (capacity < BOOT_UPDATE_SIZE) {
        return BOOT_UPDATE_ERR_CAPACITY;
    }
    if (memcmp(buffer + BOOT_UPDATE_MAGIC_OFFSET,
               BOOT_UPDATE_MAGIC,
               sizeof(BOOT_UPDATE_MAGIC) - 1U) != 0) {
        return BOOT_UPDATE_ERR_MAGIC;
    }

    memset(record, 0, sizeof(*record));
    record->format_version = read_u16_le(buffer + BOOT_UPDATE_FORMAT_OFFSET);
    record->record_size = read_u16_le(buffer + BOOT_UPDATE_RECORD_SIZE_OFFSET);
    record->state = read_u32_le(buffer + BOOT_UPDATE_STATE_OFFSET);
    record->firmware_version = read_u32_le(buffer + BOOT_UPDATE_FIRMWARE_OFFSET);
    record->application_size = read_u32_le(buffer + BOOT_UPDATE_APP_SIZE_OFFSET);
    record->application_crc32 = read_u32_le(buffer + BOOT_UPDATE_APP_CRC_OFFSET);
    record->record_crc32 = read_u32_le(buffer + BOOT_UPDATE_CRC_OFFSET);
    record->reserved = read_u32_le(buffer + BOOT_UPDATE_RESERVED_OFFSET);

    status = boot_update_validate(record);
    if (status != BOOT_UPDATE_OK) {
        return status;
    }
    if (memcmp(buffer + BOOT_UPDATE_COMMIT_OFFSET,
               BOOT_UPDATE_COMMIT_MARKER,
               BOOT_UPDATE_COMMIT_SIZE) != 0) {
        return BOOT_UPDATE_ERR_COMMIT;
    }

    return BOOT_UPDATE_OK;
}

boot_update_status_t boot_update_validate(
    const boot_update_record_t *record)
{
    if (record == NULL) {
        return BOOT_UPDATE_ERR_NULL;
    }
    if (record->format_version != BOOT_UPDATE_FORMAT_VERSION) {
        return BOOT_UPDATE_ERR_FORMAT;
    }
    if (record->record_size != BOOT_UPDATE_SIZE) {
        return BOOT_UPDATE_ERR_RECORD_SIZE;
    }
    if ((record->state != BOOT_UPDATE_STATE_PENDING) &&
        (record->state != BOOT_UPDATE_STATE_INSTALLING) &&
        (record->state != BOOT_UPDATE_STATE_TESTING) &&
        (record->state != BOOT_UPDATE_STATE_SUCCESS)) {
        return BOOT_UPDATE_ERR_STATE;
    }
    if (record->reserved != UINT32_MAX) {
        return BOOT_UPDATE_ERR_RESERVED;
    }
    if (record->record_crc32 != record_crc(record)) {
        return BOOT_UPDATE_ERR_CRC;
    }
    return BOOT_UPDATE_OK;
}

bool boot_update_identity_matches(
    const boot_update_record_t *record,
    const boot_package_identity_t *identity)
{
    return (record != NULL) && (identity != NULL) &&
           (record->firmware_version == identity->firmware_version) &&
           (record->application_size == identity->application_size) &&
           (record->application_crc32 == identity->application_crc32);
}
