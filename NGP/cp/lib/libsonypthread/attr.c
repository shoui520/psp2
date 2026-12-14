/*
 * pthread_attr_*(): the attributes a thread is created with.
 */

#include <sched.h>

#include "pthread_private.h"

static const struct pthread_defaults defaults = PTHREAD_DEFAULTS;

int
pthread_attr_init(pthread_attr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	*attr = defaults.attr;
	return 0;
}

int
pthread_attr_destroy(pthread_attr_t *attr)
{
	if (attr == NULL)
		return EINVAL;
	return 0;
}

int
pthread_attr_getdetachstate(const pthread_attr_t *attr, int *detachstate)
{
	if (attr == NULL || detachstate == NULL)
		return EINVAL;
	*detachstate = attr->pta_detachstate;
	return 0;
}

int
pthread_attr_setdetachstate(pthread_attr_t *attr, int detachstate)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)detachstate > PTHREAD_CREATE_DETACHED)
		return EINVAL;
	attr->pta_detachstate = detachstate;
	return 0;
}

int
pthread_attr_getinheritsched(const pthread_attr_t *attr, int *inheritsched)
{
	if (attr == NULL || inheritsched == NULL)
		return EINVAL;
	*inheritsched = attr->pta_inheritsched;
	return 0;
}

int
pthread_attr_setinheritsched(pthread_attr_t *attr, int inheritsched)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)inheritsched > PTHREAD_EXPLICIT_SCHED)
		return EINVAL;
	attr->pta_inheritsched = inheritsched;
	return 0;
}

int
pthread_attr_getscope(const pthread_attr_t *attr, int *scope)
{
	if (attr == NULL || scope == NULL)
		return EINVAL;
	*scope = attr->pta_scope;
	return 0;
}

/* Every thread is a process of the kernel's: the one scope there is. */
int
pthread_attr_setscope(pthread_attr_t *attr, int scope)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)scope > PTHREAD_SCOPE_PROCESS)
		return EINVAL;
	if (scope == PTHREAD_SCOPE_SYSTEM) {
		attr->pta_scope = scope;
		return 0;
	}
	return ENOTSUP;
}

int
pthread_attr_getschedpolicy(const pthread_attr_t *attr, int *policy)
{
	if (attr == NULL || policy == NULL)
		return EINVAL;
	*policy = attr->pta_schedpolicy;
	return 0;
}

int
pthread_attr_setschedpolicy(pthread_attr_t *attr, int policy)
{
	if (attr == NULL)
		return EINVAL;
	if ((unsigned int)policy > SCHED_RR)
		return EINVAL;
	attr->pta_schedpolicy = policy;
	return 0;
}

int
pthread_attr_getschedparam(const pthread_attr_t *attr, struct sched_param *param)
{
	if (attr == NULL || param == NULL)
		return EINVAL;
	param->sched_priority = attr->pta_schedpriority;
	return 0;
}

int
pthread_attr_getstackaddr(const pthread_attr_t *attr, void **stackaddr)
{
	if (attr == NULL || stackaddr == NULL)
		return EINVAL;
	*stackaddr = attr->pta_stackaddr;
	return 0;
}

int
pthread_attr_setstackaddr(pthread_attr_t *attr, void *stackaddr)
{
	if (attr == NULL)
		return EINVAL;
	attr->pta_stackaddr = stackaddr;
	return 0;
}

int
pthread_attr_getstacksize(const pthread_attr_t *attr, size_t *stacksize)
{
	if (attr == NULL || stacksize == NULL)
		return EINVAL;
	*stacksize = attr->pta_stacksize;
	return 0;
}

int
pthread_attr_setstacksize(pthread_attr_t *attr, size_t stacksize)
{
	if (attr == NULL ||
	    stacksize - PTHREAD_STACK_MIN > PTHREAD_STACK_LIMIT - PTHREAD_STACK_MIN)
		return EINVAL;
	attr->pta_stacksize = stacksize;
	return 0;
}

/* The attributes keep the stack's top; the caller sees its lowest address. */
int
pthread_attr_getstack(const pthread_attr_t *attr, void **stackaddr, size_t *stacksize)
{
	if (attr == NULL || stackaddr == NULL || stacksize == NULL)
		return EINVAL;
	*stackaddr = (char *)attr->pta_stackaddr - attr->pta_stacksize;
	*stacksize = attr->pta_stacksize;
	return 0;
}

int
pthread_attr_setstack(pthread_attr_t *attr, void *stackaddr, size_t stacksize)
{
	if (attr == NULL ||
	    stacksize - PTHREAD_STACK_MIN > PTHREAD_STACK_LIMIT - PTHREAD_STACK_MIN)
		return EINVAL;
	attr->pta_stackaddr = (void *)(stacksize + (size_t)stackaddr);
	attr->pta_stacksize = stacksize;
	return 0;
}

int
pthread_attr_getguardsize(const pthread_attr_t *attr, size_t *guardsize)
{
	if (attr == NULL || guardsize == NULL)
		return EINVAL;
	*guardsize = attr->pta_guardsize;
	return 0;
}

int
pthread_attr_setguardsize(pthread_attr_t *attr, size_t guardsize)
{
	if (attr == NULL || attr->pta_stacksize <= guardsize)
		return EINVAL;
	attr->pta_guardsize = guardsize;
	return 0;
}

int
pthread_attr_setschedparam(pthread_attr_t *attr, const struct sched_param *param)
{
	int lowest, highest;

	if (attr == NULL || param == NULL)
		return EINVAL;
	lowest = sched_get_priority_min(attr->pta_schedpolicy);
	highest = sched_get_priority_max(attr->pta_schedpolicy);
	if (param->sched_priority < lowest || param->sched_priority > highest)
		return EINVAL;
	attr->pta_schedpriority = param->sched_priority;
	return 0;
}
