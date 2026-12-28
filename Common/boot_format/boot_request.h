#ifndef BOOT_REQUEST_H
#define BOOT_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "boot_package.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOOT_REQUEST_SIZE          40U
#define BOOT_REQUEST_FORMAT_VERSION 1U
#define BOOT_REQUEST_STATE_PENDING  1U

#define BOOT_REQUEST_MAGIC_OFFSET       0U
#define BOOT_REQUEST_FORMAT_OFFSET      4U
#define BOOT_REQUEST_RECORD_SIZE_OFFSET 6U
#define BOOT_REQUEST_STATE_OFFSET       8U
#define BOOT_REQUEST_FIRMWARE_OFFSET    12U
#define BOOT_REQUEST_APP_SIZE_OFFSET    16U
#define BOOT_REQUEST_APP_CRC_OFFSET     20U
#define BOOT_REQUEST_CRC_OFFSET         24U
#define BOOT_REQUEST_RESERVED_OFFSET    28U
#define BOOT_REQUEST_COMMIT_OFFSET      32U
#define BOOT_REQUEST_COMMIT_SIZE        8U

#define BOOT_REQUEST_MAGIC "BPRQ"
#define BOOT_REQUEST_COMMIT_MARKER "BPRQCMIT"

typedef enum {
    BOOT_REQUEST_OK = 0,
    BOOT_REQUEST_ERR_NULL,
    BOOT_REQUEST_ERR_CAPACITY,
    BOOT_REQUEST_ERR_MAGIC,
    BOOT_REQUEST_ERR_FORMAT,
    BOOT_REQUEST_ERR_RECORD_SIZE,
    BOOT_REQUEST_ERR_STATE,
    BOOT_REQUEST_ERR_CRC,
    BOOT_REQUEST_ERR_RESERVED,
    BOOT_REQUEST_ERR_COMMIT,
    BOOT_REQUEST_ERR_IDENTITY
} boot_request_status_t;

typedef struct {
    uint16_t format_version;
    uint16_t record_size;
    uint32_t state;
    uint32_t firmware_version;
    uint32_t application_size;
    uint32_t application_crc32;
    uint32_t record_crc32;
    uint32_t reserved;
} boot_request_record_t;

boot_request_status_t boot_request_create(
    boot_request_record_t *record,
    const boot_package_identity_t *identity);

boot_request_status_t boot_request_serialize(
    const boot_request_record_t *record,
    uint8_t *buffer,
    size_t capacity);

boot_request_status_t boot_request_parse(
    boot_request_record_t *record,
    const uint8_t *buffer,
    size_t capacity);

boot_request_status_t boot_request_validate(
    const boot_request_record_t *record);

bool boot_request_identity_matches(
    const boot_request_record_t *record,
    const boot_package_identity_t *identity);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_REQUEST_H */
