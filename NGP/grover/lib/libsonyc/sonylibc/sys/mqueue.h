/*
 * POSIX message queues, as the library's functions for them need them declared (NetBSD
 * 3.1 has no <mqueue.h>).
 */
#ifndef _SONYLIBC_SYS_MQUEUE_H_
#define _SONYLIBC_SYS_MQUEUE_H_

#include <sys/types.h>

typedef int mqd_t;

struct mq_attr;

int	mq_close(mqd_t);
int	mq_getattr(mqd_t, struct mq_attr *);
mqd_t	mq_open(const char *, int, ...);
int	mq_setattr(mqd_t, const struct mq_attr *, struct mq_attr *);
int	mq_unlink(const char *);

#endif /* _SONYLIBC_SYS_MQUEUE_H_ */
