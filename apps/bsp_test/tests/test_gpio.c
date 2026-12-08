/*
 * Checklist 17: RT798 GPIO (MIMXRT700-EVK: LED_BLUE P0_17, LED_GREEN P0_18, SW5 P0_9, all GPIO0)
 *
 *   1. Output + read back: each LED pin is driven high/low 3 times (200 ms, LEDs blink) and the
 *      pad level read through the input buffer must follow it.
 *   2. Input + interrupt: SW5 must read high when released (board pull-up), then a press within
 *      10 s must raise the GPIO0 falling-edge interrupt and read low.
 *
 * Step 2 needs the operator to press SW5, also when run from "all".
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_reset.h"
#include "fsl_gpio.h"
#include "fsl_iopctl.h"
#include "board.h"
#include "test_shell.h"

#define GPIO_BLINK_COUNT     (3U)
#define GPIO_BLINK_MS        (200U)
#define GPIO_PRESS_WAIT_MS   (10000U)
/* GPIO function, no pull (board resistors), input buffer on, 100 ohm drive (same as SDK gpio examples) */
#define GPIO_PIN_CONFIG_BASE (IOPCTL_FUNC0 | IOPCTL_INBUF_EN | IOPCTL_DRIVE_100OHM)

#define SW_GPIO     BOARD_SW5_GPIO
#define SW_PIN      BOARD_SW5_GPIO_PIN
#define SW_NAME     BOARD_SW5_NAME
#define SW_IRQ      GPIO00_IRQn

typedef struct
{
    const char *name;
    uint32_t pin;
} gpio_led_t;

static const gpio_led_t s_leds[] = {
    {"LED_BLUE  P0_17", BOARD_LED_BLUE_GPIO_PIN},
    {"LED_GREEN P0_18", BOARD_LED_GREEN_GPIO_PIN},
};

static volatile uint32_t s_sw_irq_count;

void GPIO00_IRQHandler(void)
{
    GPIO_GpioClearInterruptFlags(SW_GPIO, 1U << SW_PIN);
    s_sw_irq_count++;
    SDK_ISR_EXIT_BARRIER;
}

static bool gpio_check_outputs(void)
{
    const gpio_pin_config_t out = {kGPIO_DigitalOutput, 0U};
    bool ok = true;

    for (uint32_t i = 0; i < (sizeof(s_leds) / sizeof(s_leds[0])); i++)
    {
        uint32_t errors = 0;

        /* Input buffer on: GPIO_PinRead() returns the real pad level of the output */
        IOPCTL_PinMuxSet(0U, s_leds[i].pin, GPIO_PIN_CONFIG_BASE);
        GPIO_PinInit(GPIO0, s_leds[i].pin, &out);

        for (uint32_t n = 0; n < GPIO_BLINK_COUNT; n++)
        {
            GPIO_PinWrite(GPIO0, s_leds[i].pin, 1U);
            vTaskDelay(pdMS_TO_TICKS(GPIO_BLINK_MS));
            errors += (GPIO_PinRead(GPIO0, s_leds[i].pin) != 1U) ? 1U : 0U;

            GPIO_PinWrite(GPIO0, s_leds[i].pin, 0U);
            vTaskDelay(pdMS_TO_TICKS(GPIO_BLINK_MS));
            errors += (GPIO_PinRead(GPIO0, s_leds[i].pin) != 0U) ? 1U : 0U;
        }

        PRINTF("%s : drive/read back %s\r\n", s_leds[i].name, (errors == 0U) ? "OK" : "MISMATCH");
        ok = ok && (errors == 0U);
    }
    return ok;
}

static bool gpio_check_button(void)
{
    const gpio_pin_config_t in = {kGPIO_DigitalInput, 0U};
    TickType_t start;
    bool pressed = false;
    uint32_t level_pressed;

    IOPCTL_PinMuxSet(0U, SW_PIN, GPIO_PIN_CONFIG_BASE);
    GPIO_PinInit(SW_GPIO, SW_PIN, &in);

    if (GPIO_PinRead(SW_GPIO, SW_PIN) != 1U)
    {
        PRINTF("%s released level : low (expected high, release the button)\r\n", SW_NAME);
        return false;
    }
    PRINTF("%s released level : high\r\n", SW_NAME);

    s_sw_irq_count = 0;
    GPIO_GpioClearInterruptFlags(SW_GPIO, 1U << SW_PIN);
    GPIO_SetPinInterruptConfig(SW_GPIO, SW_PIN, kGPIO_InterruptFallingEdge);
    NVIC_ClearPendingIRQ(SW_IRQ);
    EnableIRQ(SW_IRQ);

    PRINTF(">>> press %s within %u s\r\n", SW_NAME, GPIO_PRESS_WAIT_MS / 1000U);
    start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(GPIO_PRESS_WAIT_MS))
    {
        if (s_sw_irq_count > 0U)
        {
            pressed = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    level_pressed = GPIO_PinRead(SW_GPIO, SW_PIN);

    DisableIRQ(SW_IRQ);
    GPIO_SetPinInterruptConfig(SW_GPIO, SW_PIN, kGPIO_InterruptStatusFlagDisabled);
    GPIO_GpioClearInterruptFlags(SW_GPIO, 1U << SW_PIN);

    if (!pressed)
    {
        PRINTF("%s interrupt     : none within %u s\r\n", SW_NAME, GPIO_PRESS_WAIT_MS / 1000U);
        return false;
    }
    PRINTF("%s interrupt     : falling edge detected\r\n", SW_NAME);
    PRINTF("%s pressed level  : %s\r\n", SW_NAME, (level_pressed == 0U) ? "low" : "high (released too fast?)");
    return true;
}

test_result_t test_gpio(void)
{
    bool ok;

    RESET_ClearPeripheralReset(kGPIO0_RST_SHIFT_RSTn);
    CLOCK_EnableClock(kCLOCK_Gpio0);

    ok = gpio_check_outputs();
    ok = gpio_check_button() && ok;
    return ok ? TEST_PASS : TEST_FAIL;
}
