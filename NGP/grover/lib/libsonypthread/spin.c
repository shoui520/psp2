/*
 * Spin locks: one word, taken by waiting in a loop.
 */

#include "pthread_private.h"

int
pthread_spin_init(pthread_spinlock_t *lock, int pshared)
{
	if (lock == NULL)
		return EINVAL;
	lock->pts_lock = 0;
	return 0;
}

int
pthread_spin_destroy(pthread_spinlock_t *lock)
{
	if (lock == NULL)
		return EINVAL;
	return 0;
}

int
pthread_spin_lock(pthread_spinlock_t *lock)
{
	while (!pthread_cas(&lock->pts_lock, 0, 1))
		continue;
	return 0;
}

int
pthread_spin_trylock(pthread_spinlock_t *lock)
{
	int held;

	held = lock->pts_lock;
	while (!pthread_cas(&lock->pts_lock, held, 1))
		held = lock->pts_lock;
	return held != 0 ? EBUSY : 0;
}

int
pthread_spin_unlock(pthread_spinlock_t *lock)
{
	int held;

	held = lock->pts_lock;
	while (!pthread_cas(&lock->pts_lock, held, 0))
		held = lock->pts_lock;
	return 0;
}
