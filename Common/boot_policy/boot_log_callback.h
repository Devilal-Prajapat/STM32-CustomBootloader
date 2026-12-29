#ifndef BOOT_LOG_CALLBACK_H
#define BOOT_LOG_CALLBACK_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_POLICY_LOG_INFO = 0,
    BOOT_POLICY_LOG_WARN,
    BOOT_POLICY_LOG_ERROR
} boot_policy_log_level_t;

typedef void (*boot_policy_log_fn)(boot_policy_log_level_t level,
                                   const char *message);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_LOG_CALLBACK_H */
