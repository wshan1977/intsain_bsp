# Copyright 2026 NXP
#
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.22.0)

# BSP root (source/) and shared board files: boards/${board}
cmake_path(SET BSP_ROOT NORMALIZE ${CMAKE_CURRENT_LIST_DIR}/../..)
set(CONF_FILE ${BSP_ROOT}/boards/${board}/${core_id}/prj.conf ${CONF_FILE})
include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(mimxrt700evk_hello_world_cm33_core0 LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/demo_apps/hello_world)

include(${SdkRootDirPath}/CMakeLists.txt)

include(${BSP_ROOT}/boards/${board}/board_files.cmake)

mcux_add_source(
    SOURCES hello_world.c
            app.h
)
mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)

mcux_add_include(INCLUDES .)

# BSP version X.Y.Z (common/bsp_version.h), regenerated on every build
include(${BSP_ROOT}/cmake/bsp_version.cmake)
bsp_add_build_info(${MCUX_SDK_PROJECT_NAME})
