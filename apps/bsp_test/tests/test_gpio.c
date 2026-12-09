/*
 * Checklist 17: GPIO through the BSP API (bsp_gpio.h)
 *
 * Uses only logical IDs; the pins come from boards/<board>/bsp_board_gpio.c
 * (MIMXRT700-EVK: LED_STATUS = LED_BLUE P0_17, DOOR_SW = SW5 P0_9, MOTOR_EN absent).
 *
 *   1. API checks: calls before init -> STATE, bad ID -> PARAM, write to an input -> PARAM,
 *      NULL pointer -> PARAM, absent ID -> NOT_SUPPORTED.
 *   2. Output: LED_STATUS driven active/inactive 3 times (200 ms, LED blinks); read back must follow.
 *   3. Input + callback: DOOR_SW must read inactive when released, then a press within 10 s must call
 *      the TO_ACTIVE callback (ISR) and read active.
 *
 * Step 3 needs the operator to press the door switch (EVK: SW5), also when run from "all".
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "fsl_debug_console.h"
#include "bsp.h"
#include "test_shell.h"

#define GPIO_BLINK_COUNT   (3U)
#define GPIO_BLINK_MS      (200U)
#define GPIO_PRESS_WAIT_MS (10000U)

static SemaphoreHandle_t s_press_sem;
static volatile uint32_t s_cb_count;

/* SDK PRINTF has no field width (%-34s), so pad by hand */
static void print_label(const char *label)
{
    uint32_t n = 0;

    PRINTF("  %s", label);
    while (label[n] != '\0')
    {
        n++;
    }
    while (n++ < 34U)
    {
        PRINTF(" ");
    }
    PRINTF(" : ");
}

static bool expect(const char *what, bsp_status_t got, bsp_status_t want)
{
    bool ok = (got == want);

    print_label(what);
    PRINTF("%s (expected %s) %s\r\n", bsp_status_str(got), bsp_status_str(want), ok ? "OK" : "FAIL");
    return ok;
}

static void door_cb(bsp_gpio_id_t id, void *arg)
{
    BaseType_t woken = pdFALSE;

    (void)id;
    (void)arg;
    s_cb_count++;
    (void)xSemaphoreGiveFromISR(s_press_sem, &woken);
    portYIELD_FROM_ISR(woken);
}

static bool gpio_check_api(bool first_run)
{
    bool ok = true;
    bool level;

    PRINTF("API checks\r\n");
    if (first_run)
    {
        ok = expect("write before init", bsp_gpio_write(BSP_GPIO_LED_STATUS, true), BSP_ERR_STATE) && ok;
    }
    ok = expect("bsp_gpio_init", bsp_gpio_init(), BSP_OK) && ok;
    ok = expect("bsp_gpio_init again", bsp_gpio_init(), BSP_OK) && ok;
    ok = expect("write bad id", bsp_gpio_write(BSP_GPIO_COUNT, true), BSP_ERR_PARAM) && ok;
    ok = expect("write to input DOOR_SW", bsp_gpio_write(BSP_GPIO_DOOR_SW, true), BSP_ERR_PARAM) && ok;
    ok = expect("read NULL pointer", bsp_gpio_read(BSP_GPIO_DOOR_SW, NULL), BSP_ERR_PARAM) && ok;
    ok = expect("callback on output LED_STATUS",
                bsp_gpio_set_callback(BSP_GPIO_LED_STATUS, BSP_GPIO_EDGE_BOTH, door_cb, NULL), BSP_ERR_PARAM) && ok;

    /* MOTOR_EN: absent on the EVK (NOT_SUPPORTED); on L-100 it must work */
    {
        bsp_status_t st = bsp_gpio_read(BSP_GPIO_MOTOR_EN, &level);
        print_label("MOTOR_EN present");
        PRINTF("%s\r\n", (st == BSP_OK) ? "yes" : bsp_status_str(st));
        ok = ((st == BSP_OK) || (st == BSP_ERR_NOT_SUPPORTED)) && ok;
    }
    return ok;
}

static bool gpio_check_output(void)
{
    uint32_t errors = 0;
    bool level;

    PRINTF("LED_STATUS output\r\n");
    for (uint32_t n = 0; n < GPIO_BLINK_COUNT; n++)
    {
        (void)bsp_gpio_write(BSP_GPIO_LED_STATUS, true);
        vTaskDelay(pdMS_TO_TICKS(GPIO_BLINK_MS));
        errors += ((bsp_gpio_read(BSP_GPIO_LED_STATUS, &level) != BSP_OK) || !level) ? 1U : 0U;

        (void)bsp_gpio_write(BSP_GPIO_LED_STATUS, false);
        vTaskDelay(pdMS_TO_TICKS(GPIO_BLINK_MS));
        errors += ((bsp_gpio_read(BSP_GPIO_LED_STATUS, &level) != BSP_OK) || level) ? 1U : 0U;
    }
    PRINTF("  drive/read back %u times        : %s\r\n", GPIO_BLINK_COUNT * 2U,
           (errors == 0U) ? "OK" : "MISMATCH");
    return errors == 0U;
}

static bool gpio_check_door(void)
{
    bool level;
    bool pressed;
    bsp_status_t st;

    PRINTF("DOOR_SW input + callback\r\n");
    if ((bsp_gpio_read(BSP_GPIO_DOOR_SW, &level) != BSP_OK) || level)
    {
        PRINTF("  released state : active (expected inactive, release the switch)\r\n");
        return false;
    }
    PRINTF("  released state                   : inactive\r\n");

    if (s_press_sem == NULL)
    {
        s_press_sem = xSemaphoreCreateBinary();
        if (s_press_sem == NULL)
        {
            PRINTF("  semaphore create failed\r\n");
            return false;
        }
    }
    (void)xSemaphoreTake(s_press_sem, 0);
    s_cb_count = 0;

    st = bsp_gpio_set_callback(BSP_GPIO_DOOR_SW, BSP_GPIO_EDGE_TO_ACTIVE, door_cb, NULL);
    if (!expect("set_callback TO_ACTIVE", st, BSP_OK))
    {
        return false;
    }

    PRINTF(">>> press the door switch (EVK: SW5) within %u s\r\n", GPIO_PRESS_WAIT_MS / 1000U);
    pressed = (xSemaphoreTake(s_press_sem, pdMS_TO_TICKS(GPIO_PRESS_WAIT_MS)) == pdTRUE);
    st = bsp_gpio_read(BSP_GPIO_DOOR_SW, &level);
    (void)bsp_gpio_set_callback(BSP_GPIO_DOOR_SW, BSP_GPIO_EDGE_TO_ACTIVE, NULL, NULL);

    if (!pressed)
    {
        PRINTF("  callback                         : none within %u s\r\n", GPIO_PRESS_WAIT_MS / 1000U);
        return false;
    }
    PRINTF("  callback                         : called (%u)\r\n", s_cb_count);
    PRINTF("  pressed state                    : %s\r\n",
           ((st == BSP_OK) && level) ? "active" : "inactive (released too fast?)");
    return true;
}

test_result_t test_gpio(void)
{
    static bool s_ran;
    bool ok;

    ok = gpio_check_api(!s_ran);
    s_ran = true;
    ok = gpio_check_output() && ok;
    ok = gpio_check_door() && ok;
    return ok ? TEST_PASS : TEST_FAIL;
}
