/*
 * Copyright 2024 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * L-100 BSP: SDK examples/_boards/mimxrt700evk/wifi_bt_config.c, made self-contained:
 * the M.2 slot pins (uSDHC1 P7_17..P7_22, M2_PWREN P7_23, WL_RST P3_7, SDK wifi_examples
 * BOARD_InitPinsM2()) are set in BOARD_WIFI_BT_Config(), so no Wi-Fi specific pin_mux is needed.
 * EVK: external power on J45, J2 1-2, SW4 on. Module: u-blox EVK-MAYA-W2 (IW612) on the M.2 adapter.
 */

#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "wifi_bt_config.h"
#include "fsl_gpio.h"
#include "fsl_iopctl.h"
#include "fsl_reset.h"
#include "fsl_clock.h"
#include "board.h"
#include "wifi_config.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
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

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
extern uint32_t BOARD_USDHC1ClockConfiguration(void);
extern void BOARD_SDCardIoVoltageControl(sdmmc_operation_voltage_t voltage);

/*******************************************************************************
 * Variables
 ******************************************************************************/
/*!brief sdmmc dma buffer */
AT_NONCACHEABLE_SECTION_ALIGN(static uint32_t s_sdmmcHostDmaBuffer[BOARD_SDMMC_HOST_DMA_DESCRIPTOR_BUFFER_SIZE],
                              SDMMCHOST_DMA_DESCRIPTOR_BUFFER_ALIGN_SIZE);

static sd_detect_card_t s_cd;
static sd_io_voltage_t s_ioVoltage = {
    .type = BOARD_SDMMC_SD_IO_VOLTAGE_CONTROL_TYPE,
    .func = BOARD_SDCardIoVoltageControl,
};

static sdmmchost_t s_host;
static sdio_card_int_t s_sdioInt;

/*******************************************************************************
 * Code
 ******************************************************************************/
static void BOARD_InitPinsM2(void)
{
    const gpio_pin_config_t out_low = {kGPIO_DigitalOutput, 0U};

    RESET_ClearPeripheralReset(kIOPCTL0_RST_SHIFT_RSTn);
    RESET_ClearPeripheralReset(kIOPCTL2_RST_SHIFT_RSTn);
    RESET_ClearPeripheralReset(kGPIO3_RST_SHIFT_RSTn);
    RESET_ClearPeripheralReset(kGPIO7_RST_SHIFT_RSTn);
    CLOCK_EnableClock(kCLOCK_Gpio3);
    CLOCK_EnableClock(kCLOCK_Gpio7);

    /* Module off and in reset */
    GPIO_PinInit(WL_RST_GPIO, WL_RST_PIN, &out_low);
    GPIO_PinInit(M2_PWREN_GPIO, M2_PWREN_PIN, &out_low);
    IOPCTL_PinMuxSet(WL_RST_PORT, WL_RST_PIN, GPIO_OUT_CONFIG);
    IOPCTL_PinMuxSet(M2_PWREN_PORT, M2_PWREN_PIN, GPIO_OUT_CONFIG);

    for (uint32_t pin = USDHC_PIN_FIRST; pin <= USDHC_PIN_LAST; pin++)
    {
        IOPCTL_PinMuxSet(USDHC_PORT, pin, USDHC_PIN_CONFIG);
    }
}

void BOARD_WIFI_BT_Enable(bool enable)
{
    if (enable)
    {
        /* Enable power supply for M.2, then release WL_RST */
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

void BOARD_WIFI_BT_Config(void *card, sdio_int_t cardInt)
{
    assert(card);

    BOARD_InitAHBSC(); /* uSDHC ADMA access to RAM */
    BOARD_InitPinsM2();

    s_host.dmaDesBuffer                                        = s_sdmmcHostDmaBuffer;
    s_host.dmaDesBufferWordsNum                                = BOARD_SDMMC_HOST_DMA_DESCRIPTOR_BUFFER_SIZE;
    ((sdio_card_t *)card)->host                                = &s_host;
    ((sdio_card_t *)card)->host->hostController.base           = BOARD_SDMMC_SDIO_HOST_BASEADDR;
    ((sdio_card_t *)card)->host->hostController.sourceClock_Hz = BOARD_USDHC1ClockConfiguration();
    ((sdio_card_t *)card)->host->tuningType                    = BOARD_SDMMC_SD_TUNING_TYPE;

    memset(&s_cd, 0, sizeof(sd_detect_card_t));
    ((sdio_card_t *)card)->usrParam.cd        = &s_cd;
    ((sdio_card_t *)card)->usrParam.pwr       = NULL;
    ((sdio_card_t *)card)->usrParam.ioVoltage = &s_ioVoltage;
    if (cardInt != NULL)
    {
        s_sdioInt.cardInterrupt                 = cardInt;
        ((sdio_card_t *)card)->usrParam.sdioInt = &s_sdioInt;
    }

    NVIC_SetPriority(BOARD_SDMMC_SDIO_HOST_IRQ, BOARD_SDMMC_SDIO_HOST_IRQ_PRIORITY);

    BOARD_WIFI_BT_Enable(false);
}
