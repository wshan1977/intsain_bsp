/*
 * Checklist 27: Wi-Fi antenna diversity configuration (RT798 -> SDIO -> MAYA-W266/W276)
 *
 * STATUS: UNVERIFIED - runs on the EVK, but the IW612 firmware rejects every RF_ANTENNA SET
 * (HostCmd 0x0020, action SET_BOTH -> result 0x1; GET works: antenna 1). EVK-MAYA-W276 has one internal PCB
 * antenna and no diversity switch. To be verified on the L-100 board (external switch on RF_ANT1, controlled by
 * RF_CNTL3, per MAYA-W2 SIM R04 2.3). If SET is still rejected there, check the command format (Linux shows a
 * third antcfg value, cf. the RW610 evaluate_mode field) and STA association (diversity is STA mode only).
 * On failure antcfg_diagnose() sends the command raw and prints the firmware result codes.
 *
 * Wi-Fi driver started once by test_wifi_start() (shared with tests 25/26). With the NXP Wi-Fi driver
 * API (wlan_set_antcfg / wlan_get_antcfg, firmware command over SDIO):
 *   1. The current antenna configuration is read and printed.
 *   2. Antenna diversity (ant 0xFFFF, SAD evaluate time 6000 ms) is set and read back: the mode and the
 *      evaluate time must match the request.          -> PASS criterion
 *   3. Fixed antenna 1 and antenna 2 are set and read back (printed, information only).
 *   4. The original configuration is restored.
 * On the L-100 board diversity uses an external RF switch with two antennas, controlled by the module
 * RF_CNTL3 pin; on the EVK-MAYA-W2 there is no such switch, so only the configuration path is tested
 * (firmware accepts and reports the mode), not the RF behaviour.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "wlan.h"
#include "test_shell.h"

#define ANT_DIVERSITY     (0xFFFFU)
#define ANT_EVAL_TIME_MS  (6000U) /* SAD evaluate interval (driver default) */

static const char *ant_name(uint32_t ant)
{
    return (ant == ANT_DIVERSITY) ? "diversity" : (ant == 1U) ? "antenna 1" : (ant == 2U) ? "antenna 2" : "?";
}

static bool antcfg_get(uint32_t *ant, uint16_t *eval_time, uint16_t *current)
{
    int rv = wlan_get_antcfg(ant, eval_time, current);

    if (rv != WM_SUCCESS)
    {
        PRINTF("  get           : FAIL (%d)\r\n", rv);
        return false;
    }
    return true;
}

/*
 * Diagnostic: send HostCmd_CMD_802_11_RF_ANTENNA (0x0020) raw and print the firmware result code
 * (the driver only reports a generic failure). Layout: cmd, size, seq, result, action, mode, eval, current.
 */
static void antcfg_raw(uint16_t action, uint16_t ant, uint16_t eval_time)
{
    uint8_t cmd[16] = {0x20U, 0x00U, 16U, 0x00U, 0U, 0U, 0U, 0U};
    uint8_t resp[32] = {0};
    uint32_t resp_len = 0;
    int rv;

    cmd[8]  = (uint8_t)action;
    cmd[9]  = (uint8_t)(action >> 8);
    cmd[10] = (uint8_t)ant;
    cmd[11] = (uint8_t)(ant >> 8);
    cmd[12] = (uint8_t)eval_time;
    cmd[13] = (uint8_t)(eval_time >> 8);

    rv = wlan_send_hostcmd(cmd, sizeof(cmd), resp, sizeof(resp), &resp_len);
    PRINTF("  raw action 0x%x mode 0x%x eval %u : rv %d, len %u, fw result 0x%x, mode 0x%x eval %u cur %u\r\n",
           action, ant, eval_time, rv, resp_len, (uint32_t)resp[6] | ((uint32_t)resp[7] << 8),
           (uint32_t)resp[10] | ((uint32_t)resp[11] << 8), (uint32_t)resp[12] | ((uint32_t)resp[13] << 8),
           (uint32_t)resp[14] | ((uint32_t)resp[15] << 8));
}

static void antcfg_diagnose(void)
{
    PRINTF("Diagnostic (raw RF_ANTENNA commands):\r\n");
    antcfg_raw(0x000CU, 0U, 0U);        /* GET_BOTH (works through the driver) */
    antcfg_raw(0x0003U, 1U, 0U);        /* SET_BOTH antenna 1 (driver format) */
    antcfg_raw(0x0003U, 1U, 6000U);     /* SET_BOTH antenna 1, non-zero evaluate time */
    antcfg_raw(0x0003U, 0xFFFFU, 6000U);/* SET_BOTH diversity */
    antcfg_raw(0x0001U, 1U, 0U);        /* GEN_SET antenna 1 */
    antcfg_raw(0x0001U, 0xFFFFU, 6000U);/* GEN_SET diversity */
    antcfg_raw(0x000CU, 0U, 0U);        /* GET_BOTH again: did anything change? */
}

/* Set a mode and read it back; returns true when the read back mode (and evaluate time) match */
static bool antcfg_set_check(uint32_t ant, uint16_t eval_time)
{
    uint32_t got_ant = 0;
    uint16_t got_time = 0, current = 0;
    bool match;
    int rv;

    rv = wlan_set_antcfg(ant, eval_time);
    if (rv != WM_SUCCESS)
    {
        PRINTF("Set %s : FAIL (wlan_set_antcfg %d)\r\n", ant_name(ant), rv);
        return false;
    }
    if (!antcfg_get(&got_ant, &got_time, &current))
    {
        return false;
    }
    match = (got_ant == ant) && ((ant != ANT_DIVERSITY) || (got_time == eval_time));
    PRINTF("Set %s : read back %s (0x%x)", ant_name(ant), ant_name(got_ant), got_ant);
    if (ant == ANT_DIVERSITY)
    {
        PRINTF(", evaluate %u ms", got_time);
    }
    PRINTF(", current antenna %u %s\r\n", current, match ? "OK" : "MISMATCH");
    return match;
}

test_result_t test_wifi_antcfg(void)
{
    uint32_t orig_ant = 0;
    uint16_t orig_time = 0, current = 0;
    bool ok;

    if (!test_wifi_start())
    {
        return TEST_FAIL;
    }

    if (!antcfg_get(&orig_ant, &orig_time, &current))
    {
        return TEST_FAIL;
    }
    PRINTF("Current config  : %s (0x%x), evaluate %u ms, current antenna %u\r\n", ant_name(orig_ant), orig_ant,
           orig_time, current);

    /* PASS criterion: requested diversity mode == read back mode */
    ok = antcfg_set_check(ANT_DIVERSITY, ANT_EVAL_TIME_MS);

    /* fixed antennas: information only */
    (void)antcfg_set_check(1U, 0U);
    (void)antcfg_set_check(2U, 0U);

    if (!ok)
    {
        antcfg_diagnose();
    }

    /* restore */
    if (wlan_set_antcfg(orig_ant, (orig_ant == ANT_DIVERSITY) ? orig_time : 0U) == WM_SUCCESS)
    {
        PRINTF("Restore         : %s\r\n", ant_name(orig_ant));
    }
    else
    {
        PRINTF("Restore         : FAIL\r\n");
    }
    return ok ? TEST_PASS : TEST_FAIL;
}
