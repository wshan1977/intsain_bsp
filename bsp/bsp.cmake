# L-100 BSP sources (board independent). Board tables come from boards/${board}/board_files.cmake.
#
# Usage in app CMakeLists.txt, after board_files.cmake:
#   include(${BSP_ROOT}/bsp/bsp.cmake)
#
# Public include path: bsp/include (+ config/). bsp/internal is for bsp/ and boards/ sources only, but
# mcux_add_include has no per-file scope, so the rule "apps include only bsp.h / bsp_*.h" is by review.

set(BSP_SRC_DIR ${CMAKE_CURRENT_LIST_DIR})

mcux_add_source(
    BASE_PATH ${BSP_SRC_DIR}
    SOURCES include/bsp.h
            include/bsp_common.h
            include/bsp_gpio.h
            include/bsp_rtc.h
            include/bsp_wdt.h
            internal/bsp_board.h
            internal/bsp_log.h
            core/bsp_core.c
            core/bsp_rtc.c
            core/bsp_wdt.c
            io/bsp_gpio.c
)

mcux_add_include(
    BASE_PATH ${BSP_SRC_DIR}
    INCLUDES include
             internal
)

mcux_add_include(
    BASE_PATH ${BSP_SRC_DIR}/..
    INCLUDES config
)
