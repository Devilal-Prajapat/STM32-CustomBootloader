#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "boot_package.h"

#define TEST_APP_BASE 0x08003200UL
#define TEST_SRAM_TOP 0x20009000UL
#define TEST_PACKAGE_CAPACITY \
    (BOOT_PACKAGE_HEADER_SIZE + BOOT_PACKAGE_MAX_APPLICATION_SIZE)

typedef struct {
    const uint8_t *bytes;
    size_t capacity;
    size_t greatest_requested_end;
    bool out_of_bounds;
} test_reader_context_t;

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

static void refresh_header_crc(uint8_t *package)
{
    write_u32_le(package + BOOT_PACKAGE_HEADER_CRC_OFFSET,
                 boot_package_crc32(package, BOOT_PACKAGE_HEADER_CRC_OFFSET));
}

static size_t make_package(uint8_t *package,
                           uint32_t application_size,
                           uint32_t firmware_version)
{
    size_t index;
    size_t package_size = BOOT_PACKAGE_HEADER_SIZE + (size_t)application_size;

    memset(package, 0xFF, package_size);
    memcpy(package + BOOT_PACKAGE_MAGIC_OFFSET,
           BOOT_PACKAGE_MAGIC,
           sizeof(BOOT_PACKAGE_MAGIC) - 1U);
    write_u16_le(package + BOOT_PACKAGE_HEADER_VERSION_OFFSET,
                 BOOT_PACKAGE_HEADER_VERSION);
    write_u16_le(package + BOOT_PACKAGE_HEADER_SIZE_OFFSET,
                 BOOT_PACKAGE_HEADER_SIZE);
    write_u32_le(package + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET,
                 application_size);
    write_u32_le(package + BOOT_PACKAGE_FIRMWARE_VERSION_OFFSET,
                 firmware_version);

    for (index = 0U; index < application_size; ++index) {
        package[BOOT_PACKAGE_HEADER_SIZE + index] =
            (uint8_t)((index * 37U + 11U) & 0xFFU);
    }

    write_u32_le(package + BOOT_PACKAGE_APPLICATION_CRC_OFFSET,
                 boot_package_crc32(package + BOOT_PACKAGE_HEADER_SIZE,
                                    application_size));
    refresh_header_crc(package);
    return package_size;
}

static bool bounded_test_read(void *context,
                              size_t offset,
                              uint8_t *destination,
                              size_t length)
{
    test_reader_context_t *test_reader = (test_reader_context_t *)context;

    if ((offset > test_reader->capacity) ||
        (length > (test_reader->capacity - offset))) {
        test_reader->out_of_bounds = true;
        return false;
    }

    if ((offset + length) > test_reader->greatest_requested_end) {
        test_reader->greatest_requested_end = offset + length;
    }
    memcpy(destination, test_reader->bytes + offset, length);
    return true;
}

static boot_package_status_t validate_memory(const uint8_t *bytes,
                                            size_t capacity,
                                            bool exact_length,
                                            boot_package_identity_t *identity)
{
    boot_package_reader_t reader;
    boot_package_status_t status = boot_package_reader_init_memory(&reader,
                                                                    bytes,
                                                                    capacity,
                                                                    exact_length);
    if (status != BOOT_PACKAGE_OK) {
        return status;
    }
    return boot_package_validate(&reader, identity);
}

static void test_crc_known_answer(void)
{
    static const uint8_t known_answer[] = "123456789";

    assert(boot_package_crc32(known_answer, sizeof(known_answer) - 1U) ==
           0xCBF43926UL);
    assert(boot_package_crc32(NULL, 0U) == 0U);
}

static void test_valid_boundaries_and_identity(void)
{
    static uint8_t package[TEST_PACKAGE_CAPACITY];
    boot_package_identity_t identity;
    size_t package_size;

    package_size = make_package(package, 8U, 0x01020304UL);
    assert(validate_memory(package, package_size, true, &identity) == BOOT_PACKAGE_OK);
    assert(identity.firmware_version == 0x01020304UL);
    assert(identity.application_size == 8U);
    assert(identity.application_crc32 ==
           boot_package_crc32(package + BOOT_PACKAGE_HEADER_SIZE, 8U));

    package_size = make_package(package,
                                BOOT_PACKAGE_MAX_APPLICATION_SIZE,
                                0xFFFFFFFFUL);
    assert(validate_memory(package, package_size, true, &identity) == BOOT_PACKAGE_OK);
    assert(identity.firmware_version == 0xFFFFFFFFUL);
    assert(identity.application_size == BOOT_PACKAGE_MAX_APPLICATION_SIZE);

    assert(validate_memory(package,
                           TEST_PACKAGE_CAPACITY,
                           false,
                           &identity) == BOOT_PACKAGE_OK);
}

static void test_invalid_headers_and_crcs(void)
{
    static uint8_t package[TEST_PACKAGE_CAPACITY];
    boot_package_identity_t identity;
    size_t package_size = make_package(package, 64U, 7U);

    package[BOOT_PACKAGE_MAGIC_OFFSET] = (uint8_t)'X';
    assert(validate_memory(package, package_size, true, &identity) == BOOT_PACKAGE_ERR_MAGIC);

    make_package(package, 64U, 7U);
    write_u16_le(package + BOOT_PACKAGE_HEADER_VERSION_OFFSET, 2U);
    refresh_header_crc(package);
    assert(validate_memory(package, package_size, true, &identity) ==
           BOOT_PACKAGE_ERR_HEADER_VERSION);

    make_package(package, 64U, 7U);
    write_u16_le(package + BOOT_PACKAGE_HEADER_SIZE_OFFSET, 511U);
    refresh_header_crc(package);
    assert(validate_memory(package, package_size, true, &identity) ==
           BOOT_PACKAGE_ERR_HEADER_SIZE);

    make_package(package, 64U, 7U);
    package[BOOT_PACKAGE_HEADER_CRC_OFFSET] ^= 1U;
    assert(validate_memory(package, package_size, true, &identity) ==
           BOOT_PACKAGE_ERR_HEADER_CRC);

    make_package(package, 64U, 7U);
    package[BOOT_PACKAGE_HEADER_SIZE] ^= 1U;
    assert(validate_memory(package, package_size, true, &identity) ==
           BOOT_PACKAGE_ERR_APPLICATION_CRC);

    make_package(package, 64U, 7U);
    package[BOOT_PACKAGE_RESERVED_OFFSET] = 0U;
    refresh_header_crc(package);
    assert(validate_memory(package, package_size, true, &identity) ==
           BOOT_PACKAGE_ERR_RESERVED);
}

static void test_invalid_sizes_and_lengths(void)
{
    static uint8_t package[TEST_PACKAGE_CAPACITY];
    boot_package_identity_t identity;
    size_t package_size = make_package(package, 64U, 7U);

    write_u32_le(package + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET, 7U);
    refresh_header_crc(package);
    assert(validate_memory(package, package_size, true, &identity) ==
           BOOT_PACKAGE_ERR_APPLICATION_SIZE);

    make_package(package, 64U, 7U);
    write_u32_le(package + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET,
                 BOOT_PACKAGE_MAX_APPLICATION_SIZE + 1U);
    refresh_header_crc(package);
    assert(validate_memory(package, TEST_PACKAGE_CAPACITY, false, &identity) ==
           BOOT_PACKAGE_ERR_APPLICATION_SIZE);

    make_package(package, 64U, 7U);
    assert(validate_memory(package,
                           package_size - 1U,
                           true,
                           &identity) == BOOT_PACKAGE_ERR_CAPACITY);
    assert(validate_memory(package,
                           package_size - 1U,
                           false,
                           &identity) == BOOT_PACKAGE_ERR_CAPACITY);
    assert(validate_memory(package,
                           package_size + 1U,
                           true,
                           &identity) == BOOT_PACKAGE_ERR_LENGTH);
    assert(validate_memory(package,
                           BOOT_PACKAGE_HEADER_SIZE - 1U,
                           false,
                           &identity) == BOOT_PACKAGE_ERR_HEADER_TRUNCATED);
}

static void test_malformed_header_never_reads_past_capacity(void)
{
    static uint8_t package[BOOT_PACKAGE_HEADER_SIZE + 8U];
    test_reader_context_t context;
    boot_package_reader_t reader;
    boot_package_identity_t identity;

    make_package(package, 8U, 1U);
    write_u32_le(package + BOOT_PACKAGE_APPLICATION_SIZE_OFFSET, 0xFFFFFFFFUL);
    refresh_header_crc(package);

    context.bytes = package;
    context.capacity = sizeof(package);
    context.greatest_requested_end = 0U;
    context.out_of_bounds = false;
    assert(boot_package_reader_init(&reader,
                                    bounded_test_read,
                                    &context,
                                    context.capacity,
                                    false) == BOOT_PACKAGE_OK);
    assert(boot_package_validate(&reader, &identity) ==
           BOOT_PACKAGE_ERR_APPLICATION_SIZE);
    assert(!context.out_of_bounds);
    assert(context.greatest_requested_end == BOOT_PACKAGE_HEADER_SIZE);
}

static int parse_package_file(const char *path)
{
    static uint8_t package[TEST_PACKAGE_CAPACITY];
    boot_package_identity_t identity;
    FILE *file = fopen(path, "rb");
    size_t length;
    bool read_failed;
    boot_package_status_t status;

    if (file == NULL) {
        return 2;
    }
    length = fread(package, 1U, sizeof(package), file);
    read_failed = (ferror(file) != 0);
    if (fclose(file) != 0) {
        read_failed = true;
    }
    if (read_failed) {
        return 2;
    }

    status = validate_memory(package, length, true, &identity);
    if (status != BOOT_PACKAGE_OK) {
        (void)printf("ERROR %u\n", (unsigned int)status);
        return 1;
    }

    (void)printf("OK %u %u %08X\n",
                 (unsigned int)identity.firmware_version,
                 (unsigned int)identity.application_size,
                 (unsigned int)identity.application_crc32);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        return parse_package_file(argv[1]);
    }

    test_crc_known_answer();
    test_valid_boundaries_and_identity();
    test_invalid_headers_and_crcs();
    test_invalid_sizes_and_lengths();
    test_malformed_header_never_reads_past_capacity();
    (void)puts("Shared package-format tests passed");
    return 0;
}