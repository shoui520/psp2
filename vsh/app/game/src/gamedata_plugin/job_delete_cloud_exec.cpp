/*
 * SceGameDataPlugin: PlusDeleteJob ('Job_DeleteCloudExec')
 * (0x8105e06c..0x8105e224).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>

#include <vsh/app/online_storage/src/np_ubs.h>
#include <livespace_db/lsdb_keys.h>
#include "gamedata_jobs.h"

extern int plusCancelActiveTransfer(void);
extern int plusInitializeServices(SceUInt16 initFlags, int reserved, SceUInt8 loadLanguage);
extern int plusTerminateServices(SceUInt16 termFlags);
extern int plusFindServerListEntry(const char *titleId, SceNpUbsSaveDataEntry *outEntry,
				   bool *outCorrupted);
extern int plusDeleteSaveDataEntry(const char *entryName, bool *outCorrupted);

PlusDeleteJob::PlusDeleteJob(paf::vector<paf::string> *ids, DoneCallback cb, void *userData)
	: paf::job::JobItem("Job_DeleteCloudExec", NULL),
	  m_ids(ids), m_userData(userData), m_callback(cb)
{
}

void PlusDeleteJob::Cancel()
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

int32_t PlusDeleteJob::Run()
{
	int32_t ret = plusInitializeServices(398, 0, 0);
	if (ret >= 0) {
		int32_t count = 0;
		paf::vector<paf::string>::iterator it = m_ids->begin();
		while (true) {
			if (IsCanceled()) {
				ret = (int32_t)0x80104806;
				break;
			}
			if (it == m_ids->end())
				break;
			SceNpUbsSaveDataEntry entry;
			sce_paf_memset(&entry, 0, sizeof(entry));
			if (plusFindServerListEntry(it->c_str(), &entry, NULL) >= 0)
				ret = plusDeleteSaveDataEntry(entry.info.name, NULL);
			if (ret < 0)
				break;
			++it;
			if (++count >= 1000)
				break;
		}
	}
	plusTerminateServices(398);
	return ret;
}

void PlusDeleteJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_userData);
}
