# BSP version for apps (see common/bsp_version.h).
#
#   include(${BSP_ROOT}/cmake/bsp_version.cmake)
#   bsp_add_build_info(${MCUX_SDK_PROJECT_NAME})
#
# Regenerates <build>/generated/bsp_build_info.h before every build of <target> and adds
# common/ and the generated folder to its include path.

set(BSP_VERSION_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)

function(bsp_add_build_info target)
    set(gen_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
    add_custom_target(${target}_build_info ALL
        COMMAND ${CMAKE_COMMAND} -DOUT=${gen_dir}/bsp_build_info.h
                                 -DCOUNTER=${gen_dir}/bsp_build_number.txt
                                 -DVERSION_FILE=${BSP_VERSION_ROOT}/common/bsp_version.h
                                 -P ${BSP_VERSION_ROOT}/cmake/bsp_build_info.cmake
        BYPRODUCTS ${gen_dir}/bsp_build_info.h
        COMMENT "Generating bsp_build_info.h"
    )
    add_dependencies(${target} ${target}_build_info)
    target_include_directories(${target} PRIVATE ${BSP_VERSION_ROOT}/common ${gen_dir})
endfunction()
