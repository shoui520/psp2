#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <job/job.h>
#include <livespace_db/lsdb_keys.h>
#include "gamedata_jobs.h"

PlusFinalizeJob::PlusFinalizeJob(paf::vector<void *> *uploadList,
				 paf::vector<PlusDownloadEntry *> *downloadList)
	: paf::job::JobItem("Job_PlusFinalize", NULL),
	  m_uploadList(uploadList),
	  m_downloadList(downloadList)
{
}

PlusFinalizeJob::~PlusFinalizeJob()
{
}

void PlusFinalizeJob::ClearLists()
{
	for (paf::vector<void *>::iterator it = m_uploadList->begin();
	     it != m_uploadList->end(); ++it) {
		operator delete(*it);
	}
	m_uploadList->clear();

	for (paf::vector<PlusDownloadEntry *>::iterator it = m_downloadList->begin();
	     it != m_downloadList->end(); ++it) {
		operator delete(*it);
	}
	m_downloadList->clear();
}

int32_t PlusFinalizeJob::Run()
{
	ClearLists();
	return 0;
}

void PlusFinalizeJob::Finish(int result)
{
	(void)result;
	ClearLists();
}
