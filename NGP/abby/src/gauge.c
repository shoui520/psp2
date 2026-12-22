#include "config.h"
#include "dataflash.h"
#include "gauge.h"
#include "i2c.h"
#include "rom_api.h"
#include "scheduler.h"
#include "sfr.h"

/*
 * Abby (TI bq27520) Gas Gauging Task, Cycle Counting, State Filtering,
 * Charge Termination, and Remaining/Full Charge Capacity Management
 * (Covers original 0x072c, 0x0c02, 0x0f26..0x133f, 0x1797..0x22ef).
 */

/* Shared Page-0 / RAM gauging & Impedance Track globals */
volatile uint16_t g_it_sim_timer_var;
volatile uint8_t  g_it_recalc_pend;
volatile uint8_t  g_gauge_init_done;
volatile uint8_t  g_it_busy_flag;
#if ABBY_HAS_DUAL_PROFILE
volatile uint8_t  g_batt_profile_idx;
#endif

volatile uint16_t g_ocv_dod_ram_words[22];
volatile uint16_t g_dod0_snapshot;
volatile uint16_t g_it_safety_idx;

typedef struct {
    int32_t  chg_accum_q;
    int32_t  dsg_accum_q;
    int32_t  avg_i_accum;
    uint16_t ocv_dod0;
    uint16_t rem_cap_raw;
    uint16_t full_cap_raw;
    uint16_t nom_rem_cap;
    uint16_t nom_full_cap;
    uint16_t rem_cap_filt;
    uint16_t full_cap_filt;
    uint16_t taper_timer_s;
    uint8_t  taper_samples;
    uint8_t  chg_term_latched;
    uint16_t rem_cap_frac;
    uint16_t full_cap_frac;
    int16_t  last_temp_dk;
    uint8_t  smooth_active;
    uint8_t  dsg_state_prev;
    uint8_t  soc1_set;
    uint8_t  socf_set;
} gauge_runtime_t;

static gauge_runtime_t g_gauge_rt;

static inline const volatile uint8_t *gauge_std_bytes(void)
{
    return (const volatile uint8_t *)&g_std_cmd_regs;
}

static inline volatile uint8_t *gauge_std_bytes_mut(void)
{
    return (volatile uint8_t *)&g_std_cmd_regs;
}

static inline uint16_t it_cfg_u16(uint8_t off)
{
    return read_be16(&DF_IT_CFG->raw[off]);
}

static inline uint16_t data_lim_u16(uint8_t off)
{
    return read_be16(&DF_DATA_LIMITS->raw[off]);
}

/*
 * Scale an Arrhenius temperature delta using TI F4 exp() against the
 * reference OCV temperature in Data Flash (original 0x072c).
 */
static int16_t gauge_arrhenius_scale_s16(int16_t base_val, int16_t temp_dk)
{
    f4_real_t dt_k = (f4_real_t)(temp_dk - 2982) * 0.1;
    f4_real_t coeff = (f4_real_t)DF_IT_CFG->raw[0x0b] * 0.0005;
    f4_real_t factor = rom_exp_f4(dt_k * coeff);
    int32_t scaled = (int32_t)rom_round_f4_s16((f4_real_t)base_val * factor);

    if (scaled < 0) {
        return 0;
    }
    if (scaled > 32767) {
        return 32767;
    }
    return (int16_t)scaled;
}

/*
 * Check charge termination taper conditions and latch Flags[FC] (original 0x0f26).
 */
static bool gauge_check_chg_termination(bool chg_active)
{
    int16_t voltage = (int16_t)atomic_read_u16(&g_std_cmd_regs.voltage);
    int16_t avg_i = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.avg_current);
    int16_t taper_i = (int16_t)DF_CHG_TERM->taper_current;
    int16_t taper_v = (int16_t)DF_CHG_TERM->taper_voltage;
    uint16_t window_s = (uint16_t)DF_CHG_TERM->taper_window;

    if (!chg_active) {
        g_gauge_state_bits &= (uint8_t)~0x04U;
        g_gauge_rt.taper_timer_s = 0U;
        g_gauge_rt.taper_samples = 0U;
        g_gauge_rt.chg_term_latched = 0U;
        return false;
    }

    if (g_gauge_rt.chg_term_latched != 0U) {
        return true;
    }

    if ((voltage + (int16_t)DF_CHG_TERM->chg_term_extra) >= taper_v &&
        avg_i > 0 && avg_i <= taper_i) {
        if (g_gauge_rt.taper_timer_s < 65535U) {
            g_gauge_rt.taper_timer_s++;
        }
        if (g_gauge_rt.taper_timer_s >= window_s) {
            g_gauge_rt.taper_samples++;
            if (g_gauge_rt.taper_samples >= 2U) {
                g_gauge_state_bits |= 0x04U;
                g_gauge_rt.chg_term_latched = 1U;
                flags_set_or_clear_masked(true, FLAGS_FC);
                return true;
            }
        }
    } else {
        g_gauge_rt.taper_timer_s = 0U;
        g_gauge_rt.taper_samples = 0U;
    }

    return false;
}

/*
 * Update cycle counter from accumulated discharge charge vs CycleCount threshold
 * in Data Flash (original 0x109a / 0x1385).
 */
static void gauge_update_cycle_counters(int32_t delta_q, bool discharging)
{
    uint16_t cc_thresh = read_be16(&DF_CFG_DATA->raw[0x15]);
    uint16_t cur_cycles = read_be16(&DF_STATE->cycle_count);
    int32_t q_abs = (delta_q < 0) ? -delta_q : delta_q;

    if (cc_thresh == 0U) {
        cc_thresh = 1600U;
    }

    if (discharging) {
        g_gauge_rt.dsg_accum_q += q_abs;
        if (g_gauge_rt.dsg_accum_q >= (int32_t)cc_thresh * 3600L) {
            g_gauge_rt.dsg_accum_q -= (int32_t)cc_thresh * 3600L;
            if (cur_cycles < 65535U) {
                cur_cycles++;
                (void)df_write_bytes(DF_ADDR_CYCLE_COUNT, &cur_cycles, sizeof(cur_cycles));
#if ABBY_FW >= 0x0414
                (void)df_write_bytes(DF_ADDR_CYCLE_MIRROR, &cur_cycles, sizeof(cur_cycles));
#endif
            }
        }
    } else {
        g_gauge_rt.chg_accum_q += q_abs;
    }
}

/*
 * Apply smooth filtering and bounds clamping to RemainingCapacity and
 * FullChargeCapacity (original 0x1190, 0x11f6, 0x1232).
 */
static void gauge_filter_and_clamp_caps(bool init_sync)
{
    uint16_t rem = g_gauge_rt.nom_rem_cap;
    uint16_t fcc = g_gauge_rt.nom_full_cap;
    uint16_t design_cap = read_be16(&DF_CFG_DATA->raw[0x1b]);
    uint16_t max_sim = it_cfg_u16(0x02);
    uint16_t min_sim = it_cfg_u16(0x04);
    uint16_t soc;

    if (design_cap == 0U) {
        design_cap = 2210U;
    }
    if (fcc < min_sim && min_sim > 0U) {
        fcc = min_sim;
    }
    if (max_sim > 0U && fcc > (uint16_t)(max_sim * 5U)) {
        fcc = (uint16_t)(max_sim * 5U);
    }
    if (rem > fcc) {
        rem = fcc;
    }

    if (init_sync || (DF_IT_CFG->raw[0x0c] & 0x01U) == 0U) {
        g_gauge_rt.rem_cap_filt = rem;
        g_gauge_rt.full_cap_filt = fcc;
    } else {
        uint16_t max_step = it_cfg_u16(0x44);
        if (max_step == 0U) {
            max_step = 20U;
        }
        if (rem > g_gauge_rt.rem_cap_filt + max_step) {
            g_gauge_rt.rem_cap_filt += max_step;
        } else if (g_gauge_rt.rem_cap_filt > rem + max_step) {
            g_gauge_rt.rem_cap_filt -= max_step;
        } else {
            g_gauge_rt.rem_cap_filt = rem;
        }
        g_gauge_rt.full_cap_filt = fcc;
    }

    atomic_write_u16(&g_std_cmd_regs.nom_avail_cap, g_gauge_rt.nom_rem_cap);
    atomic_write_u16(&g_std_cmd_regs.full_avail_cap, g_gauge_rt.nom_full_cap);
    atomic_write_u16(&g_std_cmd_regs.remaining_cap, g_gauge_rt.rem_cap_filt);
    atomic_write_u16(&g_std_cmd_regs.full_charge_cap, g_gauge_rt.full_cap_filt);

    soc = rom_soc_pct_u16(g_gauge_rt.rem_cap_filt, g_gauge_rt.full_cap_filt);
    if (soc > 100U) {
        soc = 100U;
    }
    atomic_write_u16(&g_std_cmd_regs.extra_regs[0], soc);

    {
        uint16_t soh_pct = rom_soc_pct_u16(g_gauge_rt.full_cap_filt, design_cap);
        if (soh_pct > 100U) {
            soh_pct = 100U;
        }
        atomic_write_u16(&g_std_cmd_regs.soh_pct_status, (uint16_t)((soh_pct << 8) | 0x0002U));
    }
}

/*
 * Evaluate SOC1 / SOCF / FC warning & status flags with Data Flash hysteresis
 * thresholds (original 0x1278..0x1318).
 */
static void gauge_update_soc_flags(void)
{
    uint16_t rem = atomic_read_u16(&g_std_cmd_regs.remaining_cap);
    uint16_t fcc = atomic_read_u16(&g_std_cmd_regs.full_charge_cap);
    uint16_t soc = rom_soc_pct_u16(rem, fcc);
    uint16_t volt = atomic_read_u16(&g_std_cmd_regs.voltage);
    uint16_t soc1_set_th = DF_DATA_LIMITS->raw[0x06];
    uint16_t soc1_clr_th = DF_DATA_LIMITS->raw[0x07];
    uint16_t socf_set_th = DF_DATA_LIMITS->raw[0x08];
    uint16_t socf_clr_th = DF_DATA_LIMITS->raw[0x09];
    uint16_t term_v = it_cfg_u16(0x2e);

    if (soc1_set_th == 0U && rem <= data_lim_u16(0x00)) {
        g_gauge_rt.soc1_set = 1U;
    } else {
        if (rem <= soc1_set_th) {
            g_gauge_rt.soc1_set = 1U;
        } else if (rem >= soc1_clr_th && soc >= 10U) {
            g_gauge_rt.soc1_set = 0U;
        }
    }

    if (volt <= term_v || soc <= socf_set_th) {
        g_gauge_rt.socf_set = 1U;
    } else if (soc >= socf_clr_th && volt > (uint16_t)(term_v + 150U)) {
        g_gauge_rt.socf_set = 0U;
    }

    flags_set_or_clear_masked(g_gauge_rt.soc1_set != 0U, FLAGS_SOC1);
    flags_set_or_clear_masked(g_gauge_rt.socf_set != 0U, FLAGS_SOCF);

    if ((DF_OP_CFG->op_cfg_b & 0x04U) != 0U) {
        if (g_gauge_rt.socf_set != 0U) {
            SFR_GPIO_OUT0 |= GPIO_BIT_BAT_GD;
        } else {
            SFR_GPIO_OUT0 &= (uint8_t)~GPIO_BIT_BAT_GD;
        }
    }

    if (g_gauge_rt.chg_term_latched != 0U) {
        flags_set_or_clear_masked(true, FLAGS_FC);
    } else if (soc < DF_DATA_LIMITS->raw[0x0a]) {
        flags_set_or_clear_masked(false, FLAGS_FC);
    }
}

/*
 * Update TimeToEmpty, TimeToEmptyAtConstantPower, and AvailableEnergy from
 * current capacity and filtered power/current (original 0x185c..0x207d).
 */
static void gauge_update_tte_and_energy(void)
{
    uint16_t rem_mah = atomic_read_u16(&g_std_cmd_regs.remaining_cap);
    int16_t avg_i = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.avg_current);
    int16_t avg_p = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.avg_power);
    uint16_t volt = atomic_read_u16(&g_std_cmd_regs.voltage);
    uint32_t energy_mwh = ((uint32_t)rem_mah * (uint32_t)volt) / 1000UL;
    uint16_t tte = 0xffffU;
    uint16_t tte_cp = 0xffffU;

    atomic_write_u16(&g_std_cmd_regs.available_energy, (uint16_t)(energy_mwh / 10UL));

    if (avg_i < 0) {
        uint16_t load_ma = (uint16_t)(-avg_i);
        uint32_t mins = ((uint32_t)rem_mah * 60UL) / (uint32_t)load_ma;
        tte = (mins > 65534UL) ? 65534U : (uint16_t)mins;
    }

    if (avg_p < 0) {
        uint16_t load_10mw = (uint16_t)(-avg_p);
        uint32_t avail_10mwh = energy_mwh / 10UL;
        uint32_t mins_cp = (avail_10mwh * 60UL) / (uint32_t)load_10mw;
        tte_cp = (mins_cp > 65534UL) ? 65534U : (uint16_t)mins_cp;
    }

    atomic_write_u16(&g_std_cmd_regs.time_to_empty, tte);
    atomic_write_u16(&g_std_cmd_regs.tte_at_const_pwr, tte_cp);
}

/*
 * Recompute AtRateTimeToEmpty from host-written AtRate(mA) (0x00dd).
 */
void gauge_update_at_rate(void)
{
    int16_t at_rate = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.at_rate);
    uint16_t rem = atomic_read_u16(&g_std_cmd_regs.remaining_cap);
    uint16_t fcc = atomic_read_u16(&g_std_cmd_regs.full_charge_cap);
    uint16_t result = 0xffffU;

    if (at_rate < 0) {
        uint16_t dsg_ma = (uint16_t)(-at_rate);
        uint32_t mins = ((uint32_t)rem * 60UL) / (uint32_t)dsg_ma;
        result = (mins > 65534UL) ? 65534U : (uint16_t)mins;
    } else if (at_rate > 0 && fcc > rem) {
        uint32_t mins = ((uint32_t)(fcc - rem) * 60UL) / (uint32_t)(uint16_t)at_rate;
        result = (mins > 65534UL) ? 65534U : (uint16_t)mins;
    }

    atomic_write_u16(&g_std_cmd_regs.at_rate_tte, result);
}

/*
 * Persist critical Impedance Track runtime state back into Data Flash when
 * voltage and flash protection thresholds allow (original 0x0c02 in v0413/v0414,
 * 0x0a9b in v0416).
 *
 * v0414 adds a 2-byte CycleCount mirror write at Data Flash 0x4282.
 * v0416 resets both dual-profile active Ra slots (0x4300/0x4340 and 0x4320/0x4360),
 * initializes Qmax from profiles[g_batt_profile_idx], writes 22-byte state at 0x4068,
 * mirrors CycleCount at 0x428f, and increments sc38.ctrl at 0x427d.
 */
void gauge_save_cycle_data(void)
{
    df_it_state_t state_buf;
    uint8_t prev_gg_flag;
    uint16_t saved_cycles;

    if (!df_can_write()) {
        return;
    }

#if ABBY_HAS_DUAL_PROFILE
    {
        df_ra_comp_t ra_buf;

        prev_gg_flag = DF_IF_CSUM->ctrl;
        rom_memcpy((uint16_t)(uintptr_t)&state_buf, DF_ADDR_STATE, sizeof(state_buf));
        atomic_or_u8((volatile uint8_t *)&SFR_SYS_CTRL, SYS_CTRL_DF_PROG);

        /* Reset Profile 0 active Ra slots (Ra0x=0x4340, Ra0=0x4300) from default Ra0 (0x413d) */
        rom_memcpy((uint16_t)(uintptr_t)&ra_buf, (uint16_t)(uintptr_t)&DF_IMG->profiles[0].ra_def, sizeof(ra_buf));
        (void)df_write_bytes((uint16_t)(uintptr_t)&DF_RA0X_SLOT->tbl, &ra_buf, sizeof(ra_buf));
        ra_buf.flag_lo = 0x00U;
        (void)df_write_bytes((uint16_t)(uintptr_t)&DF_RA0_SLOT->tbl, &ra_buf, sizeof(ra_buf));

        /* Reset Profile 1 active Ra slots (Ra1x=0x4360, Ra1=0x4320) from default Ra1 (0x41e6) */
        rom_memcpy((uint16_t)(uintptr_t)&ra_buf, (uint16_t)(uintptr_t)&DF_IMG->profiles[1].ra_def, sizeof(ra_buf));
        (void)df_write_bytes((uint16_t)(uintptr_t)&DF_RA1X_SLOT->tbl, &ra_buf, sizeof(ra_buf));
        ra_buf.flag_lo = 0x00U;
        (void)df_write_bytes((uint16_t)(uintptr_t)&DF_RA1_SLOT->tbl, &ra_buf, sizeof(ra_buf));

        state_buf.cycle_count = 0U;
        state_buf.qmax_cell0 = DF_PROFILE(g_batt_profile_idx)->ocv.qmax_init;
        state_buf.update_status = 0x00U;
        write_be16(&state_buf.ocv_init, 4200U);
        write_be16(&state_buf.avg_i_last_run, g_filt_avg_current);
        write_be16(&state_buf.avg_p_last_run, g_filt_avg_power);
        state_buf.avg_i_raw = g_gauge_rt.avg_i_accum;
        write_be16(&state_buf.delta_v_init, (uint16_t)it_cfg_u16(0x02));
        write_be16(&state_buf.t_ambient, (uint16_t)it_cfg_u16(0x46));
        write_be16(&state_buf.state_extra, (uint16_t)g_gauge_rt.last_temp_dk);

        (void)df_write_bytes(DF_ADDR_STATE, &state_buf, sizeof(state_buf));

        saved_cycles = read_be16(&state_buf.cycle_count);
        (void)df_write_bytes(DF_ADDR_CYCLE_MIRROR, &saved_cycles, sizeof(saved_cycles));

        if (prev_gg_flag <= 0xfeU) {
            uint8_t next_flag = (uint8_t)(prev_gg_flag + 1U);
            (void)df_write_bytes(DF_ADDR_IF_CTRL, &next_flag, 1U);
        }
    }
#else
    prev_gg_flag = DF_SAFETY->extra_flag;
    rom_memcpy((uint16_t)(uintptr_t)&state_buf, (uint16_t)(uintptr_t)DF_STATE, sizeof(state_buf));

    atomic_or_u8((volatile uint8_t *)&SFR_SYS_CTRL, SYS_CTRL_DF_PROG);

    (void)df_erase_and_prog_row(0x1bU, (const uint8_t *)&DF_RA0_ROW->flag);
    (void)df_erase_and_prog_row(ABBY_DF_PRIME_ROW, (const uint8_t *)&DF_RA1_ROW->flag);

    write_be16(&state_buf.ocv_init, (uint16_t)DF_OCV_TABLE->ocv[0]);
    write_be16(&state_buf.avg_i_last_run, g_filt_avg_current);
    write_be16(&state_buf.avg_p_last_run, g_filt_avg_power);
    state_buf.avg_i_raw = g_gauge_rt.avg_i_accum;
    write_be16(&state_buf.delta_v_init, (uint16_t)it_cfg_u16(0x02));
    write_be16(&state_buf.t_ambient, (uint16_t)it_cfg_u16(0x50));
    write_be16(&state_buf.state_extra, (uint16_t)g_gauge_rt.last_temp_dk);

    (void)df_write_bytes(DF_ADDR_STATE, &state_buf, sizeof(state_buf));

#if ABBY_FW >= 0x0414
    saved_cycles = read_be16(&state_buf.cycle_count);
    (void)df_write_bytes(DF_ADDR_CYCLE_MIRROR, &saved_cycles, sizeof(saved_cycles));
#else
    (void)saved_cycles;
#endif

    if (prev_gg_flag < 0xffU) {
        uint8_t next_flag = (uint8_t)(prev_gg_flag + 1U);
        (void)df_write_bytes(DF_ADDR_IF_CTRL, &next_flag, 1U);
    }
#endif

    (void)gauge_arrhenius_scale_s16((int16_t)g_gauge_rt.rem_cap_filt,
                                    (int16_t)atomic_read_u16(&g_std_cmd_regs.temperature));

    atomic_or_u8((volatile uint8_t *)&SFR_SYS_CTRL, SYS_CTRL_DF_PROG);
}

/*
 * Initialize all Impedance Track RAM mirrors, capacity filters, and initial DOD0
 * simulation state on cold boot or battery re-insertion (original 0x20fa).
 */
void gauge_init_state(void)
{
    uint16_t qmax = read_be16(&DF_STATE->qmax_cell0);
    int16_t temp_dk = (int16_t)atomic_read_u16(&g_std_cmd_regs.temperature);
    uint16_t v_mv = atomic_read_u16(&g_std_cmd_regs.voltage);
    uint16_t op_cfg = read_be16(&DF_OP_CFG->op_cfg);

    if (qmax == 0U) {
#if ABBY_HAS_DUAL_PROFILE
        qmax = read_be16(&DF_PROFILE(g_batt_profile_idx)->ocv.qmax_init);
#else
        qmax = read_be16(&DF_OCV_TABLE->qmax_init);
#endif
    }

    mem_zero_u8(&g_gauge_rt, sizeof(g_gauge_rt));
    g_gauge_rt.last_temp_dk = temp_dk;
    g_gauge_rt.nom_full_cap = qmax;
    g_gauge_rt.full_cap_raw = qmax;

    g_passed_charge_q = 0L;
    g_dod0_snapshot = it_lookup_ocv_dod(v_mv, temp_dk);
    g_gauge_rt.ocv_dod0 = g_dod0_snapshot;

    if ((op_cfg & 0x0200U) != 0U) {
        g_dod0_snapshot = it_lookup_ocv_dod(read_be16(&DF_STATE->ocv_init), temp_dk);
    }

    it_update_ocv_and_qmax();
    it_run_simulation(0U);

    g_gauge_rt.nom_rem_cap = (uint16_t)(((uint32_t)qmax * (uint32_t)(16384U - g_dod0_snapshot)) >> 14);
    g_gauge_rt.nom_full_cap = qmax;
    gauge_filter_and_clamp_caps(true);
    gauge_update_soc_flags();
    gauge_update_tte_and_energy();

    g_gauge_init_done = 1U;
    g_it_recalc_pend = 0U;
    atomic_and_u8(&gauge_std_bytes_mut()[0], 0x20U);
}

/*
 * Handle battery insertion event: run OCV/IT state recovery and release BAT_GD.
 */
void gauge_on_batt_insert(void)
{
    g_batt_init_done = 1U;
    g_batt_removed_flag = 0U;
    gauge_init_state();
    flags_set_or_clear_masked(true, FLAGS_BAT_DET);
    flags_set_or_clear_masked(true, FLAGS_OCV_GD);
}

/*
 * Handle battery removal event: reset transient accumulators and clear gauge
 * readiness flags.
 */
void gauge_on_batt_remove(void)
{
    g_batt_init_done = 0U;
    g_batt_removed_flag = 1U;
    g_gauge_init_done = 0U;
    it_reset_dod_state();
    flags_set_or_clear_masked(false, FLAGS_BAT_DET | FLAGS_OCV_GD | FLAGS_FC);
}

/*
 * Evaluate periodic temperature delta trigger and PassedCharge accumulation.
 */
static void gauge_step_coulomb_and_temp(void)
{
    int16_t cur_temp = (int16_t)atomic_read_u16(&g_std_cmd_regs.temperature);
    uint16_t dt_abs = (uint16_t)rom_abs16((int16_t)(cur_temp - g_gauge_rt.last_temp_dk));
    uint16_t temp_trig = data_lim_u16(0x0b);
    int16_t avg_i = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.avg_current);
    int32_t dq = g_passed_charge_q;

    if (temp_trig == 0U) {
        temp_trig = 50U;
    }

    if (dt_abs >= temp_trig && g_batt_init_done == 0U) {
        g_gauge_rt.last_temp_dk = cur_temp;
        it_update_ocv_and_qmax();
        it_run_simulation(0U);
    }

    g_gauge_rt.avg_i_accum = (g_gauge_rt.avg_i_accum * 7L + (int32_t)avg_i) / 8L;

    if (dq != 0L) {
        int32_t delta_mah = dq / 3600L;
        if (delta_mah != 0L) {
            int32_t next_rem = (int32_t)g_gauge_rt.nom_rem_cap + delta_mah;
            if (next_rem < 0L) {
                next_rem = 0L;
            }
            if (next_rem > (int32_t)g_gauge_rt.nom_full_cap) {
                next_rem = (int32_t)g_gauge_rt.nom_full_cap;
            }
            g_gauge_rt.nom_rem_cap = (uint16_t)next_rem;
            atomic_add_delta_u16(&g_std_cmd_regs.passed_charge,
                                 (uint16_t)(atomic_read_u16(&g_std_cmd_regs.passed_charge) +
                                            (uint16_t)(int16_t)delta_mah));
            gauge_update_cycle_counters(dq - (delta_mah * 3600L), delta_mah < 0L);
            g_passed_charge_q -= delta_mah * 3600L;
        }
    }
}

/*
 * Task 3: Periodic Impedance Track Gas Gauging main loop (original 0x1797).
 */
void gauge_main_task(void)
{
    uint16_t cur_flags;
    bool chg_active;
    bool dsg_active;

    atomic_or_u8((volatile uint8_t *)&SFR_SYS_CTRL, SYS_CTRL_DF_PROG);
#if ABBY_HAS_DUAL_PROFILE
    /* v0416 (0x1589..0x158d): load active battery profile index from DF_STATE->profile_flags bit 0 */
    g_batt_profile_idx = DF_STATE->profile_flags & 0x01U;
#endif
    it_init_engine();

    if (g_gauge_init_done == 0U) {
        gauge_init_state();
    } else if (g_power_mode_req == 0x02U) {
        g_power_mode_req = 0U;
        gauge_init_state();
    } else if ((g_power_mode_req & 0x10U) != 0U) {
        g_power_mode_req &= (uint8_t)~0x10U;
        if ((g_power_mode_req & 0x40U) != 0U) {
            g_power_mode_req &= (uint8_t)~0x40U;
        }
        gauge_init_state();
    }

    for (;;) {
        atomic_or_u8((volatile uint8_t *)&SFR_SYS_CTRL, SYS_CTRL_DF_PROG);

        if ((gauge_std_bytes()[0] & 0x08U) == 0U) {
            gauge_on_batt_insert();
        }

        cur_flags = atomic_read_u16(&g_std_cmd_regs.flags);
        chg_active = (g_chg_dsg_state == 0x02U) || ((cur_flags & FLAGS_CHG) != 0U);
        dsg_active = (g_chg_dsg_state == 0xfeU) || ((cur_flags & FLAGS_DSG) != 0U);

        gauge_step_coulomb_and_temp();
        (void)gauge_check_chg_termination(chg_active);

        if (dsg_active) {
            if (g_gauge_rt.dsg_state_prev == 0U) {
                it_run_simulation(0U);
            }
            g_gauge_rt.dsg_state_prev = 1U;
        } else {
            g_gauge_rt.dsg_state_prev = 0U;
        }

        if (g_it_recalc_pend != 0U) {
            g_it_recalc_pend = 0U;
            it_update_ocv_and_qmax();
            it_run_simulation(dsg_active ? 1U : 0U);
        }

        gauge_filter_and_clamp_caps(false);
        gauge_update_soc_flags();
        gauge_update_tte_and_energy();
        gauge_update_at_rate();

        g_it_safety_idx = g_gauge_rt.nom_rem_cap;
        g_ocv_dod_ram_words[0] = g_gauge_rt.nom_rem_cap;
        g_ocv_dod_ram_words[5] = g_gauge_rt.nom_full_cap;
        g_ocv_dod_ram_words[9] = g_gauge_rt.rem_cap_filt;
        g_ocv_dod_ram_words[17] = g_gauge_rt.ocv_dod0;
        g_ocv_dod_ram_words[18] = g_dod0_snapshot;
        g_ocv_dod_ram_words[20] = g_gauge_rt.full_cap_filt;

        if ((g_reset_reason_flags & 0x40U) != 0U) {
            g_reset_reason_flags &= (uint8_t)~0x40U;
            gauge_save_cycle_data();
        }

        g_it_busy_flag = 0U;
        sched_yield();
    }
}
