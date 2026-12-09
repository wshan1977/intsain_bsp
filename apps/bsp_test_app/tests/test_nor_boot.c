/*
 * Checklist 6: External NOR Boot (Octal NOR -> XSPI0 -> RT798)
 *
 *   1. Boot source left by the boot ROM (SYSCON0->ELS_BOOT_STATE0): the image must have been
 *      booted from XSPI NOR instance 0. The boot pin state is printed.
 *   2. NOR boot structures: FlexSPI/XSPI configuration block tag "FCFB" at 0x28000000 and the
 *      image header at 0x28004000 (length, load address = this image's vector table 0x80000).
 *   3. The code running in RAM (vector table .. end of text/rodata) must be byte-identical to the
 *      image stored in the NOR flash, i.e. this firmware really came from the external NOR.
 * The boot source is also printed in the boot banner (test_nor_boot_print_source()).
 */

#include <stdbool.h>

#include "fsl_debug_console.h"
#include "fsl_device_registers.h"
#include "test_shell.h"

#define NOR_BASE          (0x28000000U)
#define NOR_FCB_TAG       (0x42464346U) /* "FCFB" */
#define NOR_IMAGE_OFFSET  (0x4000U)     /* .flash_config is 16 KB, the image follows */
#define IMG_LENGTH_OFFSET (0x20U)       /* boot image header fields in the vector table */
#define IMG_LOAD_OFFSET   (0x34U)

/* core0 RAM linker script */
extern uint32_t __VECTOR_TABLE[];
extern uint32_t __etext[];

static const char *const s_boot_src_names[] = {
    "XSPI0 NOR", "XSPI1 NOR", "eMMC0", "eMMC1", "recovery SPI flash", "serial (ISP)", "XSPI0 NAND", "XSPI1 NAND",
};

static const char *const s_boot_pin_names[] = {"eMMC/uSDHC0", "XSPI0", "ISP auto", "XSPI1", "not working"};

static uint32_t boot_src(void)
{
    return (SYSCON0->ELS_BOOT_STATE0 & SYSCON0_ELS_BOOT_STATE0_BOOT_SRC_MASK) >> SYSCON0_ELS_BOOT_STATE0_BOOT_SRC_SHIFT;
}

static const char *boot_pin_name(void)
{
    uint32_t pin = (SYSCON0->ELS_BOOT_STATE0 & SYSCON0_ELS_BOOT_STATE0_BOOT_PIN_STATE_MASK) >>
                   SYSCON0_ELS_BOOT_STATE0_BOOT_PIN_STATE_SHIFT;

    return (pin < (sizeof(s_boot_pin_names) / sizeof(s_boot_pin_names[0]))) ? s_boot_pin_names[pin] : "?";
}

void test_nor_boot_print_source(void)
{
    PRINTF("boot source     : %s (boot pins: %s)\r\n", s_boot_src_names[boot_src()], boot_pin_name());
}

test_result_t test_nor_boot(void)
{
    const volatile uint32_t *flash = (const volatile uint32_t *)NOR_BASE;
    const volatile uint32_t *image = (const volatile uint32_t *)(NOR_BASE + NOR_IMAGE_OFFSET);
    const uint32_t *ram            = __VECTOR_TABLE;
    uint32_t words                 = (uint32_t)(__etext - __VECTOR_TABLE);
    uint32_t img_len, img_load, mismatches = 0, first_bad = 0;
    bool ok = true;

    /* 1. boot ROM result */
    PRINTF("ELS_BOOT_STATE0 : 0x%x\r\n", SYSCON0->ELS_BOOT_STATE0);
    PRINTF("Boot source     : %s %s\r\n", s_boot_src_names[boot_src()], (boot_src() == 0U) ? "OK" : "FAIL");
    PRINTF("Boot pins       : %s\r\n", boot_pin_name());
    ok = ok && (boot_src() == 0U);

    /* 2. NOR boot structures */
    PRINTF("FCB @0x%x : tag 0x%x %s\r\n", NOR_BASE, flash[0], (flash[0] == NOR_FCB_TAG) ? "\"FCFB\" OK" : "FAIL");
    ok       = ok && (flash[0] == NOR_FCB_TAG);
    img_len  = image[IMG_LENGTH_OFFSET / 4U];
    img_load = image[IMG_LOAD_OFFSET / 4U];
    PRINTF("Image @0x%x : length %u B, load address 0x%x %s\r\n", NOR_BASE + NOR_IMAGE_OFFSET, img_len, img_load,
           (img_load == (uint32_t)__VECTOR_TABLE) ? "OK" : "FAIL");
    ok = ok && (img_load == (uint32_t)__VECTOR_TABLE);

    /* 3. running code == NOR image */
    for (uint32_t i = 0; i < words; i++)
    {
        if (ram[i] != image[i])
        {
            if (mismatches == 0U)
            {
                first_bad = i * 4U;
            }
            mismatches++;
        }
    }
    PRINTF("RAM code vs NOR : 0x%x..0x%x (%u B), %u words differ %s\r\n", (uint32_t)__VECTOR_TABLE,
           (uint32_t)__etext - 1U, words * 4U, mismatches, (mismatches == 0U) ? "OK" : "FAIL");
    if (mismatches != 0U)
    {
        PRINTF("  first at +0x%x: RAM 0x%x, NOR 0x%x\r\n", first_bad, ram[first_bad / 4U], image[first_bad / 4U]);
    }
    ok = ok && (mismatches == 0U);

    return ok ? TEST_PASS : TEST_FAIL;
}
