#ifndef BOOT_COMMON_AUTH_H
#define BOOT_COMMON_AUTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../boot_format/boot_package.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_COMMON_AUTH_OK = 0,
    BOOT_COMMON_AUTH_ERR_KEY_ID,
    BOOT_COMMON_AUTH_ERR_COUNTER,
    BOOT_COMMON_AUTH_ERR_SIGNATURE
} boot_common_auth_status_t;

typedef struct {
    const uint8_t *public_key;
    size_t public_key_length;
    const uint8_t *public_key_id;
    size_t public_key_id_length;
} boot_auth_config_t;

boot_common_auth_status_t boot_common_auth_verify(const boot_package_identity_t *identity,
                                                 const boot_auth_config_t *config);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_COMMON_AUTH_H */
