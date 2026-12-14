/*
 * msgrcv(): takes a message from a queue; a cancellation point.
 */

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>

#include <sysdep.h>

#include "sys/cancel.h"

ssize_t
msgrcv(int msqid, void *msgp, size_t msgsz, long msgtyp, int msgflg)
{
	ssize_t result;
	int oldtype;

	LIBC_CANCEL_ASYNC(oldtype);
	result = INLINE_SYSCALL(msgrcv, 5, msqid, msgp, msgsz, msgtyp, msgflg);
	LIBC_CANCEL_RESET(oldtype);
	return result;
}
