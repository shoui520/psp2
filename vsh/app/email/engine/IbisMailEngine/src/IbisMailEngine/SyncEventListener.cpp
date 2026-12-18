#include "EventRequest.h"
#include "EmailConsoleInfo.h"
#include "EventResultBase.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

inline void SyncEventListener::TakeConsoleInfo(EventRequest *request, EventResultBase *result)
{
	bool hasConsoleInfo = request->HasConsoleInfo();
	EmailConsoleInfo *consoleInfo = request->m_consoleInfo;
	if (hasConsoleInfo) {
		if (result->consoleInfo)
			delete result->consoleInfo;
		result->consoleInfo = consoleInfo;
	} else if (consoleInfo) {
		delete consoleInfo;
		request->m_consoleInfo = NULL;
	}
}

SyncEventListener::SyncEventListener() : m_result(NULL)
{
}

SyncEventListener::~SyncEventListener()
{
}

void SyncEventListener::OnCancel(EventRequest *request, int eventId)
{
	EventResultBase *result =
		new EventResultBase(request->GetSequenceId(), eventId, 0x80106A02, 0, NULL, NULL, 0);
	TakeConsoleInfo(request, result);
	m_result = result;
}

void SyncEventListener::OnError(EventRequest *request, int eventId, int error, int detail,
				StringBase *message, const char *file, int line)
{
	EventResultBase *result = new EventResultBase(
		request->GetSequenceId(), eventId, error, detail,
		(message != NULL && message->GetLength() > 0) ? message->GetString() : NULL, file,
		line);
	TakeConsoleInfo(request, result);
	m_result = result;
	if (message)
		delete message;
}

void SyncEventListener::OnSuccess(EventRequest *request, int eventId, IbisObject *data)
{
	m_result = new EventResultBase(request->GetSequenceId(), eventId, data);
}

void SyncEventListener::OnComplete(EventRequest *request, int eventId, IbisObject *data)
{
	EventResultBase *result = new EventResultBase(request->GetSequenceId(), eventId, data);
	TakeConsoleInfo(request, result);
	m_result = result;
}
