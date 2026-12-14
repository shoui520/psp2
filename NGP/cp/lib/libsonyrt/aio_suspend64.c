/*
 * aio_suspend64(): aio_suspend() for control blocks with a 64-bit offset.
 */

#include <sys/time.h>

#include "aio_request.h"

/* The thread was cancelled while it waited: its waiters leave the requests. */
static void
aio_suspend_cleanup(void *arg)
{
	struct aio_suspend_cleanup *cleanup = arg;
	int nent = cleanup->nent;
	struct aio_request *request;
	struct aio_waiter **link, *waiter;
	cond_t *cond = NULL;
	int i;

	for (i = 0; i < nent; i++) {
		request = cleanup->requests[i];
		if (request == NULL || request->aiocb == NULL ||
		    request->aiocb->__aio_error != EINPROGRESS)
			continue;
		link = &request->waiters;
		waiter = request->waiters;
		while (waiter != NULL) {
			if (&cleanup->waiters[i] == waiter) {
				if (cond == NULL)
					cond = waiter->cond;
				*link = waiter->next;
				break;
			}
			link = &waiter->next;
			waiter = waiter->next;
		}
	}
	free(cleanup);
	if (cond != NULL)
		cond_destroy(cond);
	mutex_unlock(&aio_mutex);
}

/* The time a wait of the given length ends at. */
struct timespec
aio64_abstime(const struct timespec *timeout)
{
	struct timespec abstime;
	struct timeval now;

	gettimeofday(&now, NULL);
	abstime.tv_nsec = now.tv_usec * 1000 + timeout->tv_nsec;
	abstime.tv_sec = timeout->tv_sec + now.tv_sec;
	if (abstime.tv_nsec > 999999999) {
		abstime.tv_nsec -= 1000000000;
		abstime.tv_sec++;
	}
	return abstime;
}

int
aio_suspend64(const struct aiocb64 *const list[], int nent, const struct timespec *timeout)
{
	cond_t cond = COND_INITIALIZER;
	struct aio_waiter waiters[nent];
	struct aio_request *requests[nent];
	struct aio_suspend_cleanup *cleanup;
	struct aio_waiter **link, *waiter;
	struct timespec abstime;
	int i, waiting = 0, result;

	mutex_lock(&aio_mutex);
	for (i = 0; i < nent; i++) {
		if (list[i] != NULL) {
			if (list[i]->__aio_error != EINPROGRESS) {
				/* one is over already */
				cond_destroy(&cond);
				mutex_unlock(&aio_mutex);
				return 0;
			}
			requests[i] = aio_request_find((const struct aiocb *)list[i]);
			if (requests[i] != NULL) {
				requests[i]->state |= AIO_REQUEST_NOTIFY;
				waiting++;
				waiters[i].next = requests[i]->waiters;
				waiters[i].cond = &cond;
				requests[i]->waiters = &waiters[i];
			}
		} else {
			requests[i] = NULL;
		}
	}

	if (waiting == 0) {
		result = 0;
	} else {
		cleanup = malloc(sizeof(*cleanup));
		if (cleanup == NULL) {
			errno = EAGAIN;
			mutex_unlock(&aio_mutex);
			return -1;
		}
		cleanup->nent = nent;
		cleanup->requests = requests;
		cleanup->waiters = waiters;
		pthread_cleanup_push(aio_suspend_cleanup, cleanup);
		if (timeout == NULL) {
			result = cond_wait(&cond, &aio_mutex);
		} else {
			abstime = aio64_abstime(timeout);
			result = cond_timedwait(&cond, &aio_mutex, &abstime);
		}
		free(cleanup);
		pthread_cleanup_pop(0);
	}

	for (i = 0; i < nent; i++) {
		if (list[i] == NULL || list[i]->__aio_error != EINPROGRESS)
			continue;
		requests[i]->state &= ~AIO_REQUEST_NOTIFY;
		for (link = &requests[i]->waiters; (waiter = *link) != NULL;
		    link = &waiter->next) {
			if (waiter == &waiters[i]) {
				*link = waiter->next;
				break;
			}
		}
	}
	cond_destroy(&cond);
	if (result != 0) {
		if (result == ETIMEDOUT)
			result = EAGAIN;
		errno = result;
		result = -1;
	}
	mutex_unlock(&aio_mutex);
	return result;
}
