/*
 * lio_listio64(): lio_listio() for control blocks with a 64-bit offset.
 */

#include "aio_request.h"

int
lio_listio64(int mode, struct aiocb64 *const list[], int nent, struct sigevent *sigevent)
{
	struct aio_waiter waiters[nent];
	struct aio_request **requests;
	struct aio_group *group;
	struct aio_waiter *waiter;
	struct sigevent none;
	volatile int total = 0;
	int i, result = 0, oldstate;

	if ((mode != LIO_NOWAIT && mode != LIO_WAIT) || list == NULL || nent <= 0) {
		errno = EINVAL;
		return -1;
	}
	requests = calloc(nent, sizeof(*requests));
	if (requests == NULL) {
		errno = EAGAIN;
		return -1;
	}
	if (sigevent == NULL || mode == LIO_WAIT) {
		sigevent = &none;
		none.sigev_notify = SIGEV_NONE;
	}
	if (!aio_initialized)
		aio_init();

	mutex_lock(&aio_mutex);
	for (i = 0; i < nent; i++) {
		if (list[i] == NULL) {
			requests[i] = NULL;
			continue;
		}
		if (list[i]->aio_lio_opcode == LIO_NOP)
			continue;
		list[i]->aio_lio_opcode |= AIO_OPCODE_OFFSET64;
		requests[i] = aio_request_enqueue((struct aiocb *)list[i]);
		if (requests[i] != NULL)
			total++;
		else
			result = -1;
	}
	if (total == 0) {
		mutex_unlock(&aio_mutex);
		if (mode == LIO_NOWAIT)
			aio_notify(sigevent, getpid());
		return result;
	}

	{
		cond_t cond = COND_INITIALIZER;

		switch (mode) {
		case LIO_NOWAIT:
			total = 0;
			group = malloc(sizeof(*group));
			for (i = 0; i < nent; i++) {
				if (requests[i] == NULL || list[i]->aio_lio_opcode == LIO_NOP)
					continue;
				waiter = malloc(sizeof(*waiter));
				requests[i]->group = group;
				total++;
				waiter->next = requests[i]->waiters;
				waiter->cond = NULL;
				requests[i]->waiters = waiter;
			}
			group->count = total;
			group->sigevent = sigevent;
			break;
		case LIO_WAIT:
			total = 0;
			group = malloc(sizeof(*group));
			for (i = 0; i < nent; i++) {
				if (requests[i] == NULL || list[i]->aio_lio_opcode == LIO_NOP)
					continue;
				requests[i]->group = group;
				waiters[i].next = requests[i]->waiters;
				requests[i]->waiters = &waiters[i];
				waiters[i].cond = &cond;
				total++;
			}
			group->count = total;
			group->sigevent = sigevent;
			thr_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldstate);
			while (group->count > 0)
				cond_wait(&cond, &aio_mutex);
			thr_setcancelstate(oldstate, NULL);
			if (cond_destroy(&cond) != 0) {
				free(group);
				mutex_unlock(&aio_mutex);
				abort();
			}
			break;
		}
	}
	mutex_unlock(&aio_mutex);
	return result;
}
