/* the kernel the program is for: Linux 2.6.23, in the note the GNU tools read */

	.section .note.ABI-tag, "a", %progbits
	.align	2
	.long	2f - 1f			/* the name's size */
	.long	4f - 3f			/* the description's size */
	.long	1			/* the note's type */
1:	.asciz	"GNU"
2:	.align	2
3:	.long	0			/* Linux */
	.long	2, 6, 23
4:	.align	2
