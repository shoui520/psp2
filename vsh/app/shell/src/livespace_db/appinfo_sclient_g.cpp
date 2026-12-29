/*
 * Standalone read-only LiveSpace application database client wrapper (AppInfoSClientG),
 * shared across non-shell system modules and apps that read ur0:shell/db/app.db directly.
 */
#include "appinfo_sclient_g.h"

AppInfoSClientG::AppInfoSClientG() : m_impl(NULL)
{
}

int AppInfoSClientG::Terminate()
{
	if (m_impl != NULL) {
		delete m_impl;
		m_impl = NULL;
	}
	return 0;
}

AppInfoSClientG::~AppInfoSClientG()
{
	if (m_impl != NULL) {
		delete m_impl;
		m_impl = NULL;
	}
}

int AppInfoSClientG::Initialize()
{
	if (m_impl != NULL)
		return LSDB_ERROR_NOT_READY;
	m_impl = new AppInfoSClientImplG;
	int result = m_impl->Open();
	if (result != 0 && m_impl != NULL) {
		delete m_impl;
		m_impl = NULL;
	}
	return result;
}

int AppInfoSClientG::GetAppInfo(const paf::string *titleId, LsdbAppInfoPtr *info)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->GetAppInfo(titleId, info);
}

int AppInfoSClientG::FindTitleIcon(const paf::string *titleId, LsdbIconPtr *icon, bool theme)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->FindTitleIcon(titleId, icon, theme);
}

int AppInfoSClientG::FindTitles(LsdbQueryCondition *conditions,
	paf::vector<paf::string> *titleIds, unsigned int flags)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->FindTitles(conditions, titleIds, flags);
}

int AppInfoSClientG::GetUriTitle(const char *uri, paf::string *titleId, unsigned int flags)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->GetUriTitle(uri, titleId, flags);
}

#ifdef LSDB_GAMEDATA_EXTRA
int AppInfoSClientG::HasAppInfo(const paf::string *titleId)
{
	if (m_impl == NULL)
		return 0;
	return m_impl->HasAppInfo(titleId);
}

bool AppInfoSClientG::CheckUpdate(bool clearChanged)
{
	if (m_impl == NULL)
		return false;
	return m_impl->CheckUpdate(clearChanged);
}
#endif

#ifdef LSDB_SETTINGS_EXTRA
int AppInfoSClientG::GetAppInfoValue(const paf::string *titleId, unsigned int key,
	LsdbValue *value)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->GetAppInfoValue(titleId, key, value);
}

SceInt64 AppInfoSClientG::GetConfigInt64(int key, SceInt64 defaultValue)
{
	if (m_impl == NULL)
		return defaultValue;
	return m_impl->GetConfigInt64(key, defaultValue);
}

int AppInfoSClientG::GetThemeIds(paf::vector<paf::string> *ids)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->GetThemeIds(ids);
}

int AppInfoSClientG::GetTheme(const paf::string *id, int language, LsdbTheme *theme)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->GetTheme(id, language, theme);
}
#endif

#ifdef LSDB_CM_EXTRA
SceInt64 AppInfoSClientG::GetThemesSize()
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->GetThemesSize();
}
#endif

#ifdef LSDB_DAILYCHECKER_EXTRA
int AppInfoSClientG::GetTitlesByCategory(const char **categories, unsigned int count, int limit,
	paf::vector<paf::string> *titleIds)
{
	if (m_impl == NULL)
		return LSDB_ERROR_NOT_READY;
	return m_impl->GetTitlesByCategory(categories, count, limit, titleIds);
}
#endif
