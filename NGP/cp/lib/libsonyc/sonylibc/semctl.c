/*
 * semctl(): a control operation on a semaphore set.
 */

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/sem.h>

#include <stdarg.h>
#include <sysdep.h>

#include "sys/ipc_priv.h"

int
semctl(int semid, int semnum, int cmd, ...)
{
	va_list ap;
	union __semun arg;

	va_start(ap, cmd);
	arg = va_arg(ap, union __semun);
	va_end(ap);

	return INLINE_SYSCALL(semctl, 4, semid, semnum, cmd | __IPC_64, arg.buf);
}
