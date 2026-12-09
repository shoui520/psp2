#ifndef NGP_TOUCH_CYPRESS_TOUCH_DSP_H
#define NGP_TOUCH_CYPRESS_TOUCH_DSP_H

#include "firmware.h"

/* =========================================================================
 * Shared Touch Detection & Tracking Structures
 * ========================================================================= */

typedef struct Stopwatch {
	uint8_t  running;
	uint8_t  pad[3];
	uint32_t start_ms;
} Stopwatch;

typedef struct PeakEntry {
	uint8_t  rx;
	uint8_t  tx;
	int16_t  val;
	int32_t  nbr_sum;
} PeakEntry;

typedef struct PeakList {
	uint8_t   count;
	uint8_t   pad;
	int16_t   max_val;
	PeakEntry entries[16];
} PeakList;

typedef struct PanelGeometry {
	uint32_t scale_x_q8;  /* ((res_x + clip_x) << 8) / PANEL_TX_COUNT */
	uint32_t scale_y_q8;  /* ((res_y + clip_y) << 8) / PANEL_RX_COUNT */
	uint8_t  pitch_y_mm;
	uint8_t  pitch_x_mm;
	uint8_t  pad[2];
} PanelGeometry;

typedef struct TouchPipelineCtx {
	TouchReportFrame *cur_report;   /* +0x00 */
	TouchReportFrame *prev_report;  /* +0x04 */
	PeakList         *cur_peaks;    /* +0x08 */
	PeakList         *prev_peaks;   /* +0x0C */
	PanelGeometry    *geom;         /* +0x10 */
} TouchPipelineCtx;

typedef struct BlobInfo {
	uint32_t flags;         /* +0x00 */
	int32_t  weight_sum;    /* +0x04 */
	int32_t  sum_rx;        /* +0x08 */
	int32_t  sum_tx;        /* +0x0C */
	uint16_t cent_rx_q8;    /* +0x10 */
	uint16_t cent_tx_q8;    /* +0x12 */
	int32_t  total_diff;    /* +0x14 */
	int16_t  thresh;        /* +0x18 */
	uint16_t node_count;    /* +0x1A */
	uint8_t  min_rx;        /* +0x1C */
	uint8_t  max_rx;        /* +0x1D */
	uint8_t  min_tx;        /* +0x1E */
	uint8_t  max_tx;        /* +0x1F */
	uint8_t  center_rx;     /* +0x20 */
	uint8_t  center_tx;     /* +0x21 */
	uint8_t  peak_count;    /* +0x22 */
	uint8_t  peak_idx[5];   /* +0x23..+0x27 */
	uint32_t valley_max_3x3;/* +0x28 */
	int32_t  valley_sum;    /* +0x2C */
	uint32_t valley_cnt;    /* +0x30 */
	int16_t  min_peak_val;  /* +0x34 */
	int16_t  max_peak_val;  /* +0x36 */
	int16_t  saddle_val;    /* +0x38 */
	uint8_t  best_peak_idx; /* +0x3A */
	uint8_t  saddle_ratio;  /* +0x3B */
	uint8_t  blob_class;    /* +0x3C (2=single, 4=merged, 8=split, 16=large) */
	uint8_t  pad_3d;
	uint8_t  edge_ratio;    /* +0x3E */
	uint8_t  span_min_axis; /* +0x3F */
} BlobInfo;

typedef struct PerimeterList {
	uint8_t count;
	uint8_t coords[30][2];
} PerimeterList;

typedef struct ScanSchedule {
	uint16_t scan_mode;     /* +0x00 */
	uint16_t scan_mask;     /* +0x02 */
	uint16_t interval_ms;   /* +0x04 */
	uint8_t  pipelined;     /* +0x06 */
	uint8_t  active_flag;   /* +0x07 */
	uint16_t force_mask;    /* +0x08 */
	uint8_t  mode_flag;     /* +0x0A */
	uint8_t  aux_flag;      /* +0x0B */
} ScanSchedule;

/* Shared scratch allocator (touch_track.c) */
void    *dsp_scratch_alloc(uint16_t bytes);
void     dsp_scratch_free(uint16_t bytes);
void     dsp_scratch_reset(void *base, uint16_t size);

/* Stopwatch helpers (touch_detect.c) */
void     sw_start(uint32_t now_ms, Stopwatch *sw);
void     sw_stop(Stopwatch *sw);
void     sw_restart(uint32_t now_ms, Stopwatch *sw);
int      sw_expired(uint32_t now_ms, const Stopwatch *sw, uint32_t period_ms);

/* Peak, Centroid & Blob DSP API (touch_detect.c) */
uint32_t dsp_isqrt(uint32_t x);
void     peak_find_panel(TouchPipelineCtx *ctx, const ScanFrame *scan,
                         int16_t min_peak, int16_t self_thresh, int border_mult);
void     peak_dedupe_prev(TouchPipelineCtx *ctx, int16_t new_thresh);
void     peak_sort_desc(TouchPipelineCtx *ctx);
void     peak_filter_ratio(TouchPipelineCtx *ctx, const ScanFrame *scan, int mult);
void     peak_save_prev(TouchPipelineCtx *ctx);
void     peak_set_debounce(TouchPipelineCtx *ctx, const ScanFrame *scan,
                           uint8_t single_deb, uint8_t edge_mask, uint8_t multi_deb);
void     touch_remove_record(TouchPipelineCtx *ctx, uint32_t idx);
void     touch_filter_by_debounce(TouchPipelineCtx *ctx, uint32_t max_val);

void     centroid_init(TouchPipelineCtx *ctx);
void     centroid_interpolate_all(TouchPipelineCtx *ctx, const ScanFrame *scan,
                                  int use_diff_mode, int32_t *patch5x5,
                                  int edge_k0, int edge_k1);
void     coord_clip_and_scale(TouchPipelineCtx *ctx, const ScanFrame *scan,
                              int use_diff_mode, int z_scale);

void     blob_init(TouchPipelineCtx *ctx);
void     blob_set_params(uint8_t max_nodes, uint8_t large_min, uint8_t hyst_step,
                         uint8_t large_hyst, int split_en, uint8_t thresh_q7);
void     blob_run_pipeline(TouchPipelineCtx *ctx, const ScanFrame *scan, uint8_t mode_tag);
void     blob_update_prev_pos_sum(const ScanFrame *scan);
uint8_t  blob_get_large_min(void);
uint8_t  blob_get_large_hyst(void);
int32_t  blob_get_peak_ref(void);

/* Detectors & Processors wired into mode state machine (touch_detect.c) */
void     aux_palm_init(void);
void     aux_palm_schedule(const TouchPipelineCtx *ctx, ScanSchedule *sched);
void     aux_palm_update(const ScanFrame *scan, TouchPipelineCtx *ctx);
void     finger_init(void);
int      finger_detect(const ScanFrame *scan, TouchPipelineCtx *ctx);
void     finger_process(const ScanFrame *scan, TouchPipelineCtx *ctx);

/* Geometry & Glove/Hover/Button hooks (touch_track.c) */
void     blob_compute_geometry(const BlobInfo *blob, const PerimeterList *perim,
                               TouchPipelineCtx *ctx, const ScanFrame *scan);

#endif /* NGP_TOUCH_CYPRESS_TOUCH_DSP_H */
