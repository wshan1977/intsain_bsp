/*
 * Checklist 1: RT798 Boot / Clock
 *
 * PASS when the core runs at the clock configured by BOARD_BootClockRUN().
 */

#include "fsl_debug_console.h"
#include "clock_config.h"
#include "test_shell.h"

test_result_t test_boot(void)
{
    uint32_t core_hz = SystemCoreClock;

    PRINTF("SystemCoreClock : %u Hz\r\n", core_hz);
    PRINTF("Expected        : %u Hz\r\n", BOARD_BOOTCLOCKRUN_CORE_CLOCK);

    return (core_hz == BOARD_BOOTCLOCKRUN_CORE_CLOCK) ? TEST_PASS : TEST_FAIL;
}
