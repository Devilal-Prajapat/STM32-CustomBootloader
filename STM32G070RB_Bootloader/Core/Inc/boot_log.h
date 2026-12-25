#ifndef BOOT_LOG_H
#define BOOT_LOG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_LOG_INFO = 0,
    BOOT_LOG_WARN,
    BOOT_LOG_ERROR
} boot_log_level_t;

typedef enum {
    BOOT_LOG_OK = 0,
    BOOT_LOG_ERR_UART
} boot_log_status_t;

boot_log_status_t boot_log_write(boot_log_level_t level, const char *message);
boot_log_status_t boot_log_hex32(boot_log_level_t level,
                                 const char *label,
                                 uint32_t value);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_LOG_H */
