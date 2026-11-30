/*
 * PlayStation 1 System ROM (BIOS offset 0x18000..0x181B0, VMA 0x80030000)
 * Compressed NTSC Shell loader and 4-mode adaptive LZSS decompressor stub.
 *
 * When executed at 0x80030000 (copied from 0xBFC18000 by Kernel ROM):
 *   1. Copies the compressed NTSC Shell payload from 0x800301B0 to 0x80191000
 *      (size read from the 32-bit trailer word immediately after the payload).
 *   2. Copies the decompressor loop (0x80030088..0x800301A0, 0x118 bytes) to
 *      0x80190000, saves $ra in $s7, flushes cache, and jumps to 0x80190000.
 *   3. Decompresses 0x80191000 -> 0x80030000, zeroes the staging buffer at
 *      0x80191000, flushes cache, restores $ra, and jumps to 0x80030000.
 */

	.set noreorder
	.set noat
	.text
	.globl _start
	.globl lzss_decompress
	.globl _lzss_payload

_start:
	/* Copy compressed payload from 0x800301B0 to 0x80191000 */
	lui	$a1, 0x8019
	ori	$a1, $a1, 0x1000
	la	$t0, _lzss_payload_size
	lw	$t0, 0($t0)
	la	$a0, _lzss_payload
	move	$s6, $t0
.Lcopy_payload:
	lw	$t1, 0($a0)
	addiu	$a0, $a0, 4
	addiu	$t0, $t0, -4
	sw	$t1, 0($a1)
	addiu	$a1, $a1, 4
	bgtz	$t0, .Lcopy_payload
	nop

	/* Copy decompressor routine (0x118 bytes) to 0x80190000 */
	la	$a0, lzss_decompress
	lui	$a1, 0x8019
	la	$t0, _lzss_decomp_size
	lw	$t0, 0($t0)
.Lcopy_decomp:
	lw	$t1, 0($a0)
	addiu	$a0, $a0, 4
	addiu	$t0, $t0, -4
	sw	$t1, 0($a1)
	addiu	$a1, $a1, 4
	bgtz	$t0, .Lcopy_decomp
	nop

	/* Save return address, flush cache via A0(0x44), jump to 0x80190000 */
	or	$s7, $zero, $ra
	addiu	$t2, $zero, 0x00a0
	jalr	$t2
	addiu	$t1, $zero, 0x0044
	j	0x80190000
	nop

/*
 * Relocated to 0x80190000 (0x118 bytes: 0x80030088..0x800301A0).
 * Input:  0x80191000 = 4-byte LE uncompressed size + compressed bitstream
 * Output: 0x80030000..0x80030000+size
 */
lzss_decompress:
	lui	$a0, 0x8019
	ori	$a0, $a0, 0x1000
	lui	$a1, 0x8003
	/* Read 24-bit little-endian uncompressed size (bytes 0..2), skip byte 3 */
	lbu	$a2, 2($a0)
	lbu	$at, 1($a0)
	sll	$a2, $a2, 8
	or	$a2, $a2, $at
	lbu	$at, 0($a0)
	sll	$a2, $a2, 8
	or	$a2, $a2, $at
	addu	$a2, $a2, $a1
	addiu	$a0, $a0, 4
	ori	$t2, $zero, 30

.Lchunk_loop:
	/* Read 32-bit big-endian tag word: top 30 bits = flags, low 2 bits = mode */
	lbu	$v0, 0($a0)
	lbu	$at, 1($a0)
	sll	$v0, $v0, 8
	or	$v0, $v0, $at
	lbu	$at, 2($a0)
	sll	$v0, $v0, 8
	or	$v0, $v0, $at
	lbu	$at, 3($a0)
	sll	$v0, $v0, 8
	or	$v0, $v0, $at
	addiu	$a0, $a0, 4
	andi	$at, $v0, 3
	ori	$t0, $zero, 14
	ori	$t1, $zero, 0x3fff
	sub	$t0, $t0, $at		/* len_shift = 14 - mode */
	srlv	$t1, $t1, $at		/* dist_mask = 0x3fff >> mode */

.Ltoken_loop:
	lbu	$at, 0($a0)
	bltz	$v0, .Lbackref
	addi	$a0, $a0, 1
	/* Literal byte */
	sb	$at, 0($a1)
	b	.Lnext_token
	addi	$a1, $a1, 1

.Lbackref:
	/* 16-bit big-endian back-reference: (len-2) << len_shift | (dist-1) */
	lbu	$a3, 0($a0)
	sll	$at, $at, 8
	addi	$a0, $a0, 1
	or	$at, $at, $a3
	and	$a3, $at, $t1
	addi	$a3, $a3, 1
	sub	$a3, $a1, $a3
	srlv	$v1, $at, $t0
	addi	$v1, $v1, 2
.Lcopy_match:
	lbu	$at, 0($a3)
	addi	$a3, $a3, 1
	sb	$at, 0($a1)
	addi	$a1, $a1, 1
	bne	$v1, $zero, .Lcopy_match
	addi	$v1, $v1, -1

.Lnext_token:
	beq	$a1, $a2, .Ldone
	addi	$t2, $t2, -1
	bne	$t2, $zero, .Ltoken_loop
	sll	$v0, $v0, 1
	b	.Lchunk_loop
	ori	$t2, $zero, 30

.Ldone:
	/* Clear staging buffer 0x80191000..0x80191000+$s6 */
	lui	$a1, 0x8019
	ori	$a1, $a1, 0x1000
	addu	$a0, $s6, $a1
.Lzero_buf:
	sw	$zero, 0($a1)
	addi	$a1, $a1, 4
	bne	$a0, $a1, .Lzero_buf
	nop

	/* FlushCache via A0(0x44), restore $ra, jump to decompressed shell */
	addiu	$t2, $zero, 0x00a0
	jalr	$t2
	addiu	$t1, $zero, 0x0044
	or	$ra, $zero, $s7
	j	0x80030000
	nop
	nop

_lzss_decomp_size:
	.word	_lzss_decomp_size - lzss_decompress
	.word	0, 0, 0
_lzss_payload:
