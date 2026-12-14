/*
 * The threads as the kernel has them: processes made by clone() that share the memory,
 * the files and the signal handlers, cancelled by a signal and waited for like
 * children.
 */

#include <sys/wait.h>

#include <sched.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include "pthread_private.h"

/* Linux's clone() flags and wait options the C library's headers do not have */
#define	CLONE_SETTLS		0x00080000
#define	CLONE_PARENT_SETTID	0x00100000
#define	CLONE_CHILD_CLEARTID	0x00200000
#define	WAIT_CLONE		0x80000000	/* __WCLONE */

struct pthread_event_msg event_msg = { 0 };

int
pthread_signal_cancel(struct __pthread_st *thread)
{
	return kill(thread->pt_pid, PTHREAD_SIGNAL_CANCEL);
}

void
pthread_cancel_handler_install(void)
{
	struct sigaction action;

	action.sa_handler = pthread_cancel_handler;
	sigemptyset(&action.sa_mask);
	action.sa_flags = 0;
	sigaction(PTHREAD_SIGNAL_CANCEL, &action, NULL);
}

/* The cancel signal: the thread ends when it can be cancelled at any time. */
void
pthread_cancel_handler(int signo)
{
	struct __pthread_st *self = pthread_self();

	if (self == NULL)
		return;
	if (self->pt_cancel.word != PTHREAD_CANCEL_NOW)
		return;
	self->pt_exiting = 1;
	if (thr_main())
		_exit(0);
	pthread_exit(PTHREAD_CANCELED);
}

/* A lock without waiters: one word, 1 while held. */
void
pthread_simple_unlock(int *lock)
{
	int held;

	pthread_memory_barrier();
	held = *lock;
	while (!pthread_cas(lock, held, 0))
		held = *lock;
}

int
pthread_simple_trylock(int *lock)
{
	int held;

	while ((held = *lock) == 0) {
		if (pthread_cas(lock, 0, 1))
			return held;
	}
	return EBUSY;
}

void
pthread_simple_lock(int *lock)
{
	struct timespec pause;
	int held, tries = 0;

	pthread_memory_barrier();
	for (;;) {
		held = *lock;
		while (!pthread_cas(lock, held, 1))
			held = *lock;
		if (held == 0)
			break;
		tries++;
		if ((tries & 63) != 0) {
			sched_yield();
		} else {
			pause.tv_sec = 0;
			pause.tv_nsec = 2000001;
			nanosleep(&pause, NULL);
		}
	}
}

/* The two functions the debugger stops at; event_msg says which thread. */
void
xxx_create_event(void)
{
}

void
xxx_death_event(void)
{
}

int
pthread_thread_kill(struct __pthread_st *thread, int signo)
{
	if (kill(thread->pt_pid, signo) == -1)
		return errno;
	return 0;
}

pid_t
pthread_wait_pid(pid_t pid)
{
	return slibc_waitpid(pid, NULL, WAIT_CLONE | WNOHANG);
}

/*
 * Both wait until the kernel has cleared the thread's word, looking every second, and
 * then take the thread's exit status.
 */
pid_t
pthread_thread_reap(struct __pthread_st *thread)
{
	int alive;

	while ((alive = thread->pt_alive) != 0) {
		struct timespec timeout = { 1, 0 };

		futex(&thread->pt_alive, FUTEX_WAIT, alive, &timeout);
	}
	return slibc_waitpid(thread->pt_pid, NULL, WAIT_CLONE | WNOHANG);
}

int
pthread_thread_wait(struct __pthread_st *thread)
{
	int alive;

	while ((alive = thread->pt_alive) != 0) {
		struct timespec timeout = { 1, 0 };

		futex(&thread->pt_alive, FUTEX_WAIT, alive, &timeout);
	}
	if (slibc_waitpid(thread->pt_pid, NULL, WAIT_CLONE | WNOHANG) == 0)
		slibc_waitpid(thread->pt_pid, NULL, WAIT_CLONE);
	return 0;
}

int
pthread_thread_set_pid(struct __pthread_st *thread)
{
	pid_t pid = getpid();

	if (pid == -1)
		return 1;
	thread->pt_pid = pid;
	return 0;
}

/* A new thread's first function. */
static int
pthread_thread_entry(void *argument)
{
	struct __pthread_st *thread = argument;
	pthread_thread_set_pid(thread);
	/* until the creating thread has told the debugger */
	pthread_mutex_lock(&pthread_event_mutex);
	pthread_mutex_unlock(&pthread_event_mutex);
	if (thread->pt_attr.pta_inheritsched == PTHREAD_EXPLICIT_SCHED) {
		struct sched_param param = { thread->pt_attr.pta_schedpriority };

		sched_setscheduler(thread->pt_pid, thread->pt_attr.pta_schedpolicy, &param);
	}
	pthread_thread_exit(thread, thread->pt_start(thread->pt_argument));
	return 0;
}

int
pthread_thread_start(struct __pthread_st **threadp, const pthread_attr_t *attr,
    void *(*start)(void *), void *argument)
{
	struct __pthread_st *thread = *threadp;
	pid_t pid;

	thread->pt_start = start;
	thread->pt_argument = argument;
	pthread_mutex_lock(&pthread_event_mutex);
	pid = clone(pthread_thread_entry, thread->pt_stackptr,
	    CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_SETTLS |
	    CLONE_PARENT_SETTID | CLONE_CHILD_CLEARTID,
	    thread, &thread->pt_alive, thread->pt_tp, &thread->pt_alive);
	if (pid == -1) {
		pthread_mutex_unlock(&pthread_event_mutex);
		return EAGAIN;
	}
	thread->pt_pid = pid;
	event_msg.thread = *threadp;
	event_msg.event = PTHREAD_EVENT_CREATE;
	xxx_create_event();
	pthread_mutex_unlock(&pthread_event_mutex);
	return 0;
}
