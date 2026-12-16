#ifndef PSP2_COMPAT_SIGNAL_H
#define PSP2_COMPAT_SIGNAL_H

typedef int sig_atomic_t;
typedef void (*sighandler_t)(int);

#define SIG_DFL ((sighandler_t)0)
#define SIG_IGN ((sighandler_t)1)
#define SIG_ERR ((sighandler_t)-1)

#define SIGINT  2
#define SIGILL  4
#define SIGABRT 6
#define SIGFPE  8
#define SIGSEGV 11
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGSTOP 19
#define SIGUSR1 30
#define SIGUSR2 31

#define NSIG 32

static __inline sighandler_t signal(int sig, sighandler_t func)
{
	(void)sig;
	__breakpoint(0);
	return func;
}

#endif /* PSP2_COMPAT_SIGNAL_H */
