#include <plus_savedata_exec.h>

#include "gamedata_jobs.h"

#include <std/string.h>
#include <livespace_db/lsdb_keys.h>

CalcSizeJob::CalcSizeJob(Callback cb, int32_t category,
			 paf::map<paf::string, AppDataMapEntry> *itemMap,
			 paf::vector<paf::string> *selectedIds, void *userData)
	: paf::job::JobItem("Job_CalcSize", NULL),
	  m_selectedIds(selectedIds),
	  m_itemMap(itemMap),
	  m_category(category),
	  m_totalSize(0),
	  m_userData(userData),
	  m_callback(cb)
{
}

CalcSizeJob::~CalcSizeJob()
{
}

void CalcSizeJob::Cancel()
{
	paf::job::JobItem::Cancel();
}

int32_t CalcSizeJob::Run()
{
	if (m_itemMap == NULL || m_selectedIds == NULL)
		return (int32_t)0x80104800;

	for (paf::vector<paf::string>::iterator it = m_selectedIds->begin();
	     it != m_selectedIds->end(); ++it) {
		if (IsCanceled())
			return (int32_t)0x80104806;

		if (m_category == 11 || m_category == 12) {
			paf::map<paf::string, AppDataMapEntry>::iterator mapIt =
				m_itemMap->find(paf::string(it->c_str()));
			if (mapIt != m_itemMap->end())
				m_totalSize += mapIt->second.saveSize;
		} else {
			SceNpUbsSaveDataEntry entry;
			sce_paf_memset(&entry, 0, sizeof(entry));
			if (plusFindServerListEntry(it->c_str(), &entry, NULL) == 0)
				m_totalSize += entry.info.size;
		}
	}

	return 0;
}

void CalcSizeJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_totalSize, m_userData);
}
