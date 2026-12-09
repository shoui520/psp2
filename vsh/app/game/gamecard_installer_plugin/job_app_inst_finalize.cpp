/*
 * SceGameCardInstallerPlugin: Job_AppInstFinalize, which cleans up after the application install
 * pages close (0x8100CA6C..0x8100CD08).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <job/job.h>
#include <console_info/console_info.h>
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_jobs.h"

using namespace paf;

/* the application's lsdb parameter whose bit tells its patch is wanted */
#define LSDB_KEY_PATCH_STATE	0x5142196Bu
#define LSDB_PATCH_WANTED	0x800LL
/* the console's count of installs from a game card */
#define CONSOLE_INFO_GAMECARD_INSTALLS	243

Job_AppInstFinalize::Job_AppInstFinalize(const char *titleId, bool patch, bool installed,
					 bool showResult, Callback callback, void *arg)
	: job::JobItem("Job_AppInstFinalize", NULL), m_arg(arg), m_callback(callback),
	  m_titleId(titleId), m_patch(patch), m_installed(installed), m_showResult(showResult)
{
}

Job_AppInstFinalize::~Job_AppInstFinalize()
{
}

int Job_AppInstFinalize::Run()
{
	gameCardInstallerRemoveDir("ux0:temp/game");
	gameCardInstallerRemoveDir("ux0:temp/license");

	if (m_titleId.length() != 0 && m_installed) {
		AppInfoSClient client;

		SceLsdb_D322A870(&client);

		{
			LsdbValue value;

			value.SetInteger(m_patch ? LSDB_PATCH_WANTED : 0LL);
			SceLsdb_7D7F6809(&client, &m_titleId, LSDB_KEY_PATCH_STATE, &value,
					 LSDB_PATCH_WANTED);
		}
		SceLsdb_56D8DCF0(&client);
	}

	if (m_showResult)
		consoleInfoAddInt(CONSOLE_INFO_GAMECARD_INSTALLS, 1, CONSOLE_INFO_WRITE_ONCE);
	return 0;
}

void Job_AppInstFinalize::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_arg);
}
