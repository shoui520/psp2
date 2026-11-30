/*
 * platform_nbl.c - where NBL keeps the platform's scattered TLP information (its own data,
 * platform_scattered_tlp_info), and where it leaves a copy for Linux (platform_linux.c's
 * region)
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "grover/platform.h"
#include "platform.h"
#include "tlp.h"

#define	PLATFORM_LINUX_TLP_INFO	0xa001f000	/* physical: Linux maps it at 0xea01f000 */

extern unsigned char platform_scattered_tlp_info[PLATFORM_SCATTERED_TLP_INFO_SIZE];

unsigned char *
platform_get_scattered_tlp_info()
{

	return (platform_scattered_tlp_info);
}

void
platform_set_linux_tlp_info()
{

	memcpy((void *)platform_io_address(PLATFORM_LINUX_TLP_INFO),
	    platform_scattered_tlp_info, PLATFORM_SCATTERED_TLP_INFO_SIZE);
}
