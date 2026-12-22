#include "config.h"
#include "dataflash.h"
#include "gauge.h"
#include "i2c.h"
#include "rom_api.h"
#include "scheduler.h"
#include "sfr.h"

/*
 * Abby (TI bq27520) Impedance Track II Simulation Engine:
 *   - 40-point OCV <-> DOD piecewise lookup with thermal dOCV/dT compensation
 *   - Cell internal impedance Ra0/Ra1 grid interpolation & filtering
 *   - Constant-current / constant-power load quadratic IR voltage drop solver
 *   - Open-circuit Qmax learning & Ra update under relaxed conditions
 * (Covers original 0x0719, 0x1340..0x1782, 0x3489..0x3fac).
 */

#define DOD_FULL_SCALE      16384U  /* Q14 normalized DOD: 0 = 100% SoC, 16384 = 0% SoC */
#define OCV_TABLE_POINTS    40U
#define RA_GRID_POINTS      15U

typedef struct {
    uint16_t dod_start;
    uint16_t dod_end;
    uint16_t ocv_start_mv;
    uint16_t ocv_end_mv;
    uint16_t qmax_mah;
    int16_t  eff_current_ma;
    int16_t  eff_power_10mw;
    uint16_t ra_grid[RA_GRID_POINTS];
    uint8_t  ra_updated;
    uint8_t  qmax_updated;
} it_engine_state_t;

static it_engine_state_t g_it_state;
static volatile uint8_t g_ocv_init_latched;

static inline uint16_t it_df_u16(uint8_t off)
{
    return read_be16(&DF_IT_CFG->raw[off]);
}

#if ABBY_HAS_DUAL_PROFILE
/*
 * v0416 (Slim dual-profile bq27520-G4) compressed table decoders & encoders:
 *   - 0x3ee4: signed byte prefix-sum helper
 *   - 0x3a66 / 0x3e13: 47-byte delta-encoded OCV table decoder (idx > 35 scaled <<2)
 *   - 0x3a8d / 0x3e44: 65-byte 12-bit packed dOCV table decoder
 *   - 0x3ac2 / 0x3ad8 / 0x3b5f / 0x3b96 / 0x3baf: 19-byte compressed Ra delta table codec
 *   - 0x3a52 / 0x3a59 / 0x3bd1: profile-aware active Ra slot & temperature Ra table selectors
 */

static int16_t it_prefix_sum_s8(const volatile int8_t *deltas, uint8_t start_idx, uint8_t end_idx)
{
    int16_t sum = 0;
    uint8_t i;

    for (i = start_idx; i < end_idx; i++) {
        sum = (int16_t)(sum + (int16_t)deltas[i]);
    }
    return sum;
}

static int16_t it_ocv_delta_sum(const volatile int8_t *deltas, uint8_t idx)
{
    uint8_t split = (idx > 35U) ? 36U : idx;
    int16_t acc = it_prefix_sum_s8(deltas, 0U, split);

    if (idx > split) {
        acc = (int16_t)(acc + (it_prefix_sum_s8(deltas, split, idx) << 2));
    }
    return acc;
}

static uint16_t it_decode_ocv_interp(const volatile df_ocv_comp_t *tbl, uint8_t idx, uint16_t frac_q14)
{
    int16_t base = (int16_t)(read_be16(&tbl->base_ocv) + it_ocv_delta_sum(tbl->ocv_delta, idx));
    int16_t step = (int16_t)tbl->ocv_delta[idx];
    int32_t interp;

    if (idx > 35U) {
        step = (int16_t)(step << 2);
    }
    interp = (((int32_t)step * (int32_t)frac_q14) + 0x2000L) >> 14;
    return (uint16_t)(base + (int16_t)interp);
}

static uint16_t it_unpack_12bit(const volatile uint8_t *packed, uint8_t idx)
{
    uint16_t byte_off = (uint16_t)(((uint16_t)idx * 3U) >> 1);

    if ((idx & 1U) != 0U) {
        return (uint16_t)((((uint16_t)(packed[byte_off] & 0x0fU)) << 8) | packed[byte_off + 1U]);
    }
    return (uint16_t)((((uint16_t)packed[byte_off]) << 4) | (packed[byte_off + 1U] >> 4));
}

static int16_t it_decode_docv_interp(const volatile df_docv_comp_t *tbl, uint8_t idx, uint16_t frac_q14)
{
    int16_t offset = (int16_t)read_be16(&tbl->offset);
    int16_t scale = (int16_t)read_be16(&tbl->scale);
    uint8_t shift = tbl->shift;
    int16_t v0 = (int16_t)(offset + (int16_t)(((int32_t)it_unpack_12bit(tbl->packed_12bit, idx) * (int32_t)scale) >> shift));
    int16_t v1 = (int16_t)(offset + (int16_t)(((int32_t)it_unpack_12bit(tbl->packed_12bit, (uint8_t)(idx + 1U)) * (int32_t)scale) >> shift));
    int32_t interp = (((int32_t)(v1 - v0) * (int32_t)frac_q14) + 0x2000L) >> 14;

    return (int16_t)(v0 + (int16_t)interp);
}

static int16_t it_ra_comp_get(const volatile df_ra_comp_t *tbl, uint8_t idx)
{
    int16_t sum = it_prefix_sum_s8(tbl->delta, 0U, idx);
    return (int16_t)((int16_t)read_be16(&tbl->ra0) + (int16_t)(sum << tbl->shift));
}

static const volatile df_ra_comp_t *it_get_profile_ra_base(void)
{
    return (g_batt_profile_idx != 0U) ? &DF_RA1_SLOT->tbl : &DF_RA0_SLOT->tbl;
}

static const volatile df_ra_comp_t *it_get_active_ra_comp(void)
{
    const volatile df_ra_comp_t *base = it_get_profile_ra_base();

    if (base->flag_lo == 0x55U) {
        return base;
    }
    return (g_batt_profile_idx != 0U) ? &DF_RA1X_SLOT->tbl : &DF_RA0X_SLOT->tbl;
}

static const volatile df_ra_comp_t *it_get_temp_ra_comp(int16_t temp_dk)
{
    const volatile df_batt_profile_t *prof = DF_PROFILE(g_batt_profile_idx);
    return (temp_dk <= 2982) ? &prof->ra_cold : &prof->ra_warm;
}
#else
/*
 * Scale signed 16-bit Q10 thermal slope delta by dT * 1000 / 1000 via Mask ROM
 * 64-bit intermediate helper (original 0x0719).
 */
static int16_t it_scale_temp_coeff_s16(int16_t dt_dk, int16_t docv_slope)
{
    return (int16_t)rom_interp32_s16((int32_t)dt_dk * (int32_t)docv_slope, 1000, 0L);
}
#endif

/*
 * Look up OCV (mV) from Q14 Depth-of-Discharge (0..16384) and battery temperature
 * using the 40-point OCV and dOCV/dT Data Flash tables (original 0x3aa5 / 0x3f06 / 0x3f6f,
 * or 0x382a / 0x3e13 / 0x3e44 in v0416).
 */
uint16_t it_lookup_dod_to_ocv(uint16_t dod, int16_t temp_dk)
{
    uint16_t idx;
    uint16_t frac;
    int32_t base_v;

    if (dod >= DOD_FULL_SCALE) {
        dod = DOD_FULL_SCALE - 1U;
    }

    /* 40 intervals over 16384 Q14 ticks: scale DOD * 39 / 16384 */
    {
        uint32_t scaled = (uint32_t)dod * (OCV_TABLE_POINTS - 1U);
        idx = (uint16_t)(scaled >> 14);
        frac = (uint16_t)(scaled & (DOD_FULL_SCALE - 1U));
        if (idx >= (OCV_TABLE_POINTS - 1U)) {
            idx = OCV_TABLE_POINTS - 2U;
            frac = DOD_FULL_SCALE - 1U;
        }
    }

#if ABBY_HAS_DUAL_PROFILE
    {
        const volatile df_batt_profile_t *prof = DF_PROFILE(g_batt_profile_idx);
        int16_t docv = it_decode_docv_interp(&prof->docv, (uint8_t)idx, frac);
        int32_t temp_c10 = (int32_t)temp_dk - 2732L;

        base_v = (int32_t)it_decode_ocv_interp(&prof->ocv, (uint8_t)idx, frac);
        base_v += (((int32_t)docv * temp_c10) + 0x4000L) >> 15;
    }
#else
    {
        uint16_t v0 = read_be16(&DF_OCV_TABLE->ocv[idx]);
        uint16_t v1 = read_be16(&DF_OCV_TABLE->ocv[idx + 1U]);
        int16_t dv0 = (int16_t)read_be16(&DF_DOCV_TABLE[idx]);
        int16_t dv1 = (int16_t)read_be16(&DF_DOCV_TABLE[idx + 1U]);
        int16_t dt_dk;

        base_v = (int32_t)v0 + (((int32_t)((int16_t)v1 - (int16_t)v0) * (int32_t)frac) >> 14);

        /* Apply thermal OCV shift around 25.0 C (298.2 K = 2982 in 0.1 K units) */
        dt_dk = (int16_t)(temp_dk - 2982);
        if (dt_dk != 0) {
            int16_t slope = (int16_t)((int32_t)dv0 + (((int32_t)(dv1 - dv0) * (int32_t)frac) >> 14));
            base_v += (int32_t)it_scale_temp_coeff_s16(dt_dk, slope);
        }
    }
#endif

    if (base_v < 2000L) {
        base_v = 2000L;
    }
    if (base_v > 5000L) {
        base_v = 5000L;
    }
    return (uint16_t)base_v;
}

/*
 * Inverse OCV -> Q14 DOD binary/linear search across the temperature-compensated
 * 40-point OCV LUT (original 0x3cd2 / 0x3fac).
 */
uint16_t it_lookup_ocv_dod(uint16_t v_mv, int16_t temp_dk)
{
    uint16_t ocv_hi = it_lookup_dod_to_ocv(0U, temp_dk);
    uint16_t ocv_lo = it_lookup_dod_to_ocv(DOD_FULL_SCALE, temp_dk);
    uint16_t lo_dod = 0U;
    uint16_t hi_dod = DOD_FULL_SCALE;
    uint8_t iter;

    if (v_mv >= ocv_hi) {
        return 0U;
    }
    if (v_mv <= ocv_lo) {
        return DOD_FULL_SCALE;
    }

    for (iter = 0U; iter < 14U; iter++) {
        uint16_t mid_dod = (uint16_t)((lo_dod + hi_dod) >> 1);
        uint16_t mid_v = it_lookup_dod_to_ocv(mid_dod, temp_dk);
        if (mid_v > v_mv) {
            lo_dod = mid_dod;
        } else {
            hi_dod = mid_dod;
        }
    }

    return (uint16_t)((lo_dod + hi_dod) >> 1);
}

/*
 * Check whether |a - b| exceeds (a * pct) / 100 (original 0x3f54).
 */
bool it_delta_exceeds_pct(uint16_t a, uint16_t b, uint8_t pct)
{
    uint16_t diff = (a >= b) ? (uint16_t)(a - b) : (uint16_t)(b - a);
    uint32_t thresh = ((uint32_t)a * (uint32_t)pct) / 100UL;
    return (uint32_t)diff > thresh;
}

/*
 * Interpolate active cell internal resistance R(DOD, T) in mOhm from the 15-point
 * Ra0/Ra1 grid scaled by temperature via Arrhenius compensation (original 0x393b).
 */
static uint16_t it_lookup_ra_mohm(uint16_t dod, int16_t temp_dk)
{
    uint32_t scaled = ((uint32_t)dod * (RA_GRID_POINTS - 1U));
    uint16_t idx = (uint16_t)(scaled >> 14);
    uint16_t frac = (uint16_t)(scaled & (DOD_FULL_SCALE - 1U));
    uint16_t r0;
    uint16_t r1;
    uint32_t base_r;
    f4_real_t dt_k;
    f4_real_t factor;

    if (idx >= (RA_GRID_POINTS - 1U)) {
        idx = RA_GRID_POINTS - 2U;
        frac = DOD_FULL_SCALE - 1U;
    }

    r0 = g_it_state.ra_grid[idx];
    r1 = g_it_state.ra_grid[idx + 1U];
    base_r = (uint32_t)r0 + (uint32_t)(((int32_t)((int16_t)r1 - (int16_t)r0) * (int32_t)frac) >> 14);
    if ((int32_t)base_r < 10L) {
        base_r = 10UL;
    }

    dt_k = (f4_real_t)(2982 - temp_dk) * 0.1;
#if ABBY_HAS_DUAL_PROFILE
    {
        const volatile df_ra_comp_t *t_ra = it_get_temp_ra_comp(temp_dk);
        int16_t t0 = it_ra_comp_get(t_ra, (uint8_t)idx);
        int16_t t1 = it_ra_comp_get(t_ra, (uint8_t)(idx + 1U));
        int16_t t_slope = (int16_t)(t0 + (int16_t)(((int32_t)(t1 - t0) * (int32_t)frac) >> 14));
        factor = rom_exp_f4(dt_k * ((f4_real_t)t_slope * 0.0001));
    }
#else
    factor = rom_exp_f4(dt_k * 0.025);
#endif
    {
        int32_t r_comp = (int32_t)rom_round_f4_s16((f4_real_t)base_r * factor);
        if (r_comp < 10L) {
            return 10U;
        }
        if (r_comp > 5000L) {
            return 5000U;
        }
        return (uint16_t)r_comp;
    }
}

/*
 * Solve cell terminal voltage under load:
 *   - Constant current mode (load_mode == 0): V_term = OCV - I * R
 *   - Constant power mode   (load_mode != 0): V_term^2 - OCV * V_term + P * R = 0
 *     -> V_term = (OCV + sqrt(OCV^2 - 4 * P * R)) / 2
 * (Original 0x3e1f).
 */
static uint16_t it_solve_loaded_voltage(uint16_t ocv_mv, uint16_t ra_mohm,
                                        int16_t load_val, uint8_t load_mode)
{
    if (load_mode == 0U) {
        int32_t i_abs = (load_val < 0) ? (int32_t)(-load_val) : (int32_t)load_val;
        int32_t v_drop = (i_abs * (int32_t)ra_mohm) / 1000L;
        int32_t v_out = (int32_t)ocv_mv - v_drop;
        return (v_out < 0L) ? 0U : (uint16_t)v_out;
    } else {
        f4_real_t v_ocv = (f4_real_t)ocv_mv;
        f4_real_t p_mw = (f4_real_t)((load_val < 0) ? -load_val : load_val) * 10.0;
        f4_real_t r_ohm = (f4_real_t)ra_mohm * 0.001;
        f4_real_t disc = (v_ocv * v_ocv) - (4.0 * p_mw * r_ohm);
        if (disc <= 0.0) {
            return 0U;
        }
        return (uint16_t)rom_round_f4_s16((v_ocv + rom_sqrt_f4(disc)) * 0.5);
    }
}

/*
 * Update average load current / constant power inputs for simulation from DF LoadSelect
 * and measured battery currents (original 0x16b4 / 0x3a6d).
 */
static void it_select_load_profile(uint8_t load_select, uint8_t load_mode)
{
    int16_t avg_i = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.avg_current);
    int16_t avg_p = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.avg_power);

    if (load_select == 0U) {
        g_it_state.eff_current_ma = avg_i;
        g_it_state.eff_power_10mw = avg_p;
    } else if (load_select == 1U) {
        g_it_state.eff_current_ma = (avg_i < 0) ? avg_i : (int16_t)read_be16(&DF_STATE->avg_i_last_run);
        g_it_state.eff_power_10mw = (avg_p < 0) ? avg_p : (int16_t)read_be16(&DF_STATE->avg_p_last_run);
    } else {
        g_it_state.eff_current_ma = (int16_t)(- (int16_t)it_df_u16(0x06));
        g_it_state.eff_power_10mw = (int16_t)read_be16(&DF_STATE->avg_p_last_run);
    }

    if (g_it_state.eff_current_ma > 0) {
        g_it_state.eff_current_ma = -400;
    }
    if (load_mode != 0U && g_it_state.eff_power_10mw > 0) {
        g_it_state.eff_power_10mw = -150;
    }
}

/*
 * Run the Impedance Track discharge voltage curve simulation from current DOD0 to
 * Terminate Voltage (+ Delta Voltage reserve) and refresh DOD_final (original 0x3526 / 0x3778).
 */
void it_run_simulation(uint8_t mode)
{
    uint16_t term_v = it_df_u16(0x2e);
#if ABBY_HAS_DUAL_PROFILE
    uint16_t delta_v = it_df_u16(0x46);
#else
    uint16_t delta_v = it_df_u16(0x50);
#endif
    uint16_t v_target = (uint16_t)(term_v + ((mode != 0U) ? 0U : delta_v));
    int16_t temp_dk = (int16_t)atomic_read_u16(&g_std_cmd_regs.temperature);
    uint8_t load_select = DF_IT_CFG->raw[0x00];
    uint8_t load_mode = (DF_IT_CFG->raw[0x01] != 0U) ? 1U : g_gauge_load_mode_init;
    uint16_t dod;
    uint16_t step = 256U;
    int16_t load_val;

    it_select_load_profile(load_select, load_mode);
    load_val = (load_mode == 0U) ? g_it_state.eff_current_ma : g_it_state.eff_power_10mw;

    dod = g_it_state.dod_start;
    if (dod > DOD_FULL_SCALE) {
        dod = DOD_FULL_SCALE;
    }

    while (dod < DOD_FULL_SCALE) {
        uint16_t ocv_mv = it_lookup_dod_to_ocv(dod, temp_dk);
        uint16_t ra_mohm = it_lookup_ra_mohm(dod, temp_dk);
        uint16_t v_loaded = it_solve_loaded_voltage(ocv_mv, ra_mohm, load_val, load_mode);
        if (v_loaded <= v_target) {
            break;
        }
        dod = (uint16_t)(dod + step);
    }

    if (dod > DOD_FULL_SCALE) {
        dod = DOD_FULL_SCALE;
    }
    g_it_state.dod_end = dod;
    g_it_state.ocv_end_mv = it_lookup_dod_to_ocv(dod, temp_dk);
}

/*
 * Check relaxed OCV stabilization and perform Qmax chemical capacity + Ra grid update
 * when passed charge delta exceeds Qmax Update qualification threshold (original 0x3b2e / 0x1340).
 */
void it_update_ocv_and_qmax(void)
{
    uint16_t v_mv = atomic_read_u16(&g_std_cmd_regs.voltage);
    int16_t temp_dk = (int16_t)atomic_read_u16(&g_std_cmd_regs.temperature);
    int16_t avg_i = (int16_t)atomic_read_u16((volatile uint16_t *)&g_std_cmd_regs.avg_current);
    uint16_t dod_now;
    uint16_t delta_dod;

    if (g_ocv_init_latched == 0U && ((DF_OP_CFG->op_cfg & 0x0002U) == 0U)) {
        g_ocv_init_latched = 1U;
        g_dod0_snapshot = it_lookup_ocv_dod(read_be16(&DF_STATE->ocv_init), temp_dk);
    }

    g_it_state.dod_start = g_dod0_snapshot;
    g_it_state.ocv_start_mv = v_mv;

    /* Qualify OCV/Qmax learning when current is within quit threshold during relaxation */
    if (g_relax_flag != 0U && rom_abs16(avg_i) <= (int16_t)read_be16(&DF_CURR_THRESH->quit_current)) {
        dod_now = it_lookup_ocv_dod(v_mv, temp_dk);
        delta_dod = (dod_now > g_dod0_snapshot)
                        ? (uint16_t)(dod_now - g_dod0_snapshot)
                        : (uint16_t)(g_dod0_snapshot - dod_now);

        if (delta_dod >= (DOD_FULL_SCALE / 10U) && g_it_state.qmax_mah > 0U) {
            uint16_t d_qmax = (uint16_t)(((uint32_t)g_it_state.qmax_mah * (uint32_t)delta_dod) >> 14);
            if (it_delta_exceeds_pct(g_it_state.qmax_mah, d_qmax, 37U)) {
                g_it_state.qmax_updated = 1U;
            }
        }
        g_dod0_snapshot = dod_now;
        g_it_state.dod_start = dod_now;
        flags_set_or_clear_masked(true, FLAGS_OCV_GD);
    }
}

/*
 * Reset DOD / Ra / Qmax learning accumulators on battery insertion/removal or reset.
 */
void it_reset_dod_state(void)
{
    uint8_t i;

    g_ocv_init_latched = 0U;
    g_dod0_snapshot = 0U;
    g_it_state.dod_start = 0U;
    g_it_state.dod_end = DOD_FULL_SCALE;
    g_it_state.qmax_updated = 0U;
    g_it_state.ra_updated = 0U;

    for (i = 0U; i < RA_GRID_POINTS; i++) {
#if ABBY_HAS_DUAL_PROFILE
        const volatile df_ra_comp_t *active_ra = it_get_active_ra_comp();
        int16_t r_df = it_ra_comp_get(active_ra, i);
        if (r_df <= 0) {
            r_df = it_ra_comp_get(&DF_PROFILE(g_batt_profile_idx)->ra_def, i);
        }
#else
        int16_t r_df = (int16_t)read_be16(&DF_RA0_ROW->ra[i]);
        if (r_df <= 0) {
            r_df = (int16_t)read_be16(&DF_RA0_DELTA[i]);
        }
#endif
        g_it_state.ra_grid[i] = (r_df > 0) ? (uint16_t)r_df : 50U;
    }
}

/*
 * Initialize the Impedance Track engine once per boot from Data Flash Ra0/Ra1/Qmax
 * tables (original 0x3489 / 0x20fa helper).
 */
void it_init_engine(void)
{
    static uint8_t s_it_initialized;

    if (s_it_initialized != 0U) {
        return;
    }
    s_it_initialized = 1U;

    g_it_state.qmax_mah = read_be16(&DF_STATE->qmax_cell0);
    if (g_it_state.qmax_mah == 0U) {
#if ABBY_HAS_DUAL_PROFILE
        g_it_state.qmax_mah = read_be16(&DF_PROFILE(g_batt_profile_idx)->ocv.qmax_init);
#else
        g_it_state.qmax_mah = read_be16(&DF_OCV_TABLE->qmax_init);
#endif
    }
    it_reset_dod_state();
}
