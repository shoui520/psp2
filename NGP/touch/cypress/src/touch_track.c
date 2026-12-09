/*
 * touch_track.c - Top-Level Touch Engine, Mode State Machine (Idle/Finger/Glove),
 * Hungarian Multi-Finger ID Tracker, Edge Suppression, Velocity-Adaptive IIR Filter,
 * Touch Major/Minor Geometry, Capacitive Button FSM & Event Hysteresis Deadband.
 *
 * Reimplements original firmware 0x5708..0x6F7E and 0x9AA0..0xA642.
 */
#include "touch_dsp.h"

/* =========================================================================
 * Scratch Bump Allocator (original 0x200001FC / 0x20000200, 700 bytes max)
 * ========================================================================= */
static uint8_t *s_scratch_ptr  = NULL;
static uint16_t s_scratch_free = 0U;

void dsp_scratch_reset(void *base, uint16_t size)
{
	uintptr_t p = (uintptr_t)base;
	if ((p & 3U) != 0U)
		p = (p + 3U) & ~(uintptr_t)3U;
	s_scratch_ptr  = (uint8_t *)p;
	s_scratch_free = size;
}

void *dsp_scratch_alloc(uint16_t bytes)
{
	if ((bytes & 3U) != 0U)
		bytes = (uint16_t)((bytes + 3U) & ~3U);
	if (s_scratch_free < bytes)
		return NULL;
	void *p = s_scratch_ptr;
	s_scratch_ptr  += bytes;
	s_scratch_free = (uint16_t)(s_scratch_free - bytes);
	return p;
}

void dsp_scratch_free(uint16_t bytes)
{
	if ((bytes & 3U) != 0U)
		bytes = (uint16_t)((bytes + 3U) & ~3U);
	if ((uint32_t)s_scratch_free + bytes <= 700U) {
		s_scratch_free = (uint16_t)(s_scratch_free + bytes);
		s_scratch_ptr -= bytes;
	}
}

/* =========================================================================
 * Engine & Tracking State (0x20000204..0x200003BB, 0x200011F0..0x20001743)
 * ========================================================================= */
static TouchReportFrame s_cur_report;        /* 0x200011F0 */
static TouchReportFrame s_prev_report;       /* 0x200012A2 */
static PeakList         s_cur_peaks;         /* 0x20001354 */
static PeakList         s_prev_peaks;        /* 0x200013D8 */
static TouchPipelineCtx s_pipe_ctx;          /* 0x2000145C */
static PanelGeometry    s_panel_geom;        /* 0x20001470 */
static ScanSchedule     s_scan_sched;        /* 0x2000147C */

/* Event-emitter hysteresis state (0x20000204..0x20000209, 0x200014AC..0x20001571) */
static uint8_t          s_evt_active   = 0U; /* 0x20000204 */
static uint16_t         s_evt_moving   = 0U; /* 0x20000208 */
static TouchReportFrame s_evt_report;        /* 0x200014AC */
static uint16_t         s_evt_dist2[10];     /* 0x2000155E */

/* Hungarian multi-finger ID tracker state (0x2000020A..0x20000219, 0x20001572..0x20001623) */
static uint8_t     s_trk_prev_cnt      = 0U; /* 0x2000020A */
static uint8_t     s_trk_full_flag     = 0U; /* 0x2000020B */
static uint16_t    s_trk_cur_active    = 0U; /* 0x2000020C */
static uint16_t    s_trk_prev_active   = 0U; /* 0x2000020E */
static uint16_t    s_trk_cur_pending   = 0U; /* 0x20000210 */
static uint16_t    s_trk_prev_pending  = 0U; /* 0x20000212 */
static uint16_t    s_trk_cur_suppr     = 0U; /* 0x20000214 */
static uint16_t    s_trk_prev_suppr    = 0U; /* 0x20000216 */
static uint16_t    s_trk_edge_mask     = 0U; /* 0x20000218 */
static TouchRecord s_trk_prev_recs[10];      /* 0x20001572 */
static uint8_t     s_trk_pend_deb[32];       /* 0x20001602 */

/* Mode state machine (0x2000021C..0x2000022F, 0x20001624..0x20001663) */
static uint8_t   s_mode_fall_armed     = 0U; /* 0x2000021C */
static uint8_t   s_cur_touch_mode      = 0U; /* 0x2000021D (0=idle, 1=wakeup, 2=glove, 3=finger) */
static uint8_t   s_prev_sched_mode     = 0U; /* 0x2000021E */
static uint8_t   s_mode_trans_pend     = 0U; /* 0x2000021F */
static Stopwatch s_idle_sw;                  /* 0x20000220 */
static uint16_t  s_mode_hold_ms[4];          /* 0x20000228 */
static Stopwatch s_detect_sw[4];             /* 0x20001624 */
static Stopwatch s_exit_sw[4];               /* 0x20001644 */

/* Capacitive button state (0x2000039E..0x200003B3) */
static uint8_t  s_btn_scan_flags       = 0U; /* 0x2000039E */
static uint8_t  s_btn_mode             = 0U; /* 0x2000039F */
static uint16_t s_btn_state_mask       = 0U; /* 0x200003A0 */
static uint16_t s_btn_prev_mask        = 0U; /* 0x200003A4 */
static uint16_t s_btn_inhibit_mask     = 0U; /* 0x200003A6 */
static uint8_t  s_btn_deb_cnt[4];            /* 0x200003A8 */
static uint32_t s_btn_cfg_off          = 0x0388U; /* 0x200003AC -> 0xF488 */
static uint8_t  s_btn_glove_deb        = 1U; /* 0x200003B0 */
static uint8_t  s_btn_cooldown         = 0U; /* 0x200003B1 */
static uint8_t  s_btn_glove_mask       = 0U; /* 0x200003B2 */

/* IIR coordinate filter state (0x200003B4..0x200003BB, 0x2000167C..0x20001743) */
typedef struct FilterTrack {
	uint16_t x;
	uint16_t y;
	uint16_t major_q8;
	uint16_t minor_q8;
	int8_t   orient;
	uint8_t  z;
	uint8_t  track_id;
	uint8_t  pad;
	uint32_t x_q5;
	uint32_t y_q5;
} FilterTrack;

static uint8_t     s_flt_prev_cnt = 0U; /* 0x200003B4 */
static uint32_t    s_flt_cfg_off  = 0x03D8U; /* 0xF4D8 / 0xF4E8 */
static FilterTrack s_flt_tracks[10];    /* 0x2000167C */

/* =========================================================================
 * Coordinate Clipping & Scaling (0x6D78..0x6F7E)
 * ========================================================================= */
static int coord_clip_axis(int max_res, int hi_margin, int lo_margin, int *val)
{
	int v = *val;
	int clipped = 0;
	if (v < 0) v = 0;
	if (v > max_res + hi_margin + lo_margin - 1)
		v = max_res + hi_margin + lo_margin - 1;
	v -= lo_margin;
	if (v < 0) {
		v = 0;
		if (lo_margin > 0) clipped = 1;
	}
	if (v > max_res - 1) {
		v = max_res - 1;
		if (hi_margin != 0) clipped = 1;
	}
	*val = v;
	return clipped;
}

void coord_clip_and_scale(TouchPipelineCtx *ctx, const ScanFrame *scan,
                          int use_diff_mode, int z_scale)
{
	int32_t *patch = (int32_t *)dsp_scratch_alloc(100U);
	if (patch != NULL) {
		centroid_interpolate_all(ctx, scan, use_diff_mode, patch,
		                         cfg_u8(0x0308U), cfg_u8(0x0309U));
		dsp_scratch_free(100U);
	}

	TouchReportFrame *rep = ctx->cur_report;
	int lo_x = cfg_u8(0x0300U), hi_x = cfg_u8(0x0301U);
	int lo_y = cfg_u8(0x0302U), hi_y = cfg_u8(0x0303U);
	int i;

	for (i = (int)rep->touch_count - 1; i >= 0; i--) {
		int x = rep->touches[i].x;
		int y = rep->touches[i].y;
		if (coord_clip_axis(PANEL_RES_X, hi_x, lo_x, &x) != 0 ||
		    coord_clip_axis(PANEL_RES_Y, hi_y, lo_y, &y) != 0) {
			touch_remove_record(ctx, (uint32_t)i);
		} else {
			TouchRecord *r = &rep->touches[i];
			uint16_t mag = (uint16_t)(r->reserved0 | ((uint16_t)r->reserved1 << 8));
			uint32_t z = (((uint32_t)mag << 7) * (uint32_t)z_scale) >> 15;
			r->x = (uint16_t)x;
			r->y = (uint16_t)y;
			r->z = (z > 255U) ? 255U : (uint8_t)z;
		}
	}
	ctx->prev_report->touch_count = rep->touch_count;
}

static void coord_init_geometry(TouchPipelineCtx *ctx)
{
	uint32_t total_x = (uint32_t)(cfg_u8(0x0300U) + cfg_u8(0x0301U) + PANEL_RES_X) << 8;
	uint32_t total_y = (uint32_t)(cfg_u8(0x0302U) + cfg_u8(0x0303U) + PANEL_RES_Y) << 8;
	ctx->geom->scale_x_q8 = total_x / PANEL_TX_COUNT;
	ctx->geom->scale_y_q8 = total_y / PANEL_RX_COUNT;
	ctx->geom->pitch_x_mm = (uint8_t)((PANEL_LEN_X_01MM / 10U) / PANEL_TX_COUNT);
	ctx->geom->pitch_y_mm = (uint8_t)((PANEL_LEN_Y_01MM / 10U) / PANEL_RX_COUNT);
	centroid_init(ctx);
	blob_init(ctx);
}

/* =========================================================================
 * Touch Major/Minor/Orientation Geometry (0xA41C..0xA642)
 * ========================================================================= */
void touch_geometry_init(void)
{
	g_param_geom_flags = 1U;
}

void blob_compute_geometry(const BlobInfo *blob, const PerimeterList *perim,
                           TouchPipelineCtx *ctx, const ScanFrame *scan)
{
	uint16_t col_max[24], row_max[24];
	uint32_t i;
	for (i = 0U; i < 24U; i++) { col_max[i] = 0U; row_max[i] = 0U; }

	uint32_t min_r = 255U, max_r = 0U, min_t = 255U, max_t = 0U;
	for (i = 0U; i < perim->count; i++) {
		uint32_t r = perim->coords[i][0];
		uint32_t t = perim->coords[i][1];
		int16_t v = scan->mut_diff[t * scan->rx_count + r];
		if (r > max_r) max_r = r;
		if (r < min_r) min_r = r;
		if (t > max_t) max_t = t;
		if (t < min_t) min_t = t;
		if (v > 0 && (uint16_t)v > col_max[r]) col_max[r] = (uint16_t)v;
		if (v > 0 && (uint16_t)v > row_max[t]) row_max[t] = (uint16_t)v;

		/* Step 1 node inward toward blob center */
		uint32_t ir = (r < blob->center_rx) ? (r + 1U) : ((r > blob->center_rx) ? (r - 1U) : r);
		uint32_t it = (t < blob->center_tx) ? (t + 1U) : ((t > blob->center_tx) ? (t - 1U) : t);
		int16_t iv = scan->mut_diff[it * scan->rx_count + ir];
		if (iv > 0 && (uint16_t)iv > col_max[ir]) col_max[ir] = (uint16_t)iv;
		if (iv > 0 && (uint16_t)iv > row_max[it]) row_max[it] = (uint16_t)iv;
	}

	uint32_t acc = 0U, wsum = 0U;
	for (i = min_r + 1U; i < max_r; i++) { acc += 16U * col_max[i]; wsum += 16U; }
	for (i = min_t + 1U; i < max_t; i++) { acc += 16U * row_max[i]; wsum += 16U; }

	uint32_t min_big = (uint32_t)blob_get_large_min() + (uint32_t)blob_get_large_hyst();
	if (blob->node_count <= min_big) {
		uint32_t extra = min_big - blob->node_count;
		acc  += 16U * (uint32_t)blob_get_peak_ref() * extra;
		wsum += 16U * extra;
	}

	uint32_t norm = (wsum != 0U) ? (acc / wsum) : 1U;
	if (norm == 0U) norm = 1U;

	uint32_t span_r = 0U, span_t = 0U;
	for (i = min_r; i <= max_r && i < 24U; i++) span_r += ((uint32_t)col_max[i] << 8) / norm;
	for (i = min_t; i <= max_t && i < 24U; i++) span_t += ((uint32_t)row_max[i] << 8) / norm;

	uint32_t maj = (200U * span_r * ctx->geom->pitch_y_mm) >> 18;
	uint32_t min = (200U * span_t * ctx->geom->pitch_x_mm) >> 18;
	TouchRecord *rec = &ctx->cur_report->touches[ctx->cur_report->touch_count];

	if ((g_param_geom_flags & 1U) != 0U) {
		rec->flags |= 4U;
		rec->major_axis = (uint8_t)maj;
		rec->minor_axis = (uint8_t)min;
	}
	if ((g_param_geom_flags & 2U) != 0U) {
		rec->flags |= 0x10U;
		rec->orientation = 0;
	}
}

void touch_geometry_compute(const void *blob, const uint8_t *perimeter,
                            void *ctx, const ScanFrame *scan)
{
	blob_compute_geometry((const BlobInfo *)blob, (const PerimeterList *)perimeter,
	                      (TouchPipelineCtx *)ctx, scan);
}

/* =========================================================================
 * Glove/Hover Detector & Processor (0x9FCC..0xA0AE)
 * ========================================================================= */
static int glove_detect(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	if ((g_param_feature_mask & 2U) == 0U || scan->noise_state > 1U)
		return 0;

	peak_find_panel(ctx, scan, cfg_i16(0x03C4U), cfg_i16(0x02C8U), 4);
	if (ctx->cur_peaks->max_val > 150) {
		ctx->cur_peaks->count = 0U;
		return 0;
	}
	peak_dedupe_prev(ctx, cfg_i16(0x03C2U));
	peak_filter_ratio(ctx, scan, 1);
	return (ctx->cur_peaks->count != 0U) ? 1 : 0;
}

static void glove_process(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	blob_set_params(40U, 10U, 0U, 0U, 0, 64U);
	blob_run_pipeline(ctx, scan, 2U);
	touch_filter_by_debounce(ctx, 4U);
	peak_set_debounce(ctx, scan, 2U, 0U, 0U);
	peak_save_prev(ctx);
	coord_clip_and_scale(ctx, scan, 0, 10);

	uint32_t i;
	for (i = 0U; i < ctx->cur_report->touch_count; i++)
		ctx->cur_report->touches[i].object_type = 0U;
}

/* =========================================================================
 * Self-Cap Wakeup Detector & Mode State Machine (0x69E0..0x6D5A)
 * ========================================================================= */
static int wakeup_detect_self_cap(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	(void)ctx;
	if (scan->noise_state > 1U)
		return 1;
	int16_t thresh = cfg_i16(0x02FEU);
	uint32_t i;
	if ((scan->scan_mask & 2U) != 0U) {
		for (i = 0U; i < scan->rx_count; i++) {
			if (scan->self_rx_diff[i] > thresh) return 1;
		}
	}
	if ((scan->scan_mask & 4U) != 0U) {
		for (i = 0U; i < scan->tx_count; i++) {
			if (scan->self_tx_diff[i] > thresh) return 1;
		}
	}
	return 0;
}

static int detect_fallback_idle(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	(void)scan; (void)ctx;
	return -1;
}

static void process_noop(const ScanFrame *scan, TouchPipelineCtx *ctx)
{
	(void)scan; (void)ctx;
}

typedef struct ModeRule {
	int      (*detect)(const ScanFrame *, TouchPipelineCtx *);
	uint32_t   hold_ms;
	uint8_t    next_mode;
	void     (*process)(const ScanFrame *, TouchPipelineCtx *);
} ModeRule;

/* Exact mode transition table from initialized .data (0x20000230..0x2000033C) */
static const ModeRule k_mode_rules[4][4] = {
	/* Mode 0: Idle */
	{
		{ wakeup_detect_self_cap, 0U, 1U, process_noop },
		{ detect_fallback_idle,   0U, 0U, process_noop },
		{ detect_fallback_idle,   0U, 0U, process_noop },
		{ detect_fallback_idle,   0U, 0U, process_noop },
	},
	/* Mode 1: Active Wakeup */
	{
		{ finger_detect,          0U, 3U, finger_process },
		{ glove_detect,           0U, 2U, glove_process },
		{ wakeup_detect_self_cap, 0U, 1U, process_noop },
		{ detect_fallback_idle,   0U, 0U, process_noop },
	},
	/* Mode 2: Glove / Hover */
	{
		{ glove_detect,           0U, 2U, glove_process },
		{ finger_detect,          0U, 3U, finger_process },
		{ wakeup_detect_self_cap, 0U, 1U, process_noop },
		{ detect_fallback_idle,   0U, 0U, process_noop },
	},
	/* Mode 3: Finger */
	{
		{ finger_detect,          0U, 3U, finger_process },
		{ wakeup_detect_self_cap, 0U, 1U, process_noop },
		{ detect_fallback_idle,   0U, 0U, process_noop },
		{ detect_fallback_idle,   0U, 0U, process_noop },
	},
};

static void mode_fsm_init(void)
{
	int i;
	s_cur_touch_mode  = 0U;
	s_mode_trans_pend = 0U;
	for (i = 0; i < 4; i++) {
		s_mode_hold_ms[i] = 0U;
		sw_stop(&s_detect_sw[i]);
		sw_stop(&s_exit_sw[i]);
	}
	sw_stop(&s_idle_sw);
}

static void mode_fsm_update_schedule(uint8_t mode, const ScanFrame *scan, ScanSchedule *sched)
{
	sw_start(scan->timestamp_ms, &s_idle_sw);
	if (g_param_self_cap_en == 1U)
		sched->scan_mask |= 4U;
	if (scan->noise_state >= 2U)
		sched->scan_mask |= 1U;

	if (mode == 0U) {
		sched->scan_mode = 0U;
		if (g_boot_params.param_bytes[0x14] != 0U)
			sched->scan_mask = (uint16_t)((sched->scan_mask & ~6U) | 4U);
		else
			sched->scan_mask |= 1U;
		sched->pipelined = 0U;
	} else if (mode == 1U) {
		sched->scan_mode   = 0U;
		sched->scan_mask  |= 1U;
		sched->active_flag = 1U;
	} else {
		sched->scan_mode   = (mode == 2U) ? 1U : 0U;
		sched->scan_mask  |= 1U;
		sched->active_flag = 1U;
	}

	if (sched->active_flag != 0U) {
		sw_restart(scan->timestamp_ms, &s_idle_sw);
		sched->interval_ms = g_boot_params.param_bytes[0x15];
	} else {
		sched->interval_ms = param_get_u16(0x16U);
		if (g_boot_params.param_bytes[0x1C] != 0U &&
		    sw_expired(scan->timestamp_ms, &s_idle_sw, param_get_u16(0x1AU)) == 1) {
			sched->interval_ms = param_get_u16(0x18U);
		}
	}

	if (((s_prev_sched_mode == 0U || s_prev_sched_mode == 1U) && mode != s_prev_sched_mode) ||
	    s_mode_trans_pend != 0U) {
		sched->interval_ms = 0U;
		sched->mode_flag   = 1U;
	}
	s_prev_sched_mode = mode;
}

static void mode_fsm_step(const ScanFrame *scan, TouchPipelineCtx *ctx, ScanSchedule *sched)
{
	uint8_t next_mode = s_cur_touch_mode;
	s_mode_trans_pend = 0U;

	int has_mut = (scan->scan_mask & 1U) != 0U;
	if (scan->noise_state < 2U) {
		if (s_cur_touch_mode == 0U && g_boot_params.param_bytes[0x14] != 0U) {
			if ((scan->scan_mask & 6U) == 0U) {
				mode_fsm_update_schedule(s_cur_touch_mode, scan, sched);
				return;
			}
		} else if (!has_mut || (s_cur_touch_mode != 0U && g_param_self_cap_en == 1U && (scan->scan_mask & 4U) == 0U)) {
			mode_fsm_update_schedule(s_cur_touch_mode, scan, sched);
			return;
		}
	} else if (!has_mut) {
		mode_fsm_update_schedule(s_cur_touch_mode, scan, sched);
		return;
	}

	if (s_cur_touch_mode == 0U && (g_boot_params.param_bytes[0x14] == 0U || (scan->mut_diff != NULL && has_mut)))
		s_cur_touch_mode = 1U;

	ctx->cur_report->report_flags |= 0x11U;

	uint32_t r;
	for (r = 0U; r < 4U; r++) {
		const ModeRule *rule = &k_mode_rules[s_cur_touch_mode][r];
		int det = rule->detect(scan, ctx);
		if (det == -1) {
			next_mode = rule->next_mode;
			break;
		}
		if (det == 1) {
			sw_start(scan->timestamp_ms, &s_detect_sw[r]);
			if (sw_expired(scan->timestamp_ms, &s_detect_sw[r], rule->hold_ms) == 1) {
				int k;
				next_mode = rule->next_mode;
				rule->process(scan, ctx);
				for (k = 0; k < 4; k++) sw_stop(&s_detect_sw[k]);
				sw_stop(&s_exit_sw[next_mode]);
				if (next_mode >= 2U)
					s_mode_fall_armed = 0U;
			} else {
				s_mode_trans_pend = 1U;
				ctx->prev_peaks->count = 0U;
				ctx->cur_peaks->count  = 0U;
			}
			break;
		}
		ctx->prev_peaks->count = 0U;
		ctx->cur_peaks->count  = 0U;
		sw_stop(&s_detect_sw[r]);
	}

	if (s_cur_touch_mode > next_mode && s_cur_touch_mode >= 2U) {
		if (s_mode_fall_armed == 0U) {
			blob_run_pipeline(ctx, scan, 1U);
			s_mode_fall_armed = 1U;
		}
		sw_start(scan->timestamp_ms, &s_exit_sw[s_cur_touch_mode]);
		if (sw_expired(scan->timestamp_ms, &s_exit_sw[s_cur_touch_mode], s_mode_hold_ms[s_cur_touch_mode]) != 0) {
			next_mode = 0U;
			sw_stop(&s_exit_sw[s_cur_touch_mode]);
		} else {
			next_mode = s_cur_touch_mode;
		}
	}

	mode_fsm_update_schedule(next_mode, scan, sched);
	blob_update_prev_pos_sum(scan);
	s_cur_touch_mode = next_mode;
}

/* =========================================================================
 * Hungarian Multi-Finger ID Tracker & Edge Suppression (0x6040..0x69D6)
 * ========================================================================= */
static void tracker_init_params(void)
{
	uint32_t i;
	for (i = 0U; i < 24U; i++)
		g_boot_params.param_bytes[0x24U + i] = g_tt_config[0x02D8U + i];
}

static void tracker_reset(void)
{
	s_trk_prev_cnt     = 0U;
	s_trk_cur_active   = 0U;
	s_trk_prev_active  = 0U;
	s_trk_cur_pending  = 0U;
	s_trk_prev_pending = 0U;
	s_trk_cur_suppr    = 0U;
	s_trk_prev_suppr   = 0U;
	s_trk_edge_mask    = 0U;
}

static void tracker_mark_id(uint32_t id)
{
	if (id < 16U)      s_trk_cur_active  |= (uint16_t)(1U << id);
	else if (id < 32U) s_trk_cur_pending |= (uint16_t)(1U << (id - 16U));
	else               s_trk_cur_suppr   |= (uint16_t)(1U << (id - 32U));
}

static void tracker_clear_id(uint32_t id)
{
	if (id < 16U)      s_trk_cur_active  &= (uint16_t)~(1U << id);
	else if (id < 32U) s_trk_cur_pending &= (uint16_t)~(1U << (id - 16U));
	else               s_trk_cur_suppr   &= (uint16_t)~(1U << (id - 32U));
}

static uint32_t tracker_alloc_id(uint16_t used_mask, uint32_t base)
{
	uint32_t i;
	for (i = 0U; i <= 6U; i++) {
		if ((used_mask & (1U << i)) == 0U)
			return base + i;
	}
	return 255U;
}

static int tracker_in_edge_zone(uint32_t x, uint32_t y, uint32_t res_x, uint32_t res_y)
{
	uint16_t e_l = param_get_u16(0x28U), e_r = param_get_u16(0x2AU);
	uint16_t c_l = param_get_u16(0x2CU), c_r = param_get_u16(0x2EU);
	uint16_t e_t = param_get_u16(0x30U), e_b = param_get_u16(0x32U);
	uint16_t c_t = param_get_u16(0x34U), c_b = param_get_u16(0x36U);

	int on_edge = (x <= e_l) || (x >= res_x - e_r) || (y <= e_t) || (y >= res_y - e_b);
	if (!on_edge) return 0;
	if (x < c_l && y < c_t) return 0;
	if (x < c_l && y > res_y - c_b) return 0;
	if (x > res_x - c_r && y < c_t) return 0;
	if (x > res_x - c_r && y > res_y - c_b) return 0;
	return 1;
}

static int tracker_check_edge_suppress(uint32_t id, uint32_t x, uint32_t y,
                                       uint32_t res_x, uint32_t res_y, int is_new, int no_active)
{
	if (g_boot_params.param_bytes[0x38] != 0U && no_active)
		return 0;
	int in_zone = tracker_in_edge_zone(x, y, res_x, res_y);
	uint16_t bit = (uint16_t)(1U << (id - 32U));

	if (is_new) {
		if (!in_zone) { s_trk_edge_mask &= (uint16_t)~bit; return 0; }
		s_trk_edge_mask |= bit;
	} else if ((s_trk_edge_mask & bit) == 0U) {
		return 0;
	}
	if (g_boot_params.param_bytes[0x39] == 0U && !in_zone) {
		s_trk_edge_mask &= (uint16_t)~bit;
		return 0;
	}
	return 1;
}

static void tracker_build_costs(const TouchReportFrame *rep, uint32_t *cost_mat)
{
	uint32_t n_cur  = rep->touch_count;
	uint32_t n_prev = s_trk_prev_cnt;
	uint32_t rows = (n_cur >= n_prev) ? n_cur : n_prev;
	uint32_t cols = (n_cur >= n_prev) ? n_prev : n_cur;
	uint32_t r, c;

	for (r = 0U; r < rows; r++) {
		for (c = 0U; c < cols; c++) {
			const TouchRecord *rc = (n_cur >= n_prev) ? &rep->touches[r] : &rep->touches[c];
			const TouchRecord *rp = (n_cur >= n_prev) ? &s_trk_prev_recs[c] : &s_trk_prev_recs[r];
			int32_t dx = (int32_t)rp->x - (int32_t)rc->x;
			int32_t dy = (int32_t)rp->y - (int32_t)rc->y;
			cost_mat[10U * r + c] = (uint32_t)(dx * dx + dy * dy);
		}
	}
}

/* Kuhn-Munkres (Hungarian) minimum-weight bipartite assignment (original 0x6758) */
static void tracker_hungarian(int n_rows, int n_cols, int8_t *out_match, const uint32_t *cost)
{
	int32_t u[10], v[10], minv[10];
	int8_t  way[10], used[10], p[10];
	int i, j;

	for (i = 0; i < n_cols; i++) u[i] = 0;
	for (i = 0; i < n_rows; i++) { v[i] = 0; p[i] = -1; }

	for (j = 0; j < n_cols; j++) {
		for (i = 0; i < n_rows; i++) {
			used[i] = 0; way[i] = -1; minv[i] = 0x7FFFFFFF;
		}
		int cur_col = j, prev_row = -1, best_row = -1;
		while (cur_col != -1) {
			best_row = -1;
			for (i = 0; i < n_rows; i++) {
				if (used[i] == 0) {
					int32_t cur = (int32_t)cost[10 * i + cur_col] - v[i] - u[cur_col];
					if (cur < minv[i]) { minv[i] = cur; way[i] = (int8_t)prev_row; }
					if (best_row == -1 || minv[i] < minv[best_row]) best_row = i;
				}
			}
			int32_t delta = minv[best_row];
			for (i = 0; i < n_rows; i++) {
				if (used[i] != 0) { u[p[i]] += delta; v[i] -= delta; }
				else              { minv[i] -= delta; }
			}
			u[j] += delta;
			used[best_row] = 1;
			cur_col  = p[best_row];
			prev_row = best_row;
		}
		while (way[best_row] != -1) {
			int pr = way[best_row];
			p[best_row] = p[pr];
			best_row = pr;
		}
		p[best_row] = (int8_t)j;
	}

	for (i = 0; i < n_rows; i++) {
		if (p[i] != -1)
			out_match[p[i]] = (int8_t)i;
	}
}

static void tracker_copy_matched(TouchReportFrame *rep, uint32_t cur_i, uint32_t prev_i)
{
	TouchRecord *rc = &rep->touches[cur_i];
	const TouchRecord *rp = &s_trk_prev_recs[prev_i];
	rc->event_and_id = rp->event_and_id;
	uint16_t age = (uint16_t)((rp->reserved0 | ((uint16_t)rp->reserved1 << 8)) + 1U);
	rc->reserved0 = (uint8_t)(age & 0xFFU);
	rc->reserved1 = (uint8_t)(age >> 8);
	if ((rp->reserved10 & 0x40U) != 0U) {
		if ((rp->reserved10 & 0x3FU) != 0U)
			rc->reserved10 = (uint8_t)(rp->reserved10 - 1U);
		uint16_t bit = (uint16_t)(1U << rp->event_and_id);
		if ((s_trk_cur_active & bit) != 0U && (s_trk_prev_active & bit) != 0U)
			rc->reserved10 = 0U;
	}
}

static void tracker_assign_new(TouchReportFrame *rep, uint32_t cur_i, uint32_t res_x, uint32_t res_y)
{
	TouchRecord *rc = &rep->touches[cur_i];
	uint8_t deb = rc->reserved10 & 0x3FU;
	uint32_t id;
	rc->reserved0 = 0U; rc->reserved1 = 0U;

	if (deb != 0U) {
		rc->reserved10 = (uint8_t)(deb | 0x80U);
		id = tracker_alloc_id((uint16_t)(s_trk_prev_pending | s_trk_cur_pending), 16U);
		if (s_trk_full_flag == 1U) {
			s_trk_full_flag = 0U;
			rc->reserved10 = 0xBFU;
			if (id < 32U) s_trk_pend_deb[id] = 1U;
		}
	} else {
		int no_act = ((s_trk_prev_active | s_trk_cur_active) == 0U);
		if (g_boot_params.param_bytes[0x3A] != 0U) {
			id = tracker_alloc_id((uint16_t)(s_trk_prev_suppr | s_trk_cur_suppr), 32U);
			if (!tracker_check_edge_suppress(id, rc->x, rc->y, res_x, res_y, 1, no_act))
				id = tracker_alloc_id((uint16_t)(s_trk_prev_active | s_trk_cur_active), 0U);
		} else {
			id = tracker_alloc_id((uint16_t)(s_trk_prev_active | s_trk_cur_active), 0U);
		}
	}
	tracker_mark_id(id);
	rc->event_and_id = (uint8_t)id;
}

static void tracker_promote_matched(TouchReportFrame *rep, uint32_t cur_i, uint32_t prev_i,
                                    uint32_t res_x, uint32_t res_y)
{
	TouchRecord *rc = &rep->touches[cur_i];
	const TouchRecord *rp = &s_trk_prev_recs[prev_i];
	uint32_t pid = rp->event_and_id;
	int promoted = 0;

	tracker_clear_id(pid);
	if (pid <= 6U) {
		tracker_mark_id(pid);
		tracker_copy_matched(rep, cur_i, prev_i);
		rc->reserved10 = 0U;
		return;
	}

	if (pid <= 31U) {
		int stay_pending = 0;
		if ((rp->reserved10 & 0x80U) != 0U && (rp->reserved10 & 0x3FU) != 1U) {
			stay_pending = 1;
		} else if (s_trk_pend_deb[pid] != 0U) {
			s_trk_pend_deb[pid]--;
			stay_pending = 1;
		}
		if (stay_pending) {
			tracker_mark_id(pid);
			rc->event_and_id = (uint8_t)pid;
			rc->reserved10 = (uint8_t)((rp->reserved10 - 1U) | 0x80U);
			rc->reserved0 = 0U; rc->reserved1 = 0U;
			return;
		}
		rc->reserved0 = 0U; rc->reserved1 = 0U;
		rc->reserved10 = 0U;
		promoted = 1;
	}

	uint32_t nid = pid;
	int no_act = ((s_trk_prev_active | s_trk_cur_active) == 0U);
	if (g_boot_params.param_bytes[0x3A] != 0U) {
		if (nid < 32U)
			nid = tracker_alloc_id((uint16_t)(s_trk_prev_suppr | s_trk_cur_suppr), 32U);
		if (!tracker_check_edge_suppress(nid, rc->x, rc->y, res_x, res_y, promoted, no_act))
			nid = tracker_alloc_id((uint16_t)(s_trk_prev_active | s_trk_cur_active), 0U);
	} else {
		nid = tracker_alloc_id((uint16_t)(s_trk_prev_active | s_trk_cur_active), 0U);
	}
	tracker_mark_id(nid);
	rc->event_and_id = (uint8_t)nid;
	rc->reserved0 = 0U; rc->reserved1 = 0U;
	rc->reserved10 = 0U;
}

static void tracker_process_frame(TouchReportFrame *rep, uint32_t res_x, uint32_t res_y)
{
	if ((rep->report_flags & 1U) == 0U)
		return;

	uint32_t n_cur = rep->touch_count;
	if ((n_cur | s_trk_prev_cnt) == 0U)
		return;

	uint8_t obj_type = 0U;
	int type_switched = 0;
	if (s_trk_prev_cnt != 0U && n_cur != 0U) {
		obj_type = rep->touches[0].object_type;
		if (s_trk_prev_recs[0].object_type != obj_type) {
			type_switched = 1;
			rep->touch_count = 0U;
			n_cur = 0U;
		}
	}

	s_trk_cur_active  = 0U;
	s_trk_cur_pending = 0U;
	s_trk_cur_suppr   = 0U;

	int noisy_single = (n_cur <= 1U && rep->pad[2] > 1U);
	uint32_t max_dist2 = (uint32_t)g_boot_params.param_bytes[0x24] |
	                     ((uint32_t)g_boot_params.param_bytes[0x25] << 8) |
	                     ((uint32_t)g_boot_params.param_bytes[0x26] << 16) |
	                     ((uint32_t)g_boot_params.param_bytes[0x27] << 24);

	int8_t *match = (int8_t *)dsp_scratch_alloc(16U);
	uint32_t *costs = (uint32_t *)dsp_scratch_alloc(400U);
	uint32_t i, j;

	if (n_cur != 0U) {
		for (i = 0U; i < n_cur; i++)
			rep->touches[i].event_and_id = 0xFEU;

		if (s_trk_prev_cnt != 0U && match != NULL && costs != NULL) {
			if (n_cur >= s_trk_prev_cnt) {
				if (n_cur == 1U && s_trk_prev_cnt == 1U) {
					match[0] = 0;
				} else {
					tracker_build_costs(rep, costs);
					tracker_hungarian((int)n_cur, (int)s_trk_prev_cnt, match, costs);
				}
				for (j = 0U; j < s_trk_prev_cnt; j++) {
					uint32_t ci = (uint32_t)match[j];
					int32_t dx = (int32_t)s_trk_prev_recs[j].x - (int32_t)rep->touches[ci].x;
					int32_t dy = (int32_t)s_trk_prev_recs[j].y - (int32_t)rep->touches[ci].y;
					if (noisy_single || (uint32_t)(dx * dx + dy * dy) <= max_dist2)
						tracker_promote_matched(rep, ci, j, res_x, res_y);
					else
						tracker_assign_new(rep, ci, res_x, res_y);
				}
				for (i = 0U; i < n_cur; i++) {
					if (rep->touches[i].event_and_id == 0xFEU)
						tracker_assign_new(rep, i, res_x, res_y);
				}
			} else {
				tracker_build_costs(rep, costs);
				tracker_hungarian((int)s_trk_prev_cnt, (int)n_cur, match, costs);
				for (i = 0U; i < n_cur; i++) {
					uint32_t pi = (uint32_t)match[i];
					int32_t dx = (int32_t)s_trk_prev_recs[pi].x - (int32_t)rep->touches[i].x;
					int32_t dy = (int32_t)s_trk_prev_recs[pi].y - (int32_t)rep->touches[i].y;
					if (!noisy_single && s_trk_prev_recs[pi].reserved10 == 0U &&
					    (uint32_t)(dx * dx + dy * dy) > max_dist2) {
						tracker_assign_new(rep, i, res_x, res_y);
					} else {
						tracker_promote_matched(rep, i, pi, res_x, res_y);
					}
				}
			}
		} else {
			for (i = 0U; i < n_cur; i++)
				tracker_assign_new(rep, i, res_x, res_y);
		}
	}

	/* Liftoff persistence frames for lost active contacts */
	uint8_t persist = cfg_u8(0x02EFU + obj_type);
	if (persist != 0U && !type_switched) {
		uint16_t lost = (uint16_t)(s_trk_prev_active & ~s_trk_cur_active);
		uint32_t bit_id;
		for (bit_id = 0U; bit_id < 16U && lost != 0U; bit_id++) {
			if ((lost & (1U << bit_id)) == 0U) continue;
			for (j = 0U; j < s_trk_prev_cnt; j++) {
				if ((s_trk_prev_recs[j].reserved10 & 0x80U) == 0U &&
				    s_trk_prev_recs[j].event_and_id == bit_id) {
					if (rep->touch_count >= 10U) break;
					uint32_t slot = rep->touch_count;
					rep->touches[slot] = s_trk_prev_recs[j];
					if ((rep->touches[slot].reserved10 & 0x40U) == 0U)
						rep->touches[slot].reserved10 = (uint8_t)(persist | 0x40U);
					tracker_copy_matched(rep, slot, j);
					tracker_mark_id(rep->touches[slot].event_and_id);
					if ((rep->touches[slot].reserved10 & 0x3FU) != 0U)
						rep->touch_count++;
					else
						tracker_clear_id(rep->touches[slot].event_and_id);
					break;
				}
			}
		}
	}

	/* Sort contacts by descending age, then ascending ID */
	uint32_t cnt = rep->touch_count;
	for (i = 0U; i + 1U < cnt; i++) {
		for (j = i + 1U; j < cnt; j++) {
			uint16_t age_i = (uint16_t)(rep->touches[i].reserved0 | ((uint16_t)rep->touches[i].reserved1 << 8));
			uint16_t age_j = (uint16_t)(rep->touches[j].reserved0 | ((uint16_t)rep->touches[j].reserved1 << 8));
			if (age_i < age_j || (age_i == age_j && rep->touches[i].event_and_id > rep->touches[j].event_and_id)) {
				TouchRecord tmp = rep->touches[i];
				rep->touches[i] = rep->touches[j];
				rep->touches[j] = tmp;
			}
		}
	}

	for (i = 0U; i < cnt; i++)
		s_trk_prev_recs[i] = rep->touches[i];
	s_trk_prev_cnt = (uint8_t)cnt;

	/* Drop pending/suppressed contacts (ID > 6) from reported list */
	int k;
	for (k = (int)rep->touch_count - 1; k >= 0; k--) {
		if (rep->touches[k].event_and_id > 6U) {
			uint32_t m;
			for (m = (uint32_t)k; m + 1U < rep->touch_count; m++)
				rep->touches[m] = rep->touches[m + 1U];
			rep->touch_count--;
		}
	}

	s_trk_prev_active  = s_trk_cur_active;
	s_trk_prev_suppr   = s_trk_cur_suppr;
	s_trk_prev_pending = s_trk_cur_pending;

	if (costs != NULL) dsp_scratch_free(400U);
	if (match != NULL) dsp_scratch_free(16U);
}

/* =========================================================================
 * Velocity-Adaptive IIR Coordinate Filter (0xA0BC..0xA40C)
 * ========================================================================= */
void touch_filter_reset(void)
{
	s_flt_prev_cnt = 0U;
}

static uint32_t filter_iir_axis(uint32_t cur, uint32_t prev_q5, uint32_t speed)
{
	uint32_t v_hi   = cfg_u8(s_flt_cfg_off + 12U);
	uint32_t v_lo   = cfg_u8(s_flt_cfg_off + 13U);
	uint32_t sh_lo  = cfg_u32(s_flt_cfg_off + 4U);
	uint32_t sh_hi  = cfg_u8(s_flt_cfg_off + 14U);
	uint32_t alpha;

	if (speed <= v_lo) {
		alpha = 32U >> sh_lo;
	} else if (speed <= v_hi && v_hi > v_lo) {
		alpha = (((speed - v_lo) * ((32U >> sh_hi) - (32U >> sh_lo))) / (v_hi - v_lo)) + (32U >> sh_lo);
	} else {
		alpha = 32U >> sh_hi;
	}
	return prev_q5 - ((prev_q5 * alpha) >> 5) + cur * alpha;
}

void touch_filter_apply(TouchReportFrame *rep, uint16_t res_x, uint16_t res_y)
{
	if ((rep->report_flags & 1U) == 0U)
		return;

	s_flt_cfg_off = (rep->pad[2] >= 2U) ? 0x03E8U : 0x03D8U;
	uint32_t flags = cfg_u32(s_flt_cfg_off);
	uint32_t cnt = rep->touch_count;
	uint32_t pi = 0U, ci = 0U;

	while (pi < s_flt_prev_cnt && ci < cnt) {
		TouchRecord *r = &rep->touches[ci];
		FilterTrack *ft = &s_flt_tracks[pi];
		if (r->event_and_id != ft->track_id) {
			pi++;
			continue;
		}

		uint32_t x = r->x, y = r->y, z = r->z;
		int flt_x = (x != 0U && x + 1U != res_x);
		int flt_y = (y != 0U && y + 1U != res_y);

		int32_t dx = (int32_t)x - (int32_t)(ft->x_q5 >> 5); if (dx < 0) dx = -dx;
		int32_t dy = (int32_t)y - (int32_t)(ft->y_q5 >> 5); if (dy < 0) dy = -dy;
		uint32_t speed = (dx > dy) ? (uint32_t)dx : (uint32_t)dy;

		uint32_t nx_q5 = ((flags & 0x80U) != 0U && flt_x) ? filter_iir_axis(x, ft->x_q5, speed) : (x << 5);
		uint32_t ny_q5 = ((flags & 0x80U) != 0U && flt_y) ? filter_iir_axis(y, ft->y_q5, speed) : (y << 5);

		if ((flags & 0x20U) != 0U) {
			uint8_t zsh = cfg_u8(s_flt_cfg_off + 8U);
			z = (((uint32_t)ft->z << zsh) - ft->z + z) >> zsh;
		}

		uint32_t ox = (nx_q5 + 15U) >> 5;
		uint32_t oy = (ny_q5 + 15U) >> 5;
		if ((flags & 0x40U) != 0U) {
			if (ox > ft->x && ox <= (uint32_t)res_x - 2U) ox--;
			else if (ox < ft->x && ox >= 2U)              ox++;
			if (oy > ft->y && oy <= (uint32_t)res_y - 2U) oy--;
			else if (oy < ft->y && oy >= 2U)              oy++;
		}
		if ((flags & 0x10U) != 0U) {
			if (z > ft->z)      z--;
			else if (z < ft->z) z++;
		}

		uint16_t maj_q8 = (uint16_t)(r->major_axis << 8);
		uint16_t min_q8 = (uint16_t)(r->minor_axis << 8);
		int8_t   ori    = r->orientation;

		if ((r->flags & 4U) != 0U) {
			uint32_t nm = (3U * ft->major_q8 + maj_q8) >> 2;
			int32_t dm = (int32_t)nm - (int32_t)ft->major_q8; if (dm < 0) dm = -dm;
			maj_q8 = (dm >= 256) ? (uint16_t)nm : ft->major_q8;
			uint32_t nn = (3U * ft->minor_q8 + min_q8) >> 2;
			int32_t dn = (int32_t)nn - (int32_t)ft->minor_q8; if (dn < 0) dn = -dn;
			min_q8 = (dn >= 256) ? (uint16_t)nn : ft->minor_q8;
		}

		r->x = (uint16_t)ox; r->y = (uint16_t)oy; r->z = (uint8_t)z;
		r->major_axis = (uint8_t)(maj_q8 >> 8);
		r->minor_axis = (uint8_t)(min_q8 >> 8);
		r->orientation = ori;

		s_flt_tracks[ci].x = (uint16_t)ox; s_flt_tracks[ci].y = (uint16_t)oy;
		s_flt_tracks[ci].z = (uint8_t)z;
		s_flt_tracks[ci].major_q8 = maj_q8; s_flt_tracks[ci].minor_q8 = min_q8;
		s_flt_tracks[ci].orient = ori; s_flt_tracks[ci].track_id = r->event_and_id;
		s_flt_tracks[ci].x_q5 = nx_q5; s_flt_tracks[ci].y_q5 = ny_q5;
		ci++; pi++;
	}

	while (ci < cnt) {
		TouchRecord *r = &rep->touches[ci];
		s_flt_tracks[ci].x = r->x; s_flt_tracks[ci].y = r->y;
		s_flt_tracks[ci].z = r->z; s_flt_tracks[ci].track_id = r->event_and_id;
		s_flt_tracks[ci].major_q8 = r->major_axis; s_flt_tracks[ci].minor_q8 = r->minor_axis;
		s_flt_tracks[ci].orient = r->orientation;
		s_flt_tracks[ci].x_q5 = (uint32_t)r->x << 5;
		s_flt_tracks[ci].y_q5 = (uint32_t)r->y << 5;
		ci++;
	}
	s_flt_prev_cnt = (uint8_t)cnt;
}

/* =========================================================================
 * Event Hysteresis & Touchdown/Move/Liftoff State Machine (0x59C4..0x6028)
 * ========================================================================= */
static void event_init_params(void)
{
	g_boot_params.param_bytes[0x20] = 0U;
	g_boot_params.param_bytes[0x21] = 0U;
	g_boot_params.param_bytes[0x22] = 1U;
}

static void event_reset(void)
{
	int i;
	s_evt_active = 0U;
	s_evt_moving = 0U;
	s_evt_report = (TouchReportFrame){ 0 };
	for (i = 0; i < 10; i++) {
		s_evt_dist2[i] = 0U;
		s_evt_report.touches[i].event_and_id = 0xFFU;
	}
}

static void event_emit_touches(TouchReportFrame *in_rep, uint32_t max_cnt)
{
	s_evt_report.report_flags &= ~1U;

	if ((in_rep->report_flags & 1U) != 0U) {
		uint32_t th_start2 = (uint32_t)g_boot_params.param_bytes[0x20] * g_boot_params.param_bytes[0x20];
		uint32_t th_move2  = (uint32_t)g_boot_params.param_bytes[0x21] * g_boot_params.param_bytes[0x21];
		int8_t idx_by_id[7];
		uint32_t present_mask = 0U, i;
		for (i = 0U; i < 7U; i++) idx_by_id[i] = -1;
		for (i = 0U; i < in_rep->touch_count; i++) {
			uint8_t tid = in_rep->touches[i].event_and_id & 0x1FU;
			if (tid < 7U) {
				idx_by_id[tid] = (int8_t)i;
				present_mask |= (1U << tid);
			}
		}

		uint32_t out_n = 0U, changed = 0U;
		for (i = 0U; i < 6U; i++) {
			TouchRecord *prev = &s_evt_report.touches[i];
			uint8_t tid = prev->event_and_id & 0x1FU;
			if (tid > 6U) break;
			if (((prev->event_and_id >> 5) & 3U) == 3U) {
				s_evt_dist2[i] = 0U;
				continue;
			}
			present_mask &= ~(1U << tid);
			int8_t ci = idx_by_id[tid];
			if (ci < 0) {
				if (out_n != i) s_evt_report.touches[out_n] = *prev;
				s_evt_report.touches[out_n].event_and_id = (uint8_t)(tid | 0x60U); /* Liftoff */
				changed = 1U;
			} else {
				const TouchRecord *cur = &in_rep->touches[ci];
				int32_t dx = (int32_t)cur->x - (int32_t)prev->x;
				int32_t dy = (int32_t)cur->y - (int32_t)prev->y;
				uint32_t d2 = (uint32_t)(dx * dx + dy * dy);
				uint32_t thresh = ((s_evt_moving & (1U << tid)) != 0U) ? th_move2 : th_start2;

				if (d2 < thresh) {
					uint16_t ox = prev->x, oy = prev->y;
					s_evt_report.touches[out_n] = *cur;
					s_evt_report.touches[out_n].x = ox;
					s_evt_report.touches[out_n].y = oy;
					s_evt_report.touches[out_n].event_and_id = (uint8_t)(tid | 0x80U);
				} else {
					s_evt_report.touches[out_n] = *cur;
					s_evt_report.touches[out_n].event_and_id = (uint8_t)(tid | 0xC0U); /* Move */
					s_evt_moving |= (uint16_t)(1U << tid);
				}
				s_evt_dist2[out_n] = (d2 > 0xFFFFU) ? 0xFFFFU : (uint16_t)d2;
				changed = 1U;
				if (max_cnt > 0U) max_cnt--;
			}
			out_n++;
		}

		uint32_t tid;
		for (tid = 0U; tid < 7U && out_n < 6U && max_cnt > 0U; tid++) {
			if ((present_mask & (1U << tid)) == 0U) continue;
			s_evt_report.touches[out_n] = in_rep->touches[idx_by_id[tid]];
			s_evt_report.touches[out_n].event_and_id = (uint8_t)(tid | 0xA0U); /* Touchdown */
			s_evt_moving &= (uint16_t)~(1U << tid);
			out_n++;
			max_cnt--;
			changed = 1U;
		}

		s_evt_report.touch_count = (uint8_t)out_n;
		while (out_n < 6U) s_evt_report.touches[out_n++].event_and_id = 31U;
		if (changed != 0U) s_evt_report.report_flags |= 1U;
	}

	s_evt_report.report_flags &= ~2U;
	if ((in_rep->report_flags & 2U) != 0U && s_evt_report.button_mask != in_rep->button_mask) {
		int k;
		s_evt_report.report_flags |= 2U;
		s_evt_report.button_mask = in_rep->button_mask;
		for (k = 0; k < 4; k++) s_evt_report.button_signal[k] = in_rep->button_signal[k];
	}

	s_evt_report.report_flags &= ~0x10U;
	if ((in_rep->report_flags & 0x10U) != 0U) {
		if (s_evt_report.large_object != in_rep->large_object)
			s_evt_report.report_flags |= 0x10U;
		s_evt_report.large_object = in_rep->large_object;
	}
}

static void event_emit_frame(TouchReportFrame *rep)
{
	uint32_t max_cnt = (rep->touch_count > 6U) ? 6U : rep->touch_count;
	event_emit_touches(rep, max_cnt);

	if ((s_evt_report.report_flags & 1U) != 0U) {
		s_evt_active = 1U;
	} else if (s_evt_active != 0U) {
		int any_live = 0, i;
		for (i = 0; i < (int)s_evt_report.touch_count; i++) {
			if (((s_evt_report.touches[i].event_and_id >> 5) & 3U) != 3U)
				any_live = 1;
		}
		if (!any_live) {
			s_evt_report.report_flags |= 1U;
			s_evt_report.touch_count   = 0U;
			s_evt_active               = 0U;
		}
	}
	*rep = s_evt_report;
}

/* =========================================================================
 * Capacitive Button State Machine (0x9AA0..0x9FB8)
 * ========================================================================= */
static void button_set_debounce_all(uint8_t v)
{
	int i;
	for (i = 0; i < 4; i++) s_btn_deb_cnt[i] = v;
}

void button_proc_init(void)
{
	s_btn_state_mask   = 0U;
	s_btn_prev_mask    = 0U;
	s_btn_inhibit_mask = 0U;
	s_btn_mode         = 0U;
	s_btn_cfg_off      = 0x0388U;
	s_btn_glove_deb    = 1U;
	s_btn_cooldown     = 0U;
	s_btn_glove_mask   = 0U;
	button_set_debounce_all(cfg_u8(s_btn_cfg_off + 16U));
}

void button_proc_update(const ScanFrame *scan, void *ctx_ptr)
{
	TouchPipelineCtx *ctx = (TouchPipelineCtx *)ctx_ptr;
	TouchReportFrame *cur  = ctx->cur_report;
	TouchReportFrame *prev = ctx->prev_report;

	if (prev->touch_count != 0U || prev->large_object != 0U) {
		if (s_btn_state_mask != 0U) {
			cur->report_flags |= 2U;
			s_btn_state_mask = 0U;
			cur->button_mask = 0U;
		}
		return;
	}

	s_btn_scan_flags = 0U;
	if ((scan->scan_mask & 8U) != 0U && scan->btn_mut_diff != NULL)  s_btn_scan_flags |= 8U;
	if ((scan->scan_mask & 16U) != 0U && scan->btn_self_diff != NULL) s_btn_scan_flags |= 16U;
	if (s_btn_scan_flags == 0U)
		return;

	cur->report_flags |= 2U;
	s_btn_state_mask &= ~s_btn_inhibit_mask;
	if (s_btn_state_mask != 0U) {
		const int16_t *src = (s_btn_scan_flags == 16U) ? scan->btn_self_diff : scan->btn_mut_diff;
		int i;
		for (i = 0; i < 4; i++) cur->button_signal[i] = (uint16_t)src[i];
		cur->button_mask = s_btn_state_mask;
	}
	(void)s_btn_mode; (void)s_btn_prev_mask; (void)s_btn_glove_deb;
	(void)s_btn_cooldown; (void)s_btn_glove_mask;
}

/* =========================================================================
 * Public Touch Engine API (0x5708..0x5998)
 * ========================================================================= */
static void schedule_reset(void)
{
	s_scan_sched.scan_mode   = ((g_param_feature_mask & 2U) != 0U) ? 7U : 0U;
	s_scan_sched.scan_mask   = 0U;
	s_scan_sched.interval_ms = param_get_u16(0x16U);
	s_scan_sched.pipelined   = 1U;
	s_scan_sched.active_flag = 0U;
	s_scan_sched.force_mask  = 0U;
	s_scan_sched.mode_flag   = 0U;
	s_scan_sched.aux_flag    = 0U;
}

static void engine_clear_buffers(void)
{
	s_cur_report  = (TouchReportFrame){ 0 };
	s_prev_report = (TouchReportFrame){ 0 };
	s_cur_peaks   = (PeakList){ 0 };
	s_prev_peaks  = (PeakList){ 0 };
}

static void engine_reset_subsystems(void)
{
	mode_fsm_init();
	event_reset();
	aux_palm_init();
	tracker_reset();
	touch_filter_reset();
	coord_init_geometry(&s_pipe_ctx);
	button_proc_init();
}

void touch_engine_init(void)
{
	s_pipe_ctx.cur_report  = &s_cur_report;
	s_pipe_ctx.prev_report = &s_prev_report;
	s_pipe_ctx.cur_peaks   = &s_cur_peaks;
	s_pipe_ctx.prev_peaks  = &s_prev_peaks;
	s_pipe_ctx.geom        = &s_panel_geom;

	g_boot_params.param_bytes[0x14] = 1U;
	g_boot_params.param_bytes[0x15] = 5U;
	param_set_u16(0x16U, 5U);
	param_set_u16(0x18U, 5U);
	param_set_u16(0x1AU, 0U);
	g_boot_params.param_bytes[0x1C] = 1U;

	schedule_reset();
	engine_clear_buffers();
	tracker_init_params();
	event_init_params();
	finger_init();
	touch_geometry_init();
	engine_reset_subsystems();
}

void touch_engine_get_schedule(uint16_t *scan_mask, uint32_t *interval_ms,
                               int *scan_mode, uint8_t *pipelined,
                               char *mode_flag, uint8_t *aux_flag)
{
	ScanSchedule tmp = s_scan_sched;
	tmp.pipelined   = 1U;
	tmp.active_flag = 0U;
	aux_palm_schedule(&s_pipe_ctx, &tmp);

	s_scan_sched.scan_mask  |= tmp.scan_mask;
	s_scan_sched.force_mask |= tmp.force_mask;
	if (tmp.interval_ms < s_scan_sched.interval_ms)
		s_scan_sched.interval_ms = tmp.interval_ms;

	*scan_mode   = s_scan_sched.scan_mode;
	*scan_mask   = s_scan_sched.scan_mask;
	*pipelined   = s_scan_sched.pipelined;
	*mode_flag   = (char)s_scan_sched.mode_flag;
	*aux_flag    = s_scan_sched.aux_flag;
	*interval_ms = s_scan_sched.interval_ms;

	if (s_scan_sched.force_mask != 0U) {
		*interval_ms = 0U;
		*pipelined   = 0U;
		*scan_mask   = s_scan_sched.force_mask;
	}
}

TouchReportFrame *touch_engine_process_frame(void *scratch, ScanFrame *scan)
{
	schedule_reset();
	if (scratch != NULL)
		dsp_scratch_reset(scratch, 700U);

	s_cur_report = (TouchReportFrame){ 0 };
	aux_palm_update(scan, &s_pipe_ctx);
	button_proc_update(scan, &s_pipe_ctx);
	s_cur_report.pad[2] = scan->noise_state;

	mode_fsm_step(scan, &s_pipe_ctx, &s_scan_sched);

	if ((s_cur_report.report_flags & 1U) != 0U) {
		if (s_cur_report.touch_count != 0U || s_cur_report.large_object != 0U)
			s_scan_sched.mode_flag = 1U;
		if ((s_prev_report.touch_count != 0U || s_prev_report.large_object != 0U) &&
		    s_scan_sched.mode_flag == 0U && s_cur_report.touch_mode == 0U) {
			s_scan_sched.aux_flag = 1U;
		}
	}

	tracker_process_frame(&s_cur_report, PANEL_RES_X, PANEL_RES_Y);
	touch_filter_apply(&s_cur_report, PANEL_RES_X, PANEL_RES_Y);

	if ((s_cur_report.report_flags & 2U) != 0U)
		s_prev_report.button_mask = s_cur_report.button_mask;
	if ((s_cur_report.report_flags & 8U) != 0U) {
		s_prev_report.touch_mode = s_cur_report.touch_mode;
		s_prev_report.pad[0]     = s_cur_report.pad[0];
	}
	if ((s_cur_report.report_flags & 1U) != 0U) {
		uint32_t i;
		s_prev_report.touch_count  = s_cur_report.touch_count;
		s_prev_report.large_object = s_cur_report.large_object;
		for (i = 0U; i < 10U; i++) s_prev_report.touches[i] = s_cur_report.touches[i];
		s_prev_peaks.count = s_cur_peaks.count;
	}
	s_prev_report.pad[2] = s_cur_report.pad[2];

	event_emit_frame(&s_cur_report);
	if (s_scan_sched.force_mask != 0U)
		s_scan_sched.scan_mask = s_scan_sched.force_mask;

	return (s_cur_report.report_flags != 0U) ? &s_cur_report : NULL;
}

void touch_engine_sleep(void)
{
}

void touch_engine_wakeup(void)
{
	schedule_reset();
	engine_clear_buffers();
	engine_reset_subsystems();
}
