/*
 * pthread_rwlockattr_*(): the attributes of a read-write lock.
 */

#include "pthread_private.h"

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_rwlockattr_init(pthread_rwlockattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	*attr = defaults.rwlockattr;
	return 0;
}

int
pthread_rwlockattr_destroy(pthread_rwlockattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	return 0;
}

int
pthread_rwlockattr_getpshared(const pthread_rwlockattr_t *attr, int *pshared)
{
	if (attr == NULL || pshared == NULL)
		return EINVAL;
	*pshared = attr->ptra_pshared;
	return 0;
}

/* The threads are processes that share their memory: the one sharing there is. */
int
pthread_rwlockattr_setpshared(pthread_rwlockattr_t *attr, int pshared)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)pshared > PTHREAD_PROCESS_SHARED)
		return EINVAL;
	if (pshared == PTHREAD_PROCESS_SHARED) {
		attr->ptra_pshared = pshared;
		return 0;
	}
	return ENOTSUP;
}
