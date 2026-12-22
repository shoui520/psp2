#include "config.h"
#include "dataflash.h"
#include "i2c.h"
#include "rom_api.h"
#include "scheduler.h"

/*
 * Power-fail-safe TI bq27520 Data Flash manager:
 *   - 64-byte row backup via row 14 (0x4380, ROM sub-row 0x1c)
 *   - Write-counter integrity check and wear tracking in row 15 (0x43c0, ROM sub-row 0x1e)
 *   - Dirty-row recovery on reset or pre-write
 *   - 25 Data Flash subclass address/length table lookup
 */

volatile uint8_t g_df_prog_busy;
volatile uint8_t g_df_save_delay_tmr;

static void df_set_prog_busy(void)
{
    g_df_prog_busy = 1U;
}

static bool df_verify_bytes_match(uint8_t rom_row, uint8_t off, uint8_t len, const void *buf)
{
    const volatile uint8_t *df = (const volatile uint8_t *)(uintptr_t)(ABBY_DF_START + ((uint16_t)rom_row << 5) + off);
    const uint8_t *p = (const uint8_t *)buf;

    while (len-- != 0U) {
        if (*df++ != *p++) {
            return false;
        }
    }
    return true;
}

static uint8_t df_write_chunk_to_row(uint8_t rom_row, uint8_t off, uint8_t len, const void *src)
{
    const uint8_t *p = (const uint8_t *)src;
    uint16_t addr = (uint16_t)(ABBY_DF_START + ((uint16_t)rom_row << 5) + off);

    if (len < 6U) {
        while (len-- != 0U) {
            rom_df_prog_byte(addr++, *p++);
        }
        return 0U;
    }

    if (off > 31U) {
        rom_row++;
        off -= 32U;
    }
    if ((uint16_t)len + off > 32U) {
        uint8_t first = (uint8_t)(32U - off);
        (void)rom_df_prog_bytes(rom_row, off, first, (uint16_t)(uintptr_t)p);
        p += first;
        len -= first;
        rom_row++;
        off = 0U;
    }
    return rom_df_prog_bytes(rom_row, off, len, (uint16_t)(uintptr_t)p);
}

static bool df_check_write_counter(void)
{
    uint8_t b0 = DF_IMG->df_meta_row.backup_status >> 24;
    uint8_t b1 = (uint8_t)(DF_IMG->df_meta_row.backup_status >> 16);

    if (b0 != 0xffU) {
        uint16_t sum = (uint16_t)b0 + (uint16_t)b1;
        if (sum != 0x00ffU) {
            return false;
        }
    }
    return (DF_META_ROW->write_count + DF_META_ROW->write_count_comp) == 0xfffffffeUL;
}

static void df_inc_write_counter(void)
{
    uint32_t next_cnt = DF_META_ROW->write_count + 1UL;
    uint32_t comp = 0xfffffffeUL - next_cnt;
    uint8_t buf[4];

    rom_df_row_op(ABBY_DF_META_ROW);

    buf[0] = (uint8_t)(next_cnt >> 24);
    buf[1] = (uint8_t)(next_cnt >> 16);
    buf[2] = (uint8_t)(next_cnt >> 8);
    buf[3] = (uint8_t)next_cnt;
    (void)rom_df_prog_bytes(ABBY_DF_META_ROW, 4U, 4U, (uint16_t)(uintptr_t)buf);

    buf[0] = (uint8_t)(comp >> 24);
    buf[1] = (uint8_t)(comp >> 16);
    buf[2] = (uint8_t)(comp >> 8);
    buf[3] = (uint8_t)comp;
    (void)rom_df_prog_bytes(ABBY_DF_META_ROW, 8U, 4U, (uint16_t)(uintptr_t)buf);
}

static bool df_mark_backup_active(uint8_t rom_row)
{
    uint8_t hdr[2];

    hdr[0] = rom_row;
    hdr[1] = (uint8_t)~rom_row;
    (void)rom_df_prog_bytes(ABBY_DF_META_ROW, 0U, 2U, (uint16_t)(uintptr_t)hdr);

    if ((uint8_t)(DF_META_ROW->backup_status >> 24) == rom_row) {
        if (!df_check_write_counter()) {
            df_inc_write_counter();
        }
    }
    return true;
}

void df_unlock_write(void)
{
    rtos_mutex_lock_default();
}

void df_lock_write(void)
{
    rtos_mutex_unlock_default();
}

void df_row_write_unlocked(uint8_t rom_row)
{
    if (df_can_write()) {
        rom_df_row_op(rom_row);
    }
}

uint8_t df_prog_bytes_checked(uint8_t rom_row, uint8_t off, uint8_t len, const void *src)
{
    if (!df_can_write()) {
        return 0U;
    }
    (void)rom_df_prog_bytes(rom_row, off, len, (uint16_t)(uintptr_t)src);
    if (!df_verify_bytes_match(rom_row, off, len, src)) {
        df_set_prog_busy();
    }
    return 0U;
}

bool df_can_write(void)
{
    uint16_t min_v = DF_POWER->flash_update_ok_v;

    if (g_df_prog_busy != 0U) {
        return false;
    }
    if ((g_std_cmd_regs.extra_regs[0] >= min_v) && ((g_hw_ctrl_flags & 0x40U) == 0U)) {
        return true;
    }
    if (g_std_cmd_regs.flags < min_v && ((g_hw_ctrl_flags & 0x40U) != 0U)) {
        return false;
    }
    return true;
}

bool df_verify_if_checksum(void)
{
    uint32_t expected = DF_IF_CSUM->if_crc32;
    uint32_t hw_id;

    if ((g_std_cmd_regs.control_status & 0x2000U) != 0U) {
        expected += 0x00c00521UL;
    }
    if (expected == 0UL) {
        return true;
    }
    hw_id = rom_read_dev_id32();
    if (hw_id != expected) {
        df_set_prog_busy();
        return false;
    }
    return true;
}

bool df_recover_if_dirty(void)
{
    uint8_t dirty_row = (uint8_t)(DF_META_ROW->backup_status >> 24);
    uint8_t ok;

    if (!df_check_write_counter()) {
        df_inc_write_counter();
        return true;
    }
    if (dirty_row > 31U) {
        return true;
    }

    {
        uint8_t saved = irq_disable_save();
        rom_df_row_op(dirty_row);
        (void)df_write_chunk_to_row(dirty_row, 0U, ABBY_DF_ROW_SIZE, (const void *)DF_BACKUP_ROW);
        ok = df_verify_bytes_match(dirty_row, 0U, ABBY_DF_ROW_SIZE, (const void *)DF_BACKUP_ROW);
        irq_restore(saved);
    }

    if (ok != 0U) {
        df_inc_write_counter();
        if ((uint8_t)(DF_META_ROW->backup_status >> 24) == 0xffU) {
            return (ok & 1U) != 0U;
        }
    }
    return false;
}

bool df_erase_and_prog_row(uint8_t rom_row, const uint8_t *row_buf)
{
    uint8_t ok;

    if (!df_can_write()) {
        return false;
    }
    (void)df_unlock_write();
    if (!df_recover_if_dirty()) {
        df_set_prog_busy();
        df_lock_write();
        return false;
    }

    rom_df_row_op(ABBY_DF_PRIME_ROW);
    (void)df_write_chunk_to_row(ABBY_DF_PRIME_ROW, 0U, ABBY_DF_ROW_SIZE, row_buf);
    if (!df_verify_bytes_match(ABBY_DF_PRIME_ROW, 0U, ABBY_DF_ROW_SIZE, row_buf)) {
        df_set_prog_busy();
        df_lock_write();
        return false;
    }

    (void)df_mark_backup_active(rom_row);
    ok = df_recover_if_dirty();
    if (!ok) {
        df_set_prog_busy();
    }
    df_lock_write();
    return ok;
}

bool df_write_bytes(uint16_t df_addr, const void *src, uint16_t len)
{
    const uint8_t *p = (const uint8_t *)src;
    uint8_t row = (uint8_t)(((df_addr >> 5) & 0xfeU));
    uint8_t off = (uint8_t)(df_addr & 0x3fU);

    if (!df_can_write()) {
        return false;
    }
    df_unlock_write();
    if (!df_recover_if_dirty()) {
        df_set_prog_busy();
        df_lock_write();
        return false;
    }

    while (len != 0U) {
        uint8_t chunk = (uint8_t)(ABBY_DF_ROW_SIZE - off);
        uint16_t row_addr = (uint16_t)(ABBY_DF_START | ((uint16_t)row << 5));
        uint8_t tail_off;
        uint8_t tail_len;

        if ((uint16_t)chunk > len) {
            chunk = (uint8_t)len;
        }

        /* Stage updated 64-byte row image into backup row 0x4380 (sub-row 0x1c) */
        rom_df_row_op(ABBY_DF_PRIME_ROW);

        (void)df_write_chunk_to_row(ABBY_DF_PRIME_ROW, 0U, off, (const void *)(uintptr_t)row_addr);
        if (!df_verify_bytes_match(ABBY_DF_PRIME_ROW, 0U, off, (const void *)(uintptr_t)row_addr)) {
            df_set_prog_busy();
            df_lock_write();
            return false;
        }

        (void)df_write_chunk_to_row(ABBY_DF_PRIME_ROW, off, chunk, p);
        if (!df_verify_bytes_match(ABBY_DF_PRIME_ROW, off, chunk, p)) {
            df_set_prog_busy();
            df_lock_write();
            return false;
        }

        tail_off = (uint8_t)(off + chunk);
        tail_len = (uint8_t)(ABBY_DF_ROW_SIZE - tail_off);
        (void)df_write_chunk_to_row(ABBY_DF_PRIME_ROW, tail_off, tail_len,
                                    (const void *)(uintptr_t)(row_addr + tail_off));
        if (!df_verify_bytes_match(ABBY_DF_PRIME_ROW, tail_off, tail_len,
                                   (const void *)(uintptr_t)(row_addr + tail_off))) {
            df_set_prog_busy();
            df_lock_write();
            return false;
        }

        /* Commit via dirty-row marker and atomic copy back to target row */
        (void)df_mark_backup_active(row);
        if (!df_recover_if_dirty()) {
            df_set_prog_busy();
            df_lock_write();
            return false;
        }

        len -= chunk;
        p += chunk;
        row += 2U;
        off = 0U;
    }

    df_lock_write();
    return true;
}

bool df_write_byte(uint16_t df_addr, uint8_t val)
{
    return df_write_bytes(df_addr, &val, 1U);
}

typedef struct {
    uint8_t  subclass;
    uint16_t addr;
    uint16_t total_len;
} df_subclass_entry_t;

static const df_subclass_entry_t g_df_subclasses[] = {
#if ABBY_HAS_DUAL_PROFILE
    /* Exact v0416 (Slim dual-profile bq27520-G4) subclass table (0x2c05..0x2d5c) */
    { 0x02U, 0x426dU, 10U },
    { 0x20U, 0x421fU,  6U },
    { 0x22U, 0x4225U, 10U },
    { 0x24U, 0x422fU, 13U },
    { 0x30U, 0x427eU, 37U },
    { 0x31U, 0x42a3U, 23U },
    { 0x38U, 0x4277U,  7U },
    { 0x39U, 0x42baU, 32U },
    { 0x40U, 0x423cU,  7U },
    { 0x44U, 0x4243U, 18U },
    { 0x50U, 0x407eU, 79U },
    { 0x51U, 0x4255U, 12U },
    { 0x52U, 0x4068U, 22U },
    { 0x53U, 0x40cdU, 47U },
    { 0x54U, 0x4176U, 47U },
    { 0x55U, 0x40fcU, 65U },
    { 0x56U, 0x41a5U, 65U },
    { 0x57U, 0x413dU, 19U },
    { 0x58U, 0x41e6U, 19U },
    { 0x59U, 0x4150U, 19U },
    { 0x5aU, 0x41f9U, 19U },
    { 0x5bU, 0x4300U, 128U },
    { 0x5cU, 0x4320U, 128U },
    { 0x5dU, 0x4340U, 128U },
    { 0x5eU, 0x4360U, 128U },
    { 0x68U, 0x4000U, 16U },
    { 0x69U, 0x4010U, 19U },
    { 0x6aU, 0x4023U, 50U },
    { 0x6bU, 0x4055U, 19U },
    { 0x6cU, 0x4163U, 19U },
    { 0x6dU, 0x420cU, 19U },
    { 0x70U, 0x4261U, 12U },
#else
    { 0x02U, 0x4255U, 10U },
    { 0x20U, 0x41f7U,  6U },
    { 0x22U, 0x41fdU, 10U },
    { 0x24U, 0x4207U, 13U },
    { 0x30U, 0x4271U, 37U },
    { 0x31U, 0x4296U, 23U },
    { 0x33U, 0x4260U, 10U },
    { 0x38U, 0x426aU,  7U },
    { 0x39U, 0x42adU, 64U },
    { 0x40U, 0x4214U,  7U },
    { 0x44U, 0x421bU, 18U },
    { 0x50U, 0x40a0U, 89U },
    { 0x51U, 0x422dU, 12U },
    { 0x52U, 0x408bU, 21U },
    { 0x53U, 0x40f9U, 84U },
    { 0x54U, 0x414dU, 80U },
    { 0x55U, 0x419dU, 30U },
    { 0x57U, 0x41d9U, 30U },
    { 0x5bU, 0x4300U, 32U },
    { 0x5dU, 0x4340U, 32U },
    { 0x68U, 0x4023U, 16U },
    { 0x69U, 0x4033U, 19U },
    { 0x6aU, 0x4046U, 50U },
    { 0x6bU, 0x4078U, 19U },
    { 0x6cU, 0x41bbU, 30U },
    { 0x70U, 0x4239U, 28U },
#endif
};

bool df_lookup_subclass_addr(uint8_t subclass, uint8_t block, uint16_t *out_addr, uint16_t *out_len)
{
    uint8_t i;

    if (subclass == 0x70U && ((g_std_cmd_regs.control_status & 0x4000U) != 0U)) {
        *out_len = 0U;
        return false;
    }

    for (i = 0U; i < ARRAY_SIZE(g_df_subclasses); i++) {
        if (g_df_subclasses[i].subclass == subclass) {
            uint16_t blk_count = (g_df_subclasses[i].total_len + 31U) >> 5;
            if ((uint16_t)(block + 1U) < blk_count) {
                *out_addr = (uint16_t)(g_df_subclasses[i].addr + ((uint16_t)block << 5));
                *out_len = 32U;
                return true;
            }
            if ((uint16_t)block < blk_count) {
                *out_addr = (uint16_t)(g_df_subclasses[i].addr + ((uint16_t)block << 5));
                *out_len = (uint16_t)(g_df_subclasses[i].total_len - ((uint16_t)block << 5));
                return true;
            }
            *out_len = 0U;
            return false;
        }
    }

    *out_len = 0U;
    return false;
}
