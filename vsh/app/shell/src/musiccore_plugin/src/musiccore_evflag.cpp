/*
 * musiccore_evflag.cpp: event flag synchronization wrapper for musiccore_plugin
 * (3.650.011-CEX: 0x811F360C..0x811F3743).
 */
#include "musiccore_evflag.h"
#include "musiccore_sema.h"
#include <stddef.h>
#include <kernel/threadmgr.h>
#include <kernel/error.h>

#define MUSICCORE_EVF_ERR_FAIL ((int)0x8FFF0002u)

/* 0x811F360C */
MusicCoreEventFlag::MusicCoreEventFlag(const char *name)
	: m_evid(-1)
{
	m_evid = sceKernelCreateEventFlag(name, 0x1000, 0, NULL);
	if (m_evid <= 0)
		m_evid = -1;
}

/* 0x811F3644 */
MusicCoreEventFlag::~MusicCoreEventFlag()
{
	SceUID id = m_evid;
	if (id != -1) {
		sceKernelDeleteEventFlag(id);
		m_evid = -1;
	}
}

/* 0x811F3694 */
int MusicCoreEventFlag::WaitWithLock(MusicCoreSema *lock, unsigned int pattern, SceUInt *timeout)
{
	SceUID id = m_evid;
	if (id <= 0)
		return MUSICCORE_EVF_ERR_FAIL;
	unsigned int outBits = 0;
	if (sceKernelClearEventFlag(id, 0) != 0)
		return MUSICCORE_EVF_ERR_FAIL;
	lock->Unlock();
	int ret = sceKernelWaitEventFlag(m_evid, pattern, 3u, &outBits, timeout);
	if (ret != 0 && ret != (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT)
		return MUSICCORE_EVF_ERR_FAIL;
	lock->Lock();
	return 0;
}

/* 0x811F371E */
int MusicCoreEventFlag::Set(unsigned int pattern)
{
	SceUID id = m_evid;
	if (id <= 0)
		return MUSICCORE_EVF_ERR_FAIL;
	if (sceKernelSetEventFlag(id, pattern) != 0)
		return MUSICCORE_EVF_ERR_FAIL;
	return 0;
}
