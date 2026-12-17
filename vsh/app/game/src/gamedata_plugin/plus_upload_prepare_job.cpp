#include <vsh/app/online_storage/src/np_ubs.h>
#include "gamedata_jobs.h"
#include "gamedata_plugin.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <appmgr.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <graphics/surface/surface.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/online_storage/src/plus_auto_upload.h>

extern "C" {
int32_t _vshAppMgrCloudDataSrcMount(int32_t type, const char *titleId, char *mountPoint);
int32_t sceAppMgrGetUserDirPath(int32_t driveId, char *outPath, SceSize bufSize);
int32_t sceAppMgrUmount(const char *mountPoint);
}

struct PlusCloudFolderInfo {
	uint32_t type;
	uint32_t total;
	uint32_t seq;
	uint32_t reserved;
	uint64_t totalSize;
};

struct PlusServerListHeader {
	uint32_t version;
	uint64_t accountId;
	uint64_t quotaSize;
	uint64_t totalSize;
	PlusCloudFolderInfo folderInfo;
	uint8_t extra[0x100];
};

int plusInitializeServices(SceUInt16 initFlags, int reserved, SceUInt8 loadLanguage);
int plusTerminateServices(SceUInt16 termFlags);
int plusCancelActiveTransfer(void);
int plusRefreshServerListCache(bool *outCorrupted);
int plusCheckServerListHasTitle(const char *titleId, bool *outFound, bool *outCorrupted);
int plusFindServerListEntry(const char *titleId, SceNpUbsSaveDataEntry *outEntry,
			    bool *outCorrupted);
int plusReadServerListHeader(PlusServerListHeader *outHeader, bool *outCorrupted);
int plusGetServerStorageUsage(SceUInt64 *outQuota, SceUInt64 *outUsed, bool *outCorrupted);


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

class UploadPrepareConfirmHandler : public CommonGuiDialogHandler {
public:
	UploadPrepareConfirmHandler(PlusUploadPrepareJob *job, bool *waitingFlag,
				    int32_t *outButton, bool *outApplyAll)
		: m_job(job),
		  m_waitingFlag(waitingFlag),
		  m_outButton(outButton),
		  m_outApplyAll(outApplyAll)
	{
	}

	virtual ~UploadPrepareConfirmHandler() {}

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
	PlusUploadPrepareJob *m_job;
	bool *m_waitingFlag;
	int32_t *m_outButton;
	bool *m_outApplyAll;
};

PlusUploadPrepareJob::PlusUploadPrepareJob(paf::Plugin *plugin, paf::vector<paf::string> *ids,
					   paf::map<paf::string, AppDataMapEntry> *itemMap,
					   paf::vector<void *> *outUploadList,
					   DoneCallback cb, void *userData)
	: paf::job::JobItem("Job_UploadPrepare", NULL),
	  m_plugin(plugin),
	  m_iconSurface(),
	  m_userData(userData),
	  m_ids(ids),
	  m_itemMap(itemMap),
	  m_outUploadList(outUploadList),
	  m_callback(cb),
	  m_waitingDialog(false),
	  m_requiredSize(0)
{
}

PlusUploadPrepareJob::~PlusUploadPrepareJob()
{
}

void PlusUploadPrepareJob::Cancel()
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

void PlusUploadPrepareJob::LoadItemDisplayInfo(const char *titleId, paf::string *outTitle,
					       paf::string *outDate, uint64_t *outSize,
					       paf::intrusive_ptr<paf::graph::Surface> *outIcon)
{
	paf::string iconPath;
	AppInfoSClientG client;
	if (client.Initialize() == 0) {
		paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
		paf::string key(titleId);
		if (client.FindTitleIcon(&key, &icon, false) == 0)
			iconPath = icon->iconPath;
	}

	*outTitle = gamedataGetLocalizedTitle(titleId);

	paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
	gamedataCalcSavedataSize(titleId, outSize, &dt, 0, 0);
	*outDate = gamedataFormatDateTime(dt);

	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appMap(
		new paf::map<uint32_t, LsdbValue>());
	bool restricted = false;
	if (gamedataGetAppInfo(titleId, appMap) == 0) {
		LsdbValue &val = (*appMap)[0x879D390Du];
		int64_t level = (val.type == 0) ? val.integer : 0;
		restricted = gamedataIsParentalRestricted(level);
	}

	if (!restricted) {
		paf::OpenUrl opener;
		opener.RegisterOpenFunc(paf::LocalFile::OpenUrl);
		int32_t openErr = 0;
		paf::common::SharedPtr<paf::File> file =
			opener.Open(iconPath.c_str(), 1, 0, &openErr);
		paf::graph::Surface::LoadOption opt;
		opt.decode_heap = m_plugin->m_private_heap;
		opt.data_load_heap = opt.decode_heap;
		gamedataSetupIconLoadOption(0, &opt);
		*outIcon = paf::graph::Surface::Load(m_plugin->m_surface_pool, file, &opt);
	} else {
		*outIcon = m_plugin->GetTexture(paf::IDParam(0x06AEF7C5u));
	}
}

void PlusUploadPrepareJob::BuildOverwriteDialogParam(const char *titleId, int32_t conflictType,
						     void *outParam)
{
	OverwriteConfirmDialogParam *param = static_cast<OverwriteConfirmDialogParam *>(outParam);
	uint32_t promptHash = (conflictType == 1) ? 0xBE40B4E8u : 0xA73DD8A2u;
	paf::wstring prompt(m_plugin->GetString(paf::IDParam(promptHash)));

	paf::string titleName;
	paf::string dateStr;
	uint64_t localSize = 0;
	LoadItemDisplayInfo(titleId, &titleName, &dateStr, &localSize, &m_iconSurface);

	char *p = const_cast<char *>(titleName.c_str());
	for (size_t i = 0; p[i] != '\0'; ++i) {
		if (p[i] == '\n')
			p[i] = ' ';
	}

	paf::wstring wtitle;
	paf::common::Utf8ToUtf16(titleName, &wtitle, 0);

	param->resourcePlugin = m_plugin;
	param->titleText = wtitle;
	param->promptText = prompt;

	param->srcIcon = m_plugin->GetTexture(paf::IDParam(0x02C09D98u));
	param->srcLabel = g_plugin->GetString(paf::IDParam(0xC9B3DAC0u));

	dateStr += "  ";
	paf::wstring wsize = gamedataFormatByteSize(localSize);
	paf::string sizeUtf8;
	paf::common::Utf16ToUtf8(wsize, &sizeUtf8);
	paf::string srcInfo = dateStr + sizeUtf8;
	paf::wstring wSrcInfo;
	paf::common::Utf8ToUtf16(srcInfo, &wSrcInfo, 0);
	param->srcDetail = wSrcInfo;

	param->dstIcon = m_plugin->GetTexture(paf::IDParam(0xD7B661E7u));
	param->dstLabel = m_plugin->GetString(paf::IDParam(0x7DC5822Fu));

	paf::string cloudDate;
	SceNpUbsSaveDataEntry cloudMeta;
	sce_paf_memset(&cloudMeta, 0, sizeof(cloudMeta));
	plusFindServerListEntry(titleId, &cloudMeta, NULL);
	gamedataFormatUtcTick(&cloudMeta.info.updated.tick, &cloudDate);

	cloudDate += "  ";
	paf::wstring wCloudSize = gamedataFormatByteSize(cloudMeta.info.size);
	paf::string cloudSizeUtf8;
	paf::common::Utf16ToUtf8(wCloudSize, &cloudSizeUtf8);
	paf::string dstInfo = cloudDate + cloudSizeUtf8;
	paf::wstring wDstInfo;
	paf::common::Utf8ToUtf16(dstInfo, &wDstInfo, 0);
	param->dstDetail = wDstInfo;

	if (m_iconSurface.get() != NULL) {
		param->icon = m_iconSurface;
	} else {
		param->icon = m_plugin->GetTexture(paf::IDParam(0x414FAC00u));
	}

	param->showCheckBox = (m_itemCount > 1) ? 1 : 0;
	param->dialogType = 0;
	param->handler = new UploadPrepareConfirmHandler(this, &m_waitingDialog,
							 &m_dialogButton, &m_applyToAll);
}

int32_t PlusUploadPrepareJob::PromptOverwrites()
{
	bool applySameConflict = false;
	int32_t choiceSameConflict = 3;
	bool applyOlderConflict = false;
	int32_t choiceOlderConflict = 3;

	for (size_t i = 0; i < m_outUploadList->size(); ++i) {
		PlusUploadEntry *entry = static_cast<PlusUploadEntry *>((*m_outUploadList)[i]);
		if (entry->state == 1 && applySameConflict) {
			if (choiceSameConflict == 12)
				entry->state = 3;
		} else if (entry->state == 2 && applyOlderConflict) {
			if (choiceOlderConflict == 12)
				entry->state = 3;
		} else if (entry->state == 1 || entry->state == 2) {
			OverwriteConfirmDialogParam param;
			BuildOverwriteDialogParam(entry->titleId, entry->state, &param);
			m_waitingDialog = true;

			paf::thread::RMutex::main_thread_mutex.Lock();
			m_dialogId = gamedataOpenOverwriteConfirmDialog(&param);
			paf::thread::RMutex::main_thread_mutex.Unlock();

			while (m_waitingDialog)
				paf::thread::Sleep(100);

			if (entry->state == 1) {
				if (m_dialogButton == 12)
					entry->state = 3;
				if (m_applyToAll) {
					choiceSameConflict = m_dialogButton;
					applySameConflict = true;
				}
			}
			if (entry->state == 2) {
				if (m_dialogButton == 12)
					entry->state = 3;
				if (m_applyToAll) {
					choiceOlderConflict = m_dialogButton;
					applyOlderConflict = true;
				}
			}
		}
	}
	return 0;
}

int32_t PlusUploadPrepareJob::CleanWorkDir()
{
	paf::string workPath;
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int32_t ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;

	workPath = paf::string(userDir) + '/' + paf::string("savedata_plus") + '/' +
		   paf::string("work");

	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(workPath.c_str(), &st) == 0) {
		paf::Dir::RemoveRecursive(workPath.c_str());
		return ret;
	}
	return 0;
}

int32_t PlusUploadPrepareJob::Run()
{
	if (m_itemMap == NULL || m_outUploadList == NULL)
		return (int32_t)0x80104801;

	void *workBuf = operator new(0x8000);
	if (workBuf == NULL)
		return (int32_t)0x80104802;

	int32_t ret = plusInitializeServices(398, 0, 0);
	if (ret < 0) {
		operator delete(workBuf);
		return ret;
	}

	ret = plusRefreshServerListCache(NULL);
	plusTerminateServices(398);
	if (ret < 0) {
		operator delete(workBuf);
		return ret;
	}

	if (IsCanceled()) {
		operator delete(workBuf);
		return (int32_t)0x80104806;
	}

	CleanWorkDir();

	for (size_t i = 0; i < m_outUploadList->size(); ++i)
		operator delete((*m_outUploadList)[i]);
	m_outUploadList->clear();

	m_itemCount = 0;
	size_t idIdx = 0;
	int32_t existingCloudCount = 0;
	uint64_t totalUploadBytes = 0;

	for (int32_t slot = 0; slot < 1000; ++slot) {
		PlusUploadEntry *entry = static_cast<PlusUploadEntry *>(operator new(sizeof(PlusUploadEntry)));
		if (entry == NULL) {
			operator delete(workBuf);
			return (int32_t)0x80104802;
		}
		sce_paf_memset(entry, 0, sizeof(PlusUploadEntry));

		if (idIdx >= m_ids->size()) {
			entry->state = 3;
		} else {
			paf::map<paf::string, AppDataMapEntry>::iterator it =
				m_itemMap->find((*m_ids)[idIdx]);
			if (it != m_itemMap->end()) {
				sce_paf_strncpy(entry->saveDataDirName,
						it->second.saveDir.c_str(), 15);
				sce_paf_strncpy(entry->titleId, (*m_ids)[idIdx].c_str(), 15);
				entry->storageType = static_cast<int32_t>(it->second.locationType);
				entry->fileSize = static_cast<int64_t>(it->second.saveSize);
				totalUploadBytes += static_cast<uint64_t>(entry->fileSize);

				bool existsOnCloud = false;
				ret = plusCheckServerListHasTitle(entry->titleId, &existsOnCloud,
								  NULL);
				if (ret < 0) {
					operator delete(workBuf);
					return ret;
				}
				entry->state = existsOnCloud ? 1 : 0;
				++idIdx;
				++m_itemCount;

				if (existsOnCloud) {
					++existingCloudCount;
					char mountPoint[16];
					char shortTitleId[16];
					sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
					sce_paf_memset(shortTitleId, 0, sizeof(shortTitleId));
					sce_paf_strncpy(shortTitleId, entry->saveDataDirName, 9);

					AppInfoSClientG client;
					ret = client.Initialize();
					if (ret < 0) {
						operator delete(workBuf);
						return ret;
					}

					paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appMap(
						new paf::map<uint32_t, LsdbValue>());
					ret = gamedataGetAppInfo(entry->titleId, appMap);
					if (ret < 0) {
						operator delete(workBuf);
						return ret;
					}

					LsdbValue &pathVal = (*appMap)[0x9A9B3542u];
					const char *appPath =
						(pathVal.type == 1 && pathVal.text != NULL)
							? pathVal.text->c_str()
							: "";
					int32_t mountType = 3;
					if (sce_paf_strncmp(appPath, "gro0:",
							    sce_paf_strlen("gro0:")) == 0) {
						LsdbValue &attrVal = (*appMap)[0x19FAFFCFu];
						int64_t attr = (attrVal.type == 0) ? attrVal.integer
										   : 0;
						mountType = ((attr & 1) != 0) ? 2 : 1;
					}

					int32_t mntRet = _vshAppMgrCloudDataSrcMount(
						mountType, shortTitleId, mountPoint);
					if (mntRet < 0) {
						entry->state = (mntRet != (int32_t)0x80010013) ? 1
											       : 0;
						m_outUploadList->push_back(entry);
						continue;
					}

					int32_t cmpRet = plusCheckSavedataSlotBroken(
						mountPoint, static_cast<char *>(workBuf));
					entry->state = (cmpRet < 0) ? 2 : 1;
					sceAppMgrUmount(mountPoint);
				} else {
					entry->state = 0;
				}
			}
		}

		m_outUploadList->push_back(entry);
	}

	PlusServerListHeader cloudStatus;
	if (plusReadServerListHeader(&cloudStatus, NULL) >= 0 &&
	    static_cast<uint32_t>(cloudStatus.folderInfo.total + m_itemCount -
				  existingCloudCount) > 1000u) {
		operator delete(workBuf);
		return (int32_t)0x801048D3;
	}

	SceUInt64 maxQuota = 0;
	SceUInt64 usedQuota = 0;
	ret = plusGetServerStorageUsage(&maxQuota, &usedQuota, NULL);
	uint64_t freeQuota = static_cast<uint64_t>(maxQuota - usedQuota);
	if (ret >= 0) {
		if (m_itemCount != 1) {
			if (totalUploadBytes > freeQuota) {
				m_requiredSize = totalUploadBytes - freeQuota;
				operator delete(workBuf);
				return (int32_t)0x801048CE;
			}
		} else {
			const paf::string &singleId = (*m_ids)[0];
			uint64_t singleSize = 0;
			bool proceed = true;
			if (!singleId.empty()) {
				paf::map<paf::string, AppDataMapEntry>::iterator it =
					m_itemMap->find(singleId);
				if (it == m_itemMap->end())
					proceed = false;
				else
					singleSize = it->second.saveSize;
			}
			if (proceed) {
				SceNpUbsSaveDataEntry cloudMeta;
				if (plusFindServerListEntry(singleId.c_str(), &cloudMeta, NULL) >=
					    0 &&
				    cloudMeta.info.size + freeQuota < singleSize) {
					m_requiredSize =
						singleSize - (cloudMeta.info.size + freeQuota);
					operator delete(workBuf);
					return (int32_t)0x801048CE;
				}
			} else {
				operator delete(workBuf);
				return ret;
			}
		}
	}

	if (IsCanceled())
		ret = (int32_t)0x80104806;
	else
		PromptOverwrites();

	operator delete(workBuf);
	return ret;
}

void PlusUploadPrepareJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, 0, m_requiredSize, m_userData);
}
