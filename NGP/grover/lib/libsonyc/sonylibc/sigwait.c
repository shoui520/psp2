/*
 * sigwait(): waits for one of a set of signals, by a handler of its own on each of them
 * for the time of the wait. Not for a process with threads: the signal that came is
 * kept in one place.
 */

#include <signal.h>
#include <stddef.h>

int __sigwait(const sigset_t *, int *);

__weak_alias(sigwait,__sigwait)

/* the signal the handler was called for */
static int was_sig;

static void
ignore_signal(int sig)
{

	was_sig = sig;
}

int
__sigwait(const sigset_t *set, int *sig)
{
	sigset_t tmp_mask;
	struct sigaction saved[NSIG];
	struct sigaction action;
	int this;

	sigfillset(&tmp_mask);

	/* the handler runs with every signal blocked */
	action.sa_handler = ignore_signal;
	action.sa_flags = 0;
	sigfillset(&action.sa_mask);

	/* no signal's number, should none come */
	was_sig = -1;

	for (this = 1; this < NSIG; this++) {
		if (sigismember(set, this)) {
			sigdelset(&tmp_mask, this);
			if (sigaction(this, &action, &saved[this]) != 0)
				break;
		}
	}

	if (this == NSIG)
		sigsuspend(&tmp_mask);

	/* the handlers as they were, whatever went wrong */
	while (--this >= 1) {
		if (sigismember(set, this))
			sigaction(this, &saved[this], NULL);
	}

	*sig = was_sig;
	return was_sig == -1 ? -1 : 0;
}
