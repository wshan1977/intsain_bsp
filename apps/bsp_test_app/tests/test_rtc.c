/*
 * Checklist 19: RTC (IRTC RTC0 on OSC32K)
 *
 *   1. OSC32K is running (enabled here if the boot code left it off)
 *   2. Date/time set and read back unchanged
 *   3. Set 2026-12-31 23:59:58, wait 3 s: must read 2027-01-01 00:00:01 (+/- 1 s).
 *      Checks counting and the second/minute/hour/day/month/year rollover.
 *   4. Alarm 2 s ahead (full date match): alarm flag must set within 1~3 s.
 *
 * IRTC_Init() resets the RTC, so the time set before this test is lost.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_irtc.h"
#include "test_shell.h"

#define RTC_ROLLOVER_WAIT_MS (3000U)
#define RTC_ALARM_AHEAD_S    (2U)
#define RTC_ALARM_TIMEOUT_MS (4000U)
#define RTC_ALARM_MIN_MS     (1000U)
#define RTC_ALARM_MAX_MS     (3000U)

/* SDK PRINTF has no zero padding: "2026-12-31 23:59:58" built by hand */
static void rtc_print(const char *label, const irtc_datetime_t *t)
{
    char s[20];
    const uint16_t v[6] = {t->year, t->month, t->day, t->hour, t->minute, t->second};
    const char sep[6]   = {'-', '-', ' ', ':', ':', '\0'};
    uint32_t n          = 0;

    s[n++] = (char)('0' + (v[0] / 1000U) % 10U);
    s[n++] = (char)('0' + (v[0] / 100U) % 10U);
    s[n++] = (char)('0' + (v[0] / 10U) % 10U);
    s[n++] = (char)('0' + v[0] % 10U);
    s[n++] = sep[0];
    for (uint32_t i = 1; i < 6U; i++)
    {
        s[n++] = (char)('0' + (v[i] / 10U) % 10U);
        s[n++] = (char)('0' + v[i] % 10U);
        s[n++] = sep[i];
    }
    PRINTF("%s: %s\r\n", label, s);
}

static uint32_t rtc_seconds_of_day(const irtc_datetime_t *t)
{
    return ((uint32_t)t->hour * 3600U) + ((uint32_t)t->minute * 60U) + t->second;
}

static void rtc_set(uint16_t year, uint8_t month, uint8_t day, uint8_t weekday, uint8_t hour, uint8_t minute,
                    uint8_t second, irtc_datetime_t *t)
{
    t->year    = year;
    t->month   = month;
    t->day     = day;
    t->weekDay = weekday;
    t->hour    = hour;
    t->minute  = minute;
    t->second  = second;
}

static bool rtc_check_osc32k(void)
{
    if (CLOCK_GetOsc32KFreq() == 0U)
    {
        clock_osc32k_config_t config = {
            .bypass = false, .monitorEnable = false, .lowPowerMode = false, .cap = kCLOCK_Osc32kCapPf0};
        CLOCK_EnableOsc32K(&config);
        PRINTF("OSC32K was off, enabled\r\n");
    }
    PRINTF("OSC32K          : %u Hz\r\n", CLOCK_GetOsc32KFreq());
    return (CLOCK_GetOsc32KFreq() != 0U);
}

static bool rtc_check_set_get(void)
{
    irtc_datetime_t set, get;

    rtc_set(2026, 12, 31, 4 /* Thu */, 23, 59, 58, &set);
    if (IRTC_SetDatetime(RTC0, &set) != kStatus_Success)
    {
        PRINTF("IRTC_SetDatetime failed\r\n");
        return false;
    }
    IRTC_GetDatetime(RTC0, &get);
    rtc_print("set             ", &set);
    rtc_print("read back       ", &get);

    return (get.year == set.year) && (get.month == set.month) && (get.day == set.day) &&
           (rtc_seconds_of_day(&get) - rtc_seconds_of_day(&set) <= 1U);
}

static bool rtc_check_rollover(void)
{
    irtc_datetime_t get;
    uint32_t sec;

    vTaskDelay(pdMS_TO_TICKS(RTC_ROLLOVER_WAIT_MS));
    IRTC_GetDatetime(RTC0, &get);
    rtc_print("after 3 s       ", &get);

    /* 23:59:58 + 3 s = 2027-01-01 00:00:01; accept 00:00:00 .. 00:00:02 */
    sec = rtc_seconds_of_day(&get);
    if ((get.year != 2027U) || (get.month != 1U) || (get.day != 1U) || (sec > 2U))
    {
        PRINTF("expected        : 2027-01-01 00:00:01 (+/- 1 s)\r\n");
        return false;
    }
    return true;
}

static bool rtc_check_alarm(void)
{
    irtc_datetime_t now, alarm;
    TickType_t start;
    uint32_t elapsed_ms;
    bool fired = false;

    rtc_set(2027, 1, 1, 5 /* Fri */, 0, 0, 10, &now);
    (void)IRTC_SetDatetime(RTC0, &now);
    alarm        = now;
    alarm.second = (uint8_t)(now.second + RTC_ALARM_AHEAD_S);

    IRTC_ClearStatusFlags(RTC0, kIRTC_AlarmFlag);
    if (IRTC_SetAlarm(RTC0, &alarm) != kStatus_Success)
    {
        PRINTF("IRTC_SetAlarm failed\r\n");
        return false;
    }
    rtc_print("alarm set       ", &alarm);

    start = xTaskGetTickCount();
    do
    {
        if ((IRTC_GetStatusFlags(RTC0) & kIRTC_AlarmFlag) != 0U)
        {
            fired = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    } while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(RTC_ALARM_TIMEOUT_MS));
    elapsed_ms = (uint32_t)(xTaskGetTickCount() - start) * portTICK_PERIOD_MS;
    IRTC_ClearStatusFlags(RTC0, kIRTC_AlarmFlag);

    if (!fired)
    {
        PRINTF("alarm           : not fired within %u ms\r\n", RTC_ALARM_TIMEOUT_MS);
        return false;
    }
    PRINTF("alarm           : fired after %u ms (expected %u ~ %u)\r\n", elapsed_ms, RTC_ALARM_MIN_MS,
           RTC_ALARM_MAX_MS);
    return (elapsed_ms >= RTC_ALARM_MIN_MS) && (elapsed_ms <= RTC_ALARM_MAX_MS);
}

test_result_t test_rtc(void)
{
    irtc_config_t config;

    if (!rtc_check_osc32k())
    {
        return TEST_FAIL;
    }

    IRTC_GetDefaultConfig(&config);
    config.alrmMatch = kRTC_MatchSecMinHrDayMnthYr;
    if (IRTC_Init(RTC0, &config) != kStatus_Success)
    {
        PRINTF("IRTC_Init failed\r\n");
        return TEST_FAIL;
    }

    if (!rtc_check_set_get() || !rtc_check_rollover() || !rtc_check_alarm())
    {
        return TEST_FAIL;
    }
    return TEST_PASS;
}
