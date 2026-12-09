/*
 * L-100 BSP: public entry header
 *
 * Applications include only this file (or single bsp_<module>.h headers).
 * Layers: application -> bsp/include -> boards/<board> -> SDK fsl_* drivers
 *
 * Rules: docs/bsp_api_rules.md
 */

#ifndef BSP_H_
#define BSP_H_

#include "bsp_common.h"

/* Module headers (added as modules are implemented) */
#include "bsp_gpio.h"
#include "bsp_rtc.h"
#include "bsp_wdt.h"

#ifdef __cplusplus
extern "C" {
#endif

/** BSP version (common/bsp_version.h) */
typedef struct
{
    uint16_t major;       /**< API generation; incremented on incompatible API changes */
    uint16_t commit;      /**< Commits since the major version was set */
    uint32_t build;       /**< Build number */
    const char *commit_id; /**< Short git commit id */
} bsp_version_t;

/**
 * @brief Initialize the board and the core BSP modules.
 *
 * MPU, clocks, default pin states, caches, debug console (if enabled in bsp_config.h), and the core
 * modules that need no RTOS (clock, rtc). Other modules are initialized by the application with
 * bsp_<module>_init() when needed.
 *
 * [pre-RTOS] Call once from main() before vTaskStartScheduler(). Calling it again returns BSP_OK.
 *
 * @return BSP_OK
 * @return BSP_ERR_NO_DEVICE  a core device did not start (e.g. 32 kHz oscillator)
 */
bsp_status_t bsp_init(void);

/** Reset cause bits (bsp_get_reset_cause); several can be set at once */
#define BSP_RESET_POWER_ON (1UL << 0) /**< Power-on */
#define BSP_RESET_PIN      (1UL << 1) /**< Reset pin */
#define BSP_RESET_WATCHDOG (1UL << 2) /**< Watchdog timeout */
#define BSP_RESET_SOFTWARE (1UL << 3) /**< Software / debugger reset (core reset request) */
#define BSP_RESET_OTHER    (1UL << 31) /**< Any other source (security, code watchdog, ...) */

/**
 * @brief Cause of the last reset, latched by bsp_init() (the hardware flags are cleared there).
 * [any] Returns 0 before bsp_init().
 */
uint32_t bsp_get_reset_cause(void);

/** @brief BSP version. [any] */
void bsp_get_version(bsp_version_t *version);

/**
 * @brief Register the log output function (NULL: discard logs).
 * [task] Not thread-safe: call once at start-up.
 */
void bsp_set_log_hook(bsp_log_hook_t hook, bsp_log_level_t level);

#ifdef __cplusplus
}
#endif

#endif /* BSP_H_ */
