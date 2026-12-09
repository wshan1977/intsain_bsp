/*
 * MIMXRT700-EVK: logical GPIO -> pin table (in-house verification board, not delivered)
 *
 *   BSP_GPIO_LED_STATUS  LED_BLUE  P0_17, active high
 *   BSP_GPIO_DOOR_SW     SW5       P0_9,  active low (board pull-up), GPIO00 interrupt
 *   BSP_GPIO_MOTOR_EN    not on the EVK
 */

#include "fsl_iopctl.h"
#include "bsp_board.h"

/* GPIO function, no pull (board resistors), input buffer on (read back), 100 ohm drive */
#define EVK_GPIO_PIN_MUX (IOPCTL_FUNC0 | IOPCTL_INBUF_EN | IOPCTL_DRIVE_100OHM)

static const bsp_board_gpio_t s_led_status = {
    .port = GPIO0, .port_index = 0U, .pin = 17U, .pin_mux = EVK_GPIO_PIN_MUX,
    .clock = kCLOCK_Gpio0, .reset = kGPIO0_RST_SHIFT_RSTn,
    .output = true, .active_high = true, .default_active = false,
    .irq = NotAvail_IRQn, .name = "LED_BLUE P0_17",
};

static const bsp_board_gpio_t s_door_sw = {
    .port = GPIO0, .port_index = 0U, .pin = 9U, .pin_mux = EVK_GPIO_PIN_MUX,
    .clock = kCLOCK_Gpio0, .reset = kGPIO0_RST_SHIFT_RSTn,
    .output = false, .active_high = false, .default_active = false,
    .irq = GPIO00_IRQn, .name = "SW5 P0_9",
};

const bsp_board_gpio_t *const g_bsp_board_gpio[BSP_GPIO_COUNT] = {
    [BSP_GPIO_LED_STATUS] = &s_led_status,
    [BSP_GPIO_DOOR_SW]    = &s_door_sw,
    [BSP_GPIO_MOTOR_EN]   = NULL,
};

void GPIO00_IRQHandler(void)
{
    bsp_gpio_irq_handler(GPIO0);
    SDK_ISR_EXIT_BARRIER;
}
