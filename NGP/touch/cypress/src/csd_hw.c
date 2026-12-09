/*
 * csd_hw.c - Cypress TrueTouch Gen5 Capacitive Sensing Hardware Driver,
 * Multi-TX Walsh-Hadamard Deconvolution, IDAC Auto-Calibration & Short/Open Self-Tests.
 *
 * Reimplements original firmware 0x1A60..0x3CE6.
 */
#include "firmware.h"

/* Flash NVM calibration storage addresses (0xF600: 192B IDAC cal, 0xF6C0: freq delta cal) */
#define FLASH_NVM_IDAC_ADDR   ((uint8_t *)0x0000F600U)

/* =========================================================================
 * Shared Scan Buffers & CSD Driver State (original 0x200000D4..0x20000187,
 * 0x200005B0..0x20000ED7)
 * ========================================================================= */
ScanFrame g_scan_frame;

int16_t   g_mut_raw_buf[322];      /* 0x20000690 */
int16_t   g_mut_diff_buf[322];     /* 0x20000944 */
int16_t   g_self_rx_raw_buf[10];   /* 0x200005FC */
int16_t   g_self_tx_raw_buf[18];   /* 0x20000610 */
int16_t   g_self_rx_diff_buf[10];  /* 0x20000646 */
int16_t   g_self_tx_diff_buf[18];  /* 0x2000065A */
int16_t   g_aux_raw_buf[24];       /* 0x20000914 */
int16_t   g_aux_diff_buf[24];      /* 0x20000BC8 */
int16_t   g_aux_base_buf[24];      /* 0x20000ED8 */
int16_t   g_btn_mut_raw_buf[4];    /* 0x20000100 */
int16_t   g_btn_self_raw_buf[4];   /* 0x20000108 */
int16_t   g_btn_mut_diff_buf[4];   /* 0x20000110 */
int16_t   g_btn_self_diff_buf[4];  /* 0x20000118 */

static int16_t s_deconv_tmp[200];  /* 0x20000BF8 */

/* Scan mode pair table (original 0x200000F0, 8 x {hw_mode, filter_mode}) */
const uint8_t g_scan_mode_pairs[8][2] = {
	{ 0, 0 }, { 1, 1 }, { 2, 1 }, { 3, 1 },
	{ 4, 1 }, { 5, 1 }, { 6, 1 }, { 7, 2 },
};

/* Top-level scan controller state (0x200000D4..0x200000EF) */
static uint8_t  s_cur_mode_req     = 0U;   /* 0x200000D4 */
static uint8_t  s_done_mode        = 0U;   /* 0x200000D5 */
static uint8_t  s_scan_in_flight   = 0U;   /* 0x200000D6 */
static uint8_t  s_scan_data_ready  = 0U;   /* 0x200000D7 */
static uint8_t  s_cal_done_boot    = 0U;   /* 0x200000D8 */
static uint8_t  s_reinit_base_pend = 0U;   /* 0x200000D9 */
uint8_t         g_scan_mode_flag   = 0U;   /* 0x200000DA */
static uint16_t s_done_scan_mask   = 0U;   /* 0x200000DC */
uint8_t        *g_scan_active_buf  = NULL; /* 0x200000E0 */
uint8_t        *g_scan_done_buf    = NULL; /* 0x200000E4 */

/* Low-level CSD hardware state (0x20000120..0x20000187) */
static uint8_t  s_csd_inited       = 0U;   /* 0x20000120 */
static volatile uint8_t s_csd_done = 0U;   /* 0x20000121 */
static uint8_t  s_csd_fault        = 0U;   /* 0x20000122 */
static uint8_t  s_csd_freq_slot    = 0U;   /* 0x20000123 */
static uint8_t  s_csd_hw_mode      = 0U;   /* 0x20000124 */
static uint8_t  s_csd_multi_tx_cnt = 20U;  /* 0x20000125 */
uint8_t         g_csd_tx_rows      = 20U;  /* 0x20000126 */
static uint8_t  s_csd_self_bank    = 0U;   /* 0x20000127 */
static uint8_t  s_csd_tx_cursor    = 0U;   /* 0x20000128 */
static uint8_t  s_csd_rx_bank      = 0U;   /* 0x20000129 */
static uint8_t  s_csd_step_idx     = 0U;   /* 0x2000012A */
static uint8_t  s_mut_accum_shift  = 14U;  /* 0x2000012B */
static uint8_t  s_self_accum_shift = 14U;  /* 0x2000012C */
static uint8_t  s_mut_norm_shift   = 0U;   /* 0x2000012D */
static uint8_t  s_mut_norm_done    = 0U;   /* 0x2000012E */
static uint8_t  s_self_norm_shift  = 0U;   /* 0x2000012F */
static uint8_t  s_btnm_accum_shift = 14U;  /* 0x20000130 */
static uint8_t  s_btns_accum_shift = 14U;  /* 0x20000131 */
static uint8_t  s_btnm_norm_shift  = 0U;   /* 0x20000132 */
static uint8_t  s_btns_norm_shift  = 0U;   /* 0x20000133 */
static uint8_t  s_csd_phase_idx    = 0U;   /* 0x20000134 */
uint8_t         g_csd_tx_group_sz  = 10U;  /* 0x20000135 */
static uint8_t  s_csd_total_steps  = 0U;   /* 0x20000136 */
static uint8_t  s_csd_tx_start     = 0U;   /* 0x20000137 */
static uint8_t  s_csd_tx_end       = 0U;   /* 0x20000138 */
static uint8_t  s_csd_self_subconv = 0U;   /* 0x20000139 */

static uint16_t s_csd_pending_mask = 0U;   /* 0x2000013A */
static uint16_t s_mut_offset       = 0U;   /* 0x2000013C */
static uint16_t s_self_offset      = 0U;   /* 0x2000013E */
static uint16_t s_btnm_offset      = 0U;   /* 0x20000140 */
static uint16_t s_btns_offset      = 0U;   /* 0x20000142 */
static uint16_t s_self_period      = 0U;   /* 0x20000144 */
static uint16_t s_short_pw         = 245U; /* 0x20000146 */
static uint16_t s_csd_done_mask    = 0U;   /* 0x20000148 */

static const uint8_t *s_csd_pin_desc = NULL; /* 0x2000014C */
static uint32_t s_mut_norm_scale   = 0U;   /* 0x20000150 */
static uint32_t s_mut_scale_done   = 0U;   /* 0x20000154 */
static uint32_t s_self_norm_scale  = 0U;   /* 0x20000158 */
static uint32_t s_btnm_norm_scale  = 0U;   /* 0x2000015C */
static uint32_t s_btns_norm_scale  = 0U;   /* 0x20000160 */
static uint32_t s_self_target_cap  = 0U;   /* 0x20000164 */
static uint8_t *s_self_dst_buf     = NULL; /* 0x20000168 */
static uint8_t *s_btn_dst_buf      = NULL; /* 0x2000016C */
static uint64_t s_tx_walsh_code    = 187ULL; /* 0x20000170 */

static void   (*s_csd_aux_cb)(void) = NULL;/* 0x20000178 */
static uint8_t  s_csd_cal_gain_mode = 0U;  /* 0x2000017C */
static uint8_t  s_csd_cal_raw_mode  = 0U;  /* 0x2000017D */
static const uint8_t *s_idac_cal_ptr = FLASH_NVM_IDAC_ADDR; /* 0x20000180 */
uint8_t         g_csd_noise_bank    = 0U;  /* 0x20000184 */
static uint8_t  s_short_overflow    = 0U;  /* 0x20000185 */

/* Frequency hopping state owned by scan_baseline.c */
extern uint8_t  g_noise_freq_idx;

/* =========================================================================
 * Low-Level CSD Hardware Helpers (0x1CAC..0x235A)
 * ========================================================================= */
static void csd_aux_mark_done(void)
{
	s_csd_done = 1U;
}

static void csd_fault_isr(void)
{
	CSD_INTR_FAULT = 1U;
	if (CSD_ANALOG_STATUS == 0U) {
		csd_hw_shutdown();
		s_csd_fault = 1U;
		s_csd_done  = 1U;
	}
}

void csd_hw_enable_irqs(void)
{
	CSD_PWR_CTL &= ~(1U << 8);
	CSD_INTR_FAULT = 0xFFFFFFFFU;
	CSD_INTR_SCAN  = 0xFFFFFFFFU;
	hal_nvic_clear_pending(IRQ_CSD_SCAN);
	hal_nvic_enable(IRQ_CSD_SCAN);
	CSD_INTR_FAULT_MASK |= 1U;
	hal_nvic_clear_pending(IRQ_CSD_FAULT);
	hal_nvic_enable(IRQ_CSD_FAULT);
}

int csd_hw_init(void)
{
	uint32_t i;
	g_scan_frame.rx_count  = PANEL_RX_COUNT;
	g_scan_frame.tx_count  = PANEL_TX_COUNT;
	g_scan_frame.aux_count = 10U;

	hal_delay_ms(100U);
	CSD_CTRL    &= ~0x80000000U;
	CSD_PWR_CTL &= ~0x80000000U;
	CSD_TX_CFG0  = 0U;
	CSD_TX_CFG1  = 0U;

	for (i = 0U; i < 57U; i++)
		CSD_SEQ_RAM[i] = g_csd_seq_microcode[i];

	CSD_SEQ_CFG0   = 0x03020100U;
	CSD_AFE_MODE   = 0x00270000U;
	CSD_TX_MASK0   = 0U;
	CSD_TX_MASK1   = 0U;
	CSD_TX_MASK2   = 0U;
	CSD_TIMING_CTL = 0x01010100U;
	CSD_RX_GAIN_CTL = 0x2000U;

	g_csd_tx_group_sz  = 10U;
	s_tx_walsh_code    = 187ULL;
	s_csd_multi_tx_cnt = (uint8_t)(10U * (17U / 10U + 1U));
	g_csd_tx_rows      = s_csd_multi_tx_cnt;

	hal_nvic_set_priority(IRQ_CSD_SCAN, 0U);
	hal_nvic_set_priority(IRQ_CSD_FAULT, 3U);
	hal_nvic_set_vector(IRQ_CSD_FAULT, csd_fault_isr);
	return 0;
}

static void csd_hw_init_once(void)
{
	if (s_csd_inited == 0U) {
		csd_hw_init();
		g_param_single_tx_mode = 0U;
		g_param_open_idac      = 103U;
		g_param_open_gain      = 8U;
		param_set_u16(0x06U, 3000U);
		s_csd_inited           = 1U;
	}
	csd_hw_enable_irqs();
}

void csd_hw_shutdown(void)
{
	hal_nvic_disable(IRQ_CSD_SCAN);
	hal_nvic_disable(IRQ_CSD_FAULT);
	CSD_VREF_CTL    &= ~0x80000000U;
	CSD_CTRL        &= 0x1FFFFFFFU;
	CSD_RX_GAIN_CTL &= 0x3FFFFFFFU;
	CSD_MOD_CTL     &= 0x5FFFFFFFU;
	CSD_PWR_CTL     &= ~0x80000000U;
	CSD_PWR_CTL     |= (1U << 8);
}

void csd_hw_stop(void)
{
	CSD_CTRL    &= ~0x80000000U;
	CSD_PWR_CTL &= ~0x80000000U;
}

static int csd_freq_slot_from_mode(int mode_entry)
{
	if (mode_entry >= 2 && mode_entry < 7)
		return mode_entry - 1;
	return 0;
}

static void csd_start_conversion(int is_self_cap)
{
	s_csd_done  = 0U;
	CSD_PWR_CTL = 0x80000000U;
	CSD_VREF_CTL = 0x80E00000U;

	if (is_self_cap != 0) {
		CSD_MOD_CTL = (CSD_MOD_CTL & 0x00700000U) | 0xA0188100U;
		hal_delay_us(10U);
		CSD_VREF_CTL |= 0x10000000U;
	} else {
		CSD_MOD_CTL = (CSD_MOD_CTL & 0x00600000U) | 0xA0188000U;
		hal_delay_us(10U);
	}

	CSD_VREF_CTL    &= ~0x400U;
	CSD_TEST_CTL    &= ~1U;
	CSD_VREF_CTL     = (CSD_VREF_CTL & 0xD3FFFFFFU) | 0x24000000U;
	CSD_RX_GAIN_CTL |= 0xC0000000U;
	CSD_RX_GAIN_CTL |= 0x00800000U;
	hal_delay_us(12U);
	CSD_VREF_CTL    &= ~0x04000000U;
	hal_delay_us(18U);
	CSD_RX_GAIN_CTL &= ~0x00800000U;
	hal_delay_us(10U);
	CSD_CTRL        |= 0xC0000000U;
	CSD_INTR_SCAN    = 0xFFFFFFFFU;
	CSD_INTR_SCAN_MASK |= 1U;

	if (CSD_ANALOG_STATUS != 0U && s_csd_fault == 0U) {
		CSD_CMD = 1U;
	} else if (CSD_ANALOG_STATUS != 0U && s_csd_fault != 0U) {
		csd_hw_shutdown();
		hal_delay_ms(100U);
		csd_hw_enable_irqs();
		s_csd_fault = 0U;
		s_csd_done  = 1U;
	} else {
		csd_hw_shutdown();
		s_csd_fault = 1U;
		s_csd_done  = 1U;
	}
}

static void csd_route_rx_pins(const uint8_t *pin_mask_desc)
{
	uint32_t lo = (uint32_t)pin_mask_desc[0] | ((uint32_t)pin_mask_desc[1] << 8) |
	              ((uint32_t)pin_mask_desc[2] << 16) | ((uint32_t)pin_mask_desc[3] << 24);
	uint32_t hi = (uint32_t)pin_mask_desc[4] | ((uint32_t)pin_mask_desc[5] << 8) |
	              ((uint32_t)pin_mask_desc[6] << 16) | ((uint32_t)pin_mask_desc[7] << 24);
	int pin = 36;
	uint32_t bit;

	for (bit = 16U; bit != 0U; bit >>= 1) {
		if ((hi & bit) != 0U)
			CSD_PIN_CFG[pin] = 4U;
		pin--;
	}
	for (bit = 0x80000000U; bit != 0U; bit >>= 1) {
		if ((lo & bit) != 0U)
			CSD_PIN_CFG[pin] = 4U;
		pin--;
	}
}

static void csd_set_pin_default(uint32_t mode)
{
	CSD_PIN_DEFAULT = mode;
}

static void csd_set_rx_gain(uint32_t gain)
{
	uint32_t keep = (s_csd_cal_gain_mode != 0U) ? (CSD_RX_GAIN_CTL & 0x2F000000U) : 0U;
	CSD_RX_GAIN_CTL = (gain << 16) | 0x2000U | keep;
}

static uint32_t bit_width_u32(uint32_t x)
{
	uint32_t n = 0U;
	while (x != 0U) {
		x >>= 1;
		n++;
	}
	return n;
}

static void csd_compute_scaling(uint32_t target_cap, uint32_t duty_pct,
                                uint32_t subconv, uint32_t period,
                                uint32_t rx_gain, uint32_t idac_idx,
                                uint32_t *out_scale, uint16_t *out_offset,
                                uint8_t *out_accum_shift, uint8_t *out_norm_shift)
{
	uint32_t eff = subconv - CSD_SUBCONV_OFFSET;
	uint8_t ashift = (2U * eff * period >= 0x8000U) ? 15U : 14U;
	uint32_t adiv = 1U << (ashift - 14U);

	*out_accum_shift = ashift;
	*out_offset = (uint16_t)((2U * period * eff * duty_pct) / (100U * adiv));

	uint32_t gain_div = g_csd_gain_lut[idac_idx & 7U];
	uint32_t denom = gain_div * target_cap * rx_gain * adiv;
	uint32_t ratio = (denom != 0U) ? ((409600U * eff) / denom) : 1U;
	uint8_t nshift = (uint8_t)bit_width_u32(ratio);
	*out_norm_shift = nshift;

	if (s_csd_cal_raw_mode != 0U) {
		*out_scale = adiv << nshift;
	} else {
		*out_scale = (gain_div * (target_cap << nshift) * rx_gain * adiv) / (100U * eff);
	}
}

static void csd_set_seq_pulse_widths(uint32_t period, int mode, volatile uint32_t *seq_ram)
{
	uint32_t pw1;
	if (mode == 1)
		pw1 = s_short_pw;
	else if (mode != 0)
		pw1 = (4U * period + 3U) / 6U;
	else
		pw1 = period - 10U;

	if (pw1 > 256U)
		pw1 = 256U;
	uint32_t pw2 = period - pw1 - 9U;
	if (pw2 > 256U)
		pw2 = 256U;

	uint32_t v1 = (pw1 - 1U) & 0xFFU;
	uint32_t v2 = (pw2 - 1U) & 0xFFU;
	seq_ram[5]  = (seq_ram[5]  & 0xFFFFFF00U) | v1;
	seq_ram[6]  = (seq_ram[6]  & 0xFFFFFF00U) | v2;
	seq_ram[14] = (seq_ram[14] & 0xFFFFFF00U) | v1;
	seq_ram[15] = (seq_ram[15] & 0xFFFFFF00U) | v2;
	seq_ram[20] = (seq_ram[20] & 0xFFFFFF00U) | v1;
	seq_ram[21] = (seq_ram[21] & 0xFFFFFF00U) | v2;

	CSD_SUBCONV_OFFSET = 720U / period;
}

static void csd_set_self_seq_pw(uint32_t period)
{
	csd_set_seq_pulse_widths(period, 2, &CSD_SEQ_RAM[31]); /* 0x400A507C */
}

static void csd_set_mut_seq_pw(uint32_t period)
{
	csd_set_seq_pulse_widths(period, 2, &CSD_SEQ_RAM[6]);  /* 0x400A5018 */
}

/* =========================================================================
 * Hardware Accumulator Readout & Saturation Scaling (0x2A72..0x2B00, 0x2F38..0x2FB0)
 * ========================================================================= */
static int16_t sat_i16(int32_t v)
{
	if (v < -32768) return -32768;
	if (v >  32767) return  32767;
	return (int16_t)v;
}

static void csd_scale_14ch(int16_t *dst, const uint8_t *pin_desc, uint32_t scale, uint8_t shift)
{
	int ch;
	for (ch = 13; ch >= 0; ch--) {
		int8_t slot = (int8_t)pin_desc[26 + ch];
		if (slot >= 0)
			dst[slot] = sat_i16(((int32_t)dst[slot] * (int32_t)scale) >> shift);
	}
}

static void csd_read_accum_mut(const uint8_t *cal_gains, int16_t *dst, int16_t offset, uint8_t shift)
{
	int ch;
	for (ch = 13; ch >= 0; ch--) {
		int8_t slot = (int8_t)s_csd_pin_desc[26 + ch];
		if (slot >= 0) {
			uint32_t acc = CSD_ACCUM_BASE[ch];
			int16_t lo_acc = (int16_t)(acc & 0xFFFFU);
			int16_t hi_acc = (int16_t)(acc >> 16);
			uint16_t g_lo = (uint16_t)(cal_gains[4 * ch] | ((uint16_t)cal_gains[4 * ch + 1] << 8));
			uint16_t g_hi = (uint16_t)(cal_gains[4 * ch + 2] | ((uint16_t)cal_gains[4 * ch + 3] << 8));
			int32_t val = ((int32_t)hi_acc * (int32_t)g_hi + (int32_t)lo_acc * (int32_t)g_lo) >> shift;
			dst[slot] = (int16_t)(offset - val);
		}
	}
}

static void csd_read_accum_self(const uint8_t *cal_gains, int16_t *dst, int16_t offset, uint8_t shift)
{
	int ch;
	for (ch = 13; ch >= 0; ch--) {
		int8_t slot = (int8_t)s_csd_pin_desc[26 + ch];
		if (slot >= 0) {
			uint32_t acc = CSD_ACCUM_BASE[ch];
			int16_t lo_acc = (int16_t)(acc & 0xFFFFU);
			int16_t hi_acc = (int16_t)(acc >> 16);
			uint16_t g_lo = (uint16_t)(cal_gains[4 * ch] | ((uint16_t)cal_gains[4 * ch + 1] << 8));
			uint16_t g_hi = (uint16_t)(cal_gains[4 * ch + 2] | ((uint16_t)cal_gains[4 * ch + 3] << 8));
			int32_t val = ((int32_t)hi_acc * (int32_t)g_hi + (int32_t)lo_acc * (int32_t)g_lo) >> shift;
			dst[slot] = (int16_t)(val - offset);
		}
	}
}

/* =========================================================================
 * Multi-TX Walsh-Hadamard Routing & Deconvolution (0x24EE..0x25F2, 0x2AAC)
 * ========================================================================= */
static void csd_route_tx_phase(void)
{
	uint32_t i;
	const uint8_t *pin_map = &g_tt_config[0x00E4]; /* 0xF1E4 */

	for (i = 10U; i < 28U; i++)
		CSD_PIN_CFG[pin_map[i]] = 1U;

	uint32_t grp = g_csd_tx_group_sz;
	uint32_t phase = s_csd_phase_idx;

	if (phase == 0U) {
		s_csd_tx_cursor = (uint8_t)(s_csd_tx_cursor + grp);
		if ((uint32_t)s_csd_tx_cursor + grp > PANEL_TX_COUNT)
			s_csd_tx_cursor = (uint8_t)(PANEL_TX_COUNT - grp);
	}

	uint32_t base_idx = (uint32_t)s_csd_tx_cursor + 10U;
	if (grp == 1U) {
		CSD_PIN_CFG[pin_map[base_idx + phase]] = 2U;
	} else {
		uint32_t bit = 1U << phase;
		uint32_t mask_code = (uint32_t)s_tx_walsh_code;
		for (i = 0U; i < grp; i++) {
			CSD_PIN_CFG[pin_map[base_idx + i]] = ((mask_code & bit) != 0U) ? 2U : 3U;
			bit = (bit == (1U << (grp - 1U))) ? 1U : (bit << 1);
		}
	}

	s_csd_phase_idx = (phase >= grp - 1U) ? 0U : (uint8_t)(phase + 1U);
}

void csd_hw_deconvolve_mutual(void)
{
	int16_t *dst = (int16_t *)g_scan_done_buf;
	uint32_t rows = g_csd_tx_rows;

	if (g_csd_tx_group_sz == 1U) {
		uint32_t i;
		for (i = 0U; i < PANEL_NODE_COUNT; i++)
			dst[i] = sat_i16(((int32_t)dst[i] * (int32_t)s_mut_scale_done) >> s_mut_norm_done);
		return;
	}

	/* Multi-TX deconvolution using circular inverse kernel from config 0xF218 */
	uint32_t grp = g_csd_tx_group_sz;
	int16_t kernel[48];
	uint32_t i, row_base, col, r, k;

	for (i = 0U; i < grp; i++) {
		int16_t kv = cfg_i16(0x0118U + 2U * i);
		kernel[i]       = kv;
		kernel[grp + i] = kv;
	}
	for (i = 0U; i < 10U * rows; i++)
		s_deconv_tmp[i] = dst[i];

	for (row_base = 0U; row_base < rows; row_base += grp) {
		for (col = 0U; col < PANEL_RX_COUNT; col++) {
			for (r = 0U; r < grp; r++) {
				int32_t sum = 0;
				for (k = 0U; k < grp; k++) {
					int16_t sample = s_deconv_tmp[10U * (row_base + k) + col];
					sum += (int32_t)sample * (int32_t)kernel[r + grp - 1U - k];
				}
				int32_t scaled = ((sum >> 13) * (int32_t)s_mut_scale_done) >> (s_mut_norm_done + 2U);
				dst[10U * (row_base + r) + col] = sat_i16(scaled);
			}
		}
	}
}

/* =========================================================================
 * Scan Completion ISRs & Sequencer Dispatch (0x217A..0x296E, 0x2C7C..0x2E84)
 * ========================================================================= */
static void csd_dispatch_next(void);

static void csd_isr_mutual(void)
{
	CSD_INTR_SCAN = 1U;
	csd_read_accum_mut(s_idac_cal_ptr + 64,
	                   (int16_t *)(g_scan_active_buf + 20U * s_csd_step_idx),
	                   (int16_t)s_mut_offset, s_mut_accum_shift);
	s_csd_step_idx++;

	if (s_csd_step_idx < s_csd_total_steps - 1U) {
		csd_route_tx_phase();
		CSD_CTRL |= 0x20000000U;
		return;
	}
	if (s_csd_step_idx == s_csd_total_steps - 1U) {
		csd_route_tx_phase();
		if (s_csd_rx_bank == 0U)
			CSD_CTRL |= 0x60000000U;
		else
			CSD_CTRL |= 0x20000000U;
		return;
	}
	if (s_csd_rx_bank != 0U) {
		s_csd_rx_bank--;
		s_csd_pin_desc  = &g_tt_config[0x0148U + 40U * s_csd_rx_bank];
		s_csd_tx_cursor = (uint8_t)(s_csd_tx_start - g_csd_tx_group_sz);
		s_csd_phase_idx = 0U;
		s_csd_step_idx  = 0U;
		csd_set_pin_default(1U);
		csd_route_rx_pins(s_csd_pin_desc);
		csd_route_tx_phase();
		CSD_CTRL |= 0x20000000U;
		return;
	}

	CSD_INTR_SCAN_MASK &= ~1U;
	csd_hw_stop();
	csd_dispatch_next();
}

static void csd_isr_self(void)
{
	CSD_INTR_SCAN = 1U;
	csd_read_accum_self(s_idac_cal_ptr + 120, (int16_t *)s_self_dst_buf,
	                    (int16_t)s_self_offset, s_self_accum_shift);
	csd_scale_14ch((int16_t *)s_self_dst_buf, s_csd_pin_desc,
	               s_self_norm_scale, s_self_norm_shift);
	s_csd_step_idx++;
	if (s_csd_step_idx == s_csd_total_steps) {
		csd_hw_stop();
		csd_dispatch_next();
	} else {
		s_csd_self_bank++;
		s_csd_pin_desc = &g_tt_config[0x0148U + 40U * s_csd_self_bank];
		csd_set_pin_default(10U);
		csd_route_rx_pins(s_csd_pin_desc);
		csd_start_conversion(1);
	}
}

static void csd_isr_btn_mut(void)
{
	int16_t *dst = (int16_t *)(s_btn_dst_buf + 2U * s_csd_step_idx);
	CSD_INTR_SCAN = 1U;
	csd_read_accum_mut(s_idac_cal_ptr + 64, dst,
	                   (int16_t)s_btnm_offset, s_btnm_accum_shift);
	csd_scale_14ch(dst, s_csd_pin_desc, s_btnm_norm_scale, s_btnm_norm_shift);
	csd_hw_stop();
	csd_dispatch_next();
}

static void csd_isr_btn_self(void)
{
	CSD_INTR_SCAN = 1U;
	csd_read_accum_self(s_idac_cal_ptr + 120, (int16_t *)s_btn_dst_buf,
	                    (int16_t)s_btns_offset, s_btns_accum_shift);
	csd_scale_14ch((int16_t *)s_btn_dst_buf, s_csd_pin_desc,
	               s_btns_norm_scale, s_btns_norm_shift);
	csd_hw_stop();
	csd_dispatch_next();
}

static void csd_isr_aux_cb(void)
{
	CSD_INTR_SCAN = 1U;
	s_csd_step_idx++;
	csd_hw_stop();
	if (s_csd_aux_cb != NULL)
		s_csd_aux_cb();
}

static void csd_setup_self_common(uint16_t period)
{
	int i;
	const uint8_t *idacs = s_idac_cal_ptr + 176;
	csd_set_self_seq_pw(period);
	s_self_period = period;
	CSD_SEQ_CFG1 = 0x3831001FU;
	CSD_AFE_MODE |= (1U << 19);
	for (i = 13; i >= 0; i--)
		CSD_IDAC_CH[i] = ((uint32_t)idacs[i] << 8) - 0x40000000U;
	CSD_CTRL = (uint32_t)s_csd_self_subconv - 1U;
	hal_nvic_set_vector(IRQ_CSD_SCAN, csd_isr_self);
}

static void csd_start_self_tx(void)
{
	s_csd_step_idx    = 0U;
	s_csd_total_steps = 2U;
	s_csd_self_bank   = 1U;
	s_csd_pin_desc    = &g_tt_config[0x0170U]; /* 0xF270 */
	csd_compute_scaling(s_self_target_cap, 50U, s_csd_self_subconv, s_self_period,
	                    s_idac_cal_ptr[7], s_idac_cal_ptr[6],
	                    &s_self_norm_scale, &s_self_offset,
	                    &s_self_accum_shift, &s_self_norm_shift);
	CSD_IDAC_RANGE = s_idac_cal_ptr[6];
	csd_set_rx_gain(s_idac_cal_ptr[7]);
	csd_set_pin_default(10U);
	csd_route_rx_pins(s_csd_pin_desc);
	csd_start_conversion(1);
}

static void csd_start_self_rx(uint8_t idac_idx, uint8_t rx_gain)
{
	s_csd_step_idx    = 0U;
	s_csd_self_bank   = 0U;
	s_csd_total_steps = 1U;
	s_csd_pin_desc    = &g_tt_config[0x0148U]; /* 0xF248 */
	csd_compute_scaling(s_self_target_cap, 50U, s_csd_self_subconv, s_self_period,
	                    rx_gain, idac_idx,
	                    &s_self_norm_scale, &s_self_offset,
	                    &s_self_accum_shift, &s_self_norm_shift);
	csd_set_rx_gain(rx_gain);
	CSD_IDAC_RANGE = idac_idx;
	if (s_csd_cal_gain_mode != 0U) {
		csd_set_pin_default(0U);
	} else {
		csd_set_pin_default(10U);
		csd_route_rx_pins(s_csd_pin_desc);
	}
	csd_start_conversion(1);
}

static void csd_setup_mutual(uint8_t idac_idx, uint8_t rx_gain)
{
	int i;
	const uint8_t *idacs = s_idac_cal_ptr + 176;
	int8_t cfg_idx = g_scan_mode_map[s_csd_hw_mode][0];
	uint32_t entry = cfg_u32(0x0020U + 4U * (uint32_t)(cfg_idx + 22));
	uint16_t period = (s_csd_cal_gain_mode != 0U) ? 342U : (uint16_t)(entry & 0xFFFFU);
	uint16_t subconv = (uint16_t)(entry >> 16);

	csd_set_mut_seq_pw(period);
	if (g_param_single_tx_mode != 0U) {
		g_csd_tx_group_sz = 1U;
		g_csd_tx_rows     = PANEL_TX_COUNT;
	} else {
		g_csd_tx_group_sz = 10U;
		g_csd_tx_rows     = s_csd_multi_tx_cnt;
	}

	CSD_SEQ_CFG1 = 0x3817E706U;
	CSD_AFE_MODE &= ~(1U << 19);
	for (i = 13; i >= 0; i--)
		CSD_IDAC_CH[i] = ((uint32_t)idacs[i] << 8) - 0x40000000U;

	csd_compute_scaling(cfg_u16(0x0042U), 30U, subconv, period,
	                    rx_gain, idac_idx,
	                    &s_mut_norm_scale, &s_mut_offset,
	                    &s_mut_accum_shift, &s_mut_norm_shift);
	CSD_IDAC_RANGE = idac_idx;
	csd_set_rx_gain(rx_gain);
	CSD_CTRL = (uint32_t)subconv - 1U;
	hal_nvic_set_vector(IRQ_CSD_SCAN, csd_isr_mutual);
}

static void csd_start_mutual_tx(const uint8_t *pin_desc, uint8_t tx_start, uint8_t tx_end, uint8_t bank)
{
	s_csd_pin_desc    = pin_desc;
	s_csd_tx_start    = tx_start;
	s_csd_tx_end      = tx_end;
	s_csd_tx_cursor   = (uint8_t)(tx_start - g_csd_tx_group_sz);
	s_csd_total_steps = (uint8_t)(((uint32_t)(tx_end - tx_start) / g_csd_tx_group_sz + 1U) * g_csd_tx_group_sz);
	s_csd_phase_idx   = 0U;
	s_csd_step_idx    = 0U;
	s_csd_rx_bank     = bank;

	if (s_csd_cal_gain_mode != 0U) {
		csd_set_pin_default(0U);
	} else {
		csd_set_pin_default(1U);
		csd_route_rx_pins(pin_desc);
		csd_route_tx_phase();
	}
	csd_start_conversion(0);
}

static void csd_setup_btn_self(void)
{
	int i;
	const uint8_t *idacs = s_idac_cal_ptr + 176;
	int8_t cfg_idx = g_scan_mode_map[s_csd_hw_mode][4];
	uint32_t entry = cfg_u32(0x0020U + 4U * (uint32_t)(cfg_idx + 22));
	uint16_t period  = (uint16_t)(entry & 0xFFFFU);
	uint16_t subconv = (uint16_t)(entry >> 16);

	csd_set_self_seq_pw(period);
	CSD_SEQ_CFG1 = 0x3831001FU;
	CSD_IDAC_RANGE = s_idac_cal_ptr[10];
	csd_set_rx_gain(s_idac_cal_ptr[11]);
	CSD_AFE_MODE |= (1U << 19);
	for (i = 13; i >= 0; i--)
		CSD_IDAC_CH[i] = ((uint32_t)idacs[i] << 8) - 0x40000000U;
	CSD_CTRL = (uint32_t)subconv - 1U;
	csd_compute_scaling(cfg_u16(0x0048U), 30U, subconv, period,
	                    s_idac_cal_ptr[11], s_idac_cal_ptr[10],
	                    &s_btns_norm_scale, &s_btns_offset,
	                    &s_btns_accum_shift, &s_btns_norm_shift);
	hal_nvic_set_vector(IRQ_CSD_SCAN, csd_isr_btn_self);
}

static void csd_setup_btn_mut(void)
{
	int i;
	const uint8_t *idacs = s_idac_cal_ptr + 176;
	int8_t cfg_idx = g_scan_mode_map[s_csd_hw_mode][3];
	uint32_t entry = cfg_u32(0x0020U + 4U * (uint32_t)(cfg_idx + 22));
	uint16_t period  = (uint16_t)(entry & 0xFFFFU);
	uint16_t subconv = (uint16_t)(entry >> 16);

	csd_set_mut_seq_pw(period);
	CSD_SEQ_CFG1 = 0x3817E706U;
	CSD_IDAC_RANGE = s_idac_cal_ptr[8];
	csd_set_rx_gain(s_idac_cal_ptr[9]);
	CSD_AFE_MODE &= ~(1U << 19);
	for (i = 13; i >= 0; i--)
		CSD_IDAC_CH[i] = ((uint32_t)idacs[i] << 8) - 0x40000000U;
	CSD_CTRL = (uint32_t)subconv - 1U;
	csd_compute_scaling(cfg_u16(0x0046U), 30U, subconv, period,
	                    s_idac_cal_ptr[9], s_idac_cal_ptr[8],
	                    &s_btnm_norm_scale, &s_btnm_offset,
	                    &s_btnm_accum_shift, &s_btnm_norm_shift);
	hal_nvic_set_vector(IRQ_CSD_SCAN, csd_isr_btn_mut);
}

static void csd_noise_scan_isr_step(void)
{
	int ch;
	uint32_t row_off = (s_csd_step_idx > 1U) ? 10U : 0U;
	int16_t *dst = (int16_t *)(g_scan_active_buf + 900);
	const uint8_t *desc = &g_tt_config[0x0148U + 40U * s_csd_rx_bank];

	for (ch = 13; ch >= 0; ch--) {
		int8_t slot = (int8_t)desc[26 + ch];
		if (slot >= 0)
			dst[row_off + (uint32_t)slot] = (int16_t)CSD_ACCUM_HWORD[2 * ch];
	}

	if (s_csd_step_idx >= 2U) {
		CSD_TX_CFG1 &= ~0x80000000U;
		csd_dispatch_next();
		return;
	}

	if (s_csd_rx_bank == 0U) {
		csd_set_mut_seq_pw(50U);
		s_csd_rx_bank = 1U;
	}
	s_csd_rx_bank--;
	csd_set_pin_default(1U);
	csd_route_rx_pins(&g_tt_config[0x0148U + 40U * s_csd_rx_bank]);
	csd_start_conversion(0);
}

void csd_hw_scan_noise(int mask, int mode_ptr)
{
	(void)mask; (void)mode_ptr;
	csd_setup_mutual(s_idac_cal_ptr[10 * s_csd_freq_slot + 2],
	                 s_idac_cal_ptr[10 * s_csd_freq_slot + 3]);
	CSD_TX_CFG1 = 0x80000000U;
	hal_nvic_set_vector(IRQ_CSD_SCAN, csd_isr_aux_cb);
	s_csd_rx_bank = 0U;
	s_csd_aux_cb = csd_noise_scan_isr_step;
	s_csd_step_idx = 0U;
	s_csd_pin_desc = &g_tt_config[0x0148U];
	csd_set_rx_gain(12U);
	csd_set_pin_default(1U);
	csd_route_rx_pins(s_csd_pin_desc);
	csd_set_mut_seq_pw(48U);
	csd_start_conversion(0);
}

static void csd_freq_hop_isr_step(void)
{
	int16_t *dst = (int16_t *)(g_scan_active_buf + 900);
	csd_read_accum_mut(s_idac_cal_ptr + 64, dst, 0, s_mut_accum_shift);
	csd_scale_14ch(dst, s_csd_pin_desc, s_mut_norm_scale, s_mut_norm_shift);
	csd_dispatch_next();
}

void csd_hw_scan_freq_hop(void)
{
	uint32_t off = 10U * s_csd_freq_slot;
	csd_setup_mutual(s_idac_cal_ptr[off + 2], s_idac_cal_ptr[off + 3]);
	hal_nvic_set_vector(IRQ_CSD_SCAN, csd_isr_aux_cb);
	s_csd_aux_cb = csd_freq_hop_isr_step;
	csd_set_pin_default(1U);
	s_csd_pin_desc = &g_tt_config[0x0148U + 40U * g_csd_noise_bank];
	csd_route_rx_pins(s_csd_pin_desc);
	csd_start_conversion(0);
}

static void csd_dispatch_next(void)
{
	for (;;) {
		s_csd_freq_slot = 0U;
		if ((s_csd_pending_mask & 1U) != 0U) {
			s_csd_pending_mask &= ~1U;
			int8_t idx = g_scan_mode_map[s_csd_hw_mode][0];
			if (idx >= 0) {
				s_csd_freq_slot = (uint8_t)csd_freq_slot_from_mode(idx);
				csd_setup_mutual(s_idac_cal_ptr[10U * s_csd_freq_slot + 2U],
				                 s_idac_cal_ptr[10U * s_csd_freq_slot + 3U]);
				uint8_t banks = cfg_u8(0x003EU);
				csd_start_mutual_tx(&g_tt_config[0x0148U + 40U * (banks - 1U)],
				                    0U, 17U, (uint8_t)(banks - 1U));
				s_csd_done_mask |= 1U;
				return;
			}
		} else if ((s_csd_pending_mask & 2U) != 0U) {
			s_csd_pending_mask &= ~2U;
			int8_t idx = g_scan_mode_map[s_csd_hw_mode][2];
			if (idx >= 0) {
				uint32_t entry = cfg_u32(0x0020U + 4U * (uint32_t)(idx + 22));
				s_self_dst_buf     = g_scan_active_buf + 736;
				s_csd_self_subconv = (uint8_t)((entry >> 16) & 0xFFU);
				s_self_target_cap  = cfg_u16(0x0044U);
				csd_setup_self_common((uint16_t)(entry & 0xFFFFU));
				csd_start_self_rx(s_idac_cal_ptr[4], s_idac_cal_ptr[5]);
				s_csd_done_mask |= 2U;
				return;
			}
		} else if ((s_csd_pending_mask & 4U) != 0U) {
			s_csd_pending_mask &= ~4U;
			int8_t idx = g_scan_mode_map[s_csd_hw_mode][1];
			if (idx >= 0) {
				uint32_t entry = cfg_u32(0x0020U + 4U * (uint32_t)(idx + 22));
				s_self_dst_buf     = g_scan_active_buf + 736;
				s_csd_self_subconv = (uint8_t)((entry >> 16) & 0xFFU);
				s_self_target_cap  = cfg_u16(0x0044U);
				csd_setup_self_common((uint16_t)(entry & 0xFFFFU));
				csd_start_self_tx();
				s_csd_done_mask |= 4U;
				return;
			}
		} else if ((s_csd_pending_mask & 8U) != 0U) {
			s_csd_pending_mask &= ~8U;
			int8_t idx = g_scan_mode_map[s_csd_hw_mode][3];
			if (idx >= 0) {
				s_btn_dst_buf   = g_scan_active_buf + 810;
				s_csd_freq_slot = (uint8_t)csd_freq_slot_from_mode(idx);
				csd_setup_btn_mut();
				s_csd_step_idx = 0U;
				s_csd_pin_desc = &g_tt_config[0x01C0U]; /* 0xF2C0 */
				csd_set_pin_default(1U);
				csd_route_rx_pins(s_csd_pin_desc);
				CSD_PIN_CFG[16] = 2U;
				csd_start_conversion(0);
				s_csd_done_mask |= 8U;
				return;
			}
		} else if ((s_csd_pending_mask & 0x10U) != 0U) {
			s_csd_pending_mask &= ~0x10U;
			int8_t idx = g_scan_mode_map[s_csd_hw_mode][4];
			if (idx >= 0) {
				s_btn_dst_buf = g_scan_active_buf + 818;
				csd_setup_btn_self();
				s_csd_step_idx = 0U;
				s_csd_pin_desc = &g_tt_config[0x01C0U];
				csd_set_pin_default(1U);
				csd_route_rx_pins(s_csd_pin_desc);
				CSD_PIN_CFG[g_tt_config[0x00E4U + 28U]] = 10U;
				csd_start_conversion(1);
				s_csd_done_mask |= 0x10U;
				return;
			}
		} else if ((s_csd_pending_mask & 0x20U) != 0U) {
			s_csd_pending_mask &= ~0x20U;
			int8_t idx = g_scan_mode_map[s_csd_hw_mode][5];
			if (idx >= 0) {
				uint32_t entry = cfg_u32(0x0020U + 4U * (uint32_t)(idx + 22));
				s_csd_self_subconv = (uint8_t)((entry >> 16) & 0xFFU);
				s_self_target_cap  = cfg_u16(0x004AU);
				csd_setup_self_common((uint16_t)(entry & 0xFFFFU));
				s_self_dst_buf = g_scan_active_buf + 826;
				csd_start_self_rx(s_idac_cal_ptr[4], s_idac_cal_ptr[5]);
				s_csd_done_mask |= 0x20U;
				return;
			}
		} else if ((s_csd_pending_mask & 0x40U) != 0U) {
			s_csd_pending_mask &= ~0x40U;
			csd_hw_scan_noise(0, s_csd_hw_mode);
			s_csd_done_mask |= 0x40U;
			return;
		} else if ((s_csd_pending_mask & 0x80U) != 0U) {
			s_csd_pending_mask &= ~0x80U;
			s_csd_freq_slot = (uint8_t)csd_freq_slot_from_mode(g_scan_mode_map[s_csd_hw_mode][0]);
			csd_hw_scan_freq_hop();
			s_csd_done_mask |= 0x80U;
			return;
		} else {
			s_csd_done = 1U;
			return;
		}
	}
}

void csd_hw_start_scan(int mask, uint8_t mode_idx)
{
	s_csd_done         = 0U;
	s_csd_done_mask    = 0U;
	s_csd_pending_mask = (uint16_t)mask;
	s_csd_hw_mode      = mode_idx;
	csd_dispatch_next();
}

int csd_hw_is_done(void)
{
	if (s_csd_done == 0U)
		return 0;
	s_mut_scale_done = s_mut_norm_scale;
	s_mut_norm_done  = s_mut_norm_shift;
	return 1;
}

static int csd_cond_done(void *arg)
{
	(void)arg;
	return csd_hw_is_done();
}

/* =========================================================================
 * IDAC Calibration & Analog Offset SAR (0x2FBC..0x37F4)
 * ========================================================================= */
static int32_t csd_avg_scan(int mask)
{
	int16_t *buf = (int16_t *)g_scan_active_buf;
	int count = 0;

	if (mask == 1)      { count = 10 * (int)g_csd_tx_rows; }
	else if (mask == 2) { buf = (int16_t *)(g_scan_active_buf + 736); count = 10; }
	else if (mask == 4) { buf = (int16_t *)(g_scan_active_buf + 756); count = 18; }
	else if (mask == 8 || mask == 16) { return 0; }
	else return 0;

	csd_hw_start_scan(mask, 0U);
	while (!csd_hw_is_done())
		;

	int32_t sum = 0;
	int i;
	for (i = 0; i < count; i++)
		sum += buf[i];
	return (count > 0) ? (sum / count) : 0;
}

static int csd_check_cal_band(int mask, const uint16_t *offset_ptr, uint32_t pct)
{
	s_csd_cal_raw_mode = 1U;
	int32_t avg = csd_avg_scan(mask);
	uint32_t mag = (avg < 0) ? (uint32_t)(-avg) : (uint32_t)avg;
	s_csd_cal_raw_mode = 0U;
	return mag <= ((uint32_t)(*offset_ptr) * pct) / 100U;
}

int csd_hw_load_idac_nvm(void)
{
	if (rom_crc16(FLASH_NVM_IDAC_ADDR + 2, 190U, 0xFFFFU) != 0U)
		return 0;
	if (!csd_check_cal_band(1, &s_mut_offset, 25U))
		return 0;
	if (!csd_check_cal_band(2, &s_self_offset, 50U))
		return 0;
	if (!csd_check_cal_band(4, &s_self_offset, 50U))
		return 0;
	return 1;
}

static void csd_bsearch_rx_gain(uint8_t *gain_slot, int neg_polarity, int mask)
{
	uint32_t bit = 64U;
	uint32_t val = 0U;
	int32_t last_avg = 0;

	do {
		val |= bit;
		*gain_slot = (val > 12U) ? (uint8_t)val : 12U;
		last_avg = csd_avg_scan(mask);
		if (((last_avg < 0) ? 1 : 0) != neg_polarity)
			val &= ~bit;
		bit >>= 1;
	} while (bit != 0U);

	*gain_slot ^= 1U;
	int32_t alt_avg = csd_avg_scan(mask);
	if (alt_avg < 0) alt_avg = -alt_avg;
	if (last_avg < 0) last_avg = -last_avg;
	if (alt_avg > last_avg)
		*gain_slot ^= 1U;
}

static uint8_t csd_sweep_idac_range(uint8_t *range_slot, int mask)
{
	static const uint8_t k_ranges[7] = { 0, 1, 2, 3, 4, 5, 6 };
	int32_t errs[7];
	int i, best = 0;

	for (i = 0; i < 7; i++) {
		*range_slot = k_ranges[i];
		int32_t avg = csd_avg_scan(mask);
		errs[i] = (avg < 0) ? -avg : avg;
	}
	for (i = 1; i < 7; i++) {
		if (errs[i] > errs[best])
			break;
		best = i;
	}
	return k_ranges[best];
}

static uint8_t csd_initial_gain_est(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
	uint32_t raw = (48U * (a + 1U) * 2500U * d) / (160U * b * c);
	uint32_t res = (raw + 5U) / 10U;
	if (res < 12U) res = 12U;
	if (res > 127U) res = 127U;
	return (uint8_t)res;
}

static void csd_cal_channel_gains(int16_t *out_gains, uint8_t idac_idx, uint8_t rx_gain)
{
	int16_t meas[28];
	int pass, ch;
	uint32_t period_est = 2U * rx_gain;

	s_csd_cal_gain_mode = 1U;
	for (pass = 1; pass >= 0; pass--) {
		for (ch = 13; ch >= 0; ch--) {
			s_csd_done = 0U;
			s_csd_pending_mask = 0U;
			uint32_t saved_mod = CSD_MOD_CTL;

			if (idac_idx == 8U) {
				csd_setup_mutual(8U, s_idac_cal_ptr[3]);
				CSD_IDAC_CH[ch] |= 0x10000U;
				CSD_RX_GAIN_CTL = (CSD_RX_GAIN_CTL & 0xF0FFFFFFU) |
				                  (0x03000000U * (uint32_t)pass) | 0x20000000U;
				csd_start_mutual_tx(&g_tt_config[0x0148U], 0U, 0U, 0U);
			} else {
				uint16_t pw = (period_est >= 50U) ? 171U : ((period_est >= 36U) ? 228U : 342U);
				csd_setup_self_common(pw);
				CSD_IDAC_CH[ch] |= 0x10000U;
				CSD_RX_GAIN_CTL = (CSD_RX_GAIN_CTL & 0xF0FFFFFFU) |
				                  (0x07000000U * (uint32_t)pass) | 0x28000000U;
				csd_start_self_rx(idac_idx, rx_gain);
			}

			while (!csd_hw_is_done())
				;

			CSD_IDAC_CH[ch] &= ~0x10000U;
			CSD_MOD_CTL = saved_mod;
			if (pass != 0) {
				meas[2 * ch]     = (int16_t)CSD_ACCUM_HWORD[2 * ch];
				meas[2 * ch + 1] = (int16_t)CSD_ACCUM_HWORD[2 * ch + 1];
			} else {
				meas[2 * ch]     = (int16_t)(meas[2 * ch]     - (int16_t)CSD_ACCUM_HWORD[2 * ch]);
				meas[2 * ch + 1] = (int16_t)(meas[2 * ch + 1] - (int16_t)CSD_ACCUM_HWORD[2 * ch + 1]);
			}
		}
	}

	int32_t min_v = 0x7FFFFFFF;
	for (ch = 0; ch < 28; ch++) {
		if (meas[ch] < min_v)
			min_v = meas[ch];
	}
	for (ch = 0; ch < 28; ch++)
		out_gains[ch] = (meas[ch] != 0) ? (int16_t)((min_v << 14) / meas[ch]) : 0x4000;

	CSD_RX_GAIN_CTL &= 0xD0FFFFFFU;
	s_csd_cal_gain_mode = 0U;
}

static void csd_sar_offset_pass(uint8_t *out_offsets, int polarity)
{
	int step, ch;
	for (step = 0; step < 5; step++) {
		CSD_INTR_SCAN = 0xFFFFFFFFU;
		CSD_CTRL = 0x20000000U;
		CSD_CMD  = 1U;
		while ((CSD_INTR_SCAN & 1U) == 0U)
			;
		int delta = 1 << (4 - step);
		for (ch = 0; ch < 14; ch++) {
			int8_t cur = (int8_t)((int32_t)CSD_IDAC_CH[ch] >> 8);
			int cmp = (int)((CSD_AFE_BIAS >> ch) & 1U);
			int dir = ((polarity == 0) ^ (cur < 0)) ? 1 : 0;
			cur = (dir == cmp) ? (int8_t)(cur - delta) : (int8_t)(cur + delta);
			CSD_IDAC_CH[ch] = (((uint32_t)(uint8_t)cur << 8) & 0x7FFFU) - 0x40000000U;
			if (step == 4) {
				if (polarity != 0) {
					int8_t prev = (int8_t)out_offsets[ch];
					if (((prev ^ cur) & 0x80) != 0)
						cur = (int8_t)((((prev & 0x1F) - (cur & 0x1F)) >> 1) ^ (prev & 0xE0));
					else
						cur = (int8_t)((prev + cur) / 2);
				}
				out_offsets[ch] = (uint8_t)cur;
			}
		}
	}
}

static void csd_cal_idac_offsets(uint8_t *cal_buf)
{
	int i;
	CSD_CTRL = 0U;
	hal_nvic_disable(IRQ_CSD_SCAN);
	CSD_PIN_DEFAULT = 0U;
	CSD_PWR_CTL = 0x80000000U;
	CSD_MOD_CTL = (CSD_MOD_CTL & 0x00600000U) | 0xA0188000U;
	CSD_RX_GAIN_CTL = 0xC0800000U;
	hal_delay_us(30U);
	CSD_RX_GAIN_CTL = 0xC0000000U;
	CSD_AFE_MODE = 0x00200000U;
	for (i = 0; i < 29; i++)
		CSD_SEQ_RAM[i] = g_csd_seq_alt[i];
	CSD_SEQ_CFG1 = 0x1C160006U;
	CSD_TX_CFG0 = 1U;
	CSD_SUBCONV_OFFSET = 0U;
	CSD_CTRL = 0xE0000000U;
	CSD_IDAC_RANGE = (uint32_t)cal_buf[2] | 0x20U;

	CSD_AFE_MODE &= ~(1U << 14);
	REG32(0x400A7100U) = 0xC0000000U;
	csd_sar_offset_pass(cal_buf + 176, 0);

	CSD_AFE_MODE |= (1U << 14);
	REG32(0x400A7100U) = 0xC0000000U;
	csd_sar_offset_pass(cal_buf + 176, 1);

	for (i = 0; i < 14; i++)
		cal_buf[176 + i] &= 0x3FU;
}

static void csd_cal_mutual(uint8_t *cal_buf)
{
	int i;
	s_csd_cal_raw_mode = 1U;
	for (i = 0; i < 28; i++) {
		cal_buf[64 + 2 * i]     = 0x00U;
		cal_buf[64 + 2 * i + 1] = 0x40U;
	}
	s_idac_cal_ptr = cal_buf;
	cal_buf[3] = csd_initial_gain_est(7U, 54U, 30U, 250U);
	cal_buf[2] = csd_sweep_idac_range(&cal_buf[2], 1);
	csd_cal_idac_offsets(cal_buf);
	csd_hw_init();
	csd_hw_enable_irqs();
	csd_bsearch_rx_gain(&cal_buf[3], 1, 1);
	s_csd_cal_raw_mode = 0U;
}

static void csd_cal_self(uint8_t *cal_buf)
{
	int i;
	s_csd_cal_raw_mode = 1U;
	for (i = 0; i < 28; i++) {
		cal_buf[120 + 2 * i]     = 0x00U;
		cal_buf[120 + 2 * i + 1] = 0x40U;
	}
	s_idac_cal_ptr = cal_buf;
	uint8_t g = csd_initial_gain_est(7U, 156U, 50U, 350U);
	cal_buf[5] = g;
	cal_buf[7] = g;
	cal_buf[4] = csd_sweep_idac_range(&cal_buf[4], 2);
	cal_buf[6] = csd_sweep_idac_range(&cal_buf[6], 4);
	csd_bsearch_rx_gain(&cal_buf[5], 0, 2);
	csd_bsearch_rx_gain(&cal_buf[7], 0, 4);
	s_csd_cal_raw_mode = 0U;
}

int csd_hw_calibrate_idacs(uint16_t mask)
{
	uint8_t cal_buf[192];
	int i;
	for (i = 0; i < 192; i++)
		cal_buf[i] = FLASH_NVM_IDAC_ADDR[i];

	csd_hw_start_scan(0, 0U);
	if ((mask & 1U) != 0U)
		csd_cal_mutual(cal_buf);
	if ((mask & 6U) != 0U)
		csd_cal_self(cal_buf);

	s_csd_cal_raw_mode = 1U;
	if ((mask & 1U) != 0U)
		csd_cal_channel_gains((int16_t *)(cal_buf + 64), cal_buf[2], cal_buf[3]);
	if ((mask & 6U) != 0U)
		csd_cal_channel_gains((int16_t *)(cal_buf + 120), cal_buf[4], cal_buf[5]);
	s_csd_cal_raw_mode = 0U;

	/* Propagate calibrated mutual gain across alternate frequency slots 1..5 */
	for (i = 1; i < 6; i++) {
		int j;
		for (j = 0; j < 10; j++)
			cal_buf[10 * i + 2 + j] = cal_buf[2 + j];
		uint16_t freq_div = cfg_u16(0x0020U + 4U * (uint32_t)(i + 23));
		if (freq_div != 0U)
			cal_buf[10 * i + 3] = (uint8_t)((54U * cal_buf[3]) / freq_div);
	}

	uint16_t crc = rom_crc16(cal_buf + 2, 190U, 0xFFFFU);
	cal_buf[0] = (uint8_t)(crc & 0xFFU);
	cal_buf[1] = (uint8_t)(crc >> 8);
	(void)flash_write_bytes(FLASH_NVM_IDAC_ADDR, cal_buf, 192U);
	s_idac_cal_ptr = FLASH_NVM_IDAC_ADDR;
	return 0;
}

static const void *csd_get_data_struct(int id, uint16_t *out_len)
{
	switch (id) {
	case 0:  *out_len = 10U; return s_idac_cal_ptr + 2;
	case 4:  *out_len = 10U; return s_idac_cal_ptr + 12;
	case 5:  *out_len = 10U; return s_idac_cal_ptr + 22;
	case 7:  *out_len = 10U; return s_idac_cal_ptr + 32;
	case 8:  *out_len = 10U; return s_idac_cal_ptr + 42;
	case 9:  *out_len = 10U; return s_idac_cal_ptr + 52;
	case 16: *out_len = 56U; return s_idac_cal_ptr + 64;
	case 17: *out_len = 56U; return s_idac_cal_ptr + 120;
	case 18: *out_len = 14U; return s_idac_cal_ptr + 176;
	default: *out_len = 0U;  return NULL;
	}
}

/* =========================================================================
 * Pin Short & Open Hardware Self-Tests (0x39B4..0x3CE6)
 * ========================================================================= */
static void csd_short_isr(void)
{
	CSD_INTR_SCAN = 1U;
	if (CSD_NOISE_CTL != 0U)
		s_short_overflow = 1U;
	csd_hw_stop();
	s_csd_done = 1U;
}

static int32_t csd_accum_diff_sum(void)
{
	int32_t sum = 0;
	int i;
	for (i = 31; i >= 0; i--) {
		uint16_t w = CSD_ACCUM_HWORD[i];
		sum += (int8_t)(w & 0xFFU) - (int8_t)(w >> 8);
	}
	return sum;
}

static int csd_test_pin_pair(uint32_t pin_a, uint32_t pin_b, uint32_t thresh)
{
	int pass = 1;
	REG32(0x400A0040U) = (uint32_t)g_csd_idac_map[pin_a & 7U] | 0x80000000U;
	csd_start_conversion(0);
	while (s_csd_done == 0U)
		;
	int32_t base = (int16_t)csd_accum_diff_sum();

	CSD_PIN_CFG[pin_a] = 4U;
	if (pin_b != 255U)
		CSD_PIN_CFG[pin_b] = 1U;
	s_csd_done = 0U;
	s_short_overflow = 0U;
	csd_start_conversion(0);
	while (s_csd_done == 0U)
		;

	int32_t delta = csd_accum_diff_sum() - base;
	if (delta < 0) delta = -delta;
	if ((uint32_t)delta > thresh || s_short_overflow != 0U)
		pass = 0;

	csd_set_pin_default(0U);
	return pass;
}

int csd_hw_test_shorts(int mode, uint8_t *out_5bytes)
{
	int pass = 1;
	uint32_t i, j;
	const uint8_t *pin_en = &g_tt_config[0x00D4U]; /* 0xF1D4 */

	for (i = 0U; i < 5U; i++)
		out_5bytes[i] = 0U;

	csd_hw_init();
	csd_hw_init_once();
	CSD_SEQ_CFG1 = 0x3817E706U;
	CSD_AFE_MODE &= ~(1U << 16);
	for (i = 0U; i < 14U; i++)
		CSD_IDAC_CH[i] = 0xC0000000U;
	CSD_CTRL = 71U;
	s_short_pw = 245U;
	csd_set_seq_pulse_widths(255U, 1, &CSD_SEQ_RAM[6]);
	CSD_IDAC_RANGE = 12U;
	CSD_RX_GAIN_CTL = 0x00181000U;
	CSD_SUBCONV_OFFSET = 40U;
	hal_nvic_set_vector(IRQ_CSD_SCAN, csd_short_isr);
	csd_set_pin_default(0U);

	for (i = 0U; i < 37U; i++) {
		uint8_t bit_i = (uint8_t)(1U << (i & 7U));
		if (mode == 0) {
			if ((pin_en[i >> 3] & bit_i) != 0U && !csd_test_pin_pair(i, 255U, 0x45D3U)) {
				out_5bytes[i >> 3] |= bit_i;
				pass = 0;
			}
		} else if (mode == 1) {
			for (j = i + 1U; j < 37U; j++) {
				uint8_t bit_j = (uint8_t)(1U << (j & 7U));
				if ((pin_en[i >> 3] & bit_i) != 0U &&
				    (pin_en[j >> 3] & bit_j) != 0U &&
				    !csd_test_pin_pair(i, j, 0x45D3U)) {
					out_5bytes[i >> 3] |= bit_i;
					out_5bytes[j >> 3] |= bit_j;
					pass = 0;
				}
			}
		}
	}

	REG32(0x400A0040U) = 0U;
	csd_hw_init();
	csd_hw_init_once();
	return pass;
}

static int csd_hw_test_opens(void)
{
	uint8_t tmp_cal[192];
	const uint8_t *saved_cal = s_idac_cal_ptr;
	uint8_t saved_single = g_param_single_tx_mode;
	int fail_cnt = 0;
	uint32_t i;

	for (i = 0U; i < 192U; i++)
		tmp_cal[i] = saved_cal[i];
	tmp_cal[2] = g_param_open_gain;
	tmp_cal[3] = g_param_open_idac;
	tmp_cal[8] = 8U; tmp_cal[9] = 127U;
	tmp_cal[10] = 8U; tmp_cal[11] = 127U;

	s_idac_cal_ptr = tmp_cal;
	g_param_single_tx_mode = 1U;
	raw_pipeline_acquire_mutual(0);
	g_param_single_tx_mode = saved_single;

	uint8_t *fail_map = (uint8_t *)g_mut_diff_buf;
	for (i = 0U; i < PANEL_NODE_COUNT; i++) {
		fail_map[i] = 0U;
		if ((int32_t)g_mut_raw_buf[i] - (int32_t)param_get_u16(0x06U) > 0) {
			fail_map[i] = 1U;
			fail_cnt++;
		}
	}

	raw_pipeline_acquire_btn_mut(0);
	s_idac_cal_ptr = saved_cal;
	return (fail_cnt == 0);
}

/* =========================================================================
 * Top-Level Scan Controller Public API (0x1A60..0x1C90)
 * ========================================================================= */
void scan_ctrl_init(void *scratch)
{
	g_scan_active_buf = (uint8_t *)scratch;
	g_scan_done_buf   = (uint8_t *)scratch;
	g_scan_frame.mut_diff      = g_mut_diff_buf;
	g_scan_frame.mut_raw       = g_mut_raw_buf;
	g_scan_frame.self_rx_raw   = g_self_rx_raw_buf;
	g_scan_frame.self_tx_raw   = g_self_tx_raw_buf;
	g_scan_frame.self_rx_diff  = g_self_rx_diff_buf;
	g_scan_frame.self_tx_diff  = g_self_tx_diff_buf;
	g_scan_frame.aux_raw       = g_aux_raw_buf;
	g_scan_frame.aux_diff      = g_aux_diff_buf;
	g_scan_frame.aux_base      = g_aux_base_buf;
	g_scan_frame.btn_mut_raw   = g_btn_mut_raw_buf;
	g_scan_frame.btn_self_raw  = g_btn_self_raw_buf;
	g_scan_frame.btn_mut_diff  = g_btn_mut_diff_buf;
	g_scan_frame.btn_self_diff = g_btn_self_diff_buf;

	s_csd_aux_cb = csd_aux_mark_done;
	csd_hw_init_once();
	raw_pipeline_init();
	baseline_mgr_init();
	noise_mgr_init();

	if (s_cal_done_boot == 0U) {
		if (!csd_hw_load_idac_nvm()) {
			csd_hw_calibrate_idacs(63U);
			(void)csd_hw_save_idac_nvm();
		} else {
			/* Verify frequency offset table; recalibrate if missing */
			if (noise_mgr_eval_post_scan() == 0)
				(void)csd_hw_save_idac_nvm();
		}
		s_cal_done_boot = 1U;
	}

	baseline_mgr_reset(63U);
	s_reinit_base_pend = 1U;
}

int scan_ctrl_start(uint16_t scan_mask, uint8_t mode, void *scratch)
{
	uint8_t freq = g_noise_freq_idx;
	g_scan_frame.timestamp_ms    = timer_get_ms();
	g_scan_frame.timestamp_100us = (uint32_t)(timer_get_us() / 100ULL);
	g_scan_active_buf = (uint8_t *)scratch;

	uint16_t eff_mask = (uint16_t)(scan_mask | (uint16_t)baseline_mgr_needs_rescan());
	if (((eff_mask & 1U) | freq) != 0U)
		eff_mask |= 0x40U;

	s_cur_mode_req = (freq != 0U && mode != freq) ? freq : mode;
	csd_hw_start_scan(eff_mask, g_scan_mode_pairs[s_cur_mode_req & 7U][0]);
	s_scan_in_flight = 1U;
	return 1;
}

int scan_ctrl_is_fault(void)
{
	if (s_csd_fault == 1U)
		return 1;
	CSD_PWR_CTL = 0x80000000U;
	CSD_CTRL   |= 0x80000000U;
	int ok = (CSD_ANALOG_STATUS != 0U);
	csd_hw_stop();
	return ok == 0;
}

int scan_ctrl_wait_done(void)
{
	if (s_scan_in_flight == 0U)
		return 0;

	hal_wait_sleep_cond(csd_cond_done, NULL);
	s_scan_in_flight = 0U;
	g_scan_done_buf  = g_scan_active_buf;
	s_done_scan_mask = s_csd_done_mask;
	s_done_mode      = s_cur_mode_req;

	if (scan_ctrl_is_fault()) {
		s_scan_data_ready = 0U;
	} else {
		s_scan_data_ready = 1U;
		if ((s_done_scan_mask & 0x40U) != 0U)
			s_scan_data_ready = (uint8_t)noise_mgr_eval_post_scan();
	}
	return s_scan_data_ready;
}

void scan_ctrl_clear_ready(void)
{
	s_scan_data_ready = 0U;
}

int scan_ctrl_is_ready(void)
{
	return (int)s_scan_data_ready;
}

ScanFrame *scan_ctrl_process(uint8_t mode_flag, int update_aux)
{
	g_scan_mode_flag  = mode_flag;
	s_scan_data_ready = 0U;

	uint8_t flt_mode = g_scan_mode_pairs[s_done_mode & 7U][1];
	noise_mgr_process(flt_mode, s_done_scan_mask);
	int neg_diff = baseline_mgr_has_neg_diff();
	baseline_mgr_update(flt_mode, s_done_scan_mask);

	if (update_aux != 0)
		baseline_mgr_bump_aux_settle();

	if (neg_diff != 0 && s_reinit_base_pend != 0U && s_scan_in_flight == 0U && g_noise_freq_idx == 0U) {
		s_reinit_base_pend = 0U;
		baseline_mgr_reset(1U);
	}
	if ((s_done_scan_mask & 1U) != 0U)
		noise_mgr_update_mutual();

	g_scan_frame.scan_mode = s_done_mode;
	g_scan_frame.scan_mask = s_done_scan_mask;
	return &g_scan_frame;
}

int scan_ctrl_selftest_shorts(uint8_t *out_buf, uint16_t *out_len)
{
	uint8_t res0[5], res1[5];
	int i, pass;
	*out_len = 15U;
	pass  = csd_hw_test_shorts(0, res0);
	pass &= csd_hw_test_shorts(1, res1);
	for (i = 0; i < 5; i++) {
		out_buf[i]      = g_tt_config[0x00D4U + (uint32_t)i];
		out_buf[5 + i]  = res0[i];
		out_buf[10 + i] = res1[i];
	}
	return pass;
}

int scan_ctrl_selftest_opens(void *scratch)
{
	g_scan_active_buf = (uint8_t *)scratch;
	return csd_hw_test_opens();
}

void *scan_ctrl_get_opens_buf(uint16_t *out_len)
{
	*out_len = PANEL_NODE_COUNT;
	return g_scan_frame.mut_diff;
}

void *scan_ctrl_get_idac_struct(uint16_t *out_len)
{
	return (void *)(uintptr_t)csd_get_data_struct(0, out_len);
}

int scan_ctrl_calibrate(uint16_t mask, void *scratch)
{
	g_scan_active_buf = (uint8_t *)scratch;
	g_scan_done_buf   = (uint8_t *)scratch;
	csd_hw_calibrate_idacs(mask);
	if ((mask & 1U) != 0U) {
		noise_mgr_reset_state();
		(void)csd_hw_save_idac_nvm();
		s_reinit_base_pend = 1U;
	}
	baseline_mgr_reset(mask);
	return 0;
}

int scan_ctrl_init_baselines(uint16_t mask, void *scratch)
{
	g_scan_active_buf = (uint8_t *)scratch;
	g_scan_done_buf   = (uint8_t *)scratch;
	if ((mask & 1U) != 0U) {
		noise_mgr_reset_state();
		s_reinit_base_pend = 1U;
	}
	baseline_mgr_reset(mask);
	return 0;
}

void scan_ctrl_sleep(void)
{
	csd_hw_shutdown();
}

void scan_ctrl_wakeup(void)
{
	scan_ctrl_init(g_scan_active_buf);
}

int scan_ctrl_is_noise_max(void)
{
	return g_scan_frame.noise_state == 7U;
}

ScanFrame *scan_ctrl_get_frame(void)
{
	return &g_scan_frame;
}
