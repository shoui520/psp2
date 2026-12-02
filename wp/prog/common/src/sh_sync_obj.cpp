/*
 * Welcome Park semaphore synchronization object (wp/prog/common/src/sh_sync_obj.cpp).
 */
#include "sh_sync_obj.h"

namespace wp {

SyncObj::SyncObj(const char *name)
	: mSemaId(-1)
{
	mSemaId = sceKernelCreateSema_16XX(name ? name : "syncObj", 0U, 1, 1, NULL);
}

SyncObj::~SyncObj()
{
	if (mSemaId >= 0) {
		sceKernelDeleteSema(mSemaId);
		mSemaId = -1;
	}
}

bool SyncObj::lock()
{
	if (mSemaId < 0)
		return false;
	return sceKernelWaitSema(mSemaId, 1, NULL) >= 0;
}

bool SyncObj::unlock()
{
	if (mSemaId < 0)
		return false;
	return sceKernelSignalSema(mSemaId, 1) >= 0;
}

} /* namespace wp */
