/*
 * Shared mailbox between cm33_core0 (bsp_test_app, test_dualcore) and cm33_core1 (bsp_test_app/core1).
 *
 * Placed at a fixed address at the top of core0's non-cacheable region (0x20200000..0x203FFFFF,
 * MPU region 1 in BOARD_ConfigMPU), so core0 sees core1's writes without cache maintenance.
 * Core1 has no cache. The core1 image itself runs at 0x20600000 (code 0x00600000, data 0x205C0000).
 */
#ifndef DUALCORE_MAILBOX_H_
#define DUALCORE_MAILBOX_H_

#include <stdint.h>

#define DUALCORE_MAILBOX_ADDR  (0x203FFF00U)
#define DUALCORE_MAGIC_ALIVE   (0xC0DE0001U)
#define DUALCORE_CORE1_BOOT    (0x20600000U) /* core1 vector table, same as CORE1_BOOT_ADDRESS */

typedef struct
{
    volatile uint32_t magic;      /* core1: DUALCORE_MAGIC_ALIVE once main() runs */
    volatile uint32_t core1_vtor; /* core1: its SCB->VTOR */
    volatile uint32_t core1_clk;  /* core1: its SystemCoreClock (Hz) */
    volatile uint32_t heartbeat;  /* core1: incremented continuously in its main loop */
    volatile uint32_t req_seq;    /* core0: new job when != rsp_seq */
    volatile uint32_t req_seed;   /* core0: job input */
    volatile uint32_t req_count;  /* core0: job size (iterations) */
    volatile uint32_t rsp_seq;    /* core1: = req_seq when rsp_value is ready */
    volatile uint32_t rsp_value;  /* core1: job result */
} dualcore_mailbox_t;

#define DUALCORE_MAILBOX ((dualcore_mailbox_t *)DUALCORE_MAILBOX_ADDR)

/* The job both cores compute: xorshift32 iterated count times from seed */
static inline uint32_t dualcore_job(uint32_t seed, uint32_t count)
{
    uint32_t x = (seed != 0U) ? seed : 1U;

    for (uint32_t i = 0; i < count; i++)
    {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
    }
    return x;
}

#endif /* DUALCORE_MAILBOX_H_ */
