#include "EventResult.h"
#include "PRXMain.h"

UpdateDateResult::UpdateDateResult(SceDateTime *date) : m_date(date)
{
}

UpdateDateResult::~UpdateDateResult()
{
	if (m_date) {
		delete m_date;
		m_date = NULL;
	}
}

SceDateTime *UpdateDateResult::GetDate() const
{
	return m_date;
}

MessageBufferIDList::MessageBufferIDList(int *ids, int count) : m_ids(ids), m_count(count)
{
}

MessageBufferIDList::~MessageBufferIDList()
{
	if (m_ids) {
		emailFree(m_ids);
		m_ids = NULL;
	}
}

int *MessageBufferIDList::GetIDs() const
{
	return m_count > 0 ? m_ids : NULL;
}

int MessageBufferIDList::GetCount() const
{
	return m_count;
}

MessageListInitResult::MessageListInitResult() : m_count(0), m_listId(0)
{
}

MessageListInitResult::~MessageListInitResult()
{
}

int MessageListInitResult::GetCount() const
{
	return m_count;
}

void MessageListInitResult::SetCount(int count)
{
	m_count = count;
}

int MessageListInitResult::GetListID() const
{
	return m_listId;
}

void MessageListInitResult::SetListID(int id)
{
	m_listId = id;
}

ReceiveProgressResult::~ReceiveProgressResult()
{
}

int ReceiveProgressResult::GetCurrent() const
{
	return m_current;
}

int ReceiveProgressResult::GetTotal() const
{
	return m_total;
}

int ReceiveProgressResult::GetPhase() const
{
	return m_phase;
}

SendProgressResult::~SendProgressResult()
{
}

int SendProgressResult::GetCurrent() const
{
	return m_current;
}

int SendProgressResult::GetTotal() const
{
	return m_total;
}

int SendProgressResult::GetPhase() const
{
	return m_phase;
}
