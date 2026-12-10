/*
 * Sony CalendarCore database handle wrapper (0x8107557c..0x81075674).
 */
#include "calendar_db_types.h"

CalendarDbHandle::CalendarDbHandle(dbutil::Connection *conn)
	: m_conn(conn)
{
}

CalendarDbHandle::~CalendarDbHandle()
{
	CalendarDbConnectionPool::Instance()->ReleaseHandle(this);
}

int CalendarDbHandle::Execute(const paf::string &sql, int count, const dbutil::Value *values,
			      dbutil::Result *result, SceInt64 *lastRowid, int *changes)
{
	if (m_conn != NULL)
		return m_conn->Execute(sql, count, values, result, lastRowid, changes);
	return (int)DBUTIL_ERROR_INVALID_STATE;
}

int CalendarDbHandle::GetChanges()
{
	if (m_conn != NULL)
		return m_conn->GetChanges();
	return (int)DBUTIL_ERROR_INVALID_STATE;
}

SceInt64 CalendarDbHandle::GetLastInsertRowid()
{
	if (m_conn != NULL)
		return m_conn->GetLastInsertRowid();
	return (SceInt64)(uint32_t)DBUTIL_ERROR_INVALID_STATE;
}

int CalendarDbHandle::Begin(int mode)
{
	if (m_conn != NULL)
		return m_conn->Begin(mode);
	return (int)DBUTIL_ERROR_INVALID_STATE;
}

int CalendarDbHandle::Commit()
{
	if (m_conn != NULL)
		return m_conn->Commit();
	return (int)DBUTIL_ERROR_INVALID_STATE;
}

bool CalendarDbHandle::HasLowerPriorityWaiting()
{
	CalendarDbPool *pool = CalendarDbPool::Instance();
	if (pool != NULL)
		return pool->HasLowerPriorityWaitingThread();
	return false;
}
