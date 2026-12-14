/* Adhoc session syscall entry. */
#include <kernel/sysmem/cpu.h>
#include <kernel/syscall.h>
#include "adhoc.h"

int GcAuthAdhocInitializeStateForUser(void)
{
	unsigned int state;
	int result;

	state = sceSyscallEnter();
	result = GcAuthAdhocInitializeState();
	sceSyscallLeave(state);
	return result;
}
