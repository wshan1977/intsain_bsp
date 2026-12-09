/*
 * L-100 BSP: watchdog
 *
 * The BSP starts and feeds the watchdog; the application decides when to feed (it knows which tasks
 * must be alive). Once started, the watchdog cannot be stopped until the next reset.
 */

#ifndef BSP_WDT_H_
#define BSP_WDT_H_

#include "bsp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Allowed timeout range */
#define BSP_WDT_TIMEOUT_MIN_MS (10U)
#define BSP_WDT_TIMEOUT_MAX_MS (60000U)

/**
 * @brief Start the watchdog.
 *
 * [task] Not thread-safe against itself: call from one start-up task.
 *
 * @param timeout_ms        BSP_WDT_TIMEOUT_MIN_MS .. BSP_WDT_TIMEOUT_MAX_MS
 * @param reset_on_timeout  true: a timeout resets the chip (product setting).
 *                          false: a timeout only sets a flag (bsp_wdt_timed_out); for tests and bring-up.
 *
 * Calling it again while running: allowed only to switch reset_on_timeout from false to true with the
 * same timeout (the hardware cannot turn the reset off or the watchdog off).
 *
 * @return BSP_OK
 * @return BSP_ERR_PARAM      timeout out of range
 * @return BSP_ERR_STATE      already running with another timeout, or asked to turn the reset off
 * @return BSP_ERR_NO_DEVICE  watchdog clock not running
 */
bsp_status_t bsp_wdt_start(uint32_t timeout_ms, bool reset_on_timeout);

/**
 * @brief Feed (restart the timeout).
 * [task] [ISR] Thread-safe, non-blocking.
 * @return BSP_OK, BSP_ERR_STATE (not started)
 */
bsp_status_t bsp_wdt_feed(void);

/**
 * @brief Read and clear the timeout flag (only meaningful with reset_on_timeout = false).
 * [task] Thread-safe.
 * @return BSP_OK, BSP_ERR_PARAM (NULL), BSP_ERR_STATE (not started)
 */
bsp_status_t bsp_wdt_timed_out(bool *timed_out);

#ifdef __cplusplus
}
#endif

#endif /* BSP_WDT_H_ */
