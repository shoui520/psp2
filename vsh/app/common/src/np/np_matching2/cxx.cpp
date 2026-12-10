/*
 * SceNpMatching2: the C++ runtime hooks the library carries for itself.
 */

#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"

extern "C" void __cxa_pure_virtual(void)
{
	sceClibPrintf("[PRX] __cxa_pure_virtual() is called\n");
	__breakpoint(0);
}

int npMatching2CxxInit(void)
{
	return 0;
}

int npMatching2CxxTerm(void)
{
	return 0;
}
