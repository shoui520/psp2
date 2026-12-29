/*
 * Standalone read-only application database client (SceLsdbAppInfoSClientImplG): opens
 * ur0:shell/db/app.db directly via dbutil::Connection for non-shell modules and apps.
 */
#ifndef LIVESPACE_DB_APPINFO_SCLIENT_G_H
#define LIVESPACE_DB_APPINFO_SCLIENT_G_H

#include "livespace_db_internal.h"
#include <dbutil/statement.h>

class AppInfoSClientImplG {
public:
	AppInfoSClientImplG();
	~AppInfoSClientImplG();

	int Open();
	__attribute__((noinline)) int Close();
	int GetAppInfo(const paf::string *titleId, LsdbAppInfoPtr *info);
	int FindTitleIcon(const paf::string *titleId, LsdbIconPtr *icon, bool theme);
	int FindTitles(LsdbQueryCondition *conditions, paf::vector<paf::string> *titleIds,
		       unsigned int flags);
	int GetUriTitle(const char *uri, paf::string *titleId, unsigned int flags);
#ifdef LSDB_GAMEDATA_EXTRA
	int HasAppInfo(const paf::string *titleId);
	bool CheckUpdate(bool clearChanged);
#endif
#ifdef LSDB_SETTINGS_EXTRA
	int GetAppInfoValue(const paf::string *titleId, unsigned int key, LsdbValue *value);
	SceInt64 GetConfigInt64(int key, SceInt64 defaultValue);
	int GetThemeIds(paf::vector<paf::string> *ids);
	int GetTheme(const paf::string *id, int language, LsdbTheme *theme);
#endif

#ifdef LSDB_CM_EXTRA
	SceInt64 GetThemesSize();
#endif
#ifdef LSDB_DAILYCHECKER_EXTRA
	int GetTitlesByCategory(const char **categories, unsigned int count, int limit,
				paf::vector<paf::string> *titleIds);
#endif

	dbutil::Connection *m_connection;
	dbutil::RefPtr<dbutil::Statement> m_stmt;
};

class AppInfoSClientG {
public:
	AppInfoSClientG();
	~AppInfoSClientG();

	int Initialize();
	int Terminate();
	int GetAppInfo(const paf::string *titleId, LsdbAppInfoPtr *info);
	int FindTitleIcon(const paf::string *titleId, LsdbIconPtr *icon, bool theme);
	int FindTitles(LsdbQueryCondition *conditions, paf::vector<paf::string> *titleIds,
		       unsigned int flags);
	int GetUriTitle(const char *uri, paf::string *titleId, unsigned int flags);
#ifdef LSDB_GAMEDATA_EXTRA
	int HasAppInfo(const paf::string *titleId);
	bool CheckUpdate(bool clearChanged);
#endif
#ifdef LSDB_SETTINGS_EXTRA
	int GetAppInfoValue(const paf::string *titleId, unsigned int key, LsdbValue *value);
	SceInt64 GetConfigInt64(int key, SceInt64 defaultValue);
	int GetThemeIds(paf::vector<paf::string> *ids);
	int GetTheme(const paf::string *id, int language, LsdbTheme *theme);
#endif

#ifdef LSDB_CM_EXTRA
	SceInt64 GetThemesSize();
#endif
#ifdef LSDB_DAILYCHECKER_EXTRA
	int GetTitlesByCategory(const char **categories, unsigned int count, int limit,
				paf::vector<paf::string> *titleIds);
#endif

	AppInfoSClientImplG *m_impl;
};

#endif
