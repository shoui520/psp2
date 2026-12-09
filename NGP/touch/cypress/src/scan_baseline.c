/*
 * scan_baseline.c - Baseline Tracking Manager, Common-Mode Rejection & IIR Raw Filter,
 * Noise Estimation, Adaptive Frequency Hopping & Multi-Frequency Calibration Storage.
 *
 * Reimplements original firmware 0x3D08..0x5706.
 */
#include "firmware.h"

#define FLASH_NVM_FREQ_ADDR ((uint8_t *)0x0000F6C0U)

extern uint8_t *g_scan_active_buf;
extern uint8_t *g_scan_done_buf;
extern uint8_t  g_csd_tx_rows;
extern uint8_t  g_csd_tx_group_sz;
extern uint8_t  g_csd_noise_bank;
extern uint8_t  g_scan_mode_flag;
extern const uint8_t g_scan_mode_pairs[8][2];

/* =========================================================================
 * Baseline Manager State (original 0x20000188..0x200001C7, 0x20000F08..0x20000FAF)
 * ========================================================================= */
static uint8_t  s_self_cap_active     = 0U;   /* 0x20000188 */
static uint8_t  s_btn_both_active     = 0U;   /* 0x20000189 */
static uint8_t  s_has_neg_diff        = 0U;   /* 0x2000018A */
static uint8_t  s_self_neg_cnt        = 0U;   /* 0x2000018B */
static uint8_t  s_aux_count           = 0U;   /* 0x2000018C */
static uint8_t  s_aux_hist_tick       = 0U;   /* 0x2000018D */
static uint8_t  s_aux_state           = 0U;   /* 0x2000018E */
static uint8_t  s_aux_prev_state      = 0U;   /* 0x2000018F */
static uint8_t  s_aux_drop_stage      = 0U;   /* 0x20000190 */
static uint16_t s_mut_neg_cnt         = 0U;   /* 0x20000192 */
static uint16_t s_aux_hold_frames     = 0U;   /* 0x20000194 */
static uint16_t s_aux_settle_frames   = 0U;   /* 0x20000196 */
static uint16_t s_aux_state_frames    = 0U;   /* 0x20000198 */
static uint16_t s_aux_peak_cnt        = 0U;   /* 0x2000019A */
static int16_t  s_aux_peak_cur        = 0;    /* 0x2000019C */
static int16_t  s_aux_peak_accum      = 0;    /* 0x2000019E */
static uint32_t s_mut_last_ts         = 0U;   /* 0x200001A0 */
static uint32_t s_self_rx_last_ts     = 0U;   /* 0x200001A4 */
static uint32_t s_self_tx_last_ts     = 0U;   /* 0x200001A8 */
static uint32_t s_aux_last_ts         = 0U;   /* 0x200001AC */

static uint8_t  s_btn_mut_idle[4];            /* 0x200001B0 */
static uint8_t  s_btn_self_idle[4];           /* 0x200001B4 */
static int16_t  s_btn_mut_snap[4];            /* 0x200001B8 */
static int16_t  s_btn_self_snap[4];           /* 0x200001C0 */

static uint8_t  s_aux_frac[24];               /* 0x20000F08 */
static int16_t  s_aux_hist0[24];              /* 0x20000F20 */
static int16_t  s_aux_hist1[24];              /* 0x20000F50 */
static int16_t  s_aux_ref[24];                /* 0x20000F80 */

/* =========================================================================
 * Raw Filter & Noise / Frequency Hopping State (0x200001C8..0x200001EB,
 * 0x20000FB0..0x200011EF)
 * ========================================================================= */
static int16_t *s_cmr_track_ptr       = NULL; /* 0x200001CC */
static int16_t  s_cmr_mut_track[48];          /* 0x20000FB0 */
static int16_t  s_cmr_self_track[4];          /* 0x200001D8 */
static uint8_t  s_aux_raw_frac[24];           /* 0x20001010 */

static uint8_t  s_noise_consec_cnt    = 0U;   /* 0x200001E0 */
uint8_t         g_noise_freq_idx      = 0U;   /* 0x200001E1 */
static uint8_t  s_noise_peak_val      = 0U;   /* 0x200001E2 */
static uint8_t  s_noise_metric_val    = 0U;   /* 0x200001E3 */
static uint8_t  s_noise_state         = 0U;   /* 0x200001E4 */
static uint8_t  s_noise_rx_bank       = 0U;   /* 0x200001E5 */
static uint8_t  s_noise_ch0           = 0U;   /* 0x200001E6 */
static uint8_t  s_noise_ch1           = 1U;   /* 0x200001E7 */
static uint32_t s_noise_quiet_ts      = 0U;   /* 0x200001E8 */

static int16_t  s_freq_base_ref[7][23];       /* 0x20001084 */
static int16_t  s_noise_quad_buf[16];         /* 0x200011C6 */

/* Filter parameter index table (original 0xDC17..0xDC38) */
static const uint8_t k_filter_map[3][6] = {
	{ 0, 1, 2, 1, 3, 4 },
	{ 0, 1, 1, 2, 3, 4 },
	{ 5, 1, 1, 6, 3, 4 },
};

/* =========================================================================
 * Baseline Manager (0x3D08..0x4694)
 * ========================================================================= */
void baseline_mgr_init(void)
{
	s_aux_count        = 0U;
	s_aux_settle_frames= 0U;
	s_aux_hold_frames  = 0U;
	s_aux_last_ts      = 0U;
	s_aux_hist_tick    = 0U;
	s_aux_state_frames = 0U;
	s_aux_peak_cnt     = 0U;
	s_aux_state        = 0U;
	s_aux_prev_state   = 0U;
	s_aux_drop_stage   = 0U;
	s_aux_peak_cur     = 0;
	s_aux_peak_accum   = 0;
	s_mut_last_ts      = 0U;
	s_self_rx_last_ts  = 0U;
	s_self_tx_last_ts  = 0U;
}

static void baseline_reset_aux(void)
{
	uint32_t i;
	for (i = 0U; i < s_aux_count; i++) {
		g_aux_diff_buf[i] = 0;
		s_aux_frac[i]     = 0U;
		g_aux_base_buf[i] = g_aux_raw_buf[i];
		s_aux_hist0[i]    = g_aux_raw_buf[i];
		s_aux_hist1[i]    = g_aux_raw_buf[i];
	}
}

static void baseline_clear_self_tx(void)
{
	int i;
	for (i = 0; i < 18; i++)
		g_self_tx_diff_buf[i] = 0;
}

static void baseline_clear_self_rx(void)
{
	int i;
	for (i = 0; i < 10; i++)
		g_self_rx_diff_buf[i] = 0;
}

static void baseline_clear_mut(void)
{
	int i;
	for (i = 0; i < 322; i++)
		g_mut_diff_buf[i] = 0;
}

void baseline_mgr_reset(uint16_t mask)
{
	uint32_t now = timer_get_ms();

	if ((mask & 1U) != 0U) {
		int i;
		s_mut_neg_cnt = 0U;
		for (i = 0; i < 322; i++) g_mut_raw_buf[i] = 0;
		raw_pipeline_acquire_mutual(0);
		baseline_clear_mut();
		s_mut_last_ts = now;
		s_has_neg_diff = 0U;
	}
	if ((mask & 2U) != 0U) {
		int i;
		s_self_neg_cnt = 0U;
		for (i = 0; i < 10; i++) g_self_rx_raw_buf[i] = 0;
		raw_pipeline_acquire_self_rx();
		baseline_clear_self_rx();
		s_self_rx_last_ts = now;
	}
	if ((mask & 4U) != 0U) {
		int i;
		s_self_neg_cnt = 0U;
		for (i = 0; i < 18; i++) g_self_tx_raw_buf[i] = 0;
		raw_pipeline_acquire_self_tx();
		baseline_clear_self_tx();
		s_self_tx_last_ts = now;
	}
	if ((mask & 8U) != 0U) {
		int i;
		for (i = 0; i < 4; i++) g_btn_mut_raw_buf[i] = 0;
		raw_pipeline_acquire_btn_mut(0);
		for (i = 0; i < 4; i++) g_btn_mut_diff_buf[i] = 0;
	}
	if ((mask & 0x10U) != 0U) {
		int i;
		for (i = 0; i < 4; i++) g_btn_self_raw_buf[i] = 0;
		raw_pipeline_acquire_btn_self();
		for (i = 0; i < 4; i++) g_btn_self_diff_buf[i] = 0;
	}
	if ((mask & 0x20U) != 0U) {
		uint32_t i;
		s_aux_count = g_scan_frame.aux_count;
		for (i = 0U; i < s_aux_count; i++) g_aux_raw_buf[i] = 0;
		raw_pipeline_acquire_aux();
		baseline_reset_aux();
		s_aux_last_ts = now;
		s_aux_settle_frames = 5U;
	}
}

static void aux_iir_step(uint8_t shift, int start, int end)
{
	int32_t keep = (1 << shift) - 1;
	int i;
	for (i = start; i < end; i++) {
		int32_t cur = ((int32_t)g_aux_base_buf[i] << 8) | s_aux_frac[i];
		int32_t upd = (((int32_t)g_aux_raw_buf[i] << 8) + cur * keep) >> shift;
		g_aux_base_buf[i] = (int16_t)(upd >> 8);
		s_aux_frac[i]     = (uint8_t)(upd & 0xFF);
	}
}

static void aux_track_baselines(uint8_t mid_shift)
{
	aux_iir_step(2U, 0, 2);
	aux_iir_step(mid_shift, 2, (int)s_aux_count - 2);
	aux_iir_step(2U, (int)s_aux_count - 2, (int)s_aux_count);
}

static void aux_check_drop(void)
{
	int i;
	uint32_t drop_cnt = 0U;
	const int16_t *hist = (s_aux_hist_tick >= 200U) ? s_aux_hist0 : s_aux_hist1;

	for (i = 2; i < (int)s_aux_count - 2; i++) {
		int16_t raw = g_aux_raw_buf[i];
		if (s_aux_ref[i] - 500 >= raw && hist[i] - 500 >= raw)
			drop_cnt++;
	}
	if (drop_cnt >= 2U) {
		if (s_aux_drop_stage == 0U) {
			s_aux_drop_stage = 1U;
			s_aux_hold_frames = 100U;
		} else if (s_aux_drop_stage == 1U) {
			s_aux_drop_stage = 2U;
			s_aux_hold_frames = 500U;
		}
	}
}

static void aux_compute_diff_and_peak(void)
{
	int i;
	int end = (int)s_aux_count - 2;
	s_aux_hist_tick++;

	for (i = 2; i < end; i++) {
		int16_t raw = g_aux_raw_buf[i];
		g_aux_diff_buf[i] = (int16_t)(raw - g_aux_base_buf[i]);
	}
	if (s_aux_peak_cnt >= 10U) {
		s_aux_peak_accum = s_aux_peak_cur;
		s_aux_peak_cnt   = 0U;
	} else {
		s_aux_peak_accum = (int16_t)(s_aux_peak_accum + s_aux_peak_cur);
		s_aux_peak_cnt++;
	}

	s_aux_peak_cur = -32768;
	for (i = 2; i < end; i++) {
		if (g_aux_diff_buf[i] > s_aux_peak_cur)
			s_aux_peak_cur = g_aux_diff_buf[i];
	}
}

static void aux_update_ref(void)
{
	int i;
	int end = (int)s_aux_count - 2;
	if (s_aux_settle_frames == 4U) {
		for (i = 2; i < end; i++)
			s_aux_ref[i] = g_aux_raw_buf[i];
	} else {
		for (i = 2; i < end; i++)
			s_aux_ref[i] = (int16_t)((g_aux_raw_buf[i] + s_aux_ref[i]) >> 1);
	}
}

static void baseline_update_aux(void)
{
	uint32_t now = timer_get_ms();

	if (s_aux_settle_frames != 0U) {
		s_aux_settle_frames--;
		baseline_reset_aux();
		aux_update_ref();
	} else {
		if (s_aux_drop_stage == 0U)
			aux_check_drop();
		aux_compute_diff_and_peak();

		if (s_aux_hold_frames != 0U) {
			baseline_reset_aux();
			if (--s_aux_hold_frames == 0U && s_aux_drop_stage == 2U)
				s_aux_drop_stage = 0U;
		} else if (s_aux_peak_cnt == 10U) {
			if (s_aux_drop_stage == 1U) {
				aux_check_drop();
				if (now - s_aux_last_ts >= 600000U) {
					s_aux_drop_stage = 0U;
					s_aux_last_ts = now;
				}
			}
			if (s_aux_peak_accum > 1000) {
				if (s_aux_prev_state == 2U || s_aux_prev_state == 0U)
					s_aux_state = 2U;
				else if (s_aux_state == 1U && s_aux_peak_cur <= 200)
					aux_track_baselines(2U);
				else if (s_aux_state == 0U && s_aux_peak_cur <= 20)
					aux_track_baselines(2U);
			} else {
				if (s_aux_prev_state == 0U) {
					s_aux_state = 0U;
					if (s_aux_peak_cur <= 20)
						aux_track_baselines(2U);
				} else if (s_aux_prev_state == 2U) {
					if (s_aux_state_frames < 10U) {
						s_aux_state_frames++;
						s_aux_state = 2U;
					} else {
						s_aux_state_frames = 0U;
						s_aux_state = 1U;
						if (s_aux_peak_cur <= 200)
							aux_track_baselines(2U);
					}
				} else if (s_aux_prev_state == 1U) {
					if (s_aux_state_frames >= 110U) {
						s_aux_state_frames = 0U;
						s_aux_state = 0U;
						if (s_aux_peak_cur <= 20)
							aux_track_baselines(2U);
					} else {
						s_aux_state_frames++;
						s_aux_state = 1U;
						if (s_aux_peak_cur <= 200)
							aux_track_baselines(2U);
					}
				}
			}
		}
		s_aux_prev_state = s_aux_state;
	}

	if (s_aux_drop_stage != 1U)
		s_aux_last_ts = now;
	g_scan_frame.aux_diff = g_aux_diff_buf;
	g_scan_frame.aux_base = g_aux_base_buf;
}

static void baseline_update_btn(int16_t *diff, uint8_t *idle, uint8_t *other_idle,
                                int16_t *snap, uint16_t thresh)
{
	int i;
	for (i = 0; i < 4; i++) {
		idle[i]++;
		if (diff[i] > (int32_t)thresh) {
			idle[i] = 0U;
			if (s_btn_both_active != 0U)
				other_idle[i] = 0U;
		}
		if (idle[i] == 3U) {
			snap[i] = diff[i];
		} else if (idle[i] >= 6U) {
			diff[i] = (int16_t)(diff[i] - snap[i]);
			snap[i] = 0;
			idle[i] = 0U;
		}
	}
}

static void baseline_update_mut(void)
{
	int32_t max_v = 0, sum_all = 0, sum_pos = 0;
	int32_t max_self = -32768;
	int i;

	for (i = 0; i < (int)PANEL_NODE_COUNT; i++) {
		int32_t v = g_mut_diff_buf[i];
		if (v > max_v) max_v = v;
		sum_all += v;
		if (v > 0) sum_pos += v;
	}

	/* Weight the 4 panel corner nodes (indices 0, 9, 170, 179) */
	int32_t c0 = g_mut_diff_buf[0], c1 = g_mut_diff_buf[9];
	int32_t c2 = g_mut_diff_buf[170], c3 = g_mut_diff_buf[179];
	int32_t weighted_all = sum_all + 2 * (c0 + c1 + c2 + c3);
	int32_t weighted_pos = sum_pos + 2 * ((c0 > 0 ? c0 : 0) + (c1 > 0 ? c1 : 0) +
	                                      (c2 > 0 ? c2 : 0) + (c3 > 0 ? c3 : 0));

	for (i = 0; i < 10; i++) {
		if (g_self_rx_diff_buf[i] > max_self) max_self = g_self_rx_diff_buf[i];
	}
	for (i = 0; i < 18; i++) {
		if (g_self_tx_diff_buf[i] > max_self) max_self = g_self_tx_diff_buf[i];
	}

	int reset_needed = 0;
	if (4 * weighted_all <= 360 || (s_self_cap_active != 0U && 6 * max_self < max_v)) {
		reset_needed = 1;
	} else if (weighted_pos > 7680 && 8 * weighted_all < 6 * weighted_pos) {
		if (s_self_cap_active != 0U) {
			if (max_self <= 100) reset_needed = 1;
		} else if (weighted_pos < 12800) {
			reset_needed = 1;
		}
	}

	if (reset_needed) {
		if (s_mut_neg_cnt < 15U) {
			s_mut_neg_cnt++;
		} else {
			if (s_self_cap_active != 0U) {
				baseline_clear_self_tx();
				baseline_clear_self_rx();
			} else {
				baseline_clear_mut();
			}
			s_mut_neg_cnt = 0U;
		}
	} else {
		s_mut_neg_cnt = 0U;
	}

	g_scan_frame.pos_diff_sum = weighted_pos;
	s_mut_last_ts = g_scan_frame.timestamp_ms;
}

static void baseline_update_self(uint16_t scan_mask)
{
	int32_t sum = 0;
	int32_t cnt = 0;
	int32_t neg_thresh = -(int32_t)cfg_u16(0x021EU);
	int i;

	s_has_neg_diff = 0U;
	if ((scan_mask & 2U) != 0U) {
		cnt += 10;
		for (i = 0; i < 10; i++) {
			int32_t v = g_self_rx_diff_buf[i];
			sum += v;
			if (v < neg_thresh) s_has_neg_diff = 1U;
		}
		s_self_rx_last_ts = g_scan_frame.timestamp_ms;
	}
	if ((scan_mask & 4U) != 0U) {
		cnt += 18;
		for (i = 0; i < 18; i++) {
			int32_t v = g_self_tx_diff_buf[i];
			sum += v;
			if (v < neg_thresh) s_has_neg_diff = 1U;
		}
		s_self_tx_last_ts = g_scan_frame.timestamp_ms;
	}

	if (4 * sum > 4 * cnt) {
		s_self_neg_cnt = 0U;
	} else if (s_self_neg_cnt < 15U) {
		s_self_neg_cnt++;
	} else {
		if (s_self_cap_active != 0U) {
			baseline_clear_mut();
		} else {
			baseline_clear_self_tx();
			baseline_clear_self_rx();
		}
		s_self_neg_cnt = 0U;
	}
}

void baseline_mgr_update(uint8_t mode_idx, uint16_t scan_mask)
{
	if (g_scan_frame.noise_state > 1U) {
		g_scan_frame.self_cap_active = 0U;
		return;
	}

	s_self_cap_active = (g_param_self_cap_en == 1U && (scan_mask & 1U) != 0U && (scan_mask & 6U) != 0U) ? 1U : 0U;
	g_scan_frame.self_cap_active = s_self_cap_active;

	if ((scan_mask & 6U) != 0U)
		baseline_update_self(scan_mask);
	if ((scan_mask & 1U) != 0U)
		baseline_update_mut();

	s_btn_both_active = (g_param_self_cap_en == 1U && (scan_mask & 8U) != 0U && (scan_mask & 0x10U) != 0U) ? 1U : 0U;
	if ((scan_mask & 8U) != 0U)
		baseline_update_btn(g_btn_mut_diff_buf, s_btn_mut_idle, s_btn_self_idle,
		                    s_btn_mut_snap, cfg_u16(0x0240U + 2U * mode_idx));
	if ((scan_mask & 0x10U) != 0U)
		baseline_update_btn(g_btn_self_diff_buf, s_btn_self_idle, s_btn_mut_idle,
		                    s_btn_self_snap, cfg_u16(0x0240U + 2U * mode_idx));
	if ((scan_mask & 0x20U) != 0U)
		baseline_update_aux();
}

int baseline_mgr_needs_rescan(void)
{
	return (timer_get_ms() - s_mut_last_ts >= 100U) ? 1 : 0;
}

int baseline_mgr_has_neg_diff(void)
{
	return (int)s_has_neg_diff;
}

void baseline_mgr_bump_aux_settle(void)
{
	if (s_aux_settle_frames == 0U)
		s_aux_settle_frames = 1U;
}

/* =========================================================================
 * Common-Mode Rejection & IIR Raw Filter Pipeline (0x46AC..0x4E44)
 * ========================================================================= */
void raw_pipeline_init(void)
{
	int i;
	s_cmr_track_ptr = NULL;
	g_scan_frame.freq_index = 0U;
	for (i = 0; i < 48; i++) s_cmr_mut_track[i] = 0;
	for (i = 0; i < 4; i++)  s_cmr_self_track[i] = 0;
	for (i = 0; i < 24; i++) s_aux_raw_frac[i] = 0U;
}

static void raw_filter_aux(int cfg_slot)
{
	uint32_t off = 0x024CU + 6U * (uint32_t)cfg_slot;
	uint8_t  iir_shift = cfg_u8(off + 17U);
	int16_t  iir_thresh = cfg_i16(off + 18U);
	const int16_t *src = (const int16_t *)(g_scan_done_buf + 826);
	int i;

	for (i = 0; i < (int)g_scan_frame.aux_count; i++) {
		int16_t prev = g_aux_raw_buf[i];
		int16_t cur  = src[9 - i];
		int32_t diff = cur - prev;
		if (diff < 0) diff = -diff;
		if (diff < iir_thresh) {
			int32_t acc = (((int32_t)cur << 8) +
			               (((int32_t)prev << 8) | s_aux_raw_frac[i]) * ((1 << iir_shift) - 1)) >> iir_shift;
			cur = (int16_t)(acc >> 8);
			s_aux_raw_frac[i] = (uint8_t)(acc & 0xFF);
		}
		g_aux_raw_buf[i] = cur;
	}
	g_scan_frame.aux_raw = g_aux_raw_buf;
}

static int32_t raw_filter_cmr_iir(const int16_t *in_row, int16_t *raw_buf, int16_t *diff_buf,
                                  const int8_t *slot_map, int row_idx, int cfg_slot)
{
	uint32_t off = 0x024CU + 6U * (uint32_t)cfg_slot;
	uint8_t  flags      = cfg_u8(off + 16U);
	uint8_t  iir_shift  = (uint8_t)(cfg_u8(off + 17U) + 1U);
	int16_t  iir_thresh = cfg_i16(off + 18U);
	int16_t  cmr_thresh = cfg_i16(off + 20U);
	uint8_t  cmr_step   = cfg_u8(0x024CU);

	int32_t cmr_avg = 0, cmr_neg = 0;
	int32_t track_val = 0;
	int has_track = ((flags & 1U) != 0U && cmr_step != 0U && s_cmr_track_ptr != NULL);
	if (has_track)
		track_val = *s_cmr_track_ptr;

	if (cmr_thresh != 0 && (flags & 1U) != 0U) {
		int ch, n_all = 0, n_neg = 0;
		for (ch = 13; ch >= 0; ch--) {
			int8_t slot = slot_map[ch];
			if (slot < 0) continue;
			int idx = slot + 10 * row_idx;
			int32_t delta = (int32_t)in_row[slot] - ((int32_t)raw_buf[idx] - (int32_t)diff_buf[idx]);
			int32_t d_trk = delta - track_val;
			if (d_trk < 0) d_trk = -d_trk;
			if (d_trk < cmr_thresh) {
				n_all++;
				cmr_avg += delta;
				if (delta < track_val) {
					n_neg++;
					cmr_neg += delta;
				}
			}
		}
		if (n_all != 0 && n_all < 26) {
			int32_t q = ((int32_t)g_recip_lut_4096[n_all] * cmr_avg) >> 12;
			cmr_avg = q + (q < 0 ? 1 : 0);
		} else {
			cmr_avg = track_val;
		}
		if (n_neg != 0 && n_neg < 26) {
			int32_t q = ((int32_t)g_recip_lut_4096[n_neg] * cmr_neg) >> 12;
			cmr_neg = q + (q < 0 ? 1 : 0);
		} else {
			cmr_neg = track_val;
		}
		if (has_track) {
			if (cmr_avg > track_val)
				track_val += (cmr_avg - track_val <= cmr_step) ? 1 : cmr_step;
			else if (cmr_avg < track_val)
				track_val -= (track_val - cmr_avg <= cmr_step) ? 1 : cmr_step;
			*s_cmr_track_ptr = (int16_t)track_val;
		}
	}

	int ch;
	for (ch = 13; ch >= 0; ch--) {
		int8_t slot = slot_map[ch];
		if (slot < 0) continue;
		int idx = slot + 10 * row_idx;
		int32_t prev_raw  = raw_buf[idx];
		int32_t prev_diff = diff_buf[idx];
		int32_t base      = prev_raw - prev_diff;
		int32_t sample    = in_row[slot];

		if ((flags & 1U) != 0U) {
			if ((sample < base && sample - cmr_avg > base) ||
			    (sample > base && sample - cmr_avg < base)) {
				sample = base;
			} else if ((uint32_t)(cmr_avg - cmr_neg) <= 3U || sample > base) {
				sample -= cmr_avg;
			} else {
				sample -= cmr_neg;
			}
		}
		if ((flags & 2U) != 0U) {
			int32_t d = sample - prev_raw;
			if (d < 0) d = -d;
			if (d < iir_thresh)
				sample = (((1 << iir_shift) - 1) * prev_raw + sample) >> iir_shift;
		}
		if (sample > 32767)  sample = 32767;
		if (sample < -32768) sample = -32768;

		int32_t new_diff = prev_diff + sample - prev_raw;
		if (new_diff > 32767) {
			new_diff = 32767;
			sample = base + new_diff;
		} else if (new_diff < -32768) {
			new_diff = -32768;
			sample = base + new_diff;
		}
		diff_buf[idx] = (int16_t)new_diff;
		raw_buf[idx]  = (int16_t)sample;
	}
	return cmr_avg;
}

static void raw_filter_mutual(int cfg_slot)
{
	int row;
	app_event_hook(0x0400U);
	csd_hw_deconvolve_mutual();
	app_event_hook(0x0400U);

	const int8_t *slot_map = (const int8_t *)&g_tt_config[0x0148U + 26U];
	for (row = 0; row < (int)PANEL_TX_COUNT; row++) {
		s_cmr_track_ptr = &s_cmr_mut_track[row];
		int src_row = (row >= (int)g_csd_tx_rows - (int)g_csd_tx_group_sz)
			? (int)g_csd_tx_rows - (int)PANEL_TX_COUNT + row : row;
		raw_filter_cmr_iir((const int16_t *)(g_scan_done_buf + 20 * src_row),
		                   g_mut_raw_buf, g_mut_diff_buf, slot_map, row, cfg_slot);
	}
	s_cmr_track_ptr = NULL;
	g_scan_frame.mut_diff = g_mut_diff_buf;
	g_scan_frame.mut_raw  = g_mut_raw_buf;
}

static void raw_filter_self_rx(int cfg_slot)
{
	s_cmr_track_ptr = &s_cmr_self_track[0];
	raw_filter_cmr_iir((const int16_t *)(g_scan_done_buf + 736),
	                   g_self_rx_raw_buf, g_self_rx_diff_buf,
	                   (const int8_t *)&g_tt_config[0x0148U + 26U], 0, cfg_slot);
	s_cmr_track_ptr = NULL;
	g_scan_frame.self_rx_diff = g_self_rx_diff_buf;
	g_scan_frame.self_rx_raw  = g_self_rx_raw_buf;
}

static void raw_filter_self_tx(int cfg_slot)
{
	int bank;
	for (bank = 1; bank <= 2; bank++) {
		s_cmr_track_ptr = &s_cmr_self_track[bank];
		raw_filter_cmr_iir((const int16_t *)(g_scan_done_buf + 736),
		                   g_self_tx_raw_buf, g_self_tx_diff_buf,
		                   (const int8_t *)&g_tt_config[0x0148U + 40U * (uint32_t)bank + 26U],
		                   0, cfg_slot);
	}
	s_cmr_track_ptr = NULL;
	g_scan_frame.self_tx_diff = g_self_tx_diff_buf;
	g_scan_frame.self_tx_raw  = g_self_tx_raw_buf;
}

static void raw_filter_btn_mut(int cfg_slot)
{
	raw_filter_cmr_iir((const int16_t *)(g_scan_done_buf + 810),
	                   g_btn_mut_raw_buf, g_btn_mut_diff_buf,
	                   (const int8_t *)&g_tt_config[0x01C0U + 26U], 0, cfg_slot);
	g_scan_frame.btn_mut_diff = g_btn_mut_diff_buf;
	g_scan_frame.btn_mut_raw  = g_btn_mut_raw_buf;
}

static void raw_filter_btn_self(int cfg_slot)
{
	raw_filter_cmr_iir((const int16_t *)(g_scan_done_buf + 818),
	                   g_btn_self_raw_buf, g_btn_self_diff_buf,
	                   (const int8_t *)&g_tt_config[0x01C0U + 26U], 0, cfg_slot);
	g_scan_frame.btn_self_diff = g_btn_self_diff_buf;
	g_scan_frame.btn_self_raw  = g_btn_self_raw_buf;
}

void noise_mgr_process(uint8_t mode_idx, uint16_t scan_mask)
{
	const uint8_t *m = k_filter_map[mode_idx % 3U];
	if ((scan_mask & 1U) != 0U)    raw_filter_mutual(m[0]);
	if ((scan_mask & 2U) != 0U)    raw_filter_self_rx(m[2]);
	if ((scan_mask & 4U) != 0U)    raw_filter_self_tx(m[1]);
	if ((scan_mask & 8U) != 0U)    raw_filter_btn_mut(m[3]);
	if ((scan_mask & 0x10U) != 0U) raw_filter_btn_self(m[4]);
	if ((scan_mask & 0x20U) != 0U) raw_filter_aux(m[5]);
}

void noise_mgr_update_mutual(void)
{
	/* Mutual-cap post-filter hook (0x4BB4) */
}

void raw_pipeline_acquire_mutual(int hw_mode)
{
	csd_hw_start_scan(1, (uint8_t)hw_mode);
	while (!csd_hw_is_done())
		;
	g_scan_done_buf = g_scan_active_buf;
	raw_filter_mutual(11);
}

void raw_pipeline_acquire_self_rx(void)
{
	csd_hw_start_scan(2, 0U);
	while (!csd_hw_is_done())
		;
	g_scan_done_buf = g_scan_active_buf;
	raw_filter_self_rx(11);
}

void raw_pipeline_acquire_self_tx(void)
{
	csd_hw_start_scan(4, 0U);
	while (!csd_hw_is_done())
		;
	g_scan_done_buf = g_scan_active_buf;
	raw_filter_self_tx(11);
}

void raw_pipeline_acquire_btn_mut(int hw_mode)
{
	csd_hw_start_scan(8, (uint8_t)hw_mode);
	while (!csd_hw_is_done())
		;
	g_scan_done_buf = g_scan_active_buf;
	raw_filter_btn_mut(11);
}

void raw_pipeline_acquire_btn_self(void)
{
	csd_hw_start_scan(16, 0U);
	while (!csd_hw_is_done())
		;
	g_scan_done_buf = g_scan_active_buf;
	raw_filter_btn_self(11);
}

void raw_pipeline_acquire_aux(void)
{
	csd_hw_start_scan(32, 0U);
	while (!csd_hw_is_done())
		;
	g_scan_done_buf = g_scan_active_buf;
	raw_filter_aux(11);
}

void raw_pipeline_reset_filters(void)
{
	raw_pipeline_init();
}

/* =========================================================================
 * Noise Estimation & Adaptive Frequency Hopping (0x4E70..0x5706)
 * ========================================================================= */
static void noise_capture_freq_baselines(void)
{
	int f, i;
	for (f = 6; f >= 0; f--) {
		g_csd_noise_bank = 0U;
		csd_hw_start_scan(128, g_scan_mode_pairs[f][0]);
		while (!csd_hw_is_done())
			;
		const int16_t *src = (const int16_t *)(g_scan_active_buf + 900);
		for (i = 0; i < 10; i++)
			s_freq_base_ref[f][i] = src[i];
	}
}

void noise_mgr_init(void)
{
	g_noise_freq_idx   = 0U;
	s_noise_state      = 0U;
	g_boot_params.param_bytes[0x0C] = 15U;
	g_boot_params.param_bytes[0x0D] = 0U;
	g_boot_params.param_bytes[0x0E] = 20U;
	g_boot_params.param_bytes[0x0F] = 0U;
	g_boot_params.param_bytes[0x10] = 0U;
	if (g_param_finger_en == 1U)
		noise_capture_freq_baselines();
}

void noise_mgr_reset_state(void)
{
	g_noise_freq_idx = 0U;
	s_noise_state    = 0U;
}

static void noise_apply_freq_offset(uint32_t old_f, uint32_t new_f)
{
	if (old_f == new_f || old_f >= 7U || new_f >= 7U)
		return;

	const uint8_t *old_tbl = FLASH_NVM_FREQ_ADDR + 323U * (old_f - 2U);
	const uint8_t *new_tbl = FLASH_NVM_FREQ_ADDR + 323U * (new_f - 2U);
	int i;

	for (i = 0; i < (int)PANEL_NODE_COUNT; i++) {
		int32_t delta = 0;
		if (old_f >= 2U)
			delta -= (int32_t)(int8_t)old_tbl[3 + i] * (int32_t)old_tbl[2];
		if (new_f >= 2U)
			delta += (int32_t)(int8_t)new_tbl[3 + i] * (int32_t)new_tbl[2];

		int32_t unclamped = (int32_t)g_mut_raw_buf[i] + delta;
		int16_t clamped = (unclamped < -32768) ? -32768 : ((unclamped > 32767) ? 32767 : (int16_t)unclamped);
		g_mut_raw_buf[i]  = clamped;
		g_mut_diff_buf[i] = (int16_t)(g_mut_diff_buf[i] - (int16_t)(unclamped - clamped));
	}
}

static uint8_t noise_compute_quad_metric(void)
{
	uint32_t max_m = 0U;
	int i;

	for (i = 2; i >= 0; i--) {
		uint32_t a = (uint16_t)s_noise_quad_buf[i];
		uint32_t b = (uint16_t)s_noise_quad_buf[i + 1];
		uint32_t c = (uint16_t)s_noise_quad_buf[i + 4];
		uint32_t d = (uint16_t)s_noise_quad_buf[i + 5];
		uint32_t sum = a + b + c + d;

		if (sum < 0x280U)
			return 101U;
		if (a < 0xA0U || c < 0xA0U || b < 0xA0U || d < 0xA0U)
			return 102U;
		if (sum > 0x910U && (a > 0x244U || c > 0x244U || b > 0x244U || d > 0x244U))
			return 103U;

		int32_t dx = (100 * ((int32_t)a - (int32_t)b + (int32_t)c - (int32_t)d)) / (int32_t)sum;
		int32_t dy = (100 * ((int32_t)a + (int32_t)b - (int32_t)c - (int32_t)d)) / (int32_t)sum;
		uint32_t ax = (dx < 0) ? (uint32_t)(-dx) : (uint32_t)dx;
		uint32_t ay = (dy < 0) ? (uint32_t)(-dy) : (uint32_t)dy;
		if (ax > max_m) max_m = ax;
		if (ay > max_m) max_m = ay;
		if (max_m > 100U) max_m = 100U;
	}
	return (uint8_t)max_m;
}

static void noise_sample_quad_step(int16_t *sample_row, int freq_idx, int step)
{
	int16_t ref[23], diff[23];
	int i;
	for (i = 0; i < 10; i++) ref[i] = s_freq_base_ref[freq_idx][i];
	for (i = 0; i < 23; i++) diff[i] = 0;

	ref[s_noise_ch0]        = (int16_t)(ref[s_noise_ch0] + 420);
	ref[s_noise_ch1]        = (int16_t)(ref[s_noise_ch1] + 420);
	diff[s_noise_ch0]       = 420;
	diff[s_noise_ch1]       = 420;
	sample_row[s_noise_ch0] = (int16_t)(sample_row[s_noise_ch0] + 420);
	sample_row[s_noise_ch1] = (int16_t)(sample_row[s_noise_ch1] + 420);

	raw_filter_cmr_iir(sample_row, ref, diff,
	                   (const int8_t *)&g_tt_config[0x0148U + 40U * (uint32_t)s_noise_rx_bank + 26U],
	                   0, k_filter_map[g_scan_mode_pairs[freq_idx][1] % 3U][0]);

	s_noise_quad_buf[step]     = diff[s_noise_ch0];
	s_noise_quad_buf[step + 4] = diff[s_noise_ch1];
}

static uint8_t noise_measure_freq(int freq_idx)
{
	int16_t sample_row[26];
	int i, j, step = 0;

	for (i = 0; i < 4; i++) {
		g_csd_noise_bank = s_noise_rx_bank;
		csd_hw_start_scan(128, g_scan_mode_pairs[freq_idx][0]);
		if (i != 0)
			noise_sample_quad_step(sample_row, freq_idx, step++);
		while (!csd_hw_is_done())
			;
		const int16_t *src = (const int16_t *)(g_scan_active_buf + 900);
		for (j = 0; j < 10; j++)
			sample_row[j] = src[j];
	}
	noise_sample_quad_step(sample_row, freq_idx, step);
	s_noise_metric_val = noise_compute_quad_metric();
	return s_noise_metric_val;
}

static void noise_find_worst_rx_pair(void)
{
	int best_ch = 0, best_slot = 0, pass, ch;
	s_noise_peak_val = 0U;

	for (pass = 1; pass >= 0; pass--) {
		const int8_t *row = (const int8_t *)(g_scan_active_buf + 900 + 20 * pass);
		const int8_t *map = (const int8_t *)&g_tt_config[0x0148U + 26U];
		for (ch = 13; ch >= 0; ch--) {
			int8_t slot = map[ch];
			if (slot < 0) continue;
			int v0 = row[2 * slot];
			int v1 = row[2 * slot + 1];
			if (v0 < 0) v0 = -v0;
			if (v1 < 0) v1 = -v1;
			if (v0 > (int)s_noise_peak_val) {
				s_noise_peak_val = (uint8_t)v0;
				s_noise_rx_bank = 0U;
				best_ch = ch;
				best_slot = slot;
			}
			if (v1 > (int)s_noise_peak_val) {
				s_noise_peak_val = (uint8_t)v1;
				s_noise_rx_bank = 0U;
				best_ch = ch;
				best_slot = slot;
			}
		}
	}

	s_noise_ch0 = (uint8_t)best_slot;
	s_noise_ch1 = (best_slot + 1 >= 10) ? (uint8_t)(best_slot - 1) : (uint8_t)(best_slot + 1);

	int best_dist = 15;
	const int8_t *map = (const int8_t *)&g_tt_config[0x0148U + 40U * (uint32_t)s_noise_rx_bank + 26U];
	for (ch = 13; ch >= 0; ch--) {
		if (ch == best_ch) continue;
		int8_t slot = map[ch];
		if (slot < 0) continue;
		int dist = best_slot - slot;
		if (dist < 0) dist = -dist;
		if (dist < best_dist) {
			best_dist = dist;
			s_noise_ch1 = (uint8_t)slot;
		}
	}
}

static void noise_select_quiet_freq(void)
{
	int retry, tries;
	uint16_t thresh = (uint16_t)(g_boot_params.param_bytes[0x0E] |
	                             ((uint16_t)g_boot_params.param_bytes[0x0F] << 8));

	for (retry = 0; retry < 4; retry++) {
		for (tries = 0; tries < 5; tries++) {
			uint8_t next_f = (uint8_t)(g_noise_freq_idx + 1U);
			if (next_f >= 7U) next_f = 2U;
			g_noise_freq_idx = next_f;
			s_noise_state = (next_f == 1U) ? 2U : 3U;
			if (noise_measure_freq(next_f) < thresh)
				return;
		}
	}
	s_noise_state = 7U;
}

static int noise_check_hop_needed(void)
{
	int hop = 0;
	int self_saturated = 0;
	uint32_t i;
	int16_t self_min = cfg_i16(0x02BAU);
	uint16_t thresh = (uint16_t)(g_boot_params.param_bytes[0x0E] |
	                             ((uint16_t)g_boot_params.param_bytes[0x0F] << 8));

	noise_find_worst_rx_pair();
	if (g_scan_frame.self_cap_active != 0U) {
		for (i = 0U; i < 18U; i++) {
			if (g_self_tx_raw_buf[i] < self_min) {
				self_saturated = 1;
				break;
			}
		}
	}

	if (s_noise_state == 7U) {
		s_noise_quiet_ts = timer_get_ms();
		return 1;
	}

	if (self_saturated) {
		hop = 1;
	} else {
		(void)noise_measure_freq(g_noise_freq_idx);
		if (s_noise_metric_val >= thresh) {
			if (s_noise_consec_cnt < 3U)
				s_noise_consec_cnt++;
			else
				hop = 1;
		} else if (s_noise_consec_cnt < 3U) {
			s_noise_consec_cnt = 0U;
		}
	}

	if (s_noise_state == 0U)
		s_noise_state = 1U;
	if (hop)
		s_noise_quiet_ts = timer_get_ms();
	return hop;
}

static int noise_check_return_to_base_freq(void)
{
	if (s_noise_state == 0U)
		return 0;
	uint32_t now = timer_get_ms();
	if (g_scan_mode_flag != 0U || s_noise_peak_val >= 15U || s_noise_state == 1U) {
		s_noise_quiet_ts = now;
		return 0;
	}
	if (now - s_noise_quiet_ts > 1000U) {
		s_noise_quiet_ts = now;
		if (s_noise_state <= 2U) {
			s_noise_state    = 0U;
			g_noise_freq_idx = 0U;
		} else {
			s_noise_state    = 2U;
			g_noise_freq_idx = 1U;
		}
		return 1;
	}
	return 0;
}

int noise_mgr_eval_post_scan(void)
{
	uint32_t prev_f = g_noise_freq_idx;
	uint8_t prev_st = s_noise_state;
	int frame_valid = 1;

	s_noise_peak_val   = 0U;
	s_noise_metric_val = 0U;

	if (g_param_finger_en == 1U) {
		if (noise_check_hop_needed()) {
			frame_valid = 0;
			noise_select_quiet_freq();
			noise_apply_freq_offset(prev_f, g_noise_freq_idx);
		} else if (noise_check_return_to_base_freq()) {
			s_noise_consec_cnt = 0U;
			frame_valid = 0;
			noise_apply_freq_offset(prev_f, g_noise_freq_idx);
			if (s_noise_state == 0U && prev_st != 1U)
				baseline_mgr_reset(63U);
		}
	}

	g_scan_frame.noise_level  = s_noise_peak_val;
	g_scan_frame.noise_metric = s_noise_metric_val;
	g_scan_frame.noise_state  = s_noise_state;
	return frame_valid;
}

static void noise_diff_freq_vs_base(int freq_idx)
{
	int i;
	for (i = 0; i < (int)PANEL_NODE_COUNT; i++) {
		g_mut_diff_buf[i] = 0;
		g_mut_raw_buf[i]  = 0;
	}
	raw_pipeline_acquire_mutual(g_scan_mode_pairs[0][0]);
	baseline_clear_mut();
	raw_pipeline_acquire_mutual(g_scan_mode_pairs[freq_idx][0]);
}

static uint8_t noise_quantize_diff_i8(void)
{
	uint8_t scale = 0U;
	int i;
	for (i = 0; i < (int)PANEL_NODE_COUNT; i++) {
		int32_t v = g_mut_diff_buf[i];
		if (v < 0) v = -v;
		if (((int32_t)scale << 7) + 128 <= v)
			scale = (uint8_t)(v >> 7);
	}
	scale++;
	for (i = 0; i < (int)PANEL_NODE_COUNT; i++)
		g_mut_diff_buf[i] = (int16_t)(g_mut_diff_buf[i] / (int32_t)scale);
	return scale;
}

int csd_hw_save_idac_nvm(void)
{
	if (g_param_finger_en != 1U)
		return 0;

	uint32_t f, i;
	for (f = 2U; f < 7U; f++) {
		noise_diff_freq_vs_base((int)f);
		uint8_t scale = noise_quantize_diff_i8();
		g_scan_active_buf[0] = scale;
		for (i = 0U; i < PANEL_NODE_COUNT; i++)
			g_scan_active_buf[1U + i] = (uint8_t)(int8_t)g_mut_diff_buf[i];
		(void)flash_write_bytes(FLASH_NVM_FREQ_ADDR + 2U + 323U * (f - 2U),
		                        g_scan_active_buf, 181U);
	}
	uint16_t crc = rom_crc16(FLASH_NVM_FREQ_ADDR + 2U, 1616U, 0xFFFFU);
	(void)flash_write_bytes(FLASH_NVM_FREQ_ADDR, &crc, 2U);
	noise_capture_freq_baselines();
	return 0;
}
