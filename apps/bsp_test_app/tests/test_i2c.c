/*
 * Checklist 16: RT798 I2C (target device ACK + basic register read)
 *
 * MIMXRT700-EVK targets:
 *   1. LPI2C2 (LP_FLEXCOMM2, P1_11 SDA / P1_12 SCL, 100 kHz): bus recovery, address scan,
 *      audio codec WM8962 (0x1A) must ACK and its chip ID register R15 must read 0x6243.
 *   2. LPI2C15 (PMIC I2C, 100 kHz): PMIC PCA9422 (0x61) must ACK, DEV_INFO register is read
 *      and printed (DEV_ID / revision).
 * On the L-100 board the targets will be the I2C peripherals of the HW design.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_reset.h"
#include "fsl_iopctl.h"
#include "fsl_gpio.h"
#include "fsl_lpi2c.h"
#include "board.h"
#include "test_shell.h"

#define I2C_BAUDRATE       (100000U)
#define I2C_SCAN_FIRST     (0x08U)
#define I2C_SCAN_LAST      (0x77U)

#define CODEC_I2C          LPI2C2
#define CODEC_ADDR         (0x1AU)   /* WM8962 */
#define CODEC_REG_ID       (0x000FU) /* R15: software reset / chip ID */
#define CODEC_CHIP_ID      (0x6243U)
#define CODEC_PIN_CONFIG   (IOPCTL_FUNC1 | IOPCTL_INBUF_EN | IOPCTL_PSEDRAIN_EN | IOPCTL_DRIVE_100OHM)

#define PMIC_I2C           LPI2C15
#define PMIC_ADDR          (0x61U)   /* PCA9422 */
#define PMIC_REG_DEV_INFO  (0x00U)

static void i2c_master_init(LPI2C_Type *base, uint32_t clk_hz)
{
    lpi2c_master_config_t config;

    LPI2C_MasterGetDefaultConfig(&config);
    config.baudRate_Hz = I2C_BAUDRATE;
    LPI2C_MasterInit(base, &config, clk_hz);
}

/* Address-only write: kStatus_Success when the target ACKs */
static status_t i2c_probe(LPI2C_Type *base, uint8_t addr)
{
    lpi2c_master_transfer_t xfer = {
        .flags          = kLPI2C_TransferDefaultFlag,
        .slaveAddress   = addr,
        .direction      = kLPI2C_Write,
        .subaddress     = 0U,
        .subaddressSize = 0U,
        .data           = NULL,
        .dataSize       = 0U,
    };
    return LPI2C_MasterTransferBlocking(base, &xfer);
}

static status_t i2c_read_reg(LPI2C_Type *base, uint8_t addr, uint32_t reg, uint8_t reg_size, uint8_t *data,
                             size_t size)
{
    lpi2c_master_transfer_t xfer = {
        .flags          = kLPI2C_TransferDefaultFlag,
        .slaveAddress   = addr,
        .direction      = kLPI2C_Read,
        .subaddress     = reg,
        .subaddressSize = reg_size,
        .data           = data,
        .dataSize       = size,
    };
    return LPI2C_MasterTransferBlocking(base, &xfer);
}

static uint32_t i2c_scan(LPI2C_Type *base)
{
    uint32_t found = 0;

    PRINTF("  scan          :");
    for (uint8_t addr = I2C_SCAN_FIRST; addr <= I2C_SCAN_LAST; addr++)
    {
        if (i2c_probe(base, addr) == kStatus_Success)
        {
            PRINTF(" 0x%x", addr);
            found++;
        }
    }
    PRINTF("%s\r\n", (found == 0U) ? " none" : "");
    return found;
}

static bool i2c_check_codec_bus(void)
{
    uint8_t id[2] = {0, 0};
    uint16_t chip_id;
    status_t st;

    /* Bus recovery uses the pins as GPIO (SCL pulses until SDA is released) */
    RESET_ClearPeripheralReset(kGPIO1_RST_SHIFT_RSTn);
    CLOCK_EnableClock(kCLOCK_Gpio1);
    BOARD_Codec_I2C_ReleaseBus();

    IOPCTL_PinMuxSet(1U, BOARD_CODEC_I2C_SDA_PIN, CODEC_PIN_CONFIG);
    IOPCTL_PinMuxSet(1U, BOARD_CODEC_I2C_SCL_PIN, CODEC_PIN_CONFIG);
    CLOCK_AttachClk(kFCCLK0_to_FLEXCOMM2);
    i2c_master_init(CODEC_I2C, BOARD_CODEC_I2C_CLOCK_FREQ);

    PRINTF("LPI2C2 (codec)  : %u Hz, P1_11 SDA / P1_12 SCL\r\n", I2C_BAUDRATE);
    (void)i2c_scan(CODEC_I2C);

    st = i2c_read_reg(CODEC_I2C, CODEC_ADDR, CODEC_REG_ID, 2U, id, sizeof(id));
    chip_id = (uint16_t)((id[0] << 8) | id[1]); /* WM8962: 16-bit register, MSB first */
    LPI2C_MasterDeinit(CODEC_I2C);

    if (st != kStatus_Success)
    {
        PRINTF("  WM8962 0x%x   : no ACK (status %d)\r\n", CODEC_ADDR, (int)st);
        return false;
    }
    PRINTF("  WM8962 0x%x   : ACK, R15 chip ID 0x%x (expected 0x%x) %s\r\n", CODEC_ADDR, chip_id, CODEC_CHIP_ID,
           (chip_id == CODEC_CHIP_ID) ? "OK" : "FAIL");
    return chip_id == CODEC_CHIP_ID;
}

static bool i2c_check_pmic_bus(void)
{
    uint8_t dev_info = 0xFFU;
    status_t st;

    /* Dedicated PMIC_I2C pads (IOPCTL1): input buffer + open drain, as SDK BOARD_InitPMIC_I2CPins().
       Without this the bus reads busy (status 900). */
    RESET_ClearPeripheralReset(kIOPCTL1_RST_SHIFT_RSTn);
    IOPCTL1->PMIC_I2C_SCL |= IOPCTL1_PMIC_I2C_SCL_IBENA_MASK | IOPCTL1_PMIC_I2C_SCL_ODENA_MASK;
    IOPCTL1->PMIC_I2C_SDA |= IOPCTL1_PMIC_I2C_SDA_IBENA_MASK | IOPCTL1_PMIC_I2C_SDA_ODENA_MASK;

    CLOCK_AttachClk(kSENSE_BASE_to_LPI2C15);
    CLOCK_SetClkDiv(kCLOCK_DivLpi2c15Clk, 1U);
    RESET_ClearPeripheralReset(kLPI2C15_RST_SHIFT_RSTn);
    i2c_master_init(PMIC_I2C, BOARD_PMIC_I2C_CLOCK_FREQ);

    PRINTF("LPI2C15 (PMIC)  : %u Hz\r\n", I2C_BAUDRATE);
    st = i2c_read_reg(PMIC_I2C, PMIC_ADDR, PMIC_REG_DEV_INFO, 1U, &dev_info, 1U);
    LPI2C_MasterDeinit(PMIC_I2C);

    if (st != kStatus_Success)
    {
        PRINTF("  PCA9422 0x%x  : no ACK (status %d)\r\n", PMIC_ADDR, (int)st);
        return false;
    }
    PRINTF("  PCA9422 0x%x  : ACK, DEV_INFO 0x%x (DEV_ID %u, rev %u) OK\r\n", PMIC_ADDR, dev_info, dev_info >> 3,
           dev_info & 0x07U);
    return true;
}

test_result_t test_i2c(void)
{
    bool ok;

    ok = i2c_check_codec_bus();
    ok = i2c_check_pmic_bus() && ok;
    return ok ? TEST_PASS : TEST_FAIL;
}
