#ifndef ABBY_DATAFLASH_H
#define ABBY_DATAFLASH_H

#include "config.h"
#include "types.h"

/*
 * TI bq27520 Data Flash memory map (0x4000..0x43ff, 1024 bytes, big-endian, packed).
 * Layout matches orig v0413/v0414 Data Flash subclass table 1:1.
 */
#define ABBY_PACKED __attribute__((packed))

typedef struct ABBY_PACKED {
    uint16_t entry;
    uint16_t stack_top;
    uint8_t  flags;
} df_task_desc_t; /* 5 B */

typedef struct ABBY_PACKED {
    f4_t     cc_gain;            /* 0x4023: Coulomb Counter gain (F4) */
    f4_t     cc_delta;           /* 0x4027: Coulomb Counter delta (F4) */
    int16_t  cc_offset;          /* 0x402b: Coulomb Counter offset */
    int8_t   board_offset;       /* 0x402d: Board offset */
    int8_t   int_temp_offset;    /* 0x402e: Internal temp sensor offset */
    int8_t   ext_temp_offset;    /* 0x402f: External temp sensor offset */
    int8_t   pack_v_offset;      /* 0x4030: Pack/cell voltage offset */
    uint16_t cal_extra_flags;    /* 0x4031: Factory calibration ext flags */
} df_cal_data_t; /* 16 B, SC 0x68 */

typedef struct ABBY_PACKED {
    int16_t  cc_gain_min_mv;     /* 0x4033: 3000 */
    int16_t  cc_gain_max_mv;     /* 0x4035: 4200 */
    int16_t  volt_cal_min_mv;    /* 0x4037: 2980 */
    uint16_t temp_cal_delay_ms;  /* 0x4039: 1000 */
    uint8_t  pad0;               /* 0x403b */
    uint8_t  cc_cal_samples;     /* 0x403c: 32 */
    uint16_t adc_cal_delay_ms;   /* 0x403d: 1000 */
    uint8_t  pad1;               /* 0x403f */
    uint8_t  v_cal_samples;      /* 0x4040: 32 */
    uint8_t  pad2;               /* 0x4041 */
    uint8_t  t_cal_samples;      /* 0x4042: 32 */
    uint16_t board_cal_v;        /* 0x4043: 0x1096 */
    uint8_t  flags;              /* 0x4045 */
} df_cal_cfg_t; /* 19 B, SC 0x69 */

typedef struct ABBY_PACKED {
    int16_t  ext_coeff_a[5];     /* 0x4046..0x404f */
    int16_t  ext_coeff_b[5];     /* 0x4050..0x4059 */
    int16_t  ext_r0;             /* 0x405a */
    int16_t  int_coeff_a[4];     /* 0x405c..0x4063 */
    int16_t  int_coeff_b[5];     /* 0x4064..0x406d */
    int16_t  int_extra[5];       /* 0x406e..0x4077 */
} df_temp_model_t; /* 50 B, SC 0x6a */

typedef struct ABBY_PACKED {
    uint8_t  raw[19];            /* 0x4078..0x408a: current cal & deadband thresholds */
} df_cal_curr_t; /* 19 B, SC 0x6b */

typedef struct ABBY_PACKED {
    int16_t  qmax_cell0;         /* 0x408b: 2394 mAh */
    uint16_t cycle_count;        /* 0x408d: 0 */
    uint8_t  update_status;      /* 0x408f: 0x06 */
    uint16_t ocv_init;           /* 0x4090: 4200 mV */
    int32_t  avg_i_raw;          /* 0x4092 */
    int16_t  avg_i_last_run;     /* 0x4096 */
    int16_t  avg_p_last_run;     /* 0x4098 */
    int16_t  delta_v_init;       /* 0x409a */
    int16_t  t_ambient;          /* 0x409c */
    uint16_t state_extra;        /* 0x409e */
} df_it_state_t; /* 21 B, SC 0x52 */

typedef struct ABBY_PACKED {
    uint8_t  raw[89];            /* 0x40a0..0x40f8: Impedance Track configuration */
} df_it_cfg_t; /* 89 B, SC 0x50 */

typedef struct ABBY_PACKED {
    uint16_t chem_id;            /* 0x40f9: 0x0162 */
    int16_t  qmax_init;          /* 0x40fb: 0x095a */
    uint16_t ocv[40];            /* 0x40fd..0x414c: 40-point OCV LUT */
} df_ocv_table_t; /* 84 B, SC 0x53 */

typedef struct ABBY_PACKED {
    int16_t  inhibit_temp_lo;    /* 0x41f7: -30.0 C (0xfed4) */
    int16_t  inhibit_temp_hi;    /* 0x41f9: +90.0 C (0x0384) */
    int16_t  inhibit_temp_hys;   /* 0x41fb: +5.0 C (0x0032) */
} df_chg_t; /* 6 B, SC 0x20 */

typedef struct ABBY_PACKED {
    int16_t  taper_current;      /* 0x41fd: 200 mA */
    int16_t  taper_voltage;      /* 0x41ff: 4200 mV */
    int16_t  min_taper_cap;      /* 0x4201: 50 (0.1mAh) */
    int16_t  taper_window;       /* 0x4203 */
    uint16_t chg_term_extra;     /* 0x4205 */
} df_chg_term_t; /* 10 B, SC 0x22 */

typedef struct ABBY_PACKED {
    uint8_t  raw[13];            /* 0x4207..0x4213: SOC1/SOCF thresholds & scaling */
} df_data_limits_t; /* 13 B, SC 0x24 */

typedef struct ABBY_PACKED {
    uint16_t op_cfg;             /* 0x4214: Operation Configuration (0x21f9) */
    uint8_t  op_cfg_b;           /* 0x4216: OpConfig B (0xc2) */
    uint8_t  i2c_cfg;            /* 0x4217: I2C config / SOC delta (0x0b) */
    uint8_t  bat_insert_cfg[3];  /* 0x4218..0x421a */
} df_op_cfg_t; /* 7 B, SC 0x40 */

typedef struct ABBY_PACKED {
    uint16_t flash_update_ok_v;  /* 0x421b: 2800 mV (0x0af0) */
    int16_t  sleep_current;      /* 0x421d: 10 mA (0x000a) */
    uint8_t  raw[14];            /* 0x421f..0x422c: hibernate V/I & timing */
} df_power_cfg_t; /* 18 B, SC 0x44 */

typedef struct ABBY_PACKED {
    int16_t  dsg_current_th;     /* 0x422d: 60 mA */
    int16_t  chg_current_th;     /* 0x422f: 65 mA */
    int16_t  quit_current;       /* 0x4231: 40 mA */
    uint8_t  raw[6];             /* 0x4233..0x4238: relax timers */
} df_curr_thresh_t; /* 12 B, SC 0x51 */

typedef struct ABBY_PACKED {
    uint16_t unseal_key[2];      /* 0x4239: 0x3672, 0x0414 */
    uint16_t full_access_key[2]; /* 0x423d: 0xffff, 0xffff */
    uint8_t  auth_key[16];       /* 0x4241..0x4250: 128-bit SHA-1 HMAC key */
    uint16_t seal_csum[2];       /* 0x4251..0x4254 */
} df_security_t; /* 28 B, SC 0x70 */

typedef struct ABBY_PACKED {
    uint16_t ot_chg_temp;        /* 0x4255: 600 (60.0 C) */
    uint8_t  ot_chg_time;        /* 0x4257: 5 s */
    uint16_t ot_chg_rec;         /* 0x4258: 550 (55.0 C) */
    uint16_t ot_dsg_temp;        /* 0x425a: 600 (60.0 C) */
    uint8_t  ot_dsg_time;        /* 0x425c: 5 s */
    uint16_t ot_dsg_rec;         /* 0x425d: 550 (55.0 C) */
    uint8_t  extra_flag;         /* 0x425f: 0x0c */
} df_safety_t; /* 11 B, SC 0x02 */

typedef struct ABBY_PACKED {
    uint16_t hdr_flags;          /* 0x426a */
    uint32_t if_crc32;           /* 0x426c */
    uint8_t  ctrl;               /* 0x4270 */
} df_if_csum_t; /* 7 B, SC 0x38 */

typedef struct ABBY_PACKED {
    uint8_t  raw[37];            /* 0x4271..0x4295: config data & 'bq27520' device name */
} df_cfg_data_t; /* 37 B, SC 0x30 */

typedef struct ABBY_PACKED {
    int16_t  flag;               /* 0x4300 / 0x4340: 0x0055 (Ra0) or -1 (Ra1) */
    int16_t  ra[15];             /* 15 cell impedance points */
    uint8_t  pad[32];            /* 32-byte zero padding to full 64-byte row */
} df_ra_row_t; /* 64 B, SC 0x5b / 0x5d */

typedef struct ABBY_PACKED {
    uint32_t backup_status;      /* 0x43c0: 0xffffffff when clean */
    uint32_t write_count;        /* 0x43c4: DF write counter */
    uint32_t write_count_comp;   /* 0x43c8: ~write_count - 1 */
    uint8_t  pad[52];            /* 0x43cc..0x43ff: 0xff */
} df_meta_row_t; /* 64 B, row 15 */

typedef struct ABBY_PACKED {
    df_task_desc_t  task_table[7];     /* 0x4000 (35 B) */
    df_cal_data_t   sc68_cal;          /* 0x4023 (16 B) */
    df_cal_cfg_t    sc69_cal_cfg;      /* 0x4033 (19 B) */
    df_temp_model_t sc6a_temp_model;   /* 0x4046 (50 B) */
    df_cal_curr_t   sc6b_cal_curr;     /* 0x4078 (19 B) */
    df_it_state_t   sc52_state;        /* 0x408b (21 B) */
    df_it_cfg_t     sc50_it_cfg;       /* 0x40a0 (89 B) */
    df_ocv_table_t  sc53_ra0;          /* 0x40f9 (84 B) */
    int16_t         sc54_docv[40];     /* 0x414d (80 B) */
    int16_t         sc55_ra0_def[15];  /* 0x419d (30 B) */
    int16_t         sc6c_rapack1[15];  /* 0x41bb (30 B) */
    int16_t         sc57_ra1_def[15];  /* 0x41d9 (30 B) */
    df_chg_t        sc20_chg;          /* 0x41f7 (6 B)  */
    df_chg_term_t   sc22_chg_term;     /* 0x41fd (10 B) */
    df_data_limits_t sc24_data;        /* 0x4207 (13 B) */
    df_op_cfg_t     sc40_regs;         /* 0x4214 (7 B)  */
    df_power_cfg_t  sc44_power;        /* 0x421b (18 B) */
    df_curr_thresh_t sc51_curr;        /* 0x422d (12 B) */
    df_security_t   sc70_sec;          /* 0x4239 (28 B) */
    df_safety_t     sc02_safety;       /* 0x4255 (11 B) */
    uint8_t         sc33_gg[10];       /* 0x4260 (10 B) */
    df_if_csum_t    sc38_fw_csum;      /* 0x426a (7 B)  */
    df_cfg_data_t   sc30_cfg_data;     /* 0x4271 (37 B) */
    uint8_t         sc31_cfg_extra[23];/* 0x4296 (23 B) */
    uint8_t         sc39_mfr_info[64]; /* 0x42ad (64 B) */
    uint8_t         page0_init;        /* 0x42ed (1 B)  */
    uint8_t         pad_row11[18];     /* 0x42ee (18 B) */
    df_ra_row_t     sc5b_ra0_row;      /* 0x4300 (64 B) */
    df_ra_row_t     sc5d_ra1_row;      /* 0x4340 (64 B) */
    uint8_t         df_backup_row[64]; /* 0x4380 (64 B) */
    df_meta_row_t   df_meta_row;       /* 0x43c0 (64 B) */
} df_image_t;

typedef char assert_df_image_size_1024[(sizeof(df_image_t) == ABBY_DF_SIZE) ? 1 : -1];

#ifndef ABBY_HOST_BUILD
#define DF_IMG          ((const volatile df_image_t *)ABBY_DF_START)
#define DF_TASK_TABLE   (DF_IMG->task_table)
#define DF_CAL          (&DF_IMG->sc68_cal)
#define DF_CAL_CFG      (&DF_IMG->sc69_cal_cfg)
#define DF_TEMP_MODEL   (&DF_IMG->sc6a_temp_model)
#define DF_CAL_CURR     (&DF_IMG->sc6b_cal_curr)
#define DF_STATE        (&DF_IMG->sc52_state)
#define DF_IT_CFG       (&DF_IMG->sc50_it_cfg)
#define DF_OCV_TABLE    (&DF_IMG->sc53_ra0)
#define DF_DOCV_TABLE   (DF_IMG->sc54_docv)
#define DF_RA0_DELTA    (DF_IMG->sc55_ra0_def)
#define DF_RA_PACK1     (DF_IMG->sc6c_rapack1)
#define DF_RA1_DEF      (DF_IMG->sc57_ra1_def)
#define DF_CHG          (&DF_IMG->sc20_chg)
#define DF_CHG_TERM     (&DF_IMG->sc22_chg_term)
#define DF_DATA_LIMITS  (&DF_IMG->sc24_data)
#define DF_OP_CFG       (&DF_IMG->sc40_regs)
#define DF_POWER        (&DF_IMG->sc44_power)
#define DF_CURR_THRESH  (&DF_IMG->sc51_curr)
#define DF_SECURITY     (&DF_IMG->sc70_sec)
#define DF_SAFETY       (&DF_IMG->sc02_safety)
#define DF_GG_EXTRA     (DF_IMG->sc33_gg)
#define DF_IF_CSUM      (&DF_IMG->sc38_fw_csum)
#define DF_CFG_DATA     (&DF_IMG->sc30_cfg_data)
#define DF_CFG_EXTRA    (DF_IMG->sc31_cfg_extra)
#define DF_MFR_INFO     (DF_IMG->sc39_mfr_info)
#define DF_RA0_ROW      (&DF_IMG->sc5b_ra0_row)
#define DF_RA1_ROW      (&DF_IMG->sc5d_ra1_row)
#define DF_BACKUP_ROW   (DF_IMG->df_backup_row)
#define DF_META_ROW     (&DF_IMG->df_meta_row)

extern volatile uint8_t g_df_prog_busy;
extern volatile uint8_t g_df_save_delay_tmr;

bool    df_can_write(void);
bool    df_write_bytes(uint16_t df_addr, const void *src, uint16_t len);
bool    df_write_byte(uint16_t df_addr, uint8_t val);
bool    df_erase_and_prog_row(uint8_t rom_row, const uint8_t *row_buf);
bool    df_recover_if_dirty(void);
bool    df_verify_if_checksum(void);
bool    df_lookup_subclass_addr(uint8_t subclass, uint8_t offset, uint16_t *out_addr, uint16_t *out_len);
void    df_row_write_unlocked(uint8_t rom_row);
uint8_t df_prog_bytes_checked(uint8_t rom_row, uint8_t off, uint8_t len, const void *src);
void    df_unlock_write(void);
void    df_lock_write(void);
#endif /* !ABBY_HOST_BUILD */

#endif /* ABBY_DATAFLASH_H */
