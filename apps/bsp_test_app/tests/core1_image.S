/*
 * cm33_core1 image (apps/bsp_test_app/core1 -> core1_image.bin) embedded into the core0 firmware.
 * The include path to core1_image.bin is set in apps/bsp_test_app/CMakeLists.txt.
 * The core0 linker script keeps .core1_code and defines core1_image_start / core1_image_end.
 */
        .section .core1_code, "a"
        .align 4
        .incbin "core1_image.bin"
