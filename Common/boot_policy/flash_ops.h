#ifndef BOOT_FLASH_OPS_H
#define BOOT_FLASH_OPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_FLASH_OP_OK = 0,
    BOOT_FLASH_OP_ERR_RANGE,
    BOOT_FLASH_OP_ERR_ERASE,
    BOOT_FLASH_OP_ERR_PROGRAM,
    BOOT_FLASH_OP_ERR_READ,
    BOOT_FLASH_OP_ERR_VERIFY
} boot_flash_op_status_t;

typedef struct {
    boot_flash_op_status_t (*read)(uint32_t address,
                                   void *destination,
                                   size_t length);
    boot_flash_op_status_t (*erase)(uint32_t address,
                                    size_t length);
    boot_flash_op_status_t (*program)(uint32_t address,
                                      const void *source,
                                      size_t length);
    boot_flash_op_status_t (*verify)(uint32_t address,
                                     const void *expected,
                                     size_t length);
} boot_flash_ops_t;

#ifdef __cplusplus
}
#endif

#endif /* BOOT_FLASH_OPS_H */
