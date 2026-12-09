/*
 * msgsnd(): puts a message on a queue; a cancellation point.
 */

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>

#include <sysdep.h>

#include "sys/cancel.h"

int
msgsnd(int msqid, const void *msgp, size_t msgsz, int msgflg)
{
	int result;
	int oldtype;

	LIBC_CANCEL_ASYNC(oldtype);
	result = INLINE_SYSCALL(msgsnd, 4, msqid, msgp, msgsz, msgflg);
	LIBC_CANCEL_RESET(oldtype);
	return result;
}
