/*
 * Barriers: pthread_barrier_wait() returns in every waiting thread at once when the
 * barrier's count of threads wait.
 */

#include "pthread_private.h"

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_barrier_init(pthread_barrier_t *barrier, const pthread_barrierattr_t *attr,
    unsigned int count)
{
	if (barrier == NULL)
		return EINVAL;
	if (count == 0)
		return EINVAL;
	if (attr != NULL)
		barrier->ptb_attr = *attr;
	else
		barrier->ptb_attr = defaults.barrierattr;
	barrier->ptb_magic = _PT_BARRIER_MAGIC;
	barrier->ptb_lock = 0;
	barrier->ptb_waiting = 0;
	barrier->ptb_leaving = 0;
	barrier->ptb_event = 0;
	barrier->ptb_count = count;
	return 0;
}

int
pthread_barrier_destroy(pthread_barrier_t *barrier)
{
	if (barrier == NULL || barrier->ptb_magic != _PT_BARRIER_MAGIC)
		return EINVAL;
	pthread_lowlevel_lock(&barrier->ptb_lock);
	if (barrier->ptb_waiting > 0) {
		pthread_lowlevel_unlock(&barrier->ptb_lock);
		return EBUSY;
	}
	barrier->ptb_magic = 0;
	pthread_lowlevel_unlock(&barrier->ptb_lock);
	return 0;
}

/* Sleeps until the threads a full barrier let go have all left it. */
static __inline void
barrier_wait_leaving(pthread_barrier_t *barrier)
{
	int event;

	while (barrier->ptb_leaving != 0) {
		event = barrier->ptb_event;
		pthread_lowlevel_unlock(&barrier->ptb_lock);
		futex(&barrier->ptb_event, FUTEX_WAIT, event, NULL);
		pthread_lowlevel_lock(&barrier->ptb_lock);
	}
}

int
pthread_barrier_wait(pthread_barrier_t *barrier)
{
	int event, result;

	if (barrier == NULL || barrier->ptb_magic != _PT_BARRIER_MAGIC)
		return EINVAL;
	pthread_lowlevel_lock(&barrier->ptb_lock);
	barrier_wait_leaving(barrier);
	if (barrier->ptb_waiting >= barrier->ptb_count - 1) {
		/* the last one: the others are let go */
		barrier->ptb_leaving = barrier->ptb_waiting;
		barrier->ptb_event++;
		futex(&barrier->ptb_event, FUTEX_WAKE, barrier->ptb_count, NULL);
		barrier_wait_leaving(barrier);
		result = PTHREAD_BARRIER_SERIAL_THREAD;
	} else {
		barrier->ptb_waiting++;
		event = barrier->ptb_event;
		pthread_lowlevel_unlock(&barrier->ptb_lock);
		futex(&barrier->ptb_event, FUTEX_WAIT, event, NULL);
		pthread_lowlevel_lock(&barrier->ptb_lock);
		if (barrier->ptb_leaving != 0) {
			barrier->ptb_leaving--;
			if (barrier->ptb_leaving == 0) {
				barrier->ptb_event++;
				futex(&barrier->ptb_event, FUTEX_WAKE, barrier->ptb_count, NULL);
			}
		}
		barrier->ptb_waiting--;
		result = 0;
	}
	pthread_lowlevel_unlock(&barrier->ptb_lock);
	return result;
}
