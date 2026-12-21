#include "sh_sync_obj.h"
#include "sh_log.h"
#include "sh_heap.h"

#include <stddef.h>

extern "C" {
int sceKernelCreateSema_16XX(const char *name, unsigned int attr, int initCount, int maxCount, const void *optParam);
int sceKernelWaitSema(SceUID semaId, int needCount, unsigned int *timeout);
int sceKernelSignalSema(SceUID semaId, int signalCount);
int sceKernelCloseSema(SceUID semaId);
}

SyncObj::SyncObj()
{
	SceUID semafoID = sceKernelCreateSema_16XX("syncObj", 0, 1, 1, NULL);
	mSemafoID = semafoID;
	if (semafoID < 0)
		wpHeapLog("mSemafoID >= 0", "d:/sce_prj/psp2/wp/prog/common/src/sh_sync_obj.cpp", 20,
			  "SyncObj() res:%x\n", semafoID);
}

SyncObj::~SyncObj()
{
	int res = sceKernelCloseSema(mSemafoID);
	if (res != 0)
		wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/common/src/sh_sync_obj.cpp", 38,
			  "~SyncObj() res:%x\n", res);
}

SyncObjLock::SyncObjLock(SyncObj *syncObj)
	: mSyncObj(syncObj)
{
	int res = sceKernelWaitSema(syncObj->mSemafoID, 1, NULL);
	if (res < 0)
		wpHeapAssert("res >= 0", "d:/sce_prj/psp2/wp/prog/common/src/sh_sync_obj.cpp", 46);
}

SyncObjLock::~SyncObjLock()
{
	int res = sceKernelSignalSema(mSyncObj->mSemafoID, 1);
	if (res < 0)
		wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/common/src/sh_sync_obj.cpp", 56,
			  "SyncObj::unlock() res:%x\n", res);
}
