/*
 * platform_linux.c - where Linux finds the platform's scattered TLP information: the region
 * the boot loader leaves it in
 */
#include "platform.h"

#define PLATFORM_SCATTERED_TLP_INFO	0xea01f000

unsigned char *platform_get_scattered_tlp_info(void)
{
	return (unsigned char *)PLATFORM_SCATTERED_TLP_INFO;
}
