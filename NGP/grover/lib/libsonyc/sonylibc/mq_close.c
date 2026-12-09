/*
 * mq_close(): a message queue's descriptor is a file's.
 */

#include <sysdep.h>

#include "sys/mqueue.h"

int
mq_close(mqd_t mqdes)
{

	return INLINE_SYSCALL(close, 1, mqdes);
}
