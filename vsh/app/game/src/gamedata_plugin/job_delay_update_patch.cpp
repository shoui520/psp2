#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <common/string_util.h>
#include <rtc/rtc.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

extern "C" int32_t consoleInfoAddInt(int32_t key, int32_t delta, int32_t flags);

int32_t gamedataDeleteIfExists(const char *path);
int32_t plusGetDeviceSpace(const char *device, uint64_t *outMaxSize, uint64_t *outFreeSize);
paf::string gamedataGetLocalizedTitle(const char *titleId);

/* Wave 15-16 patch download helpers */
int32_t gamedataHttpDownloaderInit(void);
int32_t gamedataHttpStartPkgDownload(const char *tempDir, const char *titleId,
				     const char *packageUrl, int32_t packageIndex,
				     uint64_t packageSize, paf::string *outPath);
int32_t gamedataHttpDownloaderTerm(void);
int32_t gamedataHttpGetDownloadProgress(float *outPercent, uint64_t *outTransferred,
					 uint64_t *outTotal);
int32_t gamedataHttpResetDownloadProgress(void);

extern uint64_t g_delayPatchStartTick;

static const char *s_delayUpdateCleanupPaths[1] = {
	"ux0:pspemu/temp/patch",
};

HostRestoreJob::HostRestoreJob(DoneCallback cb,
			       paf::vector<HostTransferResultItem> *resultList,
			       paf::vector<PatchCheckEntry> *restoreList,
			       uint64_t totalSize, void *userData)
	: paf::job::JobItem("Job_DelayUpdatePatch", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_patchEntries(*restoreList),
	  m_results(*resultList),
	  m_status(0),
	  m_isRunning(false),
	  m_totalSize(totalSize),
	  m_completedBytes(0),
	  m_currentTitle(L""),
	  m_progressLocked(false),
	  m_cachedPercent(0.0f),
	  m_cachedTransferred(0),
	  m_cachedItemSize(0),
	  m_cachedCompleted(0),
	  m_cachedTitle(L"")
{
}

HostRestoreJob::~HostRestoreJob()
{
}

void HostRestoreJob::GetProgress(int32_t unused1, int32_t unused2, float *outPercent,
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
			if (outTransferred != NULL)
				*outTransferred = completed + transferred;
			m_cachedPercent = percent;
			m_cachedTransferred = transferred;
			m_cachedItemSize = itemSize;
			m_cachedCompleted = m_completedBytes;
		}
	}
}

void HostRestoreJob::GetCurrentTitle(paf::wstring *outTitle)
{
	if (outTitle == NULL)
		return;

	if (m_progressLocked) {
		*outTitle = m_cachedTitle;
	} else {
		*outTitle = m_currentTitle;
		m_cachedTitle = m_currentTitle;
	}
}

int32_t HostRestoreJob::Run()
{
	int32_t initRet = gamedataHttpDownloaderInit();
	if (initRet < 0) {
		HostTransferResultItem errItem;
		errItem.errorCode = initRet;
		errItem.flags = 2;
		m_results.push_back(errItem);
		return 2;
	}

	paf::string outPath;
	uint64_t maxSpace = 0;
	uint64_t freeSpace = 0;
	paf::string prevTitleId;
	int32_t downloadedTitles = 0;

	m_isRunning = true;
	paf::rtc::GetCurrentTick(&g_delayPatchStartTick);

	for (paf::vector<PatchCheckEntry>::iterator it = m_patchEntries.begin();
	     it != m_patchEntries.end();) {
		if (it->status != 0) {
			++it;
			continue;
		}

		bool alreadyFailed = false;
		for (uint32_t i = 0; i < m_results.size(); ++i) {
			if (m_results[i].itemType == it->itemId) {
				if (m_results[i].errorCode == (int32_t)0x80104823)
					m_results[i].requiredSize += it->packageInfo.packageSize;
				it = m_patchEntries.erase(it);
				alreadyFailed = true;
				break;
			}
		}
		if (alreadyFailed)
			continue;

		maxSpace = 0;
		freeSpace = 0;
		int32_t spaceRet = plusGetDeviceSpace("ux0:", &maxSpace, &freeSpace);
		if (spaceRet < 0) {
			HostTransferResultItem errItem;
			errItem.itemType = it->itemId;
			errItem.contentId = it->titleId;
			errItem.errorCode = spaceRet;
			errItem.flags = 3;
			m_results.push_back(errItem);
			it = m_patchEntries.erase(it);
			continue;
		}

		uint64_t needed = it->packageInfo.packageSize + 0x2000000ULL;
		if (freeSpace < needed) {
			HostTransferResultItem errItem;
			errItem.itemType = it->itemId;
			errItem.contentId = it->titleId;
			errItem.errorCode = (int32_t)0x80104823;
			errItem.flags = 3;
			errItem.requiredSize = needed;
			m_results.push_back(errItem);
			it = m_patchEntries.erase(it);
			continue;
		}

		if (prevTitleId != paf::string(it->titleId)) {
			downloadedTitles++;
			prevTitleId = paf::string(it->titleId);
			paf::string utf8Title = gamedataGetLocalizedTitle(it->titleId);
			paf::wstring utf16Title;
			paf::common::Utf8ToUtf16(utf8Title, &utf16Title, 8);
			m_currentTitle = utf16Title;
		}

		outPath.assign(NULL, 0);
		int32_t dlRet = gamedataHttpStartPkgDownload(
			"ux0:pspemu/temp/patch", it->titleId, it->packageInfo.packageUrl,
			it->packageIndex, it->packageInfo.packageSize, &outPath);
		if (dlRet < 0) {
			if (dlRet == (int32_t)0x80104806)
				dlRet = (int32_t)0x80104824;
			HostTransferResultItem errItem;
			errItem.itemType = it->itemId;
			errItem.contentId = it->titleId;
			errItem.errorCode = dlRet;
			errItem.flags = 3;
			m_results.push_back(errItem);
			it = m_patchEntries.erase(it);
			continue;
		}

		m_progressLocked = true;
		gamedataHttpResetDownloadProgress();
		m_completedBytes += it->packageInfo.packageSize;
		m_progressLocked = false;
		++it;
	}

	m_isRunning = false;
	if (downloadedTitles != 0)
		consoleInfoAddInt(213, downloadedTitles, 0);

	int32_t termRet = gamedataHttpDownloaderTerm();
	if (termRet < 0) {
		HostTransferResultItem errItem;
		errItem.errorCode = termRet;
		errItem.flags = 2;
		m_results.push_back(errItem);
	}

	if (m_patchEntries.empty() && !m_results.empty()) {
		gamedataDeleteIfExists(s_delayUpdateCleanupPaths[0]);
		return 2;
	}
	return 0;
}

void HostRestoreJob::Finish(int result)
{
	if (m_callback != NULL) {
		paf::vector<PatchCheckEntry> entriesCopy(m_patchEntries);
		paf::vector<HostTransferResultItem> resultsCopy(m_results);
		m_callback(result, 0, (uint64_t)(int64_t)m_status, &entriesCopy, &resultsCopy,
			   m_userData);
	}
}
