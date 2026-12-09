/*
 * pthread_barrierattr_*(): the attributes of a barrier.
 */

#include "pthread_private.h"

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_barrierattr_init(pthread_barrierattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	*attr = defaults.barrierattr;
	return 0;
}

int
pthread_barrierattr_destroy(pthread_barrierattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	return 0;
}

int
pthread_barrierattr_getpshared(const pthread_barrierattr_t *attr, int *pshared)
{
	if (attr == NULL || pshared == NULL)
		return EINVAL;
	*pshared = attr->ptba_pshared;
	return 0;
}

/* The threads are processes that share their memory: the one sharing there is. */
int
pthread_barrierattr_setpshared(pthread_barrierattr_t *attr, int pshared)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)pshared > PTHREAD_PROCESS_SHARED)
		return EINVAL;
	if (pshared == PTHREAD_PROCESS_SHARED) {
		attr->ptba_pshared = pshared;
		return 0;
	}
	return ENOTSUP;
}
