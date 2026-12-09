/*
 * i2c_comm.c - HID-over-I2C / PIP Transport, Sony Custom Touch Packet Formatter,
 * Sensor Debug Reports, SCB0 TX/RX Queue & INT/ATTN Pin Driver.
 *
 * Reimplements original firmware 0xB8E8..0xCB08.
 */
#include "firmware.h"

/* =========================================================================
 * Internal State (original 0x200003E8..0x20000587 & 0x20001F44..0x20002067)
 * ========================================================================= */
typedef struct SonyTouchSlot {
	uint8_t  pad0;
	uint8_t  pad1;
	uint8_t  sony_id;     /* bits 6:0 = rolling ID, bit 7 = inactive */
	uint8_t  track_id;    /* Cypress track ID 0..3, or 32 = empty */
	uint16_t x;
	uint16_t y;
	uint8_t  force;
	uint8_t  area_y;
	uint8_t  area_x;
	uint8_t  pad11;
} SonyTouchSlot;

static CommInterface s_comm_if;                  /* 0x20001F44 */
static PipCmdPacket  s_parsed_cmd;               /* 0x20001F74 */

static uint8_t  s_wakeup_pending      = 0;       /* 0x200003E8 */
static uint8_t  s_boot_sent_init      = 1;       /* 0x200003E9 */
static uint16_t s_last_rx_len         = 0;       /* 0x200003EA */
static uint8_t  s_comm_flags          = 0;       /* 0x200003EC */
static uint8_t  s_short_rx_buf[8];               /* 0x200003EE */
static uint8_t  s_hid_power_param     = 0;       /* 0x200003F6 */

static uint8_t  s_sensor_report_mode  = 0;       /* 0x20000500 */
static uint8_t  s_hid_mode_active     = 1;       /* 0x20000501 */
static uint32_t s_hid_report_counter  = 0;       /* 0x20000504 */
static uint16_t s_sensor_node_list[25];          /* 0x20000508..0x20000539 */

static uint8_t       s_sony_short_mode = 0;      /* 0x2000053C[0] */
static SonyTouchSlot s_sony_slots[4];            /* 0x2000053C..0x20000579 */
static uint8_t       s_sony_next_id    = 0;      /* 0x2000057A */
static uint32_t      s_sony_timestamp  = 0;      /* 0x2000057C */

static uint8_t  s_bus_busy            = 0;       /* 0x20000580 */
static uint8_t  s_int_drive_mode      = 0;       /* 0x20000581 */
static uint8_t  s_int_active_lvl      = 0;       /* 0x20000582 */
static uint8_t  s_int_debug_mode      = 0;       /* 0x20000583 */
static uint8_t  s_int_port            = 0;       /* 0x20000584 */
static uint8_t  s_int_pin             = 0;       /* 0x20000585 */

static const uint8_t *s_tx_q_buf[4];             /* 0x20002008..0x20002017 */
static uint16_t       s_tx_q_len[4];             /* 0x20002018..0x2000201F */
static uint8_t        s_tx_q_prio[4];            /* 0x20002020..0x20002023 */
static const uint8_t *s_tx_imm_buf    = NULL;    /* 0x20002024 */
static uint16_t       s_tx_imm_len    = 0;       /* 0x20002028 */
static void (*s_rx_done_cb)(uint32_t) = NULL;    /* 0x2000202C */
static void (*s_tx_done_cb)(void)     = NULL;    /* 0x20002030 */
static uint8_t        s_tx_q_count    = 0;       /* 0x20002034 */
static uint8_t        s_tx_q_prio_cnt = 0;       /* 0x20002035 */
static uint8_t        s_tx_q_head     = 0;       /* 0x20002036 */
static uint8_t        s_tx_state      = 0;       /* 0x20002037 */
static const uint8_t *s_sony_resp_buf = NULL;    /* 0x20002038 */
static uint16_t       s_sony_resp_len = 0;       /* 0x2000203C */
static const uint8_t *s_sony_rpt_buf  = NULL;    /* 0x20002040 */
static uint16_t       s_sony_rpt_len  = 0;       /* 0x20002044 */
static uint8_t        s_sony_pkt_buf[32];        /* 0x20002048..0x20002067 */

/* Scratch report work buffer (original 0x20001F00) */
static uint8_t        s_hid_pkt_scratch[160];

/* =========================================================================
 * INT / ATTN GPIO Driver (0xCA3C..0xCB08)
 * ========================================================================= */
static void int_pin_write(int value)
{
	uint32_t key = irq_save();
	gpio_write_pin(s_int_port, s_int_pin, value);
	irq_restore(key);
}

static void int_pin_assert(void)
{
	if (s_int_debug_mode == 0U)
		int_pin_write(s_int_active_lvl);
}

static void int_pin_deassert(void)
{
	if (s_int_debug_mode == 0U)
		int_pin_write(s_int_active_lvl == 0U ? 1 : 0);
}

void comm_toggle_debug_pin(void)
{
	uint32_t key = irq_save();
	if (s_int_debug_mode == 1U) {
		int cur = gpio_read_pin(s_int_port, s_int_pin);
		gpio_write_pin(s_int_port, s_int_pin, cur == 0 ? 1 : 0);
	}
	irq_restore(key);
}

void comm_set_debug_pin_mode(uint8_t mode)
{
	s_int_debug_mode = mode;
}

static void int_pin_enable(void)
{
	int_pin_deassert();
	gpio_set_drive_mode(s_int_port, s_int_pin, s_int_drive_mode);
}

static void int_pin_disable(void)
{
	gpio_set_drive_mode(s_int_port, s_int_pin, 1); /* Hi-Z */
}

static void int_pin_init(const IntPinConfig *cfg)
{
	s_int_drive_mode = cfg->drive_mode;
	s_int_active_lvl = cfg->active_level;
	s_int_port       = cfg->port;
	s_int_pin        = cfg->pin;
	s_int_debug_mode = 0U;
	gpio_config_pin(s_int_port, s_int_pin, 0, 1);
}

/* =========================================================================
 * Sony Custom Touch Packet Formatter & Checksum (0xBF30..0xC254, 0xC5F4)
 * ========================================================================= */
static uint8_t sony_checksum_not(const uint8_t *buf, uint32_t len)
{
	uint8_t sum = 0U;
	uint32_t i;
	for (i = 0U; i < len; i++)
		sum = (uint8_t)(sum + buf[i]);
	return (uint8_t)~sum;
}

int sony_is_short_report_mode(void)
{
	return (int)s_sony_short_mode;
}

static int hid_mode_get(void)
{
	return (int)s_hid_mode_active;
}

static void hid_mode_set(uint32_t mode)
{
	if (mode <= 1U)
		s_hid_mode_active = (uint8_t)mode;
}

static uint32_t sony_map_contact_slot(const TouchRecord *rec)
{
	uint8_t ev = (rec->event_and_id >> 5) & 3U;
	uint8_t tid = rec->event_and_id & 0x1FU;
	uint32_t idx = 0U;

	if (ev == 1U) {
		/* Touchdown: find free slot */
		while (idx < 4U && (s_sony_slots[idx].sony_id & 0x80U) == 0U)
			idx++;
		if (idx >= 4U)
			return 4U;

		/* Allocate unique 7-bit rolling contact ID */
		uint8_t new_id;
		for (;;) {
			uint32_t j;
			int used = 0;
			new_id = s_sony_next_id;
			for (j = 0U; j < 4U; j++) {
				if (s_sony_slots[j].sony_id == new_id) {
					used = 1;
					break;
				}
			}
			s_sony_next_id = (uint8_t)((s_sony_next_id + 1U) & 0x7FU);
			if (!used)
				break;
		}
		s_sony_slots[idx].sony_id  = new_id;
		s_sony_slots[idx].track_id = tid;
		return idx;
	} else if (ev == 3U) {
		/* Liftoff: locate matching track_id and mark inactive */
		while (idx < 4U && s_sony_slots[idx].track_id != tid)
			idx++;
		if (idx >= 4U)
			return 4U;
		s_sony_slots[idx].sony_id |= 0x80U;
		s_sony_slots[idx].track_id = 32U;
		return idx;
	} else {
		/* Move / contact */
		while (idx < 4U && s_sony_slots[idx].track_id != tid)
			idx++;
		return idx;
	}
}

static int sony_encode_full_packet(uint8_t *out)
{
	uint32_t i;
	for (i = 0U; i < 32U; i++)
		out[i] = 0U;

	out[0] = 32U;
	out[1] = 0U;
	out[2] = HID_REPORT_ID_SONY_FULL;

	uint32_t pos = 3U;
	for (i = 0U; i < 4U; i++) {
		uint16_t x = s_sony_slots[i].x;
		uint16_t y = s_sony_slots[i].y;
		out[pos + 0U] = s_sony_slots[i].sony_id;
		out[pos + 1U] = (uint8_t)(x & 0xFFU);
		out[pos + 2U] = (uint8_t)((s_sony_slots[i].area_y << 3) | ((x >> 8) & 7U));
		out[pos + 3U] = (uint8_t)(y & 0xFFU);
		out[pos + 4U] = (uint8_t)((s_sony_slots[i].area_x << 3) | ((y >> 8) & 7U));
		out[pos + 5U] = s_sony_slots[i].force;
		pos += 6U;
	}

	uint32_t ts = s_sony_timestamp;
	out[pos + 0U] = (uint8_t)(ts & 0xFFU);
	out[pos + 1U] = (uint8_t)(((ts >> 8) & 0x0FU) | (((ts + 50U) & 0x0FU) << 4));
	out[pos + 2U] = (uint8_t)((ts + 50U) >> 4);
	out[pos + 4U] = 0U;
	out[pos + 3U] = sony_checksum_not(out + 3U, 29U);
	return (int)(pos + 5U);
}

static int sony_encode_short_packet(uint8_t *out)
{
	uint32_t i;
	for (i = 0U; i < 24U; i++)
		out[i] = 0U;

	out[0] = 24U;
	out[1] = 0U;
	out[2] = HID_REPORT_ID_SONY_SHORT;

	uint32_t pos = 3U;
	for (i = 0U; i < 4U; i++) {
		uint16_t x = s_sony_slots[i].x;
		uint16_t y = s_sony_slots[i].y;
		out[pos + 0U] = s_sony_slots[i].sony_id;
		out[pos + 1U] = (uint8_t)(x & 0xFFU);
		out[pos + 2U] = (uint8_t)((((y >> 8) & 7U) << 3) | ((x >> 8) & 7U));
		out[pos + 3U] = (uint8_t)(y & 0xFFU);
		out[pos + 4U] = s_sony_slots[i].force;
		pos += 5U;
	}

	out[pos] = sony_checksum_not(out + 3U, 21U);
	return (int)(pos + 1U);
}

static void sony_update_slots(uint32_t count, const TouchRecord *recs, uint32_t ts_100us)
{
	uint8_t active_mask[4] = { 0, 0, 0, 0 };
	uint32_t i;

	for (i = 0U; i < count; i++) {
		const TouchRecord *r = &recs[i];
		if ((r->event_and_id & 0x1FU) < 4U) {
			uint32_t slot = sony_map_contact_slot(r);
			if (slot < 4U) {
				active_mask[slot] = 1U;
				s_sony_slots[slot].x = r->x;
				s_sony_slots[slot].y = r->y;
				int32_t force = (200 * ((int32_t)r->z - 50)) / 112 + 50;
				if (force <= 10)
					force = 10;
				else if (force >= 255)
					force = 255;
				s_sony_slots[slot].force = (uint8_t)force;
				s_sony_slots[slot].area_y = (r->minor_axis > 31U) ? 31U : r->minor_axis;
				s_sony_slots[slot].area_x = (r->major_axis > 31U) ? 31U : r->major_axis;
			}
		}
	}

	for (i = 0U; i < 4U; i++) {
		if (active_mask[i] == 0U) {
			s_sony_slots[i].sony_id |= 0x80U;
			s_sony_slots[i].track_id = 32U;
		}
	}
	s_sony_timestamp = ts_100us;
}

static void sony_clear_all_slots(void)
{
	uint32_t i;
	for (i = 0U; i < 4U; i++) {
		s_sony_slots[i].sony_id |= 0x80U;
		s_sony_slots[i].track_id = 32U;
	}
}

int sony_set_report_mode(uint32_t mode)
{
	if (mode <= 1U)
		s_sony_short_mode = (uint8_t)mode;
	if (s_sony_short_mode != 0U)
		return sony_encode_short_packet(s_sony_pkt_buf);
	return sony_encode_full_packet(s_sony_pkt_buf);
}

static uint8_t *sony_build_report(uint8_t *out, const TouchReportFrame *report,
                                  const ScanFrame *scan, uint16_t *out_len, uint8_t *more)
{
	sony_update_slots(report->touch_count, report->touches, scan->timestamp_100us);
	if (s_sony_short_mode != 0U)
		*out_len = (uint16_t)sony_encode_short_packet(out);
	else
		*out_len = (uint16_t)sony_encode_full_packet(out);
	*more = 0U;
	return out;
}

/* =========================================================================
 * Standard HID Touch, Button, Wakeup & Sensor Debug Reports (0xBE7C, 0xC254..0xC5F4)
 * ========================================================================= */
static uint8_t *hid_build_touch_report(uint8_t *out, const TouchReportFrame *report,
                                       const ScanFrame *scan, uint16_t *out_len, uint8_t *more)
{
	uint32_t cnt = report->touch_count;
	uint16_t len = (uint16_t)(10U * cnt + 7U);
	uint32_t i;

	out[0] = (uint8_t)(len & 0xFFU);
	out[1] = (uint8_t)(len >> 8);
	out[2] = HID_REPORT_ID_TOUCH;
	out[3] = (uint8_t)(scan->timestamp_ms & 0xFFU);
	out[4] = (uint8_t)((scan->timestamp_ms >> 8) & 0xFFU);
	out[5] = (uint8_t)((report->large_object ? 0x20U : 0U) | (cnt & 0x1FU));
	s_hid_report_counter++;
	out[6] = (uint8_t)((scan->noise_state & 7U) | ((s_hid_report_counter & 3U) << 6));

	for (i = 0U; i < cnt; i++) {
		const TouchRecord *r = &report->touches[i];
		uint8_t *dst = out + 7U + 10U * i;
		dst[0] = r->object_type;
		dst[1] = r->event_and_id;
		dst[2] = (uint8_t)(r->x & 0xFFU);
		dst[3] = (uint8_t)(r->x >> 8);
		dst[4] = (uint8_t)(r->y & 0xFFU);
		dst[5] = (uint8_t)(r->y >> 8);
		dst[6] = r->z;
		dst[7] = r->major_axis;
		dst[8] = r->minor_axis;
		dst[9] = (uint8_t)r->orientation;
	}

	*out_len = len;
	*more = 0U;
	return out;
}

static uint8_t *hid_build_button_report(uint8_t *base, const TouchReportFrame *report,
                                        const ScanFrame *scan, uint16_t *out_len)
{
	uint8_t *out = base + 107;
	out[0] = 14U;
	out[1] = 0U;
	out[2] = HID_REPORT_ID_BUTTON;
	out[3] = (uint8_t)(scan->timestamp_ms & 0xFFU);
	out[4] = (uint8_t)((scan->timestamp_ms >> 8) & 0xFFU);
	out[5] = (uint8_t)(report->button_mask & 0xFFU);
	*out_len = 14U;
	return out;
}

static uint8_t *hid_build_sensor_f_report(uint8_t *scratch, const ScanFrame *scan, uint16_t *out_len)
{
	uint8_t *out = scratch + 10;
	uint32_t i;
	for (i = 0U; i < 154U; i++)
		out[i] = 0U;

	out[0] = 154U;
	out[1] = 0U;
	out[2] = HID_REPORT_ID_SENSOR_F;
	out[3] = 0U;

	for (i = 0U; i < 25U; i++) {
		uint16_t entry = s_sensor_node_list[i];
		uint32_t idx = entry & 0x7FFU;
		uint32_t type = entry & 0xC000U;
		int16_t raw = 0, base = 0, diff = 0;

		if (idx == 0x7FFU)
			break;

		if (type == 0x0000U) {
			if (idx >= PANEL_NODE_COUNT)
				continue;
			raw  = scan->mut_raw[idx];
			diff = scan->mut_diff[idx];
			base = (int16_t)(raw - diff);
		} else if (type == 0x8000U) {
			if (idx >= 28U)
				continue;
			if (idx < 10U) {
				raw  = scan->self_rx_raw[idx];
				diff = scan->self_rx_diff[idx];
			} else {
				raw  = scan->self_tx_raw[idx - 10U];
				diff = scan->self_tx_diff[idx - 10U];
			}
			base = (int16_t)(raw - diff);
		} else if (type == 0xC000U) {
			if (idx >= scan->aux_count)
				continue;
			raw  = scan->aux_raw[idx];
			base = scan->aux_base[idx];
			diff = scan->aux_diff[idx];
		} else {
			continue;
		}

		out[4U + 2U * i]       = (uint8_t)(raw & 0xFF);
		out[5U + 2U * i]       = (uint8_t)((uint16_t)raw >> 8);
		out[54U + 2U * i]      = (uint8_t)(base & 0xFF);
		out[55U + 2U * i]      = (uint8_t)((uint16_t)base >> 8);
		out[104U + 2U * i]     = (uint8_t)(diff & 0xFF);
		out[105U + 2U * i]     = (uint8_t)((uint16_t)diff >> 8);
	}

	*out_len = 154U;
	return out;
}

static void hid_pack_7x7_patch(uint8_t *out, const TouchReportFrame *report,
                               const ScanFrame *scan, int finger_idx)
{
	uint32_t off_x, off_y, off_data;
	if (finger_idx == 0) {
		off_x = 4U; off_y = 5U; off_data = 6U;
	} else if (finger_idx == 1) {
		off_x = 104U; off_y = 105U; off_data = 106U;
	} else {
		return;
	}

	const TouchRecord *r = &report->touches[finger_idx];
	uint32_t cx = (PANEL_TX_COUNT * (uint32_t)r->x) / PANEL_RES_X;
	uint32_t cy = (PANEL_RX_COUNT * (uint32_t)r->y) / PANEL_RES_Y;
	uint32_t x0 = (cx < 3U) ? 0U : (cx < 15U ? cx - 3U : 11U);
	uint32_t y0 = (cy < 3U) ? 0U : (cy < 7U  ? cy - 3U : 3U);

	out[off_x] = (uint8_t)x0;
	out[off_y] = (uint8_t)y0;

	uint32_t row, col;
	for (row = 0U; row < 7U; row++) {
		for (col = 0U; col < 7U; col++) {
			int16_t val = scan->mut_diff[10U * (x0 + row) + (y0 + col)];
			uint32_t pos = off_data + 14U * row + 2U * col;
			out[pos]     = (uint8_t)(val & 0xFF);
			out[pos + 1] = (uint8_t)((uint16_t)val >> 8);
		}
	}
}

static uint8_t *hid_build_sensor_e_report(uint8_t *scratch, const TouchReportFrame *report,
                                          const ScanFrame *scan, uint16_t *out_len)
{
	uint8_t *out = scratch + 10;
	out[0] = 204U;
	out[1] = 0U;
	out[2] = HID_REPORT_ID_SENSOR_E;
	out[3] = 0U;
	if (report->touch_count != 0U) {
		hid_pack_7x7_patch(out, report, scan, 0);
		if (report->touch_count > 1U)
			hid_pack_7x7_patch(out, report, scan, 1);
	}
	*out_len = 204U;
	return out;
}

static uint8_t *hid_build_sensor_debug(uint8_t *scratch, const TouchReportFrame *report,
                                       const ScanFrame *scan, uint16_t *out_len)
{
	if (s_sensor_report_mode == 1U)
		return hid_build_sensor_f_report(scratch, scan, out_len);
	if (s_sensor_report_mode == 2U)
		return hid_build_sensor_e_report(scratch, report, scan, out_len);
	return NULL;
}

static uint32_t hid_set_sensor_mode(uint32_t mode, const uint8_t *cfg, uint32_t len)
{
	s_sensor_report_mode = (uint8_t)mode;
	if (mode == 1U) {
		uint32_t i;
		for (i = 0U; i < 25U; i++)
			s_sensor_node_list[i] = 0x7FFU;
		if (len > 50U)
			len = 50U;
		for (i = 0U; i < len; i += 2U)
			s_sensor_node_list[i >> 1] = (uint16_t)(cfg[i] | ((uint16_t)cfg[i + 1U] << 8));
	}
	return mode;
}

/* =========================================================================
 * SCB0 TX/RX Ring Queue & Live Timestamp ISR (0xC61C..0xCA3C)
 * ========================================================================= */
static void tx_queue_reset(void)
{
	int i;
	s_tx_state      = 0U;
	s_tx_imm_len    = 0U;
	s_tx_imm_buf    = NULL;
	s_tx_q_head     = 0U;
	s_tx_q_count    = 0U;
	s_tx_q_prio_cnt = 0U;
	for (i = 0; i < 4; i++) {
		s_tx_q_buf[i] = NULL;
		s_tx_q_len[i] = 0U;
	}
	s_sony_resp_buf = NULL;
	s_sony_resp_len = 0U;
	s_sony_rpt_buf  = NULL;
	s_sony_rpt_len  = 0U;
}

static void tx_queue_pop(void)
{
	if (s_tx_q_prio[s_tx_q_head] == 1U)
		s_tx_q_prio_cnt--;
	s_tx_q_len[s_tx_q_head] = 0U;
	s_tx_q_count--;
	if (++s_tx_q_head >= 4U)
		s_tx_q_head = 0U;
}

static int tx_queue_is_empty(void)
{
	uint32_t key = irq_save();
	int empty = (s_tx_q_count == 0U);
	irq_restore(key);
	return empty;
}

static int tx_queue_prio_is_empty(void)
{
	uint32_t key = irq_save();
	int empty = (s_tx_q_prio_cnt == 0U);
	irq_restore(key);
	return empty;
}

static void tx_finish(int flush_all)
{
	uint32_t key = irq_save();

	if ((s_tx_state & 4U) != 0U) {
		s_tx_state &= ~4U;
		uint32_t len = sony_is_short_report_mode() ? 24U : 32U;
		scb0_write_tx(s_sony_pkt_buf, len);
		int_pin_deassert();
	}

	if ((s_tx_state & 2U) != 0U) {
		int_pin_deassert();
		if (hid_mode_get() == 1)
			scb0_write_tx(g_hid_wakeup_pkt, 2U);
		s_tx_state &= ~2U;
		if ((s_tx_state & 1U) != 0U) {
			s_tx_state &= ~1U;
			if (flush_all == 1) {
				s_tx_q_head  = 0U;
				s_tx_q_count = 0U;
				s_tx_q_prio_cnt = 0U;
			} else {
				tx_queue_pop();
			}
		}
	}

	irq_restore(key);
}

static void tx_pump(void)
{
	if ((s_tx_state & 4U) != 0U)
		s_sony_rpt_buf = NULL;

	if (s_sony_resp_buf != NULL) {
		s_tx_state |= 4U;
		scb0_write_tx(s_sony_resp_buf, s_sony_resp_len);
		int_pin_assert();
		s_sony_resp_buf = NULL;
	} else if (s_sony_rpt_buf != NULL && s_sony_rpt_len <= 32U) {
		uint32_t i;
		for (i = 0U; i < s_sony_rpt_len; i++)
			s_sony_pkt_buf[i] = s_sony_rpt_buf[i];
		scb0_write_tx(s_sony_rpt_buf, s_sony_rpt_len);
		int_pin_deassert();
		s_sony_rpt_buf = NULL;
	}

	if ((s_tx_state & 2U) == 0U) {
		const uint8_t *buf;
		uint16_t len;
		if (s_tx_imm_buf != NULL) {
			buf = s_tx_imm_buf;
			len = s_tx_imm_len;
			s_tx_imm_buf = NULL;
			s_tx_imm_len = 0U;
		} else {
			if (tx_queue_is_empty())
				return;
			buf = s_tx_q_buf[s_tx_q_head];
			len = s_tx_q_len[s_tx_q_head];
			s_tx_state |= 1U;
		}
		scb0_write_tx(buf, len);
		s_tx_state |= 2U;
		int_pin_assert();
	}
}

static void tx_enqueue(const uint8_t *buf, uint16_t len, int channel, int prio)
{
	if (hid_mode_get() != 0) {
		uint32_t key = irq_save();
		if (channel == 1) {
			s_tx_imm_buf = buf;
			s_tx_imm_len = len;
		} else if (channel == 0 && s_tx_q_count < 4U) {
			uint32_t tail = (uint32_t)s_tx_q_head + (uint32_t)s_tx_q_count;
			if (tail >= 4U)
				tail -= 4U;
			s_tx_q_buf[tail]  = buf;
			s_tx_q_len[tail]  = len;
			s_tx_q_prio[tail] = (uint8_t)prio;
			s_tx_q_count++;
			if (prio == 1)
				s_tx_q_prio_cnt++;
		}
		tx_pump();
		irq_restore(key);
	} else {
		if (s_bus_busy != 0U) {
			if (channel != 3)
				return;
			uint32_t start = timer_get_ms();
			while (s_bus_busy != 0U) {
				hal_delay_us(500U);
				if (timer_get_ms() - start > 50U)
					return;
			}
		}
		uint32_t key = irq_save();
		if (channel == 3) {
			s_sony_resp_buf = buf;
			s_sony_resp_len = len;
		} else if (channel == 2) {
			s_sony_rpt_buf = buf;
			s_sony_rpt_len = len;
		}
		tx_pump();
		irq_restore(key);
	}
}

static void scb_bus_event_cb(uint32_t events)
{
	if ((events & 1U) != 0U) {
		s_bus_busy = 1U;
		/* Update live 12-bit timestamp + checksum in Sony 32-byte packet on host read */
		if (hid_mode_get() == 0 && sony_is_short_report_mode() == 0 && (s_tx_state & 4U) == 0U) {
			uint8_t base_sum = (uint8_t)((uint8_t)(~s_sony_pkt_buf[30]) - s_sony_pkt_buf[28] - s_sony_pkt_buf[29]);
			uint16_t live_ts = (uint16_t)(16U * (uint32_t)(timer_get_us() / 100ULL));
			uint8_t b28 = (uint8_t)((s_sony_pkt_buf[28] & 0x0FU) | (live_ts & 0xF0U));
			uint8_t b29 = (uint8_t)(live_ts >> 8);
			uint8_t csum = (uint8_t)(~(b29 + b28 + base_sum));
			s_sony_pkt_buf[28] = b28;
			s_sony_pkt_buf[29] = b29;
			s_sony_pkt_buf[30] = csum;
			SCB0_EZ_TX_DATA(28) = b28;
			SCB0_EZ_TX_DATA(29) = b29;
			SCB0_EZ_TX_DATA(30) = csum;
		}
	}

	if ((events & 4U) != 0U) {
		s_bus_busy = 0U;
		tx_finish(0);
		if (s_tx_done_cb != NULL)
			s_tx_done_cb();
	}

	if ((events & 2U) != 0U) {
		s_bus_busy = 0U;
		if (s_rx_done_cb != NULL)
			s_rx_done_cb(events);
	}

	tx_pump();
}

static void transport_start(void)
{
	tx_queue_reset();
	int_pin_enable();
	scb0_enable();
}

static void transport_stop(void)
{
	tx_finish(1);
	int_pin_disable();
	scb0_disable();
}

static void transport_clear_sony_touch(void)
{
	uint32_t i;
	uint32_t stride = sony_is_short_report_mode() ? 5U : 6U;
	sony_clear_all_slots();
	for (i = 0U; i < 4U; i++)
		s_sony_pkt_buf[i * stride + 3U] |= 0x80U;
}

static int transport_init(const ScbConfig *scb_cfg, const IntPinConfig *int_cfg,
                          void (*rx_cb)(uint32_t), void (*tx_cb)(void))
{
	(void)scb0_configure(scb_cfg);
	if (scb_cfg->mode == 1U) {
		/* SPI slave pins */
		gpio_config_pin(0, 1, 15, 1);
		gpio_config_pin(1, 2, 15, 6);
		gpio_config_pin(0, 0, 15, 1);
		gpio_config_pin(1, 1, 15, 1);
	} else {
		/* I2C slave pins (SDA/SCL on P0.0 / P0.1) */
		gpio_config_pin(0, 1, 14, 4);
		gpio_config_pin(0, 0, 14, 4);
		gpio_set_slew_mode(0, 1);
	}
	scb0_set_callback(scb_bus_event_cb);
	s_rx_done_cb = rx_cb;
	s_tx_done_cb = tx_cb;
	int_pin_init(int_cfg);
	return 0;
}

/* =========================================================================
 * HID-over-I2C Packet Parser & PIP Framing (0xB9F0..0xBE76)
 * ========================================================================= */
static uint16_t hid_max_output_len(void)
{
	return (uint16_t)(g_hid_desc_pkt[16] | ((uint16_t)g_hid_desc_pkt[17] << 8));
}

static int hid_parse_rx_frame(uint8_t *buf, uint32_t len, uint32_t *out_reg, PipCmdPacket *out_cmd)
{
	if (len < 2U)
		return 1;

	uint16_t reg = (uint16_t)(buf[0] | ((uint16_t)buf[1] << 8));
	*out_reg = reg;

	if (reg == HID_REG_DESC || reg == HID_REG_REPORT_DESC)
		return 0;

	if (reg == HID_REG_COMMAND) {
		out_cmd->opcode      = buf[3];
		out_cmd->payload     = buf + 2;
		s_hid_power_param    = buf[2];
		out_cmd->payload_len = 1U;
		return 0;
	}

	if (reg != HID_REG_OUTPUT)
		return 4;

	if (len < 7U)
		return 1;

	uint16_t pkt_len = (uint16_t)(buf[2] | ((uint16_t)buf[3] << 8));
	if ((len - 2U) < pkt_len || hid_max_output_len() < len)
		return 1;

	if (buf[4] != HID_REPORT_ID_PIP_CMD)
		return 5;

	out_cmd->opcode      = buf[6];
	out_cmd->payload     = buf + 7;
	out_cmd->payload_len = (uint16_t)(len - 7U);
	return 0;
}

static uint8_t *hid_wrap_pip_resp(uint8_t *scratch, const uint8_t *resp_payload,
                                  uint16_t resp_len, uint16_t *out_total_len)
{
	uint8_t *hdr = scratch + 468;
	uint16_t total = (uint16_t)(resp_len + 4U);
	hdr[0] = (uint8_t)(total & 0xFFU);
	hdr[1] = (uint8_t)(total >> 8);
	hdr[2] = HID_REPORT_ID_PIP_RESP;
	hdr[3] = 0U;

	if (resp_len == 1U && (resp_payload[0] == 8U || resp_payload[0] == 136U)) {
		hdr[2] = 0xF0U;
		hdr[3] = (uint8_t)(s_hid_power_param & 3U);
	}

	*out_total_len = total;
	return hdr;
}

static void hid_tx_done_cb(void)
{
	if (s_wakeup_pending != 0U) {
		s_comm_flags |= 8U;
		s_wakeup_pending = 0U;
	}
}

static void hid_rx_done_cb(uint32_t rx_hint)
{
	uint32_t reg = 0U;
	s_comm_flags &= ~2U;
	s_parsed_cmd.opcode = 0U;
	s_parsed_cmd.payload = NULL;
	s_parsed_cmd.payload_len = 0U;

	if (rx_hint > 8U) {
		s_comm_flags |= 1U;
		s_last_rx_len = (uint16_t)rx_hint;
		return;
	}

	uint32_t n = scb0_read_rx(s_short_rx_buf, 8U);
	if (hid_parse_rx_frame(s_short_rx_buf, n, &reg, &s_parsed_cmd) != 0)
		return;

	switch (reg) {
	case HID_REG_DESC:
		tx_enqueue(g_hid_desc_pkt, 32U, hid_mode_get() == 0 ? 3 : 1, 0);
		break;

	case HID_REG_REPORT_DESC:
		hid_mode_set(1U);
		tx_enqueue(g_hid_report_desc_pkt, 230U, 1, 0);
		break;

	case HID_REG_OUTPUT:
		s_comm_flags |= 3U;
		s_last_rx_len = (uint16_t)rx_hint;
		if (s_parsed_cmd.opcode == PIP_CMD_SUSPEND_SCANNING)
			transport_clear_sony_touch();
		break;

	case HID_REG_COMMAND:
		switch (s_parsed_cmd.opcode) {
		case HID_CMD_RESET:
			hal_system_reset();
			return;
		case HID_CMD_SET_POWER:
			if (s_parsed_cmd.payload != NULL && s_parsed_cmd.payload[0] == 1U) {
				while (!tx_queue_is_empty())
					tx_finish(1);
				s_comm_flags |= 4U;
			} else {
				s_comm_flags &= ~4U;
			}
			s_comm_flags |= 3U;
			break;
		case 0U:
		case 3U:
		case 5U:
		case 7U:
		case 9U:
			s_comm_flags |= 3U;
			break;
		default:
			return;
		}
		s_last_rx_len = (uint16_t)rx_hint;
		break;

	default:
		break;
	}
}

/* =========================================================================
 * CommInterface Vtable Methods (0xBA08..0xBBEE)
 * ========================================================================= */
static int comm_impl_start(void)
{
	s_last_rx_len = 0U;
	s_comm_flags  = 0U;
	transport_start();
	if (s_boot_sent_init != 0U) {
		s_boot_sent_init = 0U;
		tx_enqueue(g_hid_wakeup_pkt, 2U, 0, 0);
		hid_mode_set(0U);
		tx_enqueue(g_sony_idle_pkt, 32U, 2, 0);
	}
	return 1;
}

static int comm_impl_stop(void)
{
	transport_stop();
	return 1;
}

static PipCmdPacket *comm_impl_poll_cmd(void *scratch)
{
	PipCmdPacket *ret = NULL;
	uint32_t key = irq_save();

	if ((s_comm_flags & 1U) != 0U) {
		s_comm_flags &= ~1U;
		if ((s_comm_flags & 2U) != 0U) {
			s_comm_flags &= ~2U;
			ret = &s_parsed_cmd;
		} else {
			uint8_t *rx_buf = (uint8_t *)scratch + 214;
			uint32_t n = scb0_read_rx(rx_buf, 254U);
			uint32_t reg = 0U;
			if (hid_parse_rx_frame(rx_buf, n, &reg, &s_parsed_cmd) == 0 && reg == HID_REG_OUTPUT)
				ret = &s_parsed_cmd;
		}
	}

	irq_restore(key);
	return ret;
}

static uint8_t *comm_impl_get_resp_buf(void *scratch)
{
	return (uint8_t *)scratch + 472;
}

static int comm_impl_send_pip_resp(void *scratch, PipRespPacket *resp)
{
	uint16_t total = 0U;
	uint8_t *pkt = hid_wrap_pip_resp((uint8_t *)scratch, resp->buf, resp->len, &total);
	if (pkt != NULL) {
		int ch = hid_mode_get() != 0 ? 0 : 3;
		tx_enqueue(pkt, total, ch, 1);
	}
	return 1;
}

static int comm_impl_send_report(void *scratch, TouchReportFrame *report, ScanFrame *scan)
{
	uint16_t len = 0U;
	uint8_t more = 1U;

	if ((s_comm_flags & 4U) != 0U)
		return 0;

	if ((report->report_flags & 0x19U) != 0U) {
		while (more != 0U) {
			uint8_t *pkt;
			int ch;
			if (hid_mode_get() != 0) {
				pkt = hid_build_touch_report(s_hid_pkt_scratch, report, scan, &len, &more);
				ch = 0;
			} else {
				pkt = sony_build_report(s_hid_pkt_scratch, report, scan, &len, &more);
				ch = 2;
			}
			tx_enqueue(pkt, len, ch, 0);
		}
	}

	if ((report->report_flags & 2U) != 0U) {
		uint8_t *bpkt = hid_build_button_report(s_hid_pkt_scratch, report, scan, &len);
		if (bpkt != NULL)
			tx_enqueue(bpkt, len, 0, 0);
	}

	uint8_t *dpkt = hid_build_sensor_debug((uint8_t *)scratch, report, scan, &len);
	if (dpkt != NULL)
		tx_enqueue(dpkt, len, 0, 0);

	return 1;
}

static int comm_impl_is_idle(void)
{
	return tx_queue_prio_is_empty();
}

static int comm_impl_is_tx_empty(void)
{
	return tx_queue_is_empty();
}

static int comm_impl_is_host_awake(void)
{
	return (s_comm_flags & 8U) != 0U;
}

static int comm_impl_enter_sleep(void)
{
	transport_clear_sony_touch();
	return 0;
}

static int comm_impl_exit_sleep(void)
{
	uint32_t key = irq_save();
	s_comm_flags &= ~4U;
	irq_restore(key);
	return 0;
}

/* =========================================================================
 * Public Comm Interface Dispatchers (0xB8E8..0xB9EC)
 * ========================================================================= */
int comm_register(int idx, int type, const ScbConfig *scb_cfg, const IntPinConfig *int_cfg)
{
	(void)idx;
	if (type != 0)
		return 0;

	s_comm_if.send_report      = comm_impl_send_report;
	s_comm_if.set_sensor_mode  = hid_set_sensor_mode;
	s_comm_if.send_pip_resp    = comm_impl_send_pip_resp;
	s_comm_if.poll_cmd         = comm_impl_poll_cmd;
	s_comm_if.get_resp_buf     = comm_impl_get_resp_buf;
	s_comm_if.is_idle          = comm_impl_is_idle;
	s_comm_if.is_tx_queue_empty= comm_impl_is_tx_empty;
	s_comm_if.start            = comm_impl_start;
	s_comm_if.stop             = comm_impl_stop;
	s_comm_if.is_host_awake    = comm_impl_is_host_awake;
	s_comm_if.enter_sleep      = comm_impl_enter_sleep;
	s_comm_if.exit_sleep       = comm_impl_exit_sleep;

	return transport_init(scb_cfg, int_cfg, hid_rx_done_cb, hid_tx_done_cb);
}

int           comm_start(int idx)          { (void)idx; return s_comm_if.start(); }
PipCmdPacket *comm_poll_cmd(int idx, void *s) { (void)idx; return s_comm_if.poll_cmd(s); }
uint8_t      *comm_get_resp_buf(int idx, void *s) { (void)idx; return s_comm_if.get_resp_buf(s); }
int           comm_send_pip_resp(int idx, void *s, PipRespPacket *r) { (void)idx; return s_comm_if.send_pip_resp(s, r); }
int           comm_send_report(int idx, void *s, TouchReportFrame *r, ScanFrame *sc) { (void)idx; return s_comm_if.send_report(s, r, sc); }
uint32_t      comm_set_sensor_mode(int idx, uint32_t m, const uint8_t *c, uint32_t l) { (void)idx; return s_comm_if.set_sensor_mode(m, c, l); }
int           comm_is_idle(void)           { return s_comm_if.is_idle(); }
int           comm_is_tx_queue_empty(int idx) { (void)idx; return s_comm_if.is_tx_queue_empty(); }
int           comm_is_host_awake(int idx)  { (void)idx; return s_comm_if.is_host_awake(); }
int           comm_enter_sleep(void)       { return s_comm_if.enter_sleep(); }
int           comm_exit_sleep(void)        { return s_comm_if.exit_sleep(); }
