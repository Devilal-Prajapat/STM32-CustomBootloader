#include "boot_jump.h"

#include "main.h"
#include "boot_config.h"
#include "boot_image.h"
#include "boot_log.h"

#ifndef __GNUC__
#error "boot_jump.c requires the GCC toolchain"
#endif

#define BOOT_IMAGE_SIZE_OFFSET 8U

extern UART_HandleTypeDef huart2;

static uint32_t boot_jump_read_u32(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}

static void boot_jump_disable_nvic(void)
{
    /* Cortex-M0+ in STM32G070 has one 32-bit NVIC interrupt register bank. */
    NVIC->ICER[0] = 0xFFFFFFFFUL;
    NVIC->ICPR[0] = 0xFFFFFFFFUL;
}

static void boot_jump_deinit_peripherals(void)
{
    SysTick->CTRL = 0U;

    (void)HAL_UART_DeInit(&huart2);
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_2 | GPIO_PIN_3 | LED_GREEN_Pin);

    (void)HAL_DeInit();
}

__attribute__((naked, noreturn, noinline)) static void boot_jump_handover(
    uint32_t initial_msp,
    uint32_t reset_vector)
{
    __asm volatile (
        "msr msp, r0\n"
        "dsb\n"
        "isb\n"
        "bx r1\n"
        ::: "memory"
    );
}

static void boot_jump_log_image_status(boot_image_status_t status)
{
    switch (status) {
        case BOOT_IMAGE_ERR_NULL:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: null image");
            break;
        case BOOT_IMAGE_ERR_ADDRESS:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: invalid slot address");
            break;
        case BOOT_IMAGE_ERR_MAGIC:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: invalid magic");
            break;
        case BOOT_IMAGE_ERR_HEADER_VERSION:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: unsupported header version");
            break;
        case BOOT_IMAGE_ERR_HEADER_SIZE:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: invalid header size");
            break;
        case BOOT_IMAGE_ERR_IMAGE_SIZE:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: invalid image size");
            break;
        case BOOT_IMAGE_ERR_RESERVED:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: reserved bytes invalid");
            break;
        case BOOT_IMAGE_ERR_HEADER_CRC:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: header CRC mismatch");
            break;
        case BOOT_IMAGE_ERR_IMAGE_CRC:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: application CRC mismatch");
            break;
        case BOOT_IMAGE_ERR_VECTOR_TABLE:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: invalid vector table");
            break;
        case BOOT_IMAGE_ERR_SIGNATURE:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: P-256 signature or key ID invalid");
            break;
        case BOOT_IMAGE_OK:
        default:
            boot_log_write(BOOT_LOG_ERROR, "Slot A validation: unknown failure");
            break;
    }
}

boot_jump_status_t boot_jump_to_slot_a(void)
{
    boot_image_status_t image_status;
    uint32_t initial_msp;
    uint32_t reset_vector;
    uint32_t reset_handler;
    uint32_t image_size;

    boot_log_write(BOOT_LOG_INFO, "Validating Slot A image");
    boot_log_hex32(BOOT_LOG_INFO, "Slot A magic/version: ",
                   boot_jump_read_u32(SLOT_A_BASE));
    boot_log_hex32(BOOT_LOG_INFO, "Slot A header version: ",
                   (uint32_t)*(const volatile uint16_t *)(uintptr_t)
                   (SLOT_A_BASE + 4U));

    image_status = boot_image_validate_slot(SLOT_A_BASE);
    if (image_status != BOOT_IMAGE_OK) {
        boot_jump_log_image_status(image_status);
        return BOOT_JUMP_ERR_IMAGE_VALIDATION;
    }

    image_size = boot_jump_read_u32(SLOT_A_BASE + BOOT_IMAGE_SIZE_OFFSET);
    if ((image_size < 8UL) || (image_size > APP_MAX_SIZE)) {
        boot_log_write(BOOT_LOG_ERROR, "Slot A vector validation: invalid image size");
        boot_log_hex32(BOOT_LOG_ERROR, "Image size: ", image_size);
        return BOOT_JUMP_ERR_INVALID_VECTOR;
    }

    initial_msp = boot_jump_read_u32(SLOT_A_APP_BASE);
    reset_vector = boot_jump_read_u32(SLOT_A_APP_BASE + 4U);

    if ((initial_msp < BOOT_SRAM_BASE) ||
        (initial_msp > BOOT_SRAM_END) ||
        ((initial_msp & 7UL) != 0UL)) {
        boot_log_write(BOOT_LOG_ERROR, "Slot A vector validation: invalid initial MSP");
        boot_log_hex32(BOOT_LOG_ERROR, "Initial MSP: ", initial_msp);
        return BOOT_JUMP_ERR_INVALID_VECTOR;
    }

    if ((reset_vector & 1UL) == 0UL) {
        boot_log_write(BOOT_LOG_ERROR, "Slot A vector validation: reset vector has no Thumb bit");
        boot_log_hex32(BOOT_LOG_ERROR, "Reset vector: ", reset_vector);
        return BOOT_JUMP_ERR_INVALID_VECTOR;
    }

    reset_handler = reset_vector & ~1UL;
    if ((reset_handler < SLOT_A_APP_BASE) ||
        ((reset_handler - SLOT_A_APP_BASE) >= image_size)) {
        boot_log_write(BOOT_LOG_ERROR, "Slot A vector validation: reset handler outside image");
        boot_log_hex32(BOOT_LOG_ERROR, "Reset vector: ", reset_vector);
        return BOOT_JUMP_ERR_INVALID_VECTOR;
    }

    boot_log_write(BOOT_LOG_INFO, "Slot A validation successful");
    boot_log_hex32(BOOT_LOG_INFO, "Image size: ", image_size);
    boot_log_hex32(BOOT_LOG_INFO, "Application vector: ", SLOT_A_APP_BASE);
    boot_log_hex32(BOOT_LOG_INFO, "Initial MSP: ", initial_msp);
    boot_log_hex32(BOOT_LOG_INFO, "Reset vector: ", reset_vector);
    boot_log_write(BOOT_LOG_INFO, "Handover to Slot A starting");

    __disable_irq();

    boot_jump_deinit_peripherals();
    boot_jump_disable_nvic();

    SCB->VTOR = SLOT_A_APP_BASE;
    __DSB();
    __ISB();

    boot_jump_handover(initial_msp, reset_vector);
    __builtin_unreachable();
}
