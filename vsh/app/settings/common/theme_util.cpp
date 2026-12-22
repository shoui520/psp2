/*
 * SceThemeUtil implementation (0x81178de8..0x81179c88 in NPXS10015 CEX).
 * Provides theme enumeration, metadata lookup (via AppInfoSClientG + ShellThemeReader),
 * apply/delete via SceShellUtil, and ux0:theme/ mount/unmount via sceAppMgrThemeDataMount.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <kernel/regmgr.h>
#include <vshbridge.h>
#include <framework.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <vsh/lowlayer/src/shell_svc/shell_util.h>
#include <vsh/app/shell/theme.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include <vsh/app/shell/src/livespace_db/lsdb_keys.h>
#include "theme_util.h"

extern "C" {
int32_t sceAppMgrUmount(const char *mountPoint);
}

using namespace paf;

#define THEME_UTIL_ERROR_ALREADY_INIT	((int)0x80109110)
#define THEME_UTIL_ERROR_NOT_INIT	((int)0x80109111)
#define THEME_UTIL_ERROR_NO_MEMORY	((int)0x80109120)
#define THEME_UTIL_ERROR_ALREADY_MOUNT	((int)0x80109131)
#define THEME_UTIL_ERROR_NOT_MOUNTED	((int)0x80109132)
#define THEME_UTIL_ERROR_INTERNAL	((int)0x801091FF)

static const wstring &getLocalizedThemeText(const LsdbThemeText &text, Locale locale)
{
	if ((unsigned int)locale < LSDB_THEME_LANGUAGES &&
	    text.m_language[locale].size() != 0)
		return text.m_language[locale];
	return text.m_default;
}

class ThemeUtilImpl {
public:
	ThemeUtilImpl();
	virtual ~ThemeUtilImpl();

	int RefreshCurrentTheme();
	static bool HasThemeXml(const string &dirPath);
	int GetList(vector<string> *outList);
	int GetCurrentTheme(string *outPath);
	int GetDefaultTheme(string *outPath);
	int GetInfo(const string &path, LsdbTheme *outTheme);
	int Change(const string &path);
	int Delete(const string &path);
	int Mount(const string &path, string *outMountPoint);
	int Unmount(const string &path);

	int m_reserved;			/* +0x04 */
	thread::Mutex m_mutex;		/* +0x08 (0x20 bytes) */
	AppInfoSClientG m_dbClient;	/* +0x28 */
	string m_currentTheme;		/* +0x2C */
	string m_mountedTheme;		/* +0x38 */
	char m_mountPoint[16];		/* +0x44 */
};

static ThemeUtilImpl *s_themeUtil = NULL;

ThemeUtilImpl::ThemeUtilImpl()
	: m_mutex("SceThemeUtilImpl", 0)
{
	m_currentTheme = "";
	m_mountedTheme = "";
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
	m_dbClient.Initialize();
	RefreshCurrentTheme();
}

ThemeUtilImpl::~ThemeUtilImpl()
{
	m_dbClient.Terminate();
}

int ThemeUtilImpl::RefreshCurrentTheme()
{
	char buf[256];
	int ret = sceRegMgrGetKeyStr("/CONFIG/THEME", "current_theme", buf, sizeof(buf));
	if (ret == 0) {
		m_currentTheme = buf;
		if (sce_paf_strncmp(m_currentTheme.c_str(), "ux0:theme/", 10) == 0) {
			LsdbTheme theme;
			ret = m_dbClient.GetTheme(&m_currentTheme,
						  Framework::Instance()->GetLocale(), &theme);
			if (ret != 0) {
				m_currentTheme = "ur0:shell/theme";
				ret = 0;
			}
		}
	}
	return ret;
}

bool ThemeUtilImpl::HasThemeXml(const string &dirPath)
{
	string xmlPath = dirPath + "/" + "theme.xml";
	return LocalFile::Exists(xmlPath.c_str());
}

int ThemeUtilImpl::GetList(vector<string> *outList)
{
	outList->clear();
	if (m_currentTheme == "ur0:shell/theme")
		outList->push_back(string("ur0:shell/theme"));

	m_dbClient.GetThemeIds(outList);

	SceUInt32 idVal = 0;
	if (vshIdStorageLookup(278, 0, &idVal, sizeof(idVal)) == 0 && (idVal & 4) != 0) {
		if (HasThemeXml(string("pd0:theme")))
			outList->push_back(string("pd0:theme"));
	}

	outList->push_back(string("vs0:data/internal/theme"));
	return 0;
}

int ThemeUtilImpl::GetCurrentTheme(string *outPath)
{
	*outPath = m_currentTheme;
	return 0;
}

int ThemeUtilImpl::GetDefaultTheme(string *outPath)
{
	*outPath = "vs0:data/internal/theme";
	return 0;
}

int ThemeUtilImpl::GetInfo(const string &path, LsdbTheme *outTheme)
{
	int ret = 0;
	if (path == "vs0:data/internal/theme") {
		outTheme->id = path;
		outTheme->type = 300;
		outTheme->packageImageFilePath = "theme_defaultImage.png";
		outTheme->homePreviewFilePath = "defaultTheme_homeScreen.png";
		outTheme->startPreviewFilePath = "defaultTheme_startScreen.png";
		return 0;
	}

	if (path == "pd0:theme" || path == "ur0:shell/theme" || path == "host0:theme") {
		Locale locale = Framework::Instance()->GetLocale();
		ShellThemeReader reader(path.c_str(), locale);
		ret = reader.Load();
		if (ret == 0) {
			common::SharedPtr<LsdbThemeInfo> info = reader.GetThemeInfo();
			if (info.get() != NULL) {
				outTheme->id = path;
				outTheme->type = (path == "pd0:theme") ? 200 : 50;
				outTheme->packageImageFilePath = info->m_infomationProperty.m_packageImageFilePath;
				outTheme->homePreviewFilePath = info->m_infomationProperty.m_homePreviewFilePath;
				outTheme->startPreviewFilePath = info->m_infomationProperty.m_startPreviewFilePath;
				outTheme->titleDefault = getLocalizedThemeText(
					info->m_infomationProperty.m_title,
					Framework::Instance()->GetLocale());
				outTheme->providerDefault = getLocalizedThemeText(
					info->m_infomationProperty.m_provider,
					Framework::Instance()->GetLocale());
				outTheme->contentVer = info->m_infomationProperty.m_contentVer;
				outTheme->lastModifiedTime = info->m_lastModifiedTime;
			} else {
				ret = THEME_UTIL_ERROR_INTERNAL;
			}
		}
		return ret;
	}

	return m_dbClient.GetTheme(&path, Framework::Instance()->GetLocale(), outTheme);
}

int ThemeUtilImpl::Change(const string &path)
{
	int ret = SceShellUtil_48C7E8F8(path.c_str());
	RefreshCurrentTheme();
	if (((ret >> 16) & 0xFFF) == 0xD) {
		int level = (sceRegMgrIsBlueScreen(ret) == 1) ? 4 : 5;
		return SceShellUtil_BB54D049(level, ret, 0);
	}
	return ret;
}

int ThemeUtilImpl::Delete(const string &path)
{
	int ret = SceShellUtil_B67A0C68(path.c_str());
	RefreshCurrentTheme();
	if (((ret >> 16) & 0xFFF) == 0xD) {
		int level = (sceRegMgrIsBlueScreen(ret) == 1) ? 4 : 5;
		return SceShellUtil_BB54D049(level, ret, 0);
	}
	return ret;
}

int ThemeUtilImpl::Mount(const string &path, string *outMountPoint)
{
	int ret = THEME_UTIL_ERROR_ALREADY_MOUNT;
	m_mutex.Lock();
	if (m_mountedTheme == "") {
		if (sce_paf_strncmp(path.c_str(), "ux0:theme/", 10) != 0) {
			*outMountPoint = path + "/";
			ret = 0;
			m_mountedTheme = path;
		} else {
			size_t pos = path.rfind('/');
			if (pos == string::npos || pos >= path.size() - 1) {
				ret = THEME_UTIL_ERROR_INTERNAL;
			} else {
				string contentId = path.substr(pos + 1, string::npos);
				ret = sceAppMgrThemeDataMount(contentId.c_str(), NULL, NULL, m_mountPoint);
				if (ret == 0) {
					*outMountPoint = m_mountPoint;
					m_mountedTheme = path;
				}
			}
		}
	}
	m_mutex.Unlock();
	return ret;
}

int ThemeUtilImpl::Unmount(const string &path)
{
	int ret = THEME_UTIL_ERROR_NOT_MOUNTED;
	m_mutex.Lock();
	if (path == m_mountedTheme) {
		if (m_mountPoint[0] == '\0') {
			ret = 0;
			m_mountedTheme = "";
		} else {
			ret = sceAppMgrUmount(m_mountPoint);
			if (ret == 0) {
				sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
				m_mountedTheme = "";
			}
		}
	}
	m_mutex.Unlock();
	return ret;
}

int sceThemeUtilInit(void)
{
	if (s_themeUtil != NULL)
		return THEME_UTIL_ERROR_ALREADY_INIT;
	s_themeUtil = new ThemeUtilImpl();
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NO_MEMORY;
	return 0;
}

int sceThemeUtilTerm(void)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	delete s_themeUtil;
	s_themeUtil = NULL;
	return 0;
}

int sceThemeUtilGetList(vector<string> *outList)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->GetList(outList);
}

int sceThemeUtilGetCurrentTheme(string *outPath)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->GetCurrentTheme(outPath);
}

int sceThemeUtilGetDefaultTheme(string *outPath)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->GetDefaultTheme(outPath);
}

int sceThemeUtilGetInfo(const string &path, LsdbTheme *outTheme)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->GetInfo(path, outTheme);
}

int sceThemeUtilChange(const string &path)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->Change(path);
}

int sceThemeUtilDelete(const string &path)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->Delete(path);
}

int sceThemeUtilMount(const string &path, string *outMountPoint)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->Mount(path, outMountPoint);
}

int sceThemeUtilUnmount(const string &path)
{
	if (s_themeUtil == NULL)
		return THEME_UTIL_ERROR_NOT_INIT;
	return s_themeUtil->Unmount(path);
}
