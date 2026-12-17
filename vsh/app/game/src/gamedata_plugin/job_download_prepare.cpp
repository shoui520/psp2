#include <vsh/app/online_storage/src/np_ubs.h>
#include "gamedata_jobs.h"
#include "gamedata_plugin.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <graphics/surface/surface.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

int plusInitializeServices(SceUInt16 initFlags, int reserved, SceUInt8 loadLanguage);
int plusTerminateServices(SceUInt16 termFlags);
int plusCancelActiveTransfer(void);
int plusRefreshServerListCache(bool *outCorrupted);
int plusFindServerListEntry(const char *titleId, SceNpUbsSaveDataEntry *outEntry,
			    bool *outCorrupted);
int plusDownloadIconToCache(const char *titleId, paf::string &outPath, paf::job::JobItem *job,
			    bool *outCorrupted);

paf::string gamedataGetLocalizedTitle(const char *titleId);
void gamedataSetupIconLoadOption(int32_t mode, paf::graph::Surface::LoadOption *opt);
int32_t gamedataCalcSavedataSize(const char *titleId, uint64_t *outSize,
				 paf::datetime::DateTime *outDate, int32_t (*cancelCb)(void *),
				 void *cancelArg);
paf::string gamedataFormatDateTime(const paf::datetime::DateTime &dt);
void gamedataFormatUtcTick(const uint64_t *tick, paf::string *outStr);
int32_t gamedataGetAppInfo(const char *titleId,
			   paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > &outMap);
bool gamedataIsParentalRestricted(int32_t parentalLevel);
int plusGetDeviceSpace(const char *devName, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize);

class DownloadPrepareConfirmHandler : public CommonGuiDialogHandler {
public:
	DownloadPrepareConfirmHandler(PlusDownloadPrepareJob *job, bool *waitingFlag,
				      int32_t *outButton, bool *outApplyAll)
		: m_job(job),
		  m_waitingFlag(waitingFlag),
		  m_outButton(outButton),
		  m_outApplyAll(outApplyAll)
	{
	}

	virtual ~DownloadPrepareConfirmHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		gamedataCloseOverwriteConfirmDialog(dialogId);
		*m_waitingFlag = false;
		*m_outButton = button;
		bool checked = false;
		gamedataGetOverwriteConfirmCheckState(dialogId, &checked);
		*m_outApplyAll = checked;
	}

private:
	PlusDownloadPrepareJob *m_job;
	bool *m_waitingFlag;
	int32_t *m_outButton;
	bool *m_outApplyAll;
};

PlusDownloadPrepareJob::PlusDownloadPrepareJob(paf::Plugin *plugin,
					       paf::vector<paf::string> *ids,
					       paf::map<paf::string, AppDataMapEntry> *itemMap,
					       paf::vector<PlusDownloadEntry *> *outDownloadList,
					       DoneCallback cb, void *userData)
	: paf::job::JobItem("Job_DownloadPrepare", NULL),
	  m_plugin(plugin),
	  m_iconSurface(),
	  m_userData(userData),
	  m_ids(ids),
	  m_itemMap(itemMap),
	  m_outDownloadList(outDownloadList),
	  m_callback(cb),
	  m_waitingDialog(false)
{
}

PlusDownloadPrepareJob::~PlusDownloadPrepareJob()
{
}

void PlusDownloadPrepareJob::Cancel()
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

void PlusDownloadPrepareJob::LoadCloudItemInfo(const char *titleId, paf::string *outDate,
					       uint64_t *outSize,
					       paf::intrusive_ptr<paf::graph::Surface> *outIcon)
{
	SceNpUbsSaveDataEntry entry;
	sce_paf_memset(&entry, 0, sizeof(entry));
	plusFindServerListEntry(titleId, &entry, NULL);
	*outSize = entry.info.size;
	gamedataFormatUtcTick(&entry.info.updated.tick, outDate);

	paf::string iconPath;
	if (plusDownloadIconToCache(titleId, iconPath, this, NULL) == 0) {
		paf::OpenUrl url;
		url.RegisterOpenFunc(paf::LocalFile::OpenUrl);
		int32_t err = 0;
		paf::common::SharedPtr<paf::File> file = url.Open(iconPath.c_str(), 1, 0, &err);
		paf::graph::Surface::LoadOption opt;
		gamedataSetupIconLoadOption(0, &opt);
		paf::intrusive_ptr<paf::graph::Surface> surf =
			paf::graph::Surface::Load(m_plugin->m_surface_pool, file, &opt);
		*outIcon = surf;
	}
}

void PlusDownloadPrepareJob::BuildOverwriteDialogParam(const char *titleId, int32_t conflictType,
						       void *outParam)
{
	OverwriteConfirmDialogParam *param = static_cast<OverwriteConfirmDialogParam *>(outParam);
	uint32_t promptHash = (conflictType == 1) ? 0xBE40B4E8u : 0xA73DD8A2u;
	paf::wstring prompt(m_plugin->GetString(paf::IDParam(promptHash)));

	paf::string titleName = gamedataGetLocalizedTitle(titleId);
	paf::wstring wTitle;
	paf::common::Utf8ToUtf16(titleName, &wTitle, 0);

	paf::string cloudDateStr;
	uint64_t cloudSize = 0;
	LoadCloudItemInfo(titleId, &cloudDateStr, &cloudSize, &m_iconSurface);

	param->resourcePlugin = m_plugin;
	param->titleText = wTitle;
	param->promptText = prompt;

	param->srcIcon = m_plugin->GetTexture(paf::IDParam(0xD7B661E7u));
	param->srcLabel = m_plugin->GetString(paf::IDParam(0x7DC5822Fu));

	cloudDateStr += "  ";
	paf::wstring wCloudSize = gamedataFormatByteSize(cloudSize);
	paf::string cloudSizeUtf8;
	paf::common::Utf16ToUtf8(wCloudSize, &cloudSizeUtf8);
	paf::string srcInfo = cloudDateStr + cloudSizeUtf8;
	paf::wstring wSrcInfo;
	paf::common::Utf8ToUtf16(srcInfo, &wSrcInfo, 0);
	param->srcDetail = wSrcInfo;

	param->dstIcon = m_plugin->GetTexture(paf::IDParam(0x02C09D98u));
	param->dstLabel = g_plugin->GetString(paf::IDParam(0xC9B3DAC0u));

	paf::datetime::DateTime localDt(0, 0, 0, 0, 0, 0, 0);
	uint64_t localSize = 0;
	gamedataCalcSavedataSize(titleId, &localSize, &localDt, 0, 0);
	paf::string localDateStr = gamedataFormatDateTime(localDt);
	localDateStr += "  ";
	paf::wstring wLocalSize = gamedataFormatByteSize(localSize);
	paf::string localSizeUtf8;
	paf::common::Utf16ToUtf8(wLocalSize, &localSizeUtf8);
	paf::string dstInfo = localDateStr + localSizeUtf8;
	paf::wstring wDstInfo;
	paf::common::Utf8ToUtf16(dstInfo, &wDstInfo, 0);
	param->dstDetail = wDstInfo;

	if (m_iconSurface.get() != NULL)
		param->icon = m_iconSurface;
	else
		param->icon = m_plugin->GetTexture(paf::IDParam(0x414FAC00u));

	param->showCheckBox = (m_itemCount > 1) ? 1 : 0;
	param->dialogType = 0;
	param->handler = new DownloadPrepareConfirmHandler(this, &m_waitingDialog,
							   &m_dialogButton, &m_applyToAll);
}

int32_t PlusDownloadPrepareJob::PromptOverwrites()
{
	m_applyToAll = false;
	m_dialogButton = 0;

	paf::vector<PlusDownloadEntry *>::iterator it = m_outDownloadList->begin();
	for (; it != m_outDownloadList->end(); ++it) {
		PlusDownloadEntry *entry = *it;
		if (entry->state != 1 && entry->state != 2)
			continue;

		if (!m_applyToAll) {
			OverwriteConfirmDialogParam param;
			BuildOverwriteDialogParam(entry->saveDataDirName, entry->state, &param);
			m_waitingDialog = true;
			m_dialogId = gamedataOpenOverwriteConfirmDialog(&param);
			while (m_waitingDialog) {
				if (IsCanceled()) {
					gamedataCloseOverwriteConfirmDialog(m_dialogId);
					return 1;
				}
				paf::thread::Sleep(100);
			}
		}

		if (m_dialogButton == 2) {
			entry->state = 3;
		} else if (m_dialogButton == 3) {
			return 1;
		}
	}

	return 0;
}

int32_t PlusDownloadPrepareJob::Run()
{
	int32_t ret = plusInitializeServices(3, 0, 0);
	if (ret < 0) {
		plusTerminateServices(3);
		return ret;
	}

	bool corrupted = false;
	ret = plusRefreshServerListCache(&corrupted);
	if (ret < 0) {
		plusTerminateServices(3);
		return ret;
	}

	m_requiredSize = 0;
	m_itemCount = 0;
	uint64_t totalSize = 0;

	paf::vector<paf::string>::iterator it = m_ids->begin();
	for (; it != m_ids->end(); ++it) {
		if (IsCanceled()) {
			plusTerminateServices(3);
			return 1;
		}

		paf::map<paf::string, AppDataMapEntry>::iterator mapIt = m_itemMap->find(*it);
		if (mapIt == m_itemMap->end())
			continue;

		const char *dirName = mapIt->second.saveDir.c_str();
		const char *titleId = mapIt->first.c_str();

		SceNpUbsSaveDataEntry cloudEntry;
		sce_paf_memset(&cloudEntry, 0, sizeof(cloudEntry));
		ret = plusFindServerListEntry(dirName, &cloudEntry, &corrupted);
		if (ret < 0) {
			plusTerminateServices(3);
			return ret;
		}

		paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo;
		if (gamedataGetAppInfo(titleId, appInfo) == 0 && appInfo.get() != NULL) {
			LsdbValue &val = (*appInfo)[0x879D390Du];
			int64_t level = (val.type == 0) ? val.integer : 0;
			if (gamedataIsParentalRestricted(level)) {
				plusTerminateServices(3);
				return static_cast<int32_t>(0x80104833);
			}
		}

		PlusDownloadEntry *dlEntry = new PlusDownloadEntry();
		sce_paf_memset(dlEntry, 0, sizeof(PlusDownloadEntry));
		sce_paf_strncpy(dlEntry->saveDataDirName, dirName, 15);
		sce_paf_strncpy(dlEntry->titleId, titleId, 15);
		dlEntry->fileSize = cloudEntry.info.size;

		uint64_t localSize = 0;
		paf::datetime::DateTime localDt(0, 0, 0, 0, 0, 0, 0);
		if (gamedataCalcSavedataSize(dirName, &localSize, &localDt, 0, 0) >= 0) {
			dlEntry->state = 2;
			++m_itemCount;
		} else {
			dlEntry->state = 0;
		}

		totalSize += cloudEntry.info.size;
		m_outDownloadList->push_back(dlEntry);
	}

	uint64_t freeSpace = 0;
	SceUInt64 maxSpace = 0;
	if (plusGetDeviceSpace("ux0:", &maxSpace, &freeSpace) >= 0 && freeSpace < totalSize) {
		m_requiredSize = totalSize - freeSpace;
		plusTerminateServices(3);
		return static_cast<int32_t>(0x8010480E);
	}

	ret = PromptOverwrites();
	plusTerminateServices(3);
	return ret;
}

void PlusDownloadPrepareJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, 0, m_requiredSize, m_userData);
}
