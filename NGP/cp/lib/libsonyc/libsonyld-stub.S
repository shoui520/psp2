/*
 * What libsonyc.so and libsonypthread.so take from the dynamic linker (libsonyld.so,
 * sonyld.so's name for linking): the functions by name, for the libraries' links to name
 * the linker as a library they need and to make their calls through the procedure
 * linkage table. A stand-in for the link until the dynamic linker itself is built;
 * nothing runs it.
 */
	.text
	.globl	_sony_rtld_exidx
	.type	_sony_rtld_exidx, %function
	.globl	sony_rtld_pagesz
	.type	sony_rtld_pagesz, %function
	/* the thread library's: the linker's mutex, thread-local storage, cancellation */
	.globl	__rtld_getmutexaddr
	.type	__rtld_getmutexaddr, %function
	.globl	_rtld_set_cancel_val
	.type	_rtld_set_cancel_val, %function
	.globl	_rtld_tls_set_pthread_parms
	.type	_rtld_tls_set_pthread_parms, %function
	.globl	_rtld_tls_setup_image_of_obj_pth
	.type	_rtld_tls_setup_image_of_obj_pth, %function
	.globl	_rtld_tls_setup_image_pth
	.type	_rtld_tls_setup_image_pth, %function
_sony_rtld_exidx:
sony_rtld_pagesz:
__rtld_getmutexaddr:
_rtld_set_cancel_val:
_rtld_tls_set_pthread_parms:
_rtld_tls_setup_image_of_obj_pth:
_rtld_tls_setup_image_pth:
	bx	lr
