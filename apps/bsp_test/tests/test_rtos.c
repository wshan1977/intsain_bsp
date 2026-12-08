/*
 * Checklist 5: RT798 FreeRTOS
 *
 * Creates two test tasks, lets them run for 1 s and checks that both counted.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "test_shell.h"

#define RTOS_TEST_TASK_STACK_WORDS (256U)
#define RTOS_TEST_RUN_MS           (1000U)

static volatile uint32_t s_count[2];
static volatile bool s_stop;

static void rtos_test_task(void *param)
{
    volatile uint32_t *count = (volatile uint32_t *)param;

    while (!s_stop)
    {
        (*count)++;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    vTaskDelete(NULL);
}

test_result_t test_rtos(void)
{
    s_count[0] = 0;
    s_count[1] = 0;
    s_stop     = false;

    if ((xTaskCreate(rtos_test_task, "rtos_t1", RTOS_TEST_TASK_STACK_WORDS, (void *)&s_count[0],
                     tskIDLE_PRIORITY + 1, NULL) != pdPASS) ||
        (xTaskCreate(rtos_test_task, "rtos_t2", RTOS_TEST_TASK_STACK_WORDS, (void *)&s_count[1],
                     tskIDLE_PRIORITY + 1, NULL) != pdPASS))
    {
        PRINTF("task create failed\r\n");
        s_stop = true;
        return TEST_FAIL;
    }

    vTaskDelay(pdMS_TO_TICKS(RTOS_TEST_RUN_MS));
    s_stop = true;
    vTaskDelay(pdMS_TO_TICKS(50)); /* let both tasks exit */

    PRINTF("task1 count : %u\r\n", s_count[0]);
    PRINTF("task2 count : %u\r\n", s_count[1]);
    PRINTF("free heap   : %u bytes\r\n", (uint32_t)xPortGetFreeHeapSize());

    return ((s_count[0] > 0U) && (s_count[1] > 0U)) ? TEST_PASS : TEST_FAIL;
}
