/*
 * Checklist 26: BLE / Bluetooth HCI over UART (HCI Reset -> Command Complete)
 *
 * STATUS: UNVERIFIED - builds, never run on hardware. Not checked on the EVK by decision (EVK M.2 UART
 * routing unknown); to be adapted (UART instance/pins, BT reset of the HW design) and verified on the
 * real L-100 board.
 *
 * MIMXRT700-EVK + u-blox EVK-MAYA-W2 (MAYA-W276, NXP IW612) in the M.2 slot, SDIO-UART mode:
 *   - The Wi-Fi/BT combo firmware (sduart_nw61x) is downloaded over SDIO by the Wi-Fi driver
 *     (test_wifi_start(), shared with test 25). It also starts the Bluetooth controller, which then
 *     talks HCI H4 on its UART at 115200 bps, 8N1, RTS/CTS flow control.
 *   - Host side: LPUART3 (LP_FLEXCOMM3, SDK board.h BOARD_BT_UART) on the M.2 UART lines:
 *       PIO1_18 FC3_P0 RXD, PIO1_17 FC3_P1 TXD, PIO1_16 FC3_P2 RTS, PIO1_19 FC3_P3 CTS
 *     (FC3 pin roles as the FRDM-IMXRT700 BT UART; EVK routing to the M.2 socket not checked against
 *     the EVK schematic yet).
 *   - EVK-MAYA-W2 jumpers for "UART on M.2 connector J2": J6 5-6 or open, J4 15-16, 17-18, 19-20,
 *     21-22 bridged (EVK-MAYA-W2 user guide, Bluetooth host interface).
 * Test: HCI_Reset (0x0C03) must answer Command Complete with status 0. Then HCI_Read_Local_Version
 * (0x1001) and HCI_Read_BD_ADDR (0x1009) are read and printed.
 */

#include <stdbool.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_reset.h"
#include "fsl_iopctl.h"
#include "fsl_lpuart.h"
#include "board.h"
#include "test_shell.h"

#define HCI_UART          LPUART3
#define HCI_FLEXCOMM      (3U)
#define HCI_BAUD          (115200U) /* controller default after firmware download */
#define HCI_PORT          (1U)
#define HCI_PIN_RTS       (16U) /* FC3_P2 */
#define HCI_PIN_TXD       (17U) /* FC3_P1 */
#define HCI_PIN_RXD       (18U) /* FC3_P0 */
#define HCI_PIN_CTS       (19U) /* FC3_P3 */
#define HCI_TIMEOUT_MS    (1000U)
#define HCI_ERROR_FLAGS   (kLPUART_RxOverrunFlag | kLPUART_NoiseErrorFlag | kLPUART_FramingErrorFlag | \
                         kLPUART_ParityErrorFlag)

#define H4_CMD            (0x01U)
#define H4_EVT            (0x04U)
#define HCI_EVT_CMD_COMPLETE (0x0EU)
#define HCI_EVT_CMD_STATUS   (0x0FU)
#define HCI_OP_RESET          (0x0C03U)
#define HCI_OP_READ_LOCAL_VER (0x1001U)
#define HCI_OP_READ_BD_ADDR   (0x1009U)

static void hci_uart_init_pins_clock(void)
{
    RESET_ClearPeripheralReset(kIOPCTL0_RST_SHIFT_RSTn);
    IOPCTL_PinMuxSet(HCI_PORT, HCI_PIN_RXD, IOPCTL_FUNC1 | IOPCTL_PUPD_EN | IOPCTL_PULLDOWN_EN | IOPCTL_INBUF_EN |
                                                IOPCTL_DRIVE_100OHM);
    IOPCTL_PinMuxSet(HCI_PORT, HCI_PIN_TXD, IOPCTL_FUNC1 | IOPCTL_PUPD_EN | IOPCTL_PULLUP_EN | IOPCTL_DRIVE_100OHM);
    IOPCTL_PinMuxSet(HCI_PORT, HCI_PIN_RTS, IOPCTL_FUNC1 | IOPCTL_PUPD_EN | IOPCTL_PULLUP_EN | IOPCTL_DRIVE_100OHM);
    IOPCTL_PinMuxSet(HCI_PORT, HCI_PIN_CTS, IOPCTL_FUNC1 | IOPCTL_PUPD_EN | IOPCTL_PULLDOWN_EN | IOPCTL_INBUF_EN |
                                                IOPCTL_DRIVE_100OHM);

    /* FCCLK2 = OSC 24 MHz (FCCLK0: I2C test, FCCLK1: UART test) */
    CLOCK_AttachClk(kOSC_CLK_to_FCCLK2);
    CLOCK_SetClkDiv(kCLOCK_DivFcclk2Clk, 1U);
    CLOCK_AttachClk(kFCCLK2_to_FLEXCOMM3);
}

static bool hci_uart_open(void)
{
    lpuart_config_t config;
    status_t st;

    LPUART_GetDefaultConfig(&config);
    config.baudRate_Bps = HCI_BAUD;
    config.enableTx     = true;
    config.enableRx     = true;
    config.enableRxRTS  = true;
    config.enableTxCTS  = true;
    st                  = LPUART_Init(HCI_UART, &config, CLOCK_GetLPFlexCommClkFreq(HCI_FLEXCOMM));
    if (st != kStatus_Success)
    {
        PRINTF("LPUART3 init    : FAIL (status %d)\r\n", (int)st);
        return false;
    }
    /* Drop anything the controller sent before (e.g. vendor events after firmware start) */
    while ((LPUART_GetStatusFlags(HCI_UART) & kLPUART_RxDataRegFullFlag) != 0U)
    {
        (void)LPUART_ReadByte(HCI_UART);
    }
    (void)LPUART_ClearStatusFlags(HCI_UART, HCI_ERROR_FLAGS);
    return true;
}

static bool hci_write(const uint8_t *data, uint32_t len)
{
    TickType_t t0 = xTaskGetTickCount();

    for (uint32_t i = 0; i < len; i++)
    {
        while ((LPUART_GetStatusFlags(HCI_UART) & kLPUART_TxDataRegEmptyFlag) == 0U)
        {
            if ((xTaskGetTickCount() - t0) > pdMS_TO_TICKS(HCI_TIMEOUT_MS))
            {
                return false;
            }
        }
        LPUART_WriteByte(HCI_UART, data[i]);
    }
    /* wait until the last byte left the shifter (blocked if the controller holds CTS) */
    while ((LPUART_GetStatusFlags(HCI_UART) & kLPUART_TransmissionCompleteFlag) == 0U)
    {
        if ((xTaskGetTickCount() - t0) > pdMS_TO_TICKS(HCI_TIMEOUT_MS))
        {
            return false;
        }
    }
    return true;
}

static bool hci_read_byte(uint8_t *b, TickType_t deadline)
{
    while ((LPUART_GetStatusFlags(HCI_UART) & kLPUART_RxDataRegFullFlag) == 0U)
    {
        if ((int32_t)(xTaskGetTickCount() - deadline) >= 0)
        {
            return false;
        }
    }
    *b = LPUART_ReadByte(HCI_UART);
    return true;
}

/*
 * Send an HCI command without parameters and wait for its Command Complete event.
 * ret: return parameters after the opcode (ret[0] = status); returns the number of return bytes or -1.
 */
static int hci_command(uint16_t opcode, uint8_t *ret, uint32_t ret_size)
{
    const uint8_t cmd[4] = {H4_CMD, (uint8_t)(opcode & 0xFFU), (uint8_t)(opcode >> 8), 0U};
    TickType_t deadline;
    uint8_t type, evt, len, buf[255];

    if (!hci_write(cmd, sizeof(cmd)))
    {
        PRINTF("  TX            : timeout (CTS never asserted by the controller?)\r\n");
        return -1;
    }

    deadline = xTaskGetTickCount() + pdMS_TO_TICKS(HCI_TIMEOUT_MS);
    for (;;)
    {
        if (!hci_read_byte(&type, deadline))
        {
            return -1;
        }
        if (type != H4_EVT)
        {
            continue; /* resync on the next event indicator */
        }
        if (!hci_read_byte(&evt, deadline) || !hci_read_byte(&len, deadline))
        {
            return -1;
        }
        for (uint32_t i = 0; i < len; i++)
        {
            if (!hci_read_byte(&buf[i], deadline))
            {
                return -1;
            }
        }
        /* Command Complete: num_cmd_pkts, opcode (2), return parameters */
        if ((evt == HCI_EVT_CMD_COMPLETE) && (len >= 3U) && ((buf[1] | (buf[2] << 8)) == opcode))
        {
            uint32_t n = (uint32_t)len - 3U;

            n = (n > ret_size) ? ret_size : n;
            (void)memcpy(ret, &buf[3], n);
            return (int)n;
        }
        /* Command Status (error) for this opcode */
        if ((evt == HCI_EVT_CMD_STATUS) && (len >= 4U) && ((buf[2] | (buf[3] << 8)) == opcode))
        {
            ret[0] = buf[0];
            return 1;
        }
        /* other events (vendor specific etc.) are skipped */
    }
}

test_result_t test_ble_hci(void)
{
    uint8_t ret[16];
    int n;
    bool ok;

    if (!test_wifi_start()) /* combo firmware download also starts the BT controller */
    {
        return TEST_FAIL;
    }

    hci_uart_init_pins_clock();
    if (!hci_uart_open())
    {
        return TEST_FAIL;
    }
    PRINTF("HCI UART        : LPUART3 %u bps 8N1 RTS/CTS, RX PIO1_18 TX PIO1_17 RTS PIO1_16 CTS PIO1_19\r\n", HCI_BAUD);

    /* 1. HCI_Reset */
    n  = hci_command(HCI_OP_RESET, ret, sizeof(ret));
    ok = (n >= 1) && (ret[0] == 0U);
    if (n < 0)
    {
        PRINTF("HCI_Reset       : no Command Complete within %u ms FAIL\r\n", HCI_TIMEOUT_MS);
        PRINTF(">>> check EVK-MAYA-W2 jumpers: J6 5-6 or open, J4 15-16 17-18 19-20 21-22 bridged\r\n");
        LPUART_Deinit(HCI_UART);
        return TEST_FAIL;
    }
    PRINTF("HCI_Reset       : Command Complete, status 0x%x %s\r\n", ret[0], ok ? "OK" : "FAIL");

    /* 2. Controller information (printed only) */
    n = hci_command(HCI_OP_READ_LOCAL_VER, ret, sizeof(ret));
    if ((n >= 9) && (ret[0] == 0U))
    {
        PRINTF("Local version   : HCI %u rev 0x%x, LMP %u subver 0x%x, manufacturer 0x%x\r\n", ret[1],
               ret[2] | (ret[3] << 8), ret[4], ret[7] | (ret[8] << 8), ret[5] | (ret[6] << 8));
    }
    else
    {
        PRINTF("Local version   : not read (%d)\r\n", n);
    }
    n = hci_command(HCI_OP_READ_BD_ADDR, ret, sizeof(ret));
    if ((n >= 7) && (ret[0] == 0U))
    {
        PRINTF("BD_ADDR         : %x:%x:%x:%x:%x:%x\r\n", ret[6], ret[5], ret[4], ret[3], ret[2], ret[1]);
    }
    else
    {
        PRINTF("BD_ADDR         : not read (%d)\r\n", n);
    }

    if ((LPUART_GetStatusFlags(HCI_UART) & HCI_ERROR_FLAGS) != 0U)
    {
        PRINTF("UART errors     : 0x%x\r\n", LPUART_GetStatusFlags(HCI_UART) & HCI_ERROR_FLAGS);
    }
    LPUART_Deinit(HCI_UART);
    return ok ? TEST_PASS : TEST_FAIL;
}
