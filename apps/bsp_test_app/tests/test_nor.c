/*
 * Checklist 7: Octal NOR Flash (XSPI0, MIMXRT700-EVK: Macronix MX25UW51345G, 64 MB, octal DDR)
 *
 *   1. Flash ID: read ID (OPI DDR, 9Fh) -> manufacturer must be Macronix (0xC2).
 *   2. Erase: erase the test sector (4 KB) -> all bytes read 0xFF.
 *   3. Program + read back: program the sector page by page (16 x 256 B) with a pattern that
 *      changes every run, read it back through the AHB (memory mapped) window -> must match.
 *   4. The test sector is erased again, and the first 64 KB of flash (boot header + start of this
 *      image) must have the same checksum as before the test (boot image untouched).
 *
 * Test area: last 4 KB sector of the flash (NOR_TEST_OFFSET), far away from the boot image.
 * This firmware runs from RAM (RAM linked image copied by the boot ROM), so XSPI0 can be
 * re-initialized and the flash erased/programmed while the code is running.
 * Based on the SDK example driver_examples/xspi/octal/polling_transfer.
 */

#include <stdbool.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_power.h"
#include "fsl_cache.h"
#include "fsl_xspi.h"
#include "board.h"
#include "test_shell.h"

#define NOR_XSPI           XSPI0
#define NOR_AMBA_BASE      (0x28000000U)
#define NOR_SIZE_KB        (0x10000U) /* 64 MB */
#define NOR_PAGE_SIZE      (256U)
#define NOR_SECTOR_SIZE    (0x1000U)  /* 4 KB */
#define NOR_TEST_OFFSET    ((NOR_SIZE_KB * 1024U) - NOR_SECTOR_SIZE) /* last sector */
#define NOR_BOOT_CHECK     (0x10000U) /* first 64 KB checked before/after */
#define NOR_MFR_MACRONIX   (0xC2U)

/* LUT sequence indexes (same as the SDK example) */
#define NOR_SEQ_READ             0
#define NOR_SEQ_READ_STATUS      1
#define NOR_SEQ_READ_STATUS_OPI  2
#define NOR_SEQ_WRITE_ENABLE     3
#define NOR_SEQ_WRITE_ENABLE_OPI 4
#define NOR_SEQ_PAGEPROGRAM      7
#define NOR_SEQ_ERASE_SECTOR     8
#define NOR_SEQ_READ_ID_OPI      10
#define NOR_SEQ_ENTER_OPI        12
#define NOR_LUT_LENGTH           80
#define NOR_ENABLE_DOPI          (0x02U) /* CR2[0x0] = 02h: octal DTR (DOPI) */

static xspi_device_ddr_config_t s_ddr_config = {
    .ddrDataAlignedClk         = kXSPI_DDRDataAlignedWith2xInternalRefClk,
    .enableDdr                 = true,
    .enableByteSwapInOctalMode = false,
};

static xspi_device_config_t s_device_config = {
    .xspiRootClk                                           = 400000000U,
    .enableCknPad                                          = false,
    .deviceInterface                                       = kXSPI_StrandardExtendedSPI,
    .interfaceSettings.strandardExtendedSPISettings.pageSize = NOR_PAGE_SIZE,
    .CSHoldTime                                            = 3,
    .CSSetupTime                                           = 3,
    .sampleClkConfig.sampleClkSource                       = kXSPI_SampleClkFromExternalDQS,
    .sampleClkConfig.enableDQSLatency                      = false,
    .sampleClkConfig.dllConfig.dllMode                     = kXSPI_AutoUpdateMode,
    .sampleClkConfig.dllConfig.useRefValue                 = true,
    .sampleClkConfig.dllConfig.enableCdl8                  = true,
    .ptrDeviceDdrConfig                                    = &s_ddr_config,
    .addrMode                                              = kXSPI_DeviceByteAddressable,
    .columnAddrWidth                                       = 0U,
    .enableCASInterleaving                                 = false,
    .deviceSize[0]                                         = NOR_SIZE_KB,
    .deviceSize[1]                                         = NOR_SIZE_KB,
    .ptrDeviceRegInfo                                      = NULL,
};

/* ERR052528: read sequences (also status) need a LUT data size of at least 8 bytes */
static uint32_t s_lut[NOR_LUT_LENGTH] = {
    [5 * NOR_SEQ_READ]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0xEE, kXSPI_Command_DDR, kXSPI_8PAD, 0x11),
    [5 * NOR_SEQ_READ + 1] = XSPI_LUT_SEQ(kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x20, kXSPI_Command_DUMMY_SDR, kXSPI_8PAD, 0x12),
    [5 * NOR_SEQ_READ + 2] = XSPI_LUT_SEQ(kXSPI_Command_DUMMY_SDR, kXSPI_8PAD, 0x2, kXSPI_Command_READ_DDR, kXSPI_8PAD, 0x8),
    [5 * NOR_SEQ_READ + 3] = XSPI_LUT_SEQ(kXSPI_Command_STOP, kXSPI_8PAD, 0x0, 0, 0, 0),

    [5 * NOR_SEQ_READ_STATUS] = XSPI_LUT_SEQ(kXSPI_Command_SDR, kXSPI_1PAD, 0x05, kXSPI_Command_READ_SDR, kXSPI_1PAD, 0x08),

    [5 * NOR_SEQ_READ_STATUS_OPI]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0x05, kXSPI_Command_DDR, kXSPI_8PAD, 0xFA),
    [5 * NOR_SEQ_READ_STATUS_OPI + 1] = XSPI_LUT_SEQ(kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x20, kXSPI_Command_DUMMY_SDR, kXSPI_8PAD, 0x4),
    [5 * NOR_SEQ_READ_STATUS_OPI + 2] = XSPI_LUT_SEQ(kXSPI_Command_READ_DDR, kXSPI_8PAD, 0x8, kXSPI_Command_STOP, kXSPI_8PAD, 0x0),

    [5 * NOR_SEQ_WRITE_ENABLE]     = XSPI_LUT_SEQ(kXSPI_Command_SDR, kXSPI_1PAD, 0x06, kXSPI_Command_STOP, kXSPI_1PAD, 0x04),
    [5 * NOR_SEQ_WRITE_ENABLE_OPI] = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0x06, kXSPI_Command_DDR, kXSPI_8PAD, 0xF9),

    [5 * NOR_SEQ_READ_ID_OPI]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0x9F, kXSPI_Command_DDR, kXSPI_8PAD, 0x60),
    [5 * NOR_SEQ_READ_ID_OPI + 1] = XSPI_LUT_SEQ(kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x20, kXSPI_Command_DUMMY_SDR, kXSPI_8PAD, 0x04),
    [5 * NOR_SEQ_READ_ID_OPI + 2] = XSPI_LUT_SEQ(kXSPI_Command_READ_DDR, kXSPI_8PAD, 0x08, kXSPI_Command_STOP, kXSPI_1PAD, 0x0),

    [5 * NOR_SEQ_ERASE_SECTOR]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0x21, kXSPI_Command_DDR, kXSPI_8PAD, 0xDE),
    [5 * NOR_SEQ_ERASE_SECTOR + 1] = XSPI_LUT_SEQ(kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x20, kXSPI_Command_STOP, kXSPI_8PAD, 0x0),

    [5 * NOR_SEQ_ENTER_OPI]     = XSPI_LUT_SEQ(kXSPI_Command_SDR, kXSPI_1PAD, 0x72, kXSPI_Command_SDR, kXSPI_1PAD, 0x00),
    [5 * NOR_SEQ_ENTER_OPI + 1] = XSPI_LUT_SEQ(kXSPI_Command_SDR, kXSPI_1PAD, 0x00, kXSPI_Command_SDR, kXSPI_1PAD, 0x00),
    [5 * NOR_SEQ_ENTER_OPI + 2] = XSPI_LUT_SEQ(kXSPI_Command_SDR, kXSPI_1PAD, 0x00, kXSPI_Command_WRITE_SDR, kXSPI_1PAD, 0x01),

    [5 * NOR_SEQ_PAGEPROGRAM]     = XSPI_LUT_SEQ(kXSPI_Command_DDR, kXSPI_8PAD, 0x12, kXSPI_Command_DDR, kXSPI_8PAD, 0xED),
    [5 * NOR_SEQ_PAGEPROGRAM + 1] = XSPI_LUT_SEQ(kXSPI_Command_RADDR_DDR, kXSPI_8PAD, 0x20, kXSPI_Command_WRITE_DDR, kXSPI_8PAD, 0x8),
};

SDK_ALIGN(static uint8_t s_buf[NOR_SECTOR_SIZE], 4);

static status_t nor_xfer(xspi_command_type_t type, uint32_t seq, uint32_t offset, void *data, uint32_t size)
{
    xspi_transfer_t xfer = {
        .deviceAddress   = NOR_AMBA_BASE + offset,
        .cmdType         = type,
        .seqIndex        = (uint8_t)seq,
        .targetGroup     = kXSPI_TargetGroup0,
        .data            = (uint32_t *)data,
        .dataSize        = size,
        .lockArbitration = false,
    };
    return XSPI_TransferBlocking(NOR_XSPI, &xfer);
}

static status_t nor_wait_ready(bool octal)
{
    uint32_t sr[2];
    status_t st;

    do
    {
        sr[0] = 0;
        st    = octal ? nor_xfer(kXSPI_Read, NOR_SEQ_READ_STATUS_OPI, 0, sr, 2U)
                      : nor_xfer(kXSPI_Read, NOR_SEQ_READ_STATUS, 0, sr, 1U);
    } while ((st == kStatus_Success) && ((sr[0] & 0x01U) != 0U)); /* WIP */
    return st;
}

static status_t nor_write_enable(uint32_t offset, bool octal)
{
    return nor_xfer(kXSPI_Command, octal ? NOR_SEQ_WRITE_ENABLE_OPI : NOR_SEQ_WRITE_ENABLE, offset, NULL, 0U);
}

static void nor_invalidate_caches(void)
{
    XCACHE_InvalidateCache(XCACHE1);
    XSPI_Cache64_InvalidateCache(CACHE64_CTRL0);
}

static void nor_init(void)
{
    xspi_config_t config;
    xspi_ahb_access_config_t ahb;
    xspi_ip_access_config_t ip;

    POWER_DisablePD(kPDRUNCFG_APD_XSPI0);
    POWER_DisablePD(kPDRUNCFG_PPD_XSPI0);
    POWER_ApplyPD();
    CLOCK_AttachClk(kMAIN_PLL_PFD1_to_XSPI0);
    CLOCK_SetClkDiv(kCLOCK_DivXspi0Clk, 1U); /* ~400 MHz root */

    config.ptrAhbAccessConfig = &ahb;
    config.ptrIpAccessConfig  = &ip;
    XSPI_GetDefaultConfig(&config);
#if (defined(FSL_FEATURE_XSPI_HAS_END_CFG) && FSL_FEATURE_XSPI_HAS_END_CFG)
    config.byteOrder = kXSPI_64BitLE;
#endif
    ahb.ahbErrorPayload.highPayload = 0x5A5A5A5AU;
    ahb.ahbErrorPayload.lowPayload  = 0x5A5A5A5AU;
    ahb.ptrAhbWriteConfig           = NULL;
    ahb.ARDSeqIndex                 = NOR_SEQ_READ;
    ahb.enableAHBBufferWriteFlush   = true;
    ahb.enableAHBPrefetch           = true;
    ip.ptrSfpFradConfig               = NULL;
    ip.ptrSfpMdadConfig               = NULL;
    ip.ipAccessTimeoutValue           = 0xFFFFFFFFU;
    ip.sfpArbitrationLockTimeoutValue = 0xFFFFFFU;

    XSPI_Init(NOR_XSPI, &config);
    XSPI_SetDeviceConfig(NOR_XSPI, &s_device_config);
    XSPI_UpdateLUT(NOR_XSPI, 0, s_lut, NOR_LUT_LENGTH);
}

static status_t nor_enter_octal(void)
{
    uint32_t value = NOR_ENABLE_DOPI;
    status_t st;

    st = nor_write_enable(0, false);
    if (st == kStatus_Success)
    {
        st = nor_xfer(kXSPI_Write, NOR_SEQ_ENTER_OPI, 0, &value, 1U);
    }
    if (st == kStatus_Success)
    {
        st = nor_wait_ready(true);
    }
    return st;
}

static uint8_t nor_read_id(uint8_t id[8])
{
    uint32_t raw[2] = {0, 0};

    (void)nor_xfer(kXSPI_Read, NOR_SEQ_READ_ID_OPI, 0, raw, 8U);
    memcpy(id, raw, 8U);
    return id[0];
}

static uint32_t nor_checksum(uint32_t offset, uint32_t size)
{
    const volatile uint32_t *p = (const volatile uint32_t *)(NOR_AMBA_BASE + offset);
    uint32_t sum = 0;

    for (uint32_t i = 0; i < size / 4U; i++)
    {
        sum = (sum << 1 | sum >> 31) ^ p[i];
    }
    return sum;
}

static uint32_t nor_count_mismatch(const uint8_t *expected, uint8_t fill)
{
    const volatile uint8_t *p = (const volatile uint8_t *)(NOR_AMBA_BASE + NOR_TEST_OFFSET);
    uint32_t errors = 0;

    nor_invalidate_caches();
    for (uint32_t i = 0; i < NOR_SECTOR_SIZE; i++)
    {
        errors += (p[i] != ((expected != NULL) ? expected[i] : fill)) ? 1U : 0U;
    }
    return errors;
}

static status_t nor_erase_test_sector(void)
{
    status_t st = nor_write_enable(0, true);

    if (st == kStatus_Success)
    {
        st = nor_xfer(kXSPI_Command, NOR_SEQ_ERASE_SECTOR, NOR_TEST_OFFSET, NULL, 0U);
    }
    if (st == kStatus_Success)
    {
        st = nor_wait_ready(true);
    }
    return st;
}

static status_t nor_program_test_sector(const uint8_t *data)
{
    status_t st = kStatus_Success;

    for (uint32_t off = 0; (off < NOR_SECTOR_SIZE) && (st == kStatus_Success); off += NOR_PAGE_SIZE)
    {
        st = nor_write_enable(NOR_TEST_OFFSET + off, true);
        if (st == kStatus_Success)
        {
            st = nor_xfer(kXSPI_Write, NOR_SEQ_PAGEPROGRAM, NOR_TEST_OFFSET + off, (void *)&data[off], NOR_PAGE_SIZE);
        }
        if (st == kStatus_Success)
        {
            st = nor_wait_ready(true);
        }
    }
    return st;
}

static uint32_t ticks_ms(TickType_t t)
{
    return (uint32_t)t * portTICK_PERIOD_MS;
}

test_result_t test_nor(void)
{
    uint8_t id[8];
    uint32_t boot_sum_before, boot_sum_after, errors;
    uint8_t seed;
    TickType_t t0;
    status_t st;
    bool ok = true;

    /* Boot area through the ROM's XSPI setup, before touching anything */
    boot_sum_before = nor_checksum(0U, NOR_BOOT_CHECK);

    nor_init();

    /* The boot ROM normally leaves the flash in octal DDR; enter it only if the ID read fails */
    if (nor_read_id(id) != NOR_MFR_MACRONIX)
    {
        st = nor_enter_octal();
        (void)nor_read_id(id);
        PRINTF("enter octal DDR : %s\r\n", (st == kStatus_Success) ? "done" : "FAIL");
    }
    PRINTF("Flash ID        : %x %x %x %x %x %x (raw OPI DDR)\r\n", id[0], id[1], id[2], id[3], id[4], id[5]);
    if (id[0] != NOR_MFR_MACRONIX)
    {
        PRINTF("Manufacturer    : 0x%x, expected 0x%x (Macronix)\r\n", id[0], NOR_MFR_MACRONIX);
        return TEST_FAIL;
    }
    PRINTF("Manufacturer    : 0x%x Macronix OK\r\n", id[0]);
    PRINTF("Test sector     : flash offset 0x%x (%u KB, last sector)\r\n", NOR_TEST_OFFSET, NOR_SECTOR_SIZE / 1024U);

    /* Erase -> all 0xFF */
    t0     = xTaskGetTickCount();
    st     = nor_erase_test_sector();
    errors = nor_count_mismatch(NULL, 0xFFU);
    PRINTF("Erase           : %u ms, %u bytes not 0xFF %s\r\n", ticks_ms(xTaskGetTickCount() - t0), errors,
           ((st == kStatus_Success) && (errors == 0U)) ? "OK" : "FAIL");
    ok = ok && (st == kStatus_Success) && (errors == 0U);

    /* Program a pattern that differs every run, read back via AHB */
    seed = (uint8_t)xTaskGetTickCount();
    for (uint32_t i = 0; i < NOR_SECTOR_SIZE; i++)
    {
        s_buf[i] = (uint8_t)((i * 7U) ^ (i >> 8) ^ seed);
    }
    t0     = xTaskGetTickCount();
    st     = nor_program_test_sector(s_buf);
    errors = nor_count_mismatch(s_buf, 0U);
    PRINTF("Program+verify  : %u ms, %u B (seed 0x%x), %u mismatches %s\r\n", ticks_ms(xTaskGetTickCount() - t0),
           NOR_SECTOR_SIZE, seed, errors, ((st == kStatus_Success) && (errors == 0U)) ? "OK" : "FAIL");
    ok = ok && (st == kStatus_Success) && (errors == 0U);

    /* Leave the test sector erased, check the boot area did not change */
    st             = nor_erase_test_sector();
    errors         = nor_count_mismatch(NULL, 0xFFU);
    boot_sum_after = nor_checksum(0U, NOR_BOOT_CHECK);
    PRINTF("Clean-up erase  : %s\r\n", ((st == kStatus_Success) && (errors == 0U)) ? "OK" : "FAIL");
    PRINTF("Boot area 64 KB : sum 0x%x -> 0x%x %s\r\n", boot_sum_before, boot_sum_after,
           (boot_sum_before == boot_sum_after) ? "unchanged" : "CHANGED");
    ok = ok && (st == kStatus_Success) && (errors == 0U) && (boot_sum_before == boot_sum_after);

    return ok ? TEST_PASS : TEST_FAIL;
}
