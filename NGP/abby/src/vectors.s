;
; Abby (PS Vita BIC / TI bq27520) CoolRISC-816 startup, vectors, ISRs, and RTOS switch
;

	.cpu  816
	.altregsyn  1
	.include "msc816.inc"

	.import boot_main
	.import boot_wake_handler
	.import _c816_init_data
	.import g_std_cmd_regs
	.import rom_enter_rom_mode
	.import rom_get_rom_version

; =============================================================================
; Interrupt & Boot Header Vector Table (0x0000..0x0014, 21 words)
; =============================================================================
	.section .vectors
	JUMP    _start                   ; 0x0000: Reset vector
	JUMP    isr_vec1_in1             ; 0x0001: Wakeup / IN1 IRQ
	JUMP    isr_vec2_cc_adc          ; 0x0002: ADC / Coulomb Counter / Timer IN2 IRQ
	JUMP    isr_vec3_timer_comm      ; 0x0003: Timer / Comm IN0 IRQ
	JUMP    boot_wake_handler        ; 0x0004: Wake / Hibernate check handler
	.dw22   0x155454                 ; 0x0005: TI IF hardware signature word
	.dw22   0x3fffff                 ; 0x0006
	.dw22   0x3fffff                 ; 0x0007
	.dw22   0x3fffff                 ; 0x0008
	.dw22   0x3fffff                 ; 0x0009
	.dw22   0x3fffff                 ; 0x000a
	.dw22   0x3fffff                 ; 0x000b
	.dw22   0x3fffff                 ; 0x000c
	.dw22   0x3fffff                 ; 0x000d
	.dw22   0x3fffff                 ; 0x000e
	.dw22   0x3fffff                 ; 0x000f
	.dw22   ABBY_HDR_FW_WORD         ; 0x0010: Firmware version marker (0x3f0413 / 0x3f0414)
	.dw22   0x33cb58                 ; 0x0011: TI static signature word
	.dw22   0x080082                 ; 0x0012: TI IF image header word
	.dw22   0x000000                 ; 0x0013: Zero trailer word 0
	.dw22   0x000000                 ; 0x0014: Zero trailer word 1

; =============================================================================
; Page-0 Shared Scheduler & ISR Globals (.page0_bss: placed in 0x0000..0x008f)
; Note: 0x0090..0x0097 is left reserved outside linker range for Mask ROM comm.
; =============================================================================
	.section .page0_bss
	.global g_sched_tcbs
	.global g_sched_cur_task
	.global g_sched_cur_task_lo
	.global g_sched_head_task
	.global g_sched_head_task_lo
	.global g_sched_num_tasks
	.global g_rtos_idle_pending
	.global g_power_mode_req
	.global g_sys_flags
	.global g_hw_ctrl_flags
	.global g_cc_adc_wdt_flags
	.global g_cc_hw_cfg
	.global g_cc_isr_sample_buf
	.global g_adc_sample_rdy
	.global g_adc_isr_accum
	.global g_adc_cc_irq_state

g_sched_tcbs:
	.space 12                        ; 4 x sched_tcb_t (sp_hi, sp_lo, flags)
g_sched_head_task:
	.space 1
g_sched_head_task_lo:
	.space 1
g_sched_cur_task:
	.space 1
g_sched_cur_task_lo:
	.space 1
g_sched_num_tasks:
	.space 1
g_rtos_idle_pending:
	.space 1
g_power_mode_req:
	.space 1
g_sys_flags:
	.space 1
g_hw_ctrl_flags:
	.space 1
g_cc_adc_wdt_flags:
	.space 1
g_cc_hw_cfg:
	.space 1
g_cc_isr_sample_buf:
	.space 4
g_adc_sample_rdy:
	.space 1
g_adc_isr_accum:
	.space 4
g_adc_cc_irq_state:
	.space 1

; =============================================================================
; Text: Reset Entry, RTOS Context Switch, ISRs, and Low-Level Helpers
; =============================================================================
	.text
	.global _start
	.type _start, #function
_start:
	MOVE    %stat, #0x00
	MOVE    %i3h, #0x04
	MOVE    %i3l, #0x00

	; v0416 (ROM v0802+): verify Mask ROM version >= 0x0802 before booting
	.if ABBY_HAS_ROM_V0802
	CALLS   rom_get_rom_version
	CMP     %r3, #0x08
	JNE     _rom_ver_fail
	CMP     %r2, #0x01
	JGT     _rom_ver_ok
_rom_ver_fail:
	CALLS   rom_enter_rom_mode
_rom_ver_ok:
	.endif

	; Zero page-0 and main BSS/RAM (0x0000..0x008f and 0x0098..0x029f)
	MOVE    %i0h, #0x00
	MOVE    %i0l, #0x00
	MOVE    %i1h, #0x00
	MOVE    %i1l, #0x90
	CALLS   _mem_zero_range

	MOVE    %i0h, #0x00
	MOVE    %i0l, #0x98
	MOVE    %i1h, #0x02
	MOVE    %i1l, #0xa0
	CALLS   _mem_zero_range

	; Initialize .page0_data and .data sections
	CALLS   _c816_init_data

_start_loop:
	CALLS   boot_main
	JUMP    _start_loop

; Zero [%i0 .. %i1)
_mem_zero_range:
	MOVE    %a, #0x00
	JUMP    _mem_zero_cmp
_mem_zero_step:
	MOVE    (%i0)+, %a
_mem_zero_cmp:
	CMP     %i0h, %i1h
	JLT     _mem_zero_step
	JGT     _mem_zero_done
	CMP     %i0l, %i1l
	JLT     _mem_zero_step
_mem_zero_done:
	RETS

; -----------------------------------------------------------------------------
; Hardware sleep / peripheral safe idle prep (before scheduler starts tasks)
; -----------------------------------------------------------------------------
	.global hw_enter_sleep_prep
	.type hw_enter_sleep_prep, #function
hw_enter_sleep_prep:
	MOVE    %i0l, #0x00
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x70)
	AND     %r3, #0x0f
	MOVE    (%i0, 0x70), %r3
	MOVE    %a, #0x00
	MOVE    (%i0, 0x71), %a
	MOVE    %r3, (%i0, 0x72)
	AND     %r3, #0x9f
	MOVE    (%i0, 0x72), %r3
	MOVE    %a, #0x00
	MOVE    (%i0, 0x40), %a
	MOVE    %a, g_cc_hw_cfg
	MOVE    (%i0, 0x30), %a
	MOVE    %i1h, #0x42
	MOVE    %i1l, #ABBY_DF_OP_CFG_LO
	MOVE    %r3, (%i1)
	AND     %r3, #0x08
	CMP     %r3, #0x00
	JEQ     _prep_no_cc_short
	MOVE    %a, #0x02
	MOVE    (%i0, 0x31), %a
_prep_no_cc_short:
	MOVE    %r3, (%i0, 0x91)
	AND     %r3, #0xe5
	MOVE    (%i0, 0x91), %r3
	MOVE    %a, #0xe5
	MOVE    (%i0, 0x90), %a
	MOVE    %a, #0xfb
	MOVE    (%i0, 0x93), %a
	MOVE    %a, #0xff
	MOVE    (%i0, 0x61), %a
	MOVE    %r3, (%i0, 0x60)
	AND     %r3, #0xfd
	MOVE    (%i0, 0x60), %r3
	AND     %stat, #0xfc
	MOVE    %i0l, #0x70
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x06)
	OR      %r3, #0x01
	MOVE    (%i0, 0x06), %r3
	MOVE    %r3, (%i1, 0x02)
	AND     %r3, #0x10
	CMP     %r3, #0x00
	JEQ     _prep_no_dir1
	MOVE    %r3, (%i0, 0x0c)
	OR      %r3, #0x10
	MOVE    (%i0, 0x0c), %r3
	JUMP    _prep_chk_bit2
_prep_no_dir1:
	MOVE    %r3, (%i1, 0x02)
	AND     %r3, #0x04
	CMP     %r3, #0x00
	JEQ     _prep_chk_bit2
	MOVE    %r3, (%i0, 0x0d)
	OR      %r3, #0x10
	MOVE    (%i0, 0x0d), %r3
_prep_chk_bit2:
	MOVE    %i0l, #0x70
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x08)
	OR      %r3, #0x02
	MOVE    (%i0, 0x08), %r3
	MOVE    %r3, (%i1, 0x02)
	AND     %r3, #0x20
	CMP     %r3, #0x00
	JEQ     _prep_no_dir2
	MOVE    %r3, (%i0, 0x0c)
	OR      %r3, #0x02
	MOVE    (%i0, 0x0c), %r3
	JUMP    _prep_done
_prep_no_dir2:
	MOVE    %r3, (%i1, 0x02)
	AND     %r3, #0x08
	CMP     %r3, #0x00
	JEQ     _prep_done
	MOVE    %r3, (%i0, 0x0d)
	OR      %r3, #0x02
	MOVE    (%i0, 0x0d), %r3
_prep_done:
	RETS

; -----------------------------------------------------------------------------
; Cooperative/Preemptive Scheduler Context Switch & Idle Loop
; -----------------------------------------------------------------------------
	.global sched_switch
	.type sched_switch, #function
sched_switch:
	MOVE    %a, g_sched_cur_task
	OR      %a, g_sched_cur_task_lo
	JZS     _sched_pick_head
	MOVE    %i0l, g_sched_cur_task_lo
	MOVE    %i0h, g_sched_cur_task
	MOVE    (%i0), %i3h
	MOVE    (%i0, 0x01), %i3l
_sched_pick_head:
	MOVE    %a, g_sched_head_task
	MOVE    g_sched_cur_task, %a
	MOVE    %a, g_sched_head_task_lo
	MOVE    g_sched_cur_task_lo, %a
	MOVE    %r2, #0x00
_sched_scan_loop:
	CMP     %r2, g_sched_num_tasks
	JGE     _sched_all_sleeping
	MOVE    %i0l, g_sched_cur_task_lo
	MOVE    %i0h, g_sched_cur_task
	MOVE    %r3, (%i0, 0x02)
	AND     %r3, #0x80
	CMP     %r3, #0x00
	JNE     _sched_run_task
	TSTPAT  %stat, #0x03
	MOVE    %r3, %a
	AND     %r3, (%i0, 0x02)
	CMP     %r3, #0x00
	JEQ     _sched_next_task
_sched_run_task:
	MOVE    %a, (%i0, 0x02)
	OR      %a, #0x80
	MOVE    (%i0, 0x02), %a
	MOVE    %i3h, (%i0)
	MOVE    %i3l, (%i0, 0x01)
	MOVE    %r3, (%i0, 0x02)
	AND     %r3, #0x20
	CMP     %r3, #0x00
	JEQ     _sched_restore_isr_frame
	MOVE    %i2h, (%i3)+
	MOVE    %i2l, (%i3)+
	MOVE    %iph, (%i3)+
	MOVE    %ipl, (%i3)+
	MOVE    %r3, (%i0, 0x02)
	AND     %r3, #0xdf
	MOVE    (%i0, 0x02), %r3
	AND     %r3, #0x40
	CMP     %r3, #0x00
	JNE     _sched_coop_ret
	OR      %stat, #0x20
_sched_coop_ret:
	RETS
_sched_restore_isr_frame:
	MOVE    %iph, (%i3)+
	MOVE    %ipl, (%i3)+
	PUSH
	MOVE    %r3, (%i3)+
	MOVE    %r2, (%i3)+
	MOVE    %r1, (%i3)+
	MOVE    %r0, (%i3)+
	MOVE    %i2h, (%i3)+
	MOVE    %i2l, (%i3)+
	MOVE    %i1h, (%i3)+
	MOVE    %i1l, (%i3)+
	MOVE    %i0h, (%i3)+
	MOVE    %i0l, (%i3)+
	MOVE    %iph, (%i3)+
	MOVE    %ipl, (%i3)+
	SHL     %a, (%i3)+
	MOVE    %a, (%i3)+
	RETI

_sched_next_task:
	MOVE    %r3, (%i0, 0x02)
	AND     %r3, #0x40
	CMP     %r3, #0x00
	JNE     _sched_adv_tcb
	MOVE    %i3h, (%i0)
	MOVE    %i3l, (%i0, 0x01)
_sched_adv_tcb:
	MOVE    %a, g_sched_cur_task_lo
	ADD     %a, #0x03
	MOVE    g_sched_cur_task_lo, %a
	INCC    %a, g_sched_cur_task
	MOVE    g_sched_cur_task, %a
	INC     %r2
	CMP     %r2, g_sched_num_tasks
	JLT     _sched_scan_loop

_sched_all_sleeping:
	MOVE    g_sched_cur_task, #0x00
	MOVE    g_sched_cur_task_lo, #0x00
	DEC     %r3, g_power_mode_req
	CMP     %r3, #0x01
	JGT     _sched_halt_wait
	MOVE    %r3, #0x08
	MOVE    %a, g_power_mode_req
	CMP     %a, #0x01
	JNE     _sched_set_clk
	MOVE    %r3, #0x0a
_sched_set_clk:
	MOVE    %i0l, #0x50
	MOVE    %i0h, #0x80
	MOVE    (%i0), %r3
_sched_halt_wait:
	OR      %stat, #0x20
	HALT
_sched_wait_dis:
	AND     %stat, #0xdf
	TSTB    %stat, #5
	JZC     _sched_wait_dis
	JUMP    _sched_pick_head

; -----------------------------------------------------------------------------
; Yield / Requeue Current Task
; -----------------------------------------------------------------------------
	.global sched_yield
	.type sched_yield, #function
sched_yield:
	AND     %stat, #0xdf
	TSTB    %stat, #5
	JZC     sched_yield
	MOVE    %i0l, g_sched_cur_task_lo
	MOVE    %i0h, g_sched_cur_task
	MOVE    %r3, (%i0, 0x02)
	AND     %r3, #0x7f
	OR      %a, #0x20
	MOVE    (%i0, 0x02), %a
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph
	MOVE    -(%i3), %i2l
	MOVE    -(%i3), %i2h
	JUMP    sched_switch

	.global sched_requeue_current
	.type sched_requeue_current, #function
sched_requeue_current:
	MOVE    %i0l, g_sched_cur_task_lo
	MOVE    %i0h, g_sched_cur_task
	MOVE    %a, (%i0, 0x02)
	OR      %a, #0x20
	MOVE    (%i0, 0x02), %a
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph
	MOVE    -(%i3), %i2l
	MOVE    -(%i3), %i2h
	JUMP    sched_switch

; -----------------------------------------------------------------------------
; Interrupt Service Routines
; -----------------------------------------------------------------------------
isr_vec3_timer_comm:
	MOVE    -(%i3), %a
	MOVE    %a, %a
	SFLAG
	MOVE    -(%i3), %a
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph
	MOVE    -(%i3), %i0l
	MOVE    -(%i3), %i0h
	MOVE    -(%i3), %i1l
	MOVE    -(%i3), %i1h
	MOVE    -(%i3), %i2l
	MOVE    -(%i3), %i2h
	MOVE    -(%i3), %r0
	MOVE    -(%i3), %r1
	MOVE    -(%i3), %r2
	MOVE    -(%i3), %r3
	POP
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph

	MOVE    %i0l, #0x10
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x03)         ; SFR_WAKE_STAT (0x8013)
	AND     %r3, #0x80
	CMP     %r3, #0x00
	JEQ     _isr3_chk_i2c_busy
	MOVE    %r3, (%i0, 0x04)
	OR      %r3, #0x80
	MOVE    (%i0, 0x04), %r3
	MOVE    %r3, (%i0, 0x04)
	AND     %r3, #0x7f
	MOVE    (%i0, 0x04), %r3
_isr3_chk_i2c_busy:
	MOVE    %i0l, #0x20
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x03)         ; SFR_I2C_BUSY (0x8023)
	AND     %r3, #0x80
	CMP     %r3, #0x00
	JEQ     _isr3_wake_comm
	MOVE    %i0l, #0x70
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x09)
	AND     %r3, #0xfd
	MOVE    (%i0, 0x09), %r3
	MOVE    g_rtos_idle_pending, #0xff
_isr3_wake_comm:
	MOVE    %i0h, #HIWORD(g_sched_tcbs)
	MOVE    %i0l, #LOWORD(g_sched_tcbs)
	MOVE    %a, (%i0, 0x02)          ; task 0 flags
	OR      %a, #0x80
	MOVE    (%i0, 0x02), %a
	JUMP    sched_switch

isr_vec2_cc_adc:
	MOVE    -(%i3), %a
	MOVE    %a, %a
	SFLAG
	MOVE    -(%i3), %a
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph
	MOVE    -(%i3), %i0l
	MOVE    -(%i3), %i0h
	MOVE    -(%i3), %i1l
	MOVE    -(%i3), %i1h
	MOVE    -(%i3), %i2l
	MOVE    -(%i3), %i2h
	MOVE    -(%i3), %r0
	MOVE    -(%i3), %r1
	MOVE    -(%i3), %r2
	MOVE    -(%i3), %r3
	POP
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph

	MOVE    %i0l, #0x90
	MOVE    %i0h, #0x80
	MOVE    %r2, (%i0)               ; SFR_IRQ_ACK
	AND     %a, #0x04
	MOVE    %r3, %a
	CMP     %r3, #0x00
	JEQ     _isr2_chk_adc
	MOVE    %a, #0xfb
	MOVE    (%i0), %a                ; Ack timer IRQ
_isr2_chk_adc:
	MOVE    %r3, (%i0, 0x01)         ; SFR_IRQ_EN
	AND     %r2, %r3
	AND     %a, #0x08
	MOVE    %r3, %a
	CMP     %r3, #0x00
	JEQ     _isr2_chk_cc

	; Handle ADC conversion result
	MOVE    %a, #0xf7
	MOVE    (%i0), %a                ; Ack ADC IRQ
	MOVE    %i0l, #0x40
	MOVE    %i0h, #0x80
	MOVE    %r0, (%i0, 0x02)         ; SFR_ADC_DATA_L
	MOVE    %r1, (%i0, 0x01)         ; SFR_ADC_DATA_H
	MOVE    g_cc_isr_sample_buf, %r1
	MOVE    g_cc_isr_sample_buf + 1, %r0
	MOVE    %r3, (%i0)
	AND     %r3, #0x01
	CMP     %r3, #0x00
	JEQ     _isr2_adc_store_aux
	MOVE    %r3, g_hw_ctrl_flags
	AND     %r3, #0x40
	CMP     %r3, #0x00
	JEQ     _isr2_adc_chk_cal
_isr2_adc_store_aux:
	MOVE    g_cc_isr_sample_buf + 2, %r1
	MOVE    g_cc_isr_sample_buf + 3, %r0
_isr2_adc_chk_cal:
	MOVE    %r3, g_hw_ctrl_flags
	AND     %r3, #0x80
	CMP     %r3, #0x00
	JEQ     _isr2_adc_wake_mon
	MOVE    %r3, g_hw_ctrl_flags
	AND     %r3, #0x40
	MOVE    %i0h, #HIWORD(g_sched_tcbs)
	MOVE    %i0l, #LOWORD(g_sched_tcbs)
	CMP     %r3, #0x00
	JEQ     _isr2_adc_wake_t3
	MOVE    %a, (%i0, 0x08)          ; task 2 flags
	OR      %a, #0x80
	MOVE    (%i0, 0x08), %a
	JUMP    _isr2_chk_cc
_isr2_adc_wake_t3:
	MOVE    %a, (%i0, 0x0b)          ; task 3 flags
	OR      %a, #0x80
	MOVE    (%i0, 0x0b), %a
	JUMP    _isr2_chk_cc
_isr2_adc_wake_mon:
	MOVE    %i0h, #HIWORD(g_sched_tcbs)
	MOVE    %i0l, #LOWORD(g_sched_tcbs)
	MOVE    %a, (%i0, 0x08)          ; task 2 flags
	OR      %a, #0x80
	MOVE    (%i0, 0x08), %a
	MOVE    %i0l, #0x90
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x01)
	AND     %r3, #0xf7
	MOVE    (%i0, 0x01), %r3
	AND     %stat, #0xef
	JUMP    sched_switch

_isr2_chk_cc:
	TSTB    %r2, #4
	MOVE    %r3, %a
	CMP     %r3, #0x00
	JEQ     _isr2_chk_timer
	MOVE    g_adc_sample_rdy, #0x00
	MOVE    g_adc_isr_accum, #0x00
	MOVE    g_adc_isr_accum + 1, #0x00
	MOVE    g_adc_isr_accum + 2, #0x00
	MOVE    %i0l, #0x30
	MOVE    %i0h, #0x80
	MOVE    %a, (%i0, 0x02)          ; SFR_CC_DATA_H
	MOVE    g_adc_sample_rdy, %a
	MOVE    %a, (%i0, 0x03)          ; SFR_CC_DATA_L
	MOVE    g_adc_isr_accum, %a
	MOVE    %r3, (%i0)
	AND     %r3, #0x7f
	MOVE    (%i0), %r3
	MOVE    %a, g_adc_cc_irq_state
	JZS     _isr2_cc_wake
	MOVE    %r3, g_adc_cc_irq_state
	OR      %r3, g_cc_hw_cfg
	MOVE    (%i0), %r3
	MOVE    g_adc_cc_irq_state, #0x00
_isr2_cc_wake:
	MOVE    %r3, g_hw_ctrl_flags
	AND     %r3, #0x40
	MOVE    %i0h, #HIWORD(g_sched_tcbs)
	MOVE    %i0l, #LOWORD(g_sched_tcbs)
	CMP     %r3, #0x00
	JEQ     _isr2_cc_wake_t2
	MOVE    %a, (%i0, 0x05)          ; task 1 flags
	OR      %a, #0x80
	MOVE    (%i0, 0x05), %a
	JUMP    _isr2_cc_ack
_isr2_cc_wake_t2:
	MOVE    %a, (%i0, 0x08)          ; task 2 flags
	OR      %a, #0x80
	MOVE    (%i0, 0x08), %a
_isr2_cc_ack:
	MOVE    %i0l, #0x90
	MOVE    %i0h, #0x80
	MOVE    %r3, (%i0, 0x01)
	AND     %r3, #0xef
	MOVE    (%i0, 0x01), %r3
	MOVE    %a, #0xef
	MOVE    (%i0), %a
	MOVE    %r3, g_hw_ctrl_flags
	AND     %r3, #0x80
	CMP     %r3, #0x00
	JNE     _isr2_chk_timer
	AND     %stat, #0xef
	JUMP    sched_switch

_isr2_chk_timer:
	AND     %r2, #0x04
	MOVE    %r3, %r2
	CMP     %r3, #0x00
	JEQ     _isr2_reti
	MOVE    %r3, g_hw_ctrl_flags
	AND     %r3, #0x40
	CMP     %r3, #0x00
	JEQ     _isr2_reti
	MOVE    %i0h, #HIWORD(g_std_cmd_regs)
	MOVE    %i0l, #LOWORD(g_std_cmd_regs)
	MOVE    %a, (%i0, 0x21)
	OR      %a, (%i0, 0x22)
	JZS     _isr2_reti
	DEC     %a, (%i0, 0x22)
	MOVE    (%i0, 0x22), %a
	DECC    %a, (%i0, 0x21)
	MOVE    (%i0, 0x21), %a
	MOVE    %a, (%i0, 0x21)
	OR      %a, (%i0, 0x22)
	JZC     _isr2_reti
	MOVE    %r3, (%i0, 0x06)
	AND     %r3, #0x40
	MOVE    %r2, (%i0, 0x07)
	AND     %r2, #0x43
	OR      %a, %r3, %r2
	JZC     _isr2_reti
	MOVE    %i0h, #HIWORD(g_sched_tcbs)
	MOVE    %i0l, #LOWORD(g_sched_tcbs)
	MOVE    %a, (%i0, 0x05)
	OR      %a, #0x80
	MOVE    (%i0, 0x05), %a
_isr2_reti:
	AND     %stat, #0xef
	MOVE    %iph, (%i3)+
	MOVE    %ipl, (%i3)+
	PUSH
	MOVE    %r3, (%i3)+
	MOVE    %r2, (%i3)+
	MOVE    %r1, (%i3)+
	MOVE    %r0, (%i3)+
	MOVE    %i2h, (%i3)+
	MOVE    %i2l, (%i3)+
	MOVE    %i1h, (%i3)+
	MOVE    %i1l, (%i3)+
	MOVE    %i0h, (%i3)+
	MOVE    %i0l, (%i3)+
	MOVE    %iph, (%i3)+
	MOVE    %ipl, (%i3)+
	SHL     %a, (%i3)+
	MOVE    %a, (%i3)+
	RETI

isr_vec1_in1:
	MOVE    -(%i3), %a
	MOVE    %a, %a
	SFLAG
	MOVE    -(%i3), %a
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph
	MOVE    -(%i3), %i0l
	MOVE    -(%i3), %i0h
	MOVE    -(%i3), %i1l
	MOVE    -(%i3), %i1h
	MOVE    -(%i3), %i2l
	MOVE    -(%i3), %i2h
	MOVE    -(%i3), %r0
	MOVE    -(%i3), %r1
	MOVE    -(%i3), %r2
	MOVE    -(%i3), %r3
	POP
	MOVE    -(%i3), %ipl
	MOVE    -(%i3), %iph
	AND     %stat, #0xf7
	MOVE    %iph, (%i3)+
	MOVE    %ipl, (%i3)+
	PUSH
	MOVE    %r3, (%i3)+
	MOVE    %r2, (%i3)+
	MOVE    %r1, (%i3)+
	MOVE    %r0, (%i3)+
	MOVE    %i2h, (%i3)+
	MOVE    %i2l, (%i3)+
	MOVE    %i1h, (%i3)+
	MOVE    %i1l, (%i3)+
	MOVE    %i0h, (%i3)+
	MOVE    %i0l, (%i3)+
	MOVE    %iph, (%i3)+
	MOVE    %ipl, (%i3)+
	SHL     %a, (%i3)+
	MOVE    %a, (%i3)+
	RETI

; -----------------------------------------------------------------------------
; Atomic Status Register Primitives for Pure C Code
; -----------------------------------------------------------------------------
	.global irq_disable_save
	.type irq_disable_save, #function
irq_disable_save:
	TSTB    %stat, #5
	MOVE    %r2, %a
_irq_dis_loop:
	AND     %stat, #0xdf
	TSTB    %stat, #5
	JZC     _irq_dis_loop
	MOVE    %r3, #0x00
	RETS

	.global irq_restore
	.type irq_restore, #function
irq_restore:
	OR      %stat, %r3
	RETS

	.global hw_init_stat_boot
	.type hw_init_stat_boot, #function
hw_init_stat_boot:
	OR      %stat, #0x80
	AND     %stat, #0xbf
	RETS

	.global hw_test_clear_stat_bit2
	.type hw_test_clear_stat_bit2, #function
hw_test_clear_stat_bit2:
	AND     %stat, #0xfb
	TSTB    %stat, #2
	MOVE    %r2, %a
	MOVE    %r3, #0x00
	RETS

	.global hw_clear_int_mask_bits
	.type hw_clear_int_mask_bits, #function
hw_clear_int_mask_bits:
	AND     %stat, #0xa3
	RETS

	.global hw_pop_hw_stack
	.type hw_pop_hw_stack, #function
hw_pop_hw_stack:
	POP
	POP
	POP
	POP
	POP
	POP
	POP
	POP
	RETS
