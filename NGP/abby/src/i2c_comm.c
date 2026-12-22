#include "config.h"
#include "dataflash.h"
#include "gauge.h"
#include "i2c.h"
#include "rom_api.h"
#include "scheduler.h"
#include "sfr.h"

/*
 * I2C/HDQ Communications, Control() Subcommands, Sealed/Full-Access Security,
 * Extended Data Flash Block Transfers, and Calibration I2C Server.
 */

std_cmd_regs_t       g_std_cmd_regs;
ext_cmd_buf_t        g_ext_cmd_buf;
volatile uint8_t     g_ctrl_subcmd;
volatile uint8_t     g_ctrl_prev_subcmd;
volatile uint8_t     g_sec_state;
volatile uint8_t     g_ext_block_ctrl;
volatile uint8_t     g_unseal_fail_tmr;
volatile uint8_t     g_i2c_write_lsb;
volatile uint8_t     g_cal_i2c_lsb;

/* Helper byte/word views into g_std_cmd_regs (56-byte shared register bank) */
static volatile uint8_t *cmd_bytes(void)
{
    return (volatile uint8_t *)&g_std_cmd_regs;
}

static bool i2c_pair_is_second_byte(uint8_t base_reg)
{
    uint8_t reg = ROM_I2C_CMD_REG;

    if ((reg & 0xfeU) == (base_reg & 0xfeU)) {
        return (reg & 0x01U) != 0U;
    }
    return false;
}

static uint8_t i2c_read_word_le_byte(uint16_t word)
{
    if (i2c_pair_is_second_byte(ROM_I2C_RW_FLAG)) {
        return ROM_I2C_WORD_HI;
    }
    ROM_I2C_WORD_HI = (uint8_t)(word >> 8);
    if ((ROM_I2C_CMD_REG & 0x01U) != 0U) {
        return (uint8_t)(word >> 8);
    }
    return (uint8_t)(word & 0xffU);
}

static uint16_t i2c_read_word_from(const volatile void *base_ptr, uint8_t base_reg)
{
    const volatile uint8_t *p = (const volatile uint8_t *)base_ptr;
    uint16_t off = (uint16_t)((ROM_I2C_CMD_REG - base_reg) & 0xfeU);
    return (uint16_t)(((uint16_t)p[off] << 8) | p[off + 1U]);
}

static void i2c_init_sealed_state(void)
{
    uint8_t top = (uint8_t)(g_std_cmd_regs.control_status >> 8);
    uint16_t ver = 0xffffU;

    top &= (uint8_t)~0x60U;
#if ABBY_HAS_ROM_V0802
    ver = rom_read_if_word(0x06U);
#else
    rom_read_rom_ver(0U, 0x06U, 1U, &ver);
#endif
    if (ver != 0xffffU) {
        top |= 0x60U; /* Start sealed + full-access locked unless ROM unlocked */
    }
    g_std_cmd_regs.control_status = (uint16_t)(((uint16_t)top << 8) | (g_std_cmd_regs.control_status & 0x00ffU));
    g_ext_cmd_buf.df_block = 0U;
}

static bool sec_key_verify_step(uint16_t word_in, const volatile uint16_t *key_pair, uint8_t step_target)
{
    if (g_unseal_fail_tmr != 0U) {
        g_sec_state = 0U;
        return false;
    }
    if (g_sec_state == 0U) {
        if (word_in == key_pair[1]) {
            g_sec_state = step_target;
        }
        return false;
    }
    if (g_sec_state == step_target) {
        g_sec_state = 0U;
        if (word_in == key_pair[0]) {
            return true;
        }
    }
    return false;
}

static uint16_t ctrl_subcmd_read(void)
{
    switch (g_ctrl_subcmd) {
    case CTRL_STATUS:
        return g_std_cmd_regs.control_status;
    case CTRL_DEVICE_TYPE:
        return ABBY_DEVICE_TYPE;
    case CTRL_FW_VERSION:
    {
#if ABBY_HAS_ROM_V0802
        uint16_t v = rom_read_if_word(0x10U);
#else
        uint16_t v = 0xffffU;
        rom_read_rom_ver(0U, 0x10U, 1U, &v);
#endif
        return (v == 0xffffU) ? ABBY_FW_VERSION : v;
    }
    case CTRL_HW_VERSION:
    {
        uint8_t rev = (uint8_t)(g_rom_hw_rev >> 8);
#if ABBY_HAS_ROM_V0802
        /* v0416 (0x2f41): remap silicon rev 0xa8 -> 0xa9 (bq27520-G4) */
        if (rev == 0xa8U) {
            rev = 0xa9U;
            g_rom_hw_rev = (uint16_t)(((uint16_t)rev << 8) | (g_rom_hw_rev & 0x00ffU));
        }
#endif
        return (uint16_t)rev;
    }
    case CTRL_RESET_DATA:
        return (uint16_t)(DF_IF_CSUM->hdr_flags >> 8);
#if ABBY_HAS_ROM_V0802
    case CTRL_ROM_VERSION:
        return g_rom_ver;
#endif
    case CTRL_PREV_MACWRITE:
        return g_ctrl_prev_subcmd;
    case CTRL_CHEM_ID:
#if ABBY_HAS_DUAL_PROFILE
        return read_be16(&DF_PROFILE(g_batt_profile_idx)->ocv.chem_id);
#else
        return DF_OCV_TABLE->chem_id;
#endif
    case CTRL_BOARD_OFFSET:
        return (uint16_t)(int16_t)DF_CAL->board_offset;
    case CTRL_CC_OFFSET:
    case CTRL_CC_OFFSET_SAVE:
        return (uint16_t)g_auto_cc_offset;
    default:
        return 0U;
    }
}

static bool ctrl_exec_subcmd(uint16_t subcmd)
{
    if (subcmd > 0x007fU) {
        return false;
    }

    switch ((uint8_t)subcmd) {
    case CTRL_BOARD_OFFSET:
        atomic_or_u8(&cmd_bytes()[0], 0x04U);
        /* Fall through to trigger offset cal */
    case CTRL_CC_OFFSET:
        if ((cmd_bytes()[0] & 0x01U) != 0U) {
            g_sleep_wake_state = 0U;
            atomic_and_u8(&cmd_bytes()[0], 0x01U);
        } else if ((cmd_bytes()[1] & 0x40U) != 0U) {
            g_ext_temp_raw = 0U;
            atomic_and_u8(&cmd_bytes()[1], 0x40U);
        }
        atomic_or_u8(&cmd_bytes()[0], 0x08U);
        return true;

    case CTRL_CC_OFFSET_SAVE:
    {
        int16_t cc_off = g_auto_cc_offset;
        uint8_t be[2];
        write_be16(be, (uint16_t)cc_off);
        (void)df_write_bytes(DF_ADDR_CC_OFFSET, be, 2U);
        return true;
    }

#if ABBY_HAS_DUAL_PROFILE
    case CTRL_CHEM_A:
    case CTRL_CHEM_B:
    {
        /* v0416 (0x2e2f..0x2e67): switch active battery profile (0 or 1), reset CycleCount, copy Qmax/init_flags */
        df_it_state_t state_buf;
        const volatile df_batt_profile_t *prof;
        uint16_t zero_cycles = 0U;

        g_batt_profile_idx = (uint8_t)(subcmd - CTRL_CHEM_A) & 1U;
        rom_memcpy((uint16_t)(uintptr_t)&state_buf, DF_ADDR_STATE, sizeof(state_buf));

        state_buf.profile_flags = (uint8_t)((state_buf.profile_flags & 0xfeU) | (g_batt_profile_idx & 1U));
        state_buf.cycle_count = 0U;

        prof = DF_PROFILE(g_batt_profile_idx);
        state_buf.qmax_cell0 = prof->ocv.qmax_init;
        state_buf.update_status = prof->ocv.init_flags;

        (void)df_write_bytes(DF_ADDR_STATE, &state_buf, sizeof(state_buf));
        (void)df_write_bytes(DF_ADDR_CYCLE_MIRROR, &zero_cycles, sizeof(zero_cycles));
        g_power_mode_req = 2U;
        return true;
    }
#endif

    case CTRL_SET_SLEEP_PLUS:
        atomic_or_u8(&cmd_bytes()[1], 0x20U);
        return true;

    case CTRL_SET_HIBERNATE:
        if ((DF_OP_CFG->bat_insert_cfg[0] & 0x02U) != 0U) {
            if ((SFR_PWR_STAT & 0x02U) == 0U) {
                return true;
            }
        } else if ((SFR_PWR_STAT & 0x02U) != 0U) {
            return true;
        }
        if ((cmd_bytes()[0] & 0x08U) == 0U) {
            if ((cmd_bytes()[0] & 0x01U) != 0U) {
                g_sleep_wake_state = 0U;
                atomic_and_u8(&cmd_bytes()[0], 0x01U);
            }
            atomic_or_u8(&cmd_bytes()[1], 0x40U);
        }
        return true;

    case CTRL_CLEAR_HIBERNATE:
        g_ext_temp_raw = 0U;
        atomic_and_u8(&cmd_bytes()[1], 0x40U);
        atomic_and_u8(&cmd_bytes()[0], 0x10U);
        return true;

    case 0x001dU:
        if ((DF_OP_CFG->bat_insert_cfg[0] & 0x02U) != 0U) {
            if ((SFR_PWR_STAT & 0x02U) == 0U) {
                return true;
            }
        } else if ((SFR_PWR_STAT & 0x02U) != 0U) {
            return true;
        }
        if ((cmd_bytes()[0] & 0x08U) == 0U) {
            if ((cmd_bytes()[1] & 0x40U) != 0U) {
                g_ext_temp_raw = 0U;
                atomic_and_u8(&cmd_bytes()[1], 0x40U);
            }
            atomic_or_u8(&cmd_bytes()[0], 0x01U);
        }
        return true;

    case 0x001eU:
        g_sleep_wake_state = 0U;
        atomic_and_u8(&cmd_bytes()[0], 0x01U);
        return true;

    case CTRL_SEALED:
    {
        uint16_t ver = 0xffffU;
        uint16_t rst = 0x0520U;
#if ABBY_HAS_ROM_V0802
        ver = rom_read_if_word(0x06U);
#else
        rom_read_rom_ver(0U, 0x06U, 1U, &ver);
#endif
        if (ver == 0xffffU) {
            rom_get_reset_data(0U, 0x06U, 1U, &rst);
            i2c_init_sealed_state();
        }
        return true;
    }

    case CTRL_IT_ENABLE:
        if ((DF_STATE->update_status & 0x04U) == 0U) {
            uint8_t next_st = DF_STATE->update_status | 0x04U;
            comm_irq_disable();
            (void)df_write_bytes(DF_ADDR_UPDATE_STAT, &next_st, 1U);
            comm_irq_enable();
        }
        g_reset_reason_flags = 0x51U;
        return true;

    case CTRL_WRITE_IF_CRC:
    {
        uint32_t dev_id = rom_read_dev_id32();
        uint8_t be[4];
        be[0] = (uint8_t)(dev_id >> 24);
        be[1] = (uint8_t)(dev_id >> 16);
        be[2] = (uint8_t)(dev_id >> 8);
        be[3] = (uint8_t)dev_id;
        comm_irq_disable();
        (void)df_write_bytes(DF_ADDR_IF_CRC32, be, 4U);
        comm_irq_enable();
        return true;
    }

    case CTRL_CAL_MODE:
        hw_enter_safe_idle();
        sched_start_cal_tasks();
        return true;

    case CTRL_RESET:
        hw_enter_safe_idle();
        /* Soft reset via start re-entry in boot loop */
        return true;

    default:
        return false;
    }
}

static void ctrl_subcmd_write(uint16_t subcmd)
{
    if (subcmd <= 0x001eU) {
        g_ctrl_prev_subcmd = g_ctrl_subcmd;
        g_ctrl_subcmd = (uint8_t)subcmd;
        if (subcmd == 0x0015U) {
            if (g_ext_block_ctrl == 0U && ((cmd_bytes()[0] & 0x20U) == 0U)) {
                g_ext_block_ctrl = 0xffU;
            }
        } else if ((subcmd >= 0x0010U && subcmd <= 0x0012U) ||
                   (subcmd == 0x001dU || subcmd == 0x001eU)) {
            (void)ctrl_exec_subcmd(subcmd);
        }
    } else if (g_sec_state == 0U) {
        g_unseal_fail_tmr = 4U;
    }
}

static void ctrl_handle_unseal_or_cmd(uint16_t subcmd)
{
    uint8_t status_hi = cmd_bytes()[0];
    uint16_t dyn = (uint16_t)(read_be16(&DF_CFG_DATA->raw[0x11]) ^ read_be16(&cmd_bytes()[0x30]));
    uint16_t alt_keys[2];

    alt_keys[0] = (uint16_t)(dyn ^ 0xa6f2U);
    alt_keys[1] = (uint16_t)(dyn ^ 0x35ceU);

    if (sec_key_verify_step(subcmd, DF_SECURITY->unseal_key, 1U)) {
        cmd_bytes()[0] = (uint8_t)(status_hi & (uint8_t)~0x20U);
        return;
    }
    if (sec_key_verify_step(subcmd, alt_keys, 4U)) {
        cmd_bytes()[0] = (uint8_t)(status_hi & (uint8_t)~0x60U);
        return;
    }

    if ((status_hi & 0x20U) == 0U) {
        if (sec_key_verify_step(subcmd, DF_SECURITY->full_access_key, 2U)) {
            cmd_bytes()[0] = (uint8_t)(status_hi & (uint8_t)~0x60U);
            return;
        }
        if (subcmd == CTRL_ROM_MODE && (status_hi & 0x40U) == 0U) {
            hw_enter_safe_idle();
            rom_enter_rom_mode();
            return;
        }
        if (ctrl_exec_subcmd(subcmd)) {
            return;
        }
        ctrl_subcmd_write(subcmd);
        return;
    }

    if (sec_key_verify_step(subcmd, DF_SECURITY->seal_csum, 5U)) {
        g_ext_block_ctrl = 3U;
    } else {
        ctrl_subcmd_write(subcmd);
    }
}

static bool i2c_write_pair_word(volatile uint16_t *word_ptr, uint8_t val, bool is_ctrl)
{
    uint8_t reg;
    bool ok;

    rom_comm_poll_rw();
    reg = ROM_I2C_RW_FLAG;
    if ((reg & 0x80U) == 0U) {
        return true;
    }
    ROM_I2C_RW_FLAG = reg & 0x7fU;
    if (!i2c_pair_is_second_byte(ROM_I2C_RW_FLAG)) {
        return true;
    }

    {
        uint16_t combined = (uint16_t)(((uint16_t)val << 8) | g_i2c_write_lsb);
        if (ROM_I2C_RW_FLAG == 0U) {
            if (is_ctrl) {
                ctrl_handle_unseal_or_cmd(combined);
            } else {
                atomic_write_u16(word_ptr, combined);
            }
        } else {
            atomic_write_u16(word_ptr, combined);
        }
    }
    g_i2c_write_lsb = val;
    ok = true;
    return ok;
}

static bool i2c_ext_block_write(uint8_t val)
{
    bool sealed = ((cmd_bytes()[0] & 0x20U) != 0U);
    uint8_t reg = ROM_I2C_CMD_REG;

    if (reg == 0x3eU) {
        if (sealed) {
            return false;
        }
    } else if (reg == 0x3fU) {
        rom_comm_poll_rw();
        g_ext_cmd_buf.df_block = val;
        mem_zero_u8(g_ext_cmd_buf.block_data, 32U);
        if (!sealed && g_ext_cmd_buf.block_ctrl == 0U) {
            uint16_t addr = 0U;
            uint16_t len = 0U;
            (void)df_lookup_subclass_addr(g_ext_cmd_buf.df_class, val, &addr, &len);
            if (len != 0U) {
                rom_memcpy((uint16_t)(uintptr_t)g_ext_cmd_buf.block_data, addr, len);
                g_ext_cmd_buf.block_csum = block_calc_checksum(32U);
            }
        } else if (g_ext_cmd_buf.block_ctrl == 1U &&
#if ABBY_HAS_DUAL_PROFILE
                   val == 1U
#else
                   val >= 1U && val <= 2U
#endif
                   ) {
            uint16_t mfr_addr = (uint16_t)(DF_ADDR_MFR_INFO + ((uint16_t)(val - 1U) << 5));
            rom_memcpy((uint16_t)(uintptr_t)g_ext_cmd_buf.block_data, mfr_addr, 32U);
            g_ext_cmd_buf.block_csum = block_calc_checksum(32U);
        } else if (g_ext_cmd_buf.block_ctrl == 2U) {
            rom_get_device_lot_id((uint16_t *)g_ext_cmd_buf.block_data,
                                  (uint16_t *)(g_ext_cmd_buf.block_data + 4U));
            g_ext_cmd_buf.block_csum = block_calc_checksum(8U);
        } else {
            uint16_t ext_addr = (uint16_t)(((uint16_t)g_ext_cmd_buf.df_block) |
                                           ((uint16_t)g_ext_cmd_buf.df_class << 8));
            uint16_t ext_len = (uint16_t)((g_ext_cmd_buf.block_ctrl & 0x1fU) + 1U);
            rom_memcpy((uint16_t)(uintptr_t)g_ext_cmd_buf.block_data, ext_addr, ext_len);
            g_ext_cmd_buf.block_csum = block_calc_checksum(32U);
        }
        return true;
    } else if (reg >= 0x40U && reg <= 0x5fU) {
        if (sealed && g_ext_cmd_buf.df_block != 0U) {
            return false;
        }
    } else if (reg == 0x54U) {
        if (!sealed && g_ext_cmd_buf.block_ctrl == 1U) {
            if (g_ext_cmd_buf.df_block != 0U) {
                return false;
            }
        } else if (g_ext_cmd_buf.df_block != 0U) {
            return false;
        }
        if (block_calc_checksum(20U) != val) {
            return false;
        }
        rom_comm_poll_rw();
#if !ABBY_HAS_DUAL_PROFILE
        reverse_bytes_inplace(g_ext_cmd_buf.block_data, 20U);
        rom_sha1_hmac(0x4241U, (uint16_t)(uintptr_t)g_ext_cmd_buf.block_data);
        rom_sha1_hmac(0x4241U, (uint16_t)(uintptr_t)g_ext_cmd_buf.block_data);
        reverse_bytes_inplace(g_ext_cmd_buf.block_data, 20U);
#endif
        return true;
    } else if (reg == 0x60U) {
        if (block_calc_checksum(32U) != val) {
            return false;
        }
        if (!sealed || g_ext_cmd_buf.block_ctrl != 1U) {
            if (g_ext_cmd_buf.df_block == 1U
#if !ABBY_HAS_DUAL_PROFILE
                || g_ext_cmd_buf.df_block == 2U
#endif
                ) {
                uint16_t mfr_addr = (uint16_t)(DF_ADDR_MFR_INFO + ((uint16_t)(g_ext_cmd_buf.df_block - 1U) << 5));
                if (!sealed || g_ext_cmd_buf.df_block == 0U) {
                    rom_comm_poll_rw();
                    (void)df_write_bytes(mfr_addr, g_ext_cmd_buf.block_data, 32U);
                    return true;
                }
            }
            return false;
        } else {
            uint16_t addr = 0U;
            uint16_t len = 0U;
            (void)df_lookup_subclass_addr(g_ext_cmd_buf.df_class, g_ext_cmd_buf.df_block, &addr, &len);
            if (len == 0U) {
                return false;
            }
            rom_comm_poll_rw();
            (void)df_write_bytes(addr, g_ext_cmd_buf.block_data, len);
            return true;
        }
    } else if (reg == 0x61U) {
        if (sealed) {
            if (val != 1U && val != 2U && (val < 3U || val > 4U)) {
                return false;
            }
        }
        rom_comm_poll_rw();
        g_ext_cmd_buf.block_ctrl = val;
        return true;
    } else {
        return false;
    }

    rom_comm_poll_rw();
    if (reg == 0x3eU) {
        g_ext_cmd_buf.df_class = val;
    } else if (reg >= 0x40U && reg <= 0x5fU) {
        g_ext_cmd_buf.block_data[reg - 0x40U] = val;
    }
    return true;
}

bool i2c_validate_cb(uint8_t reg)
{
    bool sealed = ((cmd_bytes()[0] & 0x20U) != 0U);
    bool valid = true;

    if (reg <= 0x3dU || (reg >= 0x3eU && reg <= 0x69U)) {
        if (reg == 0x3eU && sealed) {
            valid = false;
        } else if (reg >= 0x40U && reg <= 0x54U && sealed && g_ext_cmd_buf.df_block > 4U) {
            valid = false;
        } else if (reg > 0x54U && reg <= 0x61U && sealed && (g_ext_cmd_buf.df_block - 1U) > 3U && reg == 0x61U) {
            valid = false;
        }
        if (valid) {
            ROM_I2C_CMD_REG = reg;
        }
    } else {
        valid = false;
    }

    if (!i2c_pair_is_second_byte(ROM_I2C_RW_FLAG & 0x7fU) || !valid) {
        ROM_I2C_RW_FLAG = 0x01U;
    }
    return valid;
}

uint8_t i2c_read_cb(void)
{
    bool is_full_access = ((cmd_bytes()[0] & 0x40U) == 0U);
    uint8_t reg = ROM_I2C_CMD_REG;
    uint8_t out = 0xffU;

    if (g_batt_init_done == 0U) {
        ROM_I2C_RW_FLAG = 0x01U;
        return 0xffU;
    }

    if (reg <= 0x01U) {
        out = i2c_read_word_le_byte(ctrl_subcmd_read());
    } else if (reg <= 0x29U) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_std_cmd_regs.at_rate, 0x02U));
    } else if (reg <= 0x2bU) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&DF_CFG_DATA->raw[0x11], 0x2aU));
    } else if (reg <= 0x2dU) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_std_cmd_regs.soh_pct_status, 0x2cU));
    } else if (reg <= 0x2fU) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_std_cmd_regs.passed_charge, 0x2eU));
    } else if (reg <= 0x31U) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_ocv_dod_ram_words[5], 0x30U));
    } else if (reg <= 0x33U) {
        out = i2c_read_word_le_byte(g_dod0_snapshot);
    } else if (reg <= 0x35U) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_ocv_dod_ram_words[9], 0x34U));
    } else if (reg <= 0x37U) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_ocv_dod_ram_words[0], 0x36U));
    } else if (reg <= 0x39U) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_ocv_dod_ram_words[20], 0x38U));
    } else if (reg <= 0x3bU) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_ocv_dod_ram_words[18], 0x3aU));
    } else if (reg <= 0x3dU) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_ocv_dod_ram_words[17], 0x3cU));
    } else if (reg == 0x3eU) {
        if (!is_full_access) {
            out = g_ext_cmd_buf.df_class;
        } else {
            ROM_I2C_RW_FLAG = 0x01U;
            return 0xffU;
        }
    } else if (reg == 0x3fU) {
        out = g_ext_cmd_buf.df_block;
    } else if (reg >= 0x40U && reg <= 0x61U) {
        out = ((volatile uint8_t *)&g_ext_cmd_buf)[reg - 0x3eU];
    } else if (reg >= 0x62U && reg <= 0x69U) {
        out = DF_CFG_DATA->raw[0x1cU + (reg - 0x62U)];
    } else {
        ROM_I2C_RW_FLAG = 0x01U;
        return 0xffU;
    }

    ROM_I2C_RW_FLAG = reg;
    ROM_I2C_CMD_REG = (uint8_t)(reg + 1U);
    return out;
}

bool i2c_write_cb(uint8_t val)
{
    uint8_t reg;
    bool ok = false;

    if (g_batt_init_done == 0U) {
        ROM_I2C_RW_FLAG = 0x01U;
        return false;
    }

    reg = ROM_I2C_CMD_REG;
    if (reg <= 0x01U) {
        ok = i2c_write_pair_word(&g_std_cmd_regs.control_status, val, true);
    } else if (reg <= 0x29U) {
        if ((cmd_bytes()[0] & 0x20U) == 0U) {
            ok = i2c_write_pair_word((volatile uint16_t *)&cmd_bytes()[reg & 0xfeU], val, false);
        }
    } else if (reg >= 0x2cU && reg <= 0x2fU) {
        if ((cmd_bytes()[0] & 0x20U) == 0U) {
            ok = i2c_write_pair_word((volatile uint16_t *)&cmd_bytes()[reg & 0xfeU], val, false);
        }
    } else if (reg >= 0x3eU && reg <= 0x61U) {
        ok = i2c_ext_block_write(val);
    }

    if (ok) {
        ROM_I2C_RW_FLAG = (uint8_t)(reg | 0x80U);
        ROM_I2C_CMD_REG = (uint8_t)(reg + 1U);
    } else {
        ROM_I2C_RW_FLAG = 0x01U;
    }
    return ok;
}

bool cal_i2c_validate_cb(uint8_t reg)
{
    bool valid = ((reg <= 0x13U) || (reg >= 0x20U && reg <= 0x21U) || (reg >= 0x3eU && reg <= 0x61U));

    if (valid) {
        ROM_I2C_CMD_REG = reg;
    }
    if (!i2c_pair_is_second_byte(ROM_I2C_RW_FLAG & 0x7fU) || !valid) {
        ROM_I2C_RW_FLAG = 0x01U;
    }
    return valid;
}

uint8_t cal_i2c_read_cb(void)
{
    uint8_t reg = ROM_I2C_CMD_REG;
    uint8_t out = 0xffU;

    if (reg <= 0x0dU) {
        out = i2c_read_word_le_byte(i2c_read_word_from(&g_std_cmd_regs.at_rate, 0x00U));
    } else if (reg <= 0x13U || (reg >= 0x20U && reg <= 0x21U)) {
        out = 0U;
    } else if (reg >= 0x3eU && reg <= 0x61U) {
        out = ((volatile uint8_t *)&g_ext_cmd_buf)[reg - 0x3eU];
    } else {
        ROM_I2C_RW_FLAG = 0x01U;
        return 0xffU;
    }

    ROM_I2C_RW_FLAG = reg;
    ROM_I2C_CMD_REG = (uint8_t)(reg + 1U);
    return out;
}

static void cal_i2c_merge_flags(void)
{
    volatile uint8_t *b = cmd_bytes();
    uint16_t cur = read_be16((const void *)&b[4]);
    uint16_t req = (uint16_t)(read_be16((const void *)&b[6]) & 0x3fffU);

    cur |= req;
    write_be16((void *)&b[4], cur);

    if ((read_be16((const void *)&b[4]) & 0x4043U) != 0U &&
        (read_be16((const void *)&b[6]) & 0x4043U) == 0U) {
        sched_wake_task(TASK_MONITOR);
    }
    if ((read_be16((const void *)&b[4]) & 0xa1bcU) != 0U &&
        (read_be16((const void *)&b[6]) & 0xa1bcU) == 0U) {
        sched_wake_task(TASK_BATT_DETECT);
    }
}

static void cal_i2c_mode_cmd(uint8_t cmd)
{
    if (cmd == 0x72U) {
        comm_irq_disable();
        (void)df_write_bytes(DF_ADDR_CAL, (const void *)&cmd_bytes()[0x11], 16U);
        comm_irq_enable();
    } else if (cmd == 0x73U) {
        hw_enter_safe_idle();
    } else if (cmd == 0x74U) {
        if ((cmd_bytes()[0] & 0x40U) == 0U) {
            hw_enter_safe_idle();
            rom_enter_rom_mode();
        }
    }
}

static bool cal_i2c_rx_step(volatile uint16_t *word_ptr, uint8_t val)
{
    rom_comm_poll_rw();
    if ((ROM_I2C_RW_FLAG & 0x80U) == 0U) {
        return true;
    }
    ROM_I2C_RW_FLAG &= 0x7fU;
    if (!i2c_pair_is_second_byte(ROM_I2C_RW_FLAG)) {
        g_cal_i2c_lsb = val;
        return true;
    }

    {
        uint16_t word = (uint16_t)(((uint16_t)val << 8) | g_cal_i2c_lsb);
        uint8_t flag = ROM_I2C_RW_FLAG;
        if (flag == 0x02U) {
            *word_ptr = word;
            cal_i2c_merge_flags();
        } else if (flag == 0x20U) {
            cal_i2c_mode_cmd((uint8_t)word);
        } else {
            *word_ptr = word;
        }
    }
    g_cal_i2c_lsb = val;
    return true;
}

bool cal_i2c_write_cb(uint8_t val)
{
    uint8_t reg = ROM_I2C_CMD_REG;
    bool ok = false;

    if ((reg >= 0x02U && reg <= 0x03U) || (reg >= 0x08U && reg <= 0x0dU)) {
        ok = cal_i2c_rx_step((volatile uint16_t *)&cmd_bytes()[reg & 0xfeU], val);
    } else if (reg >= 0x20U && reg <= 0x21U) {
        ok = cal_i2c_rx_step((volatile uint16_t *)&cmd_bytes()[2], val);
    } else if (reg >= 0x3eU && reg <= 0x61U) {
        ok = i2c_ext_block_write(val);
    }

    if (ok) {
        ROM_I2C_RW_FLAG = (uint8_t)(reg | 0x80U);
        ROM_I2C_CMD_REG = (uint8_t)(reg + 1U);
    } else {
        ROM_I2C_RW_FLAG = 0x01U;
    }
    return ok;
}

void comm_main_task(void)
{
    ROM_I2C_RW_FLAG = 0x01U;
    i2c_init_sealed_state();
    rom_comm_init();
    SFR_I2C_CFG = (uint8_t)(DF_OP_CFG->bat_insert_cfg[0] & 0x07U);
    SFR_COMM_CTRL |= COMM_CTRL_EN;
    SFR_I2C_ADDR = I2C_SLAVE_ADDR_8B;
    g_sys_flags |= 0x01U;
    if (g_power_mode_req == 2U) {
        atomic_or_u8(&g_sched_tcbs[TASK_COMM].flags, SCHED_FLAG_READY);
    }

    for (;;) {
        rom_comm_engine((uint16_t)(uintptr_t)&i2c_validate_cb,
                        (uint16_t)(uintptr_t)&i2c_read_cb,
                        (uint16_t)(uintptr_t)&i2c_write_cb);
        if (ROM_COMM_WAKE_FLAG != 0U) {
            SFR_I2C_ABORT = I2C_ABORT_SET;
            boot_wake_handler();
            rom_comm_poll_rw();
            ROM_COMM_WAKE_FLAG = 0U;
        }
        g_cc_adc_wdt_flags |= 0x80U;
        sched_yield();
    }
}

void cal_comm_task(void)
{
    volatile uint8_t *b = cmd_bytes();
    uint8_t i;

    SFR_IRQ_ACK = 0x00U;
    SFR_SYS_CTRL = 0x00U;
    write_be16((void *)&b[2], 0x4c7aU);
    write_be16((void *)&b[4], 0U);
    write_be16((void *)&b[6], 0U);
    write_be16((void *)&b[8], 0U);

    rom_memcpy((uint16_t)(uintptr_t)&b[0x11], DF_ADDR_CAL, 16U);
    for (i = 0U; i < 6U; i++) {
        b[0x0aU + i] = ((const volatile uint8_t *)DF_CAL)[0x10U + i];
    }
    b[0x21U] = DF_CAL_CFG->board_cal_v & 0xffU;
    b[0x22U] = DF_CAL_CFG->flags;
    b[0x10U] = 1U;
    SFR_IRQ_EN |= IRQ_BIT_TIMER;

    for (;;) {
        rom_comm_engine((uint16_t)(uintptr_t)&cal_i2c_validate_cb,
                        (uint16_t)(uintptr_t)&cal_i2c_read_cb,
                        (uint16_t)(uintptr_t)&cal_i2c_write_cb);
    }
}

void comm_irq_disable(void)
{
    comm_irq_disable_mask((g_sys_flags & 0x10U) ? IRQ_BIT_COMM_TX : IRQ_BIT_COMM_RX);
    (void)hw_test_clear_stat_bit2();
}

void comm_irq_enable(void)
{
    comm_irq_enable_mask((g_sys_flags & 0x10U) ? IRQ_BIT_COMM_TX : IRQ_BIT_COMM_RX);
}

void rom_get_device_lot_id(uint16_t *out_hi, uint16_t *out_lo)
{
    uint16_t words[4];
    uint8_t i;

    for (i = 0U; i <= 3U; i++) {
        words[i] = rom_read_trim_word((uint8_t)(0x0cU + i));
    }
    *out_hi = words[0];
    out_hi[1] = words[1];
    out_lo[0] = words[2];
    out_lo[1] = words[3];
}

uint8_t block_calc_checksum(uint8_t len)
{
    uint8_t sum = 0U;
    uint8_t i;

    for (i = 0U; i < len; i++) {
        sum += g_ext_cmd_buf.block_data[i];
    }
    return (uint8_t)~sum;
}

void swap_words_be(uint8_t *dst, const uint8_t *src, uint8_t words)
{
    uint8_t i;

    for (i = 0U; i < words; i++) {
        dst[i * 2U]     = src[i * 2U + 1U];
        dst[i * 2U + 1] = src[i * 2U];
    }
}

void reverse_bytes_inplace(uint8_t *buf, uint8_t len)
{
    uint8_t lo = 0U;
    uint8_t hi = (uint8_t)(len - 1U);

    while (lo < hi) {
        uint8_t tmp = buf[lo];
        buf[lo++] = buf[hi];
        buf[hi--] = tmp;
    }
}

void flags_set_or_clear_masked(bool set, uint16_t mask)
{
    uint8_t *flags_p = (uint8_t *)&g_std_cmd_regs.flags;

    if (set) {
        flags_p[0] |= (uint8_t)(mask >> 8);
        flags_p[1] |= (uint8_t)(mask & 0xffU);
    } else {
        flags_p[0] &= (uint8_t)~(mask >> 8);
        flags_p[1] &= (uint8_t)~(mask & 0xffU);
    }
}
