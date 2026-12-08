/*
 * Copyright (c) 2013 - 2015, Freescale Semiconductor, Inc.
 * Copyright 2016-2017, 2024 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "fsl_device_registers.h"
#include "fsl_debug_console.h"
#include "board.h"
#include "app.h"
#include "bsp_version.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define APP_NAME "L100 hello_world"

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

/*******************************************************************************
 * Variables
 ******************************************************************************/

/*******************************************************************************
 * Code
 ******************************************************************************/
/*!
 * @brief Main function
 */
int main(void)
{
    char ch;

    /* Init board hardware. */
    BOARD_InitHardware();

    PRINTF("\r\n==== %s | BSP %d.%d.%d (%s, %s) ====\r\n", APP_NAME, BSP_VERSION_MAJOR, BSP_VERSION_COMMIT,
           BSP_BUILD_NUMBER, BSP_COMMIT_ID, BSP_BUILD_TIME);
    PRINTF("MCUX SDK version: %s\r\n", MCUXSDK_VERSION_FULL_STR);

    PRINTF("hello world.111\r\n");

    while (1)
    {
        ch = GETCHAR();
        PUTCHAR(ch);
    }
}
