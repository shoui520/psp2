#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

u_int	getmsecs __P((void));

/*
 * The seconds since NBL started, for libsa's timeouts.
 */
time_t
getsecs(void)
{
	return (getmsecs() / 1000);
}
