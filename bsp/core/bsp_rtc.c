/*
 * L-100 BSP: RTC on IRTC RTC0 (OSC32K)
 *
 * The RTC is in the always-on domain and keeps counting across resets. bsp_rtc_init() therefore resets
 * the RTC (IRTC_Init) only when its counters are invalid (after power loss); otherwise the time is kept.
 *
 * Thread safety: register sequences run in short critical sections (no mutex needed).
 */

#include <stddef.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_clock.h"
#include "fsl_irtc.h"
#include "bsp_rtc.h"
#include "bsp_config.h"
#include "bsp_log.h"

#if (BSP_CONFIG_RTC_IRQ_PRIORITY < configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY)
#error "BSP_CONFIG_RTC_IRQ_PRIORITY must be >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY"
#endif

#define RTC_YEAR_MIN (2000U)
#define RTC_YEAR_MAX (2099U)

static bool s_rtc_ready;
static bool s_time_valid;
static bsp_rtc_alarm_cb_t s_alarm_cb;
static void *s_alarm_arg;

/*
 * Unlock the RTC registers before every write. Seen on the EVK: write protection was found enabled
 * again some seconds after it had been released, and a write to a locked RTC register stalls the bus
 * (the board hangs). Fast when already unlocked (one STATUS read).
 */
static bool rtc_unlock(void)
{
    if ((RTC0->STATUS & RTC_STATUS_WRITE_PROT_EN_MASK) == 0U)
    {
        return true;
    }
    return (IRTC_SetWriteProtection(RTC0, false) == kStatus_Success);
}

static bool rtc_leap(uint32_t y)
{
    return ((y % 4U) == 0U) && (((y % 100U) != 0U) || ((y % 400U) == 0U));
}

static bool rtc_time_ok(const bsp_rtc_time_t *t)
{
    static const uint8_t mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint32_t dim;

    if ((t->year < RTC_YEAR_MIN) || (t->year > RTC_YEAR_MAX) || (t->month < 1U) || (t->month > 12U) ||
        (t->hour > 23U) || (t->minute > 59U) || (t->second > 59U))
    {
        return false;
    }
    dim = mdays[t->month - 1U] + (((t->month == 2U) && rtc_leap(t->year)) ? 1U : 0U);
    return (t->day >= 1U) && (t->day <= dim);
}

/* Day of week, 0 = Sunday (Sakamoto) */
static uint8_t rtc_weekday(const bsp_rtc_time_t *t)
{
    static const uint8_t k[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    uint32_t y = t->year - ((t->month < 3U) ? 1U : 0U);

    return (uint8_t)((y + y / 4U - y / 100U + y / 400U + k[t->month - 1U] + t->day) % 7U);
}

static void rtc_to_irtc(const bsp_rtc_time_t *t, irtc_datetime_t *d)
{
    d->year    = t->year;
    d->month   = t->month;
    d->day     = t->day;
    d->weekDay = rtc_weekday(t);
    d->hour    = t->hour;
    d->minute  = t->minute;
    d->second  = t->second;
}

static void rtc_from_irtc(const irtc_datetime_t *d, bsp_rtc_time_t *t)
{
    t->year   = d->year;
    t->month  = d->month;
    t->day    = d->day;
    t->hour   = d->hour;
    t->minute = d->minute;
    t->second = d->second;
}

void RTC0_ALARM_IRQHandler(void)
{
    bsp_rtc_alarm_cb_t cb = s_alarm_cb;

    /* One-shot: disable before the callback so it may set a new alarm */
    (void)rtc_unlock();
    IRTC_DisableInterrupts(RTC0, kIRTC_AlarmInterruptEnable);
    IRTC_ClearStatusFlags(RTC0, kIRTC_AlarmFlag);
    s_alarm_cb = NULL;
    if (cb != NULL)
    {
        cb(s_alarm_arg);
    }
    SDK_ISR_EXIT_BARRIER;
}

bsp_status_t bsp_rtc_init(void)
{
    irtc_datetime_t now;
    bsp_rtc_time_t t;

    if (s_rtc_ready)
    {
        return BSP_OK;
    }

    if (CLOCK_GetOsc32KFreq() == 0U)
    {
        clock_osc32k_config_t osc = {
            .bypass = false, .monitorEnable = false, .lowPowerMode = false, .cap = kCLOCK_Osc32kCapPf0};
        CLOCK_EnableOsc32K(&osc);
    }
    if (CLOCK_GetOsc32KFreq() == 0U)
    {
        BSP_LOGE("rtc", "32 kHz oscillator not running");
        return BSP_ERR_NO_DEVICE;
    }

    CLOCK_EnableClock(kCLOCK_Rtc);
    if ((IRTC_GetStatusFlags(RTC0) & kIRTC_InvalidFlag) == 0U)
    {
        /* Running: keep the time, only unlock and select full date alarm match */
        if (!rtc_unlock())
        {
            return BSP_ERR_IO;
        }
        RTC0->CTRL = (uint16_t)((RTC0->CTRL & ~(uint16_t)RTC_CTRL_ALM_MATCH_MASK) |
                                RTC_CTRL_ALM_MATCH(kRTC_MatchSecMinHrDayMnthYr));
        IRTC_GetDatetime(RTC0, &now);
        rtc_from_irtc(&now, &t);
        s_time_valid = rtc_time_ok(&t);
    }
    else
    {
        irtc_config_t config;

        IRTC_GetDefaultConfig(&config);
        config.alrmMatch = kRTC_MatchSecMinHrDayMnthYr;
        if (IRTC_Init(RTC0, &config) != kStatus_Success)
        {
            return BSP_ERR_IO;
        }
        s_time_valid = false;
        BSP_LOGW("rtc", "counters were invalid (power loss): time must be set");
    }

    if (!rtc_unlock())
    {
        return BSP_ERR_IO;
    }
    IRTC_DisableInterrupts(RTC0, kIRTC_AlarmInterruptEnable);
    IRTC_ClearStatusFlags(RTC0, kIRTC_AlarmFlag);
    NVIC_SetPriority(RTC0_ALARM_IRQn, BSP_CONFIG_RTC_IRQ_PRIORITY);
    NVIC_ClearPendingIRQ(RTC0_ALARM_IRQn);
    (void)EnableIRQ(RTC0_ALARM_IRQn);

    s_rtc_ready = true;
    return BSP_OK;
}

bsp_status_t bsp_rtc_set_time(const bsp_rtc_time_t *time)
{
    irtc_datetime_t d;
    status_t st;

    if ((time == NULL) || !rtc_time_ok(time))
    {
        return BSP_ERR_PARAM;
    }
    if (!s_rtc_ready)
    {
        return BSP_ERR_STATE;
    }
    rtc_to_irtc(time, &d);
    taskENTER_CRITICAL();
    if (!rtc_unlock())
    {
        taskEXIT_CRITICAL();
        BSP_LOGE("rtc", "unlock failed");
        return BSP_ERR_IO;
    }
    st = IRTC_SetDatetime(RTC0, &d);
    taskEXIT_CRITICAL();
    if (st != kStatus_Success)
    {
        return BSP_ERR_PARAM;
    }
    s_time_valid = true;
    return BSP_OK;
}

bsp_status_t bsp_rtc_get_time(bsp_rtc_time_t *time)
{
    irtc_datetime_t d;

    if (time == NULL)
    {
        return BSP_ERR_PARAM;
    }
    if (!s_rtc_ready)
    {
        return BSP_ERR_STATE;
    }
    taskENTER_CRITICAL();
    IRTC_GetDatetime(RTC0, &d);
    taskEXIT_CRITICAL();
    rtc_from_irtc(&d, time);
    return s_time_valid ? BSP_OK : BSP_ERR_DATA;
}

bsp_status_t bsp_rtc_set_alarm(const bsp_rtc_time_t *time, bsp_rtc_alarm_cb_t cb, void *arg)
{
    irtc_datetime_t d;
    status_t st = kStatus_Success;

    if (!s_rtc_ready)
    {
        return BSP_ERR_STATE;
    }
    if ((cb != NULL) && ((time == NULL) || !rtc_time_ok(time)))
    {
        return BSP_ERR_PARAM;
    }

    taskENTER_CRITICAL();
    if (!rtc_unlock())
    {
        taskEXIT_CRITICAL();
        BSP_LOGE("rtc", "unlock failed");
        return BSP_ERR_IO;
    }
    IRTC_DisableInterrupts(RTC0, kIRTC_AlarmInterruptEnable);
    IRTC_ClearStatusFlags(RTC0, kIRTC_AlarmFlag);
    NVIC_ClearPendingIRQ(RTC0_ALARM_IRQn);
    s_alarm_cb  = cb;
    s_alarm_arg = arg;
    if (cb != NULL)
    {
        rtc_to_irtc(time, &d);
        st = IRTC_SetAlarm(RTC0, &d);
        if (st == kStatus_Success)
        {
            IRTC_EnableInterrupts(RTC0, kIRTC_AlarmInterruptEnable);
        }
        else
        {
            s_alarm_cb = NULL;
        }
    }
    taskEXIT_CRITICAL();
    return (st == kStatus_Success) ? BSP_OK : BSP_ERR_PARAM;
}
