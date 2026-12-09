/*
 * Checklist 24: Wi-Fi SDIO 4-bit init (RT798 uSDHC <-> Wi-Fi/BT module)
 *
 * MIMXRT700-EVK + u-blox EVK-MAYA-W2 (NXP IW612) in the M.2 slot, uSDHC1 (as SDK wifi examples):
 *     USDHC1 CLK/CMD/D0-D3 = P7_17..P7_22, M2_PWREN = P7_23, WL_RST = P3_7
 *     EVK settings: external power on J45, J2 1-2, SW4 on
 * No Wi-Fi firmware is needed for this test (only SDIO function 0 / CCCR / CIS):
 *   1. M.2 power on + WL_RST release, uSDHC1 host init, SDIO card init: CMD5 (OCR), CMD3, CMD7,
 *      CCCR capability, common CIS, switch to 4-bit bus, highest timing up to DDR50 (1.8 V).
 *   2. CCCR bus interface register must read 4-bit, manufacturer ID must be NXP (0x0471, IW61x) or Marvell (0x02DF).
 *   3. Data lines: 64 bytes of the common CIS are read with CMD53 (4-bit data transfer, 4-byte
 *      transfers) and must equal the same bytes read one by one with CMD52 (command line only).
 * The card and host are de-initialized and the module powered off at the end, so it can be re-run.
 */

#include <stdbool.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_reset.h"
#include "fsl_iopctl.h"
#include "fsl_gpio.h"
#include "fsl_sdio.h"
#include "sdmmc_config.h"
#include "board.h"
#include "test_shell.h"

#define M2_PWREN_GPIO   GPIO7
#define M2_PWREN_PORT   (7U)
#define M2_PWREN_PIN    (23U)
#define WL_RST_GPIO     GPIO3
#define WL_RST_PORT     (3U)
#define WL_RST_PIN      (7U)
#define USDHC_PORT      (7U)
#define USDHC_PIN_FIRST (17U) /* CLK, CMD, D0, D1, D2, D3 = P7_17..P7_22 */
#define USDHC_PIN_LAST  (22U)
#define USDHC_PIN_CONFIG \
    (IOPCTL_FUNC1 | IOPCTL_PUPD_EN | IOPCTL_PULLUP_EN | IOPCTL_INBUF_EN | IOPCTL_DRIVE_33OHM)
#define GPIO_OUT_CONFIG (IOPCTL_FUNC0 | IOPCTL_PULLDOWN_EN | IOPCTL_DRIVE_100OHM)

#define SDIO_VENDOR_MARVELL (0x02DFU) /* Marvell / NXP 88W8xxx */
#define SDIO_VENDOR_NXP     (0x0471U) /* NXP (Philips code), IW61x */
#define CIS_CHECK_BYTES (64U)
#define CMD53_CHUNK     (4U) /* see cmd53_read_fn0() */

/* sdmmc_config.c (board, SDIO_ENABLED) */
extern uint32_t BOARD_USDHC1ClockConfiguration(void);
extern void BOARD_SDCardIoVoltageControl(sdmmc_operation_voltage_t voltage);

AT_NONCACHEABLE_SECTION_ALIGN(static uint32_t s_dma_desc[BOARD_SDMMC_HOST_DMA_DESCRIPTOR_BUFFER_SIZE],
                              SDMMCHOST_DMA_DESCRIPTOR_BUFFER_ALIGN_SIZE);
AT_NONCACHEABLE_SECTION_ALIGN(static uint8_t s_cis53[CIS_CHECK_BYTES], 64U);

static sdio_card_t s_card;
static sdmmchost_t s_host;
static sd_detect_card_t s_cd;
static sd_io_voltage_t s_io_voltage = {
    .type = BOARD_SDMMC_SD_IO_VOLTAGE_CONTROL_TYPE,
    .func = BOARD_SDCardIoVoltageControl,
};

static const char *const s_timing_names[] = {"SDR12 (default)", "SDR25 (high speed)", "SDR50", "SDR104", "DDR50"};

static void wifi_pins_init(void)
{
    const gpio_pin_config_t out_low = {kGPIO_DigitalOutput, 0U};

    RESET_ClearPeripheralReset(kIOPCTL0_RST_SHIFT_RSTn);
    RESET_ClearPeripheralReset(kIOPCTL2_RST_SHIFT_RSTn);
    RESET_ClearPeripheralReset(kGPIO3_RST_SHIFT_RSTn);
    RESET_ClearPeripheralReset(kGPIO7_RST_SHIFT_RSTn);
    CLOCK_EnableClock(kCLOCK_Gpio3);
    CLOCK_EnableClock(kCLOCK_Gpio7);

    /* Module off and in reset until the host is ready */
    GPIO_PinInit(WL_RST_GPIO, WL_RST_PIN, &out_low);
    GPIO_PinInit(M2_PWREN_GPIO, M2_PWREN_PIN, &out_low);
    IOPCTL_PinMuxSet(WL_RST_PORT, WL_RST_PIN, GPIO_OUT_CONFIG);
    IOPCTL_PinMuxSet(M2_PWREN_PORT, M2_PWREN_PIN, GPIO_OUT_CONFIG);

    for (uint32_t pin = USDHC_PIN_FIRST; pin <= USDHC_PIN_LAST; pin++)
    {
        IOPCTL_PinMuxSet(USDHC_PORT, pin, USDHC_PIN_CONFIG);
    }
}

static void wifi_module_power(bool on)
{
    if (on)
    {
        GPIO_PinWrite(M2_PWREN_GPIO, M2_PWREN_PIN, 1U);
        vTaskDelay(pdMS_TO_TICKS(100));
        GPIO_PinWrite(WL_RST_GPIO, WL_RST_PIN, 1U);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    else
    {
        GPIO_PinWrite(WL_RST_GPIO, WL_RST_PIN, 0U);
        GPIO_PinWrite(M2_PWREN_GPIO, M2_PWREN_PIN, 0U);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/* Same card/host setup as SDK wifi_bt_config.c + wifi driver sdio_card_init() */
static void wifi_sdio_config(void)
{
    (void)memset(&s_card, 0, sizeof(s_card));
    (void)memset(&s_cd, 0, sizeof(s_cd));

    s_host.dmaDesBuffer                    = s_dma_desc;
    s_host.dmaDesBufferWordsNum            = BOARD_SDMMC_HOST_DMA_DESCRIPTOR_BUFFER_SIZE;
    s_card.host                            = &s_host;
    s_card.host->hostController.base       = BOARD_SDMMC_SDIO_HOST_BASEADDR;
    s_card.host->hostController.sourceClock_Hz = BOARD_USDHC1ClockConfiguration();
    s_card.host->tuningType                = BOARD_SDMMC_SD_TUNING_TYPE;
    s_card.usrParam.cd                     = &s_cd;
    s_card.usrParam.pwr                    = NULL;
    s_card.usrParam.ioVoltage              = &s_io_voltage;
    s_card.currentTiming                   = kSD_TimingDDR50Mode; /* max timing, as IW612 module configs */

    NVIC_SetPriority(BOARD_SDMMC_SDIO_HOST_IRQ, BOARD_SDMMC_SDIO_HOST_IRQ_PRIORITY);
}

/*
 * Byte-mode CMD53 read of function 0 (incrementing address) through the host driver directly.
 * IW612 reports a function 0 max block size of 1, so the SDK SDIO_IO_Read_Extended() limits fn0 CMD53
 * to 1 byte, which the uSDHC ADMA rejects (length must be a multiple of 4). The card accepts 4-byte
 * fn0 CMD53 reads, so the data lines are checked with 4-byte transfers.
 */
static status_t cmd53_read_fn0(uint32_t addr, uint8_t *buf, uint32_t count)
{
    sdmmchost_cmd_t cmd       = {0U};
    sdmmchost_data_t data     = {0U};
    sdmmchost_transfer_t xfer = {.data = &data, .command = &cmd};

    cmd.index        = (uint32_t)kSDIO_RWIOExtended;
    cmd.argument     = ((addr & SDIO_CMD_ARGUMENT_REG_ADDR_MASK) << SDIO_CMD_ARGUMENT_REG_ADDR_POS) |
                   (count & SDIO_EXTEND_CMD_COUNT_MASK) | (1UL << SDIO_EXTEND_CMD_ARGUMENT_OP_CODE_POS);
    cmd.responseType = kCARD_ResponseTypeR5;
    cmd.responseErrorFlags = (uint32_t)kSDIO_StatusCmdCRCError | (uint32_t)kSDIO_StatusIllegalCmd |
                             (uint32_t)kSDIO_StatusError | (uint32_t)kSDIO_StatusFunctionNumError |
                             (uint32_t)kSDIO_StatusOutofRange;
    data.blockSize   = count;
    data.blockCount  = 1U;
    data.rxData      = (uint32_t *)(uint32_t)buf;
    return SDMMCHOST_TransferFunction(s_card.host, &xfer);
}

static bool wifi_sdio_cis_check(void)
{
    uint32_t mismatches = 0;
    uint8_t b           = 0;
    status_t st;

    (void)memset(s_cis53, 0, sizeof(s_cis53));
    for (uint32_t off = 0; off < CIS_CHECK_BYTES; off += CMD53_CHUNK)
    {
        st = cmd53_read_fn0(s_card.commonCISPointer + off, &s_cis53[off], CMD53_CHUNK);
        if (st != kStatus_Success)
        {
            PRINTF("CMD53 CIS read  : FAIL at +%u (status %d)\r\n", off, (int)st);
            return false;
        }
    }
    for (uint32_t i = 0; i < CIS_CHECK_BYTES; i++)
    {
        if ((SDIO_IO_Read_Direct(&s_card, kSDIO_FunctionNum0, s_card.commonCISPointer + i, &b) != kStatus_Success) ||
            (b != s_cis53[i]))
        {
            mismatches++;
        }
    }
    PRINTF("CMD53 vs CMD52  : %u B of common CIS @0x%x (%u x %u B CMD53), %u differ %s\r\n", CIS_CHECK_BYTES,
           s_card.commonCISPointer, CIS_CHECK_BYTES / CMD53_CHUNK, CMD53_CHUNK, mismatches,
           (mismatches == 0U) ? "OK" : "FAIL");
    PRINTF("  CIS           : %x %x %x %x %x %x %x %x ...\r\n", s_cis53[0], s_cis53[1], s_cis53[2],
           s_cis53[3], s_cis53[4], s_cis53[5], s_cis53[6], s_cis53[7]);
    return mismatches == 0U;
}

/* After a failed card init: line levels and a raw CMD0 + CMD5 to tell "no answer" from other errors */
static void wifi_sdio_diagnose(void)
{
    uint32_t pres = BOARD_SDMMC_SDIO_HOST_BASEADDR->PRES_STATE;
    sdmmchost_cmd_t cmd;
    sdmmchost_transfer_t xfer = {.data = NULL, .command = &cmd};
    status_t st;

    PRINTF("  line levels   : CMD %u, DAT[3:0] 0x%x (idle should be CMD 1, DAT 0xf with pull-ups)\r\n",
           (pres & USDHC_PRES_STATE_CLSL_MASK) ? 1U : 0U, (pres >> USDHC_PRES_STATE_DLSL_SHIFT) & 0x0FU);

    (void)memset(&cmd, 0, sizeof(cmd));
    cmd.index        = 0U; /* GO_IDLE */
    cmd.responseType = kCARD_ResponseTypeNone;
    (void)SDMMCHOST_TransferFunction(s_card.host, &xfer);

    (void)memset(&cmd, 0, sizeof(cmd));
    cmd.index        = 5U; /* IO_SEND_OP_COND, arg 0 = query OCR */
    cmd.responseType = kCARD_ResponseTypeR4;
    st               = SDMMCHOST_TransferFunction(s_card.host, &xfer);
    PRINTF("  raw CMD5      : status %d, response 0x%x%s\r\n", (int)st, cmd.response[0],
           (st == kStatus_Success) ? "" : " (no response: module not powered / not in slot / wrong VIO)");
}

test_result_t test_wifi_sdio(void)
{
    uint8_t bus_if = 0;
    status_t st;
    bool ok = true, vendor_ok;
    TickType_t t0;

    if (test_wifi_basic_active())
    {
        PRINTF("uSDHC1          : in use by the Wi-Fi driver (test 25 ran), reset the board to run 24\r\n");
        return TEST_FAIL;
    }

    BOARD_InitAHBSC(); /* bus masters (uSDHC ADMA) access to RAM, as SDK wifi examples */
    wifi_pins_init();
    wifi_sdio_config();
    PRINTF("uSDHC1          : source clock %u Hz, M.2 slot (EVK-MAYA-W2 / IW612)\r\n",
           s_card.host->hostController.sourceClock_Hz);

    st = SDIO_HostInit(&s_card);
    if (st != kStatus_Success)
    {
        PRINTF("Host init       : FAIL (status %d)\r\n", (int)st);
        return TEST_FAIL;
    }

    /* 1.8 V signalling (EVK uSDHC1 I/O is 1.8 V), as the wifi driver with SDMMCHOST_OPERATION_VOLTAGE_1V8 */
    s_io_voltage.func(kSDMMC_OperationVoltage180V);
    s_card.operationVoltage = kSDMMC_OperationVoltage180V;

    wifi_module_power(true);
    t0 = xTaskGetTickCount();
    st = SDIO_CardInit(&s_card);
    if (st != kStatus_Success)
    {
        PRINTF("Card init       : FAIL (status %d)%s\r\n", (int)st,
               (st == kStatus_SDMMC_SwitchVoltageFail) ? " - bus voltage probe (CMD0/CMD5) failed" : "");
        wifi_sdio_diagnose();
        SDIO_HostDeinit(&s_card);
        wifi_module_power(false);
        return TEST_FAIL;
    }
    PRINTF("Card init       : OK in %u ms, OCR 0x%x, %u I/O function(s), SDIO ver %u, CCCR ver %u\r\n",
           (uint32_t)(xTaskGetTickCount() - t0) * portTICK_PERIOD_MS, s_card.ocr, s_card.ioTotalNumber,
           s_card.sdioVersion, s_card.cccrVersioin);

    vendor_ok = (s_card.commonCIS.mID == SDIO_VENDOR_NXP) || (s_card.commonCIS.mID == SDIO_VENDOR_MARVELL);
    PRINTF("Manufacturer    : 0x%x, card ID 0x%x %s\r\n", s_card.commonCIS.mID, s_card.commonCIS.mInfo,
           vendor_ok ? "(NXP) OK" : "FAIL (expected NXP 0x471 or 0x2df)");
    ok = ok && vendor_ok;

    st = SDIO_IO_Read_Direct(&s_card, kSDIO_FunctionNum0, kSDIO_RegBusInterface, &bus_if);
    PRINTF("Bus width       : CCCR 0x07 = 0x%x -> %s\r\n", bus_if,
           ((st == kStatus_Success) && ((bus_if & 0x03U) == kSDIO_DataBus4Bit)) ? "4-bit OK" : "not 4-bit FAIL");
    ok = ok && (st == kStatus_Success) && ((bus_if & 0x03U) == kSDIO_DataBus4Bit);

    PRINTF("Timing / clock  : %s, %u Hz\r\n",
           (s_card.currentTiming < (sizeof(s_timing_names) / sizeof(s_timing_names[0]))) ?
               s_timing_names[s_card.currentTiming] :
               "?",
           s_card.busClock_Hz);

    ok = wifi_sdio_cis_check() && ok;

    SDIO_Deinit(&s_card);
    wifi_module_power(false);
    return ok ? TEST_PASS : TEST_FAIL;
}
