#include <plus_auto_upload.h>
#include <plus_savedata_exec.h>

#include "gamedata_jobs.h"

#include <std/string.h>
#include <livespace_db/lsdb_keys.h>

extern "C" int32_t consoleInfoAddInt(int32_t key, int32_t val, int32_t arg);

static paf::vector<paf::string> s_autoUploadSkippedIds;

PlusAutoUploadPrepareJob::PlusAutoUploadPrepareJob(
	paf::vector<paf::string> *plusEntries,
	paf::vector<paf::string> *selectedIds,
	paf::map<paf::string, AppDataMapEntry> *itemMap,
	DoneCallback cb, void *userData)
	: paf::job::JobItem("Job_AutoUploadSetting", NULL),
	  m_callback(cb),
	  m_plusEntries(plusEntries),
	  m_selectedIds(selectedIds),
	  m_itemMap(itemMap),
	  m_userData(userData)
{
	s_autoUploadSkippedIds.clear();
}

PlusAutoUploadPrepareJob::~PlusAutoUploadPrepareJob()
{
}

int32_t PlusAutoUploadPrepareJob::Run()
{
	if (m_plusEntries == NULL || m_selectedIds == NULL || m_itemMap == NULL)
		return (int32_t)0x80104800;

	int32_t ret = 0;

	for (paf::vector<paf::string>::iterator it = m_plusEntries->begin();
	     it != m_plusEntries->end(); ++it) {
		if (IsCanceled())
			return (int32_t)0x80104806;

		bool found = false;
		for (paf::vector<paf::string>::iterator selIt = m_selectedIds->begin();
		     selIt != m_selectedIds->end(); ++selIt) {
			if (*selIt == *it) {
				found = true;
				break;
			}
		}

		if (!found) {
			SceUInt8 corrupted = 0;
			ret = plusSetAutoUploadAppSetting(it->c_str(), 0, &corrupted);
			if (ret < 0) {
				if (corrupted != 0)
					plusResetAutoUploadAppList(NULL);
				return ret;
			}
			plusRemoveAutoUploadSavedataByDirName(it->c_str(), &corrupted);
		}
	}

	plusInitSystemLanguage();

	for (paf::vector<paf::string>::iterator it = m_selectedIds->begin();
	     it != m_selectedIds->end(); ++it) {
		if (IsCanceled())
			return (int32_t)0x80104806;

		bool found = false;
		for (paf::vector<paf::string>::iterator oldIt = m_plusEntries->begin();
		     oldIt != m_plusEntries->end(); ++oldIt) {
			if (*it == *oldIt) {
				found = true;
				break;
			}
		}
		if (found)
			continue;

		int mcState = 2;
		checkServerMcMatchByTitle(it->c_str(), &mcState, NULL);
		if (mcState == 1) {
			consoleInfoAddInt(246, 1, 0);
			s_autoUploadSkippedIds.push_back(*it);
			continue;
		}

		SceUInt8 corrupted = 0;
		ret = plusSetAutoUploadAppSetting(it->c_str(), 1, &corrupted);
		if (ret < 0) {
			if (corrupted != 0)
				plusResetAutoUploadAppList(NULL);
			return ret;
		}

		paf::map<paf::string, AppDataMapEntry>::iterator mapIt =
			m_itemMap->find(paf::string(it->c_str()));
		if (mapIt == m_itemMap->end())
			return (int32_t)0x80104814;

		paf::string shortTitle = plusGetAppShortTitleFromLsdb(it->c_str());
		ret = plusAddAutoUploadSavedataEntry(mapIt->second.saveDir.c_str(), it->c_str(),
						     shortTitle.c_str(),
						     mapIt->second.locationType);
		if (ret < 0)
			return ret;
	}

	return ret;
}

void PlusAutoUploadPrepareJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, &s_autoUploadSkippedIds, m_userData);
}
