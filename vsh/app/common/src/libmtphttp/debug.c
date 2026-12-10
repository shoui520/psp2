/*
 * The library's debug set-up, which does nothing in this build.
 */

#include "http_internal.h"

/* sceHttpInit's debug set-up: nothing in these builds */
int _sceHttpDbgInit(void)
{
	return 0;
}
