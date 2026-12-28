#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "boot_package.h"
#include "boot_request.h"

static void write_u32_le(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

static void test_create_parse_and_identity(void)
{
    uint8_t buffer[BOOT_REQUEST_SIZE];
    boot_request_record_t record;
    boot_request_record_t parsed;
    boot_package_identity_t identity = {
        0x01020304UL,
        0x1234UL,
        0x89ABCDEFUL
    };

    assert(boot_request_create(&record, &identity) == BOOT_REQUEST_OK);
    assert(record.format_version == BOOT_REQUEST_FORMAT_VERSION);
    assert(record.record_size == BOOT_REQUEST_SIZE);
    assert(record.state == BOOT_REQUEST_STATE_PENDING);
    assert(record.reserved == UINT32_MAX);

    assert(boot_request_serialize(&record, buffer, sizeof(buffer)) == BOOT_REQUEST_OK);
    assert(memcmp(buffer, BOOT_REQUEST_MAGIC, 4U) == 0);
    assert(memcmp(buffer + BOOT_REQUEST_COMMIT_OFFSET,
                  BOOT_REQUEST_COMMIT_MARKER,
                  BOOT_REQUEST_COMMIT_SIZE) == 0);
    assert(boot_request_parse(&parsed, buffer, sizeof(buffer)) == BOOT_REQUEST_OK);
    assert(boot_request_identity_matches(&parsed, &identity));

    identity.application_crc32 ^= 1U;
    assert(!boot_request_identity_matches(&parsed, &identity));
}

static void test_corrupt_records(void)
{
    uint8_t buffer[BOOT_REQUEST_SIZE];
    boot_request_record_t record;
    boot_request_record_t parsed;
    boot_package_identity_t identity = {7U, 64U, 0x12345678UL};

    assert(boot_request_create(&record, &identity) == BOOT_REQUEST_OK);
    assert(boot_request_serialize(&record, buffer, sizeof(buffer)) == BOOT_REQUEST_OK);

    buffer[0] ^= 1U;
    assert(boot_request_parse(&parsed, buffer, sizeof(buffer)) == BOOT_REQUEST_ERR_MAGIC);

    assert(boot_request_serialize(&record, buffer, sizeof(buffer)) == BOOT_REQUEST_OK);
    write_u32_le(buffer + BOOT_REQUEST_CRC_OFFSET,
                 buffer[BOOT_REQUEST_CRC_OFFSET]);
    assert(boot_request_parse(&parsed, buffer, sizeof(buffer)) == BOOT_REQUEST_ERR_CRC);

    assert(boot_request_serialize(&record, buffer, sizeof(buffer)) == BOOT_REQUEST_OK);
    buffer[BOOT_REQUEST_RESERVED_OFFSET] = 0U;
    assert(boot_request_parse(&parsed, buffer, sizeof(buffer)) == BOOT_REQUEST_ERR_RESERVED);

    assert(boot_request_serialize(&record, buffer, sizeof(buffer)) == BOOT_REQUEST_OK);
    buffer[BOOT_REQUEST_COMMIT_OFFSET] ^= 1U;
    assert(boot_request_parse(&parsed, buffer, sizeof(buffer)) == BOOT_REQUEST_ERR_COMMIT);

    assert(boot_request_parse(&parsed, buffer, BOOT_REQUEST_SIZE - 1U) ==
           BOOT_REQUEST_ERR_CAPACITY);
}

static void test_invalid_struct_fields(void)
{
    boot_request_record_t record;
    boot_package_identity_t identity = {1U, 8U, 0xAABBCCDDUL};

    assert(boot_request_create(&record, &identity) == BOOT_REQUEST_OK);

    record.format_version = 2U;
    assert(boot_request_validate(&record) == BOOT_REQUEST_ERR_FORMAT);

    assert(boot_request_create(&record, &identity) == BOOT_REQUEST_OK);
    record.record_size = 39U;
    assert(boot_request_validate(&record) == BOOT_REQUEST_ERR_RECORD_SIZE);

    assert(boot_request_create(&record, &identity) == BOOT_REQUEST_OK);
    record.state = 0U;
    assert(boot_request_validate(&record) == BOOT_REQUEST_ERR_STATE);

    assert(boot_request_create(&record, &identity) == BOOT_REQUEST_OK);
    record.reserved = 0U;
    assert(boot_request_validate(&record) == BOOT_REQUEST_ERR_RESERVED);

    assert(boot_request_create(&record, &identity) == BOOT_REQUEST_OK);
    record.record_crc32 ^= 1U;
    assert(boot_request_validate(&record) == BOOT_REQUEST_ERR_CRC);
}

int main(void)
{
    test_create_parse_and_identity();
    test_corrupt_records();
    test_invalid_struct_fields();
    puts("Shared boot-request tests passed");
    return 0;
}
