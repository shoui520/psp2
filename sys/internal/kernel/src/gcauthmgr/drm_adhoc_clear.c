/* Adhoc session clearing. */
#include <stddef.h>
#include "gcauth_errors.h"
#include <stdint.h>
#include <kernel/threadmgr_driver.h>

extern SceUID gcAuthAdhocSemaphore;
extern uint64_t gcAuthAdhocCounter;
extern int gcAuthAdhocInitialized;
extern unsigned char gcAuthAdhocRandom[32];

int GcAuthAdhocClearState(void)
{
	unsigned int index;

	if (sceKernelWaitSema(gcAuthAdhocSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_ADHOC_SEMAPHORE;
	if (gcAuthAdhocInitialized) {
		for (index = 0; index < sizeof(gcAuthAdhocRandom); index++)
			gcAuthAdhocRandom[index] = 0;
		gcAuthAdhocInitialized = 0;
		gcAuthAdhocCounter = 0;
	}
	if (sceKernelSignalSema(gcAuthAdhocSemaphore, 1) != 0)
		return SCE_GCAUTHMGR_ERROR_ADHOC_SEMAPHORE;
	return 0;
}
