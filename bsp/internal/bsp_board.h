/*
 * L-100 BSP internal: interface between bsp/ (board independent) and boards/<board> (pin tables)
 *
 * Not a public header. Each board provides the tables declared here in boards/<board>/bsp_board_*.c.
 */

#ifndef BSP_BOARD_H_
#define BSP_BOARD_H_

#include <stdbool.h>
#include <stdint.h>

#include "fsl_device_registers.h"
#include "fsl_clock.h"
#include "fsl_reset.h"
#include "bsp_gpio.h"

/* ---------------- board start-up ---------------- */

/** MPU, caches, clocks, console pins and debug console (boards/<board>/<core>/hardware_init.c). Called by bsp_init(). */
void BOARD_InitHardware(void);

/* ---------------- GPIO ---------------- */

/** One logical GPIO on this board */
typedef struct
{
    GPIO_Type *port;          /**< GPIO0..GPIOn */
    uint8_t port_index;       /**< IOPCTL port number */
    uint8_t pin;              /**< Pin number in the port */
    uint32_t pin_mux;         /**< IOPCTL value (function, pull, input buffer, drive) */
    clock_ip_name_t clock;    /**< Port clock gate */
    reset_ip_name_t reset;    /**< Port reset */
    bool output;              /**< true: output, false: input */
    bool active_high;         /**< true: active = high level on the pin */
    bool default_active;      /**< Output level after bsp_gpio_init() */
    IRQn_Type irq;            /**< Port interrupt (channel 0) for inputs with callbacks; NotAvail_IRQn if none */
    const char *name;         /**< Board net name, for logs */
} bsp_board_gpio_t;

/** Indexed by bsp_gpio_id_t; NULL = not present on this board */
extern const bsp_board_gpio_t *const g_bsp_board_gpio[BSP_GPIO_COUNT];

/** Called by the board's GPIO port IRQ handlers (ISR context). Implemented in bsp/io/bsp_gpio.c. */
void bsp_gpio_irq_handler(GPIO_Type *port);

#endif /* BSP_BOARD_H_ */
