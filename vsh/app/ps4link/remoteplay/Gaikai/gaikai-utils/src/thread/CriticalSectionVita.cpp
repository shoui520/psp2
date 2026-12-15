#include "CriticalSection.h"
#include "GaikaiError.h"
#include "gaikai-player.h"

#include <stdio.h>
#include <string>

#define GK_CRITSEC_FILE "W:\\Build\\J01509657\\vsh\\app\\ps4link\\remoteplay\\Gaikai\\gaikai-utils\\src\\thread\\CriticalSectionVita.cpp"

CriticalSection::CriticalSection()
{
	m_impl = new CriticalSectionImpl();
	char buf[32];
	const char *rawName = "gk_mutex";
	if (gk_name_prefix != NULL) {
		snprintf(buf, sizeof(buf), "%s%s", gk_name_prefix, "gk_mutex");
		rawName = buf;
	}
	std::string name(rawName);
	SceUID uid = sceKernelCreateMutex(name.c_str(), SCE_KERNEL_MUTEX_ATTR_RECURSIVE | SCE_KERNEL_MUTEX_ATTR_TH_FIFO, 0, NULL);
	m_impl->mutexId = uid;
	if (uid < 0) {
		gk_report_error(1, GK_CRITSEC_FILE, 36, "<unknown>", uid, "sceKernelCreateMutex");
	}
}

CriticalSection::~CriticalSection()
{
	sceKernelDeleteMutex(m_impl->mutexId);
	delete m_impl;
	m_impl = NULL;
}

__attribute__((noinline))
void CriticalSection::lock()
{
	int res = sceKernelLockMutex(m_impl->mutexId, 1, NULL);
	if (res < 0) {
		gk_report_error(1, GK_CRITSEC_FILE, 54, "<unknown>", res, "sceKernelLockMutex");
	}
}

__attribute__((noinline))
void CriticalSection::unlock()
{
	int res = sceKernelUnlockMutex(m_impl->mutexId, 1);
	if (res < 0) {
		gk_report_error(1, GK_CRITSEC_FILE, 64, "<unknown>", res, "sceKernelUnlockMutex");
	}
}

int CriticalSection::trylock()
{
	SceUInt timeout = 1000;
	int acquired = 1;
	int res = sceKernelLockMutex(m_impl->mutexId, 1, &timeout);
	if (res == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
		acquired = 0;
	} else if (res < 0) {
		gk_report_error(1, GK_CRITSEC_FILE, 81, "<unknown>", res, "sceKernelLockMutex");
	}
	return acquired;
}

AutoLock::AutoLock(CriticalSection *cs)
	: m_cs(cs)
{
	m_cs->lock();
}

AutoLock::~AutoLock()
{
	m_cs->unlock();
}
