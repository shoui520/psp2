/*
 * Standalone read-only LiveSpace application database client implementation
 * (SceLsdbAppInfoSClientImplG), shared across non-shell system modules and apps
 * that read ur0:shell/db/app.db directly.
 */
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include "appinfo_sclient_g.h"

static paf::thread::Mutex s_appInfoSClientGMutex("SceLsdbAppInfoSClientImplG", 0);
const char *g_appDbPathG = "ur0:shell/db/app.db";
static int s_appDbRefCountG = 0;
static dbutil::Connection *s_appDbConnectionG = NULL;

static __attribute__((noinline)) int AppDbPrepareTitleList(dbutil::Connection *connection,
	dbutil::RefPtr<dbutil::Statement> *outStmt)
{
	return connection->Prepare(paf::string("SELECT titleId FROM tbl_appinfo"), outStmt);
}

AppInfoSClientImplG::AppInfoSClientImplG() : m_connection(NULL)
{
}

int AppInfoSClientImplG::Close()
{
	m_stmt.Clear();
	if (m_connection != NULL) {
		s_appInfoSClientGMutex.Lock();
		if (s_appDbRefCountG == 1) {
			if (s_appDbConnectionG != NULL)
				delete s_appDbConnectionG;
			s_appDbConnectionG = NULL;
		}
		m_connection = NULL;
		s_appDbRefCountG--;
		s_appInfoSClientGMutex.Unlock();
	}
	return 0;
}

AppInfoSClientImplG::~AppInfoSClientImplG()
{
	Close();
}

int AppInfoSClientImplG::Open()
{
	if (m_stmt.Get() != NULL)
		return LSDB_ERROR_NOT_READY;

	s_appInfoSClientGMutex.Lock();
	if (s_appDbRefCountG == 0) {
		s_appDbConnectionG = new dbutil::Connection;
		int result = s_appDbConnectionG->Open(paf::string(g_appDbPathG), 0x10000001);
		if (result != 0) {
			if (s_appDbConnectionG != NULL)
				delete s_appDbConnectionG;
			s_appDbConnectionG = NULL;
			s_appInfoSClientGMutex.Unlock();
			return result;
		}
		s_appDbConnectionG->SetBusyTimeout(30000);
		s_appDbConnectionG->Execute(paf::string("PRAGMA foreign_keys=ON"), 0, NULL, NULL,
					    NULL, NULL);
		s_appDbConnectionG->Execute(paf::string("PRAGMA recursive_triggers=ON"), 0, NULL,
					    NULL, NULL, NULL);
		s_appDbConnectionG->SetOption(1, true);
	}
	s_appDbRefCountG++;
	m_connection = s_appDbConnectionG;
	s_appInfoSClientGMutex.Unlock();

	return AppDbPrepareTitleList(m_connection, &m_stmt);
}

int AppInfoSClientImplG::GetAppInfo(const paf::string *titleId, LsdbAppInfoPtr *info)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbGetAppInfo(m_connection, titleId, info);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

int AppInfoSClientImplG::FindTitleIcon(const paf::string *titleId, LsdbIconPtr *icon, bool theme)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbFindTitleIcon(m_connection, titleId, icon, NULL, theme);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

int AppInfoSClientImplG::FindTitles(LsdbQueryCondition *conditions,
	paf::vector<paf::string> *titleIds, unsigned int flags)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbFindTitles(m_connection, conditions, titleIds, flags);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

int AppInfoSClientImplG::GetUriTitle(const char *uri, paf::string *titleId, unsigned int flags)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbGetUriTitle(m_connection, uri, flags, titleId);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

#ifdef LSDB_GAMEDATA_EXTRA
int AppInfoSClientImplG::HasAppInfo(const paf::string *titleId)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return 0;
	}
	if (m_connection == NULL)
		return 0;

	int result = AppDbHasAppInfo(m_connection, titleId);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

bool AppInfoSClientImplG::CheckUpdate(bool clearChanged)
{
	bool changed = (m_stmt->m_changed != 0);
	if (clearChanged)
		m_stmt->ClearChanged();
	return changed;
}
#endif

#ifdef LSDB_SETTINGS_EXTRA
int AppInfoSClientImplG::GetAppInfoValue(const paf::string *titleId, unsigned int key,
	LsdbValue *value)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbGetAppInfoValue(m_connection, titleId, key, value);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

SceInt64 AppInfoSClientImplG::GetConfigInt64(int key, SceInt64 defaultValue)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return defaultValue;
	}
	if (m_connection == NULL)
		return defaultValue;

	SceInt64 result = AppDbGetConfigInt64(m_connection, key, defaultValue);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

int AppInfoSClientImplG::GetThemeIds(paf::vector<paf::string> *ids)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbGetThemeIds(m_connection, ids);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}

int AppInfoSClientImplG::GetTheme(const paf::string *id, int language, LsdbTheme *theme)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbGetTheme(m_connection, id, language, theme);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}
#endif

#ifdef LSDB_CM_EXTRA
SceInt64 AppInfoSClientImplG::GetThemesSize()
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	SceInt64 result = AppDbGetThemesSize(m_connection);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}
#endif

#ifdef LSDB_DAILYCHECKER_EXTRA
int AppInfoSClientImplG::GetTitlesByCategory(const char **categories, unsigned int count,
	int limit, paf::vector<paf::string> *titleIds)
{
	s_appInfoSClientGMutex.Lock();
	if (m_connection == NULL || m_connection->Begin(0) != 0) {
		s_appInfoSClientGMutex.Unlock();
		return LSDB_ERROR_NOT_READY;
	}
	if (m_connection == NULL)
		return LSDB_ERROR_NOT_READY;

	int result = AppDbGetTitlesByCategory(m_connection, categories, count, limit, titleIds);
	m_connection->Rollback();
	s_appInfoSClientGMutex.Unlock();
	return result;
}
#endif
