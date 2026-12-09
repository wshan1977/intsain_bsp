/*
 * L-100 BSP: GPIO (board independent part; pins in boards/<board>/bsp_board_gpio.c)
 *
 * Thread safety: outputs are written with the port set/clear registers (single atomic store), reads
 * have no side effects, and callback changes run in a critical section, so no mutex is needed.
 */

#include <stddef.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_gpio.h"
#include "fsl_iopctl.h"
#include "bsp_gpio.h"
#include "bsp_config.h"
#include "bsp_board.h"
#include "bsp_log.h"

#if (BSP_CONFIG_GPIO_IRQ_PRIORITY < configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY)
#error "BSP_CONFIG_GPIO_IRQ_PRIORITY must be >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY"
#endif

typedef struct
{
    bsp_gpio_callback_t cb;
    void *arg;
} gpio_cb_t;

static bool s_gpio_ready;
static gpio_cb_t s_cb[BSP_GPIO_COUNT];

/* Returns the board entry, or NULL with *status set */
static const bsp_board_gpio_t *gpio_entry(bsp_gpio_id_t id, bsp_status_t *status)
{
    const bsp_board_gpio_t *e;

    if ((uint32_t)id >= (uint32_t)BSP_GPIO_COUNT)
    {
        *status = BSP_ERR_PARAM;
        return NULL;
    }
    if (!s_gpio_ready)
    {
        *status = BSP_ERR_STATE;
        return NULL;
    }
    e = g_bsp_board_gpio[id];
    if (e == NULL)
    {
        *status = BSP_ERR_NOT_SUPPORTED;
        return NULL;
    }
    *status = BSP_OK;
    return e;
}

static void gpio_set_pin(const bsp_board_gpio_t *e, bool active)
{
    bool high = (active == e->active_high);

    if (high)
    {
        GPIO_PortSet(e->port, 1UL << e->pin);
    }
    else
    {
        GPIO_PortClear(e->port, 1UL << e->pin);
    }
}

bsp_status_t bsp_gpio_init(void)
{
    if (s_gpio_ready)
    {
        return BSP_OK;
    }

    for (uint32_t id = 0; id < (uint32_t)BSP_GPIO_COUNT; id++)
    {
        const bsp_board_gpio_t *e = g_bsp_board_gpio[id];
        gpio_pin_config_t cfg;

        if (e == NULL)
        {
            continue;
        }
        RESET_ClearPeripheralReset(e->reset);
        CLOCK_EnableClock(e->clock);
        IOPCTL_PinMuxSet(e->port_index, e->pin, e->pin_mux);

        cfg.pinDirection = e->output ? kGPIO_DigitalOutput : kGPIO_DigitalInput;
        cfg.outputLogic  = (e->default_active == e->active_high) ? 1U : 0U;
        GPIO_PinInit(e->port, e->pin, &cfg);
        GPIO_SetPinInterruptConfig(e->port, e->pin, kGPIO_InterruptStatusFlagDisabled);
        s_cb[id].cb  = NULL;
        s_cb[id].arg = NULL;
    }

    s_gpio_ready = true;
    return BSP_OK;
}

bsp_status_t bsp_gpio_write(bsp_gpio_id_t id, bool level)
{
    bsp_status_t st;
    const bsp_board_gpio_t *e = gpio_entry(id, &st);

    if (e == NULL)
    {
        return st;
    }
    if (!e->output)
    {
        return BSP_ERR_PARAM;
    }
    gpio_set_pin(e, level);
    return BSP_OK;
}

bsp_status_t bsp_gpio_read(bsp_gpio_id_t id, bool *level)
{
    bsp_status_t st;
    const bsp_board_gpio_t *e;

    if (level == NULL)
    {
        return BSP_ERR_PARAM;
    }
    e = gpio_entry(id, &st);
    if (e == NULL)
    {
        return st;
    }
    /* Pad level through the input buffer (enabled in the board pin_mux), also for outputs */
    *level = ((GPIO_PinRead(e->port, e->pin) != 0U) == e->active_high);
    return BSP_OK;
}

static gpio_interrupt_config_t gpio_edge_config(const bsp_board_gpio_t *e, bsp_gpio_edge_t edge)
{
    switch (edge)
    {
        case BSP_GPIO_EDGE_TO_ACTIVE:
            return e->active_high ? kGPIO_InterruptRisingEdge : kGPIO_InterruptFallingEdge;
        case BSP_GPIO_EDGE_TO_INACTIVE:
            return e->active_high ? kGPIO_InterruptFallingEdge : kGPIO_InterruptRisingEdge;
        default:
            return kGPIO_InterruptEitherEdge;
    }
}

bsp_status_t bsp_gpio_set_callback(bsp_gpio_id_t id, bsp_gpio_edge_t edge, bsp_gpio_callback_t cb, void *arg)
{
    bsp_status_t st;
    const bsp_board_gpio_t *e = gpio_entry(id, &st);

    if (e == NULL)
    {
        return st;
    }
    if (e->output || (e->irq == NotAvail_IRQn) || ((uint32_t)edge > (uint32_t)BSP_GPIO_EDGE_BOTH))
    {
        return BSP_ERR_PARAM;
    }

    taskENTER_CRITICAL();
    GPIO_SetPinInterruptConfig(e->port, e->pin, kGPIO_InterruptStatusFlagDisabled);
    GPIO_PinClearInterruptFlag(e->port, e->pin);
    s_cb[id].cb  = cb;
    s_cb[id].arg = arg;
    if (cb != NULL)
    {
        GPIO_SetPinInterruptConfig(e->port, e->pin, gpio_edge_config(e, edge));
        NVIC_SetPriority(e->irq, BSP_CONFIG_GPIO_IRQ_PRIORITY);
        NVIC_ClearPendingIRQ(e->irq);
        (void)EnableIRQ(e->irq);
    }
    taskEXIT_CRITICAL();

    BSP_LOGD("gpio", "%s callback %s", e->name, (cb != NULL) ? "on" : "off");
    return BSP_OK;
}

void bsp_gpio_irq_handler(GPIO_Type *port)
{
    uint32_t flags = GPIO_GpioGetInterruptFlags(port);

    GPIO_GpioClearInterruptFlags(port, flags);
    for (uint32_t id = 0; id < (uint32_t)BSP_GPIO_COUNT; id++)
    {
        const bsp_board_gpio_t *e = g_bsp_board_gpio[id];

        if ((e != NULL) && (e->port == port) && ((flags & (1UL << e->pin)) != 0U) && (s_cb[id].cb != NULL))
        {
            s_cb[id].cb((bsp_gpio_id_t)id, s_cb[id].arg);
        }
    }
}
