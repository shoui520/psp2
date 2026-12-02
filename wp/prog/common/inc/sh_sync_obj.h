#ifndef WP_PROG_COMMON_SH_SYNC_OBJ_H
#define WP_PROG_COMMON_SH_SYNC_OBJ_H

#include "wp_sdk.h"

namespace wp {

class SyncObj {
public:
	explicit SyncObj(const char *name = "syncObj");
	~SyncObj();

	bool lock();
	bool unlock();
	bool isValid() const { return mSemaId >= 0; }

private:
	SceUID mSemaId;
};

class ScopedSyncLock {
public:
	explicit ScopedSyncLock(SyncObj &obj) : mObj(obj) { mObj.lock(); }
	~ScopedSyncLock() { mObj.unlock(); }
private:
	SyncObj &mObj;
};

} /* namespace wp */

#endif
