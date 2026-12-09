/*
 * Checklist 25: Wi-Fi basic operation (firmware download + AP connection)
 *
 * MIMXRT700-EVK + u-blox EVK-MAYA-W2 (MAYA-W276, NXP IW612) in the M.2 slot (see test_wifi_sdio.c,
 * boards/mimxrt700evk/wifi_bt_config.c). NXP Wi-Fi driver + lwIP through the EdgeFast WPL API:
 *   1. WPL_Init + WPL_Start: SDIO init, Wi-Fi/BT combo firmware download (sduart_nw61x.bin.se,
 *      ~1.1 MB, read in place from NOR 0x28200000; it also starts Bluetooth on the HCI UART, see
 *      test_ble_hci.c), firmware ready, driver/network stack started. Only on the first run (here or
 *      in test 26); the driver then stays up until reset.
 *   2. Scan: at least one access point must be found (the list is printed by WPL_Scan).
 *   3. Connection: SSID and password are typed on the console (Enter on the SSID prompt reuses the
 *      last ones), the module joins the AP (WPA2/WPA3 or open) and must get an IPv4 address by DHCP.
 *      The network is left again at the end, so the test can be repeated.
 * During "all" the console prompt is skipped: only steps 1 and 2 are checked.
 */

#include <stdbool.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "wpl.h"
#include "test_shell.h"

#define WIFI_LABEL "bsp_test_app"

static bool s_started;
static char s_ssid[WPL_WIFI_SSID_LENGTH + 1];
static char s_password[WPL_WIFI_PASSWORD_LENGTH + 1];
static volatile uint32_t s_link_lost;

bool test_wifi_basic_active(void)
{
    return s_started;
}

static void wifi_link_cb(bool link_up)
{
    if (!link_up)
    {
        s_link_lost++;
    }
}

static uint32_t elapsed_ms(TickType_t t0)
{
    return (uint32_t)(xTaskGetTickCount() - t0) * portTICK_PERIOD_MS;
}

/* Start the Wi-Fi driver once (SDIO + firmware download); also used by test_ble_hci (combo firmware) */
bool test_wifi_start(void)
{
    TickType_t t0 = xTaskGetTickCount();
    wpl_ret_t r;

    if (s_started)
    {
        PRINTF("Wi-Fi start     : already running (firmware loaded by an earlier run)\r\n");
        return true;
    }
    PRINTF("Wi-Fi start     : MAYA-W276 (IW612) on uSDHC1, Wi-Fi/BT firmware download ...\r\n");

    r = WPL_Init();
    if (r != WPLRET_SUCCESS)
    {
        PRINTF("WPL_Init        : FAIL (%d) - SDIO / firmware download\r\n", (int)r);
        return false;
    }
    r = WPL_Start(wifi_link_cb);
    if (r != WPLRET_SUCCESS)
    {
        PRINTF("WPL_Start       : FAIL (%d) - firmware not ready\r\n", (int)r);
        return false;
    }
    s_started = true;
    PRINTF("Firmware        : downloaded and running, driver started in %u ms OK\r\n", elapsed_ms(t0));
    return true;
}

/* WPL_Scan prints the AP list and returns it as JSON; count the entries */
static uint32_t wifi_scan(void)
{
    uint32_t count = 0;
    char *json, *p;

    json = WPL_Scan();
    if (json == NULL)
    {
        return 0;
    }
    for (p = json; (p = strstr(p, "\"ssid\"")) != NULL; p++)
    {
        count++;
    }
    vPortFree(json);
    return count;
}

static bool wifi_prompt_credentials(void)
{
    char line[WPL_WIFI_SSID_LENGTH + 1];

    PRINTF(">>> SSID%s%s%s: ", (s_ssid[0] != '\0') ? " (Enter = " : "", s_ssid, (s_ssid[0] != '\0') ? ")" : "");
    test_shell_read_line(line, sizeof(line), false);
    if (line[0] != '\0')
    {
        (void)strcpy(s_ssid, line);
        PRINTF(">>> Password (Enter = open network): ");
        test_shell_read_line(s_password, sizeof(s_password), true);
    }
    return s_ssid[0] != '\0';
}

static bool wifi_connect(void)
{
    char ip[16] = {0};
    TickType_t t0;
    wpl_ret_t r;

    (void)WPL_RemoveNetwork(WIFI_LABEL);
    r = WPL_AddNetwork(s_ssid, s_password, WIFI_LABEL);
    if (r != WPLRET_SUCCESS)
    {
        PRINTF("Add network     : FAIL (%d)%s\r\n", (int)r,
               ((s_password[0] != '\0') && (strlen(s_password) < WPL_WIFI_PASSWORD_MIN_LEN)) ?
                   " - password shorter than 8 characters" :
                   "");
        return false;
    }

    PRINTF("Join            : \"%s\" ...\r\n", s_ssid);
    s_link_lost = 0;
    t0          = xTaskGetTickCount();
    r           = WPL_Join(WIFI_LABEL);
    if (r != WPLRET_SUCCESS)
    {
        PRINTF("Join            : FAIL (%d)%s\r\n", (int)r,
               (r == WPLRET_AUTH_FAILED) ? " - wrong password" :
               (r == WPLRET_NOT_FOUND)   ? " - SSID not found" :
               (r == WPLRET_ADDR_FAILED) ? " - no DHCP address" :
                                           "");
        (void)WPL_RemoveNetwork(WIFI_LABEL);
        return false;
    }
    r = WPL_GetIP(ip, 1);
    PRINTF("Join            : connected in %u ms, IP %s %s\r\n", elapsed_ms(t0), ip,
           ((r == WPLRET_SUCCESS) && (strcmp(ip, "0.0.0.0") != 0)) ? "OK" : "FAIL");

    (void)WPL_Leave();
    (void)WPL_RemoveNetwork(WIFI_LABEL);
    PRINTF("Leave           : disconnected\r\n");
    return (r == WPLRET_SUCCESS) && (strcmp(ip, "0.0.0.0") != 0);
}

test_result_t test_wifi_basic(void)
{
    uint32_t aps;

    if (!test_wifi_start())
    {
        return TEST_FAIL;
    }

    PRINTF("Scan            : ...\r\n");
    aps = wifi_scan();
    PRINTF("Scan            : %u access point(s) %s\r\n", aps, (aps > 0U) ? "OK" : "FAIL");
    if (aps == 0U)
    {
        return TEST_FAIL;
    }

    if (test_shell_running_all())
    {
        PRINTF("Join            : skipped in \"all\" (needs SSID/password input), run 25 alone\r\n");
        return TEST_PASS;
    }
    if (!wifi_prompt_credentials())
    {
        PRINTF("Join            : no SSID given FAIL\r\n");
        return TEST_FAIL;
    }
    return wifi_connect() ? TEST_PASS : TEST_FAIL;
}
