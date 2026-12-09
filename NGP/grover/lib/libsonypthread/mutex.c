/*
 * pthread_mutex_*(): mutexes. A mutex is a lock word waited for with futex(); the
 * error-checking and the recursive kinds remember their owner as well.
 */

#include "pthread_private.h"

__strong_alias(__libc_mutex_init,pthread_mutex_init)
__strong_alias(__libc_mutex_destroy,pthread_mutex_destroy)
__strong_alias(__libc_mutex_trylock,pthread_mutex_trylock)
__strong_alias(__libc_mutex_unlock,pthread_mutex_unlock)
__strong_alias(__libc_mutex_lock,pthread_mutex_lock)

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr)
{
	if (mutex == NULL)
		return EINVAL;
	if (attr != NULL) {
		mutex->ptm_attr = *attr;
		mutex->ptm_type = attr->ptma_type;
	} else {
		mutex->ptm_attr = defaults.mutexattr;
		mutex->ptm_type = PTHREAD_MUTEX_DEFAULT;
	}
	mutex->ptm_owner = NULL;
	mutex->ptm_recursed = 0;
	mutex->ptm_spare = 0;
	mutex->ptm_lock = 0;
	mutex->ptm_private[0] = 0;
	mutex->ptm_private[1] = 0;
	return 0;
}

int
pthread_mutex_destroy(pthread_mutex_t *mutex)
{
	if (mutex == NULL)
		return EINVAL;
	switch (mutex->ptm_type) {
	case PTHREAD_MUTEX_NORMAL:
	case PTHREAD_MUTEX_DEFAULT:
		if (mutex->ptm_lock != 0)
			return EBUSY;
		break;
	case PTHREAD_MUTEX_ERRORCHECK:
	case PTHREAD_MUTEX_RECURSIVE:
		if (mutex->ptm_owner != NULL)
			return EBUSY;
		break;
	default:
		return EINVAL;
	}
	return 0;
}

int
pthread_mutex_trylock(pthread_mutex_t *mutex)
{
	pthread_t self;

	switch (mutex->ptm_type) {
	case PTHREAD_MUTEX_NORMAL:
	case PTHREAD_MUTEX_DEFAULT:
		if (pthread_lowlevel_trylock(&mutex->ptm_lock) != 0)
			return EBUSY;
		break;
	case PTHREAD_MUTEX_ERRORCHECK:
		if (pthread_lowlevel_trylock(&mutex->ptm_lock) != 0)
			return EBUSY;
		mutex->ptm_owner = pthread_self();
		break;
	case PTHREAD_MUTEX_RECURSIVE:
		self = pthread_self();
		if (self == mutex->ptm_owner) {
			mutex->ptm_recursed++;
			break;
		}
		if (pthread_lowlevel_trylock(&mutex->ptm_lock) != 0)
			return EBUSY;
		mutex->ptm_owner = self;
		mutex->ptm_recursed = 0;
		break;
	}
	return 0;
}

int
pthread_mutex_unlock(pthread_mutex_t *mutex)
{
	int result = 0;

	switch (mutex->ptm_type) {
	case PTHREAD_MUTEX_NORMAL:
	case PTHREAD_MUTEX_DEFAULT:
		pthread_lowlevel_unlock(&mutex->ptm_lock);
		break;
	case PTHREAD_MUTEX_ERRORCHECK:
		if (pthread_self() == mutex->ptm_owner) {
			mutex->ptm_owner = NULL;
			pthread_lowlevel_unlock(&mutex->ptm_lock);
		} else {
			result = EPERM;
		}
		break;
	case PTHREAD_MUTEX_RECURSIVE:
		if (pthread_self() == mutex->ptm_owner) {
			if (mutex->ptm_recursed > 0) {
				mutex->ptm_recursed--;
			} else {
				mutex->ptm_owner = NULL;
				pthread_lowlevel_unlock(&mutex->ptm_lock);
			}
		} else {
			result = EPERM;
		}
		break;
	}
	return result;
}

int
pthread_mutex_lock(pthread_mutex_t *mutex)
{
	pthread_t self;

	switch (mutex->ptm_type) {
	case PTHREAD_MUTEX_NORMAL:
	case PTHREAD_MUTEX_DEFAULT:
		pthread_lowlevel_lock(&mutex->ptm_lock);
		break;
	case PTHREAD_MUTEX_ERRORCHECK:
		self = pthread_self();
		if (self == mutex->ptm_owner)
			return EDEADLK;
		pthread_lowlevel_lock(&mutex->ptm_lock);
		mutex->ptm_owner = self;
		break;
	case PTHREAD_MUTEX_RECURSIVE:
		self = pthread_self();
		if (self == mutex->ptm_owner) {
			mutex->ptm_recursed++;
			break;
		}
		pthread_lowlevel_lock(&mutex->ptm_lock);
		mutex->ptm_owner = self;
		mutex->ptm_recursed = 0;
		break;
	default:
		return EINVAL;
	}
	return 0;
}
