/*
 * Cancellation: the cleanup handlers, the calls a thread can be cancelled in, and
 * pthread_cancel().
 */

#include <stdarg.h>

#include "pthread_private.h"

__strong_alias(__libc_thr_setcanceltype,pthread_setcanceltype)
__strong_alias(__libc_thr_setcancelstate,pthread_setcancelstate)

/*
 * The thread's handlers taken off: the one of a wait on a condition is called, the
 * others when asked.
 */
void
pthread_cleanup_run(struct __pthread_st *thread, int execute)
{
	struct pthread_cleanup *cleanup;

	if (thread->pt_cond_cleanup != NULL) {
		thread->pt_cond_cleanup->function(thread->pt_cond_cleanup->argument);
		thread->pt_cond_cleanup = NULL;
	}
	while ((cleanup = thread->pt_cleanup) != NULL) {
		thread->pt_cleanup = cleanup->next;
		if (execute)
			cleanup->function(cleanup->argument);
		free(cleanup);
	}
}

void
pthread_cleanup_run_all(struct __pthread_st *thread)
{
	struct pthread_cleanup *cleanup;

	if (thread->pt_cond_cleanup != NULL) {
		thread->pt_cond_cleanup->function(thread->pt_cond_cleanup->argument);
		thread->pt_cond_cleanup = NULL;
	}
	while ((cleanup = thread->pt_cleanup) != NULL) {
		thread->pt_cleanup = cleanup->next;
		cleanup->function(cleanup->argument);
		free(cleanup);
	}
}

/* A handler the caller keeps, taken off when it is the thread's first. */
void
pthread_cleanup_pop_static(struct pthread_cleanup *cleanup, int execute)
{
	struct __pthread_st *self = pthread_self();

	if (self->pt_cleanup != cleanup)
		return;
	self->pt_cleanup = cleanup->next;
	if (execute)
		cleanup->function(cleanup->argument);
}

void
pthread_cleanup_push_static(struct pthread_cleanup *cleanup)
{
	struct __pthread_st *self = pthread_self();

	cleanup->next = self->pt_cleanup;
	self->pt_cleanup = cleanup;
}

void
pthread_cleanup_pop(int execute)
{
	struct __pthread_st *self = pthread_self();
	struct pthread_cleanup *cleanup = self->pt_cleanup;

	if (cleanup == NULL)
		return;
	self->pt_cleanup = cleanup->next;
	if (execute)
		cleanup->function(cleanup->argument);
	free(cleanup);
}

void
pthread_cleanup_push(void (*function)(void *), void *argument)
{
	struct __pthread_st *self = pthread_self();
	struct pthread_cleanup *cleanup;

	cleanup = malloc(sizeof(*cleanup));
	if (cleanup != NULL) {
		cleanup->function = function;
		cleanup->next = self->pt_cleanup;
		cleanup->argument = argument;
		self->pt_cleanup = cleanup;
	}
}

void
pthread_testcancel(void)
{
	struct __pthread_st *self = pthread_self();

	if (self == NULL)
		return;
	if (self->pt_cancel.cancel.state != PTHREAD_CANCEL_ENABLE)
		return;
	if (!self->pt_cancel_requested)
		return;
	if (self->pt_exiting)
		return;
	self->pt_exiting++;
	pthread_exit(PTHREAD_CANCELED);
}

static void
cancel_leave(void)
{
	pthread_testcancel();
}

static void
cancel_enter(void)
{
	pthread_testcancel();
}

/*
 * The C library's calls that wait: a thread can be cancelled before and after them.
 * The C library has each of them under a second name.
 */
#define	CANCELLABLE(type, name, parameters, arguments)			\
	type slibc_##name parameters;					\
	type name parameters __attribute__((__weak__));			\
	type								\
	name parameters							\
	{								\
		type result;						\
									\
		cancel_enter();						\
		result = slibc_##name arguments;			\
		cancel_leave();						\
		return result;						\
	}

struct dirent;
struct dirent64;
struct sockaddr;

CANCELLABLE(int, scandir64, (const char *name, struct dirent64 ***list,
    int (*select)(const struct dirent64 *), int (*compare)(const void *, const void *)),
    (name, list, select, compare))
CANCELLABLE(int, scandir, (const char *name, struct dirent ***list,
    int (*select)(const struct dirent *), int (*compare)(const void *, const void *)),
    (name, list, select, compare))
CANCELLABLE(int, fsync, (int fd), (fd))
CANCELLABLE(ssize_t, sendto, (int fd, const void *message, size_t length, int flags,
    const struct sockaddr *address, socklen_t address_length),
    (fd, message, length, flags, address, address_length))
CANCELLABLE(ssize_t, send, (int fd, const void *message, size_t length, int flags),
    (fd, message, length, flags))
CANCELLABLE(ssize_t, recvfrom, (int fd, void *message, size_t length, int flags,
    struct sockaddr *address, socklen_t *address_length),
    (fd, message, length, flags, address, address_length))
CANCELLABLE(ssize_t, recv, (int fd, void *message, size_t length, int flags),
    (fd, message, length, flags))
CANCELLABLE(int, connect, (int fd, const struct sockaddr *address,
    socklen_t address_length), (fd, address, address_length))
CANCELLABLE(int, accept, (int fd, struct sockaddr *address, socklen_t *address_length),
    (fd, address, address_length))
CANCELLABLE(pid_t, waitpid, (pid_t pid, int *status, int options),
    (pid, status, options))
CANCELLABLE(pid_t, wait, (int *status), (status))
CANCELLABLE(int, system, (const char *command), (command))
CANCELLABLE(ssize_t, pwrite, (int fd, const void *data, size_t length, off_t offset),
    (fd, data, length, offset))
CANCELLABLE(ssize_t, pread, (int fd, void *data, size_t length, off_t offset),
    (fd, data, length, offset))
CANCELLABLE(int, clock_nanosleep, (clockid_t clock, int flags,
    const struct timespec *request, struct timespec *remain),
    (clock, flags, request, remain))
CANCELLABLE(int, nanosleep, (const struct timespec *request, struct timespec *remain),
    (request, remain))
CANCELLABLE(off64_t, lseek64, (int fd, off64_t offset, int whence), (fd, offset, whence))
CANCELLABLE(off_t, lseek, (int fd, off_t offset, int whence), (fd, offset, whence))
CANCELLABLE(int, close, (int fd), (fd))
CANCELLABLE(ssize_t, write, (int fd, const void *data, size_t length), (fd, data, length))
CANCELLABLE(ssize_t, read, (int fd, void *data, size_t length), (fd, data, length))

/* The calls with variable arguments pass the one they can have. */
#define	CANCELLABLE_VARIADIC(name, type, parameter)			\
	int slibc_##name(type, int, ...);				\
	int name(type, int, ...) __attribute__((__weak__));		\
	int								\
	name(type parameter, int request, ...)				\
	{								\
		va_list ap;						\
		int value, result;					\
									\
		cancel_enter();						\
		va_start(ap, request);					\
		value = va_arg(ap, int);				\
		result = slibc_##name(parameter, request, value);	\
		va_end(ap);						\
		cancel_leave();						\
		return result;						\
	}

CANCELLABLE_VARIADIC(fcntl, int, fd)
CANCELLABLE_VARIADIC(open64, const char *, path)
CANCELLABLE_VARIADIC(open, const char *, path)

int
pthread_setcanceltype(int type, int *oldtype)
{
	struct __pthread_st *self = pthread_self();

	if (type != PTHREAD_CANCEL_DEFERRED && type != PTHREAD_CANCEL_ASYNCHRONOUS)
		return EINVAL;
	if (oldtype != NULL)
		*oldtype = self->pt_cancel.cancel.type;
	self->pt_cancel.cancel.type = type;
	if (self->pt_cancel_requested && !self->pt_exiting &&
	    self->pt_cancel.word == PTHREAD_CANCEL_NOW)
		pthread_signal_cancel(self);
	return 0;
}

int
pthread_setcancelstate(int state, int *oldstate)
{
	struct __pthread_st *self = pthread_self();

	if ((unsigned int)state > PTHREAD_CANCEL_DISABLE)
		return EINVAL;
	if (oldstate != NULL)
		*oldstate = self->pt_cancel.cancel.state;
	self->pt_cancel.cancel.state = state;
	if (self->pt_cancel_requested && !self->pt_exiting &&
	    self->pt_cancel.word == PTHREAD_CANCEL_NOW)
		pthread_signal_cancel(self);
	return 0;
}

int
pthread_cancel(pthread_t thread)
{
	if (!pthread_thread_valid(thread))
		return ESRCH;
	pthread_mutex_lock(&thread->pt_mutex);
	thread->pt_cancel_requested = 4;
	if (thread->pt_cancel.cancel.state == PTHREAD_CANCEL_ENABLE) {
		pthread_mutex_unlock(&thread->pt_mutex);
		pthread_signal_cancel(thread);
		return 0;
	}
	pthread_mutex_unlock(&thread->pt_mutex);
	return 0;
}
