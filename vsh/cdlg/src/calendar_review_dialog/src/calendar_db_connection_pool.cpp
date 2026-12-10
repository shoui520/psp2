/*
 * Sony CalendarCore thread-guarded database connection pool (0x81075674..0x8107586c).
 */
#include <kernel/threadmgr.h>

#include "calendar_db_types.h"

CalendarDbConnectionPool *CalendarDbConnectionPool::s_instance = NULL;

CalendarDbConnectionPool::CalendarDbConnectionPool()
	: m_mutex("SceCalendarCore_db_connection", 0)
{
}

CalendarDbConnectionPool::~CalendarDbConnectionPool()
{
}

CalendarDbConnectionPool *CalendarDbConnectionPool::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarDbConnectionPool();
	return s_instance;
}

void CalendarDbConnectionPool::DestroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

paf::common::SharedPtr<CalendarDbHandle> CalendarDbConnectionPool::AcquireHandle(int mode)
{
	m_mutex.Lock();
	CalendarDbPool *pool = CalendarDbPool::Instance();
	if (pool == NULL) {
		m_mutex.Unlock();
		return paf::common::SharedPtr<CalendarDbHandle>();
	}

	SceUID tid = sceKernelGetThreadId();
	if (pool->HasThreadHandle(tid)) {
		volatile int *trap = NULL;
		*trap = 0;
		m_mutex.Unlock();
		return paf::common::SharedPtr<CalendarDbHandle>();
	}

	int connMode;
	if (mode == 0) {
		connMode = 0;
	} else if (mode == 1) {
		connMode = 1;
	} else {
		m_mutex.Unlock();
		return paf::common::SharedPtr<CalendarDbHandle>();
	}

	dbutil::Connection *conn = pool->GetConnection(connMode);
	CalendarDbHandle *handle = new CalendarDbHandle(conn);
	pool->AddThreadHandle(tid, handle);
	paf::common::SharedPtr<CalendarDbHandle> sp(handle);
	m_mutex.Unlock();
	return sp;
}

void CalendarDbConnectionPool::ReleaseHandle(CalendarDbHandle *handle)
{
	m_mutex.Lock();
	CalendarDbPool *pool = CalendarDbPool::Instance();
	if (pool != NULL) {
		SceUID tid = sceKernelGetThreadId();
		if (pool->FindHandle(tid) == handle)
			pool->RemoveThreadHandle(tid);
	}
	m_mutex.Unlock();
}
