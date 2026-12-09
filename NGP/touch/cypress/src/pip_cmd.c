/*
 * pip_cmd.c - Application Entry, Main Event Loop, Boot Self-Check, Parameter Table,
 * Flash Data Block Access, Self-Test & Full Cypress PIP Command Dispatcher (0x00..0x72).
 *
 * Reimplements original firmware 0x1A00..0x1A5A and 0xA650..0xB8DC.
 */
#include "firmware.h"

/* =========================================================================
 * Application State (original 0x200000CC..0x200000D3, 0x200003BC..0x200003E7)
 * ========================================================================= */
static uint16_t s_event_mask           = 0U;    /* 0x200000CC */
static void   (*s_event_cb)(void)      = NULL;  /* 0x200000D0 */

static uint8_t  s_buf_toggle           = 0U;    /* 0x200003BC */
static uint8_t  s_config_valid         = 0U;    /* 0x200003BD */
static uint8_t  s_config_crc_err       = 0U;    /* 0x200003BE */
static uint8_t  s_panel_hw_id          = 0xFFU; /* 0x200003BF */
static uint8_t  s_scan_timer_fired     = 0U;    /* 0x200003C0 */
static uint8_t  s_wdt_timer_fired      = 0U;    /* 0x200003C1 */
static ScanFrame        *s_cur_scan    = NULL;  /* 0x200003C4 */
static TouchReportFrame *s_cur_report  = NULL;  /* 0x200003C8 */
static int      s_wdt_timer_id         = -1;    /* 0x200003CC */
static uint32_t s_boot_post_code       = 0U;    /* 0x200003D0 */
static uint8_t  s_pip_toggle_bit       = 0U;    /* 0x200003D4 */
static uint8_t  s_scan_running         = 1U;    /* 0x200003D5 */
static uint8_t  s_selftest_kind        = 0U;    /* 0x200003D6 */
static uint16_t s_selftest_len         = 0U;    /* 0x200003D8 */
static uint8_t *s_selftest_buf         = NULL;  /* 0x200003DC */
static uint32_t s_silicon_caps         = 0U;    /* 0x200003E0 */
static const AppCapDescriptor *s_cap_desc = NULL; /* 0x200003E4 */

/* Double-buffered scratch RAM (original 0x20001744 and 0x20001B44, 1 KB each) */
static uint8_t s_scratch_buf[2][1024];

/* =========================================================================
 * Event Hooks & Scratch Helpers (0x1A00..0x1A5A, 0xA650..0xA710, 0xAB0C)
 * ========================================================================= */
void app_entry(void)
{
	app_main(&g_app_cap_desc);
}

uint8_t app_read_user_id_byte(int offset)
{
	return g_tt_user_row[4 + offset];
}

uint8_t app_get_panel_type(void)
{
	return 4U;
}

void app_event_hook(uint16_t mask)
{
	if ((s_event_mask & mask) != 0U && s_event_cb != NULL)
		s_event_cb();
}

void app_set_event_mask(uint16_t mask)
{
	s_event_mask = mask;
}

void app_set_event_cb(void (*cb)(void))
{
	s_event_cb = cb;
}

void *app_get_inactive_scratch(void)
{
	scan_ctrl_clear_ready();
	return s_buf_toggle ? s_scratch_buf[1] : s_scratch_buf[0];
}

void *app_get_active_scratch(void)
{
	return s_buf_toggle ? s_scratch_buf[0] : s_scratch_buf[1];
}

static void scan_interval_cb(int slot)
{
	(void)slot;
	s_scan_timer_fired = 1U;
}

static void wdt_refresh_cb(int slot)
{
	(void)slot;
	s_wdt_timer_fired = 1U;
}

static int cond_scan_timer_done(void *arg)
{
	(void)arg;
	return (int)s_scan_timer_fired;
}

static int cond_tx_queue_empty(void *arg)
{
	(void)arg;
	if (comm_is_tx_queue_empty(0) != 0)
		return 1;
	if (s_wdt_timer_fired != 0U) {
		s_wdt_timer_fired = 0U;
		timer_arm(s_wdt_timer_id, 1000U);
	}
	hal_wdt_clear();
	return 0;
}

static int cond_comm_idle(void *arg)
{
	(void)arg;
	if (comm_is_idle() != 0)
		return 1;
	if (s_wdt_timer_fired != 0U) {
		s_wdt_timer_fired = 0U;
		timer_arm(s_wdt_timer_id, 1000U);
	}
	hal_wdt_clear();
	return 0;
}

static void send_frame_to_host(void)
{
	app_event_hook(0x0200U);
	if (g_param_quiet_comm != 1U) {
		hal_wait_sleep_cond(cond_tx_queue_empty, NULL);
		comm_send_report(0, app_get_active_scratch(), s_cur_report, s_cur_scan);
		hal_wait_sleep_cond(cond_comm_idle, NULL);
	}
}

/* =========================================================================
 * Silicon Capability Check & Parameter Table (0xAC5C..0xAD0C, 0xB79C..0xB8DC)
 * ========================================================================= */
static void cap_init(const AppCapDescriptor *desc)
{
	SiliconDieInfo die;
	s_cap_desc = desc;
	s_silicon_caps = 0U;
	if (srom_get_silicon_id(&die) != 0) {
		int i;
		for (i = (int)desc->silicon_id_count - 1; i >= 0; i--) {
			if (desc->silicon_ids[i] == die.silicon_id) {
				s_silicon_caps = desc->cap_flags[i];
				return;
			}
		}
	}
}

static int cap_mode_is_allowed(uint8_t mode)
{
	int i;
	for (i = (int)s_cap_desc->allowed_mode_count - 1; i >= 0; i--) {
		if (s_cap_desc->allowed_modes[i] == mode)
			return 1;
	}
	return 0;
}

static int cap_validate_boot_config(void)
{
	uint8_t f = g_param_feature_mask;
	uint8_t mode = (f & 1U) ? 1U : 0U;

	if (((s_silicon_caps >> 16) & 0x0FU) < 6U ||
	    ((s_silicon_caps >> 24) & 0x3FU) < 28U ||
	    (((s_silicon_caps & 4U) == 0U) && g_param_self_cap_en == 1U) ||
	    (((s_silicon_caps & 8U) == 0U) && g_param_finger_en == 1U)) {
		return 0;
	}
	if ((f & 2U) != 0U) {
		if ((s_silicon_caps & 2U) == 0U)
			return 0;
		mode |= 2U;
	}
	if ((f & 0x80U) != 0U) {
		if ((s_silicon_caps & 0x80U) == 0U)
			return 0;
		mode |= 0x80U;
	}
	return cap_mode_is_allowed(mode);
}

static int cap_validate_param_set(uint32_t param_id, uint32_t val)
{
	switch (param_id) {
	case 2U:
	case 208U: {
		uint8_t mode = (val & 1U) ? 1U : 0U;
		if ((val & 2U) != 0U) {
			if ((s_silicon_caps & 2U) == 0U)
				return 0;
			mode |= 2U;
		}
		if ((val & 0x80U) != 0U) {
			if ((s_silicon_caps & 0x80U) == 0U)
				return 0;
			mode |= 0x80U;
		}
		return cap_mode_is_allowed(mode);
	}
	case 4U:
		if (val != 1U)
			return 1;
		return (s_silicon_caps & 8U) != 0U;
	case 5U:
		if (val != 1U)
			return 1;
		return (s_silicon_caps & 4U) != 0U;
	default:
		return 1;
	}
}

static int param_set(uint32_t param_id, int size, uint32_t val)
{
	if (param_id == 75U)
		param_id = 1U;
	else if (param_id == 208U)
		param_id = 2U;
	else if (param_id >= 35U)
		return 1;

	uint16_t desc = g_pip_param_desc[param_id];
	if ((int)(desc >> 12) != size)
		return 2;

	uint32_t off = desc & 0x0FFFU;
	switch (size) {
	case 1:
		g_boot_params.param_bytes[off] = (uint8_t)val;
		break;
	case 2:
		g_boot_params.param_bytes[off]     = (uint8_t)(val & 0xFFU);
		g_boot_params.param_bytes[off + 1] = (uint8_t)(val >> 8);
		break;
	case 4:
		g_boot_params.param_bytes[off]     = (uint8_t)(val & 0xFFU);
		g_boot_params.param_bytes[off + 1] = (uint8_t)((val >> 8) & 0xFFU);
		g_boot_params.param_bytes[off + 2] = (uint8_t)((val >> 16) & 0xFFU);
		g_boot_params.param_bytes[off + 3] = (uint8_t)(val >> 24);
		break;
	default:
		return 2;
	}
	return 0;
}

static int param_get(uint32_t param_id, int *out_size, uint32_t *out_val)
{
	if (param_id == 75U)
		param_id = 1U;
	else if (param_id == 208U)
		param_id = 2U;
	else if (param_id >= 35U)
		return 1;

	uint16_t desc = g_pip_param_desc[param_id];
	int sz = (int)(desc >> 12);
	uint32_t off = desc & 0x0FFFU;
	*out_size = sz;

	switch (sz) {
	case 1:
		*out_val = g_boot_params.param_bytes[off];
		break;
	case 2:
		*out_val = (uint32_t)g_boot_params.param_bytes[off] |
		           ((uint32_t)g_boot_params.param_bytes[off + 1] << 8);
		break;
	case 4:
		*out_val = (uint32_t)g_boot_params.param_bytes[off] |
		           ((uint32_t)g_boot_params.param_bytes[off + 1] << 8) |
		           ((uint32_t)g_boot_params.param_bytes[off + 2] << 16) |
		           ((uint32_t)g_boot_params.param_bytes[off + 3] << 24);
		break;
	default:
		return 2;
	}
	return 0;
}

/* =========================================================================
 * Boot Initialization Helpers (0xA9A2, 0xAB1E, 0xAB96, 0xABAE, 0xAD14..0xADB0)
 * ========================================================================= */
static void flash_init_user_row(void)
{
	uint16_t sz = 68U;
	uint16_t max_sz = 126U;
	uint16_t crc;
	(void)flash_fill_bytes((void *)(uintptr_t)g_tt_user_row, 0U, 128U);
	(void)flash_write_bytes((void *)(uintptr_t)(g_tt_user_row + 0), &sz, 2U);
	(void)flash_write_bytes((void *)(uintptr_t)(g_tt_user_row + 2), &max_sz, 2U);
	crc = rom_crc16(g_tt_user_row, sz, 0xFFFFU);
	(void)flash_write_bytes((void *)(uintptr_t)(g_tt_user_row + 126), &crc, 2U);
}

static void app_set_debug_mask(uint16_t mask)
{
	comm_set_debug_pin_mode(mask != 0U ? 1U : 0U);
	app_set_event_mask(mask);
}

static uint8_t read_panel_hw_id_straps(void)
{
	/* Config strap pin descriptor at offset 0x00CF */
	uint8_t desc = cfg_u8(0x00CFU);
	if (((desc >> 3) & 3U) == 0U)
		return 0xFFU;

	int port = desc & 1;
	int drive;
	if ((desc & 0x18U) == 8U) {
		drive = 1;
	} else {
		gpio_write_pin(port, 0, 1);
		drive = 2;
	}
	gpio_config_pin(port, 0, 0, drive);
	hal_delay_us(1U);
	uint8_t id = (uint8_t)gpio_read_pin(port, 0);
	gpio_config_pin(port, 0, 0, 0);
	return id;
}

static int boot_comm_init(void)
{
	ScbConfig scb_cfg;
	IntPinConfig int_cfg;

	scb_cfg.mode = 0U; /* I2C slave */
	scb_cfg.addr_or_cfg = 0x64U; /* 7-bit I2C addr 0x64 (8-bit 0xC8) */

	int_cfg.drive_mode   = app_get_panel_type();
	int_cfg.active_level = 0U; /* Active low ATTN */
	int_cfg.port         = 1U;
	int_cfg.pin          = 3U;

	gpio_set_pin_table(0, 0);
	gpio_set_pin_table(1, 0);
	s_panel_hw_id = read_panel_hw_id_straps();

	comm_register(0, 0, &scb_cfg, &int_cfg);
	if (comm_start(0) == 0)
		hal_fatal_halt();
	return 1;
}

static uint32_t run_boot_post(void)
{
	uint32_t code = (hal_get_reset_cause() == 1) ? 1U : 0U;
	uint16_t stored_crc = cfg_u16(0x0410U);
	uint16_t calc_crc = rom_crc16(g_tt_config, 0x0410U, 0xFFFFU);

	s_config_valid = 0U;
	s_config_crc_err = (calc_crc != stored_crc) ? 1U : 0U;
	if (s_config_crc_err != 0U)
		return code;

	code |= 0x0106U;
	if (!scan_ctrl_is_fault())
		code |= 0x0010U;
	if (cap_validate_boot_config() != 0)
		code |= 0x0200U;
	if ((code & 0x0200U) == 0U)
		return code;

	s_config_valid = 1U;
	return code | 0x0008U;
}

static void boot_post_init(void)
{
	s_boot_post_code = run_boot_post();
}

static void pip_state_init(void)
{
	s_pip_toggle_bit = 0U;
	s_scan_running   = 1U;
	s_selftest_kind  = 0U;
}

/* =========================================================================
 * PIP Sub-Handlers (0xADBE..0xB790)
 * ========================================================================= */
static const uint8_t *pip_get_ebid_block(int ebid, uint32_t *out_size)
{
	if (ebid == 0) {
		*out_size = 1040U;
		return g_tt_config;
	}
	if (ebid == 1) {
		*out_size = 126U;
		return g_tt_user_row;
	}
	if (ebid == 2) {
		*out_size = 62U;
		return g_tt_config + 0x04C0;
	}
	*out_size = 0U;
	return NULL;
}

static void pip_cmd_get_sysinfo(uint8_t *resp)
{
	SiliconDieInfo die;
	(void)srom_get_silicon_id(&die);

	resp[1]  = 1U;                     /* PIP major */
	resp[2]  = 3U;                     /* PIP minor */
	resp[3]  = 7U;                     /* App FW product ID lo */
	resp[4]  = 0U;                     /* App FW product ID hi */
	resp[5]  = PANEL_FW_MAJOR;         /* FW major 0x02 */
	resp[6]  = PANEL_FW_MINOR;         /* FW minor 0x08 */
	resp[7]  = 0xF7U;                  /* Revctrl[0] */
	resp[8]  = 0xFDU;                  /* Revctrl[1] */
	resp[9]  = 0x0BU;                  /* Revctrl[2] */
	resp[10] = 0x00U;                  /* Revctrl[3] */
	resp[11] = (uint8_t)(PANEL_CFG_VERSION & 0xFFU);
	resp[12] = (uint8_t)(PANEL_CFG_VERSION >> 8);
	resp[13] = 0U;                     /* BL major */
	resp[14] = 0U;                     /* BL minor */
	resp[15] = die.revision;
	resp[16] = die.lot_id[0];
	resp[17] = (uint8_t)(die.silicon_id & 0xFFU);
	resp[18] = (uint8_t)(die.silicon_id >> 8);
	resp[19] = die.lot_id[1];
	resp[20] = die.lot_id[2];
	resp[21] = die.wafer_id;
	resp[22] = die.die_x;
	resp[23] = die.die_y;
	resp[24] = die.die_sort;
	resp[25] = die.die_minor;
	resp[26] = 0U;
	resp[27] = (uint8_t)(s_boot_post_code & 0xFFU);
	resp[28] = (uint8_t)((s_boot_post_code >> 8) & 0xFFU);
	resp[29] = PANEL_TX_COUNT;
	resp[30] = PANEL_RX_COUNT;
	resp[31] = (uint8_t)(PANEL_LEN_X_01MM & 0xFFU);
	resp[32] = (uint8_t)(PANEL_LEN_X_01MM >> 8);
	resp[33] = (uint8_t)(PANEL_LEN_Y_01MM & 0xFFU);
	resp[34] = (uint8_t)(PANEL_LEN_Y_01MM >> 8);
	resp[35] = (uint8_t)(PANEL_RES_X & 0xFFU);
	resp[36] = (uint8_t)(PANEL_RES_X >> 8);
	resp[37] = (uint8_t)(PANEL_RES_Y & 0xFFU);
	resp[38] = (uint8_t)(PANEL_RES_Y >> 8);
	resp[39] = 0xFFU;                  /* Max Z */
	resp[40] = 0U;                     /* Flags */
	resp[41] = 0U;
	resp[42] = 1U;                     /* Self-cap enabled */
	resp[43] = s_panel_hw_id;
	resp[44] = 0U;
	resp[45] = 3U;
	resp[46] = 6U;                     /* Max touches */
}

static uint16_t pip_cmd_read_data_block(uint8_t *resp, const uint8_t *req)
{
	uint16_t row_id = (uint16_t)(req[0] | ((uint16_t)req[1] << 8));
	uint16_t len    = (uint16_t)(req[2] | ((uint16_t)req[3] << 8));
	uint8_t  ebid   = req[4];
	uint32_t blk_sz = 0U;
	const uint8_t *blk = pip_get_ebid_block(ebid, &blk_sz);

	resp[2] = ebid;
	resp[5] = 0U;

	uint32_t off = (uint32_t)row_id << 7;
	if (blk == NULL || len > 128U || off + len > blk_sz + 2U) {
		resp[1] = 1U;
		resp[3] = 0U;
		resp[4] = 0U;
		return 6U;
	}

	resp[1] = 0U;
	if (len == 0U) {
		uint16_t rem = (off >= blk_sz) ? 0U : (uint16_t)(blk_sz - off);
		resp[3] = (uint8_t)(rem & 0xFFU);
		resp[4] = (uint8_t)(rem >> 8);
		return 6U;
	}

	resp[3] = (uint8_t)(len & 0xFFU);
	resp[4] = (uint8_t)(len >> 8);
	uint32_t i;
	for (i = 0U; i < len; i++)
		resp[6U + i] = blk[off + i];

	uint16_t crc = rom_crc16(resp + 6U, len, 0xFFFFU);
	resp[6U + len]     = (uint8_t)(crc & 0xFFU);
	resp[6U + len + 1] = (uint8_t)(crc >> 8);
	return (uint16_t)(len + 8U);
}

static void pip_cmd_write_data_block(uint8_t *resp, uint8_t *req)
{
	uint16_t row_id = (uint16_t)(req[0] | ((uint16_t)req[1] << 8));
	uint16_t len    = (uint16_t)(req[2] | ((uint16_t)req[3] << 8));
	uint8_t  ebid   = req[4];
	uint32_t blk_sz = 0U;
	const uint8_t *blk = pip_get_ebid_block(ebid, &blk_sz);

	resp[1] = 1U;
	resp[2] = ebid;
	resp[3] = 0U;
	resp[4] = 0U;

	if (blk == NULL || len > 128U || ((uint32_t)row_id << 7) + len > blk_sz + 2U)
		return;

	/* Verify 8-byte Cypress PIP security key */
	uint32_t i;
	for (i = 0U; i < 8U; i++) {
		if (g_pip_security_key[i] != req[5U + len + i])
			return;
	}

	/* Verify CRC-16 over payload */
	uint16_t crc = rom_crc16(req + 5U, len, 0xFFFFU);
	if (req[5U + len + 8U] != (uint8_t)(crc & 0xFFU) ||
	    req[5U + len + 9U] != (uint8_t)(crc >> 8))
		return;

	if (row_id == 0U) {
		req[5] = blk[0];
		req[6] = blk[1];
		req[7] = blk[2];
		req[8] = blk[3];
	}

	if (flash_write_bytes((void *)(uintptr_t)(blk + ((uint32_t)row_id << 7)), req + 5U, len) == 0) {
		resp[1] = 0U;
		resp[3] = (uint8_t)(len & 0xFFU);
		resp[4] = (uint8_t)(len >> 8);
	}
}

static uint16_t pip_cmd_retrieve_panel_scan(uint8_t *resp, const uint8_t *req, const ScanFrame *scan)
{
	uint16_t offset = (uint16_t)(req[0] | ((uint16_t)req[1] << 8));
	uint16_t req_n  = (uint16_t)(req[2] | ((uint16_t)req[3] << 8));
	uint8_t  dtype  = req[4];

	resp[1] = 1U;
	resp[2] = dtype;
	if (scan == NULL)
		return 6U;

	const int16_t *src = NULL;
	const int16_t *sub_a = NULL;
	const int16_t *sub_b = NULL;
	uint32_t avail = 0U;
	int is_signed_16 = 1;

	switch (dtype) {
	case 0U: src = scan->mut_raw;  avail = PANEL_NODE_COUNT; break;
	case 1U: sub_a = scan->mut_raw; sub_b = scan->mut_diff; avail = PANEL_NODE_COUNT; break;
	case 2U: src = scan->mut_diff; avail = PANEL_NODE_COUNT; break;
	case 3U: src = scan->self_rx_raw;  avail = 28U; break;
	case 4U: sub_a = scan->self_rx_raw; sub_b = scan->self_rx_diff; avail = 28U; break;
	case 5U: src = scan->self_rx_diff; avail = 28U; break;
	case 6U: src = scan->aux_raw;  avail = 10U; is_signed_16 = 0; break;
	case 7U: src = scan->aux_base; avail = 10U; is_signed_16 = 0; break;
	case 8U: src = scan->aux_diff; avail = 10U; is_signed_16 = 0; break;
	default: return 6U;
	}

	if (src == NULL && (sub_a == NULL || sub_b == NULL))
		return 6U;

	uint32_t count = (offset >= avail) ? 0U : (avail - offset);
	if (count > req_n)
		count = req_n;
	if (count > 123U)
		count = 123U;

	resp[1] = 0U;
	resp[3] = (uint8_t)(count & 0xFFU);
	resp[4] = (uint8_t)(count >> 8);
	resp[5] = is_signed_16 ? 0x3AU : 0x32U;

	uint32_t i;
	for (i = 0U; i < count; i++) {
		int16_t v = (src != NULL)
			? src[offset + i]
			: (int16_t)(sub_a[offset + i] - sub_b[offset + i]);
		resp[6U + 2U * i]     = (uint8_t)(v & 0xFF);
		resp[6U + 2U * i + 1] = (uint8_t)((uint16_t)v >> 8);
	}
	return (uint16_t)(2U * count + 6U);
}

static uint16_t pip_cmd_retrieve_data_struct(uint8_t *resp, const uint8_t *req)
{
	uint16_t offset = (uint16_t)(req[0] | ((uint16_t)req[1] << 8));
	uint16_t req_n  = (uint16_t)(req[2] | ((uint16_t)req[3] << 8));
	uint16_t total  = 0U;
	const uint8_t *src = (const uint8_t *)scan_ctrl_get_idac_struct(&total);

	resp[2] = req[4];
	if (src == NULL) {
		resp[1] = 1U;
		return 6U;
	}

	uint32_t count = (offset >= total) ? 0U : (uint32_t)(total - offset);
	if (count > req_n)
		count = req_n;
	if (count > 246U)
		count = 246U;

	resp[1] = 0U;
	resp[3] = (uint8_t)(count & 0xFFU);
	resp[4] = (uint8_t)(count >> 8);
	resp[5] = 0x39U;

	uint32_t i;
	for (i = 0U; i < count; i++)
		resp[6U + i] = src[offset + i];
	return (uint16_t)(count + 6U);
}

static void pip_cmd_run_selftest(uint8_t *resp, const uint8_t *req)
{
	uint8_t *scratch = (uint8_t *)app_get_inactive_scratch();
	int pass = 0;

	s_selftest_buf  = scratch;
	s_selftest_kind = 0U;
	s_selftest_len  = 0U;

	switch (req[0]) {
	case 1U:
		if (s_config_valid != 0U) {
			pass = scan_ctrl_selftest_shorts(scratch, &s_selftest_len) &
			       scan_ctrl_selftest_opens(scratch);
		}
		break;
	case 2U:
	case 4U:
		pass = scan_ctrl_selftest_shorts(scratch, &s_selftest_len);
		s_selftest_kind = 2U;
		break;
	case 3U:
		if (s_config_valid != 0U) {
			pass = scan_ctrl_selftest_opens(scratch);
			s_selftest_buf = (uint8_t *)scan_ctrl_get_opens_buf(&s_selftest_len);
			s_selftest_kind = 1U;
		}
		break;
	default:
		resp[1] = 1U;
		return;
	}

	resp[1] = 0U;
	resp[2] = (pass == 0) ? 1U : 0U;
}

static uint16_t pip_cmd_get_selftest_results(uint8_t *resp, const uint8_t *req)
{
	uint8_t test_id = req[4];
	resp[1] = 1U;
	resp[2] = test_id;
	resp[5] = 0U;

	if ((test_id == 2U || test_id == 4U) && s_selftest_kind != 2U)
		return 6U;
	if (test_id == 3U && s_selftest_kind != 1U)
		return 6U;
	if (test_id != 2U && test_id != 3U && test_id != 4U)
		return 6U;

	uint16_t offset = (uint16_t)(req[0] | ((uint16_t)req[1] << 8));
	uint16_t req_n  = (uint16_t)(req[2] | ((uint16_t)req[3] << 8));
	uint32_t count  = (offset >= s_selftest_len) ? 0U : (uint32_t)(s_selftest_len - offset);
	if (count > req_n)
		count = req_n;
	if (count > 246U)
		count = 246U;

	resp[1] = 0U;
	resp[3] = (uint8_t)(count & 0xFFU);
	resp[4] = (uint8_t)(count >> 8);
	uint32_t i;
	for (i = 0U; i < count; i++)
		resp[6U + i] = s_selftest_buf[offset + i];
	return (uint16_t)(count + 6U);
}

static uint16_t pip_cmd_sony_identify(uint8_t *resp)
{
	SiliconDieInfo die;
	(void)srom_get_silicon_id(&die);

	resp[1]  = PANEL_CTRL_ID_HI;       /* 0x44 */
	resp[2]  = PANEL_CTRL_ID_LO;       /* 0x28 */
	resp[3]  = PANEL_FW_MAJOR;         /* 0x02 */
	resp[4]  = PANEL_FW_MINOR;         /* 0x08 */
	resp[5]  = (uint8_t)(PANEL_CFG_VERSION & 0xFFU); /* 0x0D */
	resp[6]  = (uint8_t)(PANEL_CFG_VERSION >> 8);    /* 0x80 */
	resp[7]  = app_read_user_id_byte(0);
	resp[8]  = app_read_user_id_byte(1);
	resp[9]  = app_read_user_id_byte(2);
	resp[10] = app_read_user_id_byte(3);
	resp[11] = die.lot_id[0];
	resp[12] = die.lot_id[1];
	resp[13] = die.lot_id[2];
	resp[14] = die.wafer_id;
	resp[15] = die.die_x;
	resp[16] = die.die_y;
	resp[17] = die.die_sort;
	resp[18] = die.die_minor;
	return 19U;
}

/* =========================================================================
 * Main PIP Command Dispatcher (0xB132)
 * ========================================================================= */
static uint32_t pip_cmd_dispatch(PipRespPacket *resp_pkt, const PipCmdPacket *cmd,
                                 int comm_idx, const ScanFrame *scan)
{
	uint8_t *resp = resp_pkt->buf;
	uint8_t op = cmd->opcode & 0x7FU;
	uint32_t action = 0U;

	resp_pkt->len = 1U;
	resp[0] = op;

	/* Commands 0x20..0x5F require scanning to be suspended first */
	if (op >= 0x20U && op <= 0x5FU && s_scan_running != 0U) {
		resp[0] = 0U;
		resp[1] = cmd->opcode;
		resp_pkt->len = 2U;
		goto done;
	}

	switch (op) {
	case PIP_CMD_NOP:
		break;

	case PIP_CMD_START_BOOTLOADER:
		g_boot_params.bootloader_magic = CYPRESS_BOOTLOADER_MAGIC;
		hal_system_reset();
		break;

	case PIP_CMD_GET_SYSINFO:
		pip_cmd_get_sysinfo(resp);
		resp_pkt->len = 47U;
		break;

	case PIP_CMD_SUSPEND_SCANNING:
		action = PIP_ACT_SUSPEND_SCAN;
		s_scan_running = 0U;
		break;

	case PIP_CMD_RESUME_SCANNING:
		action = PIP_ACT_RESUME_SCAN;
		s_scan_running = 1U;
		break;

	case PIP_CMD_GET_PARAM: {
		uint32_t pid = cmd->payload[0];
		int sz = 0;
		uint32_t val = 0U;
		resp[1] = (uint8_t)pid;
		if (param_get(pid, &sz, &val) != 0) {
			resp[2] = 0U;
			resp_pkt->len = 3U;
		} else {
			resp[2] = (uint8_t)sz;
			int i;
			for (i = 0; i < sz; i++)
				resp[3 + i] = (uint8_t)((val >> (8 * i)) & 0xFFU);
			resp_pkt->len = (uint16_t)(sz + 3);
		}
		break;
	}

	case PIP_CMD_SET_PARAM: {
		uint32_t pid = cmd->payload[0];
		int sz = cmd->payload[1];
		uint32_t val = (uint32_t)cmd->payload[2] |
		               ((uint32_t)cmd->payload[3] << 8) |
		               ((uint32_t)cmd->payload[4] << 16) |
		               ((uint32_t)cmd->payload[5] << 24);
		resp[1] = (uint8_t)pid;
		resp[2] = 0U;
		if (cap_validate_param_set(pid, val) != 0 && param_set(pid, sz, val) == 0)
			resp[2] = (uint8_t)sz;
		resp_pkt->len = 3U;
		break;
	}

	case PIP_CMD_GET_NOISE_METRICS:
		if (scan != NULL) {
			resp[1] = scan->noise_level;
			resp[2] = 0U;
			resp[3] = scan->noise_metric;
			resp[4] = 0U;
			resp[5] = scan->self_cap_active;
		} else {
			resp[1] = resp[2] = resp[3] = resp[4] = resp[5] = 0U;
		}
		resp_pkt->len = 6U;
		break;

	case PIP_CMD_SET_POWER_MODE:
		if (cmd->payload[0] == 0U)
			action = PIP_ACT_EXIT_SLEEP;
		else if (cmd->payload[0] == 1U)
			action = PIP_ACT_ENTER_SLEEP;
		break;

	case PIP_CMD_RESERVED_09:
		resp[1] = 0U;
		resp_pkt->len = 2U;
		break;

	case PIP_CMD_VERIFY_DATA_BLOCK_CRC: {
		uint32_t blk_sz = 0U;
		const uint8_t *blk = pip_get_ebid_block(cmd->payload[0], &blk_sz);
		resp[1] = 1U;
		if (blk != NULL) {
			uint16_t data_sz = (uint16_t)(blk[0] | ((uint16_t)blk[1] << 8));
			uint16_t stored  = (uint16_t)(blk[blk_sz] | ((uint16_t)blk[blk_sz + 1U] << 8));
			uint16_t calc    = rom_crc16(blk, data_sz, 0xFFFFU);
			resp[2] = (uint8_t)(calc & 0xFFU);
			resp[3] = (uint8_t)(calc >> 8);
			resp[4] = (uint8_t)(stored & 0xFFU);
			resp[5] = (uint8_t)(stored >> 8);
			if (stored == calc)
				resp[1] = 0U;
		}
		resp_pkt->len = 6U;
		break;
	}

	case PIP_CMD_GET_DATA_ROW_SIZE:
		resp[1] = 128U;
		resp[2] = 0U;
		resp_pkt->len = 3U;
		break;

	case PIP_CMD_READ_DATA_BLOCK:
		resp_pkt->len = pip_cmd_read_data_block(resp, cmd->payload);
		break;

	case PIP_CMD_WRITE_DATA_BLOCK:
		pip_cmd_write_data_block(resp, cmd->payload);
		resp_pkt->len = 5U;
		break;

	case PIP_CMD_RETRIEVE_DATA_STRUCT:
		resp_pkt->len = pip_cmd_retrieve_data_struct(resp, cmd->payload);
		break;

	case PIP_CMD_SET_DATA_STRUCT:
		resp[1] = (cmd->payload[4] != 2U) ? 1U : 0U;
		resp[2] = cmd->payload[4];
		resp[3] = cmd->payload[2];
		resp[4] = cmd->payload[3];
		resp_pkt->len = 5U;
		break;

	case PIP_CMD_RUN_SELF_TEST:
		pip_cmd_run_selftest(resp, cmd->payload);
		resp_pkt->len = 3U;
		break;

	case PIP_CMD_GET_SELF_TEST_RESULTS:
		resp_pkt->len = pip_cmd_get_selftest_results(resp, cmd->payload);
		break;

	case PIP_CMD_CALIBRATE_IDACS: {
		resp[1] = 1U;
		if (s_config_valid != 0U) {
			uint16_t mask = 0U;
			if (cmd->payload[0] == 0U)      mask = 1U;
			else if (cmd->payload[0] == 1U) mask = 8U;
			else if (cmd->payload[0] == 2U) mask = 6U;
			if (mask != 0U) {
				scan_ctrl_calibrate(mask, app_get_inactive_scratch());
				resp[1] = 0U;
			}
		}
		resp_pkt->len = 2U;
		break;
	}

	case PIP_CMD_INIT_BASELINES: {
		resp[1] = 1U;
		if (s_config_valid != 0U) {
			uint8_t flags = cmd->payload[0];
			uint16_t mask = (flags & 1U) ? 1U : 0U;
			if ((flags & 2U) != 0U) mask |= 0x18U;
			if ((flags & 4U) != 0U) mask |= 0x26U;
			if (mask != 0U) {
				scan_ctrl_init_baselines(mask, app_get_inactive_scratch());
				resp[1] = 0U;
			}
		}
		resp_pkt->len = 2U;
		break;
	}

	case PIP_CMD_EXEC_PANEL_SCAN:
		action = PIP_ACT_EXEC_PANEL_SCAN;
		resp[1] = (s_config_valid != 0U) ? 0U : 1U;
		resp_pkt->len = 2U;
		break;

	case PIP_CMD_RETRIEVE_PANEL_SCAN:
		resp_pkt->len = pip_cmd_retrieve_panel_scan(resp, cmd->payload, scan);
		break;

	case PIP_CMD_START_SENSOR_DATA_MODE:
		action = PIP_ACT_SENSOR_MODE_ON;
		comm_set_sensor_mode(comm_idx, 1U, cmd->payload, cmd->payload_len);
		break;

	case PIP_CMD_STOP_SENSOR_DATA_MODE:
		action = PIP_ACT_SENSOR_MODE_OFF;
		comm_set_sensor_mode(comm_idx, 0U, NULL, 0U);
		break;

	case PIP_CMD_SENSOR_DATA_MODE_2:
		comm_set_sensor_mode(comm_idx, 2U, NULL, 0U);
		break;

	case PIP_CMD_SET_DEBUG_MASK:
		action = ((uint32_t)cmd->payload[0] << 16) | PIP_ACT_SET_DEBUG_MASK;
		resp[1] = 0U;
		resp_pkt->len = 2U;
		break;

	case PIP_CMD_SONY_IDENTIFY:
		if (cmd->payload[0] == 1U)
			resp_pkt->len = pip_cmd_sony_identify(resp);
		break;

	case PIP_CMD_SONY_SET_REPORT_MODE:
		(void)sony_set_report_mode(cmd->payload[0]);
		resp[1] = (uint8_t)sony_is_short_report_mode();
		resp_pkt->len = 2U;
		break;

	case PIP_CMD_SONY_WRITE_CUSTOM_ID: {
		(void)flash_write_bytes((void *)(uintptr_t)(g_tt_user_row + 4), cmd->payload, 4U);
		uint16_t crc = rom_crc16(g_tt_user_row, 0U, 0xFFFFU);
		(void)flash_write_bytes((void *)(uintptr_t)(g_tt_user_row + 126), &crc, 2U);
		resp_pkt->len = 1U;
		break;
	}

	default:
		resp[0] = 0U;
		resp[1] = cmd->opcode;
		resp_pkt->len = 2U;
		break;
	}

done:
	s_pip_toggle_bit ^= 0x80U;
	resp[0] |= s_pip_toggle_bit;
	return action;
}

/* =========================================================================
 * Main Event Loop (0xA710) & Application Entry (0xAA82)
 * ========================================================================= */
static void app_main_loop(void) __attribute__((noreturn));
static void app_main_loop(void)
{
	int force_send = 0;
	int sleeping = 0;
	int scanning_enabled = 1;
	int scan_timer_id = timer_alloc(scan_interval_cb);

	s_wdt_timer_id = timer_alloc(wdt_refresh_cb);
	s_wdt_timer_fired = 1U;
	s_cur_scan = scan_ctrl_get_frame();

	for (;;) {
		hal_wdt_clear();
		timer_poll_ilo_recal();

		uint32_t action = 0U;
		PipCmdPacket *cmd = comm_poll_cmd(0, app_get_active_scratch());
		if (cmd != NULL) {
			PipRespPacket resp;
			resp.buf = comm_get_resp_buf(0, app_get_active_scratch());
			resp.len = 0U;
			action = pip_cmd_dispatch(&resp, cmd, 0, s_cur_scan);
			comm_send_pip_resp(0, app_get_active_scratch(), &resp);
			hal_wait_sleep_cond(cond_comm_idle, NULL);

			if ((action & PIP_ACT_SUSPEND_SCAN) != 0U) {
				scanning_enabled = 0;
			} else if ((action & PIP_ACT_RESUME_SCAN) != 0U) {
				scanning_enabled = 1;
			} else if ((action & PIP_ACT_ENTER_SLEEP) != 0U) {
				sleeping = 1;
				scan_ctrl_sleep();
				comm_enter_sleep();
				touch_engine_sleep();
			} else if ((action & PIP_ACT_EXIT_SLEEP) != 0U) {
				sleeping = 0;
				comm_exit_sleep();
				scan_ctrl_wakeup();
				touch_engine_wakeup();
			} else if ((action & PIP_ACT_SET_DEBUG_MASK) != 0U) {
				app_set_debug_mask((uint16_t)(action >> 16));
			} else if ((action & PIP_ACT_SENSOR_MODE_ON) != 0U) {
				force_send = 1;
			} else if ((action & PIP_ACT_SENSOR_MODE_OFF) != 0U) {
				force_send = 0;
			}
		}

		if (sleeping != 0) {
			hal_wdt_disable_for_sleep();
			hal_enter_deep_sleep();
			hal_wdt_restore_after_sleep();
			continue;
		}

		if (s_config_valid == 0U)
			continue;

		if ((action & PIP_ACT_EXEC_PANEL_SCAN) != 0U) {
			uint16_t smask = 0U;
			uint32_t interval_ms = 0U;
			int smode = 0;
			uint8_t pipelined = 0U;
			char mode_flag = 0;
			uint8_t aux_flag = 0U;

			touch_engine_get_schedule(&smask, &interval_ms, &smode,
			                          &pipelined, &mode_flag, &aux_flag);
			scan_ctrl_start(smask, (uint8_t)smode, app_get_active_scratch());
			scan_ctrl_wait_done();
			if (scan_ctrl_is_ready() || scan_ctrl_is_noise_max()) {
				if (scan_ctrl_is_ready())
					scan_ctrl_process((uint8_t)mode_flag, aux_flag);
				s_cur_report = touch_engine_process_frame(app_get_active_scratch(), s_cur_scan);
			}
			continue;
		}

		if (scanning_enabled != 0 && comm_is_host_awake(0) != 0) {
			uint16_t smask = 0U;
			uint32_t interval_ms = 0U, next_interval_ms = 0U;
			int smode = 0;
			uint8_t pipelined = 0U;
			char mode_flag = 0;
			uint8_t aux_flag = 0U;

			for (;;) {
				s_buf_toggle ^= 1U;
				touch_engine_get_schedule(&smask, &interval_ms, &smode,
				                          &pipelined, &mode_flag, &aux_flag);
				if (interval_ms != 0U) {
					s_scan_timer_fired = 0U;
					timer_arm(scan_timer_id, 1000U * interval_ms);
				}
				if (pipelined == 0U)
					scan_ctrl_clear_ready();

				void *buf = s_buf_toggle ? s_scratch_buf[1] : s_scratch_buf[0];
				scan_ctrl_start(smask, (uint8_t)smode, buf);
				if (pipelined == 0U)
					scan_ctrl_wait_done();

				if (scan_ctrl_is_ready() || scan_ctrl_is_noise_max()) {
					app_event_hook(0x0020U);
					if (scan_ctrl_is_ready())
						scan_ctrl_process((uint8_t)mode_flag, aux_flag);
					app_event_hook(0x0080U);
					app_event_hook(0x0002U);
					app_event_hook(0x0040U);
					s_cur_report = touch_engine_process_frame(app_get_active_scratch(), s_cur_scan);
					touch_engine_get_schedule(&smask, &next_interval_ms, &smode,
					                          &pipelined, &mode_flag, &aux_flag);
					if (next_interval_ms < interval_ms)
						s_scan_timer_fired = 1U;
					app_event_hook(0x0100U);
					if (s_cur_report != NULL || force_send != 0)
						send_frame_to_host();
				} else if (pipelined != 0U) {
					interval_ms = 0U;
				} else {
					break;
				}

				scan_ctrl_wait_done();
				if (interval_ms != 0U)
					hal_wait_deepsleep_cond(cond_scan_timer_done, NULL);
				app_event_hook(0x0001U);
				break;
			}
		}
	}
}

void app_main(const AppCapDescriptor *desc)
{
	g_param_self_cap_en  = 1U;
	g_param_finger_en    = 1U;
	g_param_feature_mask = 1U;
	g_param_quiet_comm   = 0U;

	hal_sys_init();
	timer_init();
	(void)scb0_init();
	hal_wdt_set_period(5000U);
	hal_wdt_enable();
	flash_init_user_row();
	cap_init(desc);

	s_buf_toggle = 1U;
	(void)boot_comm_init();
	boot_post_init();
	app_set_event_cb(comm_toggle_debug_pin);
	pip_state_init();

	if (s_config_crc_err != 0U) {
		hal_clk_pump_enable(0);
	} else {
		app_set_debug_mask(0U);
		hal_clk_pump_enable(0);
		scan_ctrl_init(app_get_active_scratch());
		touch_engine_init();
	}

	app_main_loop();
}
