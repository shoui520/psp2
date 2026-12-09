/*
 * startup.S - Cypress TrueTouch Gen5 (PSoC 4 / CY8CTMA4xx, ARM Cortex-M0)
 *
 * Implements:
 *   - 0x1900 mini vector table (Initial SP, Reset, NMI, HardFault)
 *   - Reset_Handler (0x19B8): initializes SP, .data, .bss, enters hal_relocate_vectors (0xD1AE)
 *   - irq_save (0xD1FA) / irq_restore (0xD202): PRIMASK critical section primitives
 *   - rom_crc16 (0xD974) / rom_flash_write_row (0xD980): on-chip masked ROM trampolines
 */
	.syntax unified
	.cpu cortex-m0
	.thumb

	.section .vectors, "a", %progbits
	.align 2
	.global g_flash_vectors
g_flash_vectors:
	.word _estack
	.word Reset_Handler
	.word Default_Fault_Handler
	.word Default_Fault_Handler

	.section .text.startup, "ax", %progbits
	.align 2
	.global Reset_Handler
	.thumb_func
Reset_Handler:
	ldr r0, =_estack
	mov sp, r0

	/* Copy initialized .data from flash to SRAM */
	ldr r0, =_sdata
	ldr r1, =_edata
	ldr r2, =_sidata
1:
	cmp r0, r1
	bhs 2f
	ldr r3, [r2]
	str r3, [r0]
	adds r0, r0, #4
	adds r2, r2, #4
	b 1b
2:
	/* Zero-initialize .bss */
	ldr r0, =_sbss
	ldr r1, =_ebss
	movs r2, #0
3:
	cmp r0, r1
	bhs 4f
	str r2, [r0]
	adds r0, r0, #4
	b 3b
4:
	bl hal_relocate_vectors
5:
	b 5b

	.align 2
	.global Default_Fault_Handler
	.thumb_func
Default_Fault_Handler:
	b Default_Fault_Handler

/* uint32_t irq_save(void) - original 0xD1FA */
	.section .text.irq_save, "ax", %progbits
	.align 2
	.global irq_save
	.thumb_func
irq_save:
	mrs r0, primask
	cpsid i
	bx lr

/* void irq_restore(uint32_t state) - original 0xD202 */
	.section .text.irq_restore, "ax", %progbits
	.align 2
	.global irq_restore
	.thumb_func
irq_restore:
	msr primask, r0
	bx lr

/* uint16_t rom_crc16(const void *data, uint32_t len, uint16_t init) - original 0xD974 -> 0x10001019 */
	.section .text.rom_crc16, "ax", %progbits
	.align 2
	.global rom_crc16
	.thumb_func
rom_crc16:
	push {r0, r1}
	ldr r0, =0x10001019
	str r0, [sp, #4]
	pop {r0, pc}

/* int rom_flash_write_row(void *dst, const void *src, uint32_t len, int fill_mode) - original 0xD980 -> 0x10001235 */
	.section .text.rom_flash_write_row, "ax", %progbits
	.align 2
	.global rom_flash_write_row
	.thumb_func
rom_flash_write_row:
	push {r0, r1}
	ldr r0, =0x10001235
	str r0, [sp, #4]
	pop {r0, pc}

/* ARM EABI 64-bit unsigned divmod: returns quotient in r0:r1, remainder in r2:r3 */
	.section .text.__aeabi_uldivmod, "ax", %progbits
	.align 2
	.global __aeabi_uldivmod
	.thumb_func
__aeabi_uldivmod:
	push {r4, lr}
	sub sp, #16
	add r4, sp, #8
	str r4, [sp, #0]
	bl aeabi_udivmod64
	ldr r2, [sp, #8]
	ldr r3, [sp, #12]
	add sp, #16
	pop {r4, pc}

/* Thumb-1 switch jump-table helpers */
	.section .text.__gnu_thumb1_case_uqi, "ax", %progbits
	.align 2
	.global __gnu_thumb1_case_uqi
	.thumb_func
__gnu_thumb1_case_uqi:
	push {r1}
	mov r1, lr
	lsrs r1, r1, #1
	lsls r1, r1, #1
	ldrb r1, [r1, r0]
	lsls r1, r1, #1
	add lr, lr, r1
	pop {r1}
	bx lr

	.section .text.__gnu_thumb1_case_sqi, "ax", %progbits
	.align 2
	.global __gnu_thumb1_case_sqi
	.thumb_func
__gnu_thumb1_case_sqi:
	push {r1}
	mov r1, lr
	lsrs r1, r1, #1
	lsls r1, r1, #1
	ldrsb r1, [r1, r0]
	lsls r1, r1, #1
	add lr, lr, r1
	pop {r1}
	bx lr

	.section .text.__gnu_thumb1_case_uhi, "ax", %progbits
	.align 2
	.global __gnu_thumb1_case_uhi
	.thumb_func
__gnu_thumb1_case_uhi:
	push {r0, r1}
	mov r1, lr
	lsrs r1, r1, #1
	lsls r0, r0, #1
	lsls r1, r1, #1
	ldrh r1, [r1, r0]
	lsls r1, r1, #1
	add lr, lr, r1
	pop {r0, r1}
	bx lr

	.section .text.__gnu_thumb1_case_shi, "ax", %progbits
	.align 2
	.global __gnu_thumb1_case_shi
	.thumb_func
__gnu_thumb1_case_shi:
	push {r0, r1}
	mov r1, lr
	lsrs r1, r1, #1
	lsls r0, r0, #1
	lsls r1, r1, #1
	ldrsh r1, [r1, r0]
	lsls r1, r1, #1
	add lr, lr, r1
	pop {r0, r1}
	bx lr
