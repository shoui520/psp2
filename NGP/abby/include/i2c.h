#ifndef ABBY_I2C_H
#define ABBY_I2C_H

#include "types.h"

/*
 * bq27520 I2C/HDQ command registers, Control() subcommands, and security state.
 */

/* Standard I2C register bank (0x00db..0x0112, 56 bytes = 28 uint16 words, little-endian on I2C) */
typedef struct __attribute__((packed)) {
    uint16_t control_status;      /* 0x00db (+0x00): Control() status word (reg 0x00..0x01) */
    int16_t  at_rate;             /* 0x00dd (+0x02): AtRate (mA) */
    uint16_t at_rate_tte;         /* 0x00df (+0x04): AtRateTimeToEmpty (min) */
    uint16_t temperature;         /* 0x00e1 (+0x06): Temperature (0.1 K, reg 0x06..0x07) */
    uint16_t voltage;             /* 0x00e3 (+0x08): Voltage (mV, reg 0x08..0x09) */
    uint16_t flags;               /* 0x00e5 (+0x0a): Flags (reg 0x0a..0x0b) */
    uint16_t nom_avail_cap;       /* 0x00e7 (+0x0c): NominalAvailableCapacity (mAh) */
    uint16_t full_avail_cap;      /* 0x00e9 (+0x0e): FullAvailableCapacity (mAh) */
    uint16_t remaining_cap;       /* 0x00eb (+0x10): RemainingCapacity (mAh) */
    uint16_t full_charge_cap;     /* 0x00ed (+0x12): FullChargeCapacity (mAh) */
    int16_t  avg_current;         /* 0x00ef (+0x14): AverageCurrent (mA) */
    uint16_t time_to_empty;       /* 0x00f1 (+0x16): TimeToEmpty (min) */
    int16_t  instant_current;     /* 0x00f3 (+0x18): Unfiltered / instantaneous current (mA) */
    int16_t  standby_current;     /* 0x00f5 (+0x1a): Compensated standby / instant current */
    uint16_t max_load_current;    /* 0x00f7 (+0x1c): MaxLoadCurrent (mA) */
    uint16_t available_energy;    /* 0x00f9 (+0x1e): AvailableEnergy (10 mWh) */
    uint16_t cal_timer_or_energy; /* 0x00fb (+0x20): Reg 0x20 / Cal countdown word */
    uint16_t power_scale_word;    /* 0x00fd (+0x22) */
    int16_t  avg_power;           /* 0x00ff (+0x24): AveragePower (10 mW) */
    uint16_t tte_at_const_pwr;    /* 0x0101 (+0x26): TimeToEmptyAtConstantPower (min) */
    uint16_t internal_temp;       /* 0x0103 (+0x28): InternalTemperature (0.1 K) */
    uint16_t soh_pct_status;      /* 0x0105 (+0x2a): StateOfHealth (reg 0x2c..0x2d) */
    uint16_t passed_charge;       /* 0x0107 (+0x2c): PassedCharge (reg 0x2e..0x2f) */
    uint16_t extra_regs[4];       /* 0x0109..0x0110 (+0x2e..0x35) */
    uint16_t soh_temp_word;       /* 0x0111 (+0x36) */
} std_cmd_regs_t;

typedef char assert_std_cmd_regs_56[(sizeof(std_cmd_regs_t) == 56) ? 1 : -1];

/* Extended I2C / Control / Data Flash block transfer buffer (0x3e..0x60 + shadow state) */
typedef struct __attribute__((packed)) {
    uint8_t  df_class;            /* 0x0113 (+0x00): DataFlashClass (reg 0x3e) */
    uint8_t  df_block;            /* 0x0114 (+0x01): DataFlashBlock (reg 0x3f) */
    uint8_t  block_data[32];      /* 0x0115 (+0x02..0x21): BlockData (reg 0x40..0x5f) */
    uint8_t  block_csum;          /* 0x0135 (+0x22): BlockDataChecksum (reg 0x60) */
    uint8_t  block_ctrl;          /* 0x0136 (+0x23): BlockDataControl (reg 0x61) */
    uint16_t df_lookup_addr;      /* 0x0137 (+0x24): Resolved DF subclass address */
    uint16_t std_regs_csum;       /* 0x0139 (+0x26): Cached std_cmd_regs checksum */
} ext_cmd_buf_t;

typedef char assert_ext_cmd_buf_40[(sizeof(ext_cmd_buf_t) == 40) ? 1 : -1];

/* Flags (0x0a) bit masks stored in little-endian or host endian */
#define FLAGS_DSG           BIT(0)
#define FLAGS_SOCF          BIT(1)
#define FLAGS_SOC1          BIT(2)
#define FLAGS_BAT_DET       BIT(3)
#define FLAGS_WAIT_ID       BIT(4)
#define FLAGS_OCV_GD        BIT(5)
#define FLAGS_RSVD6         BIT(6)
#define FLAGS_CHG_INH       BIT(7)
#define FLAGS_CHG           BIT(8)
#define FLAGS_FC            BIT(9)
#define FLAGS_XCHG          BIT(10)
#define FLAGS_CHG_IM        BIT(11)
#define FLAGS_CALMODE       BIT(12)
#define FLAGS_RSVD13        BIT(13)
#define FLAGS_OTD           BIT(14)
#define FLAGS_OTC           BIT(15)

/* Control() subcommands */
#define CTRL_STATUS         0x0000U
#define CTRL_DEVICE_TYPE    0x0001U
#define CTRL_FW_VERSION     0x0002U
#define CTRL_HW_VERSION     0x0003U
#define CTRL_RESET_DATA     0x0005U
#define CTRL_ROM_VERSION    0x0006U
#define CTRL_PREV_MACWRITE  0x0007U
#define CTRL_CHEM_ID        0x0008U
#define CTRL_BOARD_OFFSET   0x0009U
#define CTRL_CC_OFFSET      0x000aU
#define CTRL_CC_OFFSET_SAVE 0x000bU
#define CTRL_DF_VERSION     0x000cU
#define CTRL_CHEM_A         0x000eU
#define CTRL_CHEM_B         0x000fU
#define CTRL_SET_SLEEP_PLUS 0x0010U
#define CTRL_SET_HIBERNATE  0x0011U
#define CTRL_CLEAR_HIBERNATE 0x0012U
#define CTRL_SET_SNOOZE     0x0013U
#define CTRL_CLEAR_SNOOZE   0x0014U
#define CTRL_DF_SUM         0x0017U
#define CTRL_SEALED         0x0020U
#define CTRL_IT_ENABLE      0x0021U
#define CTRL_WRITE_IF_CRC   0x0022U
#define CTRL_CAL_MODE       0x0040U
#define CTRL_RESET          0x0041U
#define CTRL_ROM_MODE       0x0f00U

/* Security states */
#define SEC_STATE_FULL_ACCESS 0U
#define SEC_STATE_UNSEALED    1U
#define SEC_STATE_SEALED      2U

extern std_cmd_regs_t       g_std_cmd_regs;
extern ext_cmd_buf_t        g_ext_cmd_buf;
extern volatile uint8_t     g_ctrl_subcmd;
extern volatile uint8_t     g_ctrl_prev_subcmd;
extern volatile uint8_t     g_sec_state;
extern volatile uint8_t     g_ext_block_ctrl;
extern volatile uint8_t     g_unseal_fail_tmr;
extern volatile uint8_t     g_i2c_write_lsb;
extern volatile uint8_t     g_cal_i2c_lsb;

/* ROM shared high-byte cache during 16-bit I2C word reads (0x0094) */
#define ROM_I2C_WORD_HI     (*(volatile uint8_t *)0x0094)

void     comm_main_task(void);
void     cal_comm_task(void);
bool     i2c_validate_cb(uint8_t reg);
uint8_t  i2c_read_cb(void);
bool     i2c_write_cb(uint8_t val);
bool     cal_i2c_validate_cb(uint8_t reg);
uint8_t  cal_i2c_read_cb(void);
bool     cal_i2c_write_cb(uint8_t val);
void     comm_irq_disable(void);
void     comm_irq_enable(void);
void     rom_get_device_lot_id(uint16_t *out_hi, uint16_t *out_lo);
uint8_t  block_calc_checksum(uint8_t len);
void     swap_words_be(uint8_t *dst, const uint8_t *src, uint8_t words);
void     reverse_bytes_inplace(uint8_t *buf, uint8_t len);
void     flags_set_or_clear_masked(bool set, uint16_t mask);

#endif /* ABBY_I2C_H */
