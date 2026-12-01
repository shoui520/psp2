/*
 * pthread_once(): a routine run once. One lock serves every pthread_once_t of the
 * process; a routine that is cancelled leaves its pthread_once_t as it was.
 */

#include "pthread_private.h"

__strong_alias(__libc_thr_once,pthread_once)

struct once_cleanup {
	int		*lock;
	pthread_once_t	*once;
};

static int once_lock = 0;

static void once_cancelled(void *);

int
pthread_once(pthread_once_t *once, void (*routine)(void))
{
	struct once_cleanup cleanup;

	if (once == NULL || routine == NULL)
		return EINVAL;
	if (once->pto_done != 0)
		return 0;
	cleanup.lock = &once_lock;
	cleanup.once = once;
	pthread_cleanup_push(once_cancelled, &cleanup);
	pthread_lowlevel_lock(&once_lock);
	if (once->pto_done == 0) {
		routine();
		once->pto_done = 1;
	}
	pthread_lowlevel_unlock(&once_lock);
	pthread_cleanup_pop(0);
	return 0;
}

static void
once_cancelled(void *argument)
{
	struct once_cleanup *cleanup = argument;

	cleanup->once->pto_done = 0;
	pthread_lowlevel_unlock(cleanup->lock);
}
