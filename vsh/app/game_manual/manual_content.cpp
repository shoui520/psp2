/*
 * What the application database tells of the title, and the source its manual is read from.
 */
#include <stddef.h>
#include <scetypes.h>
#include <framework.h>
#include <kernel/sysmodule.h>
#include <screenshot.h>
#include <kernel/regmgr.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <std/string.h>
#include "manual.h"
#include "manual_source.h"

/* sets the photo information of the screenshots taken (no name found) */
extern "C" int SceScreenShot_0757A17F(const SceScreenShotParam *param);

using namespace paf;

/* the title in the first system language, "TITLE_00" */
#define MANUAL_LSDB_KEY_TITLE_00	0xCF222A72u
#define MANUAL_LSDB_KEY_TITLE_01	0xD0222C05u
#define MANUAL_LSDB_KEY_TITLE_02	0xCD22274Cu
#define MANUAL_LSDB_KEY_TITLE_03	0xCE2228DFu
#define MANUAL_LSDB_KEY_TITLE_04	0xCB222426u
#define MANUAL_LSDB_KEY_TITLE_05	0xCC2225B9u
#define MANUAL_LSDB_KEY_TITLE_06	0xC9222100u
#define MANUAL_LSDB_KEY_TITLE_07	0xCA222293u
#define MANUAL_LSDB_KEY_TITLE_08	0xD722370Au
#define MANUAL_LSDB_KEY_TITLE_09	0xD822389Du
#define MANUAL_LSDB_KEY_TITLE_10	0x55253BFBu
#define MANUAL_LSDB_KEY_TITLE_11	0x54253A68u
#define MANUAL_LSDB_KEY_TITLE_12	0x57253F21u
#define MANUAL_LSDB_KEY_TITLE_13	0x56253D8Eu
#define MANUAL_LSDB_KEY_TITLE_14	0x59254247u
#define MANUAL_LSDB_KEY_TITLE_15	0x582540B4u
#define MANUAL_LSDB_KEY_TITLE_16	0x5B25456Du
#define MANUAL_LSDB_KEY_TITLE_17	0x5A2543DAu
#define MANUAL_LSDB_KEY_TITLE_18	0x4D252F63u
#define MANUAL_LSDB_KEY_TITLE_19	0x4C252DD0u

/* ATTRIBUTE: the manual starts with the health warning */
#define MANUAL_ATTRIBUTE_WARNING	0x200000

#define MANUAL_VERSION_DIGITS		6
#define MANUAL_REGION_DEFAULT		2

ManualContent::ManualContent()
	: m_version(0), m_type(MANUAL_CONTENT_GAME), m_warning(false), m_region(MANUAL_REGION_DEFAULT)
{
	sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
}

ManualContent::~ManualContent()
{
	sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
}

ManualSource *ManualContent::CreateSource(int32_t type, ManualSourceParam *param)
{
	param->landscapeX = 1;
	param->landscapeY = 3;
	param->landscapeCache = 5;
	param->portraitX = 2;
	param->portraitY = 2;
	param->portraitCache = 5;

	switch (type) {
	case MANUAL_CONTENT_UNKNOWN:
	case MANUAL_CONTENT_PSP:
	case MANUAL_CONTENT_PSP_OTHER:
	case MANUAL_CONTENT_PSONE:
	{
		PspDocument *document;

		if (type == MANUAL_CONTENT_PSONE)
			document = new PsoneDocumentFile(param->path);
		else
			document = new PspDocumentFile(param->path);
		if (document == NULL)
			return NULL;
		return new PspManualSource(type, param, document);
	}
	case MANUAL_CONTENT_GAME:
		return new GameManualSource(type, param);
	case MANUAL_CONTENT_PSM:
		return new PsmManualSource(type, param);
	default:
		return NULL;
	}
}

/* the title ID, the last name of the title's path */
int32_t ManualGetTitleId(const string &path, string *titleId)
{
	uint32_t pos = path.rfind("/", string::npos, sce_paf_strlen("/"));

	if (pos == string::npos)
		return MANUAL_ERROR_BAD_PATH;
	*titleId = path.substr(pos + 1, path.length() - pos);
	return 0;
}

static int32_t GetWarning(const LsdbAppInfoPtr &info, const int32_t &type, bool *warning)
{
	if (type == MANUAL_CONTENT_GAME || type == MANUAL_CONTENT_PSM) {
		LsdbAppInfo::iterator it = info->find(LSDB_KEY_ATTRIBUTE);
		if (it == info->end())
			return MANUAL_ERROR_NO_PARAMETER;

		SceInt64 attribute = 0;
		if (it->second.type == LSDB_VALUE_INTEGER)
			attribute = it->second.integer;
		*warning = (attribute & MANUAL_ATTRIBUTE_WARNING) != 0;
	} else {
		*warning = false;
	}
	return 0;
}

/* the string's length, at most the size given; 0 without one */
static inline size_t GetLength(const char *text, size_t size)
{
	size_t length;

	if (text == NULL)
		return 0;
	for (length = 0; length < size; length++) {
		if (*text++ == '\0')
			break;
	}
	return length;
}

/* the digits of a version "XX.XX" or "X.XX" as a number */
static int32_t ParseLongVersion(const char *version, uint32_t size, uint32_t *number)
{
	uint32_t len = GetLength(version, size);

	if (len > size - 1)
		return MANUAL_ERROR_BAD_VERSION;

	uint32_t value = 0;
	int32_t scale = 1;
	for (int32_t i = (int32_t)len - 1; i >= 0; i--) {
		if (version[i] != '.') {
			value += (version[i] - '0') * scale;
			scale *= 10;
		}
	}
	*number = value;
	return 0;
}

static int32_t ParseShortVersion(const char *version, uint32_t size, uint32_t *number)
{
	uint32_t len = GetLength(version, size);

	if (len > size - 1)
		return MANUAL_ERROR_BAD_VERSION;

	uint32_t value = 0;
	int32_t scale = 1;
	for (int32_t i = (int32_t)len - 1; i >= 0; i--) {
		if (version[i] != '.') {
			value += (version[i] - '0') * scale;
			scale *= 10;
		}
	}
	*number = value;
	return 0;
}

/* the title's name given to the screenshots */
static int32_t SetScreenShotTitle(const LsdbAppInfoPtr &info)
{
	char title[129];
	SceScreenShotParam param;
	uint32_t key;

	LsdbAppInfo::iterator it = info->end();
	Framework *framework = Framework::Instance();
	if (framework == NULL)
		return MANUAL_ERROR_NOT_READY;

	uint32_t defaultKey = LSDB_KEY_TITLE;
	switch (framework->GetLocale()) {
	case 0:
		key = MANUAL_LSDB_KEY_TITLE_00;
		break;
	case 1:
		key = MANUAL_LSDB_KEY_TITLE_01;
		break;
	case 2:
		key = MANUAL_LSDB_KEY_TITLE_02;
		break;
	case 3:
		key = MANUAL_LSDB_KEY_TITLE_03;
		break;
	case 4:
		key = MANUAL_LSDB_KEY_TITLE_04;
		break;
	case 5:
		key = MANUAL_LSDB_KEY_TITLE_05;
		break;
	case 6:
		key = MANUAL_LSDB_KEY_TITLE_06;
		break;
	case 7:
		key = MANUAL_LSDB_KEY_TITLE_07;
		break;
	case 8:
		key = MANUAL_LSDB_KEY_TITLE_08;
		break;
	case 9:
		key = MANUAL_LSDB_KEY_TITLE_09;
		break;
	case 10:
		key = MANUAL_LSDB_KEY_TITLE_10;
		break;
	case 11:
		key = MANUAL_LSDB_KEY_TITLE_11;
		break;
	case 12:
		key = MANUAL_LSDB_KEY_TITLE_12;
		break;
	case 13:
		key = MANUAL_LSDB_KEY_TITLE_13;
		break;
	case 14:
		key = MANUAL_LSDB_KEY_TITLE_14;
		break;
	case 15:
		key = MANUAL_LSDB_KEY_TITLE_15;
		break;
	case 16:
		key = MANUAL_LSDB_KEY_TITLE_16;
		break;
	case 17:
		key = MANUAL_LSDB_KEY_TITLE_17;
		break;
	case 18:
		key = MANUAL_LSDB_KEY_TITLE_18;
		break;
	case 19:
		key = MANUAL_LSDB_KEY_TITLE_19;
		break;
	default:
		key = defaultKey;
		break;
	}

	LsdbAppInfo::iterator found = info->find(key);
	if (found == it)
		found = info->find(defaultKey);
	if (found != it) {
		sce_paf_strncpy(title, LsdbValueText(found->second), sizeof(title) - 1);
		title[sizeof(title) - 1] = '\0';
		sce_paf_memset(&param, 0, sizeof(param));
		param.gameTitle = reinterpret_cast<const SceChar8 *>(title);
		int32_t ret = SceScreenShot_0757A17F(&param);
		if (ret < 0)
			return ret;
	}
	return 0;
}

/* the platform, by where the title is installed */
static int32_t GetType(const LsdbAppInfoPtr &info)
{
	int32_t type;
	LsdbAppInfo::iterator end = info->end();
	LsdbAppInfo::iterator it = info->find(LSDB_KEY_ORG_PATH);

	if (it == end)
		return MANUAL_ERROR_NO_PARAMETER;

	string path(LsdbValueText(it->second));
	if (sce_paf_strncmp(path.c_str(), "ux0:pspemu/PSP/GAME",
			    GetLength("ux0:pspemu/PSP/GAME", sizeof("ux0:pspemu/PSP/GAME"))) == 0) {
		it = info->find(LSDB_KEY_CATEGORY);
		if (it == end)
			return MANUAL_ERROR_NO_PARAMETER;

		string category(LsdbValueText(it->second));
		type = MANUAL_CONTENT_PSP;
		if (category == "ME")
			type = MANUAL_CONTENT_PSONE;
	} else {
		type = MANUAL_CONTENT_GAME;
		if (sce_paf_strncmp(path.c_str(), "ux0:psm/",
				    GetLength("ux0:psm/", sizeof("ux0:psm/"))) == 0)
			type = MANUAL_CONTENT_PSM;
	}
	return type;
}

static int32_t GetAppInfo(const string &titleId, LsdbAppInfoPtr *info)
{
	AppInfoSClientG *client = new AppInfoSClientG();
	if (client == NULL)
		return MANUAL_ERROR_NO_MEMORY;

	int32_t ret = client->Initialize();
	if (ret < 0) {
		delete client;
		return ret;
	}

	{
		string id(titleId.c_str());

		ret = client->GetAppInfo(&id, info);
	}
	if (ret < 0) {
		delete client;
		return ret;
	}
	delete client;
	return 0;
}

int32_t ManualContent::Load(const string &titleId)
{
	if (titleId.empty()) {
		m_version = 0;
		return 0;
	}

	LsdbAppInfoPtr info(new LsdbAppInfo());
	if (info.get() == NULL)
		return MANUAL_ERROR_NO_MEMORY;

	int32_t ret = GetAppInfo(string(titleId.c_str()), &info);
	if (ret < 0)
		return ret;

	m_type = GetType(info);
	ret = SetScreenShotTitle(info);
	if (ret < 0)
		return ret;

	LsdbAppInfo::iterator it = info->find(LSDB_KEY_APP_VER);
	m_version = 0;
	if (it != info->end()) {
		const char *version = LsdbValueText(it->second);
		if (version[1] == '.')
			ParseShortVersion(version, MANUAL_VERSION_DIGITS, &m_version);
		else if (version[2] == '.')
			ParseLongVersion(version, MANUAL_VERSION_DIGITS, &m_version);
	}

	ret = GetWarning(info, m_type, &m_warning);
	if (ret < 0)
		return ret;

	m_region = sceRegMgrSrvGetRegion();
	if (m_region <= 0)
		m_region = MANUAL_REGION_DEFAULT;
	return 0;
}
