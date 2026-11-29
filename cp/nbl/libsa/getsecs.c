#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"

/*
 * The seconds since NBL started, for libsa's timeouts.
 */
time_t
getsecs(void)
{
	return (get_msec() / 1000);
}
