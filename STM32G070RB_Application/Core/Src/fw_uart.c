#include "fw_uart.h"

#include <stdint.h>
#include <string.h>

#include "fw_staging.h"

#define FW_UART_TIMEOUT_MS 5000U
#define FW_UART_TX_TIMEOUT_MS 1000U

static HAL_StatusTypeDef send_text(UART_HandleTypeDef *uart, const char *text)
{
    return HAL_UART_Transmit(uart, (const uint8_t *)text, (uint16_t)strlen(text),
                             FW_UART_TX_TIMEOUT_MS);
}

static void send_error(UART_HandleTypeDef *uart, fw_staging_status_t status)
{
    switch (status) {
        case FW_STAGING_INVALID_ARGUMENT:
            (void)send_text(uart, "ERR SIZE\n");
            break;
        case FW_STAGING_RECOVERY_STATE:
            (void)send_text(uart, "ERR STATE\n");
            break;
        case FW_STAGING_INVALID_IMAGE:
            (void)send_text(uart, "ERR IMAGE\n");
            break;
        case FW_STAGING_FLASH_ERROR:
        default:
            (void)send_text(uart, "ERR FLASH\n");
            break;
    }
}

static void receive_package(UART_HandleTypeDef *uart)
{
    uint8_t handshake[4];
    uint8_t length_bytes[4];
    uint8_t buffer[FW_STAGING_CHUNK_SIZE];
    uint32_t size;
    uint32_t received = 0U;
    fw_staging_status_t status;

    if ((send_text(uart, "FWUP?\n") != HAL_OK) ||
        (HAL_UART_Receive(uart, handshake, sizeof(handshake), FW_UART_TIMEOUT_MS) != HAL_OK) ||
        (memcmp(handshake, "FWUP", sizeof(handshake)) != 0)) {
        (void)send_text(uart, "ERR HANDSHAKE\n");
        return;
    }

    if ((send_text(uart, "SIZE\n") != HAL_OK) ||
        (HAL_UART_Receive(uart, length_bytes, sizeof(length_bytes), FW_UART_TIMEOUT_MS) != HAL_OK)) {
        (void)send_text(uart, "ERR UART\n");
        return;
    }
    size = (uint32_t)length_bytes[0] | ((uint32_t)length_bytes[1] << 8U) |
           ((uint32_t)length_bytes[2] << 16U) | ((uint32_t)length_bytes[3] << 24U);

    status = fw_staging_begin(size);
    if (status != FW_STAGING_OK) {
        send_error(uart, status);
        return;
    }
    if (send_text(uart, "READY\n") != HAL_OK) {
        fw_staging_abort();
        return;
    }

    while (received < size) {
        uint32_t length = size - received;
        if (length > sizeof(buffer)) {
            length = sizeof(buffer);
        }
        if (HAL_UART_Receive(uart, buffer, (uint16_t)length, FW_UART_TIMEOUT_MS) != HAL_OK) {
            fw_staging_abort();
            (void)send_text(uart, "ERR UART\n");
            return;
        }
        status = fw_staging_write(buffer, length);
        if (status != FW_STAGING_OK) {
            fw_staging_abort();
            send_error(uart, status);
            return;
        }
        received += length;
        if (send_text(uart, "OK\n") != HAL_OK) {
            fw_staging_abort();
            return;
        }
    }

    status = fw_staging_finish();
    if (status == FW_STAGING_OK) {
        (void)send_text(uart, "DONE\n");
        HAL_Delay(100U);
        NVIC_SystemReset();
    } else {
        send_error(uart, status);
    }
}

void fw_uart_poll(UART_HandleTypeDef *uart)
{
    uint8_t byte;

    if ((uart != NULL) && (HAL_UART_Receive(uart, &byte, 1U, 1U) == HAL_OK) &&
        (byte == (uint8_t)'?')) {
        receive_package(uart);
    }
}