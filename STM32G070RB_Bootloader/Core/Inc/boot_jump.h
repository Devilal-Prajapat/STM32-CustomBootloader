#ifndef BOOT_JUMP_H
#define BOOT_JUMP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_JUMP_OK = 0,
    BOOT_JUMP_ERR_IMAGE_VALIDATION,
    BOOT_JUMP_ERR_INVALID_VECTOR
} boot_jump_status_t;

boot_jump_status_t boot_jump_to_slot_a(void);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_JUMP_H */
