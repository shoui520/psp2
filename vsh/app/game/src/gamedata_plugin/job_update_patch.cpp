#include <stdint.h>
#include <scetypes.h>
#include <rtc/rtc.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

extern "C" int32_t consoleInfoAddInt(int32_t key, int32_t delta, int32_t flags);

int32_t gamedataHttpDownloaderInit(void);
int32_t gamedataHttpStartPkgDownload(const char *tempDir, const char *titleId,
				     const char *packageUrl, int32_t packageIndex,
				     uint64_t packageSize, paf::string *outPath);
int32_t gamedataHttpDownloaderTerm(void);
int32_t gamedataHttpGetDownloadProgress(float *outPercent, uint64_t *outTransferred,
					 uint64_t *outTotal);
int32_t gamedataHttpResetDownloadProgress(void);

extern uint64_t g_delayPatchStartTick;

UpdatePatchJob::UpdatePatchJob(DoneCallback cb,
			       const paf::vector<PatchCheckEntry> *patchEntries,
			       uint64_t totalSize, void *userData)
	: paf::job::JobItem("Job_UpdatePatch", NULL),
	  m_callback(cb),
	  m_patchEntries(*patchEntries),
	  m_errorItems(),
	  m_requiredSize(0),
	  m_userData(userData),
	  m_isRunning(false),
	  m_totalSize(totalSize),
	  m_completedBytes(0),
	  m_progressLocked(false),
	  m_cachedPercent(0.0f),
	  m_cachedTransferred(0),
	  m_cachedItemSize(0),
	  m_cachedCompleted(0)
{
}

UpdatePatchJob::~UpdatePatchJob()
{
}

void UpdatePatchJob::GetProgress(int32_t unused1, int32_t unused2, float *outPercent,
				 uint64_t *outTransferred, uint64_t *outTotal)
{
	(void)unused1;
	(void)unused2;

	if (outTotal != NULL)
		*outTotal = m_totalSize;

	if (m_progressLocked) {
		if (outPercent != NULL)
			*outPercent = m_cachedPercent;
		if (outTransferred != NULL)
			*outTransferred = m_cachedCompleted + m_cachedTransferred;
	} else {
		float percent = 0.0f;
		uint64_t transferred = 0;
		uint64_t itemSize = 0;
		if (gamedataHttpGetDownloadProgress(&percent, &transferred, &itemSize) == 0) {
			uint64_t completed = m_completedBytes;
			if (outPercent != NULL)
				*outPercent = percent;
			if (outTransferred != NULL) {
				*outTransferred = completed + transferred;
				completed = m_completedBytes;
			}
			m_cachedPercent = percent;
			m_cachedTransferred = transferred;
			m_cachedItemSize = itemSize;
			m_cachedCompleted = completed;
		}
	}
}

int32_t UpdatePatchJob::Run()
{
	int32_t res = gamedataHttpDownloaderInit();
	if (res < 0)
		return res;

	paf::string outPath;
	m_isRunning = true;
	paf::string prevTitleId;
	paf::rtc::GetCurrentTick(reinterpret_cast<paf::rtc::Tick *>(&g_delayPatchStartTick));

	int32_t uniqueTitleCount = 0;
	for (paf::vector<PatchCheckEntry>::iterator it = m_patchEntries.begin();
	     it != m_patchEntries.end(); ++it) {
		if (IsCanceled()) {
			res = 1;
			break;
		}

		if (it->status == 0) {
			if (prevTitleId != paf::string(it->titleId)) {
				++uniqueTitleCount;
				prevTitleId = paf::string(it->titleId);
			}

			outPath.clear();
			res = gamedataHttpStartPkgDownload("ux0:temp/patch", it->titleId,
							   it->packageInfo.packageUrl,
							   it->packageIndex,
							   it->packageInfo.packageSize,
							   &outPath);
			if (res < 0)
				break;

			gamedataPatchNotifyFile(outPath.c_str());
			m_progressLocked = true;
			gamedataHttpResetDownloadProgress();
			m_completedBytes += it->packageInfo.packageSize;
			m_progressLocked = false;
		}
	}

	m_isRunning = false;
	if (uniqueTitleCount != 0)
		consoleInfoAddInt(213, uniqueTitleCount, 0);

	int32_t termRes = gamedataHttpDownloaderTerm();
	if (res < 0)
		return res;
	if (termRes < 0)
		return termRes;
	return res;
}

void UpdatePatchJob::Finish(int result)
{
	if (IsCanceled())
		result = 1;

	if (m_callback != NULL)
		m_callback(result, m_requiredSize, m_patchEntries, m_errorItems, m_userData);
}
