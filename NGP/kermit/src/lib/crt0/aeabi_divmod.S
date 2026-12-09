/*
 * NGP/kermit/src/lib/crt0/aeabi_divmod.S
 *
 * ARM EABI 64-bit division/remainder trampolines (__aeabi_uldivmod and
 * __aeabi_ldivmod). The ARM RTABI specifies quotient returned in r0:r1 and
 * remainder returned in r2:r3, which cannot be expressed directly in C.
 */

	.syntax unified
	.arm
	.text

	.global __aeabi_uldivmod
	.type __aeabi_uldivmod, %function
__aeabi_uldivmod:
	push	{r4, lr}
	sub	sp, sp, #16
	add	r4, sp, #8
	str	r4, [sp, #0]
	bl	__kermit_udivmod64
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #12]
	add	sp, sp, #16
	pop	{r4, pc}
	.size __aeabi_uldivmod, . - __aeabi_uldivmod

	.global __aeabi_ldivmod
	.type __aeabi_ldivmod, %function
__aeabi_ldivmod:
	push	{r4, lr}
	sub	sp, sp, #16
	add	r4, sp, #8
	str	r4, [sp, #0]
	bl	__kermit_sdivmod64
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #12]
	add	sp, sp, #16
	pop	{r4, pc}
	.size __aeabi_ldivmod, . - __aeabi_ldivmod
