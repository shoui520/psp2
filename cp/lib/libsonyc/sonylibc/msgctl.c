/*
 * msgctl(): a control operation on a message queue.
 */

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>

#include <sysdep.h>

#include "sys/ipc_priv.h"

int
msgctl(int msqid, int cmd, struct msqid_ds *buf)
{

	return INLINE_SYSCALL(msgctl, 3, msqid, cmd | __IPC_64, buf);
}
