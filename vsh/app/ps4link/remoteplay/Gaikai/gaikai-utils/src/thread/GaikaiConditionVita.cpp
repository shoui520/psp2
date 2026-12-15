#include "GaikaiCondition.h"
#include "GaikaiError.h"
#include "gaikai-player.h"

#include <stdio.h>
#include <string>

#define GK_COND_FILE "W:\\Build\\J01509657\\vsh\\app\\ps4link\\remoteplay\\Gaikai\\gaikai-utils\\src\\thread\\GaikaiConditionVita.cpp"

GaikaiCondition::GaikaiCondition(CriticalSection *cs)
{
	GaikaiConditionImpl *impl = new GaikaiConditionImpl;
	if (impl != NULL) {
		impl->cs = cs;
		impl->condId = -1;
	}
	m_impl = impl;

	char buf[32];
	const char *rawName = "gk_condition";
	if (gk_name_prefix != NULL) {
		snprintf(buf, sizeof(buf), "%s%s", gk_name_prefix, "gk_condition");
		rawName = buf;
	}
	std::string name(rawName);
	SceUID uid = sceKernelCreateCond(name.c_str(), 0, m_impl->cs->m_impl->mutexId, NULL);
	m_impl->condId = uid;
	if (uid < 0) {
		gk_report_error(1, GK_COND_FILE, 42, "<unknown>", uid, "sceKernelCreateCond");
	}
}

GaikaiCondition::~GaikaiCondition()
{
	if (m_impl->condId >= 0) {
		int res = sceKernelDeleteCond(m_impl->condId);
		if (res < 0) {
			gk_report_error(1, GK_COND_FILE, 53, "<unknown>", res, "sceKernelDeleteCond");
		}
	}
	delete m_impl;
	m_impl = NULL;
}

void GaikaiCondition::lock()
{
	m_impl->cs->lock();
}

void GaikaiCondition::unlock()
{
	m_impl->cs->unlock();
}

void GaikaiCondition::wait()
{
	int res = sceKernelWaitCond(m_impl->condId, NULL);
	if (res < 0) {
		gk_report_error(1, GK_COND_FILE, 77, "<unknown>", res, "sceKernelWaitCond");
	}
}

int GaikaiCondition::timedWait(int timeoutMs)
{
	SceUInt timeout = (SceUInt)(timeoutMs * 1000);
	int res = sceKernelWaitCond(m_impl->condId, &timeout);
	if (res == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
		return 0;
	}
	if (res >= 0) {
		return 1;
	}
	gk_report_error(1, GK_COND_FILE, 93, "<unknown>", res, "sceKernelWaitCond");
	return 0;
}

void GaikaiCondition::signal()
{
	int res = sceKernelSignalCond(m_impl->condId);
	if (res < 0) {
		gk_report_error(1, GK_COND_FILE, 106, "<unknown>", res, "sceKernelSignalCond");
	}
}

void GaikaiCondition::broadcast()
{
	int res = sceKernelSignalCondAll(m_impl->condId);
	if (res < 0) {
		gk_report_error(1, GK_COND_FILE, 116, "<unknown>", res, "sceKernelSignalCond");
	}
}
