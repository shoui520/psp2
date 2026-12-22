#include "config.h"
#include "dataflash.h"
#include "gauge.h"
#include "i2c.h"
#include "rom_api.h"
#include "scheduler.h"
#include "sfr.h"

/*
 * Startup, cooperative RTOS task creation, hardware idle/sleep control,
 * mutex synchronization, and interrupt-safe atomic utilities.
 */

/* Page-0 and startup variables initialized from DF/trim */
volatile uint8_t  g_reset_reason_flags;
volatile uint16_t g_rom_hw_rev;
#if ABBY_HAS_ROM_V0802
volatile uint16_t g_rom_ver;
#endif
volatile uint16_t g_adc_vcell_trim[3];
volatile uint8_t  g_cal_mode_state;
volatile uint8_t  g_batt_removed_flag;
volatile uint8_t  g_gauge_load_mode_init = 0x01U;

typedef struct __attribute__((packed)) {
    uint8_t  locked;
    struct __attribute__((packed)) {
        volatile sched_tcb_t *tcb;
        uint8_t mode_flags;
    } waiters[2];
} rtos_mutex_t;

static rtos_mutex_t g_df_mutex;

void boot_main(void)
{
    uint16_t hw_lo;
    uint16_t hw_hi;

    g_sched_cur_task = NULL;
    g_rtos_idle_pending = 0U;
    g_gauge_load_mode_init = DF_IMG->page0_init;

#if ABBY_HAS_ROM_V0802
    /* Record Mask ROM version (0x8021) for Control(0x0006) readback */
    g_rom_ver = rom_get_rom_version();
#endif

    /* Read factory HW option/trim word 0x3e (big-endian storage in g_rom_hw_rev) */
    hw_lo = rom_read_trim_word(0x3eU);
    hw_hi = rom_read_trim_word(0x3eU);
    g_rom_hw_rev = (uint16_t)(((hw_hi & 0xff00U)) | (hw_lo & 0x00ffU));

    /* Apply clock trim and power/CC initial hardware configuration */
    SFR_CLK_TRIM = DF_OP_CFG->i2c_cfg;
    rtos_mutex_init_default();

    g_cc_hw_cfg |= 0x80U;
    g_hw_ctrl_flags = 0x40U;

    /* Run Data Flash dirty-row recovery check before starting tasks */
    df_write_bytes(0x0000U, NULL, 0U);
    SFR_CLK_CTRL = 0x0bU;

    /* Set initial BAT_GD polarity from OpConfig bit 2 (0x4215 bit 2) */
    if ((DF_OP_CFG->op_cfg & 0x0004U) != 0U) {
        SFR_GPIO_OUT0 &= (uint8_t)~GPIO_BIT_BAT_GD;
    } else {
        SFR_GPIO_OUT0 |= GPIO_BIT_BAT_GD;
    }

    hw_init_stat_boot();
    sched_start_normal_tasks();
}

void sched_start_normal_tasks(void)
{
    df_task_desc_t descs[4];

    g_hw_ctrl_flags &= (uint8_t)~0xc0U;

    descs[0].entry     = (uint16_t)(uintptr_t)&comm_main_task;
    descs[1].entry     = (uint16_t)(uintptr_t)&batt_detect_idle_task;
    descs[2].entry     = (uint16_t)(uintptr_t)&monitor_main_task;
    descs[3].entry     = (uint16_t)(uintptr_t)&gauge_main_task;

#if ABBY_HAS_DUAL_PROFILE
    /* v0416 removes task_table[7] from Data Flash and hardcodes stack/flags */
    descs[0].stack_top = 0x0400U;
    descs[0].flags     = 0xe0U;
    descs[1].stack_top = 0x0367U;
    descs[1].flags     = 0xa2U;
    descs[2].stack_top = 0x034fU;
    descs[2].flags     = 0xa1U;
    descs[3].stack_top = 0x0302U;
    descs[3].flags     = 0xa0U;
#else
    descs[0].stack_top = DF_TASK_TABLE[0].stack_top;
    descs[0].flags     = DF_TASK_TABLE[0].flags;
    descs[1].stack_top = DF_TASK_TABLE[1].stack_top;
    descs[1].flags     = DF_TASK_TABLE[1].flags;
    descs[2].stack_top = DF_TASK_TABLE[2].stack_top;
    descs[2].flags     = DF_TASK_TABLE[2].flags;
    descs[3].stack_top = DF_TASK_TABLE[3].stack_top;
    descs[3].flags     = DF_TASK_TABLE[3].flags;
#endif

    sched_start_tasks(descs, 4U);
}

void sched_start_cal_tasks(void)
{
    df_task_desc_t descs[3];

    g_hw_ctrl_flags |= 0xc0U;

    descs[0].entry     = (uint16_t)(uintptr_t)&cal_comm_task;
    descs[1].entry     = (uint16_t)(uintptr_t)&cal_load_v_trim;
    descs[2].entry     = (uint16_t)(uintptr_t)&cal_irq_task_entry;

#if ABBY_HAS_DUAL_PROFILE
    descs[0].stack_top = 0x0400U;
    descs[0].flags     = 0xe0U;
    descs[1].stack_top = 0x0367U;
    descs[1].flags     = 0xa0U;
    descs[2].stack_top = 0x0325U;
    descs[2].flags     = 0xa0U;
#else
    descs[0].stack_top = DF_TASK_TABLE[4].stack_top;
    descs[0].flags     = DF_TASK_TABLE[4].flags;
    descs[1].stack_top = DF_TASK_TABLE[5].stack_top;
    descs[1].flags     = DF_TASK_TABLE[5].flags;
    descs[2].stack_top = DF_TASK_TABLE[6].stack_top;
    descs[2].flags     = DF_TASK_TABLE[6].flags;
#endif

    sched_start_tasks(descs, 3U);
}

void sched_restart_gauge_task(uint16_t entry, uint8_t mode_flags)
{
    df_task_desc_t desc;

    (void)irq_disable_save();
    g_reset_reason_flags = (g_reset_reason_flags & 0x50U) | mode_flags;
    g_power_mode_req &= 0xf4U;

    desc.entry     = entry;
#if ABBY_HAS_DUAL_PROFILE
    desc.stack_top = 0x0302U;
    desc.flags     = 0xa0U;
#else
    desc.stack_top = DF_TASK_TABLE[3].stack_top;
    desc.flags     = DF_TASK_TABLE[3].flags;
#endif
    sched_init_tcb(TASK_GAUGE, entry, &desc);

    g_sched_cur_task = NULL;
    sched_switch();
}

void sched_init_tcb(uint8_t task_idx, uint16_t entry, const void *desc_ptr)
{
    const df_task_desc_t *desc = (const df_task_desc_t *)desc_ptr;
    uint16_t stack_top = desc->stack_top;

    /* Cooperative context frame expects return PC at [stack_top - 2] and saved %i2 above it */
    write_be16((void *)(uintptr_t)(stack_top - 2U), entry);
    g_sched_tcbs[task_idx].sp = (uint16_t)(stack_top - 4U);
    g_sched_tcbs[task_idx].flags = desc->flags;
}

void sched_start_tasks(const void *descs_ptr, uint8_t count)
{
    const df_task_desc_t *descs = (const df_task_desc_t *)descs_ptr;
    uint8_t i;

    (void)irq_disable_save();
    hw_enter_sleep_prep();

    g_power_mode_req = 0U;
    g_sched_head_task = &g_sched_tcbs[0];
    g_sched_num_tasks = count;

    for (i = 0U; i < count; i++) {
        sched_init_tcb(i, descs[i].entry, &descs[i]);
    }

    g_sched_cur_task = NULL;
    sched_switch();
}

void boot_wake_handler(void)
{
    if (!hw_test_clear_stat_bit2()) {
        sched_yield();
    }
    if (g_sleep_wake_state != 0U) {
        /* Handled on wake when removal/debounce timer is active */
        monitor_clear_sleep();
    }
    if (g_power_mode_req == 1U) {
        if (DF_POWER->raw[11] != 0U) {
            g_sleep_wake_state = 0U;
        } else {
            g_std_cmd_regs.control_status &= (uint16_t)~0x0020U;
        }
        g_power_mode_req = 0U;
    }
}

void cc_cal_short_disable(void)
{
    uint8_t saved = irq_disable_save();
    (void)saved;
    SFR_CC_MODE &= (uint8_t)~CC_MODE_CAL_SHORT;
    irq_restore(0x20U);
}

void cc_cal_short_clear_mode(void)
{
    SFR_CC_MODE &= (uint8_t)~CC_MODE_CAL_SHORT;
}

void hw_enter_safe_idle(void)
{
    (void)irq_disable_save();
    hw_clear_int_mask_bits();
    SFR_IRQ_EN &= 0x38U;
    SFR_SYS_CTRL = 0x01U;
    cc_cal_short_clear_mode();
    SFR_ADC_CTRL = ADC_MUX_OFF;
    SFR_CC_CTRL = g_cc_hw_cfg;
    SFR_IRQ_ACK = 0x00U;
    g_ext_cmd_buf.std_regs_csum = std_regs_calc_checksum();
    hw_pop_hw_stack();
}

void atomic_write_u16(volatile uint16_t *ptr, uint16_t val)
{
    uint8_t saved = irq_disable_save();
    *ptr = val;
    irq_restore(saved);
}

uint16_t atomic_read_u16(const volatile uint16_t *ptr)
{
    uint8_t saved = irq_disable_save();
    uint16_t v = *ptr;
    irq_restore(saved);
    return v;
}

void atomic_or_u8(volatile uint8_t *ptr, uint8_t mask)
{
    uint8_t saved = irq_disable_save();
    *ptr |= mask;
    irq_restore(saved);
}

void atomic_and_u8(volatile uint8_t *ptr, uint8_t mask)
{
    uint8_t saved = irq_disable_save();
    *ptr &= (uint8_t)~mask;
    irq_restore(saved);
}

void atomic_add_delta_u16(volatile uint16_t *acc_ptr, uint16_t new_val)
{
    uint8_t saved = irq_disable_save();
    uint16_t old_val = *acc_ptr;
    g_ext_cmd_buf.std_regs_csum += (uint16_t)(new_val - old_val);
    *acc_ptr = new_val;
    irq_restore(saved);
}

uint16_t std_regs_calc_checksum(void)
{
    const uint16_t *words = (const uint16_t *)&g_std_cmd_regs;
    uint16_t sum = 0U;
    int8_t i;

    comm_irq_disable_mask((g_sys_flags & 0x10U) ? 0x80U : 0x40U);
    for (i = 27; i >= 0; i--) {
        sum += words[i];
    }
    sum -= g_std_cmd_regs.control_status;
    sum -= g_std_cmd_regs.flags;
    comm_irq_enable_mask((g_sys_flags & 0x10U) ? 0x80U : 0x40U);
    return sum;
}

void mem_zero_u8(void *dst, uint8_t len)
{
    uint8_t *p = (uint8_t *)dst;
    while (len-- != 0U) {
        *p++ = 0U;
    }
}

void rtos_mutex_init_default(void)
{
    rtos_mutex_init(&g_df_mutex, 3U);
}

void rtos_mutex_lock_default(void)
{
    rtos_mutex_lock(&g_df_mutex, 3U);
}

void rtos_mutex_unlock_default(void)
{
    rtos_mutex_unlock(&g_df_mutex, 3U);
}

void rtos_mutex_init(void *mutex_ptr, uint8_t slots)
{
    rtos_mutex_t *m = (rtos_mutex_t *)mutex_ptr;
    uint8_t i;

    m->locked = 0U;
    for (i = 0U; i + 1U < slots; i++) {
        m->waiters[i].tcb = NULL;
    }
}

void rtos_mutex_lock(void *mutex_ptr, uint8_t slots)
{
    rtos_mutex_t *m = (rtos_mutex_t *)mutex_ptr;
    uint8_t saved = irq_disable_save();

    if (m->locked != 0U) {
        uint8_t i;
        for (i = 0U; i + 1U < slots; i++) {
            if (m->waiters[i].tcb == NULL) {
                m->waiters[i].tcb = g_sched_cur_task;
                m->waiters[i].mode_flags = g_sched_cur_task->flags;
                break;
            }
        }
        irq_restore(saved);
        g_sched_cur_task->flags &= (uint8_t)~0x03U;
        sched_yield();
        saved = irq_disable_save();
    }
    m->locked = 1U;
    irq_restore(saved);
}

void rtos_mutex_unlock(void *mutex_ptr, uint8_t slots)
{
    rtos_mutex_t *m = (rtos_mutex_t *)mutex_ptr;
    uint8_t saved = irq_disable_save();

    if (m->waiters[0].tcb != NULL) {
        volatile sched_tcb_t *w = m->waiters[0].tcb;
        uint8_t i;

        w->flags |= (uint8_t)((m->waiters[0].mode_flags & 0x03U) | SCHED_FLAG_READY);
        for (i = 0U; i + 2U < slots; i++) {
            m->waiters[i] = m->waiters[i + 1U];
        }
        m->waiters[slots - 2U].tcb = NULL;
        sched_requeue_current();
    } else {
        m->locked = 0U;
    }
    irq_restore(saved);
}

void comm_irq_disable_mask(uint8_t mask)
{
    uint8_t saved = irq_disable_save();
    SFR_IRQ_EN &= (uint8_t)~mask;
    irq_restore(saved);
}

void comm_irq_enable_mask(uint8_t mask)
{
    uint8_t saved = irq_disable_save();
    SFR_IRQ_EN |= mask;
    irq_restore(saved);
}

void sched_wake_task(uint8_t task_idx)
{
    atomic_or_u8(&g_sched_tcbs[task_idx].flags, SCHED_FLAG_READY);
}

void sched_suspend_task(uint8_t task_idx)
{
    atomic_and_u8(&g_sched_tcbs[task_idx].flags, SCHED_FLAG_READY);
}
