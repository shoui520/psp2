/*
 * SceGameCardInstallerPlugin: Job_AcInstTermProcess, which ends the applications the additional
 * contents are of and waits until they are gone (0x8100C6AA..0x8100CA6C).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <appmgr.h>
#include <appmgr/appmgr.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_jobs.h"

using namespace paf;

/* no such application running */
#define APPMGR_ERROR_APP_NOT_FOUND	0x80802012
#define QUIT_POLL_COUNT		20
#define QUIT_POLL_INTERVAL	500000

Job_AcInstTermProcess::Job_AcInstTermProcess(Callback callback, void *arg)
	: job::JobItem("Job_AcInstTermProcess", NULL), m_arg(arg), m_callback(callback)
{
}

Job_AcInstTermProcess::~Job_AcInstTermProcess()
{
}

void Job_AcInstTermProcess::AddApps(const vector<GameCardAcTermApp> &apps)
{
	for (SceUInt32 i = 0; i < apps.size(); i++)
		m_apps.push_back(apps[i]);
}

/* whether one is still on its way out */
static inline bool isQuitting(vector<GameCardAcTermApp> &apps)
{
	for (vector<GameCardAcTermApp>::iterator it = apps.begin(); it != apps.end(); ++it) {
		if (it->state == GAMECARD_AC_TERM_QUITTING)
			return true;
	}
	return false;
}

int Job_AcInstTermProcess::Run()
{
	vector<GameCardAcTermApp>::iterator it = m_apps.begin();
	vector<GameCardAcTermApp>::iterator end = m_apps.end();

	for (; it != end; ++it) {
		SceAppMgrAppStatus status;

		sce_paf_memset(&status, 0, sizeof(status));
		if (sceAppMgrGetStatusByName(it->titleId.c_str(), &status) >= 0) {
			int ret = sceAppMgrQuitApp(status.appId);

			it->state = ret;
			if (ret == 0)
				it->state = GAMECARD_AC_TERM_QUITTING;
			else if (ret == (int)APPMGR_ERROR_APP_NOT_FOUND)
				it->state = GAMECARD_AC_TERM_NOT_RUNNING;
		}
	}

	end = m_apps.end();
	for (SceInt32 i = 0; i < QUIT_POLL_COUNT; i++) {
		sceKernelDelayThread(QUIT_POLL_INTERVAL);

		if (!isQuitting(m_apps))
			break;

		for (it = m_apps.begin(); it != end; ++it) {
			if (it->state != GAMECARD_AC_TERM_QUITTING)
				continue;

			SceAppMgrAppStatus status;

			sce_paf_memset(&status, 0, sizeof(status));

			int ret = sceAppMgrGetStatusByName(it->titleId.c_str(), &status);

			if (ret == (int)APPMGR_ERROR_APP_NOT_FOUND) {
				it->processId = -1;
				it->state = GAMECARD_AC_TERM_DONE;
			} else if (ret != 0) {
				it->processId = -1;
				it->state = ret;
			} else if (sceAppMgrGetAppIdByAppId(status.appId) == -1) {
				it->state = GAMECARD_AC_TERM_DONE;
				it->processId = -1;
			}
		}
	}

	for (it = m_apps.begin(); it != m_apps.end(); ++it) {
		if (it->state == GAMECARD_AC_TERM_QUITTING)
			it->state = GAMECARD_INSTALLER_ERROR_APP_RUNNING;
	}
	return 0;
}

void Job_AcInstTermProcess::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_arg, m_apps);
}
