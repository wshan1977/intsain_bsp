/*
 * Checklist 3: RT798 Watchdog (WWDT0, LPOSC 1 MHz / 4 = 250 kHz tick)
 *
 * Step 1 (no reset, also run by "all"):
 *   WWDT0 runs with reset disabled. Counter must count down, feeding every 100 ms for 2 s
 *   must keep it from timing out, and 1.5 s without feeding must set the timeout flag.
 * Step 2 (only when run alone, e.g. "3"):
 *   Watchdog reset is enabled and feeding stops; the board must reset in ~1 s.
 *   After reboot test_wdt_check_reset() (called from main) reads RSTCTL3 SYSRSTSTAT and
 *   prints "[PASS] test_wdt" when the reset came from WWDT0.
 *
 * Once enabled, WWDT0 keeps running until the next reset (WDEN cannot be cleared). With reset
 * disabled it only sets the timeout flag, so step 1 leaves the system running.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_reset.h"
#include "fsl_wwdt.h"
#include "test_shell.h"

#define WDT_TIMEOUT_MS    (1000U)
#define WDT_FEED_MS       (100U)
#define WDT_FEED_TIME_MS  (2000U) /* > timeout: proves feeding works */
#define WDT_STARVE_MS     (1500U) /* > timeout: timeout flag must be set */
#define WDT_RESET_WAIT_MS (3000U) /* still running after this -> no reset */

static uint32_t wdt_tick_hz(void)
{
    return CLOCK_GetWdtClkFreq(0U) / 4U; /* WWDT has a fixed /4 prescaler */
}

static void wdt_start(bool reset_enable)
{
    wwdt_config_t config;
    uint32_t tick_hz = wdt_tick_hz();

    /* ROM routes WWDT0 to ITRC: a WWDT0 timeout then resets the chip through ITRC even with
     * WDRESET = 0, and the reset cause shows ITRC instead of WWDT0. Undo it before the watchdog
     * runs (same fix as SDK driver_examples/wwdt). */
    ITRC->OUT_SEL[3][0] = 0xAAAAAA0AU;
    ITRC->OUT_SEL[4][0] = 0xAAAAAA0AU;

    WWDT_GetDefaultConfig(&config);
    config.timeoutValue        = (tick_hz * WDT_TIMEOUT_MS) / 1000U;
    config.warningValue        = 0U;
    config.windowValue         = 0xFFFFFFU; /* no window: feed allowed any time */
    config.enableWatchdogReset = reset_enable;
    config.clockFreq_Hz        = CLOCK_GetWdtClkFreq(0U);
    WWDT_Init(WWDT0, &config);
    WWDT_ClearStatusFlags(WWDT0, kWWDT_TimeoutFlag);
}

/* Step 1: count down, feed, timeout flag. Watchdog reset stays disabled. */
static bool wdt_check_feed_and_timeout(void)
{
    uint32_t tv1, tv2;
    bool ok = true;

    if ((WWDT0->MOD & WWDT_MOD_WDRESET_MASK) != 0U)
    {
        PRINTF("watchdog reset already enabled, reboot first\r\n");
        return false;
    }

    CLOCK_AttachClk(kLPOSC_to_WWDT0);
    PRINTF("WDT clock       : %u Hz (tick %u Hz), timeout %u ms\r\n", CLOCK_GetWdtClkFreq(0U), wdt_tick_hz(),
           WDT_TIMEOUT_MS);
    if (wdt_tick_hz() == 0U)
    {
        PRINTF("WDT clock not running\r\n");
        return false;
    }

    wdt_start(false);

    tv1 = (WWDT0->TV & WWDT_TV_COUNT_MASK);
    vTaskDelay(pdMS_TO_TICKS(20));
    tv2 = (WWDT0->TV & WWDT_TV_COUNT_MASK);
    PRINTF("counter         : %u -> %u (20 ms)\r\n", tv1, tv2);
    if (tv2 >= tv1)
    {
        PRINTF("counter not counting down\r\n");
        ok = false;
    }

    for (uint32_t t = 0; t < WDT_FEED_TIME_MS; t += WDT_FEED_MS)
    {
        WWDT_Refresh(WWDT0);
        vTaskDelay(pdMS_TO_TICKS(WDT_FEED_MS));
    }
    if ((WWDT_GetStatusFlags(WWDT0) & kWWDT_TimeoutFlag) != 0U)
    {
        PRINTF("feed %u ms      : timed out (FAIL)\r\n", WDT_FEED_TIME_MS);
        ok = false;
    }
    else
    {
        PRINTF("feed %u ms      : no timeout\r\n", WDT_FEED_TIME_MS);
    }

    WWDT_Refresh(WWDT0);
    vTaskDelay(pdMS_TO_TICKS(WDT_STARVE_MS));
    if ((WWDT_GetStatusFlags(WWDT0) & kWWDT_TimeoutFlag) != 0U)
    {
        PRINTF("no feed %u ms   : timeout detected\r\n", WDT_STARVE_MS);
    }
    else
    {
        PRINTF("no feed %u ms   : no timeout (FAIL)\r\n", WDT_STARVE_MS);
        ok = false;
    }

    WWDT_ClearStatusFlags(WWDT0, kWWDT_TimeoutFlag);
    WWDT_Refresh(WWDT0);
    return ok;
}

/* Step 2: enable watchdog reset and stop feeding. Returns only if no reset happened. */
static void wdt_force_reset(void)
{
    RESET_ClearResetSources(kRSTCTL_SourceWwdt0);

    PRINTF("watchdog reset enabled, feeding stopped: board must reset in ~%u ms\r\n", WDT_TIMEOUT_MS);
    PRINTF("(after reboot the boot log shows the result)\r\n");

    WWDT_ClearStatusFlags(WWDT0, kWWDT_TimeoutFlag);
    WWDT0->MOD |= WWDT_MOD_WDRESET_MASK; /* can be set, never cleared, until reset */
    WWDT_Refresh(WWDT0);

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
    uint32_t sources = RESET_GetPreviousResetSources();

    PRINTF("reset cause     : 0x%x%s%s%s%s\r\n", sources,
           ((sources & kRSTCTL_SourceVddPor) != 0U) ? " POR" : "",
           ((sources & kRSTCTL_SourcePad) != 0U) ? " PIN" : "",
           ((sources & kRSTCTL_SourceWwdt0) != 0U) ? " WWDT0" : "",
           ((sources & kRSTCTL_SourceItrcSw) != 0U) ? " ITRC" : "");

    if ((sources & kRSTCTL_SourceWwdt0) != 0U)
    {
        PRINTF("\r\n--- [3] test_wdt : RT798 Watchdog (after reset)\r\n");
        PRINTF("WWDT0 reset detected\r\n");
        PRINTF("[PASS] test_wdt\r\n");
    }

    RESET_ClearResetSources(sources);
}
