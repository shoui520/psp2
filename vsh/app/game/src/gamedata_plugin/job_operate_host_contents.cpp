#include "gamedata_jobs.h"
#include "host_import_item_visualizer.h"

#include <string.h>
#include <std/list>
#include <rtc/rtc.h>
#include <thread/mutex.h>
#include <thread/thread.h>
#include <livespace_db/appinfo_sclient_g.h>

extern "C" {
void *sce_paf_memset(void *dst, int ch, SceSize len);
}

/* Shared globals & helpers (from host_export_action_bar.cpp / Waves 15-16) */
extern paf::Plugin *g_plugin;
extern paf::thread::RMutex g_transferSpeedMutex;
extern uint64_t g_copySpeedStartTick;
extern int32_t g_copySpeedCategory;
extern OperateContentsJobBase *g_copySpeedJob;
extern uint64_t g_copySpeedPrevBytes;
extern paf::list<uint32_t> *g_copySpeedSamplesPtr;
extern float g_copySpeedAvg;

void gamedataOnCopyProgressTimer(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);
int32_t gamedataCalcImportItemsTotalSize(paf::vector<HostImportSelectedItem> *items,
					 uint64_t *outTotalSize);
int32_t gamedataMtpGetStorageSize(uint32_t storageType, void *outInfo);
void gamedataLoadHostItemInfo(uint32_t objectHandle, const char *contentId,
			      uint32_t category, GameDataItemInfo *outInfo);
void gamedataPatchNotifyFile(const char *path);
int32_t gamedataQuitAppAndWait(const char *titleId);
int32_t gamedataDeleteIfExists(const char *path);

void gamedataClearCurrentItemName(void);
void gamedataResetOperateCancel(void);
void gamedataSetBackupStage(int32_t stage);
int32_t gamedataGetBackupStage(void);
void gamedataSetCurrentItemName(paf::string *utf8Name);
int32_t gamedataNpKdcInit(void);
void gamedataNpKdcTerm(void);
int32_t gamedataLoadBackupRestoreModules(void);
int32_t gamedataUnloadBackupRestoreModules(void);
int32_t gamedataResetPromoteDuration(void);
int32_t gamedataPromotePatchPkg(const char *rootDir, const char *titleId, int32_t index,
				bool ignoreCancel, bool sync);
int32_t gamedataHostImportContent(int32_t category, const HostImportSelectedItem *item,
				  uint64_t *outShortage, void *const *vmcHandlePtr,
				  bool skipVmcSpaceCheck, bool savedataOnly);
int32_t gamedataHostDeleteObject(int32_t unused, const uint32_t *handlePtr);
void gamedataCancelCurrentOp(void);
void gamedataResetTransferOp(void);
bool gamedataTransferIsFatalError(int32_t err);
bool gamedataTransferIsRetryableError(int32_t err);
int32_t gamedataDownloadCompatInfo(void);

class HostImportView {
public:
	static paf::vector<paf::common::SharedPtr<HostImportItemEntry> > GetCurrentItems();
};

static inline void gamedataGetHostImportItemList(
	paf::vector<paf::common::SharedPtr<HostImportItemEntry> > *outList)
{
	if (outList != NULL)
		*outList = HostImportView::GetCurrentItems();
}
static inline void gamedataGetHostItemDisplayInfo(uint32_t itemId, const char *titleId,
						  GameDataItemInfo *outInfo)
{
	gamedataLoadHostItemInfo(itemId, titleId, 0, outInfo);
}
static inline void gamedataNotifyTransferItemId(const char *titleId)
{
	gamedataPatchNotifyFile(titleId);
}
static inline void gamedataCloseAppByTitleId(const char *titleId)
{
	gamedataQuitAppAndWait(titleId);
}
static inline int32_t gamedataRemoveDirRecursive(const char *path)
{
	return gamedataDeleteIfExists(path);
}
static inline void gamedataTransferBeginSession(void) { gamedataClearCurrentItemName(); }
static inline void gamedataTransferResetCancel(void) { gamedataResetOperateCancel(); }
static inline void gamedataTransferSetActive(int32_t active) { gamedataSetBackupStage(active); }
static inline void gamedataTransferSetCurrentItemInfo(const GameDataItemInfo *info)
{
	if (info != NULL) {
		paf::string title = info->title;
		gamedataSetCurrentItemName(&title);
	}
}
static inline void gamedataTransferSetProgressFlag(int32_t flag) { gamedataSetBackupStage(flag); }
static inline int32_t gamedataTransferInitHostSession(void) { return gamedataNpKdcInit(); }
static inline void gamedataTransferTermHostSession(void) { gamedataNpKdcTerm(); }
static inline int32_t gamedataTransferInitPatchSession(void) { return gamedataLoadBackupRestoreModules(); }
static inline void gamedataTransferTermPatchSession(void) { gamedataUnloadBackupRestoreModules(); }
static inline void gamedataTransferResetPatchDir(void) { gamedataResetPromoteDuration(); }
static inline int32_t gamedataTransferPromotePatch(const char *patchDir, const char *titleId,
						   uint32_t version, int32_t flags, int32_t mode)
{
	return gamedataPromotePatchPkg(patchDir, titleId, static_cast<int32_t>(version),
				       flags != 0, mode != 0);
}
static inline int32_t gamedataTransferImportHostItem(uint32_t objectHandle,
						     const HostImportSelectedItem *item,
						     uint64_t *outRequiredSize,
						     const paf::string *destPath,
						     bool isOverwrite, bool isSkipPrompt)
{
	void *vmcPtr = (destPath != NULL) ? const_cast<char *>(destPath->c_str()) : NULL;
	return gamedataHostImportContent(static_cast<int32_t>(objectHandle), item,
					 outRequiredSize, &vmcPtr, isOverwrite, isSkipPrompt);
}
static inline int32_t gamedataTransferDeleteHostItem(uint32_t objectHandle,
						     const HostImportSelectedItem *item)
{
	uint32_t handle = (item != NULL) ? item->itemId : 0;
	return gamedataHostDeleteObject(static_cast<int32_t>(objectHandle), &handle);
}
static inline int32_t gamedataTransferGetLastError(void) { return gamedataGetBackupStage(); }
static inline void gamedataTransferNotifyCancel(int32_t, uint32_t) { gamedataCancelCurrentOp(); }
extern int32_t gamedataTransferNotifyComplete(int32_t opCategory, bool isHost);
static inline int32_t gamedataCheckPatchDirEmpty(void) { return gamedataDownloadCompatInfo(); }

namespace paf {
template<>
inline __attribute__((always_inline))
bool vector<HostTransferRetryItem, allocator<HostTransferRetryItem> >::reserve(size_type size)
{
	if (ptr == NULL) {
		HostTransferRetryItem *data = alloc.allocate(size);
		if (data == NULL)
			alloc.report_failure();
		ptr = data;
		if (data == NULL)
			return false;
		limit = size;
		return true;
	}
	HostTransferRetryItem *data = alloc.allocate(size);
	if (data == NULL)
		alloc.report_failure();
	if (data == NULL)
		return false;
	for (size_type i = 0; i < count; ++i)
		PAF_PLACEMENT_NEW_COPY(&data[i], HostTransferRetryItem, ptr[i]);
	for (size_type i = 0; i < count; ++i)
		ptr[i].~HostTransferRetryItem();
	alloc.deallocate(ptr, limit);
	ptr = data;
	limit = size;
	return true;
}
} /* namespace paf */

namespace {

static const uint32_t kHashActionBarPage = 0xEF5A9EA5u;
static const uint32_t kTimerIdCopySpeed  = 0x02000003u;

static const int32_t kErrPatchConflict   = (int32_t)0x8010481E;
static const int32_t kErrPatchMissing    = (int32_t)0x8010480C;
static const int32_t kErrPatchNetwork    = (int32_t)0x80558322;
static const int32_t kErrPatchAuth       = (int32_t)0x80558355;
static const int32_t kErrPatchCanceled   = (int32_t)0x80104808;

static const char *s_tempPatchDirs[] = {
	"ux0:pspemu/temp/patch",
};

} /* anonymous namespace */

OperateHostContentsJob::OperateHostContentsJob(DoneCallback cb, int32_t *mode,
					       const paf::vector<HostImportSelectedItem> *items,
					       int32_t *category, bool *isOverwrite,
					       const paf::string *destPath, void *userData)
	: OperateContentsJobBase("Job_OperateHostContents", items->size(), *category),
	  m_callback(cb),
	  m_selectedItems(*items),
	  m_overwriteItems(),
	  m_mode(*mode),
	  m_itemInfo(),
	  m_patchEntries(),
	  m_retryItems(),
	  m_requiredSize(0),
	  m_userData(userData),
	  m_dialogId(-1),
	  m_dialogFlags(0),
	  m_confirmPending(false),
	  m_confirmAccepted(false),
	  m_isOverwrite(*isOverwrite),
	  m_destPath(*destPath),
	  m_currentObjectHandle(0)
{
	sce_paf_memset(&m_itemInfo, 0, sizeof(m_itemInfo));
	m_retryItems.clear();
}

OperateHostContentsJob::~OperateHostContentsJob()
{
}

void OperateHostContentsJob::ReorderAddcontItems()
{
	paf::vector<HostImportSelectedItem> deferredAddcont;
	for (paf::vector<HostImportSelectedItem>::iterator it = m_selectedItems.begin();
	     it != m_selectedItems.end();) {
		if (it->objectHandle == 22) {
			deferredAddcont.push_back(*it);
			it = m_selectedItems.erase(it);
		} else {
			++it;
		}
	}

	if (!deferredAddcont.empty()) {
		for (paf::vector<HostImportSelectedItem>::iterator it = deferredAddcont.begin();
		     it != deferredAddcont.end(); ++it) {
			m_selectedItems.push_back(*it);
		}
	}
}

int32_t OperateHostContentsJob::CheckAddcontPatchStatus(uint32_t itemId)
{
	if (m_patchEntries.empty()) {
		return 1;
	}

	paf::string addcontId;
	{
		paf::vector<paf::common::SharedPtr<HostImportItemEntry> > itemList;
		gamedataGetHostImportItemList(&itemList);
		for (uint32_t i = 0; i < itemList.size(); ++i) {
			if (itemList[i]->itemId == itemId) {
				addcontId = itemList[i]->contentType;
				break;
			}
		}
	}

	AppInfoSClientG client;
	int32_t res = client.Initialize();
	if (res < 0) {
		return res;
	}

	static const uint32_t kQueryKeys[9] = {
		0xF11F5930u, 0xF960D54Fu, 0x043E0A78u,
		0x073E0F31u, 0x063E0D9Eu, 0x093E1257u,
		0x083E10C4u, 0x0B3E157Du, 0x0A3E13EAu,
	};

	paf::vector<paf::string> titles;
	bool foundAny = false;
	bool matchedPatch = false;
	int32_t patchResult = 0;

	for (uint32_t i = 0; i < 9; ++i) {
		if (kQueryKeys[i] == 0xF960D54Fu && !titles.empty()) {
			continue;
		}
		titles.clear();

		LsdbQueryCondition cond;
		cond.key = kQueryKeys[i];
		cond.op = 0;
		cond.mask = 0;
		cond.next = NULL;
		LsdbValue val(&addcontId);
		cond.values.push_back(val);

		if (client.FindTitles(&cond, &titles, 0) >= 0 && !titles.empty()) {
			for (uint32_t j = 0; j < titles.size(); ++j) {
				for (paf::vector<PatchCheckEntry>::iterator it = m_patchEntries.begin();
				     it != m_patchEntries.end(); ++it) {
					if (sce_paf_strcmp(titles[j].c_str(), it->titleId) == 0) {
						if (it->status == 1) {
							patchResult = 1;
							matchedPatch = true;
							break;
						}
						if (it->itemId == itemId) {
							patchResult = it->status;
							matchedPatch = true;
							break;
						}
						matchedPatch = true;
						if (it->status < 0) {
							patchResult = it->status;
						}
					}
				}
				if (!matchedPatch) {
					break;
				}
			}
			foundAny = true;
		}
	}

	if (!foundAny || !matchedPatch) {
		return 1;
	}
	return patchResult;
}

bool OperateHostContentsJob::ConsumeOverwriteItem(uint32_t itemId)
{
	for (paf::vector<HostImportSelectedItem>::iterator it = m_overwriteItems.begin();
	     it != m_overwriteItems.end(); ++it) {
		if (it->itemId == itemId) {
			m_overwriteItems.erase(it);
			return true;
		}
	}
	return false;
}

int32_t OperateHostContentsJob::Run()
{
	gamedataTransferBeginSession();
	gamedataTransferResetCancel();

	int32_t finalResult = 0;
	if (m_mode == 1 && m_category == 13) {
		ReorderAddcontItems();
	}

	if (m_mode == 1) {
		if (m_category == 13 || m_category == 14) {
			finalResult = gamedataTransferInitHostSession();
			if (finalResult < 0) {
				return finalResult;
			}
		} else if (m_category == 4 || m_category == 5 || m_category == 7 ||
			   m_category == 10) {
			finalResult = gamedataTransferInitPatchSession();
			if (finalResult < 0) {
				return finalResult;
			}
		}
	}

	bool isPspPatchMode = false;
	if (m_category == 14 && m_mode == 1) {
		gamedataTransferResetPatchDir();
		isPspPatchMode = true;
		for (uint32_t i = 0; i < 1; ++i) {
			int32_t rmRes = gamedataRemoveDirRecursive(s_tempPatchDirs[i]);
			if (rmRes < 0) {
				return rmRes;
			}
		}
	}

	if (m_category == 5 || m_category == 6 || m_category == 14 ||
	    m_category == 7 || m_category == 9) {
		gamedataCloseAppByTitleId("NPXS10015");
	}

	extern int32_t gamedataValidateHostDirection(uint32_t dir);
	if (gamedataValidateHostDirection(static_cast<uint32_t>(m_mode)) < 0) {
		return -1;
	}
	gamedataCalcImportItemsTotalSize(&m_selectedItems, &m_totalBytes);
	bool promotedPatches = false;
	gamedataTransferSetProgressFlag(1);

	m_isPaused = true;
	g_copySpeedCategory = m_category;
	g_copySpeedJob = this;
	SetTransferStarted(true);
	paf::rtc::GetCurrentTick(&g_copySpeedStartTick);

	for (paf::vector<HostImportSelectedItem>::iterator it = m_selectedItems.begin();
	     it != m_selectedItems.end(); ++it) {
		++m_currentCount;
		gamedataTransferSetActive(1);
		m_completedBytes += m_currentItemSize;
		m_currentItemSize = it->size;

		if (IsCanceled()) {
			finalResult = 1;
			break;
		}

		uint8_t storageInfo[28];
		int32_t stRes = gamedataMtpGetStorageSize(10, storageInfo);
		if (stRes < 0) {
			finalResult = stRes;
			break;
		}

		{
			GameDataItemInfo dispInfo;
			gamedataGetHostItemDisplayInfo(it->itemId, it->contentId.c_str(), &dispInfo);
			gamedataTransferSetCurrentItemInfo(&dispInfo);
			m_currentItemName = dispInfo.title;
		}

		gamedataNotifyTransferItemId(it->contentId.c_str());

		if (IsCanceled()) {
			finalResult = 1;
			break;
		}

		int32_t itemRes = 0;
		bool forceRetryRecord = false;

		if (m_mode == 0) {
			itemRes = gamedataTransferDeleteHostItem(it->itemType, &(*it));
		} else {
			if (it->objectHandle == 22 && !promotedPatches) {
				for (paf::vector<PatchCheckEntry>::iterator pit = m_patchEntries.begin();
				     pit != m_patchEntries.end(); ++pit) {
					if (pit->status == 0) {
						int32_t pr = gamedataTransferPromotePatch(
							"ux0:temp/patch", pit->titleId,
							pit->packageIndex, 0, 1);
						if (pr == 0) {
							pr = 1;
						}
						pit->status = pr;
					}
				}
				promotedPatches = true;
			}

			m_currentObjectHandle = static_cast<uint32_t>(it->itemType);
			g_transferSpeedMutex.Lock();
			g_copySpeedAvg = 0.0f;
			g_copySpeedPrevBytes = 0;
			g_copySpeedSamplesPtr->clear();
			paf::IDParam pageId("");
			pageId.SetIDHash(kHashActionBarPage);
			paf::ui::Widget *page = g_plugin->PageRoot(pageId);
			if (page != NULL) {
				paf::ui::EventCBListener *listener =
					new paf::ui::EventCBListener(gamedataOnCopyProgressTimer, NULL);
				page->SetTimerListener(kTimerIdCopySpeed, 5000.0f, listener);
			}
			g_transferSpeedMutex.Unlock();

			bool isOverwrite = ConsumeOverwriteItem(it->itemId);
			if (it->objectHandle == 22) {
				int32_t pStatus = CheckAddcontPatchStatus(it->itemId);
				if (pStatus != 1) {
					switch (pStatus) {
					case 2:
						itemRes = kErrPatchConflict;
						break;
					case 4:
						itemRes = kErrPatchNetwork;
						break;
					case 5:
						itemRes = kErrPatchAuth;
						break;
					case 3:
						itemRes = kErrPatchCanceled;
						break;
					default:
						itemRes = pStatus;
						forceRetryRecord = true;
						break;
					}
				} else {
					itemRes = gamedataTransferImportHostItem(
						it->itemType, &(*it), &m_requiredSize,
						&m_destPath, isOverwrite, m_isOverwrite);
					if (itemRes < 0) {
						m_lastTransferError = gamedataTransferGetLastError();
						if (!m_isDisconnected) {
							gamedataTransferNotifyCancel(
								gamedataGetHostDirection(),
								it->itemType);
						}
					}
				}
			} else if (it->objectHandle == 21) {
				int32_t badStatus = 0;
				for (paf::vector<PatchCheckEntry>::iterator pit = m_patchEntries.begin();
				     pit != m_patchEntries.end(); ++pit) {
					if (pit->itemId == it->itemId &&
					    (pit->status == 2 || pit->status == 4 || pit->status == 5)) {
						badStatus = pit->status;
						break;
					}
				}
				if (badStatus != 0) {
					if (badStatus == 2) {
						itemRes = kErrPatchMissing;
					} else if (badStatus == 4) {
						itemRes = kErrPatchNetwork;
					} else {
						itemRes = kErrPatchAuth;
					}
				} else {
					itemRes = gamedataTransferImportHostItem(
						it->itemType, &(*it), &m_requiredSize,
						&m_destPath, isOverwrite, m_isOverwrite);
					if (itemRes < 0 && !m_isDisconnected) {
						gamedataTransferNotifyCancel(
							gamedataGetHostDirection(),
							it->itemType);
					}
				}
			} else {
				itemRes = gamedataTransferImportHostItem(
					it->itemType, &(*it), &m_requiredSize,
					&m_destPath, isOverwrite, m_isOverwrite);
				if (itemRes < 0 && !m_isDisconnected) {
					gamedataTransferNotifyCancel(
						gamedataGetHostDirection(), it->itemType);
				}
				if (isPspPatchMode && gamedataCheckPatchDirEmpty() == 0 && itemRes == 0) {
					HostTransferRetryItem retryItem;
					retryItem.fieldA = it->itemType;
					retryItem.fieldB = static_cast<int32_t>(it->objectHandle);
					retryItem.fieldC = static_cast<int32_t>(it->itemId);
					m_retryItems.push_back(retryItem);
				}
			}

			if (page != NULL) {
				g_transferSpeedMutex.Lock();
				page->KillTimer(kTimerIdCopySpeed);
				g_transferSpeedMutex.Unlock();
			}

			if (it->objectHandle == 21) {
				for (paf::vector<PatchCheckEntry>::iterator pit = m_patchEntries.begin();
				     pit != m_patchEntries.end(); ++pit) {
					if (pit->status == 0 && pit->itemId == it->itemId) {
						pit->status = (itemRes == 0) ? 1 : itemRes;
					}
				}
			}

			if (itemRes == 0) {
				if (it->itemType == 0) {
					gamedataTransferDeleteHostItem(0, &(*it));
				}
				gamedataTransferNotifyComplete(it->itemType, 1);
			}
		}

		if (m_isDisconnected && IsCanceled()) {
			finalResult = 1;
			break;
		}
		if (gamedataTransferIsFatalError(itemRes)) {
			finalResult = itemRes;
			break;
		}
		if (gamedataTransferIsRetryableError(itemRes) || forceRetryRecord) {
			TransferCopyItem failedItem;
			failedItem.itemType = static_cast<int32_t>(it->itemId);
			failedItem.contentId = it->contentId;
			failedItem.flags = static_cast<uint32_t>(itemRes);
			m_overwriteList.push_back(failedItem);
		} else if (itemRes < 0) {
			finalResult = itemRes;
		}
		++m_processedCount;
	}

	SetTransferStarted(false);

	if (m_mode == 1) {
		if (m_category == 13 || m_category == 14) {
			gamedataTransferTermHostSession();
		} else if (m_category == 4 || m_category == 5 || m_category == 7 ||
			   m_category == 10) {
			gamedataTransferTermPatchSession();
		}
	}

	if (!gamedataTransferIsFatalError(finalResult) && !m_overwriteList.empty()) {
		finalResult = 2;
	}
	if (m_mode == 1 && m_selectedItems.size() != m_overwriteList.size() &&
	    (finalResult == 0 || finalResult == 2)) {
		RecordTransferComplete();
	}
	if (!IsCanceled()) {
		paf::thread::Sleep(500);
	}
	return finalResult;
}

void OperateHostContentsJob::Finish(int result)
{
	if (IsCanceled()) {
		result = m_isDisconnected ? 3 : 1;
	}
	if (m_callback != NULL) {
		paf::vector<TransferCopyItem> copyList(m_overwriteList);
		m_callback(result, 0, m_requiredSize, &copyList, m_userData);
	}
}
