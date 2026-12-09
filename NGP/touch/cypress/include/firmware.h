#ifndef NGP_TOUCH_CYPRESS_FIRMWARE_H
#define NGP_TOUCH_CYPRESS_FIRMWARE_H

#include <stddef.h>
#include <stdint.h>

#include "pip_protocol.h"
#include "psoc4_regs.h"

/* =========================================================================
 * Common Firmware Types
 * ========================================================================= */

typedef struct AppCapDescriptor {
	const uint16_t *silicon_ids;
	const uint32_t *cap_flags;
	const uint8_t  *allowed_modes;
	uint8_t         silicon_id_count;
	uint8_t         allowed_mode_count;
} AppCapDescriptor;

typedef struct SiliconDieInfo {
	uint16_t silicon_id;
	uint16_t family_id;
	uint8_t  revision;
	uint8_t  lot_id[3];
	uint8_t  wafer_id;
	uint8_t  die_x;
	uint8_t  die_y;
	uint8_t  die_sort;
	uint8_t  die_minor;
} SiliconDieInfo;

typedef struct GpioPinDesc {
	volatile uint32_t *reg;
	uint32_t           mask;
} GpioPinDesc;

typedef struct ScbConfig {
	uint8_t  mode;       /* 0 = I2C slave, 1 = SPI slave */
	uint8_t  pad[3];
	uint32_t addr_or_cfg;
} ScbConfig;

typedef struct IntPinConfig {
	uint8_t drive_mode;
	uint8_t active_level;
	uint8_t port;
	uint8_t pin;
} IntPinConfig;

typedef struct PipCmdPacket {
	uint8_t  opcode;
	uint8_t  pad[3];
	uint8_t *payload;
	uint16_t payload_len;
	uint16_t pad2;
} PipCmdPacket;

typedef struct PipRespPacket {
	uint8_t *buf;
	uint16_t len;
	uint16_t pad;
} PipRespPacket;

typedef struct TouchRecord {
	uint8_t  reserved0;
	uint8_t  reserved1;
	uint16_t x;
	uint16_t y;
	uint8_t  z;
	uint8_t  major_axis;
	uint8_t  minor_axis;
	int8_t   orientation;
	uint8_t  reserved10;
	uint8_t  event_and_id; /* bits 6:5 = event (1=touchdown, 2=move, 3=liftoff), bits 4:0 = track_id */
	uint8_t  object_type;
	uint8_t  reserved13;
	uint8_t  reserved14;
	uint8_t  flags;
} TouchRecord;

typedef struct TouchReportFrame {
	uint16_t    report_flags;
	uint8_t     touch_count;
	uint8_t     large_object;
	TouchRecord touches[10];
	uint16_t    button_mask;
	uint16_t    button_signal[4];
	uint8_t     touch_mode;
	uint8_t     pad[3];
} TouchReportFrame;

/* Shared scan output frame (original 0x200005B0) */
typedef struct ScanFrame {
	uint32_t timestamp_ms;     /* +0x00 (0x200005B0) */
	uint32_t timestamp_100us;  /* +0x04 (0x200005B4) */
	int32_t  pos_diff_sum;     /* +0x08 (0x200005B8) */
	uint8_t  rx_count;         /* +0x0C (0x200005BC) */
	uint8_t  tx_count;         /* +0x0D (0x200005BD) */
	uint8_t  aux_count;        /* +0x0E (0x200005BE) */
	uint8_t  noise_level;      /* +0x0F (0x200005BF) */
	int16_t *mut_diff;         /* +0x10 (0x200005C0) */
	int16_t *self_rx_diff;     /* +0x14 (0x200005C4) */
	int16_t *self_tx_diff;     /* +0x18 (0x200005C8) */
	int16_t *btn_mut_diff;     /* +0x1C (0x200005CC) */
	int16_t *btn_self_diff;    /* +0x20 (0x200005D0) */
	int16_t *aux_diff;         /* +0x24 (0x200005D4) */
	int16_t *mut_raw;          /* +0x28 (0x200005D8) */
	int16_t *self_rx_raw;      /* +0x2C (0x200005DC) */
	int16_t *self_tx_raw;      /* +0x30 (0x200005E0) */
	int16_t *btn_mut_raw;      /* +0x34 (0x200005E4) */
	int16_t *btn_self_raw;     /* +0x38 (0x200005E8) */
	int16_t *aux_raw;          /* +0x3C (0x200005EC) */
	int16_t *aux_base;         /* +0x40 (0x200005F0) */
	uint16_t scan_mode;        /* +0x44 (0x200005F4) */
	uint16_t scan_mask;        /* +0x46 (0x200005F6) */
	uint8_t  noise_metric;     /* +0x48 (0x200005F8) */
	uint8_t  noise_state;      /* +0x49 (0x200005F9) */
	uint8_t  freq_index;       /* +0x4A (0x200005FA) */
	uint8_t  self_cap_active;  /* +0x4B (0x200005FB) */
} ScanFrame;

/* Comm driver vtable (original 0x20001F44, 12 slots) */
typedef struct CommInterface {
	int      (*send_report)(void *scratch, TouchReportFrame *report, ScanFrame *scan);
	uint32_t (*set_sensor_mode)(uint32_t mode, const uint8_t *cfg, uint32_t len);
	int      (*send_pip_resp)(void *scratch, PipRespPacket *resp);
	PipCmdPacket *(*poll_cmd)(void *scratch);
	uint8_t *(*get_resp_buf)(void *scratch);
	int      (*is_idle)(void);
	int      (*is_tx_queue_empty)(void);
	int      (*start)(void);
	int      (*stop)(void);
	int      (*is_host_awake)(void);
	int      (*enter_sleep)(void);
	int      (*exit_sleep)(void);
} CommInterface;

/* =========================================================================
 * Flash Config, Metadata & Constant Tables (config_data.c)
 * ========================================================================= */
extern const uint8_t          g_tt_config[1280];
extern const uint8_t          g_tt_user_row[128];
extern const uint8_t          g_tt_metadata[128];

extern const AppCapDescriptor g_app_cap_desc;
extern const uint16_t         g_recip_lut_4096[26];
extern const int8_t           g_scan_mode_map[8][6];
extern const uint8_t          g_csd_gain_lut[8];
extern const uint32_t         g_csd_seq_microcode[57];
extern const uint32_t         g_csd_seq_alt[32];
extern const uint8_t          g_csd_idac_map[8];
extern const uint8_t          g_scan_btn_idx[12];
extern const uint16_t         g_pip_param_desc[35];
extern const uint8_t          g_pip_security_key[8];
extern const uint8_t          g_hid_wakeup_pkt[2];
extern const uint8_t          g_sony_idle_pkt[32];
extern const GpioPinDesc      g_gpio_pin_table[2];

extern uint8_t                g_hid_report_desc_pkt[230];
extern uint8_t                g_hid_desc_pkt[32];

/* Config field helpers (offsets inside g_tt_config at 0xF100) */
static inline uint8_t  cfg_u8(uint32_t off)  { return g_tt_config[off]; }
static inline uint16_t cfg_u16(uint32_t off) { return (uint16_t)(g_tt_config[off] | ((uint16_t)g_tt_config[off + 1U] << 8)); }
static inline int16_t  cfg_i16(uint32_t off) { return (int16_t)cfg_u16(off); }
static inline uint32_t cfg_u32(uint32_t off) {
	return (uint32_t)g_tt_config[off] |
	       ((uint32_t)g_tt_config[off + 1U] << 8) |
	       ((uint32_t)g_tt_config[off + 2U] << 16) |
	       ((uint32_t)g_tt_config[off + 3U] << 24);
}

/* =========================================================================
 * Shared Boot/Parameter SRAM Block (0x20000080..0x200000CB)
 * ========================================================================= */
typedef struct BootParamBlock {
	uint32_t bootloader_magic; /* 0x20000080 */
	uint32_t reserved0;        /* 0x20000084 */
	uint8_t  param_bytes[68];  /* 0x20000088..0x200000CB (param table offsets 0x00..0x43) */
} BootParamBlock;

extern BootParamBlock g_boot_params;

static inline uint16_t param_get_u16(uint32_t off)
{
	return (uint16_t)(g_boot_params.param_bytes[off] |
	                  ((uint16_t)g_boot_params.param_bytes[off + 1U] << 8));
}

static inline void param_set_u16(uint32_t off, uint16_t val)
{
	g_boot_params.param_bytes[off]      = (uint8_t)(val & 0xFFU);
	g_boot_params.param_bytes[off + 1U] = (uint8_t)(val >> 8);
}

#define g_param_self_cap_en    (g_boot_params.param_bytes[0x00]) /* 0x20000088 */
#define g_param_finger_en      (g_boot_params.param_bytes[0x01]) /* 0x20000089 */
#define g_param_feature_mask   (g_boot_params.param_bytes[0x02]) /* 0x2000008A */
#define g_param_single_tx_mode (g_boot_params.param_bytes[0x04]) /* 0x2000008C */
#define g_param_open_idac      (g_boot_params.param_bytes[0x08]) /* 0x20000090 */
#define g_param_open_gain      (g_boot_params.param_bytes[0x09]) /* 0x20000091 */
#define g_param_quiet_comm     (g_boot_params.param_bytes[0x40]) /* 0x200000C8 */
#define g_param_geom_flags     (g_boot_params.param_bytes[0x3C]) /* 0x200000C4 */

/* =========================================================================
 * Assembly Primitives (startup.S)
 * ========================================================================= */
uint32_t irq_save(void);
void     irq_restore(uint32_t primask);
uint16_t rom_crc16(const void *data, uint32_t len, uint16_t init);
int      rom_flash_write_row(void *dst, const void *src, uint32_t len, int fill_mode);

/* =========================================================================
 * PSoC 4 HAL (psoc4_hal.c)
 * ========================================================================= */
void     hal_relocate_vectors(void) __attribute__((noreturn));
void     hal_sys_init(void);
void     hal_set_imo_mhz(uint32_t mhz);
uint32_t hal_calibrate_ilo(void);
void     hal_nvic_set_vector(int irq, void (*handler)(void));
void     hal_nvic_enable(int irq);
void     hal_nvic_disable(int irq);
void     hal_nvic_set_priority(uint32_t irq, uint32_t prio);
void     hal_nvic_clear_pending(int irq);
void     hal_enter_sleep(int mode);
void     hal_enter_deep_sleep(void);
void     hal_wait_for_cond(int sleep_mode, int (*cond)(void *), void *arg);
void     hal_wait_sleep_cond(int (*cond)(void *), void *arg);
void     hal_wait_deepsleep_cond(int (*cond)(void *), void *arg);
void     hal_system_reset(void);
void     hal_fatal_halt(void) __attribute__((noreturn));
int      hal_get_reset_cause(void);
void     hal_wdt_set_period(uint32_t ms);
void     hal_wdt_enable(void);
void     hal_wdt_clear(void);
void     hal_wdt_disable_for_sleep(void);
void     hal_wdt_restore_after_sleep(void);
void     hal_wdt_schedule_match(uint32_t us, void (*cb)(void));
void     hal_clk_pump_enable(int enable);
void     hal_delay_cycles(uint32_t cycles);
void     hal_delay_ms(uint32_t ms);
void     hal_delay_us(uint32_t us);

void     timer_init(void);
void     timer_poll_ilo_recal(void);
int      timer_alloc(void (*cb)(int));
void     timer_arm(int handle, uint32_t us);
uint64_t timer_get_us(void);
uint32_t timer_get_ms(void);

void     gpio_set_pin_table(int idx, int value);
void     gpio_config_pin(int port, int pin, int hsiom, int drive_mode);
void     gpio_set_drive_mode(int port, int pin, int drive_mode);
void     gpio_set_slew_mode(int port, int fast);
void     gpio_write_pin(int port, int pin, int value);
int      gpio_read_pin(int port, int pin);

uint32_t srom_sysreq(uint32_t opcode, uint32_t *arg_word);
int      srom_get_silicon_id(SiliconDieInfo *out);
int      flash_write_bytes(void *dst, const void *src, uint32_t len);
int      flash_fill_bytes(void *dst, uint32_t value, uint32_t len);

int      scb0_init(void);
int      scb0_configure(const ScbConfig *cfg);
void     scb0_enable(void);
void     scb0_disable(void);
void     scb0_set_callback(void (*cb)(uint32_t events));
void     scb0_write_tx(const uint8_t *buf, uint32_t len);
uint32_t scb0_read_rx(uint8_t *buf, uint32_t max_len);

/* =========================================================================
 * Communications & Report Formatting (i2c_comm.c)
 * ========================================================================= */
int           comm_register(int idx, int type, const ScbConfig *scb_cfg, const IntPinConfig *int_cfg);
int           comm_start(int idx);
PipCmdPacket *comm_poll_cmd(int idx, void *scratch);
uint8_t      *comm_get_resp_buf(int idx, void *scratch);
int           comm_send_pip_resp(int idx, void *scratch, PipRespPacket *resp);
int           comm_send_report(int idx, void *scratch, TouchReportFrame *report, ScanFrame *scan);
uint32_t      comm_set_sensor_mode(int idx, uint32_t mode, const uint8_t *cfg, uint32_t len);
int           comm_is_idle(void);
int           comm_is_tx_queue_empty(int idx);
int           comm_is_host_awake(int idx);
int           comm_enter_sleep(void);
int           comm_exit_sleep(void);
void          comm_toggle_debug_pin(void);
void          comm_set_debug_pin_mode(uint8_t mode);
int           sony_is_short_report_mode(void);
int           sony_set_report_mode(uint32_t mode);

/* =========================================================================
 * Application Main & PIP Command Processor (pip_cmd.c)
 * ========================================================================= */
void     app_entry(void) __attribute__((noreturn));
void     app_main(const AppCapDescriptor *desc) __attribute__((noreturn));
void     app_event_hook(uint16_t mask);
void     app_set_event_mask(uint16_t mask);
void     app_set_event_cb(void (*cb)(void));
uint8_t  app_read_user_id_byte(int offset);
uint8_t  app_get_panel_type(void);
void    *app_get_inactive_scratch(void);
void    *app_get_active_scratch(void);

/* =========================================================================
 * Capacitive Sensing Hardware & Scan Controller (csd_hw.c)
 * ========================================================================= */
extern ScanFrame g_scan_frame;
extern int16_t   g_mut_raw_buf[322];
extern int16_t   g_mut_diff_buf[322];
extern int16_t   g_self_rx_raw_buf[10];
extern int16_t   g_self_tx_raw_buf[18];
extern int16_t   g_self_rx_diff_buf[10];
extern int16_t   g_self_tx_diff_buf[18];
extern int16_t   g_aux_raw_buf[24];
extern int16_t   g_aux_diff_buf[24];
extern int16_t   g_aux_base_buf[24];
extern int16_t   g_btn_mut_raw_buf[4];
extern int16_t   g_btn_self_raw_buf[4];
extern int16_t   g_btn_mut_diff_buf[4];
extern int16_t   g_btn_self_diff_buf[4];
extern uint8_t   g_scan_idac_table[192];

void       scan_ctrl_init(void *scratch);
int        scan_ctrl_start(uint16_t scan_mask, uint8_t mode, void *scratch);
int        scan_ctrl_is_fault(void);
int        scan_ctrl_wait_done(void);
void       scan_ctrl_clear_ready(void);
int        scan_ctrl_is_ready(void);
ScanFrame *scan_ctrl_process(uint8_t mode_flag, int update_aux);
int        scan_ctrl_selftest_shorts(uint8_t *out_buf, uint16_t *out_len);
int        scan_ctrl_selftest_opens(void *scratch);
void      *scan_ctrl_get_opens_buf(uint16_t *out_len);
void      *scan_ctrl_get_idac_struct(uint16_t *out_len);
int        scan_ctrl_calibrate(uint16_t mask, void *scratch);
int        scan_ctrl_init_baselines(uint16_t mask, void *scratch);
void       scan_ctrl_sleep(void);
void       scan_ctrl_wakeup(void);
int        scan_ctrl_is_noise_max(void);
ScanFrame *scan_ctrl_get_frame(void);

int        csd_hw_init(void);
void       csd_hw_enable_irqs(void);
void       csd_hw_shutdown(void);
void       csd_hw_stop(void);
void       csd_hw_start_scan(int mask, uint8_t mode_idx);
int        csd_hw_is_done(void);
void       csd_hw_deconvolve_mutual(void);
int        csd_hw_calibrate_idacs(uint16_t mask);
int        csd_hw_load_idac_nvm(void);
int        csd_hw_save_idac_nvm(void);
void       csd_hw_scan_noise(int mask, int mode_ptr);
void       csd_hw_scan_freq_hop(void);
int        csd_hw_test_shorts(int bank, uint8_t *out_5bytes);

/* =========================================================================
 * Baseline Manager & Noise / Frequency Hopping (scan_baseline.c)
 * ========================================================================= */
void       baseline_mgr_init(void);
void       baseline_mgr_reset(uint16_t mask);
void       baseline_mgr_update(uint8_t mode_idx, uint16_t scan_mask);
int        baseline_mgr_needs_rescan(void);
int        baseline_mgr_has_neg_diff(void);
void       baseline_mgr_bump_aux_settle(void);

void       noise_mgr_init(void);
void       noise_mgr_process(uint8_t mode_idx, uint16_t scan_mask);
void       noise_mgr_update_mutual(void);
int        noise_mgr_eval_post_scan(void);
void       noise_mgr_reset_state(void);

void       raw_pipeline_init(void);
void       raw_pipeline_acquire_mutual(int idx);
void       raw_pipeline_acquire_self_rx(void);
void       raw_pipeline_acquire_self_tx(void);
void       raw_pipeline_acquire_btn_mut(int idx);
void       raw_pipeline_acquire_btn_self(void);
void       raw_pipeline_acquire_aux(void);
void       raw_pipeline_reset_filters(void);

/* =========================================================================
 * Touch Detection & Multi-Finger Tracking DSP (touch_detect.c, touch_track.c)
 * ========================================================================= */
void              touch_engine_init(void);
void              touch_engine_get_schedule(uint16_t *scan_mask, uint32_t *interval_ms,
                                            int *scan_mode, uint8_t *pipelined,
                                            char *mode_flag, uint8_t *aux_flag);
TouchReportFrame *touch_engine_process_frame(void *scratch, ScanFrame *scan);
void              touch_engine_sleep(void);
void              touch_engine_wakeup(void);

void              touch_filter_reset(void);
void              touch_filter_apply(TouchReportFrame *report, uint16_t res_x, uint16_t res_y);
void              touch_geometry_init(void);
void              touch_geometry_compute(const void *blob, const uint8_t *perimeter,
                                         void *ctx, const ScanFrame *scan);
void              button_proc_init(void);
void              button_proc_update(const ScanFrame *scan, void *ctx);

#endif /* NGP_TOUCH_CYPRESS_FIRMWARE_H */
