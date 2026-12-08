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
            tests/test_rtos.c
            fw_version.h
)

mcux_add_include(INCLUDES . tests)

# Build number / build time: fw_build_info.h is regenerated on every build
set(FW_BUILD_INFO_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_target(fw_build_info ALL
    COMMAND ${CMAKE_COMMAND} -DOUT=${FW_BUILD_INFO_DIR}/fw_build_info.h
                             -DCOUNTER=${FW_BUILD_INFO_DIR}/fw_build_number.txt
                             -P ${BSP_ROOT}/cmake/fw_build_info.cmake
    BYPRODUCTS ${FW_BUILD_INFO_DIR}/fw_build_info.h
    COMMENT "Generating fw_build_info.h"
)
add_dependencies(${MCUX_SDK_PROJECT_NAME} fw_build_info)
target_include_directories(${MCUX_SDK_PROJECT_NAME} PRIVATE ${FW_BUILD_INFO_DIR})

mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
