/*
 * Checklist 8: PSRAM (XSPI2, MIMXRT700-EVK: Winbond W958D6NBKX HyperRAM x16, 32 MB, 0x60000000)
 *
 *   1. Init: XSPI2 pins (PIO4_0..20), 500 MHz root clock, HyperBus x16 DDR, CK# and variable
 *      latency set in CR1/CR0 (same as the SDK example). ID0/ID1 registers are printed.
 *   2. Full range, memory mapped (AHB): every 32-bit word of the 32 MB is written with
 *      (address ^ seed), caches cleaned + invalidated, read back -> must match.
 *      Second pass with the inverted pattern, so every data bit is seen as 0 and 1.
 *      Write/read throughput is printed.
 *   3. Byte / halfword access: 1 KB written as bytes and halfwords, read back as words.
 *   4. IP command: 1 KB written and read with XSPI IP commands (not through AHB) -> must match.
 *
 * The seed changes every run, so data left from a previous run cannot pass the test.
 * Based on the SDK example driver_examples/xspi/psram/polling_transfer.
 */

#include <stdbool.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_power.h"
#include "fsl_reset.h"
#include "fsl_cache.h"
#include "fsl_iopctl.h"
#include "fsl_xspi.h"
#include "board.h"
#include "test_shell.h"

#define PSRAM_XSPI       XSPI2
#define PSRAM_BASE       (0x60000000U)
#define PSRAM_SIZE_KB    (0x8000U) /* 32 MB */
#define PSRAM_SIZE       (PSRAM_SIZE_KB * 1024U)
#define PSRAM_SMALL_SIZE (1024U)
#define PSRAM_IP_OFFSET  (0x00100000U) /* 1 MB, 1 KB aligned */
#define PSRAM_MAX_REPORT (3U)

#define HRAM_SEQ_BURST_READ  2
#define HRAM_SEQ_BURST_WRITE 3
#define HRAM_SEQ_REG_READ    4
#define HRAM_SEQ_REG_WRITE   5
#define HRAM_LUT_LENGTH      80
#define HRAM_REG_ID          (0x0U) /* one 32-bit read returns ID0 (low) and ID1 (high) */
#define HRAM_REG_CR0_RD      (1U << 11)
#define HRAM_REG_CR1_RD      ((1U << 11) | (1U << 0))
#define HRAM_REG_CR1_WR      ((1U << 12) | (1U << 0))

static xspi_device_ddr_config_t s_ddr_config = {
    .ddrDataAlignedClk         = kXSPI_DDRDataAlignedWith2xInternalRefClk,
    .enableByteSwapInOctalMode = false,
    .enableDdr                 = true,
};

static xspi_device_config_t s_device_config = {
    .xspiRootClk                                             = 500000000U,
    .enableCknPad                                            = true,
    .deviceInterface                                         = kXSPI_HyperBus,
    .interfaceSettings.hyperBusSettings.x16Mode              = kXSPI_x16ModeEnabledOnlyData,
    .interfaceSettings.hyperBusSettings.enableVariableLatency = true,
    .interfaceSettings.hyperBusSettings.forceBit10To1        = false,
    .interfaceSettings.hyperBusSettings.pageSize             = 1024,
    .CSHoldTime                                              = 2,
    .CSSetupTime                                             = 2,
    .sampleClkConfig.sampleClkSource                         = kXSPI_SampleClkFromExternalDQS,
    .sampleClkConfig.enableDQSLatency                        = false,
    .sampleClkConfig.dllConfig.dllMode                       = kXSPI_AutoUpdateMode,
    .sampleClkConfig.dllConfig.useRefValue                   = true,
    .sampleClkConfig.dllConfig.enableCdl8                    = true,
    .addrMode                                                = kXSPI_Device4ByteAddressable,
    .columnAddrWidth                                         = 3U,
    .enableCASInterleaving                                   = false,
    .deviceSize[0]                                           = PSRAM_SIZE_KB,
    .deviceSize[1]                                           = PSRAM_SIZE_KB,
    .ptrDeviceRegInfo                                        = NULL,
    .ptrDeviceDdrConfig                                      = &s_ddr_config,
};

/* Variable latency LUT (SDK example); ERR052528: read sequences use a data size of 8 */
static uint32_t s_lut[HRAM_LUT_LENGTH] = {
    [5 * HRAM_SEQ_BURST_READ]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0xA0, kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x18),
    [5 * HRAM_SEQ_BURST_READ + 1] = XSPI_LUT_SEQ(kXSPI_Command_CADDR_DDR, kXSPI_8PAD, 0x10, kXSPI_Command_DUMMY_SDR, kXSPI_8PAD, 6),
    [5 * HRAM_SEQ_BURST_READ + 2] = XSPI_LUT_SEQ(kXSPI_Command_READ_DDR, kXSPI_8PAD, 0x08, kXSPI_Command_STOP, kXSPI_1PAD, 0x0),

    [5 * HRAM_SEQ_BURST_WRITE]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0x20, kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x18),
    [5 * HRAM_SEQ_BURST_WRITE + 1] = XSPI_LUT_SEQ(kXSPI_Command_CADDR_DDR, kXSPI_8PAD, 0x10, kXSPI_Command_DUMMY_SDR, kXSPI_8PAD, 6),
    [5 * HRAM_SEQ_BURST_WRITE + 2] = XSPI_LUT_SEQ(kXSPI_Command_WRITE_DDR, kXSPI_8PAD, 0x08, kXSPI_Command_STOP, kXSPI_1PAD, 0x0),

    [5 * HRAM_SEQ_REG_READ]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0xE0, kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x18),
    [5 * HRAM_SEQ_REG_READ + 1] = XSPI_LUT_SEQ(kXSPI_Command_CADDR_DDR, kXSPI_8PAD, 0x10, kXSPI_Command_DUMMY_SDR, kXSPI_8PAD, 0x6),
    [5 * HRAM_SEQ_REG_READ + 2] = XSPI_LUT_SEQ(kXSPI_Command_READ_DDR, kXSPI_8PAD, 0x08, kXSPI_Command_STOP, kXSPI_1PAD, 0x0),

    [5 * HRAM_SEQ_REG_WRITE]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0x60, kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x18),
    [5 * HRAM_SEQ_REG_WRITE + 1] = XSPI_LUT_SEQ(kXSPI_Command_CADDR_DDR, kXSPI_8PAD, 0x10, kXSPI_Command_WRITE_DDR, kXSPI_8PAD, 0x08),
    [5 * HRAM_SEQ_REG_WRITE + 2] = XSPI_LUT_SEQ(kXSPI_Command_STOP, kXSPI_1PAD, 0x0, kXSPI_Command_STOP, kXSPI_1PAD, 0x0),
};

SDK_ALIGN(static uint8_t s_wbuf[PSRAM_SMALL_SIZE], 4);
SDK_ALIGN(static uint8_t s_rbuf[PSRAM_SMALL_SIZE], 4);

/* XSPI2 pins PIO4_0..PIO4_20 (EVK pin_mux of the SDK PSRAM example) */
static void psram_init_pins(void)
{
    const uint32_t base = IOPCTL_FUNC1 | IOPCTL_INBUF_EN | IOPCTL_DRIVE_100OHM;

    RESET_ClearPeripheralReset(kIOPCTL2_RST_SHIFT_RSTn);
    for (uint32_t pin = 0; pin <= 20U; pin++)
    {
        uint32_t config = base;

        /* DQS0 (PIO4_5) and DATA8..15 (PIO4_12..15, 17..20): pull-down enabled */
        if ((pin == 5U) || ((pin >= 12U) && (pin != 16U)))
        {
            config |= IOPCTL_PUPD_EN | IOPCTL_PULLDOWN_EN;
        }
        IOPCTL_PinMuxSet(4U, pin, config);
    }
}

static status_t psram_xfer(xspi_command_type_t type, uint32_t seq, uint32_t addr, void *data, uint32_t size)
{
    xspi_transfer_t xfer = {
        .deviceAddress   = PSRAM_BASE + addr,
        .cmdType         = type,
        .seqIndex        = (uint8_t)seq,
        .targetGroup     = kXSPI_TargetGroup0,
        .data            = (uint32_t *)data,
        .dataSize        = size,
        .lockArbitration = false,
    };
    return XSPI_TransferBlocking(PSRAM_XSPI, &xfer);
}

static uint32_t psram_reg_read(uint32_t reg)
{
    uint32_t value = 0;

    (void)psram_xfer(kXSPI_Read, HRAM_SEQ_REG_READ, reg, &value, 4U);
    return value;
}

/* CR1: enable CK#; CR0: variable latency, 46 ohm drive (SDK example sequence) */
static bool psram_config_device(void)
{
    uint16_t cr[2];
    bool ok = true;

    XSPI_UpdateDeviceAddrMode(PSRAM_XSPI, kXSPI_DeviceByteAddressable);

    memset(cr, 0, sizeof(cr));
    (void)psram_xfer(kXSPI_Read, HRAM_SEQ_REG_READ, HRAM_REG_CR1_RD, cr, 4U);
    cr[1] &= (uint16_t)~(1U << 6);
    (void)psram_xfer(kXSPI_Write, HRAM_SEQ_REG_WRITE, HRAM_REG_CR1_WR, cr, 4U);
    (void)psram_xfer(kXSPI_Read, HRAM_SEQ_REG_READ, HRAM_REG_CR1_RD, cr, 4U);
    ok = ok && ((cr[1] & 0x40U) == 0U);

    memset(cr, 0, sizeof(cr));
    (void)psram_xfer(kXSPI_Read, HRAM_SEQ_REG_READ, HRAM_REG_CR0_RD, cr, 4U);
    cr[1] &= (uint16_t)~(1U << 3);
    cr[0] = (uint16_t)((cr[0] & ~(0x07U << 4)) | (0x03U << 4));
    (void)psram_xfer(kXSPI_Write, HRAM_SEQ_REG_WRITE, HRAM_REG_CR0_RD, cr, 4U);
    (void)psram_xfer(kXSPI_Read, HRAM_SEQ_REG_READ, HRAM_REG_CR0_RD, cr, 4U);
    ok = ok && ((cr[1] & 0x08U) == 0U);

    return ok;
}

static void psram_init(void)
{
    xspi_config_t config;
    xspi_ahb_access_config_t ahb;
    xspi_ip_access_config_t ip;
    xspi_ahb_write_config_t ahb_write = {
        .AWRSeqIndex        = HRAM_SEQ_BURST_WRITE,
        .blockRead          = false,
        .blockSequenceWrite = false,
    };

    psram_init_pins();
    POWER_DisablePD(kPDRUNCFG_APD_XSPI2);
    POWER_DisablePD(kPDRUNCFG_PPD_XSPI2);
    POWER_ApplyPD();
    CLOCK_AttachClk(kMAIN_PLL_PFD3_to_XSPI2);
    CLOCK_SetClkDiv(kCLOCK_DivXspi2Clk, 1U);

    config.ptrAhbAccessConfig = &ahb;
    config.ptrIpAccessConfig  = &ip;
    XSPI_GetDefaultConfig(&config);
#if (defined(FSL_FEATURE_XSPI_HAS_END_CFG) && FSL_FEATURE_XSPI_HAS_END_CFG)
    config.byteOrder = kXSPI_64BitLE;
#endif
    ahb.ahbErrorPayload.highPayload = 0x5A5A5A5AU;
    ahb.ahbErrorPayload.lowPayload  = 0x5A5A5A5AU;
    ahb.ARDSeqIndex                 = HRAM_SEQ_BURST_READ;
    ahb.enableAHBBufferWriteFlush   = true;
    ahb.enableAHBPrefetch           = true;
    ahb.ptrAhbWriteConfig           = &ahb_write;
    ip.ipAccessTimeoutValue           = 0xFFFFFFFFU;
    ip.ptrSfpFradConfig               = NULL;
    ip.ptrSfpMdadConfig               = NULL;
    ip.sfpArbitrationLockTimeoutValue = 0xFFFFFFU;

    XSPI_Init(PSRAM_XSPI, &config);
    XSPI_SetDeviceConfig(PSRAM_XSPI, &s_device_config);
    XSPI_UpdateLUT(PSRAM_XSPI, 0, s_lut, HRAM_LUT_LENGTH);
}

/* Write back and drop everything the caches hold, so the next read really goes to the PSRAM */
static void psram_flush_caches(void)
{
    XCACHE_CleanInvalidateCache(XCACHE0);
    XCACHE_CleanInvalidateCache(XCACHE1);
}

static uint32_t ms_since(TickType_t t0)
{
    return (uint32_t)(xTaskGetTickCount() - t0) * portTICK_PERIOD_MS;
}

static uint32_t mb_per_s(uint32_t ms)
{
    return (ms == 0U) ? 0U : (uint32_t)(((uint64_t)PSRAM_SIZE * 1000U) / ((uint64_t)ms * 1024U * 1024U));
}

/* One full-range pass: pattern = (address ^ seed), optionally inverted */
static bool psram_full_pass(uint32_t seed, bool invert, const char *name)
{
    volatile uint32_t *mem = (volatile uint32_t *)PSRAM_BASE;
    const uint32_t mask    = invert ? 0xFFFFFFFFU : 0U;
    uint32_t errors = 0, wr_ms, rd_ms;
    TickType_t t0;

    t0 = xTaskGetTickCount();
    for (uint32_t i = 0; i < PSRAM_SIZE / 4U; i++)
    {
        mem[i] = ((PSRAM_BASE + i * 4U) ^ seed) ^ mask;
    }
    psram_flush_caches();
    wr_ms = ms_since(t0);

    t0 = xTaskGetTickCount();
    for (uint32_t i = 0; i < PSRAM_SIZE / 4U; i++)
    {
        uint32_t expected = ((PSRAM_BASE + i * 4U) ^ seed) ^ mask;
        uint32_t got      = mem[i];

        if (got != expected)
        {
            if (errors < PSRAM_MAX_REPORT)
            {
                PRINTF("  0x%x: read 0x%x, expected 0x%x\r\n", PSRAM_BASE + i * 4U, got, expected);
            }
            errors++;
        }
    }
    rd_ms = ms_since(t0);

    PRINTF("%s : write %u ms (%u MB/s), read %u ms (%u MB/s), %u errors %s\r\n", name, wr_ms, mb_per_s(wr_ms),
           rd_ms, mb_per_s(rd_ms), errors, (errors == 0U) ? "OK" : "FAIL");
    return errors == 0U;
}

static bool psram_check_narrow_access(uint32_t seed)
{
    volatile uint8_t *b   = (volatile uint8_t *)PSRAM_BASE;
    volatile uint16_t *h  = (volatile uint16_t *)(PSRAM_BASE + PSRAM_SMALL_SIZE);
    volatile uint32_t *w8 = (volatile uint32_t *)PSRAM_BASE;
    volatile uint32_t *w16 = (volatile uint32_t *)(PSRAM_BASE + PSRAM_SMALL_SIZE);
    uint32_t errors = 0;

    for (uint32_t i = 0; i < PSRAM_SMALL_SIZE; i++)
    {
        b[i] = (uint8_t)(i ^ seed);
    }
    for (uint32_t i = 0; i < PSRAM_SMALL_SIZE / 2U; i++)
    {
        h[i] = (uint16_t)((i * 0x0101U) ^ seed);
    }
    psram_flush_caches();

    for (uint32_t i = 0; i < PSRAM_SMALL_SIZE / 4U; i++)
    {
        uint32_t n  = i * 4U;
        uint32_t eb = ((uint32_t)(uint8_t)(n ^ seed)) | ((uint32_t)(uint8_t)((n + 1U) ^ seed) << 8) |
                      ((uint32_t)(uint8_t)((n + 2U) ^ seed) << 16) | ((uint32_t)(uint8_t)((n + 3U) ^ seed) << 24);
        uint32_t m  = i * 2U;
        uint32_t eh = (uint32_t)(uint16_t)((m * 0x0101U) ^ seed) |
                      ((uint32_t)(uint16_t)(((m + 1U) * 0x0101U) ^ seed) << 16);

        errors += (w8[i] != eb) ? 1U : 0U;
        errors += (w16[i] != eh) ? 1U : 0U;
    }
    PRINTF("Byte/halfword   : 1 KB each, %u errors %s\r\n", errors, (errors == 0U) ? "OK" : "FAIL");
    return errors == 0U;
}

static bool psram_check_ip_command(uint32_t seed)
{
    status_t st;

    for (uint32_t i = 0; i < PSRAM_SMALL_SIZE; i++)
    {
        s_wbuf[i] = (uint8_t)((i * 13U) ^ seed);
    }
    memset(s_rbuf, 0, sizeof(s_rbuf));

    st = psram_xfer(kXSPI_Write, HRAM_SEQ_BURST_WRITE, PSRAM_IP_OFFSET, s_wbuf, PSRAM_SMALL_SIZE);
    if (st == kStatus_Success)
    {
        st = psram_xfer(kXSPI_Read, HRAM_SEQ_BURST_READ, PSRAM_IP_OFFSET, s_rbuf, PSRAM_SMALL_SIZE);
    }
    bool ok = (st == kStatus_Success) && (memcmp(s_wbuf, s_rbuf, PSRAM_SMALL_SIZE) == 0);
    PRINTF("IP command      : 1 KB at 0x%x write/read %s (status %d)\r\n", PSRAM_BASE + PSRAM_IP_OFFSET,
           ok ? "OK" : "FAIL", (int)st);
    return ok;
}

test_result_t test_psram(void)
{
    uint32_t seed, id;
    bool ok;

    psram_init();
    ok = psram_config_device();

    XSPI_UpdateDeviceAddrMode(PSRAM_XSPI, kXSPI_DeviceByteAddressable);
    id = psram_reg_read(HRAM_REG_ID);
    XSPI_UpdateDeviceAddrMode(PSRAM_XSPI, kXSPI_Device4ByteAddressable);

    PRINTF("XSPI2 clock     : %u Hz\r\n", CLOCK_GetXspiClkFreq(2U));
    PRINTF("HyperRAM ID0/1  : 0x%x / 0x%x (raw)\r\n", id & 0xFFFFU, id >> 16);
    PRINTF("CK# / latency   : %s\r\n", ok ? "configured" : "FAIL (CR0/CR1 read back)");
    PRINTF("Range           : 0x%x .. 0x%x (%u MB)\r\n", PSRAM_BASE, PSRAM_BASE + PSRAM_SIZE - 1U,
           PSRAM_SIZE / (1024U * 1024U));

    seed = (uint32_t)xTaskGetTickCount() * 2654435761U; /* differs every run */
    ok   = psram_full_pass(seed, false, "Pattern addr^s ") && ok;
    ok   = psram_full_pass(seed, true, "Pattern ~(..)  ") && ok;
    ok   = psram_check_narrow_access(seed) && ok;
    ok   = psram_check_ip_command(seed) && ok;

    return ok ? TEST_PASS : TEST_FAIL;
}
