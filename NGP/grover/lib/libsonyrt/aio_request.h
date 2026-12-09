/*
 * libsonyrt: the requests behind <aio.h>'s functions. Each control block handed to the
 * library gets a request on a list that worker threads (handle_aio_requests()) take
 * from; everything here is used under aio_mutex.
 */

#ifndef _AIO_REQUEST_H_
#define _AIO_REQUEST_H_

#define _LARGEFILE64_SOURCE

#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

#include "reentrant.h"

/* aio_lio_opcode inside the library: the operation, and the offset it reads */
#define	AIO_OPCODE_MASK		7
#define	AIO_OPCODE_SYNC		5
#define	AIO_OPCODE_DSYNC	6
#define	AIO_OPCODE_OFFSET64	8

/* a request's state */
#define	AIO_REQUEST_FREE	1
#define	AIO_REQUEST_QUEUED	2
#define	AIO_REQUEST_RUNNING	4
#define	AIO_REQUEST_DONE	8
/* an aio_suspend() waits: its end sends the control block's own notification too */
#define	AIO_REQUEST_NOTIFY	16

/* a worker with this idle time never exits */
#define	AIO_IDLE_FOREVER	65535

/* someone waiting for a request: aio_suspend() and lio_listio() */
struct aio_waiter {
	cond_t			*cond;
	struct aio_waiter	*next;
};

/* the requests of one lio_listio() call */
struct aio_group {
	volatile int	count;
	struct sigevent	*sigevent;
};

struct aio_request {
	struct aiocb		*aiocb;
	struct aio_waiter	*waiters;
	struct aio_group	*group;
	struct aio_request	*next;
	struct aio_request	*prev;
	pid_t			pid;
	int			state;
};

/* what aio_suspend()'s cancellation handler undoes */
struct aio_suspend_cleanup {
	int			nent;
	struct aio_request	**requests;
	struct aio_waiter	*waiters;
};

extern mutex_t aio_mutex;
extern cond_t aio_cond;
extern struct aio_request *aio_request_list;
extern int aio_initialized;
extern struct aio_request *aio_free_list;
extern long long aio_idle_time;

void aio_request_free(struct aio_request *);
void aio_request_unlink(struct aio_request *);
struct aio_request *aio_request_find(const struct aiocb *);
void aio_request_free_all(void);
int aio_notify(struct sigevent *, pid_t);
void aio_request_complete(struct aio_request *);
void aio_init(void);
struct aio_request *aio_request_enqueue(struct aiocb *);

int aio_check(struct aiocb *);
int aio_check64(struct aiocb64 *);
struct timespec aio_abstime(const struct timespec *);
struct timespec aio64_abstime(const struct timespec *);

/* sigqueue() for a finished request (libsonyc) */
int sigqueue_aio(pid_t, int, const union sigval);

#endif /* !_AIO_REQUEST_H_ */
