/*
 * SceNpSnsFacebookDialogPlugin: FbMutex and FbScopedLock lightweight mutex wrappers.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include "fb_dialog_job.h"

FbMutex::FbMutex(const char *name)
{
	sceKernelCreateLwMutex(&m_mutex, name, 2, 0, NULL);
}

FbMutex::~FbMutex()
{
	sceKernelDeleteLwMutex(&m_mutex);
}

int FbMutex::Lock()
{
	return sceKernelLockLwMutex(&m_mutex, 1, NULL);
}

int FbMutex::Unlock()
{
	return sceKernelUnlockLwMutex(&m_mutex, 1);
}
