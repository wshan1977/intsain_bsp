/*
 * L-100 BSP: watchdog on WWDT0 (LPOSC 1 MHz, fixed /4 prescaler -> 250 kHz tick)
 *
 * Thread safety: WWDT_Refresh() masks interrupts around the feed sequence; start is a start-up call.
 */

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_clock.h"
#include "fsl_wwdt.h"
#include "bsp_wdt.h"
#include "bsp_log.h"

#define WDT_PRESCALER (4U)

static bool s_wdt_running;
static bool s_wdt_reset;
static uint32_t s_wdt_timeout_ms;

static uint32_t wdt_tick_hz(void)
{
    return CLOCK_GetWdtClkFreq(0U) / WDT_PRESCALER;
}

bsp_status_t bsp_wdt_start(uint32_t timeout_ms, bool reset_on_timeout)
{
    wwdt_config_t config;
    uint32_t tick_hz;

    if ((timeout_ms < BSP_WDT_TIMEOUT_MIN_MS) || (timeout_ms > BSP_WDT_TIMEOUT_MAX_MS))
    {
        return BSP_ERR_PARAM;
    }

    if (s_wdt_running)
    {
        if ((timeout_ms != s_wdt_timeout_ms) || (s_wdt_reset && !reset_on_timeout))
        {
            return BSP_ERR_STATE;
        }
        if (reset_on_timeout && !s_wdt_reset)
        {
            /* WDRESET can be set, never cleared, until the next reset */
            taskENTER_CRITICAL();
            WWDT_ClearStatusFlags(WWDT0, kWWDT_TimeoutFlag);
            WWDT0->MOD |= WWDT_MOD_WDRESET_MASK;
            WWDT_Refresh(WWDT0);
            taskEXIT_CRITICAL();
            s_wdt_reset = true;
            BSP_LOGI("wdt", "reset on timeout enabled");
        }
        return BSP_OK;
    }

    CLOCK_AttachClk(kLPOSC_to_WWDT0);
    tick_hz = wdt_tick_hz();
    if (tick_hz == 0U)
    {
        BSP_LOGE("wdt", "clock not running");
        return BSP_ERR_NO_DEVICE;
    }

    /* The ROM routes WWDT0 to ITRC: a timeout would then reset the chip through ITRC even with the
     * reset disabled, and the reset cause would read ITRC. Undo it (as SDK driver_examples/wwdt). */
    ITRC->OUT_SEL[3][0] = 0xAAAAAA0AU;
    ITRC->OUT_SEL[4][0] = 0xAAAAAA0AU;

    WWDT_GetDefaultConfig(&config);
    config.timeoutValue        = (uint32_t)(((uint64_t)tick_hz * timeout_ms) / 1000U);
    config.warningValue        = 0U;
    config.windowValue         = 0xFFFFFFU; /* no window: feeding is allowed any time */
    config.enableWatchdogReset = reset_on_timeout;
    config.clockFreq_Hz        = CLOCK_GetWdtClkFreq(0U);
    WWDT_Init(WWDT0, &config);
    WWDT_ClearStatusFlags(WWDT0, kWWDT_TimeoutFlag);

    s_wdt_timeout_ms = timeout_ms;
    s_wdt_reset      = reset_on_timeout;
    s_wdt_running    = true;
    BSP_LOGI("wdt", "started %u ms, reset %s", (unsigned)timeout_ms, reset_on_timeout ? "on" : "off");
    return BSP_OK;
}

bsp_status_t bsp_wdt_feed(void)
{
    if (!s_wdt_running)
    {
        return BSP_ERR_STATE;
    }
    WWDT_Refresh(WWDT0); /* masks interrupts around the 0xAA, 0x55 feed sequence */
    return BSP_OK;
}

bsp_status_t bsp_wdt_timed_out(bool *timed_out)
{
    if (timed_out == NULL)
    {
        return BSP_ERR_PARAM;
    }
    if (!s_wdt_running)
    {
        return BSP_ERR_STATE;
    }
    taskENTER_CRITICAL();
    *timed_out = ((WWDT_GetStatusFlags(WWDT0) & kWWDT_TimeoutFlag) != 0U);
    if (*timed_out)
    {
        WWDT_ClearStatusFlags(WWDT0, kWWDT_TimeoutFlag);
    }
    taskEXIT_CRITICAL();
    return BSP_OK;
}
