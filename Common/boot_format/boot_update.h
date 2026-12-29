#ifndef BOOT_UPDATE_H
#define BOOT_UPDATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "boot_package.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOOT_UPDATE_SIZE 48U
#define BOOT_UPDATE_FORMAT_VERSION 2U
#define BOOT_UPDATE_STATE_PENDING 1U
#define BOOT_UPDATE_STATE_INSTALLING 2U
#define BOOT_UPDATE_STATE_TESTING      3U
#define BOOT_UPDATE_STATE_SUCCESS      4U
#define BOOT_UPDATE_STATE_ROLLBACK     5U
#define BOOT_UPDATE_STATE_FINALIZING   6U

#define BOOT_UPDATE_SWAP_PHASE_MASK 0xFFFF0000UL
#define BOOT_UPDATE_SWAP_PHASE_BACKUP 0x00010000UL
#define BOOT_UPDATE_SWAP_PHASE_COMPLETE 0x00020000UL
#define BOOT_UPDATE_SWAP_INDEX_MASK 0x0000FFFFUL

#define BOOT_UPDATE_MAGIC_OFFSET 0U
#define BOOT_UPDATE_FORMAT_OFFSET 4U
#define BOOT_UPDATE_RECORD_SIZE_OFFSET 6U
#define BOOT_UPDATE_STATE_OFFSET 8U
#define BOOT_UPDATE_FIRMWARE_OFFSET 12U
#define BOOT_UPDATE_APP_SIZE_OFFSET 16U
#define BOOT_UPDATE_APP_CRC_OFFSET 20U
#define BOOT_UPDATE_CRC_OFFSET 24U
#define BOOT_UPDATE_RESERVED_OFFSET 28U
#define BOOT_UPDATE_COMMIT_OFFSET 32U
#define BOOT_UPDATE_COMMIT_SIZE 8U
#define BOOT_UPDATE_SEQUENCE_OFFSET 40U
#define BOOT_UPDATE_SECURITY_COUNTER_OFFSET 44U

#define BOOT_UPDATE_MAGIC "BJNL"
#define BOOT_UPDATE_COMMIT_MARKER "BJNLCMIT"

#define BOOT_UPDATE_JOURNAL_PAGE_SIZE 2048U
#define BOOT_UPDATE_JOURNAL_SLOT_COUNT (BOOT_UPDATE_JOURNAL_PAGE_SIZE / BOOT_UPDATE_SIZE)

typedef enum {
    BOOT_UPDATE_OK = 0,
    BOOT_UPDATE_ERR_NULL,
    BOOT_UPDATE_ERR_CAPACITY,
    BOOT_UPDATE_ERR_MAGIC,
    BOOT_UPDATE_ERR_FORMAT,
    BOOT_UPDATE_ERR_RECORD_SIZE,
    BOOT_UPDATE_ERR_STATE,
    BOOT_UPDATE_ERR_CRC,
    BOOT_UPDATE_ERR_RESERVED,
    BOOT_UPDATE_ERR_COMMIT,
    BOOT_UPDATE_ERR_IDENTITY
} boot_update_status_t;

typedef struct {
    uint16_t format_version;
    uint16_t record_size;
    uint32_t state;
    uint32_t firmware_version;
    uint32_t application_size;
    uint32_t application_crc32;
    uint32_t record_crc32;
    uint32_t reserved;
    uint32_t sequence;
    uint32_t security_counter;
} boot_update_record_t;

boot_update_status_t boot_update_create_pending(
    boot_update_record_t *record,
    const boot_package_identity_t *identity);

boot_update_status_t boot_update_set_state(
    boot_update_record_t *record,
    uint32_t state);

boot_update_status_t boot_update_serialize(
    const boot_update_record_t *record,
    uint8_t *buffer,
    size_t capacity);

boot_update_status_t boot_update_parse(
    boot_update_record_t *record,
    const uint8_t *buffer,
    size_t capacity);

boot_update_status_t boot_update_validate(
    const boot_update_record_t *record);

bool boot_update_identity_matches(
    const boot_update_record_t *record,
    const boot_package_identity_t *identity);

boot_update_status_t boot_update_find_latest(
    boot_update_record_t *record,
    const uint8_t *page,
    size_t capacity,
    size_t *slot_offset);

boot_update_status_t boot_update_find_append_slot(
    const uint8_t *page,
    size_t capacity,
    size_t *slot_offset);

boot_update_status_t boot_update_advance_sequence(
    boot_update_record_t *record);

boot_update_status_t boot_update_set_sequence(
    boot_update_record_t *record,
    uint32_t sequence);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_UPDATE_H */
