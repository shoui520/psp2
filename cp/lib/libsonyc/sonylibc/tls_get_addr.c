/*
 * __tls_get_addr(): the address of a thread-local variable the dynamic linker names by
 * module and offset. The thread pointer's first word is the thread's vector of module
 * blocks, laid out as the GNU C library has it for ARM; the vector is taken as it is,
 * without the generation check and the late allocation of glibc's function.
 */

#include <sys/types.h>

#include <stdbool.h>
#include <stddef.h>

/* what a GOT entry pair of a thread-local variable holds (glibc's sysdeps/arm/dl-tls.h) */
typedef struct {
	unsigned long ti_module;
	unsigned long ti_offset;
} tls_index;

/* an entry of the thread's vector (glibc's nptl/sysdeps/arm/tls.h) */
typedef union dtv {
	size_t counter;
	struct {
		void *val;
		bool is_static;
	} pointer;
} dtv_t;

/* the thread pointer, by the library's own function, called as any other */
extern void	*__aeabi_read_tp(void);

void	*__tls_get_addr(tls_index *);

void *
__tls_get_addr(tls_index *ti)
{
	dtv_t *dtv;

	dtv = *(dtv_t **)__aeabi_read_tp();
	return (char *)dtv[ti->ti_module].pointer.val + ti->ti_offset;
}
