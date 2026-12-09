/*
 * sigsetmask(): sets the mask of blocked signals from a word, a bit for each of the
 * first signals, and returns the old one as such a word.
 */

#include <signal.h>

int
sigsetmask(int mask)
{
	sigset_t set, oset;
	unsigned int omask;
	int result;
	int sig;

	sigemptyset(&set);
	for (sig = 1; sig < NSIG && sig <= sizeof(mask) * 8; sig++) {
		if (mask & sigmask(sig)) {
			if (sigaddset(&set, sig) < 0)
				return -1;
		}
	}

	result = sigprocmask(SIG_SETMASK, &set, &oset);
	if (result != 0)
		return result;

	omask = 0;
	for (sig = 1; sig < NSIG && sig <= sizeof(omask) * 8; sig++) {
		if (sigismember(&oset, sig))
			omask |= sigmask(sig);
	}
	return omask;
}
