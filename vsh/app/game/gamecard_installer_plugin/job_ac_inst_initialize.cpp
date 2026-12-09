/*
 * SceGameCardInstallerPlugin: Job_AcInstIntialize, which reads what the game card says of its
 * additional contents, lists them and finds the installed applications they may be of
 * (0x8100AA2C..0x8100C3F0).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/iofilemgr_dirent.h>
#include <kernel/libkernel.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <appmgr/appmgr.h>
#include <pfsmgr/pfsmgr.h>
#include <sysmodule/sysmodule.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <plugin.h>
#include <console_info/console_info.h>
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_jobs.h"
#include "gamecard_installer_sfo.h"

using namespace paf;

extern "C" {
SceInt32 scePromoterUtilityInit(void);
SceInt32 scePromoterUtilityExit(void);
SceInt32 scePromoterUtilityCheckExist(const char *titleId, SceInt32 *res);
int SceLsdb_9B5ABE3E(AppInfoQClient *client, const paf::string *titleId);
}

/* a parameter name's hash, worked out in place */
#define LSDB_KEY_HASH_INLINE(s)	LsdbKeyHasher<(int)(sizeof(s) - 1)>::Hash(s)

PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbValue, paf::allocator<LsdbValue>)

#define GUIDE_SIZE		256
#define LABEL_LENGTH		16
#define ADDCONT_DIR_KEY_COUNT	8
/* the mount of an application's own data, its icon in it */
#define MOUNT_ID_APP_DATA	110
#define TEXTURE_ID_DEFAULT_ICON	0x264C5084u
/* the console's count of game cards with additional contents looked at */
#define CONSOLE_INFO_GAMECARD_AC_CHECKS	245
/* what the promoter says of a title that is installed */
#define PROMOTER_EXIST_APP	2
#define PROMOTER_EXIST_PATCHED	3

Job_AcInstIntialize::Job_AcInstIntialize(Plugin *plugin, Callback callback, GameCardAcInfo *info,
					 void *arg)
	: job::JobItem("Job_AcInstIntialize", NULL), m_arg(arg), m_plugin(plugin),
	  m_callback(callback), m_info(info), m_hasApp(false)
{
}

Job_AcInstIntialize::~Job_AcInstIntialize()
{
}

int Job_AcInstIntialize::ReadSfo(GameCardSfoFile *sfo, SceInt32 language)
{
	const void *value = NULL;
	SceSize len = 0;
	SceSize maxLen = 0;
	int ret = gameCardSfoGetParam(sfo, "ACINST_TITLE_ID_0", &value, &len, &maxLen);

	if (ret < 0)
		return ret;
	m_info->titleId = string(static_cast<const char *>(value));

	ret = gameCardSfoGetParam(sfo, "ACINST_SIZE_0", &value, &len, &maxLen);
	if (ret < 0)
		return ret;
	m_info->clusters = *static_cast<const SceInt32 *>(value);

	int guideRet = gameCardSfoGetParamSized(sfo, gameCardSfoAcGuideNoAppKey(language), &value,
						&len, &maxLen, GUIDE_SIZE);

	if (guideRet < 0 && language != -1)
		guideRet = gameCardSfoGetParamSized(sfo, gameCardSfoAcGuideNoAppKey(-1), &value,
						    &len, &maxLen, GUIDE_SIZE);
	if (guideRet >= 0)
		m_guideNoApp = string(static_cast<const char *>(value));

	guideRet = gameCardSfoGetParamSized(sfo, gameCardSfoAcGuideFinishKey(language), &value,
					    &len, &maxLen, GUIDE_SIZE);
	if (guideRet < 0 && language != -1)
		guideRet = gameCardSfoGetParamSized(sfo, gameCardSfoAcGuideFinishKey(-1), &value,
						    &len, &maxLen, GUIDE_SIZE);
	if (guideRet >= 0)
		m_guideFinish = string(static_cast<const char *>(value));
	return 0;
}

int Job_AcInstIntialize::CheckPromoted()
{
	SceInt32 res = 0;
	int ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);

	if (ret < 0)
		return ret;

	ret = scePromoterUtilityInit();
	if (ret >= 0) {
		vector<string>::iterator it = m_info->titleIds.begin();

		while (it != m_info->titleIds.end()) {
			if (scePromoterUtilityCheckExist(it->c_str(), &res) < 0)
				it = m_info->titleIds.erase(it);
			else if (res == PROMOTER_EXIST_APP || res == PROMOTER_EXIST_PATCHED)
				++it;
			else
				it = m_info->titleIds.erase(it);
		}
		scePromoterUtilityExit();
		ret = 0;
	}
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	return ret;
}

int Job_AcInstIntialize::FindApps(const char *titleId, SceUInt8 *installed)
{
	AppInfoQClient client;

	SceLsdb_A6D8772C(&client);

	int ret = SceLsdb_E90B81CD(&client);

	if (ret < 0) {
		SceLsdb_E2101B03(&client);
		return ret;
	}

	if (installed != NULL)
		*installed = SceLsdb_9B5ABE3E(&client, &string(titleId));

	/* an application names the titles whose additional contents it takes */
	static SceUInt32 s_addcontDirKeys[ADDCONT_DIR_KEY_COUNT] = {
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT"),
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT_ADD_1"),
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT_ADD_2"),
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT_ADD_3"),
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT_ADD_4"),
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT_ADD_5"),
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT_ADD_6"),
		LSDB_KEY_HASH_INLINE("INSTALL_DIR_ADDCONT_ADD_7"),
	};
	{
		vector<string> titleIds;

		for (SceUInt32 i = 0; i < ADDCONT_DIR_KEY_COUNT; i++) {
			LsdbQueryCondition cond;

			cond.key = 0;
			cond.op = LSDB_QUERY_OP_EQUAL;
			cond.next = NULL;
			{
				LsdbValue value(LSDB_VALUE_TEXT);

				value.SetText(titleId);
				cond.values.push_back(value);
			}
			cond.key = s_addcontDirKeys[i];
			cond.op = LSDB_QUERY_OP_EQUAL;

			ret = SceLsdb_76B75713(&client, &cond, &titleIds, 0);
			if (ret < 0)
				continue;

			for (SceUInt32 j = 0; j < titleIds.size(); j++) {
				bool found = false;

				for (SceUInt32 k = 0; k < m_info->titleIds.size(); k++) {
					if (m_info->titleIds[k] == titleIds[j]) {
						found = true;
						break;
					}
				}
				if (!found)
					m_info->titleIds.push_back(titleIds[j]);
			}
		}

		CheckPromoted();
	}

	SceLsdb_E2101B03(&client);
	return ret;
}

int Job_AcInstIntialize::ReadEntries(const char *dirname, const char *titleId)
{
	SceUID dir = sceIoDopen(dirname);

	if (dir < 0)
		return dir;

	GameCardAcEntry entry;
	int ret;

	do {
		SceIoDirent dirent;

		sceClibMemset(&dirent, 0, sizeof(dirent));
		ret = sceIoDread(dir, &dirent);
		if (ret <= 0)
			break;
		if (SCE_STM_ISDIR(dirent.d_stat.st_mode)) {
			sceClibMemset(&entry, 0, sizeof(entry));
			entry.titleId = string(titleId);
			entry.label = string(dirent.d_name);
			if (entry.label.length() == LABEL_LENGTH)
				m_info->entries.push_back(entry);
		}
	} while (ret > 0);

	int closeRet = sceIoDclose(dir);

	if (ret < 0)
		return ret;
	if (closeRet < 0)
		return closeRet;
	return 0;
}

int Job_AcInstIntialize::LoadAppIcon(const char *titleId)
{
	ScePfsRndDriveId mountPoint;

	sceClibMemset(&mountPoint, 0, sizeof(mountPoint));

	LsdbAppInfoPtr info(new LsdbAppInfo());

	if (info.get() == NULL)
		return GAMECARD_INSTALLER_ERROR_NO_MEMORY;

	AppInfoQClient client;

	SceLsdb_A6D8772C(&client);

	int ret = SceLsdb_E90B81CD(&client);

	if (ret < 0) {
		SceLsdb_E2101B03(&client);
		return ret;
	}
	{
		ret = SceLsdb_D239031A(&client, &string(titleId), &info);
		if (ret < 0) {
			SceLsdb_E2101B03(&client);
			return ret;
		}
		SceLsdb_E2101B03(&client);
	}

	string path;
	int type = SceLsdb_298134FE(&info);

	if (type == 3) {
		if (sceAppMgrAppDataMountById(MOUNT_ID_APP_DATA, titleId, &mountPoint) >= 0)
			path = string(mountPoint.drive_id) + string("icon0.png");
	} else if (type == 1 || type == 2) {
		path = string("ur0:appmeta/") + string(titleId) + string("/") + string("icon0.png");
	}

	if (path.length() == 0) {
		m_info->icon = m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON));
	} else if (gameCardInstallerLoadIcon(m_plugin, path.c_str(), &m_info->icon) < 0) {
		m_info->icon = m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON));
	}

	if (mountPoint.drive_id[0] != '\0') {
		ret = sceAppMgrUmount(mountPoint.drive_id);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int Job_AcInstIntialize::Run()
{
	if (m_info == NULL)
		return GAMECARD_INSTALLER_ERROR_NO_MEMORY;
	if (m_plugin == NULL)
		return GAMECARD_INSTALLER_ERROR_NO_MEMORY;

	SceInt32 language = m_info->language;
	int ret;

	{
		string path("gro0:gc/param.sfo");
		GameCardSfoFile sfo;

		sce_paf_memset(&sfo, 0, sizeof(sfo));
		ret = gameCardSfoOpen(path.c_str(), &sfo, true);
		if (ret < 0)
			return ret;

		ret = ReadSfo(&sfo, language);

		int closeRet = gameCardSfoClose(&sfo);

		if (ret == 0 && closeRet < 0)
			ret = closeRet;
		if (ret < 0)
			return ret;
	}

	SceUInt8 installed = false;

	FindApps(m_info->titleId.c_str(), &installed);
	m_hasApp = !m_info->titleIds.empty();
	if (m_hasApp)
		m_info->guide = m_guideFinish;
	else
		m_info->guide = m_guideNoApp;
	consoleInfoAddInt(CONSOLE_INFO_GAMECARD_AC_CHECKS, 1, CONSOLE_INFO_WRITE_ONCE);

	{
		string dir = string("gro0:acinst/") + m_info->titleId;

		ret = ReadEntries(dir.c_str(), m_info->titleId.c_str());
		if (ret < 0)
			return ret;
		if (m_info->entries.size() == 0)
			return GAMECARD_INSTALLER_ERROR_NO_CONTENT;
	}

	SceUInt32 count = m_info->titleIds.size();

	if ((count <= 1 || installed) && count != 0) {
		string titleId;

		if (installed)
			titleId = m_info->titleId;
		else
			titleId = m_info->titleIds[0];
		ret = LoadAppIcon(titleId.c_str());
		if (ret < 0)
			return ret;
	}

	if (m_info->title.length() == 0 && m_info->entries.size() != 0) {
		/* no name on the card: the first content's own */
		string path = string("gro0:acinst/") + string(m_info->entries[0].titleId.c_str()) +
			      string("/") + string(m_info->entries[0].label.c_str()) + string("/") +
			      string("sce_sys/param.sfo");
		GameCardSfoFile sfo;

		sce_paf_memset(&sfo, 0, sizeof(sfo));
		ret = gameCardSfoOpen(path.c_str(), &sfo, true);
		if (ret < 0)
			return ret;

		const void *value = NULL;
		SceSize len;
		SceSize maxLen;

		ret = gameCardSfoGetParam(&sfo, gameCardSfoTitleKey(language), &value, &len, &maxLen);
		if (ret >= 0 ||
		    (ret = gameCardSfoGetParam(&sfo, gameCardSfoTitleKey(-1), &value, &len, &maxLen)) >= 0)
			m_info->title = string(static_cast<const char *>(value));

		int closeRet = gameCardSfoClose(&sfo);

		if (ret == 0 && closeRet < 0)
			ret = closeRet;
		if (ret < 0)
			return ret;
	}

	return 0;
}

void Job_AcInstIntialize::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_hasApp, m_arg);
}
