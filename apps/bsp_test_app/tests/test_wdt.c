/*
 * Checklist 3: watchdog through the BSP API (bsp_wdt.h; EVK: WWDT0, 250 kHz tick)
 *
 * Step 1 (no reset, also run by "all"):
 *   API checks (feed before start -> STATE, timeout out of range / NULL -> PARAM), then the watchdog
 *   runs with reset_on_timeout = false: feeding every 100 ms for 2 s must not time out, 1.5 s without
 *   feeding must time out (bsp_wdt_timed_out), and a restart with another timeout must give STATE.
 * Step 2 (only when run alone, e.g. "3"):
 *   bsp_wdt_start(same timeout, reset_on_timeout = true) and feeding stops; the board must reset in
 *   ~1 s. After reboot test_wdt_check_reset() (called from main) prints "[PASS] test_wdt" when
 *   bsp_get_reset_cause() reports BSP_RESET_WATCHDOG.
 *
 * Once started, the watchdog keeps running until the next reset.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "bsp.h"
#include "test_shell.h"

#define WDT_TIMEOUT_MS    (1000U)
#define WDT_FEED_MS       (100U)
#define WDT_FEED_TIME_MS  (2000U) /* > timeout: proves feeding works */
#define WDT_STARVE_MS     (1500U) /* > timeout: timeout must be reported */
#define WDT_RESET_WAIT_MS (3000U) /* still running after this -> no reset */

static bool expect(const char *what, bsp_status_t got, bsp_status_t want)
{
    bool ok = (got == want);

    PRINTF("  %s : %s (expected %s) %s\r\n", what, bsp_status_str(got), bsp_status_str(want), ok ? "OK" : "FAIL");
    return ok;
}

/* Step 1: API checks, feed, timeout flag. Watchdog reset stays off. */
static bool wdt_check_feed_and_timeout(void)
{
    static bool s_started;
    bool ok = true;
    bool timed_out;
    bsp_status_t st;

    PRINTF("API checks\r\n");
    if (!s_started)
    {
        ok = expect("feed before start      ", bsp_wdt_feed(), BSP_ERR_STATE) && ok;
    }
    ok = expect("start 5 ms (too short) ", bsp_wdt_start(5U, false), BSP_ERR_PARAM) && ok;
    ok = expect("start 70 s (too long)  ", bsp_wdt_start(70000U, false), BSP_ERR_PARAM) && ok;

    st = bsp_wdt_start(WDT_TIMEOUT_MS, false);
    if (st == BSP_ERR_STATE)
    {
        PRINTF("  watchdog already running with reset on: reboot first\r\n");
        return false;
    }
    ok = expect("start 1000 ms, no reset", st, BSP_OK) && ok;
    if (st != BSP_OK)
    {
        return false;
    }
    s_started = true;
    ok = expect("timed_out(NULL)        ", bsp_wdt_timed_out(NULL), BSP_ERR_PARAM) && ok;
    (void)bsp_wdt_timed_out(&timed_out); /* clear a flag left from an earlier run */

    for (uint32_t t = 0; t < WDT_FEED_TIME_MS; t += WDT_FEED_MS)
    {
        (void)bsp_wdt_feed();
        vTaskDelay(pdMS_TO_TICKS(WDT_FEED_MS));
    }
    (void)bsp_wdt_timed_out(&timed_out);
    PRINTF("feed every %u ms for %u ms : %s\r\n", WDT_FEED_MS, WDT_FEED_TIME_MS,
           timed_out ? "timed out (FAIL)" : "no timeout");
    ok = !timed_out && ok;

    (void)bsp_wdt_feed();
    vTaskDelay(pdMS_TO_TICKS(WDT_STARVE_MS));
    (void)bsp_wdt_timed_out(&timed_out);
    PRINTF("no feed for %u ms          : %s\r\n", WDT_STARVE_MS, timed_out ? "timeout reported" : "no timeout (FAIL)");
    ok = timed_out && ok;
    (void)bsp_wdt_feed();

    ok = expect("restart with 500 ms    ", bsp_wdt_start(500U, false), BSP_ERR_STATE) && ok;
    return ok;
}

/* Step 2: turn the reset on and stop feeding. Returns only if no reset happened. */
static void wdt_force_reset(void)
{
    bsp_status_t st = bsp_wdt_start(WDT_TIMEOUT_MS, true);

    PRINTF("reset on (bsp_wdt_start %s), feeding stopped: board must reset in ~%u ms\r\n", bsp_status_str(st),
           WDT_TIMEOUT_MS);
    PRINTF("(after reboot the boot log shows the result)\r\n");
    vTaskDelay(pdMS_TO_TICKS(WDT_RESET_WAIT_MS));
}

test_result_t test_wdt(void)
{
    if (!wdt_check_feed_and_timeout())
    {
        return TEST_FAIL;
    }

    if (test_shell_running_all())
    {
        PRINTF("reset step skipped in 'all' (run '3' alone to check the watchdog reset)\r\n");
        return TEST_PASS;
    }

    wdt_force_reset();
    PRINTF("no reset after %u ms\r\n", WDT_RESET_WAIT_MS);
    return TEST_FAIL;
}

void test_wdt_check_reset(void)
{
    uint32_t cause = bsp_get_reset_cause();

    PRINTF("reset cause     : 0x%x%s%s%s%s%s\r\n", cause, ((cause & BSP_RESET_POWER_ON) != 0U) ? " POWER_ON" : "",
           ((cause & BSP_RESET_PIN) != 0U) ? " PIN" : "", ((cause & BSP_RESET_WATCHDOG) != 0U) ? " WATCHDOG" : "",
           ((cause & BSP_RESET_SOFTWARE) != 0U) ? " SOFTWARE" : "", ((cause & BSP_RESET_OTHER) != 0U) ? " OTHER" : "");

    if ((cause & BSP_RESET_WATCHDOG) != 0U)
    {
        PRINTF("\r\n--- [3] test_wdt : RT798 Watchdog (after reset)\r\n");
        PRINTF("watchdog reset detected (bsp_get_reset_cause)\r\n");
        PRINTF("[PASS] test_wdt\r\n");
    }
}
