#ifndef BOOT_INSTALL_H
#define BOOT_INSTALL_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_INSTALL_NO_REQUEST = 0,
    BOOT_INSTALL_OK,
    BOOT_INSTALL_ERR_ERASED_STATE,
    BOOT_INSTALL_ERR_STATE,
    BOOT_INSTALL_ERR_REQUEST,
    BOOT_INSTALL_ERR_JOURNAL,
    BOOT_INSTALL_ERR_IDENTITY,
    BOOT_INSTALL_ERR_SLOT_B,
    BOOT_INSTALL_ERR_FLASH,
    BOOT_INSTALL_ERR_SLOT_A
} boot_install_status_t;

boot_install_status_t boot_install_run(bool *installed);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_INSTALL_H */
