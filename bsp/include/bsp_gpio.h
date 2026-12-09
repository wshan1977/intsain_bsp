/*
 * L-100 BSP: GPIO
 *
 * Logical IDs only; pins are in boards/<board>/bsp_board_gpio.c. The ID list is provisional and will be
 * completed from the L-100 schematic.
 */

#ifndef BSP_GPIO_H_
#define BSP_GPIO_H_

#include "bsp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Logical GPIO names (board independent). The board maps each to a pin or marks it absent. */
typedef enum
{
    BSP_GPIO_LED_STATUS = 0, /**< Status LED (output) */
    BSP_GPIO_DOOR_SW,        /**< Door power switch (input, interrupt) */
    BSP_GPIO_MOTOR_EN,       /**< Motor power enable MOTORPWR_EN (output) */
    BSP_GPIO_COUNT
} bsp_gpio_id_t;

/** Interrupt edge, in logical terms (the board knows whether active is high or low) */
typedef enum
{
    BSP_GPIO_EDGE_TO_ACTIVE = 0, /**< inactive -> active (e.g. button pressed) */
    BSP_GPIO_EDGE_TO_INACTIVE,   /**< active -> inactive (e.g. button released) */
    BSP_GPIO_EDGE_BOTH,
} bsp_gpio_edge_t;

/**
 * Edge callback.
 * Context: ISR. Keep it short (give a semaphore, post to a queue); do not call BSP functions
 * except *_from_isr().
 */
typedef void (*bsp_gpio_callback_t)(bsp_gpio_id_t id, void *arg);

/**
 * @brief Initialize all GPIOs of the board to their default direction and level.
 * [pre-RTOS] or [task], once at start-up (not thread-safe against itself). Calling it again returns BSP_OK.
 * @return BSP_OK
 */
bsp_status_t bsp_gpio_init(void);

/**
 * @brief Drive an output.
 * [task] Thread-safe, non-blocking.
 * @param id     output GPIO
 * @param level  true = active (the board defines whether active is high or low on the pin)
 * @return BSP_OK
 * @return BSP_ERR_PARAM          unknown id, or id is an input
 * @return BSP_ERR_STATE          bsp_gpio_init() not called
 * @return BSP_ERR_NOT_SUPPORTED  id not present on this board
 */
bsp_status_t bsp_gpio_write(bsp_gpio_id_t id, bool level);

/**
 * @brief Read the pad state (input, or read back of an output); *level = true when active.
 * [task] Thread-safe, non-blocking.
 * @return BSP_OK, BSP_ERR_PARAM, BSP_ERR_STATE, BSP_ERR_NOT_SUPPORTED
 */
bsp_status_t bsp_gpio_read(bsp_gpio_id_t id, bool *level);

/**
 * @brief Enable an edge interrupt on an input and register its callback (NULL: disable).
 * [task] Thread-safe.
 * @return BSP_OK, BSP_ERR_PARAM, BSP_ERR_STATE, BSP_ERR_NOT_SUPPORTED
 */
bsp_status_t bsp_gpio_set_callback(bsp_gpio_id_t id, bsp_gpio_edge_t edge, bsp_gpio_callback_t cb, void *arg);

#ifdef __cplusplus
}
#endif

#endif /* BSP_GPIO_H_ */
