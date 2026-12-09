/*
 * touch_detect.c - 2D Local-Maxima Peak Finder, 5x5 Sub-Pixel Centroid Interpolation,
 * Edge/Corner Extrapolation, 8-Neighbor Flood-Fill Blob Segmentation, Multi-Peak
 * Splitting, Large-Object/Palm/Water Aux Classifier & Finger Detection Pipeline.
 *
 * Reimplements original firmware 0x6F7E..0x98BA.
 */
#include "touch_dsp.h"

/* =========================================================================
 * Centroid, Blob Segmentation & Classifier State
 * (original 0x20000330..0x2000039D, 0x20001664..0x2000167B)
 * ========================================================================= */
static uint8_t  s_cent_diff_mode   = 0U;   /* 0x20000330 */
static uint8_t  s_cent_near_hold   = 0U;   /* 0x20000331 */
static uint8_t  s_cent_edge_deb    = 3U;   /* 0x20000332 */
static uint8_t  s_cent_cur_idx     = 0U;   /* 0x20000333 */
static uint8_t  s_cent_size_lock   = 0U;   /* 0x20000334 */
static uint16_t s_cent_corner_k    = 160U; /* 0x20000336 */
static int32_t  s_cent_finger_sz   = 6;    /* 0x20000348 */

static uint8_t       *s_visited_bits = NULL; /* 0x2000034C */
static PerimeterList *s_perim_list   = NULL; /* 0x20000350 */

static uint8_t  s_blob_large_min   = 10U;  /* 0x20000354 */
static uint8_t  s_blob_large_hyst  = 2U;   /* 0x20000355 */
static uint8_t  s_blob_max_nodes   = 255U; /* 0x20000356 */
static uint8_t  s_blob_hyst_step   = 8U;   /* 0x20000357 */
static uint8_t  s_blob_flags       = 3U;   /* 0x20000358 */
static uint8_t  s_blob_thresh_q7   = 80U;  /* 0x20000359 */

static uint8_t  s_split_locked     = 0U;   /* 0x2000035A */
static uint8_t  s_split_debounce   = 0U;   /* 0x2000035B */
static uint8_t  s_split_class      = 0U;   /* 0x2000035C */
static uint8_t  s_max_norm_nodes   = 0U;   /* 0x2000035D */
static uint8_t  s_min_large_nodes  = 255U; /* 0x2000035E */
static uint8_t  s_large_dyn_thresh = 255U; /* 0x2000035F */
static uint8_t  s_water_state      = 2U;   /* 0x20000360 */
static int32_t  s_pos_sum_trend    = 0;    /* 0x20000364 */
static int32_t  s_prev_pos_sum     = 0;    /* 0x20000368 */

/* Aux/palm/hover sensor state (0x2000036C..0x20000397) */
static uint8_t  s_aux_ch_cnt       = 10U;  /* 0x2000036C */
static uint8_t  s_aux_hi_cnt       = 0U;   /* 0x2000036D */
static uint8_t  s_aux_vhi_cnt      = 0U;   /* 0x2000036E */
static uint8_t  s_aux_frames       = 0U;   /* 0x2000036F */
static uint8_t  s_aux_armed        = 0U;   /* 0x20000370 */
static uint8_t  s_aux_enabled      = 0U;   /* 0x20000371 */
static uint8_t  s_aux_cur_evt      = 0U;   /* 0x2000037A lo */
static uint8_t  s_aux_fsm_state    = 0U;   /* 0x2000037A hi */
static uint8_t  s_aux_strength     = 0U;   /* 0x2000037C */
static int32_t  s_aux_sum_raw      = 0;    /* 0x20000380 */
static int32_t  s_aux_energy_accum = 0;    /* 0x2000038C */
static uint32_t s_aux_state_enter  = 0U;   /* 0x20000390 */
static uint32_t s_aux_tick_cnt     = 0U;   /* 0x20000394 */

/* Finger detector thresholds (0x20000398..0x2000039D) */
static int16_t  s_finger_thresh    = 125;  /* 0x20000398 */
static uint8_t  s_finger_bmult     = 2U;   /* 0x2000039A */
static uint8_t  s_finger_deb       = 1U;   /* 0x2000039B */
static uint8_t  s_finger_diff_mode = 0U;   /* 0x2000039C */
static uint8_t  s_finger_ghost_en  = 1U;   /* 0x2000039D */

/* Per-frame blob classification counters (0x20001664..0x2000167B) */
typedef struct BlobFrameStats {
	uint32_t water_flag;
	uint8_t  total_blobs;
	uint8_t  single_cnt;
	uint8_t  split_cnt;
	uint8_t  merged_cnt;
	uint8_t  large_cnt;
	uint8_t  big_flag_cnt;
	uint8_t  mode_tag;
	uint8_t  pad;
} BlobFrameStats;

static BlobFrameStats s_prev_stats; /* 0x20001664 */
static BlobFrameStats s_cur_stats;  /* 0x20001670 */

/* =========================================================================
 * Stopwatch Helpers (0x80E4..0x811A) & Integer Square Root (0x73C2)
 * ========================================================================= */
void sw_start(uint32_t now_ms, Stopwatch *sw)
{
	if (sw->running == 0U) {
		sw->running  = 1U;
		sw->start_ms = now_ms;
	}
}

void sw_stop(Stopwatch *sw)
{
	sw->running = 0U;
}

void sw_restart(uint32_t now_ms, Stopwatch *sw)
{
	sw->running  = 1U;
	sw->start_ms = now_ms;
}

int sw_expired(uint32_t now_ms, const Stopwatch *sw, uint32_t period_ms)
{
	if (sw->running == 1U)
		return (now_ms - sw->start_ms >= period_ms) ? 1 : 0;
	return 2;
}

uint32_t dsp_isqrt(uint32_t x)
{
	uint32_t bit = 0x8000U;
	uint32_t res = 0U;
	while (bit > x)
		bit >>= 1;
	while (bit != 0U) {
		uint32_t cand = res + bit;
		if (cand * cand <= x)
			res = cand;
		bit >>= 1;
	}
	return res;
}

/* =========================================================================
 * 2D Local-Maxima Peak Finder & Deduplication (0x6F7E..0x7548, 0x8ABA)
 * ========================================================================= */
static int peak_append(TouchPipelineCtx *ctx, const ScanFrame *scan, uint8_t rx, uint8_t tx)
{
	PeakList *pl = ctx->cur_peaks;
	if (pl->count >= 16U)
		return 16;
	int16_t v = scan->mut_diff[(uint32_t)scan->rx_count * tx + rx];
	uint8_t idx = pl->count;
	pl->entries[idx].rx  = rx;
	pl->entries[idx].tx  = tx;
	pl->entries[idx].val = v;
	pl->entries[idx].nbr_sum = 0;
	if (v > pl->max_val)
		pl->max_val = v;
	pl->count = (uint8_t)(idx + 1U);
	return idx;
}

static int peak_below_border_thresh(const ScanFrame *scan, uint8_t rx, uint8_t tx,
                                    int32_t sum_3x3, int16_t min_peak, int mult)
{
	int shift = 0;
	if (rx == 0U || rx == (uint8_t)(scan->rx_count - 1U)) shift++;
	if (tx == 0U || tx == (uint8_t)(scan->tx_count - 1U)) shift++;
	return (((int32_t)min_peak * mult) >> shift) > sum_3x3;
}

static int peak_check_self_cap_reject(const ScanFrame *scan, uint8_t rx, uint8_t tx, int16_t self_thresh)
{
	if (scan->self_cap_active == 0U || self_thresh <= 0)
		return 0;
	int32_t sum = 0;
	uint32_t rx_n = scan->rx_count;
	uint32_t tx_n = scan->tx_count;
	uint32_t s = (tx != 0U) ? (tx - 1U) : 0U;
	uint32_t e = (tx + 1U < tx_n) ? (tx + 1U) : (tx_n - 1U);
	uint32_t i;
	for (i = s; i <= e; i++) {
		int16_t v = scan->self_tx_diff[i];
		if (v > 0) sum += v;
	}
	(void)rx; (void)rx_n;
	return (sum < self_thresh) ? 1 : 0;
}

void peak_find_panel(TouchPipelineCtx *ctx, const ScanFrame *scan,
                     int16_t min_peak, int16_t self_thresh, int border_mult)
{
	PeakList *pl = ctx->cur_peaks;
	uint32_t rx_n = scan->rx_count;
	uint32_t tx_n = scan->tx_count;
	const int16_t *diff = scan->mut_diff;
	uint32_t tx, rx;

	pl->count   = 0U;
	pl->max_val = 0;

	for (tx = 0U; tx < tx_n; tx++) {
		for (rx = 0U; rx < rx_n; rx++) {
			uint32_t idx = tx * rx_n + rx;
			int16_t center = diff[idx];
			if (center < min_peak)
				continue;

			int32_t nbr_sum = 0;
			int is_max = 1;
			int dt, dr;
			for (dt = -1; dt <= 1 && is_max; dt++) {
				int nt = (int)tx + dt;
				if (nt < 0 || nt >= (int)tx_n) continue;
				for (dr = -1; dr <= 1; dr++) {
					if (dt == 0 && dr == 0) continue;
					int nr = (int)rx + dr;
					if (nr < 0 || nr >= (int)rx_n) continue;
					int16_t nv = diff[(uint32_t)nt * rx_n + (uint32_t)nr];
					/* Asymmetric tie-breaking prevents duplicate adjacent equal peaks */
					int strictly_earlier = (dt < 0) || (dt == 0 && dr < 0);
					if (strictly_earlier ? (nv >= center) : (nv > center)) {
						is_max = 0;
						break;
					}
					if (nv > 0)
						nbr_sum += nv;
				}
			}
			if (!is_max)
				continue;

			if (!peak_check_self_cap_reject(scan, (uint8_t)rx, (uint8_t)tx, self_thresh) &&
			    !peak_below_border_thresh(scan, (uint8_t)rx, (uint8_t)tx,
			                              (int32_t)center + nbr_sum, min_peak, border_mult)) {
				int slot = peak_append(ctx, scan, (uint8_t)rx, (uint8_t)tx);
				if (slot >= 16)
					break;
				pl->entries[slot].nbr_sum = nbr_sum;
			}
		}
	}

	/* Sort ascending by peak value (matches original 0x7070 tail) */
	uint32_t i, j;
	for (i = 0U; i + 1U < pl->count; i++) {
		for (j = i + 1U; j < pl->count; j++) {
			if (pl->entries[i].val > pl->entries[j].val) {
				PeakEntry tmp = pl->entries[i];
				pl->entries[i] = pl->entries[j];
				pl->entries[j] = tmp;
			}
		}
	}
}

static void peak_remove(TouchPipelineCtx *ctx, uint32_t idx)
{
	PeakList *pl = ctx->cur_peaks;
	if (idx >= pl->count)
		return;
	uint32_t i;
	for (i = idx; i + 1U < pl->count; i++)
		pl->entries[i] = pl->entries[i + 1U];
	pl->count--;
}

void peak_dedupe_prev(TouchPipelineCtx *ctx, int16_t new_thresh)
{
	PeakList *cur  = ctx->cur_peaks;
	PeakList *prev = ctx->prev_peaks;
	if (cur->count <= prev->count)
		return;

	int i;
	for (i = (int)cur->count - 1; i >= 0; i--) {
		uint32_t j;
		int matched = 0;
		for (j = 0U; j < prev->count; j++) {
			int dr = (int)cur->entries[i].rx - (int)prev->entries[j].rx;
			int dt = (int)cur->entries[i].tx - (int)prev->entries[j].tx;
			if (dr >= -1 && dr <= 1 && dt >= -1 && dt <= 1) {
				matched = 1;
				break;
			}
		}
		if (!matched && cur->entries[i].val < new_thresh)
			peak_remove(ctx, (uint32_t)i);
	}
}

void peak_sort_desc(TouchPipelineCtx *ctx)
{
	PeakList *pl = ctx->cur_peaks;
	uint32_t i, j;
	for (i = 0U; i + 1U < pl->count; i++) {
		for (j = i + 1U; j < pl->count; j++) {
			if (pl->entries[i].val < pl->entries[j].val) {
				PeakEntry tmp = pl->entries[i];
				pl->entries[i] = pl->entries[j];
				pl->entries[j] = tmp;
			}
		}
	}
}

void peak_filter_ratio(TouchPipelineCtx *ctx, const ScanFrame *scan, int mult)
{
	PeakList *pl = ctx->cur_peaks;
	int i;
	for (i = (int)pl->count - 1; i >= 0; i--) {
		const PeakEntry *e = &pl->entries[i];
		int shift = 0;
		if (e->rx == 0U || e->rx == (uint8_t)(scan->rx_count - 1U)) shift++;
		if (e->tx == 0U || e->tx == (uint8_t)(scan->tx_count - 1U)) shift++;
		if ((((int32_t)e->val * mult) >> shift) > e->nbr_sum)
			peak_remove(ctx, (uint32_t)i);
	}
}

void peak_save_prev(TouchPipelineCtx *ctx)
{
	PeakList *cur  = ctx->cur_peaks;
	PeakList *prev = ctx->prev_peaks;
	uint32_t i;
	prev->count = cur->count;
	for (i = 0U; i < cur->count; i++) {
		prev->entries[i].rx = cur->entries[i].rx;
		prev->entries[i].tx = cur->entries[i].tx;
	}
}

void touch_remove_record(TouchPipelineCtx *ctx, uint32_t idx)
{
	TouchReportFrame *rep = ctx->cur_report;
	if (idx >= rep->touch_count)
		return;
	uint32_t i;
	for (i = idx; i + 1U < rep->touch_count; i++)
		rep->touches[i] = rep->touches[i + 1U];
	rep->touch_count--;
}

void touch_filter_by_debounce(TouchPipelineCtx *ctx, uint32_t max_val)
{
	TouchReportFrame *rep = ctx->cur_report;
	int i;
	for (i = (int)rep->touch_count - 1; i >= 0; i--) {
		if (rep->touches[i].z > max_val)
			touch_remove_record(ctx, (uint32_t)i);
	}
}

void peak_set_debounce(TouchPipelineCtx *ctx, const ScanFrame *scan,
                       uint8_t single_deb, uint8_t edge_mask, uint8_t multi_deb)
{
	TouchReportFrame *rep = ctx->cur_report;
	uint8_t deb = multi_deb;
	if (rep->touch_count == 1U) {
		const PeakEntry *e = &ctx->cur_peaks->entries[0];
		deb = single_deb;
		if ((edge_mask & 1U) != 0U && e->tx == 0U) deb = 0U;
		if ((edge_mask & 2U) != 0U && e->tx + 1U == scan->tx_count) deb = 0U;
		if ((edge_mask & 4U) != 0U && e->rx == 0U) deb = 0U;
		if ((edge_mask & 8U) != 0U && e->rx + 1U == scan->rx_count) deb = 0U;
	}
	uint32_t i;
	for (i = 0U; i < rep->touch_count; i++)
		rep->touches[i].reserved10 = deb;
}

uint8_t blob_get_large_min(void)  { return s_blob_large_min; }
uint8_t blob_get_large_hyst(void) { return s_blob_large_hyst; }
int32_t blob_get_peak_ref(void)   { return 550; }

/* =========================================================================
 * 5x5 Sub-Pixel Centroid Interpolation & Edge/Corner Extrapolation (0x7554..0x80D4)
 * ========================================================================= */
void centroid_init(TouchPipelineCtx *ctx)
{
	(void)ctx;
	s_cent_edge_deb  = 3U;
	s_cent_size_lock = 0U;
	s_cent_finger_sz = 6;
	s_cent_corner_k  = 160U; /* 1280 / 8 */
	s_cent_near_hold = 0U;
}

static void mat5_transpose(int32_t m[25])
{
	int r, c;
	for (r = 0; r < 4; r++) {
		for (c = r + 1; c < 5; c++) {
			int32_t t = m[5 * r + c];
			m[5 * r + c] = m[5 * c + r];
			m[5 * c + r] = t;
		}
	}
}

static void mat5_flip_cols(int32_t m[25])
{
	int r;
	for (r = 0; r < 5; r++) {
		int32_t *row = &m[5 * r];
		int32_t t0 = row[0]; row[0] = row[4]; row[4] = t0;
		int32_t t1 = row[1]; row[1] = row[3]; row[3] = t1;
	}
}

static void mat5_flip_rows(int32_t m[25])
{
	int c;
	for (c = 0; c < 5; c++) {
		int32_t t0 = m[c];     m[c]     = m[20 + c]; m[20 + c] = t0;
		int32_t t1 = m[5 + c]; m[5 + c] = m[15 + c]; m[15 + c] = t1;
	}
}

static void mat5_zero_rect(int32_t m[25], int c0, int c1, int r0, int r1)
{
	int r, c;
	for (r = r0; r <= r1; r++) {
		for (c = c0; c <= c1; c++)
			m[5 * r + c] = 0;
	}
}

static int32_t mat5_sum_3x3(const int32_t m[25])
{
	int r, sum = 0;
	for (r = 1; r <= 3; r++)
		sum += m[5 * r + 1] + m[5 * r + 2] + m[5 * r + 3];
	return sum;
}

static int32_t finger_size_from_sum(int32_t sum)
{
	int32_t lo, hi, ref_sum, span;
	if (sum >= 550) {
		hi = 8; ref_sum = 2150; lo = 4; span = 1600;
	} else {
		hi = 3; ref_sum = 330;  lo = 1; span = 220;
	}
	int32_t slope = ((hi - lo) << 16) / span;
	int32_t res = ((slope * sum) >> 16) + hi - ((slope * ref_sum) >> 16);
	if (res > hi) res = hi;
	if (res < lo) res = lo;
	return res;
}

static int32_t finger_size_hyst(int32_t sz)
{
	if (s_cent_size_lock == 1U) {
		int32_t d = sz - s_cent_finger_sz;
		if (d < 0) d = -d;
		if (d >= 3)
			s_cent_size_lock = 0U;
		else
			return s_cent_finger_sz;
	}
	return sz;
}

static int32_t finger_size_est_center(const int32_t m[25])
{
	int32_t res = finger_size_from_sum(mat5_sum_3x3(m));
	s_cent_size_lock = 1U;
	return res;
}

static int32_t finger_profile_model(int32_t sz, int32_t width, int32_t dist)
{
	static const int32_t k_amp[8] = { 100, 120, 150, 430, 650, 770, 840, 900 };
	int32_t half = (width + (sz << 7)) >> 1;
	int32_t diff = (sz << 7) - width;
	if (diff < 0) diff = -diff;
	int32_t flat = (diff >> 1) - 128;
	if (flat < 0) flat = 0;

	int32_t peak_ref = (k_amp[sz - 1] * (int32_t)cfg_u16(0x0332U)) / 1000;
	int32_t slope = (flat != half) ? (-(peak_ref << 16) / (half - flat)) : (peak_ref << 16);
	int32_t val = (dist >= flat) ? ((slope * dist + (peak_ref << 16) - slope * flat) >> 16) : peak_ref;
	return (val < 0) ? 0 : val;
}

static int32_t centroid_axis_1d(const TouchReportFrame *rep, const int32_t m[25],
                                int32_t node_idx, int32_t scale_q8)
{
	int use_3x3 = (rep->touches[s_cent_cur_idx].z != 0U) ? 1 : 0;
	int32_t num = 0, den = 0;

	if (s_cent_diff_mode == 1U) {
		int32_t r0 = 0, r1 = 0, r2 = 0, r3 = 0, r4 = 0;
		int c;
		if (use_3x3) {
			for (c = 1; c < 4; c++) {
				r1 += m[5 + c]; r2 += m[10 + c]; r3 += m[15 + c];
			}
		} else {
			for (c = 0; c < 5; c++) {
				r0 += m[c]; r1 += m[5 + c]; r2 += m[10 + c]; r3 += m[15 + c]; r4 += m[20 + c];
			}
		}
		num = (r3 - r0) - (r1 - r4);
		den = r0 + r1 + r2 + r3 + r4;
	} else {
		int lo = use_3x3 ? 1 : 0;
		int hi = use_3x3 ? 4 : 5;
		int r, c;
		for (r = lo; r < hi; r++) {
			for (c = lo; c < hi; c++) {
				int32_t v = m[5 * r + c];
				den += v;
				num += v * (r - 2);
			}
		}
	}

	int32_t frac = (den != 0) ? ((num << 8) / den) : 0;
	return ((frac + (node_idx << 8) + 128) * scale_q8) >> 16;
}

static int32_t centroid_est_edge_size(const TouchReportFrame *rep, const ScanFrame *scan,
                                      int32_t m[25], int tx, int rx)
{
	if (s_cent_size_lock == 1U)
		return s_cent_finger_sz;
	if (tx == 1 || tx + 2 == (int)scan->tx_count || rx == 1 || rx + 2 == (int)scan->rx_count)
		return finger_size_hyst(finger_size_est_center(m));

	int transposed = (tx == 0 || tx + 1 == (int)scan->tx_count);
	if (transposed) mat5_transpose(m);

	int32_t offset = centroid_axis_1d(rep, m, 0, 0x8000) - 64;
	int32_t dists[3];
	dists[0] = (offset + 128 < 0) ? -(offset + 128) : (offset + 128);
	dists[1] = (offset < 0) ? -offset : offset;
	dists[2] = (offset - 128 < 0) ? -(offset - 128) : (offset - 128);

	int32_t errs[8];
	int32_t best_err = 0x7FFFFFFF;
	int best_sz = 6, sz, i;
	for (sz = 1; sz <= 8; sz++) {
		int32_t e = 0;
		for (i = 0; i < 3; i++) {
			int32_t d = finger_profile_model(sz, 128, dists[i]) - m[5 * i + 7];
			e += (d < 0) ? -d : d;
		}
		errs[sz - 1] = e;
		if (e < best_err) {
			best_err = e;
			best_sz = sz;
		}
	}
	if (best_sz >= 3 && best_sz <= 7 && errs[best_sz - 3] < errs[best_sz - 1])
		best_sz--;

	if (transposed) mat5_transpose(m);
	int32_t res = finger_size_hyst(best_sz);
	if (res < 1) res = 1;
	if (res > 8) res = 8;
	return res;
}

static void centroid_extrapolate_edge_row(int32_t m[25], int is_corner, uint32_t fsz, int k0, int k1)
{
	int32_t hi_ref = (fsz >= 4U) ? 675 : 180;
	int32_t lo_ref = (fsz >= 4U) ? 400 : 120;
	int32_t f_q8 = (int32_t)(fsz << 8) + ((fsz == 1U) ? 128 : 0);
	int32_t f_q6 = f_q8 / 4;
	int32_t s_hi = (hi_ref * f_q6) >> 8;
	int32_t s_lo = (lo_ref * f_q6) >> 8;
	if (is_corner) {
		s_hi = (3 * s_hi) >> 2;
		s_lo = (3 * s_lo) >> 2;
	}

	int32_t sum3 = mat5_sum_3x3(m);
	int32_t max_r = (int32_t)dsp_isqrt((uint32_t)((s_hi - s_lo) << 8));
	int32_t cur_r;
	if (sum3 < s_lo)      cur_r = 0;
	else if (sum3 > s_hi) cur_r = max_r;
	else                  cur_r = (int32_t)dsp_isqrt((uint32_t)((sum3 - s_lo) << 8));

	int32_t factor = 256 - ((max_r != 0) ? ((cur_r * (512 - f_q6)) / max_r) : 0);
	int16_t edge_sub = cfg_i16(0x030CU);
	int c;
	for (c = 0; c < 5; c++) {
		int32_t v_inner = m[15 + c];
		int32_t v_sub   = (v_inner > edge_sub) ? (v_inner - edge_sub) : 0;
		int32_t v_mid   = m[10 + c];
		int32_t floor_v = (k0 * v_mid) >> 8;
		int32_t est     = ((v_mid - v_sub) * factor * k1) >> 15;
		m[5 + c] = (est < floor_v) ? floor_v : est;
		m[c]     = (m[5 + c] * k0) >> 7;
	}
}

static void centroid_scale_outer_row(int32_t m[25], int k0)
{
	int c;
	for (c = 0; c < 5; c++)
		m[c] = (m[5 + c] * k0) >> 7;
}

static void centroid_extrapolate_edge(const ScanFrame *scan, int32_t m[25],
                                      int tx, int rx, uint32_t fsz, int k0, int k1)
{
	int flip_y = (tx + 2 >= (int)scan->tx_count);
	int flip_x = (rx + 2 >= (int)scan->rx_count);
	if (flip_y) mat5_flip_rows(m);
	if (flip_x) mat5_flip_cols(m);

	if (tx == 0 || tx + 1 == (int)scan->tx_count)
		centroid_extrapolate_edge_row(m, 0, fsz, k0, k1);
	if (rx == 0 || rx + 1 == (int)scan->rx_count) {
		mat5_transpose(m);
		centroid_extrapolate_edge_row(m, 0, fsz, k0, k1);
		mat5_transpose(m);
	}
	if (tx == 1 || tx + 2 == (int)scan->tx_count)
		centroid_scale_outer_row(m, k0);
	if (rx == 1 || rx + 2 == (int)scan->rx_count) {
		mat5_transpose(m);
		centroid_scale_outer_row(m, k0);
		mat5_transpose(m);
	}

	if (flip_y) mat5_flip_rows(m);
	if (flip_x) mat5_flip_cols(m);
}

static void centroid_extrapolate_corner(TouchPipelineCtx *ctx, const ScanFrame *scan,
                                        int32_t m[25], int tx, int rx, uint32_t fsz,
                                        int32_t *out_x, int32_t *out_y, int k0, int k1)
{
	int flip_y = (tx + 1 == (int)scan->tx_count);
	int flip_x = (rx + 1 == (int)scan->rx_count);
	if (flip_y) mat5_flip_rows(m);
	if (flip_x) mat5_flip_cols(m);

	centroid_extrapolate_edge_row(m, 1, fsz, k0, k1);
	int32_t sv2 = m[2], sv7 = m[7], sv3 = m[3], sv8 = m[8], sv4 = m[4], sv9 = m[9];
	mat5_zero_rect(m, 2, 4, 0, 1);
	mat5_transpose(m);
	centroid_extrapolate_edge_row(m, 1, fsz, k0, k1);
	mat5_transpose(m);
	m[2] = sv2; m[7] = sv7; m[3] = sv3; m[8] = sv8; m[4] = sv4; m[9] = sv9;

	int32_t diag = (m[11] + sv7) >> 1;
	m[6] = (diag >= 0) ? ((diag * (int32_t)s_cent_corner_k) >> 8) : 0;

	if (flip_y) mat5_flip_rows(m);
	if (flip_x) mat5_flip_cols(m);

	mat5_transpose(m);
	*out_y = centroid_axis_1d(ctx->cur_report, m, rx, (int32_t)ctx->geom->scale_y_q8);
	mat5_transpose(m);
	*out_x = centroid_axis_1d(ctx->cur_report, m, tx, (int32_t)ctx->geom->scale_x_q8);
}

static void centroid_compute_xy(TouchPipelineCtx *ctx, const ScanFrame *scan,
                                int32_t m[25], int tx, int rx, int32_t *out_x, int32_t *out_y)
{
	int32_t sx = (int32_t)ctx->geom->scale_x_q8;
	int32_t sy = (int32_t)ctx->geom->scale_y_q8;

	if (rx != 0 && rx + 1 != (int)scan->rx_count) {
		*out_x = centroid_axis_1d(ctx->cur_report, m, tx, sx);
		if (tx == 0) mat5_zero_rect(m, 0, 4, 0, 1);
		else if (tx + 1 == (int)scan->tx_count) mat5_zero_rect(m, 0, 4, 3, 4);
		mat5_transpose(m);
		*out_y = centroid_axis_1d(ctx->cur_report, m, rx, sy);
		mat5_transpose(m);
	} else {
		mat5_transpose(m);
		*out_y = centroid_axis_1d(ctx->cur_report, m, rx, sy);
		mat5_transpose(m);
		if (rx == 0) mat5_zero_rect(m, 0, 1, 0, 4);
		else         mat5_zero_rect(m, 3, 4, 0, 4);
		*out_x = centroid_axis_1d(ctx->cur_report, m, tx, sx);
	}
}

void centroid_interpolate_all(TouchPipelineCtx *ctx, const ScanFrame *scan,
                              int use_diff_mode, int32_t *patch5x5, int edge_k0, int edge_k1)
{
	TouchReportFrame *rep = ctx->cur_report;
	uint32_t cnt = rep->touch_count;
	int32_t saved_sz = s_cent_finger_sz;
	int i;

	s_cent_diff_mode = (uint8_t)use_diff_mode;
	if (ctx->prev_report->touch_count == 0U)
		s_cent_near_hold = 0U;

	for (i = (int)cnt - 1; i >= 0; i--) {
		TouchRecord *r = &rep->touches[i];
		if ((r->event_and_id >> 6) == 3U)
			continue;

		int tx = r->reserved13;
		int rx = r->reserved14;

		/* Proximity check against other peaks to choose 3x3 vs 5x5 window */
		uint8_t near_flags = 0U;
		uint32_t k;
		for (k = 0U; k < cnt; k++) {
			int dt = tx - (int)rep->touches[k].reserved13;
			int dr = rx - (int)rep->touches[k].reserved14;
			if (dt < 0) dt = -dt;
			if (dr < 0) dr = -dr;
			if ((dt != 0 || dr != 0) && dt <= 3 && dr <= 3) {
				if (dt < 2 && ((near_flags >> 2) & 3U) != 3U) near_flags = (uint8_t)(near_flags + 4U);
				if (dr < 2 && (near_flags & 3U) != 3U)        near_flags++;
				near_flags |= 0xF0U;
			}
		}
		if (near_flags != 0U) {
			s_cent_near_hold = 7U;
		} else if (s_cent_near_hold != 0U) {
			s_cent_near_hold--;
			near_flags = 0xF0U;
		}
		r->z = near_flags;

		/* Fill 5x5 diff window centered on (tx, rx) */
		int16_t noise_floor = cfg_i16(0x030AU);
		int r5, c5;
		for (r5 = 0; r5 < 5; r5++) {
			int nt = tx - 2 + r5;
			for (c5 = 0; c5 < 5; c5++) {
				int nr = rx - 2 + c5;
				if (nt >= 0 && nt < (int)scan->tx_count && nr >= 0 && nr < (int)scan->rx_count) {
					int16_t v = scan->mut_diff[(uint32_t)nt * scan->rx_count + (uint32_t)nr];
					patch5x5[5 * r5 + c5] = (v > noise_floor) ? (v - noise_floor) : 0;
				} else {
					patch5x5[5 * r5 + c5] = 0;
				}
			}
		}
		if (patch5x5[12] == 0)
			patch5x5[12] = 1;

		s_cent_cur_idx = (uint8_t)i;
		int32_t out_x = 0, out_y = 0;
		int edge_kind = 0;
		int near_border = (tx <= 1 || tx + 2 >= (int)scan->tx_count ||
		                   rx <= 1 || rx + 2 >= (int)scan->rx_count);
		int on_corner   = ((tx == 0 || tx + 1 == (int)scan->tx_count) &&
		                   (rx == 0 || rx + 1 == (int)scan->rx_count));

		if (near_border && !on_corner) {
			s_cent_finger_sz = (cnt == 1U) ? centroid_est_edge_size(rep, scan, patch5x5, tx, rx) : 6;
			centroid_extrapolate_edge(scan, patch5x5, tx, rx, (uint32_t)s_cent_finger_sz, edge_k0, edge_k1);
			centroid_compute_xy(ctx, scan, patch5x5, tx, rx, &out_x, &out_y);
			edge_kind = 1;
		} else if (on_corner) {
			if (cnt == 1U) {
				if (s_cent_size_lock != 1U) {
					s_cent_finger_sz = finger_size_hyst(finger_size_from_sum(4 * mat5_sum_3x3(patch5x5)));
					s_cent_size_lock = 1U;
				}
			} else {
				s_cent_finger_sz = 6;
			}
			centroid_extrapolate_corner(ctx, scan, patch5x5, tx, rx, (uint32_t)s_cent_finger_sz,
			                            &out_x, &out_y, edge_k0, edge_k1);
			edge_kind = 2;
		} else {
			if (cnt == 1U) {
				int32_t est = finger_size_est_center(patch5x5);
				if (ctx->prev_report->touch_count != 0U && s_cent_finger_sz > est)
					est = s_cent_finger_sz;
				s_cent_finger_sz = est;
			} else {
				s_cent_finger_sz = 6;
			}
			centroid_compute_xy(ctx, scan, patch5x5, tx, rx, &out_x, &out_y);
		}

		if (cnt == 1U && ctx->prev_report->touch_count == 0U) {
			if (s_cent_edge_deb != 0U) {
				s_cent_edge_deb--;
				if (edge_kind != 0) {
					if (s_cent_size_lock == 0U)
						s_cent_finger_sz = saved_sz;
					if (mat5_sum_3x3(patch5x5) < cfg_i16(0x0330U)) {
						rep->touch_count = 0U;
						return;
					}
				}
			}
		} else {
			s_cent_edge_deb = 3U;
		}

		if (out_x < 0) out_x = 0;
		if (out_y < 0) out_y = 0;
		if ((r->event_and_id & 0x80U) == 0U) r->y = (uint16_t)out_y;
		if ((r->event_and_id & 0x40U) == 0U) r->x = (uint16_t)out_x;
	}
}

/* =========================================================================
 * 8-Neighbor Flood-Fill Blob Segmentation & Multi-Peak Splitting (0x811C..0x92E2)
 * ========================================================================= */
static void visited_set(uint16_t node)
{
	s_visited_bits[node >> 3] |= (uint8_t)(1U << (node & 7U));
}

static int visited_get(uint16_t node)
{
	return (s_visited_bits[node >> 3] & (uint8_t)(1U << (node & 7U))) != 0U;
}

typedef struct NodeFifo {
	uint16_t *buf;
	uint16_t  cap;
	uint16_t  head;
	uint16_t  tail;
} NodeFifo;

static void fifo_init(NodeFifo *q, uint16_t *buf, uint16_t cap)
{
	q->buf = buf; q->cap = cap; q->head = 0U; q->tail = 0U;
}

static void fifo_push(NodeFifo *q, uint16_t val)
{
	q->buf[q->head++] = val;
	if (q->head == q->cap) q->head = 0U;
	if (q->tail == q->head) {
		q->tail++;
		if (q->tail == q->cap) q->tail = 0U;
	}
}

static uint16_t fifo_pop(NodeFifo *q)
{
	uint16_t v = q->buf[q->tail++];
	if (q->tail == q->cap) q->tail = 0U;
	return v;
}

static int fifo_empty(const NodeFifo *q)
{
	return q->head == q->tail;
}

void blob_set_params(uint8_t max_nodes, uint8_t large_min, uint8_t hyst_step,
                     uint8_t large_hyst, int split_en, uint8_t thresh_q7)
{
	s_blob_max_nodes  = max_nodes;
	s_blob_large_min  = large_min;
	s_blob_hyst_step  = hyst_step;
	s_blob_large_hyst = large_hyst;
	s_blob_thresh_q7  = thresh_q7;
	if (split_en != 0) s_blob_flags |= 1U;
	else               s_blob_flags &= ~1U;
}

void blob_init(TouchPipelineCtx *ctx)
{
	(void)ctx;
	s_cur_stats  = (BlobFrameStats){ 0 };
	s_prev_stats = (BlobFrameStats){ 0 };
	s_split_locked     = 0U;
	s_split_debounce   = 0U;
	s_split_class      = 0U;
	s_max_norm_nodes   = 0U;
	s_min_large_nodes  = 255U;
	s_large_dyn_thresh = s_blob_max_nodes;
	s_water_state      = 2U;
	s_pos_sum_trend    = 0;
}

void blob_update_prev_pos_sum(const ScanFrame *scan)
{
	if ((scan->scan_mask & 1U) != 0U)
		s_prev_pos_sum = scan->pos_diff_sum;
}

static void blob_emit_touch(const BlobInfo *b, TouchPipelineCtx *ctx)
{
	TouchReportFrame *rep = ctx->cur_report;
	if (b->blob_class == 16U) {
		rep->large_object++;
		return;
	}
	if (rep->touch_count >= 10U)
		return;

	TouchRecord *r = &rep->touches[rep->touch_count];
	uint8_t flags = 0U;
	if ((b->flags & 1U) != 0U) flags |= 0x80U;
	if ((b->flags & 2U) != 0U) flags |= 0x40U;

	r->x = (uint16_t)(((uint32_t)b->cent_tx_q8 * ctx->geom->scale_x_q8) >> 16);
	r->y = (uint16_t)(((uint32_t)b->cent_rx_q8 * ctx->geom->scale_y_q8) >> 16);
	r->reserved13 = b->center_tx;
	r->reserved14 = b->center_rx;
	r->object_type = 0U;
	uint16_t mag = (uint16_t)dsp_isqrt((uint32_t)(b->total_diff > 0 ? b->total_diff : 0));
	r->reserved0 = (uint8_t)(mag & 0xFFU);
	r->reserved1 = (uint8_t)(mag >> 8);
	r->event_and_id = (uint8_t)(flags | (b->best_peak_idx & 0x3FU));
	r->z = b->edge_ratio;
	r->reserved10 = b->span_min_axis;
	rep->touch_count++;
}

static void blob_emit_split(BlobInfo *b, TouchPipelineCtx *ctx)
{
	s_cur_stats.split_cnt++;
	b->flags &= ~3U;
	if (b->peak_count > 0U) {
		b->node_count = (uint16_t)(b->node_count / b->peak_count);
		b->total_diff = b->total_diff / (int32_t)b->peak_count;
	}
	uint32_t i;
	for (i = 0U; i < b->peak_count; i++) {
		uint8_t pidx = b->peak_idx[i];
		b->best_peak_idx = pidx;
		b->center_rx = ctx->cur_peaks->entries[pidx].rx;
		b->center_tx = ctx->cur_peaks->entries[pidx].tx;
		blob_emit_touch(b, ctx);
	}
}

static void blob_dispatch_class(BlobInfo *b, TouchPipelineCtx *ctx)
{
	s_cur_stats.total_blobs++;
	s_cur_stats.water_flag |= (b->flags & 0x100U);
	if ((b->flags & 0x20U) != 0U)
		s_cur_stats.big_flag_cnt++;

	switch (b->blob_class) {
	case 4U:
		s_cur_stats.merged_cnt++;
		blob_emit_touch(b, ctx);
		break;
	case 8U:
		blob_emit_split(b, ctx);
		break;
	case 16U:
		s_cur_stats.large_cnt++;
		blob_emit_touch(b, ctx);
		break;
	default:
		if ((b->flags & 0x20U) == 0U && b->peak_count > 0U) {
			uint8_t p0 = b->peak_idx[0];
			b->center_rx = ctx->cur_peaks->entries[p0].rx;
			b->center_tx = ctx->cur_peaks->entries[p0].tx;
		}
		s_cur_stats.single_cnt++;
		blob_emit_touch(b, ctx);
		break;
	}
}

static void blob_sample_valley(BlobInfo *b, const ScanFrame *scan, uint32_t rx, uint32_t tx)
{
	uint32_t r0 = (rx > 0U) ? (rx - 1U) : 0U;
	uint32_t r1 = (rx + 1U < scan->rx_count) ? (rx + 1U) : (uint32_t)(scan->rx_count - 1U);
	uint32_t t0 = (tx > 0U) ? (tx - 1U) : 0U;
	uint32_t t1 = (tx + 1U < scan->tx_count) ? (tx + 1U) : (uint32_t)(scan->tx_count - 1U);
	int32_t sum = 0;
	uint32_t t, r;
	for (t = t0; t <= t1; t++) {
		for (r = r0; r <= r1; r++)
			sum += scan->mut_diff[t * scan->rx_count + r];
	}
	if (sum > 0) {
		b->flags &= ~4U;
		if ((uint32_t)sum > b->valley_max_3x3)
			b->valley_max_3x3 = (uint32_t)sum;
	}
	b->valley_sum += scan->mut_diff[tx * scan->rx_count + rx];
	b->valley_cnt++;
}

static void blob_analyze_valley(BlobInfo *b, const PeakList *pl, const ScanFrame *scan)
{
	/* Find closest pair of peaks inside blob */
	uint8_t p_a = b->peak_idx[0], p_b = b->peak_idx[1];
	uint32_t best_d = 255U, i, j;
	for (i = 0U; i + 1U < b->peak_count; i++) {
		const PeakEntry *ea = &pl->entries[b->peak_idx[i]];
		for (j = i + 1U; j < b->peak_count; j++) {
			const PeakEntry *eb = &pl->entries[b->peak_idx[j]];
			int dr = (int)ea->rx - (int)eb->rx; if (dr < 0) dr = -dr;
			int dt = (int)ea->tx - (int)eb->tx; if (dt < 0) dt = -dt;
			uint32_t d = (uint32_t)(dr + dt);
			if (d < best_d) {
				best_d = d;
				p_a = b->peak_idx[i];
				p_b = b->peak_idx[j];
			}
		}
	}

	uint32_t ra = pl->entries[p_a].rx, ta = pl->entries[p_a].tx;
	uint32_t rb = pl->entries[p_b].rx, tb = pl->entries[p_b].tx;
	uint32_t mr = (ra + rb) >> 1, mt = (ta + tb) >> 1;

	b->flags |= 4U;
	b->valley_max_3x3 = 0U;
	b->valley_sum     = 0;
	b->valley_cnt     = 0U;
	blob_sample_valley(b, scan, mr, mt);
	if (((ra + rb) & 1U) != 0U) blob_sample_valley(b, scan, mr + 1U, mt);
	if (((ta + tb) & 1U) != 0U) blob_sample_valley(b, scan, mr, mt + 1U);
	if (((ra + rb) & (ta + tb) & 1U) != 0U) blob_sample_valley(b, scan, mr + 1U, mt + 1U);

	int32_t avg = (b->valley_cnt == 1U) ? b->valley_sum :
	              ((b->valley_cnt == 2U) ? (b->valley_sum >> 1) : (b->valley_sum >> 2));

	if (ra == rb) {
		uint32_t lo = (ta < tb) ? ta : tb, hi = (ta < tb) ? tb : ta, t;
		b->saddle_val = 0x7FFF;
		for (t = lo + 1U; t < hi; t++) {
			int16_t v = scan->mut_diff[t * scan->rx_count + ra];
			if (v < b->saddle_val) b->saddle_val = v;
		}
	} else if (ta == tb) {
		uint32_t lo = (ra < rb) ? ra : rb, hi = (ra < rb) ? rb : ra, r;
		b->saddle_val = 0x7FFF;
		for (r = lo + 1U; r < hi; r++) {
			int16_t v = scan->mut_diff[ta * scan->rx_count + r];
			if (v < b->saddle_val) b->saddle_val = v;
		}
	} else {
		b->saddle_val = (int16_t)avg;
	}

	b->saddle_ratio = (b->saddle_val >= b->min_peak_val || b->min_peak_val <= 0)
		? 64U
		: (uint8_t)((((uint32_t)(b->saddle_val > 0 ? b->saddle_val : 0)) << 6) / (uint32_t)b->min_peak_val);
}

static void blob_classify(BlobInfo *b, const TouchPipelineCtx *ctx)
{
	if (b->node_count >= s_large_dyn_thresh) {
		b->blob_class = 16U;
		if (b->node_count < s_min_large_nodes)
			s_min_large_nodes = (uint8_t)b->node_count;
		return;
	}

	if (b->peak_count <= 1U) {
		b->blob_class = 2U;
	} else if (s_split_locked == 1U) {
		b->blob_class = s_split_class;
	} else if ((b->flags & 0x100U) != 0U || (s_blob_flags & 2U) == 0U) {
		b->blob_class = ((b->flags & 0x100U) != 0U) ? 4U : 8U;
	} else if ((s_blob_flags & 1U) == 0U) {
		b->blob_class = 4U;
	} else {
		int prev_split = (s_prev_stats.total_blobs == s_prev_stats.single_cnt &&
		                  s_prev_stats.single_cnt >= 2U &&
		                  ctx->prev_peaks->count == ctx->cur_peaks->count &&
		                  b->peak_count == ctx->cur_peaks->count &&
		                  s_prev_stats.mode_tag != s_cur_stats.mode_tag);
		if (prev_split) {
			b->blob_class = 8U;
			s_split_class = 8U;
			s_split_locked = 1U;
		} else {
			int merge;
			if ((b->flags & 0x84U) != 0U) {
				merge = (b->saddle_ratio > 52U && b->total_diff >= 1800 &&
				         b->min_peak_val >= ((27 * b->max_peak_val) >> 5));
			} else {
				merge = ((b->valley_max_3x3 >= 1800U || b->node_count >= 10U) &&
				         (b->valley_max_3x3 > 3400U || b->saddle_ratio > 52U));
			}
			b->blob_class = merge ? 4U : 8U;
		}
	}

	if (b->blob_class != 8U && b->node_count > s_max_norm_nodes)
		s_max_norm_nodes = (uint8_t)b->node_count;
}

static void blob_flood_fill(BlobInfo *b, const PeakList *pl, const ScanFrame *scan, uint32_t seed_idx)
{
	static const int8_t k_dr[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
	static const int8_t k_dt[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
	uint16_t *qbuf = (uint16_t *)dsp_scratch_alloc(140U);
	NodeFifo fifo;

	*b = (BlobInfo){ 0 };
	b->min_rx = 255U;
	b->min_tx = 255U;
	b->min_peak_val = 0x7FFF;

	fifo_init(&fifo, qbuf, 70U);
	s_perim_list->count = 0U;

	const PeakEntry *seed = &pl->entries[seed_idx];
	b->thresh = (int16_t)(((uint32_t)s_blob_thresh_q7 * (uint32_t)seed->val) >> 7);
	fifo_push(&fifo, (uint16_t)(((uint16_t)seed->tx << 8) | seed->rx));

	int32_t e0 = 0, e1 = 0, e2 = 0, e3 = 0;
	uint8_t span_min = 0U;
	uint32_t step_off = (s_cur_stats.mode_tag == 4U) ? 1U : 2U;

	while (!fifo_empty(&fifo)) {
		uint16_t packed = fifo_pop(&fifo);
		uint32_t cr = packed & 0xFFU;
		uint32_t ct = packed >> 8;
		int d;

		for (d = -1; d < 8; d++) {
			int nr = (d < 0) ? (int)cr : (int)cr + k_dr[d];
			int nt = (d < 0) ? (int)ct : (int)ct + k_dt[d];
			if (nr < 0 || nr >= (int)scan->rx_count || nt < 0 || nt >= (int)scan->tx_count)
				continue;

			uint16_t nidx = (uint16_t)((uint32_t)nt * scan->rx_count + (uint32_t)nr);
			if (visited_get(nidx))
				continue;

			int16_t val = scan->mut_diff[nidx];
			if (val < b->thresh) {
				if (s_perim_list->count < 30U) {
					s_perim_list->coords[s_perim_list->count][0] = (uint8_t)nr;
					s_perim_list->coords[s_perim_list->count][1] = (uint8_t)nt;
					s_perim_list->count++;
				}
				visited_set(nidx);
				continue;
			}

			visited_set(nidx);
			b->node_count++;
			if (b->node_count > s_blob_max_nodes)
				b->flags |= 8U;
			if (d >= 0)
				fifo_push(&fifo, (uint16_t)(((uint16_t)nt << 8) | (uint16_t)nr));

			b->total_diff += val;
			if ((b->flags & 8U) == 0U) {
				if ((uint8_t)nr < b->min_rx) b->min_rx = (uint8_t)nr;
				if ((uint8_t)nr > b->max_rx) b->max_rx = (uint8_t)nr;
				if ((uint8_t)nt < b->min_tx) b->min_tx = (uint8_t)nt;
				if ((uint8_t)nt > b->max_tx) b->max_tx = (uint8_t)nt;

				if (b->peak_count < 5U) {
					uint32_t p;
					for (p = 0U; p < pl->count; p++) {
						if (pl->entries[p].rx == (uint8_t)nr && pl->entries[p].tx == (uint8_t)nt) {
							b->peak_idx[b->peak_count++] = (uint8_t)p;
							if (val < b->min_peak_val) b->min_peak_val = val;
							if (val > b->max_peak_val) {
								b->max_peak_val = val;
								b->best_peak_idx = (uint8_t)p;
							}
							break;
						}
					}
				}

				if (val > 0) {
					b->weight_sum += val;
					b->sum_rx     += nr * val;
					b->sum_tx     += nt * val;
					uint32_t axis_n = (scan->rx_count < scan->tx_count) ? scan->rx_count : scan->tx_count;
					uint32_t pos    = (scan->rx_count < scan->tx_count) ? (uint32_t)nr : (uint32_t)nt;
					span_min = (scan->rx_count < scan->tx_count)
						? (uint8_t)(b->max_rx - b->min_rx + 1U)
						: (uint8_t)(b->max_tx - b->min_tx + 1U);
					if (pos == 0U && val > e0) e0 = val;
					if (pos == step_off && val > e1) e1 = val;
					if (pos == axis_n - 1U && val > e2) e2 = val;
					if (pos == axis_n - step_off - 1U && val > e3) e3 = val;
				}
			}
		}
	}

	int32_t r0 = (e0 == 0) ? 0 : ((e1 != 0) ? ((8 * e0) / e1) : 255);
	int32_t r1 = (e2 == 0) ? 0 : ((e3 != 0) ? ((8 * e2) / e3) : 255);
	int32_t er = ((r0 == 0 && r1 == 0) || (r0 != 0 && r1 != 0)) ? 0 : ((r0 > r1) ? r0 : r1);
	if (er > 255) er = 255;
	b->edge_ratio    = (uint8_t)er;
	b->span_min_axis = span_min;

	dsp_scratch_free(140U);
}

static void blob_finalize(BlobInfo *b, TouchPipelineCtx *ctx, const ScanFrame *scan)
{
	/* Border & bounding box flags (0x8C30) */
	uint32_t i;
	b->flags &= ~0x80U;
	for (i = 0U; i < b->peak_count; i++) {
		const PeakEntry *e = &ctx->cur_peaks->entries[b->peak_idx[i]];
		if (e->rx == 0U || e->rx + 1U == scan->rx_count ||
		    e->tx == 0U || e->tx + 1U == scan->tx_count) {
			b->flags |= 0x80U;
			break;
		}
	}
	if ((int)b->max_rx - (int)b->min_rx > 2) b->flags |= 1U;
	if ((int)b->max_tx - (int)b->min_tx > 2) b->flags |= 2U;

	uint32_t mr = b->max_rx + ((b->max_rx + 1U == scan->rx_count) ? 1U : 0U);
	uint32_t mt = b->max_tx + ((b->max_tx + 1U == scan->tx_count) ? 1U : 0U);
	b->center_rx = (uint8_t)((b->min_rx + mr) >> 1);
	b->center_tx = (uint8_t)((b->min_tx + mt) >> 1);

	int32_t sr = b->sum_rx, st = b->sum_tx, w = b->weight_sum;
	if (sr > 0x1FFFF || st > 0x1FFFF) { sr >>= 5; st >>= 5; w >>= 5; }
	if (w > 0) {
		b->cent_rx_q8 = (uint16_t)(((uint32_t)sr << 8) / (uint32_t)w + 128U);
		b->cent_tx_q8 = (uint16_t)(((uint32_t)st << 8) / (uint32_t)w + 128U);
	}

	if (ctx->cur_peaks->max_val > 0 || b->max_peak_val > 0)
		s_water_state = 2U;
	if ((s_water_state & 2U) == 0U)
		b->flags |= 0x100U;

	if (b->peak_count > 1U)
		blob_analyze_valley(b, ctx->cur_peaks, scan);

	blob_classify(b, ctx);

	/* Large-area flag (0x8B7E) */
	uint32_t min_big = (s_prev_stats.big_flag_cnt == 0U)
		? s_blob_large_min
		: (uint32_t)(s_blob_large_min - s_blob_large_hyst);
	if (b->blob_class != 8U && b->node_count >= min_big)
		b->flags |= 0x20U;
	else
		b->flags &= ~0x20U;

	blob_compute_geometry(b, s_perim_list, ctx, scan);
}

void blob_run_pipeline(TouchPipelineCtx *ctx, const ScanFrame *scan, uint8_t mode_tag)
{
	/* Update positive-sum trend (0x9010) */
	int32_t dsum = scan->pos_diff_sum - s_prev_pos_sum;
	if ((dsum > 0 && s_pos_sum_trend > 0) || (dsum < 0 && s_pos_sum_trend < 0) || dsum == 0)
		s_pos_sum_trend += dsum;
	else
		s_pos_sum_trend = dsum;

	s_cur_stats = (BlobFrameStats){ 0 };
	s_cur_stats.mode_tag = mode_tag;

	if (ctx->cur_peaks->count == 0U)
		s_water_state = 2U;

	BlobInfo *blob = (BlobInfo *)dsp_scratch_alloc(64U);
	s_visited_bits = (uint8_t *)dsp_scratch_alloc(40U);
	s_perim_list   = (PerimeterList *)dsp_scratch_alloc(64U);

	uint32_t i;
	for (i = 0U; i < 40U; i++) s_visited_bits[i] = 0U;

	for (i = 0U; i < ctx->cur_peaks->count; i++) {
		const PeakEntry *e = &ctx->cur_peaks->entries[i];
		uint16_t nidx = (uint16_t)((uint32_t)e->tx * scan->rx_count + e->rx);
		if (e->val >= 0 && !visited_get(nidx)) {
			blob_flood_fill(blob, ctx->cur_peaks, scan, i);
			blob_finalize(blob, ctx, scan);
			blob_dispatch_class(blob, ctx);
		}
	}

	dsp_scratch_free(64U);
	dsp_scratch_free(40U);
	dsp_scratch_free(64U);

	/* Update split lock hysteresis (0x8E9C) */
	if (s_cur_stats.total_blobs == 0U || (s_cur_stats.water_flag & 0x100U) != 0U || mode_tag == 4U) {
		s_split_locked = 0U; s_split_debounce = 0U; s_split_class = 0U;
	} else if (s_split_locked == 0U) {
		if (s_cur_stats.merged_cnt != 0U && s_prev_stats.merged_cnt != 0U && s_prev_stats.split_cnt == 0U) {
			if (s_split_debounce > 2U) { s_split_class = 4U; s_split_locked = 1U; }
			else s_split_debounce++;
		} else if (s_cur_stats.split_cnt != 0U && s_prev_stats.split_cnt != 0U && s_prev_stats.merged_cnt == 0U) {
			if (s_split_debounce > 2U) { s_split_class = 8U; s_split_locked = 1U; }
			else s_split_debounce++;
		} else {
			s_split_debounce = 0U;
		}
	} else {
		if ((s_split_class & 4U) != 0U && s_cur_stats.merged_cnt == 0U && s_prev_stats.total_blobs > s_cur_stats.total_blobs) {
			s_split_locked = 0U; s_split_debounce = 0U; s_split_class = 0U;
		} else if ((s_split_class & 8U) != 0U && s_cur_stats.split_cnt == 0U && s_prev_stats.total_blobs > s_cur_stats.total_blobs) {
			s_split_locked = 0U; s_split_debounce = 0U; s_split_class = 0U;
		}
	}

	/* Update dynamic large-object node threshold (0x8F34) */
	int32_t dyn = (int32_t)s_max_norm_nodes + (int32_t)s_blob_hyst_step;
	int32_t alt = (int32_t)s_min_large_nodes - (int32_t)s_blob_hyst_step;
	if (dyn <= alt) dyn = alt;
	if (dyn > (int32_t)s_blob_max_nodes) dyn = s_blob_max_nodes;
	if (dyn < (int32_t)s_blob_max_nodes - (int32_t)s_blob_hyst_step)
		dyn = (int32_t)s_blob_max_nodes - (int32_t)s_blob_hyst_step;
	s_large_dyn_thresh = (uint8_t)dyn;
	s_max_norm_nodes   = 0U;
	s_min_large_nodes  = 255U;

	s_prev_stats = s_cur_stats;
}

/* =========================================================================
 * Aux/Palm Proximity Classifier (0x92F8..0x9628)
 * ========================================================================= */
void aux_palm_init(void)
{
	s_aux_cur_evt      = 0U;
	s_aux_fsm_state    = 0U;
	s_aux_strength     = 0U;
	s_aux_ch_cnt       = 10U;
	s_aux_enabled      = ((g_param_feature_mask & 0x80U) != 0U) ? 1U : 0U;
	s_aux_energy_accum = 0;
	s_aux_frames       = 0U;
	s_aux_armed        = 0U;
}

void aux_palm_schedule(const TouchPipelineCtx *ctx, ScanSchedule *sched)
{
	if ((g_param_feature_mask & 0x80U) != 0U &&
	    ctx->prev_report->touch_count == 0U &&
	    ctx->prev_report->button_mask == 0U) {
		sched->active_flag = 1U;
		sched->scan_mask  |= 0x20U;
		if (s_aux_cur_evt == 3U)
			sched->force_mask = 0x20U;
	}
}

static void aux_palm_fsm_step(void)
{
	if (s_aux_cur_evt == 0U && s_aux_fsm_state == 0U) {
		s_aux_tick_cnt = 0U;
		s_aux_state_enter = 0U;
		return;
	}
	uint32_t t = ++s_aux_tick_cnt;

	switch (s_aux_fsm_state) {
	case 0U:
		if (s_aux_cur_evt == 0U) return;
		if (s_aux_armed == 0U) { s_aux_cur_evt = 0U; s_aux_armed = 1U; return; }
		if (s_aux_cur_evt == 1U)      { s_aux_state_enter = t; s_aux_fsm_state = 2U; }
		else if (s_aux_cur_evt == 2U) { s_aux_state_enter = t; s_aux_fsm_state = 4U; }
		break;
	case 1U:
		if (s_aux_cur_evt == 0U) { s_aux_state_enter = t; s_aux_fsm_state = 3U; }
		break;
	case 2U:
		if (s_aux_cur_evt == 0U)      { s_aux_fsm_state = 0U; s_aux_armed = 0U; }
		else if (s_aux_cur_evt == 1U) { if (t - s_aux_state_enter >= 3U) s_aux_fsm_state = 1U; }
		else if (s_aux_cur_evt == 2U) { s_aux_state_enter = t; s_aux_fsm_state = 4U; }
		break;
	case 3U:
		if (s_aux_cur_evt == 1U || s_aux_cur_evt == 2U) s_aux_fsm_state = 1U;
		else if (s_aux_cur_evt == 0U && t != s_aux_state_enter) { s_aux_fsm_state = 0U; s_aux_armed = 0U; }
		break;
	case 4U:
		if (s_aux_cur_evt == 0U)      { s_aux_cur_evt = 0U; s_aux_fsm_state = 0U; s_aux_armed = 0U; }
		else if (s_aux_cur_evt == 1U) { s_aux_state_enter = t; s_aux_fsm_state = 2U; }
		else if (s_aux_cur_evt == 2U && t - s_aux_state_enter >= 10U) s_aux_fsm_state = 1U;
		break;
	default:
		break;
	}
}

void aux_palm_update(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	if ((g_param_feature_mask & 0x80U) == 0U) {
		s_aux_enabled = 0U;
		return;
	}
	if (s_aux_enabled == 0U)
		aux_palm_init();

	if (s_aux_fsm_state != 1U && s_aux_fsm_state != 3U) {
		if ((ctx->prev_report->touch_count != 0U || ctx->prev_report->button_mask != 0U) &&
		    ctx->prev_report->large_object == 0U) {
			s_aux_fsm_state = 0U;
			s_aux_armed = 0U;
			ctx->cur_report->report_flags |= 8U;
			return;
		}
	}

	if (ctx->prev_report->large_object != 0U) {
		s_aux_fsm_state = 1U;
		ctx->cur_report->touch_mode = 1U;
		ctx->cur_report->report_flags |= 8U;
	}

	if (scan->aux_diff == NULL || (scan->scan_mask & 0x20U) == 0U) {
		if (s_aux_fsm_state == 1U || s_aux_fsm_state == 3U) {
			ctx->cur_report->report_flags |= 8U;
			ctx->cur_report->touch_mode = 1U;
			ctx->cur_report->pad[0] = s_aux_strength;
		}
		return;
	}

	s_aux_sum_raw = 0;
	s_aux_hi_cnt  = 0U;
	s_aux_vhi_cnt = 0U;
	s_aux_frames++;

	int i;
	for (i = 2; i < (int)s_aux_ch_cnt - 2; i++) {
		int16_t v = scan->aux_diff[i];
		s_aux_sum_raw += v;
		if (v > 100)  s_aux_hi_cnt++;
		if (v > 1000) s_aux_vhi_cnt++;
	}

	int32_t avg = s_aux_sum_raw / 6;
	int32_t energy = avg * (int32_t)s_aux_hi_cnt;
	int32_t scaled = energy / 39;
	s_aux_strength = (scaled < 0) ? 0U : ((scaled > 255) ? 255U : (uint8_t)scaled);
	s_aux_energy_accum += energy;

	if (s_aux_energy_accum >= 800) {
		s_aux_cur_evt = ((s_aux_vhi_cnt <= 4U && s_aux_vhi_cnt != 0U) || s_aux_hi_cnt <= 8U) ? 2U : 1U;
	} else if (s_aux_energy_accum >= 200 && (s_aux_fsm_state == 1U || s_aux_fsm_state == 3U)) {
		s_aux_cur_evt = 1U;
	} else {
		s_aux_cur_evt = (s_aux_frames >= 30U) ? 0U : 3U;
	}

	if (s_aux_cur_evt != 3U) {
		s_aux_energy_accum = 0;
		s_aux_frames = 0U;
		aux_palm_fsm_step();
		ctx->cur_report->report_flags |= 8U;
		if (s_aux_fsm_state == 1U || s_aux_fsm_state == 3U)
			ctx->cur_report->touch_mode = 1U;
		ctx->cur_report->pad[0] = s_aux_strength;
	}
}

/* =========================================================================
 * Finger Detector & Ghost Suppression (0x963C..0x98BA)
 * ========================================================================= */
void finger_init(void)
{
	s_finger_thresh    = 125;
	s_finger_bmult     = 2U;
	s_finger_deb       = 1U;
	s_finger_diff_mode = 0U;
	s_finger_ghost_en  = 1U;
	blob_set_params(255U, 10U, 8U, 2U, 1, 80U);
	s_blob_flags = 3U;
}

int finger_detect(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	if ((g_param_feature_mask & 1U) == 0U)
		return 0;

	if (scan->noise_state > 1U) {
		s_finger_thresh    = 160;
		s_finger_bmult     = 4U;
		s_finger_deb       = 8U;
		s_finger_diff_mode = 1U;
		s_finger_ghost_en  = 1U;
	} else {
		if (scan->freq_index != 0U) {
			int32_t dyn = ctx->cur_peaks->max_val >> 1;
			s_finger_thresh = (dyn < 125) ? 125 : (int16_t)dyn;
			s_finger_deb    = 5U;
		} else {
			s_finger_thresh = 125;
			s_finger_deb    = 1U;
		}
		s_finger_bmult     = 2U;
		s_finger_diff_mode = 0U;
		s_finger_ghost_en  = 0U;
	}

	peak_find_panel(ctx, scan, s_finger_thresh, cfg_i16(0x02C6U), s_finger_bmult);
	peak_dedupe_prev(ctx, cfg_i16(0x0368U));
	return (ctx->cur_peaks->count != 0U) ? 1 : 0;
}

static void finger_suppress_ghosts(TouchPipelineCtx *ctx)
{
	if (s_finger_ghost_en == 0U || ctx->cur_report->touch_count <= ctx->prev_report->touch_count)
		return;

	TouchReportFrame *rep = ctx->cur_report;
	PeakList *pl = ctx->cur_peaks;
	uint32_t i;
	for (i = 0U; i < rep->touch_count; i++) {
		uint8_t p_i = rep->touches[i].event_and_id & 0x3FU;
		uint8_t best_p = p_i;
		int32_t best_sum = pl->entries[p_i].nbr_sum;
		uint8_t rx_i = pl->entries[i].rx;
		uint32_t j;
		for (j = 0U; j < rep->touch_count; j++) {
			if (j == i) continue;
			uint8_t p_j = rep->touches[j].event_and_id & 0x3FU;
			int dr = (int)rx_i - (int)pl->entries[p_j].rx;
			if (dr < 0) dr = -dr;
			if (dr < 4 && pl->entries[p_j].nbr_sum > best_sum) {
				best_sum = pl->entries[p_j].nbr_sum;
				best_p = p_j;
			}
		}
		if (best_p != p_i) {
			if ((uint32_t)pl->entries[p_i].nbr_sum * 100U < (uint32_t)best_sum * 75U) {
				touch_remove_record(ctx, i);
				i--;
			} else if (rep->touches[i].reserved10 < 2U) {
				rep->touches[i].reserved10 = 2U;
			}
		}
	}
}

void finger_process(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	if ((g_param_feature_mask & 1U) == 0U)
		return;

	uint8_t large_min = 10U;
	int split_en = 1;
	if (scan->noise_state > 1U)
		peak_sort_desc(ctx);

	if (scan->self_cap_active == 0U || scan->freq_index == 0U) {
		if (scan->noise_state > 1U) {
			large_min = 12U;
			split_en  = 0;
		}
	} else {
		split_en = 0;
	}

	blob_set_params(255U, large_min, 8U, 2U, split_en, 80U);
	blob_run_pipeline(ctx, scan, 3U);
	peak_set_debounce(ctx, scan, 0U, 15U, s_finger_deb);
	finger_suppress_ghosts(ctx);
	peak_save_prev(ctx);
	coord_clip_and_scale(ctx, scan, s_finger_diff_mode, 400);
}
