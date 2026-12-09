/*
 * Checklist 14: RT798 UART (data loopback)
 *
 * STATUS: UNVERIFIED - builds, never run on hardware. Not checked on the EVK by decision;
 * to be adapted (UART instance/pins of the HW design) and verified on the real L-100 board.
 *
 * MIMXRT700-EVK: LPUART4 (LP_FLEXCOMM4), TXD = P0_4, RXD = P0_3, external loopback wire
 * (same as the SDK lpuart hardware_flow_control example):
 *     open JP47 and JP49, connect JP47-1 (RXD) to JP49-1 (TXD)
 * For each baud rate 115200 / 460800 / 921600, 8N1: 256 bytes (all values, different every
 * run) are sent one by one and each byte must come back unchanged, without framing/parity/
 * overrun/noise errors.
 * On the L-100 board this is the UART to the motor controller board (through level shifter).
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_iopctl.h"
#include "fsl_lpuart.h"
#include "board.h"
#include "test_shell.h"

#define UART_BASE          LPUART4
#define UART_FLEXCOMM      (4U)
#define UART_RX_PIN        (3U) /* P0_3 LP_FLEXCOMM4_P0 */
#define UART_TX_PIN        (4U) /* P0_4 LP_FLEXCOMM4_P1 */
#define UART_BYTES         (256U)
#define UART_BYTE_TIMEOUT  (100000U) /* polling loops (~ms at 250 MHz), per byte */
#define UART_ERROR_FLAGS   (kLPUART_RxOverrunFlag | kLPUART_NoiseErrorFlag | kLPUART_FramingErrorFlag | \
                            kLPUART_ParityErrorFlag)

static const uint32_t s_bauds[] = {115200U, 460800U, 921600U};

static void uart_init_pins_clock(void)
{
    IOPCTL_PinMuxSet(0U, UART_RX_PIN, IOPCTL_FUNC1 | IOPCTL_INBUF_EN | IOPCTL_DRIVE_100OHM);
    IOPCTL_PinMuxSet(0U, UART_TX_PIN, IOPCTL_FUNC1 | IOPCTL_DRIVE_100OHM);

    /* FCCLK1 = main PLL PFD3 / 11 (SDK example) */
    CLOCK_AttachClk(kMAIN_PLL_PFD3_to_FCCLK1);
    CLOCK_SetClkDiv(kCLOCK_DivFcclk1Clk, 11U);
    CLOCK_AttachClk(kFCCLK1_to_FLEXCOMM4);
}

/* Send one byte and wait for it on RX; returns false on timeout */
static bool uart_echo_byte(uint8_t tx, uint8_t *rx)
{
    uint32_t n;

    for (n = 0; (LPUART_GetStatusFlags(UART_BASE) & kLPUART_TxDataRegEmptyFlag) == 0U; n++)
    {
        if (n > UART_BYTE_TIMEOUT)
        {
            return false;
        }
    }
    LPUART_WriteByte(UART_BASE, tx);

    for (n = 0; (LPUART_GetStatusFlags(UART_BASE) & kLPUART_RxDataRegFullFlag) == 0U; n++)
    {
        if (n > UART_BYTE_TIMEOUT)
        {
            return false;
        }
    }
    *rx = LPUART_ReadByte(UART_BASE);
    return true;
}

static bool uart_loopback(uint32_t baud, uint32_t clk_hz, uint8_t seed, bool *no_wire)
{
    lpuart_config_t config;
    uint32_t mismatches = 0, received = 0, flags;
    status_t st;
    TickType_t t0;

    LPUART_GetDefaultConfig(&config);
    config.baudRate_Bps = baud;
    config.enableTx     = true;
    config.enableRx     = true;
    st                  = LPUART_Init(UART_BASE, &config, clk_hz);
    if (st != kStatus_Success)
    {
        PRINTF("  %u bps : init failed (status %d)\r\n", baud, (int)st);
        return false;
    }
    (void)LPUART_ClearStatusFlags(UART_BASE, UART_ERROR_FLAGS);

    t0 = xTaskGetTickCount();
    for (uint32_t i = 0; i < UART_BYTES; i++)
    {
        uint8_t tx = (uint8_t)(i ^ seed), rx = 0;

        if (!uart_echo_byte(tx, &rx))
        {
            break;
        }
        received++;
        mismatches += (rx != tx) ? 1U : 0U;
    }
    flags = LPUART_GetStatusFlags(UART_BASE) & UART_ERROR_FLAGS;
    LPUART_Deinit(UART_BASE);

    *no_wire = (received == 0U);
    PRINTF("  %u bps%s: %u/%u bytes back, %u mismatches, errors 0x%x, %u ms %s\r\n", baud,
           (baud < 1000000U) ? ((baud < 200000U) ? "  " : " ") : "", received, UART_BYTES, mismatches, flags,
           (uint32_t)(xTaskGetTickCount() - t0) * portTICK_PERIOD_MS,
           ((received == UART_BYTES) && (mismatches == 0U) && (flags == 0U)) ? "OK" : "FAIL");
    return (received == UART_BYTES) && (mismatches == 0U) && (flags == 0U);
}

test_result_t test_uart(void)
{
    uint32_t clk_hz;
    uint8_t seed = (uint8_t)xTaskGetTickCount();
    bool ok = true, no_wire = false;

    uart_init_pins_clock();
    clk_hz = CLOCK_GetLPFlexCommClkFreq(UART_FLEXCOMM);
    PRINTF("LPUART4         : clock %u Hz, TX P0_4 -> RX P0_3 loopback (JP49-1 -> JP47-1), 8N1\r\n", clk_hz);

    for (uint32_t i = 0; i < (sizeof(s_bauds) / sizeof(s_bauds[0])); i++)
    {
        ok = uart_loopback(s_bauds[i], clk_hz, seed, &no_wire) && ok;
        if (no_wire)
        {
            PRINTF(">>> nothing received: open JP47/JP49 and connect JP47-1 (RXD) to JP49-1 (TXD)\r\n");
            break;
        }
    }
    return ok ? TEST_PASS : TEST_FAIL;
}
