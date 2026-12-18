#include "RequestMessageBufferIDList.h"
#include "EventResult.h"
#include "WorkerThread.h"
#include "../Data/MessageStatus.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageBufferIDList.cpp")

RequestMessageBufferIDList::RequestMessageBufferIDList(int sequenceId)
	: EventRequest(sequenceId, 1231, 1231)
{
}

void RequestMessageBufferIDList::ClearParameter()
{
}

RequestMessageBufferIDList::~RequestMessageBufferIDList()
{
}

bool RequestMessageBufferIDList::Execute(EventListener *listener)
{
	IbisAutoPtr<IbisPointerVector<int> > ids(new IbisPointerVector<int>(false, true));
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		if (m_listId != m_worker->m_listVersion) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106AB8, 8, NULL, REQUEST_SOURCE, 70);
			return false;
		}

		int count = m_worker->GetMessageCount();
		for (int index = 0; index < count; ++index) {
			int *id = new int();
			*id = m_worker->m_messages->GetAt(index)->messageId;
			ids->Add(id);
		}
	}

	int count = ids->GetCount();
	int *buffer = static_cast<int *>(emailMalloc(count * sizeof(*buffer)));
	for (int index = 0; index < count; ++index)
		email_memcpy(&buffer[index], ids->GetAt(index), sizeof(*buffer));

	MessageBufferIDList *result = new MessageBufferIDList(buffer, count);
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), result);
	else
		delete result;
	return true;
}

bool RequestMessageBufferIDList::CheckParameter(EventListener *listener)
{
	return false;
}
