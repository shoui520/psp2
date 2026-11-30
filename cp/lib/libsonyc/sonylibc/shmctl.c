/*
 * shmctl(): a control operation on a shared memory segment.
 */

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>

#include <sysdep.h>

#include "sys/ipc_priv.h"

int
shmctl(int shmid, int cmd, struct shmid_ds *buf)
{

	return INLINE_SYSCALL(shmctl, 3, shmid, cmd | __IPC_64, buf);
}
