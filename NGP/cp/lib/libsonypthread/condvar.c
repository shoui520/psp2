/*
 * pthread_cond_*(): condition variables. The waiting threads sleep on the event word,
 * which every signal changes; a signal leaves a wakeup for one of them to take.
 */

#include <sys/time.h>

#include <limits.h>

#include "pthread_private.h"

__strong_alias(__libc_cond_init,pthread_cond_init)
__strong_alias(__libc_cond_destroy,pthread_cond_destroy)
__strong_alias(__libc_cond_signal,pthread_cond_signal)
__strong_alias(__libc_cond_broadcast,pthread_cond_broadcast)
__strong_alias(__libc_cond_timedwait,pthread_cond_timedwait)
__strong_alias(__libc_cond_wait,pthread_cond_wait)

/* what a thread cancelled in its wait needs to leave the condition */
struct cond_wait {
	pthread_cond_t	*cond;
	pthread_mutex_t	*mutex;
};

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr)
{
	if (cond == NULL)
		return EINVAL;
	if (attr != NULL)
		cond->ptc_attr = *attr;
	else
		cond->ptc_attr = defaults.condattr;
	cond->ptc_lock = 0;
	cond->ptc_event = 0;
	cond->ptc_waiters = 0;
	cond->ptc_wakeups = 0;
	cond->ptc_spare[0] = 0;
	cond->ptc_spare[1] = 0;
	return 0;
}

int
pthread_cond_destroy(pthread_cond_t *cond)
{
	return 0;
}

/*
 * A thread is cancelled while it waits: it waits no more, the others look at the
 * condition again, and the thread's cleanup handlers find the mutex held.
 */
static void
cond_wait_cancelled(void *argument)
{
	struct cond_wait *wait = argument;

	pthread_lowlevel_lock(&wait->cond->ptc_lock);
	wait->cond->ptc_event++;
	wait->cond->ptc_waiters--;
	futex(&wait->cond->ptc_event, FUTEX_WAKE, INT_MAX, NULL);
	pthread_lowlevel_unlock(&wait->cond->ptc_lock);
	pthread_mutex_lock(wait->mutex);
}

int
pthread_cond_signal(pthread_cond_t *cond)
{
	pthread_lowlevel_lock(&cond->ptc_lock);
	if (cond->ptc_wakeups < cond->ptc_waiters) {
		cond->ptc_wakeups++;
		cond->ptc_event++;
		futex(&cond->ptc_event, FUTEX_WAKE, 1, NULL);
	}
	pthread_lowlevel_unlock(&cond->ptc_lock);
	return 0;
}

int
pthread_cond_broadcast(pthread_cond_t *cond)
{
	pthread_lowlevel_lock(&cond->ptc_lock);
	if (cond->ptc_wakeups < cond->ptc_waiters) {
		cond->ptc_wakeups = cond->ptc_waiters;
		cond->ptc_event++;
		futex(&cond->ptc_event, FUTEX_WAKE, INT_MAX, NULL);
	}
	pthread_lowlevel_unlock(&cond->ptc_lock);
	return 0;
}

int
pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
    const struct timespec *abstime)
{
	struct pthread_cleanup cleanup;
	struct cond_wait wait;
	struct timeval now;
	struct timespec timeout;
	struct __pthread_st *self;
	int result, event, canceltype, error, woken;

	if (cond == NULL || mutex == NULL)
		return EINVAL;
	if (abstime == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&cond->ptc_lock);
	pthread_mutex_unlock(mutex);
	self = pthread_self();
	cleanup.function = cond_wait_cancelled;
	cleanup.argument = &wait;
	self->pt_cond_cleanup = &cleanup;
	cond->ptc_event++;
	cond->ptc_waiters++;
	wait.cond = cond;
	wait.mutex = mutex;
	for (;;) {
		gettimeofday(&now, NULL);
		timeout.tv_nsec = abstime->tv_nsec - now.tv_usec * 1000;
		timeout.tv_sec = abstime->tv_sec - now.tv_sec;
		pthread_timespec_normalize(&timeout);
		if (timeout.tv_sec < 0) {
			result = ETIMEDOUT;
			break;
		}
		event = cond->ptc_event;
		pthread_lowlevel_unlock(&cond->ptc_lock);
		pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &canceltype);
		woken = futex(&cond->ptc_event, FUTEX_WAIT, event, &timeout);
		pthread_setcanceltype(canceltype, NULL);
		error = errno;
		pthread_lowlevel_lock(&cond->ptc_lock);
		if (woken != 0) {
			if (error == ETIMEDOUT) {
				if (cond->ptc_wakeups != 0)
					cond->ptc_wakeups--;
				result = error;
				break;
			}
		}
		if (cond->ptc_wakeups != 0) {
			cond->ptc_wakeups--;
			result = 0;
			break;
		}
	}
	cond->ptc_waiters--;
	pthread_lowlevel_unlock(&cond->ptc_lock);
	self->pt_cond_cleanup = NULL;
	pthread_mutex_lock(mutex);
	return result;
}

/* pthread_cond_timedwait() with the time counted from now. */
int
pthread_cond_timedwait_reltime_np(pthread_cond_t *cond, pthread_mutex_t *mutex,
    const struct timespec *reltime)
{
	struct timespec interval, abstime;
	struct timeval now;

	if (cond == NULL || mutex == NULL)
		return EINVAL;
	if (reltime == NULL)
		return EINVAL;
	interval = *reltime;
	pthread_timespec_normalize(&interval);
	gettimeofday(&now, NULL);
	abstime.tv_sec = interval.tv_sec + now.tv_sec;
	abstime.tv_nsec = now.tv_usec * 1000 + interval.tv_nsec;
	pthread_timespec_normalize(&abstime);
	return pthread_cond_timedwait(cond, mutex, &abstime);
}

int
pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
	struct pthread_cleanup cleanup;
	struct cond_wait wait;
	struct __pthread_st *self;
	int event, canceltype;

	if (cond == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&cond->ptc_lock);
	pthread_mutex_unlock(mutex);
	self = pthread_self();
	cleanup.function = cond_wait_cancelled;
	cleanup.argument = &wait;
	self->pt_cond_cleanup = &cleanup;
	cond->ptc_waiters++;
	wait.cond = cond;
	wait.mutex = mutex;
	cond->ptc_event++;
	do {
		event = cond->ptc_event;
		pthread_lowlevel_unlock(&cond->ptc_lock);
		pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &canceltype);
		futex(&cond->ptc_event, FUTEX_WAIT, event, NULL);
		pthread_setcanceltype(canceltype, NULL);
		pthread_lowlevel_lock(&cond->ptc_lock);
	} while (cond->ptc_wakeups == 0);
	cond->ptc_waiters--;
	cond->ptc_wakeups--;
	pthread_lowlevel_unlock(&cond->ptc_lock);
	self->pt_cond_cleanup = NULL;
	pthread_mutex_lock(mutex);
	return 0;
}
