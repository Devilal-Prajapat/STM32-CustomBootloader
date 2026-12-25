#include "boot_log.h"

#include "main.h"

extern UART_HandleTypeDef huart2;

#define BOOT_LOG_BUFFER_SIZE 128U
#define BOOT_LOG_UART_TIMEOUT_MS 100U

static const char *boot_log_prefix(boot_log_level_t level)
{
    switch (level) {
        case BOOT_LOG_WARN:
            return "[WARN] ";
        case BOOT_LOG_ERROR:
            return "[ERROR] ";
        case BOOT_LOG_INFO:
        default:
            return "[INFO] ";
    }
}

static uint32_t boot_log_append(char *buffer,
                                uint32_t capacity,
                                uint32_t position,
                                const char *text)
{
    uint32_t i;

    if (text == NULL) {
        return position;
    }

    i = 0U;
    while ((text[i] != '\0') && (position < capacity)) {
        buffer[position++] = text[i++];
    }
    return position;
}

boot_log_status_t boot_log_write(boot_log_level_t level, const char *message)
{
    char buffer[BOOT_LOG_BUFFER_SIZE];
    uint32_t length;
    HAL_StatusTypeDef transmit_status;

    length = 0U;
    length = boot_log_append(buffer, BOOT_LOG_BUFFER_SIZE,
                             length, boot_log_prefix(level));
    length = boot_log_append(buffer, BOOT_LOG_BUFFER_SIZE,
                             length, message);

    if (length <= (BOOT_LOG_BUFFER_SIZE - 2U)) {
        buffer[length++] = '\r';
        buffer[length++] = '\n';
    } else {
        length = BOOT_LOG_BUFFER_SIZE;
        buffer[BOOT_LOG_BUFFER_SIZE - 2U] = '\r';
        buffer[BOOT_LOG_BUFFER_SIZE - 1U] = '\n';
    }

    transmit_status = HAL_UART_Transmit(&huart2,
                                        (uint8_t *)buffer,
                                        (uint16_t)length,
                                        BOOT_LOG_UART_TIMEOUT_MS);
    return (transmit_status == HAL_OK) ? BOOT_LOG_OK : BOOT_LOG_ERR_UART;
}

boot_log_status_t boot_log_hex32(boot_log_level_t level,
                                 const char *label,
                                 uint32_t value)
{
    char buffer[BOOT_LOG_BUFFER_SIZE];
    char digits[] = "0123456789ABCDEF";
    uint32_t length;
    uint32_t i;
    HAL_StatusTypeDef transmit_status;

    length = 0U;
    length = boot_log_append(buffer, BOOT_LOG_BUFFER_SIZE,
                             length, boot_log_prefix(level));
    length = boot_log_append(buffer, BOOT_LOG_BUFFER_SIZE,
                             length, label);

    if (length <= (BOOT_LOG_BUFFER_SIZE - 12U)) {
        buffer[length++] = '0';
        buffer[length++] = 'x';
        for (i = 0U; i < 8U; ++i) {
            uint32_t shift = (7U - i) * 4U;
            buffer[length++] = digits[(value >> shift) & 0x0FU];
        }
        buffer[length++] = '\r';
        buffer[length++] = '\n';
    } else {
        length = BOOT_LOG_BUFFER_SIZE;
        buffer[BOOT_LOG_BUFFER_SIZE - 2U] = '\r';
        buffer[BOOT_LOG_BUFFER_SIZE - 1U] = '\n';
    }

    transmit_status = HAL_UART_Transmit(&huart2,
                                        (uint8_t *)buffer,
                                        (uint16_t)length,
                                        BOOT_LOG_UART_TIMEOUT_MS);
    return (transmit_status == HAL_OK) ? BOOT_LOG_OK : BOOT_LOG_ERR_UART;
}
