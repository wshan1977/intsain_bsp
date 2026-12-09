/*
 * L-100 BSP: core (bsp_init, version, status names, log hook)
 */

#include <stdarg.h>
#include <stdio.h>

#include "bsp.h"
#include "bsp_config.h"
#include "bsp_log.h"
#include "bsp_version.h"
#include "bsp_board.h"

#define BSP_LOG_LINE_MAX (128U)

static bool s_bsp_initialized;
static bsp_log_hook_t s_log_hook;
static bsp_log_level_t s_log_level = BSP_CONFIG_LOG_LEVEL;

bsp_status_t bsp_init(void)
{
    if (s_bsp_initialized)
    {
        return BSP_OK;
    }

    /* MPU, caches, clocks, debug console pins and console (boards/<board>/<core>/hardware_init.c) */
    BOARD_InitHardware();

    s_bsp_initialized = true;
    return BSP_OK;
}

void bsp_get_version(bsp_version_t *version)
{
    if (version == NULL)
    {
        return;
    }
    version->major     = (uint16_t)BSP_VERSION_MAJOR;
    version->commit    = (uint16_t)BSP_VERSION_COMMIT;
    version->build     = (uint32_t)BSP_BUILD_NUMBER;
    version->commit_id = BSP_COMMIT_ID;
}

void bsp_set_log_hook(bsp_log_hook_t hook, bsp_log_level_t level)
{
    s_log_hook  = hook;
    s_log_level = level;
}

const char *bsp_status_str(bsp_status_t status)
{
    switch (status)
    {
        case BSP_OK:
            return "OK";
        case BSP_ERR_PARAM:
            return "PARAM";
        case BSP_ERR_STATE:
            return "STATE";
        case BSP_ERR_TIMEOUT:
            return "TIMEOUT";
        case BSP_ERR_BUSY:
            return "BUSY";
        case BSP_ERR_NO_DEVICE:
            return "NO_DEVICE";
        case BSP_ERR_IO:
            return "IO";
        case BSP_ERR_DATA:
            return "DATA";
        case BSP_ERR_NO_RESOURCE:
            return "NO_RESOURCE";
        case BSP_ERR_NOT_SUPPORTED:
            return "NOT_SUPPORTED";
        default:
            return "UNKNOWN";
    }
}

void bsp_log(bsp_log_level_t level, const char *module, const char *fmt, ...)
{
    char line[BSP_LOG_LINE_MAX];
    va_list ap;
    bsp_log_hook_t hook = s_log_hook;

    if ((hook == NULL) || (level == BSP_LOG_NONE) || (level > s_log_level))
    {
        return;
    }
    va_start(ap, fmt);
    (void)vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    hook(level, module, line);
}
