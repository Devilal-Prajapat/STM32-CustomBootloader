#ifndef FW_UART_H
#define FW_UART_H

#include "stm32g0xx_hal.h"

void fw_uart_poll(UART_HandleTypeDef *uart);

#endif