#ifndef ABBY_SCHEDULER_H
#define ABBY_SCHEDULER_H

#include "types.h"

/*
 * Cooperative/preemptive 4-task RTOS primitives and shared ISR/boot globals.
 */
#define SCHED_MAX_TASKS     4U

#define SCHED_FLAG_READY    BIT8(7)  /* 0x80: task runnable */
#define SCHED_FLAG_INACTIVE BIT8(6)  /* 0x40: task disabled/suspended */
#define SCHED_FLAG_COOP     BIT8(5)  /* 0x20: saved via sched_yield (not ISR) */
#define SCHED_MODE_MASK     0x03U    /* Low 2 bits match %stat mode mask */

typedef struct __attribute__((packed)) {
    uint16_t sp;
    uint8_t  flags;
} sched_tcb_t; /* 3 bytes */

/* Shared Page-0 scheduler, power, ISR, and hardware state */
extern volatile sched_tcb_t  g_sched_tcbs[SCHED_MAX_TASKS];
extern volatile sched_tcb_t *g_sched_cur_task;
extern volatile sched_tcb_t *g_sched_head_task;
extern volatile uint8_t      g_sched_num_tasks;
extern volatile uint8_t      g_rtos_idle_pending;
extern volatile uint8_t      g_power_mode_req;
extern volatile uint8_t      g_sys_flags;
extern volatile uint8_t      g_reset_reason_flags;
extern volatile uint8_t      g_hw_ctrl_flags;
extern volatile uint8_t      g_cc_adc_wdt_flags;
extern volatile uint8_t      g_cc_hw_cfg;
extern volatile uint8_t      g_cc_isr_sample_buf[4];
extern volatile uint8_t      g_adc_sample_rdy;
extern volatile uint8_t      g_adc_isr_accum[4];
extern volatile uint16_t     g_rom_hw_rev;
#if ABBY_HAS_ROM_V0802
extern volatile uint16_t     g_rom_ver;
#endif
extern volatile uint16_t     g_adc_vcell_trim[3];
extern volatile uint8_t      g_cal_mode_state;
extern volatile uint8_t      g_batt_removed_flag;
extern volatile uint8_t      g_adc_cc_irq_state;
extern volatile uint8_t      g_gauge_load_mode_init;

/* Task indices */
#define TASK_COMM           0U
#define TASK_BATT_DETECT    1U
#define TASK_MONITOR        2U
#define TASK_GAUGE          3U

/* Assembly runtime primitives (src/vectors.s) */
void     sched_switch(void);
void     sched_yield(void);
void     sched_requeue_current(void);
void     hw_enter_sleep_prep(void);
uint8_t  irq_disable_save(void);
void     irq_restore(uint8_t saved_stat);
void     hw_init_stat_boot(void);
bool     hw_test_clear_stat_bit2(void);
void     hw_clear_int_mask_bits(void);
void     hw_pop_hw_stack(void);

/* Boot & atomic helper routines (src/boot.c) */
void     boot_main(void);
void     boot_wake_handler(void);
void     sched_start_normal_tasks(void);
void     sched_start_cal_tasks(void);
void     sched_restart_gauge_task(uint16_t entry, uint8_t mode_flags);
void     sched_init_tcb(uint8_t task_idx, uint16_t entry, const void *desc_ptr);
void     sched_start_tasks(const void *descs, uint8_t count);
void     sched_wake_task(uint8_t task_idx);
void     sched_suspend_task(uint8_t task_idx);
void     cc_cal_short_disable(void);
void     cc_cal_short_clear_mode(void);
void     hw_enter_safe_idle(void);
void     comm_irq_enable_mask(uint8_t mask);
void     comm_irq_disable_mask(uint8_t mask);
uint16_t std_regs_calc_checksum(void);
void     mem_zero_u8(void *dst, uint8_t len);

/* RTOS mutex primitives (src/boot.c) */
void     rtos_mutex_init_default(void);
void     rtos_mutex_lock_default(void);
void     rtos_mutex_unlock_default(void);
void     rtos_mutex_init(void *mutex, uint8_t slots);
void     rtos_mutex_lock(void *mutex, uint8_t slots);
void     rtos_mutex_unlock(void *mutex, uint8_t slots);

/* Interrupt-safe flag/accumulator helpers (src/boot.c) */
void     atomic_write_u16(volatile uint16_t *ptr, uint16_t val);
uint16_t atomic_read_u16(const volatile uint16_t *ptr);
void     atomic_or_u8(volatile uint8_t *ptr, uint8_t mask);
void     atomic_and_u8(volatile uint8_t *ptr, uint8_t mask);
void     atomic_add_delta_u16(volatile uint16_t *acc_ptr, uint16_t new_val);

#endif /* ABBY_SCHEDULER_H */
