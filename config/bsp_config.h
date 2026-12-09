/*
 * L-100 BSP: settings the customer may adjust (docs/bsp_api_rules.md, section "config")
 *
 * Each value has a default; change it here, not in bsp/ sources.
 */

#ifndef BSP_CONFIG_H_
#define BSP_CONFIG_H_

/* Logs at this level and above go to the log hook (bsp_set_log_hook). BSP_LOG_NONE .. BSP_LOG_DEBUG */
#ifndef BSP_CONFIG_LOG_LEVEL
#define BSP_CONFIG_LOG_LEVEL BSP_LOG_WARN
#endif

/* NVIC priority of GPIO edge interrupts. Must be >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (2)
 * because callbacks may use FreeRTOS *FromISR() functions. */
#ifndef BSP_CONFIG_GPIO_IRQ_PRIORITY
#define BSP_CONFIG_GPIO_IRQ_PRIORITY 3U
#endif

/* NVIC priority of the RTC alarm interrupt (same rule as the GPIO priority) */
#ifndef BSP_CONFIG_RTC_IRQ_PRIORITY
#define BSP_CONFIG_RTC_IRQ_PRIORITY 3U
#endif

#endif /* BSP_CONFIG_H_ */
