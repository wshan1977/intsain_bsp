# MIMXRT700-EVK board files (shared by all apps)
#
# Usage in app CMakeLists.txt:
#   include(${BSP_ROOT}/boards/${board}/board_files.cmake)

set(BSP_BOARD_DIR ${CMAKE_CURRENT_LIST_DIR})

mcux_add_configuration(
    CC "-DSDK_DEBUGCONSOLE=1"
    CX "-DSDK_DEBUGCONSOLE=1"
)

mcux_add_source(
    BASE_PATH ${BSP_BOARD_DIR}
    SOURCES board.c
            board.h
            bsp_board_gpio.c
            FreeRTOSConfigBoard.h
)

mcux_add_include(
    BASE_PATH ${BSP_BOARD_DIR}
    INCLUDES .
)

mcux_add_source(
    BASE_PATH ${BSP_BOARD_DIR}
    SOURCES ${core_id}/clock_config.c
            ${core_id}/clock_config.h
            ${core_id}/pin_mux.c
            ${core_id}/pin_mux.h
            ${core_id}/hardware_init.c
)

mcux_add_include(
    BASE_PATH ${BSP_BOARD_DIR}
    INCLUDES ${core_id}
)

# SDIO/SD host board config (uSDHC1), only for apps using the sdmmc middleware.
# Overrides the SDK template sdmmc_config.c/h (generic, missing board functions).
if(CONFIG_MCUX_COMPONENT_middleware.sdmmc.usdhc.template)
    mcux_add_source(
        BASE_PATH ${BSP_BOARD_DIR}
        SOURCES sdmmc_config.c
                sdmmc_config.h
    )
endif()

# Wi-Fi/BT module board config (M.2 slot pins, power/reset, uSDHC1), only for apps using the NXP Wi-Fi driver
if(CONFIG_MCUX_COMPONENT_middleware.wifi)
    mcux_add_source(
        BASE_PATH ${BSP_BOARD_DIR}
        SOURCES wifi_bt_config.c
                wifi_bt_config.h
    )
endif()
