/*
 * Stack guard and failure handlers for GCC static libraries (libsas, libpvf, libSceFt2)
 * linked into SafeMode (matches Sony's os0:ue/safemode.self).
 */
	.syntax	unified
	.thumb

	.text
	.balign	2
	.global	sceSasAsStackChkFail
	.type	sceSasAsStackChkFail, %function
	.thumb_func
sceSasAsStackChkFail:
	bkpt	0x81
	nop
	.size	sceSasAsStackChkFail, . - sceSasAsStackChkFail

	.balign	2
	.global	safemode_pvf_stack_chk_fail
	.type	safemode_pvf_stack_chk_fail, %function
	.thumb_func
safemode_pvf_stack_chk_fail:
	bkpt	0x81
	nop
	.size	safemode_pvf_stack_chk_fail, . - safemode_pvf_stack_chk_fail

	.balign	2
	.global	safemode_pvf_stack_chk_fail_tail
	.type	safemode_pvf_stack_chk_fail_tail, %function
	.thumb_func
safemode_pvf_stack_chk_fail_tail:
	bkpt	0x81
	nop
	.size	safemode_pvf_stack_chk_fail_tail, . - safemode_pvf_stack_chk_fail_tail

	.balign	2
	.global	safemode_ft2_stack_chk_fail
	.type	safemode_ft2_stack_chk_fail, %function
	.thumb_func
safemode_ft2_stack_chk_fail:
	bkpt	0x81
	nop
	.size	safemode_ft2_stack_chk_fail, . - safemode_ft2_stack_chk_fail

	.balign	2
	.global	safemode_ft2_stack_chk_fail_tail
	.type	safemode_ft2_stack_chk_fail_tail, %function
	.thumb_func
safemode_ft2_stack_chk_fail_tail:
	bkpt	0x81
	nop
	.size	safemode_ft2_stack_chk_fail_tail, . - safemode_ft2_stack_chk_fail_tail

	.bss
	.balign	4
	.global	sceSasAsStackChkGuard
	.type	sceSasAsStackChkGuard, %object
sceSasAsStackChkGuard:
	.space	4
	.size	sceSasAsStackChkGuard, 4
