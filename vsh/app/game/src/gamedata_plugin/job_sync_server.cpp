#include <stdint.h>
#include <scetypes.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

int plusInitializeServices(uint16_t initFlags, int reserved, uint8_t loadLanguage);
int plusTerminateServices(uint16_t termFlags);
int plusCancelActiveTransfer(void);
int plusRefreshServerListCache(bool *outCorrupted);

static const int32_t kErrCanceled = (int32_t)0x80104806;

HostExportInitJob::HostExportInitJob(Callback cb, bool isInitial, void *userData)
	: paf::job::JobItem("Job_SyncServer", NULL),
	  m_userData(userData),
	  m_callback(cb),
	  m_isInitial(isInitial)
{
}

HostExportInitJob::~HostExportInitJob()
{
}

void HostExportInitJob::Cancel()
{
	paf::job::JobItem::Cancel();
	plusCancelActiveTransfer();
}

int32_t HostExportInitJob::Run()
{
	if (IsCanceled())
		return kErrCanceled;

	int32_t ret = plusInitializeServices(398, 0, 0);
	if (ret >= 0) {
		if (IsCanceled()) {
			ret = kErrCanceled;
		} else {
			ret = plusRefreshServerListCache(NULL);
			if (IsCanceled())
				ret = kErrCanceled;
		}
	}
	plusTerminateServices(398);
	return ret;
}

void HostExportInitJob::Finish(int result)
{
	if (result != kErrCanceled && IsCanceled())
		result = kErrCanceled;

	if (m_callback != NULL)
		m_callback(result, m_isInitial, m_userData);
}
