/*
 * system_update_plugin_downloadjob.cpp: game card check job & debug list job
 * Covers 0x810c7374..0x810c782e (CEX).
 */
#include "system_update_plugin_downloadjob.h"
#include "system_update_plugin_search_updatelist.h"
#include "system_update_plugin_controller.h"
#include "system_update_plugin_corectrl.h"
#include <std/string.h>

SystemUpdateGameCardCheckJob::SystemUpdateGameCardCheckJob(
	SystemUpdateListener *listener,
	const char *pupPath,
	paf::string *outVersion,
	paf::string *outPath)
	: SystemUpdateLocalCheckJob(listener, pupPath, outVersion, outPath)
{
}

SystemUpdateGameCardCheckJob::~SystemUpdateGameCardCheckJob()
{
}

int SystemUpdateGameCardCheckJob::Run()
{
	SystemUpdateResult res = systemUpdateReadLocalPupVersion(m_pupPath, m_outVersion);
	if (res.error == 0) {
		SystemUpdateCtrl ctrl(0, SystemUpdateController::GetPupInfoPath(),
				      SystemUpdateController::GetPupPath());
		SystemUpdateStatus status;
		res = ctrl.Bgdl_81132734(&status);
		if (res.error != 0) {
			*m_outPath = m_pupPath;
		} else if (status.state == 2) {
			paf::string downloadedVer;
			SystemUpdateResult dlRes = systemUpdateReadLocalPupVersion(
				SystemUpdateController::GetPupPath(), &downloadedVer);
			if (dlRes.error != 0) {
				*m_outPath = m_pupPath;
			} else {
				paf::string newerPath("tmp");
				SystemUpdateResult cmpRes = SystemUpdateCoreCtrl::Instance()->SelectNewerPup(
					m_pupPath, SystemUpdateController::GetPupPath(), &newerPath);
				if (cmpRes.error != 0) {
					*m_outPath = m_pupPath;
				} else {
					*m_outPath = newerPath;
					if (newerPath != m_pupPath)
						*m_outVersion = downloadedVer;
				}
			}
		} else {
			*m_outPath = m_pupPath;
		}
	}
	SetResult(res);
	return 0;
}

SystemUpdateDebugListDownloadJob::SystemUpdateDebugListDownloadJob(
	SystemUpdateListener *listener,
	SystemUpdateList *list,
	paf::vector<paf::string> *outUrls,
	int type)
	: SystemUpdateDownloadJob(listener, list, type),
	  m_outUrls(outUrls)
{
}

SystemUpdateDebugListDownloadJob::~SystemUpdateDebugListDownloadJob()
{
}

SystemUpdateResult SystemUpdateDebugListDownloadJob::CollectUrls(
	SystemUpdateList *list,
	paf::vector<paf::string> *outUrls)
{
	SystemUpdateResult res;
	res.error = 0;
	res.detail = 0;

	if (list == NULL || outUrls == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}

	outUrls->clear();
	if (list->list.size() != 0) {
		for (size_t i = 0; i < list->list.size(); i++) {
			if (list->list[i].images.size() != 0)
				outUrls->push_back(list->list[i].images[0].url);
		}
	} else {
		res.error = (int)SYSTEM_UPDATE_ERROR;
	}
	return res;
}

void SystemUpdateDebugListDownloadJob::Finish(int result)
{
	SystemUpdateResult res = GetResult();
	if (res.error == 0) {
		if (m_list->list.size() != 0)
			CollectUrls(m_list, m_outUrls);
	}
	OnFinished(result);
}

SystemUpdateResult SystemUpdateDebugListDownloadJob::SelectEntry(SystemUpdateData *entry)
{
	paf::string url;
	SceInt64 size = 0;
	return Bgdl_8112FFEA(entry, &url, &size);
}
