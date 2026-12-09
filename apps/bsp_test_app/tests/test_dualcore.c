/*
 * Checklist 4: RT798 Dual Core (cm33_core0 starts cm33_core1, both run their own code)
 *
 *   1. The core1 image (apps/bsp_test_app/core1, embedded in this firmware) is copied to
 *      0x20600000 and core1 is booted from there (VTOR, clock, reset, CPU_WAIT).
 *   2. Core1 must report it runs within 500 ms: magic, its VTOR (= its own image) and clock.
 *   3. Core1 heartbeat must keep counting while core0 runs other FreeRTOS work (100 ms).
 *   4. Parallel job: core0 posts a job, both cores compute it at the same time; core1's result
 *      must equal core0's.
 * Core1 is held in reset again at the start of every run, so the test can be repeated.
 * Shared data: tests/dualcore_mailbox.h (fixed address in core0's non-cacheable region).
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
#include "board.h"
#include "test_shell.h"
#include "dualcore_mailbox.h"

#define DC_START_TIMEOUT_MS (500U)
#define DC_HEARTBEAT_MS     (100U)
#define DC_JOB_COUNT        (2000000U)
#define DC_JOB_TIMEOUT_MS   (2000U)

/* tests/core1_image.S */
extern const char core1_image_start[];
extern const char core1_image_end[];

static void dc_core1_hold(void)
{
    SYSCON3->CPU_STATUS |= SYSCON3_CPU_STATUS_CPU_WAIT_MASK;
    RESET_SetPeripheralReset(kCPU1_RST_SHIFT_RSTn);
}

/* Same steps as the SDK multicore examples (hardware_init + MCMGR start for RT700) */
static void dc_core1_boot(uint32_t boot_addr)
{
    BOARD_InitAHBSC();                /* sense domain masters may access SRAM / peripherals */
    PMC0->PDRUNCFG2 &= ~0x3FFC0000U;  /* power up all SRAM partitions (core1 at 0x205C0000..) */
    PMC0->PDRUNCFG3 &= ~0x3FFC0000U;
    POWER_DisablePD(kPDRUNCFG_SHUT_SENSEP_MAINCLK);
    POWER_ApplyPD();

    GlikeyWriteEnable(GLIKEY4, 1U);
    SYSCON3->CPU1_NSVTOR = boot_addr >> 7U;
    SYSCON3->CPU1_SVTOR  = boot_addr >> 7U;
    GlikeyClearConfig(GLIKEY4);

    CLOCK_EnableClock(kCLOCK_Cpu1);
    RESET_ClearPeripheralReset(kCPU1_RST_SHIFT_RSTn);
    SYSCON3->CPU_STATUS &= ~SYSCON3_CPU_STATUS_CPU_WAIT_MASK;
}

static bool dc_wait(volatile uint32_t *value, uint32_t expected, uint32_t timeout_ms, uint32_t *elapsed_ms)
{
    TickType_t t0 = xTaskGetTickCount();

    while (*value != expected)
    {
        if ((xTaskGetTickCount() - t0) >= pdMS_TO_TICKS(timeout_ms))
        {
            return false;
        }
        vTaskDelay(1);
    }
    *elapsed_ms = (uint32_t)(xTaskGetTickCount() - t0) * portTICK_PERIOD_MS;
    return true;
}

test_result_t test_dualcore(void)
{
    dualcore_mailbox_t *mb = DUALCORE_MAILBOX;
    uint32_t size          = (uint32_t)(core1_image_end - core1_image_start);
    uint32_t ms, hb0, hb1, seed, expected;
    TickType_t t0;
    bool ok = true;

    PRINTF("Core1 image     : %u bytes -> 0x%x\r\n", size, DUALCORE_CORE1_BOOT);
    if (size == 0U)
    {
        return TEST_FAIL;
    }

    /* 1. stop core1 (if a previous run started it), load and boot it */
    dc_core1_hold();
    memset((void *)mb, 0, sizeof(*mb));
    memcpy((void *)DUALCORE_CORE1_BOOT, core1_image_start, size);
    XCACHE_CleanInvalidateCacheByRange(DUALCORE_CORE1_BOOT, size); /* core1 reads SRAM, not core0's cache */
    dc_core1_boot(DUALCORE_CORE1_BOOT);

    /* 2. core1 alive */
    if (!dc_wait(&mb->magic, DUALCORE_MAGIC_ALIVE, DC_START_TIMEOUT_MS, &ms))
    {
        PRINTF("Core1 start     : no answer within %u ms (magic 0x%x)\r\n", DC_START_TIMEOUT_MS, mb->magic);
        return TEST_FAIL;
    }
    PRINTF("Core1 start     : running after %u ms, VTOR 0x%x, clock %u Hz\r\n", ms, mb->core1_vtor, mb->core1_clk);
    if ((mb->core1_vtor & 0x00FFFFFFU) != (DUALCORE_CORE1_BOOT & 0x00FFFFFFU)) /* 0x00600000 or 0x20600000 */
    {
        PRINTF("Core1 VTOR      : not the loaded image\r\n");
        ok = false;
    }

    /* 3. core1 runs on its own while core0 runs FreeRTOS */
    hb0 = mb->heartbeat;
    vTaskDelay(pdMS_TO_TICKS(DC_HEARTBEAT_MS));
    hb1 = mb->heartbeat;
    PRINTF("Core1 heartbeat : +%u in %u ms %s\r\n", hb1 - hb0, DC_HEARTBEAT_MS, (hb1 != hb0) ? "OK" : "STOPPED");
    ok = ok && (hb1 != hb0);

    /* 4. both cores compute the same job at the same time */
    seed          = (uint32_t)xTaskGetTickCount() * 2654435761U;
    mb->req_seed  = seed;
    mb->req_count = DC_JOB_COUNT;
    __DSB();
    mb->req_seq = 1U;
    t0          = xTaskGetTickCount();
    expected    = dualcore_job(seed, DC_JOB_COUNT); /* core0 computes meanwhile */
    PRINTF("Core0 job       : %u ms, result 0x%x\r\n", (uint32_t)(xTaskGetTickCount() - t0) * portTICK_PERIOD_MS,
           expected);
    if (!dc_wait(&mb->rsp_seq, 1U, DC_JOB_TIMEOUT_MS, &ms))
    {
        PRINTF("Core1 job       : no result within %u ms\r\n", DC_JOB_TIMEOUT_MS);
        return TEST_FAIL;
    }
    PRINTF("Core1 job       : result 0x%x %s (%u iterations, seed 0x%x)\r\n", mb->rsp_value,
           (mb->rsp_value == expected) ? "match" : "MISMATCH", DC_JOB_COUNT, seed);
    ok = ok && (mb->rsp_value == expected);

    return ok ? TEST_PASS : TEST_FAIL;
}
