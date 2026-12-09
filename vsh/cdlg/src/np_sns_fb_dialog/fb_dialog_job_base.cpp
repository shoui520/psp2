/*
 * SceNpSnsFacebookDialogPlugin: FbEventListener, FbEventBus, and FbDialogJob base class.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <job/job.h>
#include "fb_dialog_plugin.h"
#include "fb_dialog_job.h"

using namespace paf;

void FbEventListener::OnEvent(int event, void *arg)
{
	(void)event;
	(void)arg;
}

FbEventBus::FbEventBus() : m_listeners()
{
}

__attribute__((noinline)) FbEventBus::~FbEventBus()
{
}

void FbEventBus::PostEvent(int event, void *arg)
{
	for (size_t i = 0; i < m_listeners.size(); ++i) {
		if (m_listeners[i] != NULL)
			m_listeners[i]->OnEvent(event, arg);
	}
}

int FbEventBus::AddListener(FbEventListener *listener)
{
	for (size_t i = 0; i < m_listeners.size(); ++i) {
		if (m_listeners[i] == listener)
			return FB_DIALOG_ERROR_INVALID_STATE;
	}
	m_listeners.push_back(listener);
	return 0;
}

int FbEventBus::RemoveListener(FbEventListener *listener)
{
	for (vector<FbEventListener *>::iterator it = m_listeners.begin(); it != m_listeners.end();
	     ++it) {
		if (*it == listener) {
			m_listeners.erase(it);
			return 0;
		}
	}
	return FB_DIALOG_ERROR_INVALID_STATE;
}

/* Base FbDialogJob (vtable 0x81011088) */
FbDialogJob::FbDialogJob(FbEventBus *bus)
	: job::JobItem("FbDialogJob", NULL), m_bus(bus), m_requestId(0)
{
}

FbDialogJob::~FbDialogJob()
{
}

void FbDialogJob::Cancel()
{
}

int FbDialogJob::Run()
{
	return -1;
}

void FbDialogJob::Finish(int result)
{
	(void)result;
}

void FbDialogJob::SetRequestId(int reqId)
{
	m_requestId = reqId;
}

int FbDialogJob::CreateRequest(int index)
{
	int reqId = SceNpSnsFacebook_A9C661E9(index);

	if (reqId > 0)
		SetRequestId(reqId);
	return reqId;
}

int FbDialogJob::AbortRequest(int index)
{
	if (m_requestId > 0)
		return SceNpSnsFacebook_46C23078(index, m_requestId);
	return 0;
}

FbScopedLock::FbScopedLock(FbMutex *mutex) : m_mutex(mutex)
{
	if (m_mutex != NULL)
		m_mutex->Lock();
}

FbScopedLock::~FbScopedLock()
{
	if (m_mutex != NULL)
		m_mutex->Unlock();
}
