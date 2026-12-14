/* Adhoc session syscall exit. */
#include <kernel/sysmem/cpu.h>
#include <kernel/syscall.h>
#include "adhoc.h"

int GcAuthAdhocClearStateForUser(void)
{
	unsigned int state;
	int result;

	state = sceSyscallEnter();
	result = GcAuthAdhocClearState();
	sceSyscallLeave(state);
	return result;
}
