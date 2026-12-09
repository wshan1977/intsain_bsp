/*
 * L-100 BSP test shell
 *
 * Each command maps 1:1 to a test_xxx() item of L100_BSP_Checklist.xlsx.
 */

#ifndef TEST_SHELL_H_
#define TEST_SHELL_H_

typedef enum
{
    TEST_PASS = 0,
    TEST_FAIL,
    TEST_NOT_IMPLEMENTED,
} test_result_t;

typedef test_result_t (*test_func_t)(void);

#include <stdbool.h>

void test_shell_task(void *param);

/* true while "all" runs: tests skip steps that reset the board */
bool test_shell_running_all(void);

/* Blocking console line input for tests (operator input); mask: echo '*' */
#include <stdint.h>
void test_shell_read_line(char *buf, uint32_t size, bool mask);

/* Test items (tests/test_xxx.c) */
test_result_t test_boot(void);
test_result_t test_wdt(void);
test_result_t test_dualcore(void);
test_result_t test_nor_boot(void);
test_result_t test_nor(void);
test_result_t test_psram(void);
test_result_t test_rtos(void);
test_result_t test_uart(void);
test_result_t test_i2c(void);
test_result_t test_gpio(void);
test_result_t test_pwm(void);
test_result_t test_rtc(void);
test_result_t test_usb(void);
test_result_t test_wifi_sdio(void);
test_result_t test_wifi_basic(void);

/* true once test_wifi_basic started the Wi-Fi driver (it then owns uSDHC1 until reset) */
bool test_wifi_basic_active(void);

/* Start the Wi-Fi driver and download the Wi-Fi/BT combo firmware once (test_wifi_basic.c) */
bool test_wifi_start(void);
test_result_t test_ble_hci(void);
test_result_t test_wifi_antcfg(void);

/* Called once at boot: prints reset cause and the result of a watchdog reset started by test_wdt */
void test_wdt_check_reset(void);

/* Called once at boot: prints the boot source reported by the boot ROM (checklist 6) */
void test_nor_boot_print_source(void);

#endif /* TEST_SHELL_H_ */
