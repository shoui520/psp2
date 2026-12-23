/*
 * system_update_plugin_search_updatelist.cpp: debug PUP directory search job
 * Covers 0x810c782e..0x810c7c38 (CEX).
 */
#include "system_update_plugin_search_updatelist.h"
#include <dir/dir.h>
#include <vsh/app/shell/src/idu_update_plugin/idu_update_jobs.h>

SystemUpdateSearchUpdateListJob::SystemUpdateSearchUpdateListJob(
	SystemUpdateListener *listener,
	const paf::vector<paf::string> &searchDirs,
	paf::vector<paf::string> *outFiles)
	: SystemUpdateJob(listener),
	  m_outFiles(outFiles),
	  m_reservedStr(),
	  m_searchDirs()
{
	m_searchDirs = searchDirs;
}

SystemUpdateSearchUpdateListJob::~SystemUpdateSearchUpdateListJob()
{
}

SystemUpdateResult SystemUpdateSearchUpdateListJob::Search(
	const paf::vector<paf::string> &searchDirs,
	paf::vector<paf::string> *outFiles)
{
	SystemUpdateResult res;
	res.error = 0;
	res.detail = 0;

	if (outFiles == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}

	outFiles->clear();
	int lastErr = 0;

	for (size_t i = 0; i < searchDirs.size(); i++) {
		paf::Dir dir;
		lastErr = dir.Open(searchDirs[i].c_str());
		if (lastErr == 0) {
			int count = 0;
			while (count < 20) {
				paf::DirEnt ent;
				lastErr = dir.Read(&ent);
				if (lastErr == 0 && ent.type == paf::DirEnt::Type_File) {
					paf::string fullPath = searchDirs[i];
					fullPath += "/";
					fullPath += ent.name.c_str();
					outFiles->push_back(fullPath);
					count++;
				}
				if (lastErr != 0)
					break;
			}
			if (count >= 20) {
				dir.Close();
				res.error = 0;
				res.detail = 0;
				return res;
			}
		}
		if (outFiles->size() != 0) {
			dir.Close();
			break;
		}
		dir.Close();
	}

	if (outFiles->size() == 0) {
		res.error = SYSTEM_UPDATE_ERROR_NOT_FOUND;
		res.detail = lastErr;
	}
	return res;
}

int SystemUpdateSearchUpdateListJob::Run()
{
	SystemUpdateResult res = Search(m_searchDirs, m_outFiles);
	SetResult(res);
	return 0;
}

void SystemUpdateSearchUpdateListJob::Finish(int result)
{
	paf::common::SlotJobItem::Finish(result);
}

SystemUpdateResult systemUpdateReadLocalPupVersion(const char *pupPath, paf::string *outVersion)
{
	SystemUpdateResult res;

	if (pupPath != NULL) {
		PupChecker checker;
		res = checker.CheckPupFile(pupPath, true);
		if (res.error == 0) {
			PupChecker verChecker;
			res = verChecker.ReadPupVersion(pupPath, outVersion);
		}
	} else {
		res.error = (int)0x801825FFu;
		res.detail = 0;
	}
	return res;
}

SystemUpdateResult SystemUpdateSearchUpdateListJob::ReadPupVersion(
	const char *pupPath, paf::string *outVersion)
{
	return systemUpdateReadLocalPupVersion(pupPath, outVersion);
}
