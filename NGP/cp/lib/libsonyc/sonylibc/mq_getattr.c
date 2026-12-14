/*
 * mq_getattr(): a message queue's attributes, by the call that sets them.
 */

#include <stddef.h>

#include "sys/mqueue.h"

int
mq_getattr(mqd_t mqdes, struct mq_attr *mqstat)
{

	return mq_setattr(mqdes, NULL, mqstat);
}
