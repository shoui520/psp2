/*
 * A blocking call as a cancellation point: the thread library is told before the call
 * and after it (the C library's own stub does nothing).
 */
#ifndef _SONYLIBC_SYS_CANCEL_H_
#define _SONYLIBC_SYS_CANCEL_H_

#include <stddef.h>

#define CANCELTYPE_BLOCKING	2	/* the cancel type for the time of the call */

/* the library does not export this name: the call stays with its own stub */
int	__libc_thr_setcanceltype(int, int *);

/* before a new program image: the calling thread is to be the only one */
void	__libc_thr_terminate_other_threads_np(void);

#define LIBC_CANCEL_ASYNC(oldtype) \
	__libc_thr_setcanceltype(CANCELTYPE_BLOCKING, &(oldtype))
#define LIBC_CANCEL_RESET(oldtype) \
	__libc_thr_setcanceltype((oldtype), NULL)

#endif /* _SONYLIBC_SYS_CANCEL_H_ */
