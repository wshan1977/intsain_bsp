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
