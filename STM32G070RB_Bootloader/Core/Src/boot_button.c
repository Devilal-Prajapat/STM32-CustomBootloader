#include "boot_button.h"

#include "boot_log.h"
#include "main.h"

void boot_button_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();

    gpio.Pin = BOOT_BUTTON_Pin;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BOOT_BUTTON_GPIO_Port, &gpio);
}

bool boot_button_is_pressed(void)
{
    return HAL_GPIO_ReadPin(BOOT_BUTTON_GPIO_Port, BOOT_BUTTON_Pin) ==
           BOOT_BUTTON_ACTIVE_LEVEL;
}

bool boot_button_check_update_request(void)
{
    if (!boot_button_is_pressed()) {
        return false;
    }

    HAL_Delay(BOOT_BUTTON_DEBOUNCE_MS);
    if (!boot_button_is_pressed()) {
        return false;
    }

    boot_log_write(BOOT_LOG_INFO, "Update mode button held at startup");
    return true;
}
