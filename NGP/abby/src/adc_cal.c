#include "config.h"
#include "dataflash.h"
#include "gauge.h"
#include "i2c.h"
#include "rom_api.h"
#include "scheduler.h"
#include "sfr.h"

/*
 * ADC & Coulomb Counter Hardware Sampling, Calibration State Machine,
 * Polynomial Linearization, and Linear Regression Filtering.
 */

volatile uint16_t g_cal_adc_raw[9];

typedef struct __attribute__((packed)) {
    int16_t  count;
    int16_t  last_x;
    int16_t  last_y;
    int32_t  accum_x;
    int32_t  accum_y;
} linreg_state_t;

static volatile uint8_t *cal_bytes(void)
{
    return (volatile uint8_t *)&g_std_cmd_regs;
}

static uint16_t mul_u8_to_u16(uint8_t hi, uint8_t lo)
{
    return (uint16_t)(((uint16_t)hi << 8) | lo);
}

static int16_t adc_q15_mul_round(int16_t a, int16_t b)
{
    int32_t prod = (int32_t)a * (int32_t)b;
    prod += 0x4000L;
    return (int16_t)(prod >> 15);
}

static int16_t adc_eval_poly(const volatile int16_t *coeffs, int16_t x, uint16_t order)
{
    int16_t acc = coeffs[0];
    uint16_t i;

    for (i = 0U; i < order; i++) {
        acc = (int16_t)(adc_q15_mul_round(acc, x) + coeffs[i + 1U]);
    }
    return acc;
}

static void adc_avg_accum(volatile int32_t *sum_ptr, uint16_t count)
{
    int32_t val = *sum_ptr;
    int32_t rounded;
    int32_t rem;

    if (val < 0L) {
        val -= (int32_t)(count >> 1);
    } else {
        val += (int32_t)(count >> 1);
    }
    rem = val / (int32_t)count;
    rounded = rem;
    *sum_ptr = rounded;
}

static int32_t adc_sample_loop(uint8_t mux, uint16_t count)
{
    int32_t sum = 0L;
    uint16_t i;

    if (mux != 0U) {
        SFR_ADC_CTRL = mux;
        for (i = 0U; i < count; i++) {
            uint16_t v;
            uint8_t saved = irq_disable_save();
            (void)saved;
            SFR_IRQ_EN |= IRQ_BIT_ADC;
            sched_yield();
            v = mul_u8_to_u16(g_cc_isr_sample_buf[0], g_cc_isr_sample_buf[1]);
            sum += (int32_t)(int16_t)v;
        }
    } else {
        uint8_t cc_mode = (uint8_t)(g_cc_hw_cfg | CC_CTRL_ENABLE);
        g_adc_cc_irq_state = 0U;
        SFR_CC_CTRL = cc_mode;
        for (i = 0U; i < count; i++) {
            uint16_t cc;
            uint8_t saved = irq_disable_save();
            (void)saved;
            SFR_IRQ_EN |= IRQ_BIT_CC;
            sched_yield();
            cc = mul_u8_to_u16(g_adc_sample_rdy, g_adc_isr_accum[0]);
            sum += (int32_t)(int16_t)cc;
        }
    }
    return sum;
}

static int32_t adc_discard_and_sample(uint8_t mux, bool discard_three, uint16_t count)
{
    int32_t sum = 0L;
    uint16_t i;

    if (discard_three) {
        g_adc_cc_irq_state = 0x30U;
        SFR_CC_CTRL = (uint8_t)(g_cc_hw_cfg | CC_CTRL_ENABLE | 0x30U);
        for (i = 0U; i < 3U; i++) {
            uint8_t saved = irq_disable_save();
            (void)saved;
            SFR_IRQ_EN |= IRQ_BIT_CC;
            sched_yield();
        }
        g_adc_cc_irq_state = 0U;
        SFR_CC_CTRL = (uint8_t)(g_cc_hw_cfg | CC_CTRL_ENABLE);
    } else {
        g_adc_cc_irq_state = 0U;
        SFR_CC_CTRL = (uint8_t)(g_cc_hw_cfg | CC_CTRL_ENABLE | mux);
    }

    for (i = 0U; i < count; i++) {
        uint8_t saved = irq_disable_save();
        (void)saved;
        SFR_IRQ_EN |= IRQ_BIT_CC;
        sched_yield();
        sum += (int32_t)(int16_t)mul_u8_to_u16(g_adc_sample_rdy, g_adc_isr_accum[0]);
    }
    return sum;
}

static int32_t adc_cc_cal_sample_n(uint16_t count)
{
    int32_t sum = 0L;

    while (count-- != 0U) {
        int16_t sample;
        sched_yield();
        sample = (int16_t)mul_u8_to_u16(g_cc_isr_sample_buf[2], g_cc_isr_sample_buf[3]);
        sum += (int32_t)sample;
    }
    SFR_ADC_CTRL = ADC_MUX_OFF;
    return sum;
}

static int16_t cal_temp_eval(int16_t raw_adc, bool ext_sensor)
{
    int16_t temp_k;

    if (!ext_sensor) {
        if (raw_adc < DF_TEMP_MODEL->int_extra[0]) {
            temp_k = DF_TEMP_MODEL->int_extra[1];
        } else {
            temp_k = rom_poly_eval_s16((const int16_t *)DF_TEMP_MODEL->int_coeff_a, raw_adc, 4U);
        }
        temp_k += (int16_t)DF_CAL->int_temp_offset;
        return temp_k;
    }

    {
        int16_t denom = (int16_t)(DF_TEMP_MODEL->int_coeff_a[0] - raw_adc);
        int16_t scale_base = (int16_t)(((int16_t)DF_TEMP_MODEL->ext_r0 << 1) - 0x4000);
        (void)scale_base;
        int16_t x = rom_muldiv_s16((int16_t)(raw_adc - DF_TEMP_MODEL->int_coeff_a[1]),
                                   0x4000, denom);
        int16_t r_poly = adc_eval_poly(DF_TEMP_MODEL->ext_coeff_a, x, 5U);
        int16_t r_scaled = rom_muldiv_s16(r_poly, x, 0x4000);
        temp_k = adc_eval_poly(DF_TEMP_MODEL->ext_coeff_b, r_scaled, 4U);
        temp_k += (int16_t)DF_CAL->ext_temp_offset;
    }
    return temp_k;
}

static bool cal_accum_round_div(volatile int32_t *sum_ptr, uint16_t n)
{
    int32_t div_scale = (int32_t)read_be16(&DF_CAL_CURR->raw[6]);
    int32_t val = *sum_ptr;

    if ((uint32_t)(val + 0x7ffeL) > 0x0000fffcUL) {
        return false;
    }
    val *= div_scale;
    if (val < 0L) {
        val -= (int32_t)(n >> 1);
    } else {
        val += (int32_t)(n >> 1);
    }
    val /= (int32_t)n;
    *sum_ptr = val;
    return (val >= -32768L && val <= 32767L);
}

static void cal_store_cc_gain_delta(f4_real_t cc_gain, volatile uint8_t *dst)
{
    union {
        f4_real_t d;
        uint8_t b[4];
    } u;
    uint8_t i;

    u.d = cc_gain;
    for (i = 0U; i < 4U; i++) {
        dst[i] = u.b[i];
    }
    u.d = cc_gain * 1193046.5;
    for (i = 0U; i < 4U; i++) {
        dst[4U + i] = u.b[i];
    }
}

static bool cal_stage_cc_offset(uint16_t mask)
{
    (void)mask;
    uint16_t n = (uint16_t)(DF_CAL_CFG->cc_gain_min_mv & 0xffffU);
    int32_t sum;
    int16_t off;

    SFR_CC_MODE |= CC_MODE_CAL_SHORT;
    sum = adc_discard_and_sample(3U, true, n);
    SFR_CC_MODE &= (uint8_t)~CC_MODE_CAL_SHORT;
    adc_avg_accum(&sum, n);

    if ((int32_t)sum >= -32768L && (int32_t)sum <= 32767L) {
        int16_t raw_off = (int16_t)sum;
        off = (int16_t)(read_be16(&cal_bytes()[0x21]) - raw_off);
        write_be16((void *)&cal_bytes()[0x1e], (uint16_t)off);
        return true;
    }
    return false;
}

static bool cal_stage_board_offset(uint16_t mask)
{
    bool is_internal = (mask == 0x0008U);
    uint16_t n = (uint16_t)DF_CAL_CFG->cc_gain_max_mv;
    int32_t sum;
    uint8_t mux = is_internal ? 0x05U : 0x42U;
    uint16_t gpio_bit = is_internal ? 0U : 0x0100U;
    int16_t off;
    uint8_t temp_idx = is_internal ? 0U : 1U;
    int16_t measured;
    int16_t err;

    if (gpio_bit != 0U) {
        SFR_GPIO_BIAS |= GPIO_BIT_BIAS;
        SFR_TS_PULLUP |= GPIO_BIT_BIAS;
    }

    sum = adc_discard_and_sample(mux, true, n);
    adc_avg_accum(&sum, n);
    off = (int16_t)(read_be16(&cal_bytes()[0x21]) - sum);

    if (gpio_bit != 0U) {
        SFR_TS_PULLUP &= (uint8_t)~GPIO_BIT_BIAS;
    }

    measured = cal_temp_eval((int16_t)off, !is_internal);
    measured -= (int16_t)read_be16(&cal_bytes()[0x0c]);
    err = (int16_t)(DF_CAL->board_offset + measured);
    if (err >= -128 && err <= 127) {
        cal_bytes()[0x10U + temp_idx] = (uint8_t)(int8_t)err;
        return true;
    }
    return false;
}

static bool cal_stage_vcell(uint16_t mask)
{
    (void)mask;
    uint16_t n = (uint16_t)(DF_CAL_CFG->volt_cal_min_mv / 1000);
    int32_t sum;
    int32_t v;

    SFR_ADC_CTRL = ADC_MUX_VCELL;
    sum = adc_cc_cal_sample_n(n);
    v = adc_sample_loop(ADC_MUX_VCELL, n);
    adc_avg_accum(&v, n);

    v = (int32_t)read_be16(&cal_bytes()[0x21]) - v;
    if ((int32_t)v < -32768L || (int32_t)v > 32767L) {
        return false;
    }

    if ((int16_t)v <= (int16_t)g_adc_vcell_trim[1]) {
        v = (int32_t)rom_q16_mul_s16((int16_t)g_adc_vcell_trim[1], (int16_t)v);
    } else {
        v = (int32_t)g_adc_vcell_trim[0] +
            (int32_t)rom_q16_mul_s16((int16_t)(g_adc_vcell_trim[2] - g_adc_vcell_trim[0]),
                                     (int16_t)((int16_t)v - (int16_t)g_adc_vcell_trim[1]));
    }
    (void)sum;
    write_be16((void *)&cal_bytes()[0x1e], (uint16_t)v);
    return true;
}

static bool cal_stage_temp(uint16_t mask)
{
    (void)mask;
    uint16_t n = (uint16_t)(DF_CAL_CFG->temp_cal_delay_ms / 1000U);
    int32_t sum;

    SFR_ADC_CTRL = ADC_MUX_TEMP;
    sum = adc_cc_cal_sample_n(n);
    if (!cal_accum_round_div(&sum, n)) {
        return false;
    }

    {
        int16_t temp = (int16_t)sum;
        int16_t delta = (int16_t)(temp - (int16_t)read_be16(&cal_bytes()[0x17]));
        if (delta >= -128 && delta <= 127) {
            cal_bytes()[0x1b] = (uint8_t)(int8_t)delta;
            return true;
        }
    }
    return false;
}

static bool cal_stage_cc_gain_delta(uint16_t mask)
{
    (void)mask;
    uint16_t n = (uint16_t)(DF_CAL_CFG->adc_cal_delay_ms / 1000U);
    uint16_t ref_curr_word = read_be16(&cal_bytes()[0x08]);
    int32_t sum;
    f4_real_t raw_avg;
    f4_real_t offset_f4;
    f4_real_t gain_f4;

    if (ref_curr_word == 0U) {
        return true;
    }

    SFR_ADC_CTRL = ADC_MUX_TEMP;
    sum = adc_cc_cal_sample_n(n);

    raw_avg = (f4_real_t)sum / (f4_real_t)n;
    {
        int16_t off_total = (int16_t)((int16_t)(int8_t)cal_bytes()[0x1b] +
                                      (int16_t)read_be16(&cal_bytes()[0x17]));
        offset_f4 = (f4_real_t)off_total / (f4_real_t)(int16_t)read_be16(&DF_CAL_CURR->raw[6]);
    }
    raw_avg -= offset_f4;
    gain_f4 = (f4_real_t)(int16_t)ref_curr_word / (-raw_avg);
    cal_store_cc_gain_delta(gain_f4, &cal_bytes()[0x11]);
    return true;
}

static bool cal_stage_raw_cc(uint16_t mask)
{
    (void)mask;
    SFR_ADC_CTRL = ADC_MUX_TEMP;
    (void)adc_cc_cal_sample_n(1U);
    return true;
}

static void cal_run_stage(uint16_t req_mask)
{
    uint16_t cur_mask = req_mask;

    for (;;) {
        uint8_t saved = irq_disable_save();
        (void)saved;
        while ((read_be16(&cal_bytes()[2]) & cur_mask) == 0U) {
            sched_yield();
            (void)irq_disable_save();
        }

        {
            uint16_t active = read_be16(&cal_bytes()[4]) | cur_mask;
            uint16_t done = (uint16_t)(read_be16(&cal_bytes()[6]) & (uint16_t)~cur_mask);
            bool ok = true;

            write_be16((void *)&cal_bytes()[4], active);
            write_be16((void *)&cal_bytes()[6], done);
            irq_restore(0x20U);

            if ((cur_mask & 0x0001U) != 0U) {
                ok = cal_stage_vcell(cur_mask);
            } else if ((cur_mask & 0x0002U) != 0U) {
                ok = cal_stage_temp(cur_mask);
            } else if ((cur_mask & 0x0004U) != 0U) {
                ok = cal_stage_cc_offset(cur_mask);
            } else if ((cur_mask & 0x0038U) != 0U) {
                ok = cal_stage_board_offset(cur_mask);
            } else if ((cur_mask & 0x4000U) != 0U) {
                ok = cal_stage_raw_cc(cur_mask);
            } else if ((cur_mask & 0x0040U) != 0U) {
                ok = cal_stage_cc_gain_delta(cur_mask);
            } else if ((cur_mask & 0x8000U) != 0U) {
                ok = true;
            }

            if (!ok) {
                atomic_or_u8(&cal_bytes()[6], (uint8_t)(cur_mask >> 8));
                atomic_or_u8(&cal_bytes()[7], (uint8_t)(cur_mask & 0xffU));
            }
            (void)irq_disable_save();
            write_be16((void *)&cal_bytes()[2],
                       (uint16_t)(read_be16(&cal_bytes()[2]) & (uint16_t)~(cur_mask | 0xc000U)));
            write_be16((void *)&cal_bytes()[4],
                       (uint16_t)(read_be16(&cal_bytes()[4]) & (uint16_t)~cur_mask));
            if (read_be16(&cal_bytes()[0x1f]) == 0U && read_be16(&DF_CAL_CFG->board_cal_v) != 0U) {
                hw_enter_safe_idle();
                return;
            }
            irq_restore(0x20U);
        }

        cur_mask <<= 1;
        if (cur_mask == 0U) {
            cur_mask = 1U;
        }
    }
}

void cal_load_v_trim(void)
{
    uint8_t i;

    for (i = 0U; i < 3U; i++) {
        g_adc_vcell_trim[i] = rom_read_trim_word((uint8_t)(0x10U + i));
    }
    cal_run_stage(0x0001U);
}

void cal_irq_task_entry(void)
{
    comm_irq_enable_mask(0x08U);
    cal_run_stage(DF_ADDR_BOARD_CAL_V);
}

void adc_start_conversion(uint8_t mux)
{
    g_adc_cc_irq_state = 0U;
    SFR_CC_CTRL = (uint8_t)(mux | 0x80U | g_cc_hw_cfg);
}

int16_t adc_cal_apply_v(int16_t raw_v)
{
    return cal_temp_eval(raw_v, false);
}

int16_t math_linear_interp_pts(int16_t x, int16_t x0, int16_t x1, int16_t y0, int16_t y1)
{
    return (int16_t)(y0 + rom_muldiv_s16((int16_t)(y1 - y0), (int16_t)(x - x0), (int16_t)(x1 - x0)));
}

static linreg_state_t g_linreg_state;

void math_linreg_update(int16_t x, int16_t y)
{
    linreg_state_t *st = &g_linreg_state;
    int16_t dx = (int16_t)(x - st->last_x);
    int16_t dy = (int16_t)(y - st->last_y);
    int32_t n = (int32_t)st->count;
    int32_t n1 = n + 1L;

    st->accum_x += (((int32_t)dx * dx) * n) / n1;
    st->accum_y += (((int32_t)dx * dy) * n) / n1;
    st->count = (int16_t)(st->count + 1);
    st->last_x = (int16_t)(st->last_x + dx / st->count);
    st->last_y = (int16_t)(st->last_y + dy / st->count);
}

void math_linreg_eval(int16_t *out_slope, int16_t *out_intercept)
{
    linreg_state_t *st = &g_linreg_state;
    int16_t slope;

    if (st->accum_x == 0L) {
        slope = st->last_y;
    } else {
        int16_t x_val = *out_slope;
        slope = (int16_t)((int16_t)(((f4_real_t)st->accum_y *
                                     (f4_real_t)(x_val - st->last_x)) /
                                    (f4_real_t)st->accum_x) + st->last_y);
    }
    *out_intercept = slope;
}

void math_linreg_reset(void)
{
    linreg_state_t *st = &g_linreg_state;
    st->count = 0;
    st->last_x = 0;
    st->last_y = 0;
    st->accum_x = 0L;
    st->accum_y = 0L;
}

int16_t math_muldiv_1000(int16_t a, int16_t b)
{
    int32_t p = (int32_t)a * (int32_t)b;
    p = (p + 500L) / 1000L;
    return (int16_t)p;
}

uint16_t math_clamp_pct_u16(uint16_t num, uint16_t den)
{
    uint32_t scaled;

    if (num >= den) {
        return 100U;
    }
    scaled = ((uint32_t)num * 100UL) + ((uint32_t)den - 1UL);
    return (uint16_t)(scaled / (uint32_t)den);
}

int16_t math_calc_power_mw(int16_t mv, int16_t ma)
{
    return (int16_t)(((int32_t)(uint16_t)mv * (int32_t)(int16_t)ma + 500L) / 1000L);
}

int16_t math_clamp_sub_s16(int16_t a, int16_t b)
{
    int16_t d = (int16_t)(a - b);
    return (d < 0) ? 0 : d;
}

bool math_decr_timer_u16(volatile uint16_t *tmr, uint16_t step)
{
    (void)step;
    uint16_t v = *tmr;
    if (v != 0xffffU) {
        *tmr = (uint16_t)(v + 1U);
    }
    return false;
}

bool math_cmp_hyst_s16(int16_t val, int16_t thresh, int16_t hys, bool currently_set)
{
    (void)currently_set;
    if (val <= hys && val >= thresh) {
        return true;
    }
    return false;
}
