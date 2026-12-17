#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

int32_t gamedataDeleteIfExists(const char *path);

/* Wave 15-16 patch promote helpers */
int32_t gamedataResetPromoteDuration(void);
int32_t gamedataPromotePatchPkg(const char *rootDir, const char *titleId, int32_t index,
				bool ignoreCancel, bool sync);

static const char *s_delayPatchCleanupPaths[1] = {
	"ux0:pspemu/temp/patch",
};

HostFinalizeJob::HostFinalizeJob(DoneCallback cb,
				 paf::vector<HostTransferResultItem> *resultList,
				 paf::vector<PatchCheckEntry> *finalizeList,
				 void *userData)
	: paf::job::JobItem("Job_DelayPromotePatch", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_patchEntries(*finalizeList),
	  m_results(*resultList),
	  m_requiredSize(0)
{
}

HostFinalizeJob::~HostFinalizeJob()
{
}

int32_t HostFinalizeJob::Run()
{
	gamedataResetPromoteDuration();

	for (uint32_t i = 0; i < m_patchEntries.size(); ++i) {
		if (m_patchEntries[i].status != 0) {
			HostTransferResultItem errItem;
			errItem.itemType = m_patchEntries[i].itemId;
			errItem.contentId = m_patchEntries[i].titleId;
			errItem.errorCode = m_patchEntries[i].status;
			errItem.flags = 3;
			m_results.push_back(errItem);
		} else {
			int32_t ret = gamedataPromotePatchPkg(
				"ux0:pspemu/temp/patch", m_patchEntries[i].titleId,
				m_patchEntries[i].packageIndex, 1, 0);
			if (ret < 0) {
				HostTransferResultItem errItem;
				errItem.itemType = m_patchEntries[i].itemId;
				errItem.contentId = m_patchEntries[i].titleId;
				errItem.errorCode = ret;
				errItem.flags = 3;
				m_results.push_back(errItem);
			}
		}
	}

	for (uint32_t i = 0; i < 1; ++i) {
		int32_t ret = gamedataDeleteIfExists(s_delayPatchCleanupPaths[i]);
		if (ret < 0)
			return ret;
	}

	return !m_results.empty() ? 2 : 0;
}

void HostFinalizeJob::Finish(int result)
{
	if (m_callback != NULL) {
		paf::vector<HostTransferResultItem> resultsCopy(m_results);
		m_callback(result, 0, m_requiredSize, &resultsCopy, m_userData);
	}
}
