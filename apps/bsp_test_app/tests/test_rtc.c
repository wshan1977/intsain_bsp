/*
 * Checklist 19: RTC through the BSP API (bsp_rtc.h; EVK: IRTC RTC0 on OSC32K)
 *
 *   0. Time at boot: shows whether the RTC kept a valid time across the last reset (info only;
 *      after power-on it is "not set", after a reset following this test it must be valid).
 *   1. API checks: set before init -> STATE, bad dates (Feb 29 of a non-leap year, month 13,
 *      year 1999) and NULL -> PARAM, Feb 29 of a leap year -> OK.
 *   2. Set 2026-12-31 23:59:58 and read back.
 *   3. Wait 3 s: must read 2027-01-01 00:00:01 (+/- 1 s): second..year rollover.
 *   4. Alarm 2 s ahead: callback (ISR) must come within 1~3 s.
 *   5. Alarm set and cancelled (cb NULL): no callback within 3 s.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "fsl_debug_console.h"
#include "bsp.h"
#include "test_shell.h"

#define RTC_ROLLOVER_WAIT_MS (3000U)
#define RTC_ALARM_AHEAD_S    (2U)
#define RTC_ALARM_TIMEOUT_MS (4000U)
#define RTC_ALARM_MIN_MS     (1000U)
#define RTC_ALARM_MAX_MS     (3000U)
#define RTC_CANCEL_WAIT_MS   (3000U)

static SemaphoreHandle_t s_alarm_sem;

static void alarm_cb(void *arg)
{
    BaseType_t woken = pdFALSE;

    (void)arg;
    (void)xSemaphoreGiveFromISR(s_alarm_sem, &woken);
    portYIELD_FROM_ISR(woken);
}

/* SDK PRINTF has no zero padding: "2026-12-31 23:59:58" built by hand */
static void rtc_print(const char *label, const bsp_rtc_time_t *t)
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

static bsp_rtc_time_t rtc_t(uint16_t y, uint8_t mo, uint8_t d, uint8_t h, uint8_t mi, uint8_t s)
{
    bsp_rtc_time_t t = {.year = y, .month = mo, .day = d, .hour = h, .minute = mi, .second = s};
    return t;
}

static uint32_t rtc_sec_of_day(const bsp_rtc_time_t *t)
{
    return ((uint32_t)t->hour * 3600U) + ((uint32_t)t->minute * 60U) + t->second;
}

static bool expect(const char *what, bsp_status_t got, bsp_status_t want)
{
    bool ok = (got == want);

    PRINTF("  %s : %s (expected %s) %s\r\n", what, bsp_status_str(got), bsp_status_str(want), ok ? "OK" : "FAIL");
    return ok;
}

static bool rtc_check_api(bool first_run)
{
    bsp_rtc_time_t t;
    bsp_status_t st;
    bool ok = true;

    PRINTF("API checks\r\n");
    if (first_run)
    {
        t  = rtc_t(2026, 1, 1, 0, 0, 0);
        ok = expect("set before init     ", bsp_rtc_set_time(&t), BSP_ERR_STATE) && ok;
    }
    ok = expect("bsp_rtc_init        ", bsp_rtc_init(), BSP_OK) && ok;
    ok = expect("bsp_rtc_init again  ", bsp_rtc_init(), BSP_OK) && ok;

    st = bsp_rtc_get_time(&t);
    if (st == BSP_OK)
    {
        rtc_print("  time at boot        : valid", &t);
    }
    else
    {
        PRINTF("  time at boot        : %s (not set since power loss)\r\n", bsp_status_str(st));
    }

    t  = rtc_t(2026, 2, 29, 12, 0, 0);
    ok = expect("set 2026-02-29      ", bsp_rtc_set_time(&t), BSP_ERR_PARAM) && ok;
    t  = rtc_t(2026, 13, 1, 12, 0, 0);
    ok = expect("set month 13        ", bsp_rtc_set_time(&t), BSP_ERR_PARAM) && ok;
    t  = rtc_t(1999, 12, 31, 12, 0, 0);
    ok = expect("set year 1999       ", bsp_rtc_set_time(&t), BSP_ERR_PARAM) && ok;
    ok = expect("set NULL            ", bsp_rtc_set_time(NULL), BSP_ERR_PARAM) && ok;
    ok = expect("get NULL            ", bsp_rtc_get_time(NULL), BSP_ERR_PARAM) && ok;
    t  = rtc_t(2028, 2, 29, 12, 0, 0);
    ok = expect("set 2028-02-29 leap ", bsp_rtc_set_time(&t), BSP_OK) && ok;
    return ok;
}

static bool rtc_check_set_rollover(void)
{
    bsp_rtc_time_t set = rtc_t(2026, 12, 31, 23, 59, 58);
    bsp_rtc_time_t get;
    uint32_t sec;

    PRINTF("set / rollover\r\n");
    if (bsp_rtc_set_time(&set) != BSP_OK)
    {
        PRINTF("  bsp_rtc_set_time failed\r\n");
        return false;
    }
    (void)bsp_rtc_get_time(&get);
    rtc_print("  set                 ", &set);
    rtc_print("  read back           ", &get);
    if ((get.year != set.year) || (get.month != set.month) || (get.day != set.day) ||
        (rtc_sec_of_day(&get) - rtc_sec_of_day(&set) > 1U))
    {
        return false;
    }

    vTaskDelay(pdMS_TO_TICKS(RTC_ROLLOVER_WAIT_MS));
    if (bsp_rtc_get_time(&get) != BSP_OK)
    {
        PRINTF("  bsp_rtc_get_time not OK after set\r\n");
        return false;
    }
    rtc_print("  after 3 s           ", &get);
    sec = rtc_sec_of_day(&get);
    if ((get.year != 2027U) || (get.month != 1U) || (get.day != 1U) || (sec > 2U))
    {
        PRINTF("  expected            : 2027-01-01 00:00:01 (+/- 1 s)\r\n");
        return false;
    }
    return true;
}

static bool rtc_check_alarm(void)
{
    bsp_rtc_time_t now   = rtc_t(2027, 1, 1, 0, 0, 10);
    bsp_rtc_time_t alarm = rtc_t(2027, 1, 1, 0, 0, 10 + RTC_ALARM_AHEAD_S);
    TickType_t start;
    uint32_t elapsed_ms;
    bool fired;

    PRINTF("alarm\r\n");
    if (s_alarm_sem == NULL)
    {
        s_alarm_sem = xSemaphoreCreateBinary();
        if (s_alarm_sem == NULL)
        {
            PRINTF("  semaphore create failed\r\n");
            return false;
        }
    }
    (void)xSemaphoreTake(s_alarm_sem, 0);

    /* Set right after the 3 s wait: this is where a re-locked RTC used to hang the board */
    if (!expect("set time again      ", bsp_rtc_set_time(&now), BSP_OK) ||
        !expect("set_alarm +2 s      ", bsp_rtc_set_alarm(&alarm, alarm_cb, NULL), BSP_OK))
    {
        return false;
    }
    rtc_print("  alarm at            ", &alarm);
    start      = xTaskGetTickCount();
    fired      = (xSemaphoreTake(s_alarm_sem, pdMS_TO_TICKS(RTC_ALARM_TIMEOUT_MS)) == pdTRUE);
    elapsed_ms = (uint32_t)(xTaskGetTickCount() - start) * portTICK_PERIOD_MS;
    if (!fired)
    {
        PRINTF("  callback            : none within %u ms\r\n", RTC_ALARM_TIMEOUT_MS);
        return false;
    }
    PRINTF("  callback            : after %u ms (expected %u ~ %u)\r\n", elapsed_ms, RTC_ALARM_MIN_MS,
           RTC_ALARM_MAX_MS);
    if ((elapsed_ms < RTC_ALARM_MIN_MS) || (elapsed_ms > RTC_ALARM_MAX_MS))
    {
        return false;
    }

    /* Cancel: set an alarm, cancel it, no callback may come */
    (void)bsp_rtc_set_time(&now);
    (void)bsp_rtc_set_alarm(&alarm, alarm_cb, NULL);
    (void)expect("cancel (cb NULL)    ", bsp_rtc_set_alarm(NULL, NULL, NULL), BSP_OK);
    fired = (xSemaphoreTake(s_alarm_sem, pdMS_TO_TICKS(RTC_CANCEL_WAIT_MS)) == pdTRUE);
    PRINTF("  after cancel %u ms : %s\r\n", RTC_CANCEL_WAIT_MS, fired ? "callback came (FAIL)" : "no callback");
    return !fired;
}

test_result_t test_rtc(void)
{
    static bool s_ran;
    bool ok;

    ok    = rtc_check_api(!s_ran);
    s_ran = true;
    ok    = rtc_check_set_rollover() && ok;
    ok    = rtc_check_alarm() && ok;
    return ok ? TEST_PASS : TEST_FAIL;
}
