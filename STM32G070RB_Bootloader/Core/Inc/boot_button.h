#ifndef BOOT_BUTTON_H
#define BOOT_BUTTON_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void boot_button_init(void);
bool boot_button_is_pressed(void);
bool boot_button_check_update_request(void);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_BUTTON_H */
