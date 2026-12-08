# L-100 BSP test firmware, cm33_core1 image (bare metal)
#
# Output core1_image.bin is embedded into bsp_test (cm33_core0) and booted by test_dualcore().
# Normally built automatically by apps/bsp_test/CMakeLists.txt; it can also be built alone
# with the presets of this folder (core_id cm33_core1, RAM linked at 0x20600000).

cmake_minimum_required(VERSION 3.22.0)

include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

# SDK board files of the single core hello_world for cm33_core1 (clock/pin files, not used at run time)
project(l100_bsp_test_core1 LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/demo_apps/hello_world)

include(${SdkRootDirPath}/CMakeLists.txt)

mcux_add_source(
    SOURCES main.c
            ../bsp_test/tests/dualcore_mailbox.h
)

mcux_add_include(INCLUDES ../bsp_test/tests)

mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/core1_image.bin)
