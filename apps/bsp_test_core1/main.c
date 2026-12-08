/*
 * L-100 BSP test firmware, cm33_core1 image (checklist 4: RT798 Dual Core)
 *
 * Started by test_dualcore() on core0 (copied to 0x20600000 and booted from there).
 * Bare metal, no peripherals: it only talks to core0 through the shared mailbox
 *   - reports that it runs (magic), its VTOR and core clock
 *   - increments a heartbeat counter all the time
 *   - computes the job core0 posts and returns the result
 * The debug console UART belongs to core0, so core1 prints nothing.
 */

#include "fsl_device_registers.h"
#include "fsl_clock.h"
#include "dualcore_mailbox.h"

int main(void)
{
    dualcore_mailbox_t *mb = DUALCORE_MAILBOX;

    /* Sense domain (core1) access to the compute domain SRAM arbiter 0 (0x20000000..), where the
       mailbox is. Without this clock core1's writes there are lost (SDK rpmsg examples do the same). */
    CLOCK_EnableClock(kCLOCK_SenseAccessRamArbiter0);

    SystemCoreClockUpdate();
    mb->core1_vtor = SCB->VTOR;
    mb->core1_clk  = SystemCoreClock;
    mb->heartbeat  = 0U;
    mb->rsp_seq    = mb->req_seq; /* no job pending at start */
    __DSB();
    mb->magic = DUALCORE_MAGIC_ALIVE;

    for (;;)
    {
        uint32_t seq = mb->req_seq;

        mb->heartbeat++;
        if (seq != mb->rsp_seq)
        {
            mb->rsp_value = dualcore_job(mb->req_seed, mb->req_count);
            __DSB();
            mb->rsp_seq = seq;
        }
    }
}
