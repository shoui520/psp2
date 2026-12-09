/*
 * The keys of thread-specific data: one table for the process, and in each thread an
 * array of values that grows 16 keys at a time.
 */

#include <stdlib.h>
#include <string.h>

#include "pthread_private.h"

__strong_alias(__libc_thr_getspecific,pthread_getspecific)
__strong_alias(__libc_thr_setspecific,pthread_setspecific)
__strong_alias(__libc_thr_keydelete,pthread_key_delete)
__strong_alias(__libc_thr_keycreate,pthread_key_create)

#define	PTHREAD_KEYS_MAX	1024
#define	KEY_VALUES_STEP		16	/* the values of a thread are added by this many */
#define	KEY_DESTRUCTOR_ROUNDS	4	/* POSIX's PTHREAD_DESTRUCTOR_ITERATIONS */

struct pthread_key {
	int	used;
	void	(*destructor)(void *);
};

static int key_lock = 0;
static struct pthread_key keys[PTHREAD_KEYS_MAX];

void *
pthread_getspecific(pthread_key_t key)
{
	struct __pthread_st *self = pthread_thread_self();
	void *value = NULL;

	if (self == NULL)
		return NULL;
	if (key < 0 || key >= PTHREAD_KEYS_MAX)
		return NULL;
	if (!keys[key].used)
		return NULL;
	if (key < self->pt_nspecific)
		value = self->pt_specific[key];
	return value;
}

int
pthread_setspecific(pthread_key_t key, const void *value)
{
	struct __pthread_st *self = pthread_thread_self();
	void **values;
	int count;

	if (self == NULL)
		return EINVAL;
	if (key < 0 || key >= PTHREAD_KEYS_MAX)
		return EINVAL;
	if (!keys[key].used)
		return EINVAL;
	count = (key & ~(KEY_VALUES_STEP - 1)) + KEY_VALUES_STEP;
	if (key >= self->pt_nspecific) {
		values = realloc(self->pt_specific, count * sizeof(void *));
		if (values == NULL)
			return ENOMEM;
		memset(values + self->pt_nspecific, 0,
		    (count - self->pt_nspecific) * sizeof(void *));
		self->pt_specific = values;
		self->pt_nspecific = count;
	}
	self->pt_specific[key] = (void *)value;
	return 0;
}

int
pthread_key_delete(pthread_key_t key)
{
	int result;

	if (key >= PTHREAD_KEYS_MAX)
		return EINVAL;
	pthread_lowlevel_lock(&key_lock);
	if (!keys[key].used) {
		result = EINVAL;
	} else {
		keys[key].used = 0;
		pthread_key_clear(key);
		result = 0;
	}
	pthread_lowlevel_unlock(&key_lock);
	return result;
}

int
pthread_key_create(pthread_key_t *key, void (*destructor)(void *))
{
	int number;

	if (key == NULL)
		return EINVAL;
	pthread_lowlevel_lock(&key_lock);
	number = 0;
	while (keys[number].used) {
		if (++number == PTHREAD_KEYS_MAX) {
			pthread_lowlevel_unlock(&key_lock);
			return EAGAIN;
		}
	}
	keys[number].destructor = destructor;
	keys[number].used = 1;
	*key = number;
	pthread_lowlevel_unlock(&key_lock);
	return 0;
}

/*
 * The destructors of an exiting thread's values, called until none is left to call or
 * four times over, and the array of values freed.
 */
void
pthread_key_destroy_values(struct __pthread_st *thread)
{
	void (*destructor)(void *);
	void *value;
	int used, number, called, round = 0;

	do {
		called = 0;
		for (number = 0; number < thread->pt_nspecific; number++) {
			pthread_lowlevel_lock(&key_lock);
			destructor = keys[number].destructor;
			value = thread->pt_specific[number];
			used = keys[number].used;
			pthread_lowlevel_unlock(&key_lock);
			if (used && destructor != NULL && value != NULL) {
				thread->pt_specific[number] = NULL;
				destructor(value);
				called = 1;
			}
		}
	} while (called && ++round < KEY_DESTRUCTOR_ROUNDS);
	if (thread->pt_specific != NULL)
		free(thread->pt_specific);
}
