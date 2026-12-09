/*
 * L-100 BSP internal: logging through the application log hook
 *
 * Not a public header: only bsp/ and boards/ sources include it.
 */

#ifndef BSP_LOG_H_
#define BSP_LOG_H_

#include "bsp_common.h"

/* printf-style; formats into a stack buffer and calls the hook. Task context only. */
void bsp_log(bsp_log_level_t level, const char *module, const char *fmt, ...);

#define BSP_LOGE(mod, ...) bsp_log(BSP_LOG_ERROR, (mod), __VA_ARGS__)
#define BSP_LOGW(mod, ...) bsp_log(BSP_LOG_WARN, (mod), __VA_ARGS__)
#define BSP_LOGI(mod, ...) bsp_log(BSP_LOG_INFO, (mod), __VA_ARGS__)
#define BSP_LOGD(mod, ...) bsp_log(BSP_LOG_DEBUG, (mod), __VA_ARGS__)

#endif /* BSP_LOG_H_ */
