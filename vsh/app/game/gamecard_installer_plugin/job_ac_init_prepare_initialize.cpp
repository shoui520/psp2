/*
 * SceGameCardInstallerPlugin: Job_AcInitPrepareInitialize, which reads the system language and
 * the name the game card gives its additional contents (0x8100C3F0..0x8100C6A8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <regmgr/regmgr.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <job/job.h>
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_jobs.h"
#include "gamecard_installer_sfo.h"

using namespace paf;

Job_AcInitPrepareInitialize::Job_AcInitPrepareInitialize(Plugin *plugin, Callback callback,
							 GameCardAcInfo *info, void *arg)
	: job::JobItem("Job_AcInitPrepareInitialize", NULL), m_arg(arg), m_plugin(plugin),
	  m_callback(callback), m_info(info)
{
}

Job_AcInitPrepareInitialize::~Job_AcInitPrepareInitialize()
{
}

int Job_AcInitPrepareInitialize::ReadTitle(GameCardSfoFile *sfo, SceInt32 language)
{
	const void *value = NULL;
	SceSize len = 0;
	SceSize maxLen = 0;
	int ret = gameCardSfoGetParam(sfo, gameCardSfoAcTitleKey(language), &value, &len, &maxLen);

	if (ret < 0 && language != -1)
		ret = gameCardSfoGetParam(sfo, gameCardSfoAcTitleKey(-1), &value, &len, &maxLen);
	if (ret >= 0) {
		m_info->title = string(static_cast<const char *>(value));
		ret = 0;
	}
	return ret;
}

int Job_AcInitPrepareInitialize::Run()
{
	if (m_info == NULL)
		return GAMECARD_INSTALLER_ERROR_NO_MEMORY;
	if (m_plugin == NULL)
		return GAMECARD_INSTALLER_ERROR_NO_MEMORY;

	int language = -1;
	int ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &language);

	if (ret < 0)
		return ret;
	m_info->language = language;

	string path("gro0:gc/param.sfo");
	GameCardSfoFile sfo;

	sce_paf_memset(&sfo, 0, sizeof(sfo));
	ret = gameCardSfoOpen(path.c_str(), &sfo, true);
	if (ret < 0)
		return ret;

	ret = ReadTitle(&sfo, language);

	int closeRet = gameCardSfoClose(&sfo);

	if (ret == 0 && closeRet < 0)
		ret = closeRet;
	return ret;
}

void Job_AcInitPrepareInitialize::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_arg);
}
