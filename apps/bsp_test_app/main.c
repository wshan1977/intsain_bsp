/*
 * L-100 BSP test firmware (cm33_core0)
 *
 * Starts FreeRTOS and runs the test shell on the debug console.
 */

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "board.h"
#include "app.h"
#include "test_shell.h"
#include "bsp_version.h"
#include "bsp.h"

#define APP_NAME "L100 bsp-test-app"

#define SHELL_TASK_STACK_WORDS (1024U)

/* BSP log lines (warnings and errors) to the debug console */
static void app_bsp_log(bsp_log_level_t level, const char *module, const char *msg)
{
    PRINTF("  [bsp %s %s] %s\r\n", module, (level == BSP_LOG_ERROR) ? "ERROR" : "WARN", msg);
}

int main(void)
{
    (void)bsp_init();   /* board hardware (clocks, MPU, console) */
    bsp_set_log_hook(app_bsp_log, BSP_LOG_WARN);

    PRINTF("\r\n==== %s | BSP %d.%d.%d (%s, %s) ====\r\n", APP_NAME, BSP_VERSION_MAJOR, BSP_VERSION_COMMIT,
           BSP_BUILD_NUMBER, BSP_COMMIT_ID, BSP_BUILD_TIME);
    test_nor_boot_print_source();
    test_wdt_check_reset();

    /* Shell polls the console, so it runs at idle priority; test tasks run above it. */
    if (xTaskCreate(test_shell_task, "shell", SHELL_TASK_STACK_WORDS, NULL, tskIDLE_PRIORITY, NULL) != pdPASS)
    {
        PRINTF("shell task create failed\r\n");
        for (;;)
        {
        }
    }

    vTaskStartScheduler();

    for (;;)
    {
    }
}
