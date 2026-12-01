/*
 * pthread_condattr_*(): the attributes of a condition variable.
 */

#include "pthread_private.h"

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_condattr_init(pthread_condattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	*attr = defaults.condattr;
	return 0;
}

int
pthread_condattr_destroy(pthread_condattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	return 0;
}

int
pthread_condattr_getpshared(const pthread_condattr_t *attr, int *pshared)
{
	if (attr == NULL || pshared == NULL)
		return EINVAL;
	*pshared = attr->ptca_pshared;
	return 0;
}

/* The threads are processes that share their memory: the one sharing there is. */
int
pthread_condattr_setpshared(pthread_condattr_t *attr, int pshared)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)pshared > PTHREAD_PROCESS_SHARED)
		return EINVAL;
	if (pshared == PTHREAD_PROCESS_SHARED) {
		attr->ptca_pshared = pshared;
		return 0;
	}
	return ENOTSUP;
}
