#pragma once

#include <stdint.h>

typedef int32_t SceUID;

class SyncObjLock;

class SyncObj {
public:
	SyncObj();
	~SyncObj();

private:
	friend class SyncObjLock;
	SceUID mSemafoID;
};

class SyncObjLock {
public:
	SyncObjLock(SyncObj *syncObj);
	~SyncObjLock();

private:
	SyncObj *mSyncObj;
};
