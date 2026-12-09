/*
 * pthread_mutexattr_*(): the attributes of a mutex.
 */

#include "pthread_private.h"

__strong_alias(__libc_mutexattr_init,pthread_mutexattr_init)
__strong_alias(__libc_mutexattr_destroy,pthread_mutexattr_destroy)
__strong_alias(__libc_mutexattr_settype,pthread_mutexattr_settype)
__strong_alias(pthread_mutexattr_getkind_np,pthread_mutexattr_gettype)
__strong_alias(pthread_mutexattr_setkind_np,pthread_mutexattr_settype)

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	*attr = defaults.mutexattr;
	return 0;
}

int
pthread_mutexattr_destroy(pthread_mutexattr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	return 0;
}

int
pthread_mutexattr_getprotocol(const pthread_mutexattr_t *attr, int *protocol)
{
	if (attr == NULL || protocol == NULL)
		return EINVAL;
	*protocol = attr->ptma_protocol;
	return 0;
}

/* No priority is inherited or kept: the one protocol there is. */
int
pthread_mutexattr_setprotocol(pthread_mutexattr_t *attr, int protocol)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)protocol > PTHREAD_PRIO_PROTECT)
		return EINVAL;
	if (protocol == PTHREAD_PRIO_NONE) {
		attr->ptma_protocol = protocol;
		return 0;
	}
	return ENOTSUP;
}

int
pthread_mutexattr_getpshared(const pthread_mutexattr_t *attr, int *pshared)
{
	if (attr == NULL || pshared == NULL)
		return EINVAL;
	*pshared = attr->ptma_pshared;
	return 0;
}

/* The threads are processes that share their memory: the one sharing there is. */
int
pthread_mutexattr_setpshared(pthread_mutexattr_t *attr, int pshared)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)pshared > PTHREAD_PROCESS_SHARED)
		return EINVAL;
	if (pshared == PTHREAD_PROCESS_SHARED) {
		attr->ptma_pshared = pshared;
		return 0;
	}
	return ENOTSUP;
}

int
pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *type)
{
	if (attr == NULL || type == NULL)
		return EINVAL;
	*type = attr->ptma_type;
	return 0;
}

int
pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type)
{
	if (attr == NULL)
		return EINVAL;
	attr->ptma_type = type;
	return 0;
}
