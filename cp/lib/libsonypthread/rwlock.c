/*
 * pthread_rwlock_*(): read-write locks. The state counts the readers that hold the lock
 * and is -1 while a writer does; readers and writers sleep on a futex word each, and a
 * waiting writer keeps new readers out.
 */

#include <limits.h>

#include "pthread_private.h"

__strong_alias(__libc_rwlock_init,pthread_rwlock_init)
__strong_alias(__libc_rwlock_destroy,pthread_rwlock_destroy)
__strong_alias(__libc_rwlock_tryrdlock,pthread_rwlock_tryrdlock)
__strong_alias(__libc_rwlock_rdlock,pthread_rwlock_rdlock)
__strong_alias(__libc_rwlock_trywrlock,pthread_rwlock_trywrlock)
__strong_alias(__libc_rwlock_wrlock,pthread_rwlock_wrlock)
__strong_alias(__libc_rwlock_unlock,pthread_rwlock_unlock)

#define	RWLOCK_WRITER		(-1)		/* the state while a writer holds the lock */
#define	RWLOCK_READERS_MAX	0x7ffffffd

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_rwlock_init(pthread_rwlock_t *rwlock, const pthread_rwlockattr_t *attr)
{
	if (rwlock == NULL)
		return EINVAL;
	if (attr != NULL) {
		rwlock->ptr_attr = *attr;
		rwlock->ptr_reserved = attr->ptra_reserved;
	} else {
		rwlock->ptr_attr = defaults.rwlockattr;
		rwlock->ptr_reserved = 0;
	}
	rwlock->ptr_nwriters = 0;
	rwlock->ptr_lock = 0;
	rwlock->ptr_spare = 0;
	rwlock->ptr_state = 0;
	rwlock->ptr_readevent = 0;
	rwlock->ptr_writeevent = 0;
	return 0;
}

int
pthread_rwlock_destroy(pthread_rwlock_t *rwlock)
{
	int result;

	if (rwlock == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&rwlock->ptr_lock);
	if (rwlock->ptr_state != 0)
		result = EBUSY;
	else
		result = 0;
	pthread_lowlevel_unlock(&rwlock->ptr_lock);
	return result;
}

int
pthread_rwlock_tryrdlock(pthread_rwlock_t *rwlock)
{
	int result;

	if (rwlock == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&rwlock->ptr_lock);
	if (rwlock->ptr_state < 0 || rwlock->ptr_nwriters != 0) {
		result = EBUSY;
	} else if (rwlock->ptr_state > RWLOCK_READERS_MAX) {
		result = EAGAIN;
	} else {
		rwlock->ptr_state++;
		result = 0;
	}
	pthread_lowlevel_unlock(&rwlock->ptr_lock);
	return result;
}

int
pthread_rwlock_rdlock(pthread_rwlock_t *rwlock)
{
	int result, event;

	if (rwlock == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&rwlock->ptr_lock);
	/* a writer holds the lock, or waits for it */
	while (rwlock->ptr_state < 0 || rwlock->ptr_nwriters > 0) {
		event = rwlock->ptr_readevent;
		pthread_lowlevel_unlock(&rwlock->ptr_lock);
		futex(&rwlock->ptr_readevent, FUTEX_WAIT, event, NULL);
		pthread_lowlevel_lock(&rwlock->ptr_lock);
	}
	if (rwlock->ptr_state > RWLOCK_READERS_MAX) {
		result = EAGAIN;
	} else {
		rwlock->ptr_state++;
		result = 0;
	}
	pthread_lowlevel_unlock(&rwlock->ptr_lock);
	return result;
}

int
pthread_rwlock_trywrlock(pthread_rwlock_t *rwlock)
{
	int result;

	if (rwlock == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&rwlock->ptr_lock);
	if (rwlock->ptr_state == 0) {
		rwlock->ptr_state = RWLOCK_WRITER;
		result = 0;
	} else {
		result = EBUSY;
	}
	pthread_lowlevel_unlock(&rwlock->ptr_lock);
	return result;
}

int
pthread_rwlock_wrlock(pthread_rwlock_t *rwlock)
{
	int event;

	if (rwlock == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&rwlock->ptr_lock);
	while (rwlock->ptr_state != 0) {
		rwlock->ptr_nwriters++;
		event = rwlock->ptr_writeevent;
		pthread_lowlevel_unlock(&rwlock->ptr_lock);
		futex(&rwlock->ptr_writeevent, FUTEX_WAIT, event, NULL);
		pthread_lowlevel_lock(&rwlock->ptr_lock);
		rwlock->ptr_nwriters--;
	}
	rwlock->ptr_state = RWLOCK_WRITER;
	pthread_lowlevel_unlock(&rwlock->ptr_lock);
	return 0;
}

int
pthread_rwlock_unlock(pthread_rwlock_t *rwlock)
{
	int result;

	if (rwlock == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&rwlock->ptr_lock);
	if (rwlock->ptr_state < 0) {
		/* the writer leaves: a waiting writer comes before the readers */
		rwlock->ptr_state = 0;
		if (rwlock->ptr_nwriters > 0) {
			rwlock->ptr_writeevent++;
			futex(&rwlock->ptr_writeevent, FUTEX_WAKE, 1, NULL);
		} else {
			rwlock->ptr_readevent++;
			futex(&rwlock->ptr_readevent, FUTEX_WAKE, INT_MAX, NULL);
		}
		result = 0;
	} else if (rwlock->ptr_state == 0) {
		result = EPERM;
	} else {
		/* the last reader to leave lets a waiting writer in */
		if (--rwlock->ptr_state == 0 && rwlock->ptr_nwriters > 0) {
			rwlock->ptr_writeevent++;
			futex(&rwlock->ptr_writeevent, FUTEX_WAKE, 1, NULL);
		}
		result = 0;
	}
	pthread_lowlevel_unlock(&rwlock->ptr_lock);
	return result;
}
