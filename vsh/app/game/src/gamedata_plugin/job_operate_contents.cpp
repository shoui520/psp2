#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/list>
#include <rtc/rtc.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

int32_t gamedataQuitAppAndWait(const char *titleId);
void gamedataWaitAppQuit(const char *titleId);
uint64_t gamedataCalcItemsTotalSize(const paf::vector<paf::string> &ids,
				    paf::vector<GameDataSizeEntry> *outEntries,
				    int32_t category, int (*cancelCb)(void *), void *userData);
void gamedataLoadLocalItemInfo(const char *contentId, int32_t opCategory,
			       GameDataItemInfo *outInfo, bool loadIcon);
void *gamedataMtpGetClient(void);
int32_t gamedataMtpGetStorageSize(uint32_t storageId, void *outInfo);

/* Wave 15-16 transfer operation helpers */
void gamedataClearCurrentItemName(void);
void gamedataResetOperateCancel(void);
int32_t gamedataLoadBackupRestoreModules(void);
int32_t gamedataUnloadBackupRestoreModules(void);
void gamedataSetBackupStage(int32_t stage);
int32_t gamedataGetBackupStage(void);
void gamedataSetCurrentItemName(paf::string *utf8Name);
int32_t gamedataDeleteLocalContent(int32_t category, const char *titleId);
int32_t gamedataHostExportContent(int32_t category, const GameDataSizeEntry *entry,
				  uint64_t *outShortage, bool isOverwrite);
void gamedataCancelCurrentOp(void);
void gamedataResetTransferOp(void);
bool gamedataTransferIsFatalError(int32_t err);
bool gamedataTransferIsRetryableError(int32_t err);
bool gamedataTransferIsIgnorableError(int32_t mode, int32_t err);

/* Shared speed estimator state in host_export_action_bar.cpp */
extern paf::thread::RMutex g_transferSpeedMutex;
extern uint64_t g_copySpeedStartTick;
extern int32_t g_copySpeedCategory;
extern void *g_copySpeedJob;
extern uint64_t g_copySpeedPrevBytes;
extern paf::list<uint32_t> *g_copySpeedSamplesPtr;
extern float g_copySpeedAvg;
void gamedataOnCopyProgressTimer(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);

static int isOperateJobCanceled(void *userData)
{
	if (userData != NULL)
		return static_cast<paf::job::JobItem *>(userData)->IsCanceled();
	return 0;
}

OperateContentsJob::OperateContentsJob(DoneCallback cb, int32_t *mode,
				       const paf::vector<paf::string> *ids,
				       int32_t *category, bool *isOverwrite, void *userData)
	: OperateContentsJobBase("Job_OperateContents", ids->size(), *category),
	  m_callback(cb),
	  m_userData(userData),
	  m_ids(*ids),
	  m_mode(*mode),
	  m_itemInfo(),
	  m_detailHeader(),
	  m_requiredSize(0),
	  m_dialogId(-1),
	  m_dialogFlags(0),
	  m_confirmPending(false),
	  m_confirmAccepted(false),
	  m_extraStr(),
	  m_isOverwrite(*isOverwrite),
	  m_isSkipPrompt(false)
{
	sce_paf_memset(&m_detailHeader, 0, sizeof(m_detailHeader));
	sce_paf_memset(&m_itemInfo, 0, sizeof(m_itemInfo));
}

OperateContentsJob::~OperateContentsJob()
{
}

int32_t OperateContentsJob::Run()
{
	int32_t result = 0;
	int32_t opCategory = 4;
	switch (m_category) {
	case 5:
		opCategory = 5;
		break;
	case 6:
		opCategory = 6;
		break;
	case 7:
		opCategory = 7;
		break;
	case 9:
		opCategory = 8;
		break;
	case 10:
		opCategory = 9;
		break;
	default:
		break;
	}

	gamedataClearCurrentItemName();
	gamedataResetOperateCancel();

	if (m_mode == 1 && (m_category == 4 || m_category == 5 || m_category == 7 ||
			    m_category == 10)) {
		result = gamedataLoadBackupRestoreModules();
		if (result < 0)
			return result;
	}

	if (m_category == 5 || m_category == 6 || m_category == 7 || m_category == 9)
		gamedataQuitAppAndWait("NPXS10015");

	paf::vector<GameDataSizeEntry> sizeEntries;
	m_totalBytes = gamedataCalcItemsTotalSize(m_ids, &sizeEntries, m_category,
						  isOperateJobCanceled, this);
	m_isPaused = true;
	g_copySpeedCategory = m_category;
	g_copySpeedJob = this;
	SetTransferStarted(true);

	bool isMini = gamedataIsMiniSettingsMode();
	paf::rtc::GetCurrentTick(&g_copySpeedStartTick);

	for (paf::vector<GameDataSizeEntry>::iterator it = sizeEntries.begin();
	     it != sizeEntries.end(); ++it) {
		m_currentCount++;
		gamedataSetBackupStage(1);
		m_completedBytes += m_currentItemSize;
		m_currentItemSize = it->size;

		if (IsCanceled()) {
			result = 1;
			break;
		}

		if (!isMini) {
			if (gamedataMtpGetClient() == NULL) {
				result = (int32_t)0x80104801;
				break;
			}
			uint8_t storageInfo[28];
			int32_t stRet = gamedataMtpGetStorageSize(10, storageInfo);
			if (stRet < 0) {
				result = stRet;
				break;
			}
		}

		gamedataLoadLocalItemInfo(it->contentId.c_str(), opCategory, &m_itemInfo, true);
		gamedataSetCurrentItemName(&m_itemInfo.title);
		m_currentItemName = m_itemInfo.title;
		gamedataWaitAppQuit(it->contentId.c_str());

		if (IsCanceled()) {
			result = 1;
			break;
		}

		int32_t opRet = 0;
		if (m_mode != 0) {
			g_transferSpeedMutex.Lock();
			g_copySpeedAvg = 0.0f;
			g_copySpeedPrevBytes = 0;
			g_copySpeedSamplesPtr->clear();
			paf::ui::Widget *page = g_plugin->PageRoot(
				paf::IDParam((uint32_t)0xEF5A9EA5));
			if (page != NULL) {
				page->SetTimerListener(
					0x02000003, 5000.0f,
					new paf::ui::EventCBListener(
						gamedataOnCopyProgressTimer, NULL));
			}
			g_transferSpeedMutex.Unlock();

			opRet = gamedataHostExportContent(opCategory, &(*it), &m_requiredSize,
							   m_isOverwrite);
			if (opRet < 0) {
				m_lastTransferError = gamedataGetBackupStage();
				if (!m_isDisconnected) {
					int32_t dir = gamedataGetHostDirection();
					(void)dir;
					gamedataCancelCurrentOp();
				}
			}

			if (page != NULL) {
				g_transferSpeedMutex.Lock();
				page->KillTimer(0x02000003);
				g_transferSpeedMutex.Unlock();
			}

			if (opRet == 0)
				gamedataResetTransferOp();
		} else {
			opRet = gamedataDeleteLocalContent(opCategory, it->contentId.c_str());
		}

		if (m_isDisconnected && IsCanceled()) {
			result = 1;
			break;
		}

		if (gamedataTransferIsFatalError(opRet)) {
			result = opRet;
			break;
		}

		if (gamedataTransferIsRetryableError(opRet)) {
			TransferCopyItem item;
			item.itemType = 0;
			item.contentId = it->contentId;
			item.flags = (uint32_t)opRet;
			m_overwriteList.push_back(item);
		} else if (!gamedataTransferIsIgnorableError(m_mode, opRet) && opRet < 0) {
			result = opRet;
		}

		m_processedCount++;
	}

	SetTransferStarted(false);

	if (!gamedataTransferIsFatalError(result) && !m_overwriteList.empty())
		result = 2;

	if (m_mode == 1 && (m_category == 4 || m_category == 5 || m_category == 7 ||
			    m_category == 10)) {
		gamedataUnloadBackupRestoreModules();
	}

	if (m_mode == 1 && m_ids.size() != m_overwriteList.size() &&
	    (result == 0 || result == 2)) {
		RecordTransferComplete();
	}

	if (!IsCanceled())
		paf::thread::Sleep(500);

	return result;
}

void OperateContentsJob::Finish(int result)
{
	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}

	if (IsCanceled())
		result = m_isDisconnected ? 3 : 1;

	if (m_callback != NULL) {
		paf::vector<TransferCopyItem> overwriteCopy(m_overwriteList);
		m_callback(result, 0, m_requiredSize, &overwriteCopy, m_userData);
	}
}
