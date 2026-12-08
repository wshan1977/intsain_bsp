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

#define SHELL_TASK_STACK_WORDS (1024U)

int main(void)
{
    BOARD_InitHardware();

    PRINTF("\r\n==== L-100 BSP test (%s %s) ====\r\n", __DATE__, __TIME__);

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
