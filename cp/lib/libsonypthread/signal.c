/*
 * The signals of threads. Every thread is a process to the kernel, so a mask is the
 * calling thread's own; the two signals the library keeps for itself stay out of the
 * application's hands.
 */

#include <signal.h>
#include <string.h>

#include "pthread_private.h"

__strong_alias(__libc_thr_sigsetmask,pthread_sigmask)

/* The handler sigwait() installs: the first signal to come is the one waited for. */
static void
sigwait_handler(int sig)
{
	struct __pthread_st *self = pthread_self();

	if (self->pt_sigwait_signal == -1)
		self->pt_sigwait_signal = sig;
}

int
sigwait(const sigset_t *set, int *sig)
{
	struct __pthread_st *self = pthread_self();
	struct sigaction action;
	sigset_t mask;
	int number;

	if (self == NULL)
		return EINVAL;
	sigfillset(&mask);
	sigdelset(&mask, PTHREAD_SIGNAL_CANCEL);
	sigdelset(&mask, PTHREAD_SIGNAL_SPARE);
	for (number = 1; number < NSIG; number++) {
		if (!sigismember(set, number))
			continue;
		if (number >= PTHREAD_SIGNAL_CANCEL && number <= PTHREAD_SIGNAL_SPARE)
			continue;
		sigdelset(&mask, number);
		action.sa_handler = sigwait_handler;
		action.sa_flags = 0;
		sigfillset(&action.sa_mask);
		sigaction(number, &action, NULL);
	}
	self->pt_sigwait_signal = -1;
	sigsuspend(&mask);
	pthread_testcancel();
	*sig = self->pt_sigwait_signal;
	return 0;
}

int
pthread_sigmask(int how, const sigset_t *set, sigset_t *oset)
{
	sigset_t mask;

	if (set != NULL && (how == SIG_SETMASK || how == SIG_BLOCK)) {
		memcpy(&mask, set, sizeof(mask));
		sigdelset(&mask, PTHREAD_SIGNAL_CANCEL);
		sigdelset(&mask, PTHREAD_SIGNAL_SPARE);
		set = &mask;
	}
	if (sigprocmask(how, set, oset) == -1)
		return errno;
	return 0;
}

int
pthread_kill(pthread_t thread, int sig)
{
	if (sig < 0 || sig >= NSIG)
		return EINVAL;
	if (!pthread_thread_valid(thread))
		return ESRCH;
	return pthread_thread_kill(thread, sig);
}
