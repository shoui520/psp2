/*
 * Two wrappers nothing refers to, each passing its arguments and a mode (0 or 1) to a weak
 * function the library is linked without, so each returns 9. Sony linked this object last into
 * the system software's modules (libshellsvc, the common dialogs' plugins, safemode, the
 * applications), after their own code, and psp2ld kept it there unreferenced. Its folder, its
 * file and its names are ours.
 */
#include <stddef.h>

extern "C" int shellSvcWeakHandler(int first, int second, int third, int mode) __attribute__((weak));

int shellSvcWeakCall0(int first, int second, int third)
{
	if (shellSvcWeakHandler != NULL)
		return shellSvcWeakHandler(first, second, third, 0);
	return 9;
}

int shellSvcWeakCall1(int first, int second, int third)
{
	if (shellSvcWeakHandler != NULL)
		return shellSvcWeakHandler(first, second, third, 1);
	return 9;
}
