/*
 * L-100 BSP test shell
 *
 * Reads a line from the debug console and runs the matching test_xxx().
 * Commands: help, all, <test name>, <checklist no>
 */

#include <stdbool.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "test_shell.h"

#define SHELL_LINE_MAX (64U)

typedef struct
{
    uint8_t no;       /* Checklist number */
    const char *name; /* Command / function name */
    test_func_t func; /* NULL: not implemented yet */
    const char *desc;
} test_item_t;

/* L100_BSP_Checklist.xlsx (integrated sheet), items 1~27: RT798 side */
static const test_item_t s_tests[] = {
    {1, "test_boot", test_boot, "RT798 Boot / Clock"},
    {2, "test_debug", NULL, "RT798 SWD / Debug"},
    {3, "test_wdt", test_wdt, "RT798 Watchdog"},
    {4, "test_dualcore", test_dualcore, "RT798 Dual Core"},
    {5, "test_rtos", test_rtos, "RT798 FreeRTOS"},
    {6, "test_nor_boot", test_nor_boot, "External NOR Boot"},
    {7, "test_nor", test_nor, "Octal NOR Flash"},
    {8, "test_psram", test_psram, "PSRAM"},
    {9, "test_lcd", NULL, "RGB LCDIF"},
    {10, "test_dsi", NULL, "MIPI-DSI"},
    {11, "test_backlight", NULL, "LCD Backlight"},
    {12, "test_keypad", NULL, "Door Keypad"},
    {13, "test_door_sw", NULL, "Door Power SW"},
    {14, "test_uart", test_uart, "RT798 UART (motor B/D) [unverified]"},
    {15, "test_spi", NULL, "RT798 SPI (STM32G474)"},
    {16, "test_i2c", test_i2c, "RT798 I2C"},
    {17, "test_gpio", test_gpio, "RT798 GPIO"},
    {18, "test_pwm", test_pwm, "Timer / PWM"},
    {19, "test_rtc", test_rtc, "RTC"},
    {20, "test_buzzer", NULL, "Buzzer"},
    {21, "test_usb", test_usb, "USB"},
    {22, "test_external_io", NULL, "IrDA / Mini-DIN"},
    {23, "test_motor_en", NULL, "Motor Power EN"},
    {24, "test_wifi_sdio", test_wifi_sdio, "Wi-Fi SDIO 4-bit"},
    {25, "test_wifi_basic", test_wifi_basic, "Wi-Fi Firmware / AP"},
    {26, "test_ble_hci", test_ble_hci, "BLE UART / HCI [unverified]"},
    {27, "test_wifi_antcfg", test_wifi_antcfg, "Wi-Fi diversity config [unverified]"},
};

#define TEST_COUNT (sizeof(s_tests) / sizeof(s_tests[0]))

static const char *result_str(test_result_t r)
{
    switch (r)
    {
        case TEST_PASS:
            return "PASS";
        case TEST_FAIL:
            return "FAIL";
        default:
            return "N/A";
    }
}

static test_result_t run_item(const test_item_t *item)
{
    test_result_t r;

    PRINTF("\r\n--- [%u] %s : %s\r\n", item->no, item->name, item->desc);
    r = (item->func != NULL) ? item->func() : TEST_NOT_IMPLEMENTED;
    PRINTF("[%s] %s\r\n", result_str(r), item->name);
    return r;
}

static void print_help(void)
{
    PRINTF("\r\nCommands: help | all | <test name> | <no>\r\n");
    for (uint32_t i = 0; i < TEST_COUNT; i++)
    {
        PRINTF("  %u\t%s\t%s%s\r\n", s_tests[i].no, s_tests[i].name, s_tests[i].desc,
               (s_tests[i].func == NULL) ? " (not implemented)" : "");
    }
}

static bool s_running_all;

bool test_shell_running_all(void)
{
    return s_running_all;
}

static void run_all(void)
{
    uint32_t pass = 0, fail = 0, na = 0;

    s_running_all = true;
    for (uint32_t i = 0; i < TEST_COUNT; i++)
    {
        switch (run_item(&s_tests[i]))
        {
            case TEST_PASS:
                pass++;
                break;
            case TEST_FAIL:
                fail++;
                break;
            default:
                na++;
                break;
        }
    }
    s_running_all = false;
    PRINTF("\r\nSummary: PASS %u, FAIL %u, N/A %u\r\n", pass, fail, na);
}

/* Decimal checklist number ("1".."999"); false if line is not all digits */
static bool parse_number(const char *line, uint32_t *no)
{
    uint32_t v = 0;
    uint32_t n = 0;

    for (; line[n] != '\0'; n++)
    {
        if ((line[n] < '0') || (line[n] > '9') || (n >= 3U))
        {
            return false;
        }
        v = (v * 10U) + (uint32_t)(line[n] - '0');
    }
    *no = v;
    return (n > 0U);
}

static void execute(const char *line)
{
    if (line[0] == '\0')
    {
        return;
    }
    if (strcmp(line, "help") == 0)
    {
        print_help();
        return;
    }
    if (strcmp(line, "all") == 0)
    {
        run_all();
        return;
    }
    uint32_t no;
    bool is_no = parse_number(line, &no);

    for (uint32_t i = 0; i < TEST_COUNT; i++)
    {
        if ((is_no && (s_tests[i].no == no)) || (strcmp(line, s_tests[i].name) == 0))
        {
            (void)run_item(&s_tests[i]);
            return;
        }
    }
    PRINTF("unknown command: %s (type help)\r\n", line);
}

/* Blocking line input with backspace handling; mask: echo '*' (passwords) */
void test_shell_read_line(char *buf, uint32_t size, bool mask)
{
    static int s_prev_ch; /* CR+LF terminals: the LF after a CR arrives at the start of the next call */
    uint32_t len = 0;

    for (;;)
    {
        int ch = GETCHAR();
        int prev = s_prev_ch;

        s_prev_ch = ch;
        if ((ch == '\n') && (prev == '\r'))
        {
            continue;
        }
        if ((ch == '\r') || (ch == '\n'))
        {
            PRINTF("\r\n");
            break;
        }
        if ((ch == '\b') || (ch == 0x7F))
        {
            if (len > 0U)
            {
                len--;
                PRINTF("\b \b");
            }
            continue;
        }
        if ((ch >= 0x20) && (ch < 0x7F) && (len < (size - 1U)))
        {
            buf[len++] = (char)ch;
            PUTCHAR(mask ? '*' : ch);
        }
    }
    buf[len] = '\0';
}

void test_shell_task(void *param)
{
    char line[SHELL_LINE_MAX];

    (void)param;
    print_help();

    for (;;)
    {
        PRINTF("\r\nbsp> ");
        test_shell_read_line(line, sizeof(line), false);
        execute(line);
    }
}
