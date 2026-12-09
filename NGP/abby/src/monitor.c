#include "config.h"
#include "dataflash.h"
#include "gauge.h"
#include "i2c.h"
#include "rom_api.h"
#include "scheduler.h"
#include "sfr.h"

/*
 * Battery Detection, Hardware Monitoring (Voltage/Temperature/CC ADC),
 * Thermal/Voltage Safety Protection, and Sleep/Hibernate Power Management.
 */

volatile uint8_t   g_wake_debounce_cnt;
volatile uint8_t   g_sleep_delay_tmr;
volatile uint8_t   g_gauge_state_bits;
volatile int32_t   g_passed_charge_q;
volatile uint8_t   g_batt_init_done;
volatile uint8_t   g_ocv_settle_tmr;
volatile uint8_t   g_relax_flag;
volatile int16_t   g_sleep_cc_snapshot;
volatile uint16_t  g_relax_timer_s;
volatile uint8_t   g_hysteresis_cnt;
volatile f4_real_t g_cc_avg_accum;
volatile uint16_t  g_cc_avg_cnt;
volatile uint8_t   g_ext_temp_raw;
volatile uint8_t   g_sleep_wake_state;
volatile f4_real_t g_cc_main_accum;
volatile uint8_t   g_chg_dsg_state;
volatile int16_t   g_auto_cc_offset;
volatile uint16_t  g_cc_sample_cnt;
volatile int16_t   g_filt_avg_current;
volatile int16_t   g_filt_avg_power;
volatile uint8_t   g_safety_ot_latch;
volatile uint8_t   g_safety_vt_latch;

static volatile uint8_t   g_sleep_entering_flag;
static volatile uint8_t   g_hib_pending_flag;
static volatile uint8_t   g_hib_voltage_cnt;
static volatile uint8_t   g_sleep_delay_cnt;
static volatile int16_t   g_cc_last_raw_ma;
static volatile int32_t   g_cc_accum_q16;
static volatile int16_t   g_cc_frac_rem;
static volatile uint16_t  g_cc_passed_u16;
static volatile uint16_t  g_iir_volt_mv;
static volatile int16_t   g_iir_curr_ma;
static volatile uint16_t  g_temp_ext_dk;
static volatile uint16_t  g_temp_int_dk;
static volatile uint16_t  g_volt_raw_mv;
static volatile int32_t   g_adc_vcell_accum;
static volatile int16_t   g_autocal_offset_accum;
static volatile uint16_t  g_ocv_trim_scale;
static volatile uint8_t   g_prot_counters[8];
static volatile uint8_t   g_prot_counter_idx;

typedef struct {
    int16_t  filter_coeff;
    int16_t  prev_val;
    int32_t  accum;
} iir_filter_state_t;

static iir_filter_state_t g_volt_iir;
static iir_filter_state_t g_curr_iir;
static iir_filter_state_t g_power_iir;

static int16_t monitor_iir_step(iir_filter_state_t *f, int16_t raw, uint16_t period, uint16_t max_period)
{
    int32_t delta;

    (void)max_period;
    if (f->accum == 0L && f->prev_val == 0) {
        f->prev_val = raw;
        return raw;
    }
    delta = (int32_t)(raw - f->prev_val);
    f->accum += (delta * (int32_t)f->filter_coeff);
    f->prev_val = (int16_t)(f->prev_val + (int16_t)(f->accum / (int32_t)period));
    f->accum %= (int32_t)period;
    return f->prev_val;
}

static uint16_t monitor_avg_current_to_power(int16_t current_ma)
{
    return (uint16_t)math_calc_power_mw((int16_t)g_std_cmd_regs.voltage, current_ma);
}

static void monitor_update_state_bit(bool set, uint8_t bit_mask, volatile uint8_t *dst)
{
    uint8_t saved = irq_disable_save();

    if (set) {
        *dst |= bit_mask;
    } else {
        *dst &= (uint8_t)~bit_mask;
    }
    irq_restore(saved);
}

static bool monitor_debounce_step(bool cond, uint8_t limit, uint8_t idx)
{
    if (!cond || limit == 0U) {
        g_prot_counters[idx] = 0U;
        return false;
    }
    g_prot_counters[idx]++;
    if (g_prot_counters[idx] > limit) {
        g_prot_counters[idx] = 0U;
        return true;
    }
    return false;
}

static bool monitor_threshold_check(int16_t val, const volatile uint8_t *cfg_triplet, uint8_t dir)
{
    int16_t trig = (int16_t)read_be16(cfg_triplet);
    uint8_t limit = cfg_triplet[2];
    bool tripped;

    if ((dir & 0x80U) != 0U) {
        tripped = (val >= trig);
    } else {
        tripped = (val <= trig);
    }
    return monitor_debounce_step(tripped, limit, g_prot_counter_idx);
}

static void monitor_eval_safety_pair(uint8_t mask, int16_t val, const volatile uint8_t *cfg_triplet, uint8_t flags)
{
    int16_t rec = (int16_t)read_be16(cfg_triplet + 3U);

    if ((g_safety_vt_latch & mask) != 0U) {
        bool recovered = ((flags & 0x80U) != 0U) ? (val < rec) : (val > rec);
        if (recovered) {
            g_safety_vt_latch &= (uint8_t)~mask;
        }
    } else {
        bool hit = monitor_threshold_check(val, cfg_triplet, flags);
        if (hit) {
            g_safety_vt_latch |= mask;
        }
    }
    g_prot_counter_idx++;
}

static void monitor_eval_ot_pair(uint8_t mask, int16_t temp_dk, const volatile uint8_t *cfg_triplet, uint8_t flags)
{
    int16_t rec = (int16_t)read_be16(cfg_triplet + 3U);

    if ((g_safety_ot_latch & mask) != 0U) {
        bool recovered = ((flags & 0x80U) != 0U) ? (temp_dk < rec) : (temp_dk > rec);
        if (recovered) {
            g_safety_ot_latch &= (uint8_t)~mask;
        }
    } else {
        bool hit = monitor_threshold_check(temp_dk, cfg_triplet, flags);
        if (hit) {
            g_safety_ot_latch |= mask;
        }
    }
    g_prot_counter_idx++;
}

static void monitor_eval_voltage_prot(void)
{
    /* Over/under voltage checks on DF_DATA_LIMITS / safety config when active */
    monitor_eval_safety_pair(0x01U, (int16_t)g_std_cmd_regs.voltage,
                             (const volatile uint8_t *)&DF_POWER->raw[9], 0x00U);
}

static bool monitor_check_bat_det_pin(void)
{
    bool active = true;

    SFR_GPIO_CFG0 |= GPIO_BIT_BAT_GD;
    if ((SFR_GPIO_IN & GPIO_BIT_BAT_GD) != 0U) {
        active = false;
    }
    SFR_GPIO_CFG0 &= (uint8_t)~GPIO_BIT_BAT_GD;
    return active;
}

static bool monitor_check_bat_low_pin(void)
{
    bool det_hi = (DF_OP_CFG->bat_insert_cfg[0] & 0x01U) != 0U;
    bool pin_hi = (SFR_GPIO_IN & 0x01U) != 0U;

    return det_hi ? !pin_hi : pin_hi;
}

static bool monitor_is_charge_inhibit(int16_t temp_01c)
{
    int16_t hys = DF_CHG->inhibit_temp_hys;
    int16_t lo_set = DF_CHG->inhibit_temp_lo;
    int16_t hi_set = DF_CHG->inhibit_temp_hi;

    return !math_cmp_hyst_s16(temp_01c, lo_set, hi_set, false) &&
           ((temp_01c < lo_set + hys) || (temp_01c > hi_set - hys));
}

static bool monitor_update_chg_inhibit(void)
{
    int16_t temp_c = (int16_t)(g_std_cmd_regs.temperature - 2732);
    uint8_t *flags_p = (uint8_t *)&g_std_cmd_regs.flags;
    bool cur_inh = (flags_p[0] & 0x08U) != 0U;
    bool next_inh = false;
    uint8_t out_bits;

    if (cur_inh) {
        int16_t lo_rec = (int16_t)(DF_CHG->inhibit_temp_lo + DF_CHG->inhibit_temp_hys);
        int16_t hi_rec = (int16_t)(DF_CHG->inhibit_temp_hi - DF_CHG->inhibit_temp_hys);
        if (!math_cmp_hyst_s16(temp_c, lo_rec, hi_rec, cur_inh)) {
            cur_inh = false;
        }
    }

    if (monitor_is_charge_inhibit(temp_c)) {
        flags_p[1] &= (uint8_t)~0x01U;
        out_bits = 0x08U;
        next_inh = true;
    } else if (!cur_inh &&
               !math_cmp_hyst_s16(temp_c, DF_CHG_TERM->taper_voltage, DF_CHG_TERM->taper_window, false)) {
        flags_p[1] &= (uint8_t)~0x01U;
        out_bits = 0x04U;
    } else {
        out_bits = (uint8_t)(g_std_cmd_regs.flags & 0x0cU);
    }

    flags_p[0] = (uint8_t)((flags_p[0] & 0xf3U) | (out_bits & 0x0cU));
    return !next_inh;
}

static bool monitor_update_temps(void)
{
    uint16_t int_raw;
    uint16_t ext_raw;
    uint16_t mux_temp;

    SFR_ADC_CTRL = ADC_MUX_TEMP;
    {
        uint8_t saved = irq_disable_save();
        (void)saved;
        SFR_IRQ_EN |= IRQ_BIT_ADC;
        sched_yield();
        int_raw = (uint16_t)(((uint16_t)g_cc_isr_sample_buf[0] << 8) | g_cc_isr_sample_buf[1]);
        ext_raw = (uint16_t)(((uint16_t)g_cc_isr_sample_buf[2] << 8) | g_cc_isr_sample_buf[3]);
    }
    g_temp_int_dk = (uint16_t)adc_cal_apply_v((int16_t)int_raw);
    g_temp_ext_dk = (uint16_t)adc_cal_apply_v((int16_t)ext_raw);

    if ((DF_OP_CFG->op_cfg_b & 0x01U) != 0U) {
        mux_temp = (g_temp_int_dk > g_temp_ext_dk) ? g_temp_int_dk : g_temp_ext_dk;
    } else {
        mux_temp = g_temp_int_dk;
    }
    atomic_add_delta_u16(&g_std_cmd_regs.temperature, mux_temp);
    atomic_add_delta_u16(&g_std_cmd_regs.internal_temp, g_temp_int_dk);
    return true;
}

static int32_t monitor_read_vcell_accum(void)
{
    int32_t raw;

    SFR_ADC_CTRL = ADC_MUX_VCELL;
    {
        uint8_t saved = irq_disable_save();
        (void)saved;
        SFR_IRQ_EN |= IRQ_BIT_ADC;
        sched_yield();
        raw = (int32_t)(int16_t)(((uint16_t)g_cc_isr_sample_buf[0] << 8) | g_cc_isr_sample_buf[1]);
    }
    raw += 0x8000L;
    return raw;
}

static int16_t monitor_scale_vcell(int16_t raw_v)
{
    int16_t mv;

    if (raw_v < 0) {
        raw_v = 0;
    }
    if (raw_v <= (int16_t)g_adc_vcell_trim[1]) {
        mv = rom_q16_mul_s16((int16_t)g_adc_vcell_trim[1], raw_v);
    } else {
        mv = (int16_t)(g_adc_vcell_trim[0] +
                       rom_q16_mul_s16((int16_t)(g_adc_vcell_trim[2] - g_adc_vcell_trim[0]),
                                       (int16_t)(raw_v - g_adc_vcell_trim[1])));
    }
    mv = (int16_t)(mv + DF_CAL->pack_v_offset);
    return (mv < 0) ? 0 : mv;
}

static void monitor_update_protections(void)
{
    g_prot_counter_idx = 0U;

    /* Over-temperature charge/discharge & recovery */
    monitor_eval_ot_pair(0x01U, (int16_t)g_std_cmd_regs.temperature,
                         (const volatile uint8_t *)&DF_SAFETY->ot_chg_temp, 0x80U);
    monitor_eval_ot_pair(0x02U, (int16_t)g_std_cmd_regs.temperature,
                         (const volatile uint8_t *)&DF_SAFETY->ot_dsg_temp, 0x80U);
    monitor_eval_voltage_prot();

    if ((g_safety_ot_latch & 0x03U) != 0U && (g_safety_ot_latch & 0x04U) != 0U) {
        atomic_or_u8(&((uint8_t *)&g_std_cmd_regs.flags)[0], 0x08U);
    }
}

static void monitor_update_gpio_pins(void)
{
    bool set_low = ((g_safety_ot_latch & 0x01U) != 0U) ||
                   ((g_safety_vt_latch & 0x02U) != 0U);

    if ((DF_OP_CFG->op_cfg_b & 0x20U) != 0U) {
        if (set_low) {
            SFR_GPIO_OUT1 |= GPIO_BIT_BAT_LOW;
        } else {
            SFR_GPIO_OUT1 &= (uint8_t)~GPIO_BIT_BAT_LOW;
        }
    } else {
        if (set_low) {
            SFR_GPIO_BAT_LOW |= GPIO_BIT_BAT_LOW;
        } else {
            SFR_GPIO_BAT_LOW &= (uint8_t)~GPIO_BIT_BAT_LOW;
        }
    }
}

static void monitor_update_current_avg_filters(void)
{
    f4_real_t gain;
    union {
        f4_t f;
        f4_real_t d;
    } u;
    int16_t ma;
    int16_t filtered_i;
    int16_t filtered_p;

    u.f = DF_CAL->cc_gain;
    gain = u.d;
    ma = rom_round_f4_s16(g_cc_main_accum * gain);

    if ((g_hw_ctrl_flags & 0x10U) == 0U) {
        filtered_i = monitor_iir_step(&g_curr_iir, ma, 16U, 0U);
        atomic_add_delta_u16((volatile uint16_t *)&g_std_cmd_regs.avg_current, (uint16_t)filtered_i);
    }

    if (rom_abs16(ma) < (int16_t)DF_CURR_THRESH->chg_current_th) {
        ma = 0;
    }
    atomic_add_delta_u16((volatile uint16_t *)&g_std_cmd_regs.instant_current, (uint16_t)ma);

    filtered_p = (int16_t)monitor_avg_current_to_power(ma);
    atomic_add_delta_u16((volatile uint16_t *)&g_std_cmd_regs.avg_power, (uint16_t)filtered_p);

    {
        int16_t comp_i = monitor_iir_step(&g_power_iir, filtered_p, 16U, 0U);
        atomic_add_delta_u16((volatile uint16_t *)&g_std_cmd_regs.standby_current, (uint16_t)comp_i);
    }
}

static void monitor_sample_cc_step(void)
{
    int16_t raw_cc;
    int16_t corr_cc;

    if (g_sleep_entering_flag == 0U) {
        raw_cc = g_cc_last_raw_ma;
    } else {
        raw_cc = (int16_t)(((uint16_t)g_adc_sample_rdy << 8) | g_adc_isr_accum[0]);
    }
    corr_cc = (int16_t)(raw_cc - DF_CAL->cc_offset - (int16_t)DF_CAL->board_offset);
    g_cc_main_accum = (f4_real_t)corr_cc;
    g_cc_sample_cnt++;
    monitor_update_current_avg_filters();
}

static void monitor_detect_charge_state(void)
{
    int16_t i_ma = g_std_cmd_regs.avg_current;
    int16_t dsg_th = (int16_t)(-DF_CURR_THRESH->dsg_current_th);
    int16_t chg_th = DF_CURR_THRESH->chg_current_th;
    uint8_t next_state;

    if (i_ma >= chg_th) {
        next_state = 2U;
    } else if (i_ma <= dsg_th) {
        next_state = 1U;
    } else {
        next_state = 0U;
    }

    if (next_state != g_chg_dsg_state) {
        g_chg_dsg_state = next_state;
        g_hysteresis_cnt = 0U;
    } else if (g_hysteresis_cnt < 0xffU) {
        g_hysteresis_cnt++;
    }
}

static bool monitor_idle_sleep_step(void)
{
    uint16_t sleep_curr = (uint16_t)DF_POWER->sleep_current;
    uint16_t v_mv = g_std_cmd_regs.voltage;
    bool want_sleep = false;
    bool wake_req = false;

    if ((g_gauge_state_bits & 0x02U) == 0U && ((g_hw_ctrl_flags & 0x20U) == 0U)) {
        if (g_power_mode_req != 2U) {
            monitor_clear_sleep();
            sched_yield();
        }
    }

    if (g_power_mode_req == 2U) {
        uint8_t saved = irq_disable_save();
        (void)saved;
        SFR_IRQ_EN |= IRQ_BIT_COMM_RX;
        if ((SFR_IRQ_ACK & IRQ_BIT_WAKE) == 0U) {
            monitor_enter_hibernate();
            SFR_IRQ_EN &= (uint8_t)~IRQ_BIT_WAKE;
            SFR_IRQ_ACK = (uint8_t)~IRQ_BIT_WAKE;
            g_power_mode_req = 0U;
            g_batt_removed_flag = 0U;
            if (!monitor_check_bat_low_pin()) {
                g_power_mode_req |= 0x02U;
            } else {
                g_ext_temp_raw = 0U;
                atomic_and_u8(&((uint8_t *)&g_std_cmd_regs.control_status)[0], 0x40U);
            }
        }
        SFR_IRQ_ACK = (uint8_t)~IRQ_BIT_WAKE;
    }

    if ((uint16_t)rom_abs16(g_std_cmd_regs.instant_current) > sleep_curr ||
        v_mv <= read_be16(&DF_POWER->raw[9])) {
        want_sleep = false;
    } else {
        want_sleep = true;
    }

    if (want_sleep) {
        g_sleep_delay_tmr++;
        if (g_sleep_delay_tmr >= DF_POWER->raw[7]) {
            wake_req = true;
        }
    } else {
        g_sleep_delay_tmr = 0U;
    }

    if (wake_req) {
        if (monitor_update_temps() && monitor_update_chg_inhibit()) {
            monitor_update_protections();
            monitor_update_gpio_pins();
        }
    }
    return wake_req;
}

static bool monitor_measure_cycle(void)
{
    int32_t v_raw;
    int16_t v_mv;
    bool valid_temp;

    monitor_clear_sleep();
    valid_temp = monitor_update_temps();
    v_raw = monitor_read_vcell_accum();
    g_adc_vcell_accum = v_raw;
    v_mv = monitor_scale_vcell((int16_t)v_raw);
    g_volt_raw_mv = (uint16_t)v_mv;

    g_iir_volt_mv = (uint16_t)monitor_iir_step(&g_volt_iir, v_mv, 16U, 0U);
    atomic_add_delta_u16(&g_std_cmd_regs.voltage, g_iir_volt_mv);

    if (g_sleep_entering_flag != 0U) {
        if ((DF_OP_CFG->op_cfg_b & 0xc0U) == 0xc0U) {
            if (monitor_check_bat_low_pin()) {
                return true;
            }
        }
    }

    monitor_update_protections();
    monitor_update_gpio_pins();
    if (valid_temp) {
        (void)monitor_update_chg_inhibit();
    }

    if ((g_sys_flags & 0x60U) != 0U && g_rtos_idle_pending != 0U) {
        if (monitor_check_bat_det_pin()) {
            SFR_GPIO_BAT_LOW |= 0x02U;
            g_rtos_idle_pending = 0U;
        }
    }
    return false;
}

void batt_detect_idle_task(void)
{
    g_batt_removed_flag = 0U;
    for (;;) {
        sched_yield();
        if (g_power_mode_req == 2U) {
            monitor_enter_hibernate();
            g_batt_removed_flag = 1U;
            sched_wake_task(TASK_MONITOR);
        } else if (g_hib_pending_flag != 0U) {
            monitor_clear_sleep();
            g_power_mode_req = 0U;
        }
    }
}

void monitor_main_task(void)
{
    uint8_t i;

    g_sleep_entering_flag = 0U;
    g_hib_pending_flag = 0U;
    g_hib_voltage_cnt = 0U;
    g_sleep_delay_cnt = 0U;

    monitor_reset_cc_accums();
    if (g_reset_reason_flags == 0U) {
        cc_cal_short_disable();
        g_auto_cc_offset = DF_CAL->cc_offset;
        SFR_CC_MODE = CC_MODE_CAL_SHORT;
        adc_start_conversion(0U);
        SFR_CC_MODE = 0U;
        SFR_IRQ_ACK = (uint8_t)~IRQ_BIT_ADC;
    }

    for (i = 0U; i < 3U; i++) {
        g_adc_vcell_trim[i] = rom_read_trim_word((uint8_t)(0x10U + i));
    }
    g_ocv_trim_scale = rom_muldiv_s16((int16_t)(rom_read_trim_word(0x39U) + 0x2710), 0x7fff, 0x4000);

    g_chg_dsg_state = 0U;
    g_hysteresis_cnt = 0xfeU;
    SFR_ADC_CTRL = ADC_MUX_TEMP;

    for (;;) {
        if (g_chg_dsg_state == 2U) {
            while (monitor_idle_sleep_step()) {
                monitor_measure_cycle();
                monitor_detect_charge_state();
            }
        } else {
            (void)monitor_measure_cycle();
            if (g_power_mode_req != 2U && g_reset_reason_flags != 2U) {
                monitor_sample_cc_step();
            }
            monitor_detect_charge_state();
        }
    }
}

void monitor_reset_cc_accums(void)
{
    g_cc_avg_accum = 0.0;
    g_cc_avg_cnt = 0U;
    g_cc_main_accum = 0.0;
    g_cc_sample_cnt = 0U;
    monitor_update_state_bit(false, 0x01U, &g_batt_init_done);
}

void monitor_clear_sleep(void)
{
    if (g_hib_pending_flag != 0U) {
        SFR_GPIO_BAT_LOW &= (uint8_t)~0x02U;
        if ((DF_OP_CFG->op_cfg_b & 0x02U) != 0U) {
            SFR_GPIO_OUT0 |= GPIO_BIT_BAT_GD;
        }
        g_hib_pending_flag = 0U;
    }
}

void monitor_enter_hibernate(void)
{
    SFR_GPIO_BAT_LOW |= 0x08U;
    SFR_IRQ_WAKE = (uint8_t)~IRQ_BIT_TIMER;
}
