/*
 * musiccore_sema.cpp: binary semaphore lock wrapper for musiccore_plugin
 * (3.650.011-CEX: 0x811F3AB8..0x811F3BA3).
 */
#include "musiccore_sema.h"
#include <stddef.h>
#include <kernel/threadmgr.h>

#define MUSICCORE_SEMA_ERR_NOT_INIT ((int)0x8FFF0002u)

/* 0x811F3AB8 */
MusicCoreSema::MusicCoreSema(const char *name)
	: m_semaId(-1)
{
	SceUID id = sceKernelCreateSema(name, 0x2000u, 1, 1, NULL);
	if (id > 0)
		m_semaId = id;
}

/* 0x811F3AF4 */
MusicCoreSema::~MusicCoreSema()
{
	if (m_semaId != -1) {
		sceKernelDeleteSema(m_semaId);
		m_semaId = -1;
	}
}

/* 0x811F3B48 */
bool MusicCoreSema::IsValid() const
{
	return m_semaId > 0;
}

/* 0x811F3B52 */
int MusicCoreSema::Lock()
{
	if (m_semaId <= 0)
		return MUSICCORE_SEMA_ERR_NOT_INIT;
	if (sceKernelWaitSema(m_semaId, 1, NULL) != 0)
		return MUSICCORE_SEMA_ERR_NOT_INIT;
	return 0;
}

/* 0x811F3B7C */
int MusicCoreSema::Unlock()
{
	if (m_semaId <= 0)
		return MUSICCORE_SEMA_ERR_NOT_INIT;
	if (sceKernelSignalSema(m_semaId, 1) != 0)
		return MUSICCORE_SEMA_ERR_NOT_INIT;
	return 0;
}
