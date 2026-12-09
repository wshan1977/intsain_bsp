/*
 * L-100 BSP: common types (status codes, timeouts, logging)
 *
 * Rules: docs/bsp_api_rules.md
 */

#ifndef BSP_COMMON_H_
#define BSP_COMMON_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Result of every BSP function that can fail. BSP_OK = 0, errors are negative. */
typedef enum
{
    BSP_OK                = 0,   /**< Success */
    BSP_ERR_PARAM         = -1,  /**< Invalid argument (NULL, out of range, unknown ID) */
    BSP_ERR_STATE         = -2,  /**< Not allowed in the current state (not initialized, busy recovering) */
    BSP_ERR_TIMEOUT       = -3,  /**< Did not complete within the timeout */
    BSP_ERR_BUSY          = -4,  /**< Resource used by another caller (non-blocking call) */
    BSP_ERR_NO_DEVICE     = -5,  /**< Device does not answer or has a wrong ID */
    BSP_ERR_IO            = -6,  /**< Hardware error during a transfer */
    BSP_ERR_DATA          = -7,  /**< Data check failed (compare, CRC) */
    BSP_ERR_NO_RESOURCE   = -8,  /**< Internal resource exhausted (buffer, queue) */
    BSP_ERR_NOT_SUPPORTED = -9,  /**< Function or item not present on this board */
} bsp_status_t;

/** timeout_ms value: wait without limit (only when the caller chooses it explicitly) */
#define BSP_WAIT_FOREVER (0xFFFFFFFFU)

/** timeout_ms value: do not wait */
#define BSP_NO_WAIT (0U)

/** Log levels for bsp_set_log_hook() / BSP_LOG_LEVEL in config/bsp_config.h */
typedef enum
{
    BSP_LOG_NONE = 0,
    BSP_LOG_ERROR,
    BSP_LOG_WARN,
    BSP_LOG_INFO,
    BSP_LOG_DEBUG,
} bsp_log_level_t;

/**
 * Log output function supplied by the application. The BSP never prints by itself.
 * Called from task context only (BSP does not log from ISRs).
 */
typedef void (*bsp_log_hook_t)(bsp_log_level_t level, const char *module, const char *msg);

/** Short name of a status code, for logs ("OK", "TIMEOUT", ...). [any] */
const char *bsp_status_str(bsp_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* BSP_COMMON_H_ */
