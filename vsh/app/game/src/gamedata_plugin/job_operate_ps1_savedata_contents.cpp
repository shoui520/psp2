#include "gamedata_jobs.h"

#include <string.h>
#include <std/list>
#include <rtc/rtc.h>
#include <thread/mutex.h>
#include <thread/thread.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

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
int32_t gamedataMtpGetStorageSize(uint32_t storageType, void *outInfo);
int32_t gamedataLoadVmcItemInfo(void *vmcHandle, const char *saveName, GameDataItemInfo *outInfo);
int32_t gamedataQuitAppAndWait(const char *titleId);
int32_t gamedataVmcDeleteSave(void *vmcHandle, const char *saveName);

void gamedataClearCurrentItemName(void);
void gamedataResetOperateCancel(void);
void gamedataSetBackupStage(int32_t stage);
int32_t gamedataGetBackupStage(void);
void gamedataSetCurrentItemName(paf::string *utf8Name);
int32_t gamedataHostExportPs1Save(const HostBackupItem *item, uint64_t *outShortage,
				  const paf::string *vmcPath,
				  const Ps1VmcTargetInfo *targetInfo, bool skipSpaceCheck);
void gamedataCancelCurrentOp(void);
void gamedataResetTransferOp(void);
bool gamedataTransferIsFatalError(int32_t err);
bool gamedataTransferIsRetryableError(int32_t err);
bool gamedataTransferIsIgnorableError(int32_t mode, int32_t err);

static inline void gamedataGetPs1SaveDisplayInfo(const char *vmcPath, const char *saveName,
						 GameDataItemInfo *outInfo)
{
	gamedataLoadVmcItemInfo(const_cast<char *>(vmcPath), saveName, outInfo);
}
static inline void gamedataCloseAppByTitleId(const char *titleId)
{
	gamedataQuitAppAndWait(titleId);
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
static inline int32_t gamedataTransferCopyPs1Save(const HostBackupItem *item,
						  uint64_t *outRequiredSize,
						  const paf::string *vmcPath,
						  const Ps1VmcTargetInfo *targetInfo,
						  bool isOverwrite)
{
	return gamedataHostExportPs1Save(item, outRequiredSize, vmcPath, targetInfo, isOverwrite);
}
static inline int32_t gamedataTransferGetLastError(void) { return gamedataGetBackupStage(); }
static inline void gamedataTransferNotifyCancel(int32_t, uint32_t) { gamedataCancelCurrentOp(); }
extern int32_t gamedataTransferNotifyComplete(int32_t opCategory, bool isHost);

namespace {

static const uint32_t kHashActionBarPage = 0xEF5A9EA5u;
static const uint32_t kTimerIdCopySpeed  = 0x02000003u;

} /* anonymous namespace */

OperatePs1SavedataContentsJob::OperatePs1SavedataContentsJob(
	DoneCallback cb, int32_t *mode, const paf::vector<HostBackupItem> *items,
	const paf::string *vmcPath, const Ps1VmcTargetInfo *targetInfo, void *userData)
	: OperateContentsJobBase("Job_OperatePs1SavedataContents", items->size(), 9),
	  m_callback(cb),
	  m_items(*items),
	  m_overwriteItems(),
	  m_mode(*mode),
	  m_itemInfo(),
	  m_detailHeader(),
	  m_vmcPath(*vmcPath),
	  m_targetInfo(*targetInfo),
	  m_requiredSize(0),
	  m_userData(userData),
	  m_dialogId(-1),
	  m_dialogFlags(0),
	  m_confirmPending(false),
	  m_confirmAccepted(false),
	  m_extraStr()
{
	sce_paf_memset(&m_detailHeader, 0, sizeof(m_detailHeader));
	sce_paf_memset(&m_itemInfo, 0, sizeof(m_itemInfo));
}

OperatePs1SavedataContentsJob::~OperatePs1SavedataContentsJob()
{
}

bool OperatePs1SavedataContentsJob::ConsumeOverwriteItem(const char *saveName)
{
	for (paf::vector<HostBackupItem>::iterator it = m_overwriteItems.begin();
	     it != m_overwriteItems.end(); ++it) {
		paf::string target(saveName);
		if (sce_paf_strcmp(it->dirName.c_str(), target.c_str()) == 0) {
			m_overwriteItems.erase(it);
			return true;
		}
	}
	return false;
}

int32_t OperatePs1SavedataContentsJob::Run()
{
	gamedataTransferBeginSession();
	gamedataTransferResetCancel();
	gamedataCloseAppByTitleId("NPXS10015");

	for (paf::vector<HostBackupItem>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		m_totalBytes += static_cast<uint64_t>(it->itemType) << 13;
	}

	m_isPaused = true;
	g_copySpeedCategory = 9;
	g_copySpeedJob = this;
	SetTransferStarted(true);
	paf::rtc::GetCurrentTick(&g_copySpeedStartTick);

	int32_t finalResult = 0;

	for (paf::vector<HostBackupItem>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		++m_currentCount;
		gamedataTransferSetActive(1);
		m_completedBytes += m_currentItemSize;
		m_currentItemSize = static_cast<uint64_t>(it->itemType) << 13;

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

		gamedataGetPs1SaveDisplayInfo(m_vmcPath.c_str(), it->dirName.c_str(), &m_itemInfo);
		gamedataTransferSetCurrentItemInfo(&m_itemInfo);
		m_currentItemName = m_itemInfo.title;

		if (IsCanceled()) {
			finalResult = 1;
			break;
		}

		int32_t itemRes = 0;
		if (m_mode != 0) {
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

			bool isOverwrite = ConsumeOverwriteItem(it->dirName.c_str());
			itemRes = gamedataTransferCopyPs1Save(&(*it), &m_requiredSize,
							      &m_vmcPath, &m_targetInfo,
							      isOverwrite);
			if (itemRes < 0) {
				m_lastTransferError = gamedataTransferGetLastError();
				if (!m_isDisconnected) {
					gamedataTransferNotifyCancel(gamedataGetHostDirection(), 8);
				}
			}

			if (page != NULL) {
				g_transferSpeedMutex.Lock();
				page->KillTimer(kTimerIdCopySpeed);
				g_transferSpeedMutex.Unlock();
			}

			if (itemRes == 0) {
				gamedataTransferNotifyComplete(8, 0);
				if (!isOverwrite) {
					if (m_targetInfo.freeSpace >= m_currentItemSize) {
						m_targetInfo.freeSpace -= m_currentItemSize;
					} else {
						m_targetInfo.freeSpace = 0;
					}
				}
			}
		} else {
			itemRes = gamedataVmcDeleteSave(const_cast<char *>(m_vmcPath.c_str()), it->dirName.c_str());
		}

		if (m_isDisconnected && IsCanceled()) {
			finalResult = 1;
			break;
		}
		if (gamedataTransferIsFatalError(itemRes)) {
			finalResult = itemRes;
			break;
		}
		if (gamedataTransferIsRetryableError(itemRes)) {
			TransferCopyItem failedItem;
			failedItem.itemType = m_targetInfo.storageType;
			failedItem.contentId = it->dirName;
			failedItem.flags = static_cast<uint32_t>(itemRes);
			m_overwriteList.push_back(failedItem);
		} else if (!gamedataTransferIsIgnorableError(m_mode, itemRes) && itemRes < 0) {
			finalResult = itemRes;
		}
		++m_processedCount;
	}

	SetTransferStarted(false);

	if (!gamedataTransferIsFatalError(finalResult) && !m_overwriteList.empty()) {
		finalResult = 2;
	}
	if (m_mode == 1 && m_items.size() != m_overwriteList.size() &&
	    (finalResult == 0 || finalResult == 2)) {
		RecordTransferComplete();
	}
	if (!IsCanceled()) {
		paf::thread::Sleep(500);
	}
	return finalResult;
}

void OperatePs1SavedataContentsJob::Finish(int result)
{
	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	if (IsCanceled()) {
		result = m_isDisconnected ? 3 : 1;
	}
	if (m_callback != NULL) {
		paf::vector<TransferCopyItem> copyList(m_overwriteList);
		m_callback(result, 0, m_requiredSize, &copyList, m_userData);
	}
}
