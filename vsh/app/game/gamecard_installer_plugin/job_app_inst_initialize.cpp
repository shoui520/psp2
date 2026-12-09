/*
 * SceGameCardInstallerPlugin: Job_AppInstInitialize, which finds the applications a game card
 * holds to install (0x8100CD08..0x8100D7D8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_jobs.h"
#include "gamecard_installer_sfo.h"

using namespace paf;

extern "C" {
int SceLsdb_9B5ABE3E(AppInfoQClient *client, const paf::string *titleId);
}

/* the application's lsdb parameter whose bit tells its patch is wanted */
#define LSDB_KEY_PATCH_STATE	0x5142196Bu
#define LSDB_PATCH_WANTED	0x800
/* no such parameter in a param.sfo */
#define SFO_ERROR_NOT_FOUND	0x80105A05

#define GAMECARD_APP_MAX	4

/* the card's param.sfo names each application to install and its size in clusters */
struct GameCardAppKeys {
	const char *titleId;
	const char *size;
};

static const GameCardAppKeys s_appKeys[GAMECARD_APP_MAX] = {
	{"APPINST_TITLE_ID_0", "APPINST_SIZE_0"},
	{"APPINST_TITLE_ID_1", "APPINST_SIZE_1"},
	{"APPINST_TITLE_ID_2", "APPINST_SIZE_2"},
	{"APPINST_TITLE_ID_3", "APPINST_SIZE_3"},
};

Job_AppInstInitialize::Job_AppInstInitialize(bool *hasPatch, bool *noSpaceCheck,
					     vector<GameCardAppEntry> *apps, Callback callback,
					     void *arg)
	: job::JobItem("Job_AppInstInitialize", NULL), m_arg(arg), m_callback(callback),
	  m_titleId(static_cast<const char *>(NULL)), m_resumed(false), m_hasPatch(hasPatch), m_noSpaceCheck(noSpaceCheck),
	  m_apps(apps)
{
}

Job_AppInstInitialize::~Job_AppInstInitialize()
{
}

int Job_AppInstInitialize::ReadApps(GameCardSfoFile *sfo)
{
	const void *value = NULL;
	SceSize len = 0;
	SceSize maxLen = 0;
	int ret = gameCardSfoGetParam(sfo, "APP_TITLE_ID_0", &value, &len, &maxLen);

	if (ret != (int)SFO_ERROR_NOT_FOUND) {
		if (ret < 0)
			return ret;
		m_titleId = string(static_cast<const char *>(value));
	}

	AppInfoQClient client;

	SceLsdb_A6D8772C(&client);
	ret = SceLsdb_E90B81CD(&client);
	if (ret < 0) {
		SceLsdb_E2101B03(&client);
		return ret;
	}

	{
		vector<GameCardAppEntry> apps;
		bool resumed = true;
		GameCardAppEntry entry;
		string path;

		for (SceInt32 i = 0; i < GAMECARD_APP_MAX; i++) {
			if (gameCardSfoGetParam(sfo, s_appKeys[i].titleId, &value, &len, &maxLen) < 0)
				continue;

			entry.titleId = string(static_cast<const char *>(value));
			path = string("gro0:appinst") + "/" + entry.titleId + "/" +
			       string("sce_sys/param.sfo");

			SceIoStat stat;

			if (sceIoGetstat(path.c_str(), &stat) >= 0 &&
			    gameCardSfoGetParam(sfo, s_appKeys[i].size, &value, &len, &maxLen) >= 0) {
				entry.size = *static_cast<const SceInt32 *>(value);
				if (resumed && SceLsdb_9B5ABE3E(&client, &entry.titleId) == 0)
					resumed = false;
				apps.push_back(entry);
			}
		}

		if (apps.size() != 0) {
			if (m_apps != NULL)
				*m_apps = apps;
			m_resumed = resumed;
		}
	}
	SceLsdb_E2101B03(&client);
	return 0;
}

int Job_AppInstInitialize::Run()
{
	{
		string sfoPath("gro0:gc/param.sfo");
		GameCardSfoFile sfo;

		sce_paf_memset(&sfo, 0, sizeof(sfo));

		int ret = gameCardSfoOpen(sfoPath.c_str(), &sfo, true);

		if (ret < 0)
			return ret;

		ret = ReadApps(&sfo);

		int closeRet = gameCardSfoClose(&sfo);

		if (ret == 0 && closeRet < 0)
			ret = closeRet;
		if (ret < 0)
			return ret;
	}

	if (m_titleId.length() != 0) {
		/* the card's own application is there: a patch for the one installed */
		string path = string("gro0:app") + "/" + m_titleId + "/" + string("sce_sys/param.sfo");
		SceIoStat stat;

		if (sceIoGetstat(path.c_str(), &stat) == 0) {
			if (m_hasPatch != NULL)
				*m_hasPatch = true;
		}
	}

	AppInfoSClient client;

	SceLsdb_D322A870(&client);
	{
		LsdbValue value;

		if (SceLsdb_DB73BD7E(&client, &m_titleId, LSDB_KEY_PATCH_STATE, &value) == 0) {
			if (m_noSpaceCheck != NULL)
				*m_noSpaceCheck = ((value.type == LSDB_VALUE_INTEGER ? value.integer : 0) &
						   LSDB_PATCH_WANTED) != 0;
		}
	}
	SceLsdb_56D8DCF0(&client);
	return 0;
}

void Job_AppInstInitialize::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_titleId.c_str(), m_resumed, m_arg);
}
