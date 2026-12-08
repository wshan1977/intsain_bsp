# L-100 BSP test firmware (cm33_core0, FreeRTOS)
#
# Shell over debug console runs test_xxx() items of L100_BSP_Checklist.xlsx.

cmake_minimum_required(VERSION 3.22.0)

# BSP root (source/) and shared board files: boards/${board}
cmake_path(SET BSP_ROOT NORMALIZE ${CMAKE_CURRENT_LIST_DIR}/../..)
cmake_path(APPEND app_conf_file ${CMAKE_CURRENT_LIST_DIR} prj.conf)
set(CONF_FILE ${BSP_ROOT}/boards/${board}/${core_id}/prj.conf ${app_conf_file} ${CONF_FILE})
include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(l100_bsp_test LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/freertos_examples/freertos_hello)

include(${SdkRootDirPath}/CMakeLists.txt)

include(${BSP_ROOT}/boards/${board}/board_files.cmake)

mcux_add_source(
    SOURCES main.c
            app.h
            test_shell.c
            test_shell.h
            tests/test_boot.c
            tests/test_wdt.c
            tests/test_nor.c
            tests/test_psram.c
            tests/test_rtos.c
            tests/test_gpio.c
            tests/test_pwm.c
            tests/test_rtc.c
)

mcux_add_include(INCLUDES . tests)

# BSP version X.Y.Z (common/bsp_version.h), regenerated on every build
include(${BSP_ROOT}/cmake/bsp_version.cmake)
bsp_add_build_info(${MCUX_SDK_PROJECT_NAME})

mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
