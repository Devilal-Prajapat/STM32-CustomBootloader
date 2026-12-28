#include "boot_package.h"
#include "boot_sha256.h"
#include "boot_log.h"

#include <limits.h>
#include <string.h>

#define BOOT_PACKAGE_HEADER_CRC_LENGTH BOOT_PACKAGE_HEADER_CRC_OFFSET
#define BOOT_PACKAGE_CRC_CHUNK_SIZE    128U

static uint16_t boot_package_read_u16_le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8U));
}

static uint32_t boot_package_read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8U) |
           ((uint32_t)bytes[2] << 16U) |
           ((uint32_t)bytes[3] << 24U);
}

static bool boot_package_read_bounded(const boot_package_reader_t *reader,
                                      size_t offset,
                                      uint8_t *destination,
                                      size_t length)
{
    if ((offset > reader->capacity) ||
        (length > (reader->capacity - offset))) {
        return false;
    }

    if ((length != 0U) && (destination == NULL)) {
        return false;
    }

    if (length == 0U) {
        return true;
    }

    return reader->read(reader->context, offset, destination, length);
}

static bool boot_package_memory_read(void *context,
                                     size_t offset,
                                     uint8_t *destination,
                                     size_t length)
{
    const uint8_t *memory = (const uint8_t *)context;

    if ((memory == NULL) || (destination == NULL)) {
        return false;
    }

    memcpy(destination, memory + offset, length);
    return true;
}

boot_package_status_t boot_package_reader_init(boot_package_reader_t *reader,
                                                boot_package_read_fn read,
                                                void *context,
                                                size_t capacity,
                                                bool require_exact_length)
{
    if ((reader == NULL) || (read == NULL)) {
        return BOOT_PACKAGE_ERR_NULL;
    }

    reader->read = read;
    reader->context = context;
    reader->capacity = capacity;
    reader->require_exact_length = require_exact_length;
    return BOOT_PACKAGE_OK;
}

boot_package_status_t boot_package_reader_init_memory(boot_package_reader_t *reader,
                                                       const uint8_t *memory,
                                                       size_t capacity,
                                                       bool require_exact_length)
{
    if (memory == NULL) {
        return BOOT_PACKAGE_ERR_NULL;
    }

    return boot_package_reader_init(reader,
                                    boot_package_memory_read,
                                    (void *)memory,
                                    capacity,
                                    require_exact_length);
}

void boot_package_crc32_init(uint32_t *state)
{
    if (state != NULL) {
        *state = 0xFFFFFFFFUL;
    }
}

void boot_package_crc32_update(uint32_t *state,
                               const uint8_t *data,
                               size_t length)
{
    uint32_t crc;
    size_t index;
    unsigned int bit;

    if ((state == NULL) || (data == NULL)) {
        return;
    }

    crc = *state;
    for (index = 0U; index < length; ++index) {
        crc ^= (uint32_t)data[index];
        for (bit = 0U; bit < 8U; ++bit) {
            if ((crc & 1UL) != 0UL) {
                crc = (crc >> 1U) ^ 0xEDB88320UL;
            } else {
                crc >>= 1U;
            }
        }
    }
    *state = crc;
}

uint32_t boot_package_crc32_finalize(uint32_t state)
{
    return state ^ 0xFFFFFFFFUL;
}

uint32_t boot_package_crc32(const uint8_t *data, size_t length)
{
    uint32_t state;

    boot_package_crc32_init(&state);
    if ((data != NULL) && (length != 0U)) {
        boot_package_crc32_update(&state, data, length);
    }
    return boot_package_crc32_finalize(state);
}

boot_package_status_t boot_package_validate(const boot_package_reader_t *reader,
                                             boot_package_identity_t *identity)
{
    uint8_t header[BOOT_PACKAGE_HEADER_SIZE];
    uint8_t chunk[BOOT_PACKAGE_CRC_CHUNK_SIZE];
    boot_package_identity_t parsed_identity;
    uint32_t stored_header_crc;
    uint32_t stored_application_crc;
    uint32_t crc_state;
    boot_sha256_ctx_t sha256_ctx;
    uint8_t computed_payload_sha256[32];
    size_t package_size;
    size_t offset;
    size_t remaining;
    size_t index;

    if ((reader == NULL) || (identity == NULL) || (reader->read == NULL)) {
        return BOOT_PACKAGE_ERR_NULL;
    }

    if (reader->capacity < BOOT_PACKAGE_HEADER_SIZE) {
        return BOOT_PACKAGE_ERR_HEADER_TRUNCATED;
    }

    if (!boot_package_read_bounded(reader, 0U, header, sizeof(header))) {
        return BOOT_PACKAGE_ERR_READER;
    }

    if (memcmp(header + BOOT_PACKAGE_MAGIC_OFFSET,
               BOOT_PACKAGE_MAGIC,
               sizeof(BOOT_PACKAGE_MAGIC) - 1U) != 0) {
        return BOOT_PACKAGE_ERR_MAGIC;
    }

    if (boot_package_read_u16_le(header + BOOT_PACKAGE_HEADER_VERSION_OFFSET) !=
        BOOT_PACKAGE_HEADER_VERSION) {
        return BOOT_PACKAGE_ERR_HEADER_VERSION;
    }

    if (boot_package_read_u16_le(header + BOOT_PACKAGE_HEADER_SIZE_OFFSET) !=
        BOOT_PACKAGE_HEADER_SIZE) {
        return BOOT_PACKAGE_ERR_HEADER_SIZE;
    }

    parsed_identity.application_size =
        boot_package_read_u32_le(header + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET);
    parsed_identity.firmware_version =
        boot_package_read_u32_le(header + BOOT_PACKAGE_FIRMWARE_VERSION_OFFSET);
    parsed_identity.security_counter =
        boot_package_read_u32_le(header + BOOT_PACKAGE_SECURITY_COUNTER_OFFSET);
    memcpy(parsed_identity.public_key_id,
           header + BOOT_PACKAGE_PUBLIC_KEY_ID_OFFSET,
           sizeof(parsed_identity.public_key_id));
    memcpy(parsed_identity.payload_sha256,
           header + BOOT_PACKAGE_PAYLOAD_SHA256_OFFSET,
           sizeof(parsed_identity.payload_sha256));
    memcpy(parsed_identity.signature,
           header + BOOT_PACKAGE_SIGNATURE_OFFSET,
           sizeof(parsed_identity.signature));
    stored_application_crc =
        boot_package_read_u32_le(header + BOOT_PACKAGE_APPLICATION_CRC_OFFSET);
    stored_header_crc =
        boot_package_read_u32_le(header + BOOT_PACKAGE_HEADER_CRC_OFFSET);

    if ((parsed_identity.application_size < 8U) ||
        (parsed_identity.application_size > BOOT_PACKAGE_MAX_APPLICATION_SIZE)) {
        return BOOT_PACKAGE_ERR_APPLICATION_SIZE;
    }

    for (index = BOOT_PACKAGE_RESERVED_OFFSET;
         index < BOOT_PACKAGE_HEADER_CRC_OFFSET;
         ++index) {
        if (header[index] != 0xFFU) {
            return BOOT_PACKAGE_ERR_RESERVED;
        }
    }

    if (boot_package_crc32(header, BOOT_PACKAGE_HEADER_CRC_LENGTH) !=
        stored_header_crc) {
        return BOOT_PACKAGE_ERR_HEADER_CRC;
    }

    {
        uint64_t size_t_limit = (uint64_t)SIZE_MAX;
        uint64_t application_size = (uint64_t)parsed_identity.application_size;

        if (application_size > (size_t_limit - (uint64_t)BOOT_PACKAGE_HEADER_SIZE)) {
            return BOOT_PACKAGE_ERR_APPLICATION_SIZE;
        }
    }
    package_size = (size_t)BOOT_PACKAGE_HEADER_SIZE +
                   (size_t)parsed_identity.application_size;

    if (package_size > reader->capacity) {
        return BOOT_PACKAGE_ERR_CAPACITY;
    }
    if (reader->require_exact_length && (package_size != reader->capacity)) {
        return BOOT_PACKAGE_ERR_LENGTH;
    }

    boot_package_crc32_init(&crc_state);
    boot_sha256_init(&sha256_ctx);
    offset = BOOT_PACKAGE_HEADER_SIZE;
    remaining = parsed_identity.application_size;
    while (remaining != 0U) {
        size_t chunk_length = remaining;

        if (chunk_length > sizeof(chunk)) {
            chunk_length = sizeof(chunk);
        }
        if (!boot_package_read_bounded(reader, offset, chunk, chunk_length)) {
            return BOOT_PACKAGE_ERR_READER;
        }

        boot_package_crc32_update(&crc_state, chunk, chunk_length);
        boot_sha256_update(&sha256_ctx, chunk, chunk_length);
        offset += chunk_length;
        remaining -= chunk_length;
    }

    parsed_identity.application_crc32 = boot_package_crc32_finalize(crc_state);
    if (parsed_identity.application_crc32 != stored_application_crc) {
        return BOOT_PACKAGE_ERR_APPLICATION_CRC;
    }

    /* Payload SHA-256 calculation */
    boot_sha256_final(&sha256_ctx, computed_payload_sha256);
    if (memcmp(computed_payload_sha256,
               parsed_identity.payload_sha256,
               sizeof(computed_payload_sha256)) != 0) {
        boot_log_write(BOOT_LOG_ERROR, "Payload SHA-256 mismatch");
        return BOOT_PACKAGE_ERR_PAYLOAD_SHA256;
    }

    boot_log_write(BOOT_LOG_INFO, "Payload SHA-256 validation passed");
    boot_log_hex32(BOOT_LOG_INFO, "Application size: ",
                   parsed_identity.application_size);

    *identity = parsed_identity;
    return BOOT_PACKAGE_OK;
}