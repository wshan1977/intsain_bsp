/*
 * Checklist 18: Timer / PWM (CTIMER2 on FRO0, MIMXRT700-EVK)
 *
 *   1. Counter rate: CTIMER2 counts for 1000 ms (FreeRTOS tick, crystal based); the count must
 *      match CLOCK_GetCTimerClkFreq(2) within 2 % (FRO0 vs crystal).
 *   2. Match interrupt: match every 1 ms with counter reset; 1000 +/- 2 % interrupts in 1000 ms.
 *   3. PWM: 1 kHz on CTIMER2_MAT0 = P0_17 (LED_BLUE) at duty 10/50/90 %. For each duty:
 *      - period match (MR3) events in 500 ms = 500 +/- 2 %  -> PWM frequency
 *      - pulse match (MR0) events = period events (+/- 1)   -> one edge every period
 *      - duty computed from MR0/MR3 read back = setting (+/- 1 %)
 *      The operator sees LED_BLUE brightness change with the duty.
 *
 * The pad level cannot be read through GPIO while P0_17 is in CTIMER function (always reads 0),
 * so the waveform itself is checked by eye (LED) or with a scope on P0_17.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_ctimer.h"
#include "fsl_iopctl.h"
#include "board.h"
#include "test_shell.h"

#define PWM_CTIMER        CTIMER2
#define PWM_CTIMER_INDEX  (2U)
#define PWM_RATE_MS       (1000U)
#define PWM_RATE_TOL_PCT  (2U)
#define PWM_MATCH_HZ      (1000U)
#define PWM_MATCH_TOL     (20U) /* 2 % of 1000 */
#define PWM_FREQ_HZ       (1000U)
#define PWM_RUN_MS        (500U) /* per duty step; also the time the LED shows it */
#define PWM_EVENTS        ((PWM_FREQ_HZ * PWM_RUN_MS) / 1000U)
#define PWM_EVENTS_TOL    (PWM_EVENTS / 50U) /* 2 % */
#define PWM_PIN           BOARD_LED_BLUE_GPIO_PIN /* P0_17, FUNC4 = CTIMER2_MAT0 */
#define PWM_PIN_CONFIG    (IOPCTL_FUNC4 | IOPCTL_DRIVE_100OHM)
#define PWM_PULSE_CH      kCTIMER_Match_0
#define PWM_PERIOD_CH     kCTIMER_Match_3

static volatile uint32_t s_match_count;  /* step 2: any match */
static volatile uint32_t s_pulse_count;  /* step 3: MR0 */
static volatile uint32_t s_period_count; /* step 3: MR3 */

static void pwm_callback(uint32_t flags)
{
    s_match_count++;
    if ((flags & CTIMER_IR_MR0INT_MASK) != 0U)
    {
        s_pulse_count++;
    }
    if ((flags & CTIMER_IR_MR3INT_MASK) != 0U)
    {
        s_period_count++;
    }
}

static ctimer_callback_t s_cb = pwm_callback;

static uint32_t pwm_clk_hz(void)
{
    return CLOCK_GetCTimerClkFreq(PWM_CTIMER_INDEX);
}

static void pwm_timer_init(void)
{
    ctimer_config_t config;

    CLOCK_AttachClk(kFRO0_DIV1_to_CTIMER2);
    CLOCK_SetClkDiv(kCLOCK_DivCtimer2Clk, 1U);
    CTIMER_GetDefaultConfig(&config);
    CTIMER_Init(PWM_CTIMER, &config);
    CTIMER_RegisterCallBack(PWM_CTIMER, &s_cb, kCTIMER_SingleCallback);
}

static bool pwm_check_rate(void)
{
    uint32_t c0, c1, hz, expected, tol, count;

    pwm_timer_init(); /* attaches the clock: read the frequency after this */
    hz       = pwm_clk_hz();
    expected = (uint32_t)(((uint64_t)hz * PWM_RATE_MS) / 1000U);
    tol      = (expected / 100U) * PWM_RATE_TOL_PCT;

    CTIMER_StartTimer(PWM_CTIMER);
    c0 = CTIMER_GetTimerCountValue(PWM_CTIMER);
    vTaskDelay(pdMS_TO_TICKS(PWM_RATE_MS));
    c1 = CTIMER_GetTimerCountValue(PWM_CTIMER);
    CTIMER_StopTimer(PWM_CTIMER);
    count = c1 - c0;

    PRINTF("CTIMER2 clock   : %u Hz\r\n", hz);
    PRINTF("count in %u ms : %u (expected %u +/- %u)\r\n", PWM_RATE_MS, count, expected, tol);
    return (hz != 0U) && (count >= expected - tol) && (count <= expected + tol);
}

static bool pwm_check_match_interrupt(void)
{
    ctimer_match_config_t match = {
        .matchValue         = 0U,
        .enableCounterReset = true,
        .enableCounterStop  = false,
        .outControl         = kCTIMER_Output_NoAction,
        .outPinInitState    = false,
        .enableInterrupt    = true,
    };
    uint32_t count;

    pwm_timer_init();
    match.matchValue = (pwm_clk_hz() / PWM_MATCH_HZ) - 1U;
    CTIMER_SetupMatch(PWM_CTIMER, kCTIMER_Match_1, &match);
    EnableIRQ(CTIMER2_IRQn);

    s_match_count = 0;
    CTIMER_StartTimer(PWM_CTIMER);
    vTaskDelay(pdMS_TO_TICKS(1000U));
    CTIMER_StopTimer(PWM_CTIMER);
    count = s_match_count;
    DisableIRQ(CTIMER2_IRQn);
    CTIMER_Deinit(PWM_CTIMER);

    PRINTF("1 ms match IRQ  : %u in 1000 ms (expected %u +/- %u)\r\n", count, PWM_MATCH_HZ, PWM_MATCH_TOL);
    return (count >= PWM_MATCH_HZ - PWM_MATCH_TOL) && (count <= PWM_MATCH_HZ + PWM_MATCH_TOL);
}

static bool pwm_check_output(void)
{
    static const uint8_t duties[] = {10U, 50U, 90U};
    uint32_t period;
    bool ok = true;

    IOPCTL_PinMuxSet(0U, PWM_PIN, PWM_PIN_CONFIG);
    pwm_timer_init();
    period = (pwm_clk_hz() / PWM_FREQ_HZ) - 1U;

    PRINTF("PWM             : %u Hz on P0_17 (LED_BLUE), %u ms per step\r\n", PWM_FREQ_HZ, PWM_RUN_MS);
    PRINTF(">>> LED_BLUE should go dim -> medium -> bright\r\n");
    for (uint32_t i = 0; i < sizeof(duties); i++)
    {
        /* CTIMER PWM output is low until the pulse match, high after it */
        uint32_t pulse = (uint32_t)(((uint64_t)period * (100U - duties[i])) / 100U);
        uint32_t mr_pulse, mr_period, duty_permille, pulses, periods;
        bool step_ok;

        CTIMER_StopTimer(PWM_CTIMER);
        CTIMER_Reset(PWM_CTIMER);
        (void)CTIMER_SetupPwmPeriod(PWM_CTIMER, PWM_PERIOD_CH, PWM_PULSE_CH, period, pulse, true);
        PWM_CTIMER->MCR |= CTIMER_MCR_MR3I_MASK; /* also count period matches */

        s_pulse_count  = 0;
        s_period_count = 0;
        CTIMER_StartTimer(PWM_CTIMER);
        vTaskDelay(pdMS_TO_TICKS(PWM_RUN_MS));
        pulses  = s_pulse_count;
        periods = s_period_count;

        mr_pulse      = PWM_CTIMER->MR[PWM_PULSE_CH];
        mr_period     = PWM_CTIMER->MR[PWM_PERIOD_CH];
        duty_permille = (uint32_t)(((uint64_t)(mr_period - mr_pulse) * 1000U) / mr_period);

        step_ok = (periods >= PWM_EVENTS - PWM_EVENTS_TOL) && (periods <= PWM_EVENTS + PWM_EVENTS_TOL) &&
                  (pulses + 1U >= periods) && (pulses <= periods + 1U) &&
                  (duty_permille + 10U >= duties[i] * 10U) && (duty_permille <= duties[i] * 10U + 10U);
        PRINTF("  duty %u %%      : periods %u, pulses %u, MR duty %u.%u %% %s\r\n", duties[i], periods, pulses,
               duty_permille / 10U, duty_permille % 10U, step_ok ? "OK" : "FAIL");
        ok = ok && step_ok;
    }

    CTIMER_StopTimer(PWM_CTIMER);
    DisableIRQ(CTIMER2_IRQn);
    CTIMER_Deinit(PWM_CTIMER);
    /* Give P0_17 back to GPIO (bsp_gpio LED_STATUS on the EVK), same pin_mux as boards/.../bsp_board_gpio.c */
    IOPCTL_PinMuxSet(0U, PWM_PIN, IOPCTL_FUNC0 | IOPCTL_INBUF_EN | IOPCTL_DRIVE_100OHM);
    PRINTF("(expected per step: periods %u +/- %u, pulses = periods)\r\n", PWM_EVENTS, PWM_EVENTS_TOL);
    return ok;
}

test_result_t test_pwm(void)
{
    bool ok;

    ok = pwm_check_rate();
    ok = pwm_check_match_interrupt() && ok;
    ok = pwm_check_output() && ok;
    return ok ? TEST_PASS : TEST_FAIL;
}
