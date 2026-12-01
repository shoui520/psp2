/*
 * libsonyrt: the request list of asynchronous input and output, and the worker threads
 * that carry the requests out.
 */

#include <stdio.h>

#include "aio_request.h"

mutex_t aio_mutex = { { 0, 1, _PTHREAD_MUTEX_DEFAULT, 0 }, PTHREAD_MUTEX_RECURSIVE };
cond_t aio_cond = COND_INITIALIZER;
struct aio_request *aio_request_list = NULL;
int aio_initialized = 0;
struct aio_request *aio_free_list = NULL;
/* how long a worker without a request waits before it exits, in nanoseconds */
long long aio_idle_time = 0;
static int aio_threads = 0;

void
aio_request_free(struct aio_request *request)
{
	request->next = aio_free_list;
	request->state = AIO_REQUEST_FREE;
	aio_free_list = request;
}

void
aio_request_unlink(struct aio_request *request)
{
	if (request->prev != NULL)
		request->prev->next = request->next;
	else
		aio_request_list = request->next;
	if (request->next != NULL)
		request->next->prev = request->prev;
}

struct aio_request *
aio_request_find(const struct aiocb *aiocb)
{
	struct aio_request *request = aio_request_list;

	while (request != NULL && request->aiocb != aiocb)
		request = request->next;
	return request;
}

void
aio_request_free_all(void)
{
	struct aio_request *request, *next;

	for (request = next = aio_request_list; request != NULL; request = next) {
		next = next->next;
		if (request->waiters != NULL)
			free(request->waiters);
		free(request);
	}
}

/*
 * The notification of a finished request, or of a finished lio_listio() call, to the
 * process that asked.
 */
int
aio_notify(struct sigevent *sigevent, pid_t pid)
{
	pthread_attr_t attr, *attrp;
	pthread_t thread;
	int result = 0;

	if (sigevent->sigev_notify == SIGEV_THREAD) {
		attrp = sigevent->sigev_notify_attributes;
		if (attrp == NULL) {
			pthread_attr_init(&attr);
			pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
			attrp = &attr;
		}
		if (pthread_create(&thread, attrp,
		    (void *(*)(void *))sigevent->sigev_notify_function, sigevent) < 0)
			result = -1;
	} else if (sigevent->sigev_notify == SIGEV_SIGNAL) {
		if (sigqueue_aio(pid, sigevent->sigev_signo, sigevent->sigev_value) < 0)
			result = -1;
	} else if (sigevent->sigev_notify != SIGEV_NONE) {
		errno = EINVAL;
		result = -1;
	}
	return result;
}

/*
 * A request is over: everyone waiting for it is woken, and the notifications due are
 * sent.
 */
void
aio_request_complete(struct aio_request *request)
{
	struct aio_waiter *waiter = request->waiters, *next;
	pid_t pid = request->pid;
	struct aiocb *aiocb = request->aiocb;

	if (waiter == NULL) {
		if (aio_notify(&aiocb->aio_sigevent, pid) != 0) {
			aiocb->__aio_error = errno;
			aiocb->__aio_return = -1;
		}
		return;
	}
	for (; waiter != NULL; waiter = next) {
		next = waiter->next;
		if (waiter->cond != NULL) {
			cond_signal(waiter->cond);
			if (request->state & AIO_REQUEST_NOTIFY) {
				aio_notify(&request->aiocb->aio_sigevent, pid);
				request->state &= ~AIO_REQUEST_NOTIFY;
			}
		}
		if (request->group != NULL) {
			request->group->count--;
			if (request->group->count == 0) {
				aio_notify(request->group->sigevent, pid);
				free(request->group);
				request->group = NULL;
			}
		}
	}
}

/*
 * A worker thread: it carries out its request and then the ones behind it, waits for
 * more for the idle time, and exits.
 */
static void *
handle_aio_requests(void *arg)
{
	struct aio_request *request = arg, *next;
	struct aiocb *aiocb;
	struct timespec idle, abstime;
	int fildes, opcode;

	for (;;) {
		request->state = (request->state & ~AIO_REQUEST_QUEUED) | AIO_REQUEST_RUNNING;
		aiocb = request->aiocb;
		fildes = aiocb->aio_fildes;
		opcode = aiocb->aio_lio_opcode;
		errno = 0;
		switch (opcode & AIO_OPCODE_MASK) {
		case LIO_READ:
			do {
				if (aiocb->aio_lio_opcode & AIO_OPCODE_OFFSET64)
					aiocb->__aio_return = pread64(fildes, aiocb->aio_buf,
					    aiocb->aio_nbytes, aiocb->__aio_offset64);
				else
					aiocb->__aio_return = pread(fildes, aiocb->aio_buf,
					    aiocb->aio_nbytes, aiocb->aio_offset);
			} while (aiocb->__aio_return == -1 && errno == EINTR);
			/* not a file with a position */
			if (errno == ESPIPE && aiocb->__aio_return == -1) {
				do {
					aiocb->__aio_return = read(fildes, aiocb->aio_buf,
					    aiocb->aio_nbytes);
				} while (aiocb->__aio_return == -1 && errno == EINTR);
			}
			break;
		case LIO_WRITE:
			do {
				if (aiocb->aio_lio_opcode & AIO_OPCODE_OFFSET64)
					aiocb->__aio_return = pwrite64(fildes, aiocb->aio_buf,
					    aiocb->aio_nbytes, aiocb->__aio_offset64);
				else
					aiocb->__aio_return = pwrite(fildes, aiocb->aio_buf,
					    aiocb->aio_nbytes, aiocb->aio_offset);
			} while (aiocb->__aio_return == -1 && errno == EINTR);
			if (errno == ESPIPE && aiocb->__aio_return == -1) {
				do {
					aiocb->__aio_return = write(fildes, aiocb->aio_buf,
					    aiocb->aio_nbytes);
				} while (aiocb->__aio_return == -1 && errno == EINTR);
			}
			break;
		case AIO_OPCODE_SYNC:
			do {
				aiocb->__aio_return = fsync(fildes);
			} while (aiocb->__aio_return == -1 && errno == EINTR);
			break;
		case AIO_OPCODE_DSYNC:
			do {
				aiocb->__aio_return = fdatasync(fildes);
			} while (aiocb->__aio_return == -1 && errno == EINTR);
			break;
		default:
			errno = EINVAL;
			aiocb->__aio_return = -1;
			break;
		}

		mutex_lock(&aio_mutex);
		if (aiocb->__aio_return == -1)
			aiocb->__aio_error = errno;
		else
			aiocb->__aio_error = 0;
		aio_request_complete(request);
		aio_request_unlink(request);
		request->state = (request->state & ~(AIO_REQUEST_QUEUED | AIO_REQUEST_RUNNING)) |
		    AIO_REQUEST_DONE;
		next = request->next;
		if (next != NULL) {
			aio_request_free(request);
		} else {
			aio_request_free(request);
			idle.tv_sec = 0;
			idle.tv_nsec = aio_idle_time;
			for (;;) {
				abstime = aio_abstime(&idle);
				cond_timedwait(&aio_cond, &aio_mutex, &abstime);
				if (idle.tv_nsec == AIO_IDLE_FOREVER) {
					/* never exits */
					next = aio_request_list;
					if (next == NULL)
						continue;
					break;
				}
				next = aio_request_list;
				if (next != NULL)
					break;
				aio_threads--;
				mutex_unlock(&aio_mutex);
				thr_exit(NULL);
			}
		}
		request = next;
		mutex_unlock(&aio_mutex);
	}
}

/* The idle time of the workers, from the configuration file (microseconds). */
void
aio_init(void)
{
	FILE *file;
	char line[64];
	int microseconds;

	mutex_lock(&aio_mutex);
	if (aio_initialized) {
		mutex_unlock(&aio_mutex);
		return;
	}
	file = fopen("/etc/sslibc_aio.conf", "r");
	if (file == NULL) {
		aio_idle_time = 5000000;
	} else {
		fgets(line, sizeof(line), file);
		microseconds = atoi(line);
		if (microseconds == 0)
			aio_idle_time = AIO_IDLE_FOREVER;
		else
			aio_idle_time = microseconds * 1000;
	}
	aio_initialized++;
	mutex_unlock(&aio_mutex);
}

/*
 * A request for a control block, put on the list by its priority; a worker thread is
 * started for it when none runs.
 */
struct aio_request *
aio_request_enqueue(struct aiocb *aiocb)
{
	struct aio_request *request, *last;
	pthread_attr_t attr;
	pthread_t thread;
	int error;

	if (!aio_initialized)
		aio_init();
	mutex_lock(&aio_mutex);
	last = aio_request_list;
	request = aio_free_list;
	if (request == NULL) {
		request = malloc(sizeof(*request));
		if (request == NULL) {
			mutex_unlock(&aio_mutex);
			errno = EAGAIN;
			return NULL;
		}
		request->next = aio_free_list;
		aio_free_list = request;
	}
	aio_free_list = request->next;
	aiocb->__aio_error = EINPROGRESS;
	aiocb->__aio_return = 0;
	request->aiocb = aiocb;
	request->state = 0;
	request->waiters = NULL;
	request->group = NULL;
	request->pid = getpid();
	aiocb->aio_reqprio = 0;

	if (last == NULL || last->aiocb->aio_reqprio < 0) {
		request->prev = NULL;
		request->next = aio_request_list;
		if (aio_request_list != NULL)
			aio_request_list->prev = request;
		aio_request_list = request;
	} else {
		while (last->next != NULL &&
		    last->next->aiocb->aio_reqprio >= 0)
			last = last->next;
		request->next = last->next;
		request->prev = last;
		if (last->next != NULL)
			last->next->prev = request;
		last->next = request;
	}

	if (aio_request_list == request && aio_threads == 0) {
		request->state = (request->state & ~AIO_REQUEST_QUEUED) | AIO_REQUEST_RUNNING;
		pthread_attr_init(&attr);
		pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
		error = pthread_create(&thread, &attr, handle_aio_requests, request);
		pthread_attr_destroy(&attr);
		if (error == 0)
			aio_threads++;
		else
			printf("handle_aio_requests:Thread Creation Failed errno= %d:\n", error);
	} else {
		request->state = (request->state & ~AIO_REQUEST_RUNNING) | AIO_REQUEST_QUEUED;
		if (aio_threads > 0)
			cond_signal(&aio_cond);
	}
	mutex_unlock(&aio_mutex);
	return request;
}
