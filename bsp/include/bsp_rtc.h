/*
 * L-100 BSP: real-time clock (calendar date/time, one alarm)
 *
 * The RTC keeps running across resets (not across power loss without backup). bsp_rtc_init() keeps a
 * running time; after power loss the time is invalid until bsp_rtc_set_time().
 */

#ifndef BSP_RTC_H_
#define BSP_RTC_H_

#include "bsp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Calendar time (local time; the BSP does no time zone handling) */
typedef struct
{
    uint16_t year;   /**< 2000 .. 2099 */
    uint8_t month;   /**< 1 .. 12 */
    uint8_t day;     /**< 1 .. days in month */
    uint8_t hour;    /**< 0 .. 23 */
    uint8_t minute;  /**< 0 .. 59 */
    uint8_t second;  /**< 0 .. 59 */
} bsp_rtc_time_t;

/** Alarm callback. Context: ISR (see bsp_gpio_callback_t for the rules). */
typedef void (*bsp_rtc_alarm_cb_t)(void *arg);

/**
 * @brief Start the 32 kHz oscillator and the RTC. Keeps the time if the RTC is already running.
 * [pre-RTOS] or [task], once at start-up. Calling it again returns BSP_OK.
 * @return BSP_OK
 * @return BSP_ERR_NO_DEVICE  32 kHz oscillator does not run
 * @return BSP_ERR_IO         RTC registers could not be unlocked
 */
bsp_status_t bsp_rtc_init(void);

/**
 * @brief Set date and time (the day of the week is computed).
 * [task] Thread-safe.
 * @return BSP_OK, BSP_ERR_PARAM (NULL or out of range), BSP_ERR_STATE (not initialized),
 *         BSP_ERR_IO (RTC registers could not be unlocked)
 */
bsp_status_t bsp_rtc_set_time(const bsp_rtc_time_t *time);

/**
 * @brief Read date and time.
 * [task] Thread-safe.
 * @return BSP_OK
 * @return BSP_ERR_DATA   time not set since the last power loss (*time still filled with the counter)
 * @return BSP_ERR_PARAM, BSP_ERR_STATE
 */
bsp_status_t bsp_rtc_get_time(bsp_rtc_time_t *time);

/**
 * @brief Set the alarm (exact date/time match) and its callback; cb NULL cancels the alarm.
 * One alarm only: a new call replaces the previous one. The alarm fires once.
 * [task] Thread-safe.
 * @return BSP_OK, BSP_ERR_PARAM (out of range), BSP_ERR_STATE (not initialized), BSP_ERR_IO (unlock failed)
 */
bsp_status_t bsp_rtc_set_alarm(const bsp_rtc_time_t *time, bsp_rtc_alarm_cb_t cb, void *arg);

#ifdef __cplusplus
}
#endif

#endif /* BSP_RTC_H_ */
