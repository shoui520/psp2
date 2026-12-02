/*
 * patch_chk_cache_enqueue.cpp: game update patch-check cache write job enqueuer.
 * 3.650.011-CEX: 0x813C9916 - 0x813C9A4F
 */
#include <stddef.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <ipmi/session.h>

#include "../livespace_db/lsdb_keys.h"
#include "../shell_svc/src/shell_svc_patchcheck_jobs.h"

struct GameUpdateCacheEntry {
	SceUInt64 networkTick;
	SceInt32 status;
	SceUInt32 flags;
};

static const int kPatchCheckNoMemory = -2146430974; /* 0x80101002 */

/* 0x813C9916 */
int shellGameUpdateEnqueueCacheWrite(const char *titleId, const GameUpdateCacheEntry *entry,
				     int updateMask)
{
	PatchCheckCacheData cacheData;
	cacheData.updDate = entry->networkTick;
	cacheData.resStatus = entry->status;
	cacheData.signOff = (int)entry->flags;

	paf::job::JobItem *jobItem = new PatchCheckSetJob(NULL, titleId, &cacheData, updateMask);

	paf::common::SharedPtr<paf::job::JobItem> jobHandle(jobItem);
	if (jobHandle.get() == NULL)
		return kPatchCheckNoMemory;

	paf::job::JobQueue::default_queue->Enqueue(jobHandle);
	return 0;
}
