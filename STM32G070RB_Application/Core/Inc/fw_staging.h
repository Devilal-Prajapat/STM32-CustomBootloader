#ifndef FW_STAGING_H
#define FW_STAGING_H

#include <stddef.h>
#include <stdint.h>

#define FW_STAGING_CHUNK_SIZE 128U

typedef enum {
    FW_STAGING_OK = 0,
    FW_STAGING_INVALID_ARGUMENT,
    FW_STAGING_RECOVERY_STATE,
    FW_STAGING_FLASH_ERROR,
    FW_STAGING_INVALID_IMAGE
} fw_staging_status_t;

fw_staging_status_t fw_staging_begin(uint32_t package_size);
fw_staging_status_t fw_staging_write(const uint8_t *data, size_t length);
fw_staging_status_t fw_staging_finish(void);
void fw_staging_abort(void);

#endif