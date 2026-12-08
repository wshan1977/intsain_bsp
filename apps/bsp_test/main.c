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
#include "fw_version.h"

#define SHELL_TASK_STACK_WORDS (1024U)

int main(void)
{
    BOARD_InitHardware();

    PRINTF("\r\n==== %s %u.%u (build #%u, %s) ====\r\n", FW_NAME, FW_VERSION_MAJOR, FW_VERSION_MINOR,
           FW_BUILD_NUMBER, FW_BUILD_TIME);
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
