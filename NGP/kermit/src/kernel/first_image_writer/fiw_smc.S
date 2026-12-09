/*
 * SceSblFirstImageWriter: TrustZone secure-monitor entries (Thumb-2 SMC stubs).
 * Mirrors Sony's power_cpu.S SMC trampoline tail (0x81000000..0x81000020).
 */
	.syntax unified
	.arch armv7-a
	.arch_extension sec
	.fpu neon
	.thumb
	.text

	.global fiwSmcResumePrimary
	.type fiwSmcResumePrimary, %function
	.thumb_func
fiwSmcResumePrimary:
	movw	ip, #0x103
	smc	#0
	bx	lr
	.size fiwSmcResumePrimary, . - fiwSmcResumePrimary

	.global fiwSmcSuspendSecondary
	.type fiwSmcSuspendSecondary, %function
	.thumb_func
fiwSmcSuspendSecondary:
	movw	ip, #0x10f
	smc	#0
	bx	lr
	.size fiwSmcSuspendSecondary, . - fiwSmcSuspendSecondary

	.global fiwSmcResumeSecondary
	.type fiwSmcResumeSecondary, %function
	.thumb_func
fiwSmcResumeSecondary:
	movw	ip, #0x117
	smc	#0
	bx	lr
	.balign 4
	.size fiwSmcResumeSecondary, . - fiwSmcResumeSecondary
