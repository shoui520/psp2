/*
 * sem_*(): the unnamed semaphores. The count is changed by compare-and-exchange, and a
 * thread that finds it zero sleeps on it with futex().
 */

#include <sys/time.h>

#include <limits.h>
#include <semaphore.h>

#include "pthread_private.h"

int
sem_getvalue(sem_t *sem, int *value)
{
	if (sem == NULL || value == NULL || sem->sem_magic != _SEM_MAGIC) {
		errno = EINVAL;
		return -1;
	}
	*value = sem->sem_count;
	return 0;
}

int
sem_trywait(sem_t *sem)
{
	int count;

	if (sem == NULL || sem->sem_magic != _SEM_MAGIC) {
		errno = EINVAL;
		return -1;
	}
	do {
		count = sem->sem_count;
		if (count <= 0) {
			errno = EAGAIN;
			return -1;
		}
	} while (!pthread_cas(&sem->sem_count, count, count - 1));
	return 0;
}

int
sem_destroy(sem_t *sem)
{
	if (sem == NULL || sem->sem_magic != _SEM_MAGIC) {
		errno = EINVAL;
		return -1;
	}
	sem->sem_magic = 0;
	return 0;
}

int
sem_init(sem_t *sem, int pshared, unsigned int value)
{
	if (sem == NULL) {
		errno = EINVAL;
		return -1;
	}
	if ((int)value < 0) {
		errno = EINVAL;
		return -1;
	}
	sem->sem_count = value;
	sem->sem_magic = _SEM_MAGIC;
	sem->sem_reserved = 0;
	return 0;
}

int
sem_post(sem_t *sem)
{
	int count;

	if (sem == NULL || sem->sem_magic != _SEM_MAGIC) {
		errno = EINVAL;
		return -1;
	}
	if (sem->sem_count == SEM_VALUE_MAX) {
		errno = ERANGE;
		return -1;
	}
	do {
		count = sem->sem_count;
	} while (!pthread_cas(&sem->sem_count, count, count + 1));
	futex(&sem->sem_count, FUTEX_WAKE, INT_MAX, NULL);
	return 0;
}

int
sem_wait(sem_t *sem)
{
	int count, canceltype;

	if (sem == NULL || sem->sem_magic != _SEM_MAGIC) {
		errno = EINVAL;
		return -1;
	}
	do {
		while ((count = sem->sem_count) <= 0) {
			pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &canceltype);
			futex(&sem->sem_count, FUTEX_WAIT, 0, NULL);
			pthread_setcanceltype(canceltype, NULL);
		}
	} while (!pthread_cas(&sem->sem_count, count, count - 1));
	return 0;
}

int
sem_timedwait(sem_t *sem, const struct timespec *abstime)
{
	struct timeval now;
	struct timespec timeout;
	int count, canceltype, result, error;

	if (sem == NULL || sem->sem_magic != _SEM_MAGIC) {
		errno = EINVAL;
		return -1;
	}
	if ((unsigned long)abstime->tv_nsec >= 1000000000) {
		errno = EINVAL;
		return -1;
	}
	for (;;) {
		count = sem->sem_count;
		if (count <= 0) {
			gettimeofday(&now, NULL);
			timeout.tv_nsec = abstime->tv_nsec - now.tv_usec * 1000;
			timeout.tv_sec = abstime->tv_sec - now.tv_sec;
			pthread_timespec_normalize(&timeout);
			if (timeout.tv_sec < 0) {
				errno = ETIMEDOUT;
				return -1;
			}
			pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &canceltype);
			result = futex(&sem->sem_count, FUTEX_WAIT, 0, &timeout);
			error = errno;
			pthread_setcanceltype(canceltype, NULL);
			if (result != 0) {
				if (error == ETIMEDOUT) {
					errno = error;
					return -1;
				}
			}
			continue;
		}
		if (pthread_cas(&sem->sem_count, count, count - 1))
			return 0;
	}
}
