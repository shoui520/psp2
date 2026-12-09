/*
 * The real-time signals a program may use, which <signal.h> has SIGRTMIN and SIGRTMAX
 * ask for (the kernel's own run from 32 to 64).
 */

#include <signal.h>

#define USER_SIGRTMIN	35
#define USER_SIGRTMAX	63

int
sonylibc_current_sigrtmin(void)
{

	return USER_SIGRTMIN;
}

int
sonylibc_current_sigrtmax(void)
{

	return USER_SIGRTMAX;
}
