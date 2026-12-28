#ifndef BOOT_PACKAGE_H
#define BOOT_PACKAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BOOT_PACKAGE_HEADER_SIZE             512U
#define BOOT_PACKAGE_MAX_APPLICATION_SIZE    (48U * 1024U - BOOT_PACKAGE_HEADER_SIZE)
#define BOOT_PACKAGE_MAGIC                   "FWMG"
#define BOOT_PACKAGE_HEADER_VERSION          2U

#define BOOT_PACKAGE_MAGIC_OFFSET            0U
#define BOOT_PACKAGE_HEADER_VERSION_OFFSET   4U
#define BOOT_PACKAGE_HEADER_SIZE_OFFSET      6U
#define BOOT_PACKAGE_APPLICATION_SIZE_OFFSET 8U
#define BOOT_PACKAGE_FIRMWARE_VERSION_OFFSET 12U
#define BOOT_PACKAGE_APPLICATION_CRC_OFFSET  16U
#define BOOT_PACKAGE_PAYLOAD_SHA256_OFFSET   20U
#define BOOT_PACKAGE_SIGNATURE_OFFSET        52U
#define BOOT_PACKAGE_PUBLIC_KEY_ID_OFFSET    116U
#define BOOT_PACKAGE_SECURITY_COUNTER_OFFSET 120U
#define BOOT_PACKAGE_RESERVED_OFFSET         124U
#define BOOT_PACKAGE_HEADER_CRC_OFFSET       508U

typedef enum {
    BOOT_PACKAGE_OK = 0,
    BOOT_PACKAGE_ERR_NULL,
    BOOT_PACKAGE_ERR_READER,
    BOOT_PACKAGE_ERR_HEADER_TRUNCATED,
    BOOT_PACKAGE_ERR_MAGIC,
    BOOT_PACKAGE_ERR_HEADER_VERSION,
    BOOT_PACKAGE_ERR_HEADER_SIZE,
    BOOT_PACKAGE_ERR_APPLICATION_SIZE,
    BOOT_PACKAGE_ERR_RESERVED,
    BOOT_PACKAGE_ERR_HEADER_CRC,
    BOOT_PACKAGE_ERR_CAPACITY,
    BOOT_PACKAGE_ERR_LENGTH,
    BOOT_PACKAGE_ERR_APPLICATION_CRC,
    BOOT_PACKAGE_ERR_PAYLOAD_SHA256
} boot_package_status_t;

typedef bool (*boot_package_read_fn)(void *context,
                                     size_t offset,
                                     uint8_t *destination,
                                     size_t length);

typedef struct {
    boot_package_read_fn read;
    void *context;
    size_t capacity;
    bool require_exact_length;
} boot_package_reader_t;

typedef struct {
    uint32_t firmware_version;
    uint32_t application_size;
    uint32_t application_crc32;
    uint32_t security_counter;
    uint8_t public_key_id[4];
    uint8_t payload_sha256[32];
    uint8_t signature[64];
} boot_package_identity_t;

/* Reader callbacks receive only ranges already checked against capacity. */
boot_package_status_t boot_package_reader_init(boot_package_reader_t *reader,
                                                boot_package_read_fn read,
                                                void *context,
                                                size_t capacity,
                                                bool require_exact_length);
boot_package_status_t boot_package_reader_init_memory(boot_package_reader_t *reader,
                                                       const uint8_t *memory,
                                                       size_t capacity,
                                                       bool require_exact_length);

/* Validates header and payload CRCs, then returns identity only on success. */
boot_package_status_t boot_package_validate(const boot_package_reader_t *reader,
                                             boot_package_identity_t *identity);

void boot_package_crc32_init(uint32_t *state);
void boot_package_crc32_update(uint32_t *state,
                               const uint8_t *data,
                               size_t length);
uint32_t boot_package_crc32_finalize(uint32_t state);
uint32_t boot_package_crc32(const uint8_t *data, size_t length);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_PACKAGE_H */