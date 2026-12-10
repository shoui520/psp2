/*
 * Sony CalendarCore database connection holder (0x81053802..0x81053a6c).
 */
#include "calendar_db_types.h"

extern "C" int SceDbrecoveryUtility_4AB1DAA9(int err, const char *path, int flags);

CalendarDbHolder *CalendarDbHolder::s_instance = NULL;
paf::thread::RMutex CalendarDbHolder::s_lock("SceCalendarDBManagerLock", 0);

CalendarDbHolder::CalendarDbHolder(const CalendarDbConfig &cfg)
	: m_dbPath(cfg.dbPath)
	, m_recoveryPath(cfg.recoveryPath)
	, m_busyTimeoutMs(cfg.busyTimeoutMs)
{
	m_connections[0].Open(m_dbPath, 1);
	m_connections[0].SetBusyTimeout(m_busyTimeoutMs);
	dbutil::Connection::ErrorHandler roHandler;
	roHandler.callback = &CalendarDbHolder::OnDbError;
	roHandler.arg = this;
	m_connections[0].SetErrorHandler(&roHandler);

	m_connections[1].Open(m_dbPath, 0x10000002);
	m_connections[1].SetBusyTimeout(m_busyTimeoutMs);
	dbutil::Connection::ErrorHandler rwHandler;
	rwHandler.callback = &CalendarDbHolder::OnDbError;
	rwHandler.arg = this;
	m_connections[1].SetErrorHandler(&rwHandler);
}

int CalendarDbHolder::Initialize(const CalendarDbConfig &cfg)
{
	s_lock.Lock();
	if (s_instance == NULL)
		s_instance = new CalendarDbHolder(cfg);
	s_lock.Unlock();
	return 0;
}

void CalendarDbHolder::Terminate()
{
	s_lock.Lock();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
	s_lock.Unlock();
}

dbutil::Connection *CalendarDbHolder::GetConnection(int mode)
{
	s_lock.Lock();
	dbutil::Connection *conn = NULL;
	if (s_instance != NULL)
		conn = &s_instance->m_connections[mode];
	s_lock.Unlock();
	return conn;
}

CalendarDbHolder::~CalendarDbHolder()
{
	m_connections[0].Close();
	m_connections[1].Close();
}

void CalendarDbHolder::OnDbError(void *arg, int err)
{
	if (err < 0) {
		CalendarDbHolder *holder = static_cast<CalendarDbHolder *>(arg);
		SceDbrecoveryUtility_4AB1DAA9(err, holder->m_recoveryPath.c_str(), 1);
	}
}
