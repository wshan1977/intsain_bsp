# L-100 BSP test firmware (cm33_core0, FreeRTOS)
#
# Shell over debug console runs test_xxx() items of L100_BSP_Checklist.xlsx.

cmake_minimum_required(VERSION 3.22.0)

# BSP root (source/) and shared board files: boards/${board}
cmake_path(SET BSP_ROOT NORMALIZE ${CMAKE_CURRENT_LIST_DIR}/../..)
cmake_path(APPEND app_conf_file ${CMAKE_CURRENT_LIST_DIR} prj.conf)
# Kconfig: board, then SDK drivers the BSP needs (bsp/prj.conf), then this app
set(CONF_FILE ${BSP_ROOT}/boards/${board}/${core_id}/prj.conf ${BSP_ROOT}/bsp/prj.conf ${app_conf_file} ${CONF_FILE})
include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(l100_bsp_test_app LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/freertos_examples/freertos_hello)

include(${SdkRootDirPath}/CMakeLists.txt)

include(${BSP_ROOT}/boards/${board}/board_files.cmake)
include(${BSP_ROOT}/bsp/bsp.cmake)

mcux_add_source(
    SOURCES main.c
            app.h
            test_shell.c
            test_shell.h
            tests/test_boot.c
            tests/test_wdt.c
            tests/test_dualcore.c
            tests/dualcore_mailbox.h
            tests/core1_image.S
            tests/test_nor_boot.c
            tests/test_nor.c
            tests/test_psram.c
            tests/test_rtos.c
            tests/test_uart.c
            tests/test_i2c.c
            tests/test_gpio.c
            tests/test_pwm.c
            tests/test_rtc.c
            tests/test_usb.c
            tests/test_wifi_sdio.c
            tests/test_wifi_basic.c
            tests/test_ble_hci.c
            tests/test_wifi_antcfg.c
            wifi/wifi_config.h
            wifi/lwipopts.h
            wifi/lwippools.h
            tests/usb/usb_device_descriptor.c
            tests/usb/usb_device_descriptor.h
)

mcux_add_include(INCLUDES . tests tests/usb wifi)

# RAM linked image + Wi-Fi module firmware XIP region in NOR (boards/${board}/linker)
mcux_remove_armgcc_linker_script(
    BASE_PATH ${SdkRootDirPath}
    TARGETS debug release
    LINKER ${device_root}/${soc_portfolio}/${soc_series}/${device}/gcc/${CONFIG_MCUX_TOOLCHAIN_LINKER_DEVICE_PREFIX}_ram.ld
)
mcux_add_armgcc_linker_script(
    BASE_PATH ${BSP_ROOT}
    TARGETS debug release
    LINKER boards/${board}/linker/${CONFIG_MCUX_TOOLCHAIN_LINKER_DEVICE_PREFIX}_ram.ld
)

# Wi-Fi stack (test_wifi_basic): drivers do cache maintenance on cacheable buffers (as SDK wifi examples)
mcux_add_macro(CC "-DFSL_SDK_ENABLE_DRIVER_CACHE_CONTROL=1")

# USB device stack (test_usb): FreeRTOS OSA, buffers in cacheable RAM (stack does cache maintenance)
mcux_add_macro(CC "-DUSB_STACK_FREERTOS -DUSB_DEVICE_CONFIG_BUFFER_PROPERTY_CACHEABLE=1")

# cm33_core1 image for test_dualcore (core1/), built before this app and embedded
# by tests/core1_image.S. Core1 always uses its RAM linked debug/release preset.
if(CMAKE_BUILD_TYPE MATCHES "release")
    set(CORE1_PRESET release)
else()
    set(CORE1_PRESET debug)
endif()
set(CORE1_DIR ${CMAKE_CURRENT_LIST_DIR}/core1)
set(CORE1_BUILD_DIR ${CORE1_DIR}/${CORE1_PRESET})
set(CORE1_BIN ${CORE1_BUILD_DIR}/core1_image.bin)
if(NOT EXISTS ${CORE1_BUILD_DIR}/build.ninja)
    message(STATUS "Configuring bsp_test_app core1 (preset ${CORE1_PRESET})")
    execute_process(COMMAND ${CMAKE_COMMAND} --preset ${CORE1_PRESET}
                    WORKING_DIRECTORY ${CORE1_DIR} RESULT_VARIABLE core1_cfg_result)
    if(NOT core1_cfg_result EQUAL 0)
        message(FATAL_ERROR "bsp_test_app core1 configure failed")
    endif()
endif()
add_custom_target(${MCUX_SDK_PROJECT_NAME}_core1 ALL
    COMMAND ${CMAKE_COMMAND} --build ${CORE1_BUILD_DIR}
    BYPRODUCTS ${CORE1_BIN}
    COMMENT "Building bsp_test_app core1 (cm33_core1 image)"
    USES_TERMINAL)
add_dependencies(${MCUX_SDK_PROJECT_NAME} ${MCUX_SDK_PROJECT_NAME}_core1)
target_include_directories(${MCUX_SDK_PROJECT_NAME} PRIVATE ${CORE1_BUILD_DIR})
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/tests/core1_image.S PROPERTIES OBJECT_DEPENDS ${CORE1_BIN})

# BSP version X.Y.Z (common/bsp_version.h), regenerated on every build
include(${BSP_ROOT}/cmake/bsp_version.cmake)
bsp_add_build_info(${MCUX_SDK_PROJECT_NAME})

mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
