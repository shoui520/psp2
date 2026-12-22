/* The synchronization objects of the message middleware. */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include "mw_sync.h"

namespace msgmw {

static inline int syncResult(int err)
{
	switch (err) {
	case 0:
		return 0;
	case (int)0x80010074:	/* ETIMEDOUT */
		return SYNC_ERROR_TIMEOUT;
	case (int)0x8001008C:	/* ECANCELED */
		return SYNC_ERROR_CANCELED;
	default:
		return SYNC_ERROR_KERNEL;
	}
}

Mutex::Mutex() : m_created(false)
{
}

Mutex::~Mutex()
{
	if (m_created) {
		m_created = false;
		sceKernelDeleteLwMutex(&m_work);
	}
}

int Mutex::Create(const char *name)
{
	int err = sceKernelCreateLwMutex(&m_work, name, SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);

	m_created = err == 0;
	return syncResult(err);
}

int Mutex::Wait(SceUInt32 *timeout)
{
	if (!m_created)
		return SYNC_ERROR_NOT_CREATED;
	return syncResult(sceKernelLockLwMutex(&m_work, 1, timeout));
}

int Mutex::TryWait()
{
	if (!m_created)
		return SYNC_ERROR_NOT_CREATED;
	return syncResult(sceKernelTryLockLwMutex(&m_work, 1));
}

int Mutex::Signal()
{
	if (!m_created)
		return SYNC_ERROR_NOT_CREATED;
	return syncResult(sceKernelUnlockLwMutex(&m_work, 1));
}

Semaphore::Semaphore() : m_created(false), m_semaId(-1)
{
}

Semaphore::~Semaphore()
{
	if (m_created) {
		m_created = false;
		sceKernelDeleteSema(m_semaId);
	}
}

int Semaphore::Create(const char *name, int initCount, int maxCount)
{
	SceUID id = sceKernelCreateSema(name, 0, initCount, maxCount, NULL);

	if (id < 0)
		return syncResult(id);
	m_semaId = id;
	m_created = true;
	return 0;
}

int Semaphore::Wait(SceUInt32 *timeout)
{
	if (!m_created)
		return SYNC_ERROR_NOT_CREATED;
	return syncResult(sceKernelWaitSemaCB(m_semaId, 1, timeout));
}

int Semaphore::TryWait()
{
	if (!m_created)
		return SYNC_ERROR_NOT_CREATED;
	return syncResult(sceKernelPollSema(m_semaId, 1));
}

int Semaphore::Signal()
{
	if (!m_created)
		return SYNC_ERROR_NOT_CREATED;
	return syncResult(sceKernelSignalSema(m_semaId, 1));
}

ScopedLock::ScopedLock(SyncObject *object) : m_object(object)
{
	if (m_object != NULL && m_object->Wait(NULL) != 0)
		m_object = NULL;
}

ScopedLock::~ScopedLock()
{
	if (m_object != NULL)
		m_object->Signal();
}

EventFlag::EventFlag() : m_created(false)
{
}

int EventFlag::Close()
{
	bool created = m_created;
	SceUID id = m_evfId;

	m_created = false;
	m_evfId = -1;
	if (created)
		return syncResult(sceKernelDeleteEventFlag(id));
	return syncResult(sceKernelCloseEventFlag(id));
}

EventFlag::~EventFlag()
{
	Close();
}

int EventFlag::Open(const char *name)
{
	SceUID id = sceKernelOpenEventFlag(name);

	if (id >= 0) {
		m_evfId = id;
		return 0;
	}
	return syncResult(id);
}

int EventFlag::Set(SceUInt32 bits)
{
	return syncResult(sceKernelSetEventFlag(m_evfId, bits));
}

}
