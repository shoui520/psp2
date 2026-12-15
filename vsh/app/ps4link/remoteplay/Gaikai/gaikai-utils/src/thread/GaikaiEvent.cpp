#include "GaikaiEvent.h"
#include "GaikaiError.h"
#include "gaikai-player.h"

#include <stdio.h>
#include <string>

#define GK_EVENT_FILE "W:\\Build\\J01509657\\vsh\\app\\ps4link\\remoteplay\\Gaikai\\gaikai-utils\\src\\thread\\GaikaiEvent.cpp"

GaikaiEvent::GaikaiEvent(bool initialState, const char *name)
	: m_initialized(false)
	, m_unused(false)
	, m_name(name)
{
	const char *baseName = name;
	if (baseName == NULL) {
		baseName = "gk_event";
	}
	char buf[32];
	const char *rawName = baseName;
	if (gk_name_prefix != NULL) {
		snprintf(buf, sizeof(buf), "%s%s", gk_name_prefix, baseName);
		rawName = buf;
	}
	std::string evfName(rawName);
	SceUID uid = sceKernelCreateEventFlag(evfName.c_str(), SCE_KERNEL_EVF_ATTR_MULTI, initialState ? 1 : 0, NULL);
	m_evfId = uid;
	if (uid >= 0) {
		m_initialized = true;
	} else {
		gk_report_error(1, GK_EVENT_FILE, 46, "<unknown>", uid, "sceKernelCreateEventFlag");
	}
}

GaikaiEvent::~GaikaiEvent()
{
	if (m_initialized) {
		if (m_evfId >= 0) {
			int res = sceKernelDeleteEventFlag(m_evfId);
			if (res < 0) {
				gk_report_error(1, GK_EVENT_FILE, 121, "<unknown>", res, "sceKernelDeleteEventFlag");
			}
		}
		m_initialized = false;
	}
}

const char *GaikaiEvent::getName() const
{
	return m_name;
}

bool GaikaiEvent::set()
{
	int res = sceKernelSetEventFlag(m_evfId, 1);
	if (res < 0) {
		gk_report_error(1, GK_EVENT_FILE, 160, "<unknown>", res, "sceKernelSetEventFlag");
	}
	return true;
}

void GaikaiEvent::reset()
{
	int res = sceKernelClearEventFlag(m_evfId, 0);
	if (res < 0) {
		gk_report_error(1, GK_EVENT_FILE, 206, "<unknown>", res, "sceKernelClearEventFlag");
	}
}

void GaikaiEvent::wait()
{
	int res = sceKernelWaitEventFlag(m_evfId, 1, 0, NULL, NULL);
	if (res < 0) {
		gk_report_error(1, GK_EVENT_FILE, 233, "<unknown>", res, "sceKernelWaitEventFlag");
	}
}

bool GaikaiEvent::timedWait(int timeoutMs)
{
	SceUInt timeout = (SceUInt)(timeoutMs * 1000);
	int res = sceKernelWaitEventFlag(m_evfId, 1, 0, NULL, &timeout);
	if (res == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
		return false;
	}
	if (res < 0) {
		gk_report_error(1, GK_EVENT_FILE, 273, "<unknown>", res, "sceKernelWaitEventFlag");
	}
	return true;
}

bool GaikaiEvent::isNotSet()
{
	return !timedWait(0);
}

bool GaikaiEvent::isSet()
{
	return timedWait(0);
}

GaikaiEvent &GaikaiEvent::operator=(bool state)
{
	if (state) {
		set();
	} else {
		reset();
	}
	return *this;
}

GaikaiEvent::operator bool()
{
	return timedWait(0);
}

bool GaikaiEvent::signal()
{
	return set();
}
