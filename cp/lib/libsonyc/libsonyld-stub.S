/*
 * What libsonyc.so takes from the dynamic linker (libsonyld.so, sonyld.so's name for
 * linking): the two functions by name, for the library's link to name the linker as a
 * library it needs and to make its calls through the procedure linkage table. A stand-in
 * for the link until the dynamic linker itself is built; nothing runs it.
 */
	.text
	.globl	_sony_rtld_exidx
	.type	_sony_rtld_exidx, %function
	.globl	sony_rtld_pagesz
	.type	sony_rtld_pagesz, %function
_sony_rtld_exidx:
sony_rtld_pagesz:
	bx	lr
