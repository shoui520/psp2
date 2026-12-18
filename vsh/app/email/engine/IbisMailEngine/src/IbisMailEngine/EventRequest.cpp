#include "EventRequest.h"
#include "EmailConsoleInfo.h"
#include "EventResultBase.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Mutex.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

EventRequest::EventRequest(int sequenceId, int startEventId, int eventId)
{
	m_eventRequest = this;
	m_sequenceId = sequenceId;
	m_startEventId = startEventId;
	m_eventId = eventId;
	m_aborted = false;
	m_canceled = false;
	m_mutex = NULL;
	m_active = true;
	m_consoleInfo = NULL;
}

EventRequest::~EventRequest()
{
}

int EventRequest::GetSequenceId() const
{
	return m_sequenceId;
}

int EventRequest::GetStartEventId() const
{
	return m_startEventId;
}

int EventRequest::GetEventId() const
{
	return m_eventId;
}

void EventRequest::Cancel()
{
	m_canceled = true;
	OnCancel();
}

bool EventRequest::IsCanceled(bool ignoreLock)
{
	IbisScopedLock lock(m_mutex);
	if (!ignoreLock && g_env.m_receiveLocked)
		return false;
	return m_canceled || m_aborted;
}

void EventRequest::Abort()
{
	m_aborted = true;
}

bool EventRequest::IsAborted()
{
	IbisScopedLock lock(m_mutex);
	return m_aborted;
}

bool EventRequest::HasConsoleInfo() const
{
	return m_consoleInfo != NULL && m_consoleInfo->pending;
}

void EventRequest::AddConsoleCounter(int count)
{
	if (m_consoleInfo == NULL)
		m_consoleInfo = new EmailConsoleInfo();
	m_consoleInfo->pending = true;
	m_consoleInfo->AddCounter(count);
}

void EventRequest::AddConsoleMessageCounters(int first, int second, int third)
{
	if (m_consoleInfo == NULL)
		m_consoleInfo = new EmailConsoleInfo();
	m_consoleInfo->pending = true;
	m_consoleInfo->AddMessageCounters(first, second, third);
}

void EventRequest::SetConsoleAutoFetch(int setting)
{
	if (m_consoleInfo == NULL)
		m_consoleInfo = new EmailConsoleInfo();
	m_consoleInfo->pending = true;
	m_consoleInfo->SetAutoFetch(setting);
}
