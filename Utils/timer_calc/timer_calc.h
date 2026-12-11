/**
 * @file    timer_calc.h
 * @brief   Prescaler / auto-reload calculation for 16-bit STM32 timers
 *          (pure arithmetic, no hardware access, unit-tested on the host).
 *
 * Update-event period of a timer counting up:
 *     T = (PSC + 1) * (ARR + 1) / f_timer
 * PSC and ARR are 16-bit (0..65535). The smallest prescaler whose divider
 * splits the period into an exact whole number of counts is chosen (no
 * drift); if none exists nearby, the smallest prescaler that keeps ARR in
 * 16 bits is used (finest resolution, error < one prescaled tick).
 */
#ifndef TIMER_CALC_H
#define TIMER_CALC_H

#include <stdint.h>
#include "fw_status.h"

#define TIMER_CALC_REG_MAX      0xFFFFUL
#define TIMER_CALC_EXACT_SEARCH 4096U   /* dividers tried above the minimum */

typedef struct
{
    uint16_t psc;               /**< Value for TIMx_PSC.                 */
    uint16_t arr;               /**< Value for TIMx_ARR.                 */
    uint32_t actual_period_us;  /**< Period actually produced (rounded down to whole us). */
    uint8_t  exact;             /**< 1 if the requested period is met exactly. */
} timer_calc_result_t;

/**
 * @brief  Compute PSC/ARR for an update event every @p period_us.
 * @param  timer_clk_hz  Timer input clock (see rcc_get_timer_clk_hz()).
 * @return FW_ERR_PARAM if out of range (too short: < 2 timer ticks;
 *         too long: needs PSC > 65535) or arguments are zero.
 */
fw_status_t timer_calc_period(uint32_t timer_clk_hz, uint32_t period_us, timer_calc_result_t *out);

#endif /* TIMER_CALC_H */
