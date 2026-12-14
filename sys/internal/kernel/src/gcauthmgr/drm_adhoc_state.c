/* Adhoc session initialization. */
#include <stddef.h>
#include "gcauth_errors.h"
#include <stdint.h>
#include <kernel/threadmgr_driver.h>
#include "drm_crypto.h"

extern SceUID gcAuthAdhocSemaphore;
extern uint64_t gcAuthAdhocCounter;
extern int gcAuthAdhocInitialized;
extern unsigned char gcAuthAdhocRandom[32];

int GcAuthAdhocInitializeState(void)
{
	int result;

	if (sceKernelWaitSema(gcAuthAdhocSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_ADHOC_SEMAPHORE;
	result = 0;
	if (!gcAuthAdhocInitialized) {
		gcAuthAdhocCounter = 0;
		result = SCE_GCAUTHMGR_ERROR_ADHOC_RNG;
		if (GcAuthGenerateRandom20(gcAuthAdhocRandom) == 0) {
			result = 0;
			gcAuthAdhocInitialized = 1;
		}
	}
	if (sceKernelSignalSema(gcAuthAdhocSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_ADHOC_SEMAPHORE;
	return result;
}
