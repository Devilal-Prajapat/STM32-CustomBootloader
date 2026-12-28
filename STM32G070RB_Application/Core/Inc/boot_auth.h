#ifndef BOOT_AUTH_H
#define BOOT_AUTH_H

#include <stdbool.h>
#include <stdint.h>

#include "boot_package.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_AUTH_OK = 0,
    BOOT_AUTH_ERR_KEY_ID,
    BOOT_AUTH_ERR_COUNTER,
    BOOT_AUTH_ERR_SIGNATURE
} boot_auth_status_t;

boot_auth_status_t boot_auth_verify(const boot_package_identity_t *identity);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_AUTH_H */
