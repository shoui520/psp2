#ifndef ABBY_GAUGE_H
#define ABBY_GAUGE_H

#include "types.h"

/*
 * Cross-module interfaces for ADC/CC calibration, hardware monitoring/safety,
 * gas gauging, and Impedance Track simulation.
 */

/* Shared gauging & monitor page-0 / RAM state */
extern volatile uint8_t  g_wake_debounce_cnt;
extern volatile uint8_t  g_sleep_delay_tmr;
extern volatile uint8_t  g_gauge_state_bits;
extern volatile int32_t  g_passed_charge_q;
extern volatile uint8_t  g_batt_init_done;
extern volatile uint8_t  g_ocv_settle_tmr;
extern volatile uint8_t  g_relax_flag;
extern volatile int16_t  g_sleep_cc_snapshot;
extern volatile uint16_t g_relax_timer_s;
extern volatile uint8_t  g_hysteresis_cnt;
extern volatile f4_real_t g_cc_avg_accum;
extern volatile uint16_t g_cc_avg_cnt;
extern volatile uint8_t  g_ext_temp_raw;
extern volatile uint8_t  g_sleep_wake_state;
extern volatile f4_real_t g_cc_main_accum;
extern volatile uint8_t  g_chg_dsg_state;
extern volatile int16_t  g_auto_cc_offset;
extern volatile uint16_t g_cc_sample_cnt;
extern volatile int16_t  g_filt_avg_current;
extern volatile int16_t  g_filt_avg_power;
extern volatile uint8_t  g_safety_ot_latch;
extern volatile uint8_t  g_safety_vt_latch;
extern volatile uint16_t g_it_sim_timer_var;
extern volatile uint8_t  g_it_recalc_pend;
extern volatile uint8_t  g_gauge_init_done;
extern volatile uint8_t  g_it_busy_flag;
#if ABBY_HAS_DUAL_PROFILE
extern volatile uint8_t  g_batt_profile_idx;
#endif

/* Shared RAM gauge / IT / filter snapshot registers */
extern volatile uint16_t g_ocv_dod_ram_words[22]; /* 0x0167..0x0192 mirrored words */
extern volatile uint16_t g_dod0_snapshot;         /* 0x009c */
extern volatile uint16_t g_it_safety_idx;         /* 0x0097 */
extern volatile uint16_t g_cal_adc_raw[9];        /* 0x0155..0x0166 */

/* Calibration / ADC tasks & helpers (src/adc_cal.c) */
void     cal_load_v_trim(void);
void     cal_irq_task_entry(void);
void     adc_start_conversion(uint8_t mux);
int16_t  adc_cal_apply_v(int16_t raw_v);
int16_t  math_linear_interp_pts(int16_t x, int16_t x0, int16_t x1, int16_t y0, int16_t y1);
void     math_linreg_reset(void);
void     math_linreg_update(int16_t x, int16_t y);
void     math_linreg_eval(int16_t *out_slope, int16_t *out_intercept);
int16_t  math_muldiv_1000(int16_t a, int16_t b);
uint16_t math_clamp_pct_u16(uint16_t num, uint16_t den);
int16_t  math_calc_power_mw(int16_t mv, int16_t ma);
int16_t  math_clamp_sub_s16(int16_t a, int16_t b);
bool     math_decr_timer_u16(volatile uint16_t *tmr, uint16_t step);
bool     math_cmp_hyst_s16(int16_t val, int16_t thresh, int16_t hys, bool currently_set);

/* Monitor / Protection / Sleep tasks & helpers (src/monitor.c) */
void     batt_detect_idle_task(void);
void     monitor_main_task(void);
void     monitor_reset_cc_accums(void);
void     monitor_enter_hibernate(void);
void     monitor_clear_sleep(void);

/* Gas Gauge tasks & helpers (src/gauge.c) */
void     gauge_main_task(void);
void     gauge_init_state(void);
void     gauge_save_cycle_data(void);
void     gauge_on_batt_insert(void);
void     gauge_on_batt_remove(void);
void     gauge_update_at_rate(void);

/* Impedance Track engine (src/impedance_track.c) */
void     it_init_engine(void);
void     it_run_simulation(uint8_t mode);
void     it_update_ocv_and_qmax(void);
void     it_reset_dod_state(void);
uint16_t it_lookup_ocv_dod(uint16_t v_mv, int16_t temp_dk);
uint16_t it_lookup_dod_to_ocv(uint16_t dod, int16_t temp_dk);
bool     it_delta_exceeds_pct(uint16_t a, uint16_t b, uint8_t pct);

#endif /* ABBY_GAUGE_H */
