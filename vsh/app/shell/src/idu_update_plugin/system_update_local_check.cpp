/*
 * system_update_local_check.cpp: SystemUpdateLocalCheckJob for idu_update_plugin.
 */
#include "idu_update_jobs.h"

#include <stddef.h>
#include <std/string>
#include <std/string.h>

using namespace paf;

/* 0x81000C40 */
SystemUpdateLocalCheckJob::SystemUpdateLocalCheckJob(SystemUpdateListener *listener,
						     const char *pupPath,
						     string *outVersion,
						     string *outPath)
	: SystemUpdateJob(listener),
	  m_pupPath(pupPath),
	  m_outVersion(outVersion),
	  m_outPath(outPath)
{
}

/* 0x81000C74 / 0x81000C90 */
SystemUpdateLocalCheckJob::~SystemUpdateLocalCheckJob()
{
}

/* 0x81000CB2 */
int SystemUpdateLocalCheckJob::Run()
{
	SystemUpdateResult res;

	if (m_pupPath != NULL) {
		PupChecker checker;
		res = checker.CheckPupFile(m_pupPath, true);
		if (res.error == 0) {
			PupChecker verChecker;
			res = verChecker.ReadPupVersion(m_pupPath, m_outVersion);
		}
	} else {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = 0;
	}

	size_t len = (m_pupPath != NULL) ? sce_paf_strlen(m_pupPath) : 0;
	m_outPath->assign(m_pupPath, len);
	SetResult(res);
	return 0;
}

/* 0x81000D50 */
void SystemUpdateLocalCheckJob::Finish(int result)
{
	common::SlotJobItem::Finish(result);
}
