#ifndef VSH_APP_GAME_GAMEDATA_JOBS_H
#define VSH_APP_GAME_GAMEDATA_JOBS_H

#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <job/job.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <graphics/surface/surface.h>
#include <math/math.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "host_export_view.h"

struct OverwriteConfirmDialogParam : public CommonGuiDialogParam {
	paf::intrusive_ptr<paf::graph::Surface> icon;
	void *extraObj;
	paf::wstring titleText;
	paf::intrusive_ptr<paf::graph::Surface> srcIcon;
	paf::wstring srcLabel;
	paf::wstring srcDetail;
	paf::intrusive_ptr<paf::graph::Surface> dstIcon;
	paf::wstring dstLabel;
	paf::wstring dstDetail;
	paf::wstring promptText;
	bool checkBoxState;
	int32_t showCheckBox;
	int32_t dialogType;
	CommonGuiDialogHandler *handler;
};

struct ItemErrorDialogParam : public CommonGuiDialogParam {
	ItemErrorDialogParam()
		: icon(),
		  title(),
		  header(),
		  message(),
		  contentType(0),
		  handler(NULL)
	{
	}

	paf::intrusive_ptr<paf::graph::Surface> icon;
	paf::wstring title;
	paf::wstring header;
	paf::wstring message;
	int32_t contentType;
	CommonGuiDialogHandler *handler;
};

int32_t gamedataOpenItemErrorDialog(ItemErrorDialogParam *param, bool isHost);
void gamedataCloseItemErrorDialog(int32_t dialogId);

int32_t gamedataOpenOverwriteConfirmDialog(OverwriteConfirmDialogParam *param);
void gamedataCloseOverwriteConfirmDialog(int32_t dialogId);
void gamedataGetOverwriteConfirmCheckState(int32_t dialogId, bool *outChecked);
void shellSizeText(paf::wstring *text, SceUInt64 size);

static inline paf::wstring gamedataFormatByteSize(uint64_t size)
{
	paf::wstring out;
	shellSizeText(&out, size);
	return out;
}

struct GameDataToastParam {
	typedef void (*CompleteCallback)(void *userData);

	GameDataToastParam()
		: plugin(NULL),
		  icon(),
		  style(8),
		  callback(NULL),
		  userData(NULL),
		  offset(0.0f, 0.0f, 0.0f, 0.5f)
	{
	}

	paf::Plugin *plugin;
	paf::intrusive_ptr<paf::graph::Surface> icon;
	int32_t style;
	CompleteCallback callback;
	void *userData;
	paf::math::v4 offset;
};

/* Cross-TU helper functions (implemented in Waves 10-16) */
void gamedataShowToastNotification(GameDataToastParam *param);
int32_t gamedataGetHostDirection(void);
bool gamedataIsHostTransferCanceled(void);
bool gamedataIsMiniSettingsMode(void);
bool gamedataIsHostTransferMode(void);
bool gamedataIsHostUsbMode(void);
bool gamedataCheckBatteryForTransfer(void);
int32_t gamedataMtpGetDeviceType(int32_t *outType, int32_t arg);
bool gamedataMtpIsConnected(void);
void gamedataFormatErrorMessage(paf::Plugin *plugin, int32_t errorCode, uint64_t requiredSize,
				int32_t category, int32_t opType, paf::IDParam *defaultMsgId,
				paf::wstring *outText, bool *outUseMsgDialog);
void gamedataGetTransferProgress(void *job, uint64_t *outTotalCount, uint64_t *outCurCount,
				 float *outTotalPercent, uint64_t *outTransferredBytes,
				 uint64_t *outTotalBytes, uint64_t *outCurItemSize,
				 uint64_t *outCompletedBytes, float *outCurItemPercent);
int32_t gamedataGetBackupStage(void);
bool gamedataIsPromoting(void);
uint64_t gamedataGetBackupPauseDuration(void);
void gamedataGetBackupProgress(void *job, uint64_t *outCurBytes, uint64_t *outTotalBytes,
			       float *outPercent, paf::wstring *outItemName);
int32_t gamedataGetBackupState(void *job);
bool gamedataIsBackupPreparing(void *job);
int32_t plusGetTelephonyDataUsage(uint64_t *outUsage);
int32_t plusResetTelephonyDataUsage(void);
int32_t gamedataCalcAppSize(const char *titleId, uint64_t *outSize, bool includeAddcont,
			    bool includeSave, int32_t (*cancelCb)(void *), void *userData);
int32_t gamedataMtpGetObjectInfo(int32_t storageType, const char *path, uint32_t pathLen,
				 MtpObjectInfo *outInfo);
int32_t gamedataMtpReadObject(uint32_t handle, uint64_t offset, uint32_t size, void *buf);
int32_t gamedataMtpGetThumb(uint32_t handle, void *buf, uint32_t *inOutSize);
int32_t gamedataMtpGetObjectSize(int32_t storageType, uint32_t handle, uint64_t *outSize);
int32_t gamedataVmcReadIcon(void *vmcHandle, const char *saveName, void *buf, uint32_t size);
int32_t gamedataVmcGetEntryCount(void *vmcHandle, uint32_t *outMax, uint32_t *outCount);
int32_t gamedataVmcGetEntries(void *vmcHandle, void *outEntries);
int32_t gamedataDecodePs1Icon(void *outHeader, void *outRgba, const void *srcData);
void gamedataGetCurrentItemName(paf::wstring *outName);
void gamedataCancelCurrentOp(void);
void gamedataSetCancelRequested(void);
void gamedataResetTransferOp(void);

struct HostTransferRetryItem {
	HostTransferRetryItem() : fieldA(0), fieldB(0), fieldC(0) {}

	int32_t fieldA;
	int32_t fieldB;
	int32_t fieldC;
	paf::string contentId;
};
typedef char HostTransferRetryItemSize[sizeof(HostTransferRetryItem) == 0x18 ? 1 : -1];

struct HostTransferResultItem {
	HostTransferResultItem() : itemType(0), errorCode(0), flags(0), requiredSize(0) {}

	int32_t itemType;
	paf::string contentId;
	int32_t errorCode;
	int32_t flags;
	uint64_t requiredSize;
};
typedef char HostTransferResultItemSize[sizeof(HostTransferResultItem) == 0x20 ? 1 : -1];

struct HostTransferProgressSnapshot {
	HostTransferProgressSnapshot()
		: statusType(0), padding(0), remainingBytes(0),
		  reserved(0), percent(0), currentCount(0), totalCount(0), errorCode(0)
	{
	}

	uint32_t statusType;
	uint32_t padding;
	uint64_t remainingBytes;
	int32_t reserved;
	paf::string titleId;
	uint32_t percent;
	uint32_t currentCount;
	uint32_t totalCount;
	uint32_t errorCode;
};
typedef char HostTransferProgressSnapshotSize[sizeof(HostTransferProgressSnapshot) == 0x30 ? 1 : -1];

class PlusAutoUploadPrepareJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, const paf::vector<paf::string> *ids,
				     void *userData);

	PlusAutoUploadPrepareJob(paf::vector<paf::string> *plusEntries,
				 paf::vector<paf::string> *selectedIds,
				 paf::map<paf::string, AppDataMapEntry> *itemMap,
				 DoneCallback cb, void *userData);
	virtual ~PlusAutoUploadPrepareJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	DoneCallback m_callback;
	paf::vector<paf::string> *m_plusEntries;
	paf::vector<paf::string> *m_selectedIds;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
	void *m_userData;
};
typedef char PlusAutoUploadPrepareJobSize[sizeof(PlusAutoUploadPrepareJob) == 0x30 ? 1 : -1];

struct PlusUploadEntry {
	char saveDataDirName[16];
	char titleId[16];
	int32_t state;
	int32_t storageType;
	int64_t fileSize;
};
typedef char PlusUploadEntrySize[sizeof(PlusUploadEntry) == 0x30 ? 1 : -1];

class PlusUploadPrepareJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     void *userData);

	PlusUploadPrepareJob(paf::Plugin *plugin, paf::vector<paf::string> *ids,
			     paf::map<paf::string, AppDataMapEntry> *itemMap,
			     paf::vector<void *> *outUploadList,
			     DoneCallback cb, void *userData);
	virtual ~PlusUploadPrepareJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	void LoadItemDisplayInfo(const char *titleId, paf::string *outTitle,
				 paf::string *outDate, uint64_t *outSize,
				 paf::intrusive_ptr<paf::graph::Surface> *outIcon);
	void BuildOverwriteDialogParam(const char *titleId, int32_t conflictType, void *outParam);
	int32_t PromptOverwrites();
	int32_t CleanWorkDir();

	paf::Plugin *m_plugin;
	paf::intrusive_ptr<paf::graph::Surface> m_iconSurface;
	void *m_userData;
	paf::vector<paf::string> *m_ids;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
	paf::vector<void *> *m_outUploadList;
	DoneCallback m_callback;
	bool m_waitingDialog;
	int32_t m_dialogId;
	int32_t m_dialogButton;
	bool m_applyToAll;
	uint64_t m_requiredSize;
	int32_t m_itemCount;
};
typedef char PlusUploadPrepareJobSize[sizeof(PlusUploadPrepareJob) == 0x58 ? 1 : -1];

struct PlusDownloadEntry {
	char saveDataDirName[16];
	char titleId[16];
	int32_t state;
	int32_t reserved;
	uint64_t fileSize;
};
typedef char PlusDownloadEntrySize[sizeof(PlusDownloadEntry) == 0x30 ? 1 : -1];

class PlusDownloadPrepareJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     void *userData);

	PlusDownloadPrepareJob(paf::Plugin *plugin, paf::vector<paf::string> *ids,
			       paf::map<paf::string, AppDataMapEntry> *itemMap,
			       paf::vector<PlusDownloadEntry *> *outDownloadList,
			       DoneCallback cb, void *userData);
	virtual ~PlusDownloadPrepareJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	void LoadCloudItemInfo(const char *titleId, paf::string *outDate, uint64_t *outSize,
			       paf::intrusive_ptr<paf::graph::Surface> *outIcon);
	void BuildOverwriteDialogParam(const char *titleId, int32_t conflictType, void *outParam);
	int32_t PromptOverwrites();

	paf::Plugin *m_plugin;
	paf::intrusive_ptr<paf::graph::Surface> m_iconSurface;
	void *m_userData;
	paf::vector<paf::string> *m_ids;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
	paf::vector<PlusDownloadEntry *> *m_outDownloadList;
	DoneCallback m_callback;
	bool m_waitingDialog;
	int32_t m_dialogId;
	int32_t m_dialogButton;
	bool m_applyToAll;
	uint64_t m_requiredSize;
	int32_t m_itemCount;
};
typedef char PlusDownloadPrepareJobSize[sizeof(PlusDownloadPrepareJob) == 0x58 ? 1 : -1];

class PlusDeleteJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	PlusDeleteJob(paf::vector<paf::string> *ids, DoneCallback cb, void *userData);
	virtual ~PlusDeleteJob() {}
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	paf::vector<paf::string> *m_ids;
	void *m_userData;
	DoneCallback m_callback;
};
typedef char PlusDeleteJobSize[sizeof(PlusDeleteJob) == 0x28 ? 1 : -1];

class HostPrecheckJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     uint64_t totalSize, paf::vector<HostBackupItem> *backupList,
				     paf::vector<TransferCopyItem> *overwriteList,
				     void *userData);

	HostPrecheckJob(DoneCallback cb, int32_t category, paf::vector<paf::string> *ids,
			bool flag, void *userData);
	HostPrecheckJob(DoneCallback cb, int32_t category, paf::vector<HostBackupItem> *items,
			const void *vmcParam, paf::string *titleId, void *userData);
	HostPrecheckJob(DoneCallback cb, int32_t category,
			paf::vector<HostImportSelectedItem> *items,
			paf::string *titleId, bool flag, void *userData);
	virtual ~HostPrecheckJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void GetOverwriteList(paf::vector<TransferCopyItem> *outList);
	void GetCopyList(paf::vector<paf::string> *outList);
	void GetImportList(paf::vector<HostImportSelectedItem> *outList);
	void GetVmcList(paf::vector<HostBackupItem> *outList);
	uint64_t GetTotalSize();
	int32_t GetItemCount();
	int32_t GetErrorCode();

	uint32_t m_state[17];
};

class HostTransferJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     const paf::vector<TransferCopyItem> &overwriteItems,
				     void *userData);
	typedef void (*TransferDoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
					     paf::vector<TransferCopyItem> *overwriteItems,
					     void *userData);

	HostTransferJob(DoneCallback cb, int32_t category, paf::vector<paf::string> ids,
			bool isDelete, uint64_t totalSize, void *userData);
	HostTransferJob(DoneCallback cb, int32_t category,
			paf::vector<HostImportSelectedItem> items,
			paf::string titleId, uint64_t totalSize, void *userData);
	HostTransferJob(DoneCallback cb, int32_t category, paf::vector<HostBackupItem> items,
			const void *vmcParam, paf::string titleId, uint64_t totalSize,
			void *userData);
	HostTransferJob(TransferDoneCallback cb, int32_t *mode,
			paf::vector<HostImportSelectedItem> *items,
			int32_t *category, bool *hasError, paf::string *titleId,
			void *userData);
	virtual ~HostTransferJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	bool IsTransferStarted() const { return m_transferStarted; }
	void GetProgressSnapshot(HostTransferProgressSnapshot *outSnapshot);

	uint32_t m_preState[7];
	uint64_t m_progressBytes0;
	uint32_t m_midState[4];
	uint64_t m_progressBytes1;
	bool m_transferStarted;
	uint32_t m_transferCount0;
	uint32_t m_transferCount1;
	uint32_t m_postState[33];
	paf::vector<uint32_t> m_copiedIds;
	paf::vector<HostTransferRetryItem> m_retryItems;
	uint32_t m_tailState[10];
};
typedef char HostTransferJobSize[sizeof(HostTransferJob) == 0x130 ? 1 : -1];

class HostDeleteJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, int32_t statusCode,
				     int32_t errorFlags, int32_t extraFlags, void *userData);

	HostDeleteJob(DoneCallback cb, int32_t category, paf::vector<paf::string> ids,
		      void *userData);
	HostDeleteJob(DoneCallback cb, int32_t category,
		      paf::vector<HostImportSelectedItem> items, paf::string titleId,
		      void *userData);
	HostDeleteJob(DoneCallback cb, int32_t category, paf::vector<HostBackupItem> items,
		      const void *vmcParam, paf::string titleId, void *userData);
	virtual ~HostDeleteJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	uint32_t m_state[25];
};

class PlusCheckAuthJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	PlusCheckAuthJob(DoneCallback cb, void *userData);
	virtual ~PlusCheckAuthJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	void *m_userData;
	DoneCallback m_callback;
	int32_t m_socket;
};
typedef char PlusCheckAuthJobSize[sizeof(PlusCheckAuthJob) == 0x28 ? 1 : -1];

class CalcSizeJob : public paf::job::JobItem {
public:
	typedef void (*Callback)(int32_t result, uint64_t totalSize, void *userData);

	CalcSizeJob(Callback cb, int32_t category,
		    paf::map<paf::string, AppDataMapEntry> *itemMap,
		    paf::vector<paf::string> *selectedIds, void *userData);
	virtual ~CalcSizeJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	paf::vector<paf::string> *m_selectedIds;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
	int32_t m_category;
	uint64_t m_totalSize;
	void *m_userData;
	Callback m_callback;
};
typedef char CalcSizeJobSize[sizeof(CalcSizeJob) == 0x38 ? 1 : -1];

#include <vsh/app/shell/src/patch_chk_plugin/game_update.h>

class HostExportInitJob : public paf::job::JobItem {
public:
	typedef void (*Callback)(int32_t result, bool isInitial, void *userData);

	HostExportInitJob(Callback cb, bool isInitial, void *userData);
	virtual ~HostExportInitJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	void *m_userData;
	Callback m_callback;
	bool m_isInitial;
};
typedef char HostExportInitJobSize[sizeof(HostExportInitJob) == 0x28 ? 1 : -1];

struct SharedDirRefCount {
	int32_t addcontCount;
	int32_t savedataCount;
};

struct SpecialAppRef {
	int32_t count;
	paf::string titleId;
};

class HostConfirmSizeJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t totalSize,
				     void *userData);

	HostConfirmSizeJob(DoneCallback cb, int32_t category, const paf::vector<paf::string> *ids,
			   void *userData);
	virtual ~HostConfirmSizeJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void ResolveBaseDir(int32_t category, paf::string *outBaseDir);
	void MapCategory(int32_t category, int32_t *outMapped);
	int32_t CalcSingleItemSize(const paf::string &path, const paf::string &id, uint64_t *outSize);
	int32_t CollectSharedDirs(paf::map<paf::string, SharedDirRefCount> *sharedDirs,
				  SpecialAppRef *specialSysRef, SpecialAppRef *specialUpdateRef);
	int32_t SubtractRemainingAppRefs(paf::map<paf::string, SharedDirRefCount> *sharedDirs,
					 SpecialAppRef *specialSysRef,
					 SpecialAppRef *specialUpdateRef);
	int32_t CalcUnreferencedSharedSize(paf::map<paf::string, SharedDirRefCount> *sharedDirs,
					   SpecialAppRef *specialSysRef,
					   SpecialAppRef *specialUpdateRef,
					   uint64_t *outSize);

	DoneCallback m_callback;
	void *m_userData;
	int32_t m_mappedCategory;
	paf::string m_baseDir;
	paf::vector<paf::string> m_ids;
	uint64_t m_totalSize;
};
typedef char HostConfirmSizeJobSize[sizeof(HostConfirmSizeJob) == 0x50 ? 1 : -1];

struct PatchCheckTarget {
	uint32_t contentType;
	uint32_t category;
	uint32_t itemId;
	paf::string titleId;
};
typedef char PatchCheckTargetSize[sizeof(PatchCheckTarget) == 0x18 ? 1 : -1];

struct PatchCheckEntry {
	uint32_t itemId;
	char titleId[16];
	uint32_t packageIndex;
	int32_t status;
	uint32_t reserved;
	SceGameUpdatePackageInfo packageInfo;
};
typedef char PatchCheckEntrySize[sizeof(PatchCheckEntry) == 0x150 ? 1 : -1];

class CheckPatchJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t shortageSize,
				     uint64_t totalPatchSize,
				     paf::vector<PatchCheckEntry> *patchEntries,
				     paf::vector<TransferCopyItem> *overwriteList,
				     void *userData);

	CheckPatchJob(DoneCallback cb, const paf::vector<HostImportSelectedItem> *items,
		      void *userData);
	virtual ~CheckPatchJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	int32_t CheckPromoterAppList(const paf::string &titleId);
	int32_t CheckTitleExist(const paf::string &titleId, uint32_t itemId, uint32_t category);
	int32_t QueryPatchForTarget(const PatchCheckTarget &target, uint32_t swVerHi,
				    uint32_t swVerLo, int32_t licenseStatus, bool doNetworkCheck);
	int32_t CollectPatchTargets(const paf::string &contentId, uint32_t itemId,
				    uint32_t contentType, uint32_t category,
				    paf::vector<PatchCheckTarget> *outTargets);
	void ReorderAddcontItems();

	DoneCallback m_callback;
	void *m_userData;
	paf::vector<HostImportSelectedItem> m_items;
	paf::vector<TransferCopyItem> m_overwriteList;
	paf::vector<PatchCheckEntry> m_patchEntries;
	uint64_t m_shortageSize;
	int32_t m_httpCtx;
	uint64_t m_totalPatchSize;
};
typedef char CheckPatchJobSize[sizeof(CheckPatchJob) == 0x70 ? 1 : -1];

/* Cross-TU Job & Controller classes (full layouts filled in Waves 10-16) */
class PlusFinalizeJob : public paf::job::JobItem {
public:
	PlusFinalizeJob(paf::vector<void *> *uploadList,
			paf::vector<PlusDownloadEntry *> *downloadList);
	virtual ~PlusFinalizeJob();
	void ClearLists();
	virtual int32_t Run();
	virtual void Finish(int result);

	paf::vector<void *> *m_uploadList;
	paf::vector<PlusDownloadEntry *> *m_downloadList;
};

class PlusOverwriteCheckJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t status, const paf::vector<PlusOverwriteItem> &items,
				     void *userData);

	PlusOverwriteCheckJob(paf::Plugin *plugin, paf::vector<void *> *uploadList,
			      int32_t category, DoneCallback cb, void *userData);
	virtual ~PlusOverwriteCheckJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	void UpdateProgressBar();
	void UpdateEtaAndProgress(int64_t extraBytes);
	void OnUploadProgress(uint64_t transferred, uint64_t total);
	void OnArchiveProgress(uint64_t processed, uint64_t total);
	void AdvanceCompletedItem(PlusUploadEntry *const *it);
	int32_t LoadTitleIcon(const char *titleId, paf::intrusive_ptr<paf::graph::Surface> *outIcon);
	void OpenProgressDialog(int32_t itemCount);

	static void StaticUploadProgressCb(uint64_t transferred, uint64_t total, void *userData);
	static void StaticArchiveProgressCb(uint64_t processed, uint64_t total, void *userData);

	int32_t m_category;
	paf::Plugin *m_plugin;
	paf::vector<void *> *m_uploadList;
	void *m_userData;
	DoneCallback m_callback;
	paf::vector<PlusOverwriteItem> m_errorItems;
	bool m_cancelRequested;
	int32_t m_progressDialogId;
	int32_t m_confirmDialogId;
	int32_t m_currentItemIndex;
	int32_t m_phaseIndex;
	int32_t m_totalItemCount;
	int64_t m_totalWorkBytes;
	int64_t m_completedWorkBytes;
	int64_t m_archiveTotalBytes;
	int64_t m_archiveDoneBytes;
	int64_t m_uploadTotalBytes;
	int64_t m_uploadDoneBytes;
	int64_t m_currentItemTotal;
	int64_t m_currentArchiveEstimate;
	int64_t m_currentUploadEstimate;
	bool m_uploadFinished;
	uint64_t m_lastProgressTick;
	uint64_t m_lastEtaTick;
	int64_t m_archiveBytesAccum;
	int64_t m_archiveTimeAccum;
	int64_t m_uploadBytesAccum;
	int64_t m_uploadTimeAccum;
	int64_t m_curArchiveBytes;
	int64_t m_curArchiveTime;
	int64_t m_curUploadBytes;
	int64_t m_curUploadTime;
	int64_t m_barCurArchiveTotal;
	int64_t m_barCurArchiveDone;
	int64_t m_barCurUploadTotal;
	int64_t m_barCurUploadDone;
};
typedef char PlusOverwriteCheckJobSize[sizeof(PlusOverwriteCheckJob) == 0x118 ? 1 : -1];

class PlusDownloadOverwriteCheckJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t status, const paf::vector<PlusOverwriteItem> &items,
				     void *userData);

	PlusDownloadOverwriteCheckJob(paf::Plugin *plugin,
				      paf::vector<PlusDownloadEntry *> *downloadList,
				      paf::map<paf::string, AppDataMapEntry> *itemMap,
				      DoneCallback cb, void *userData);
	virtual ~PlusDownloadOverwriteCheckJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int result);

	void UpdateProgressBar();
	void UpdateRemainingTime(int64_t extraBytes);
	void OnDownloadProgress(uint64_t transferred, uint64_t total);
	int32_t CheckAppRunning(const char *titleId, bool *outHasMatch);
	int32_t LoadIconSurface(const char *titleId,
				paf::intrusive_ptr<paf::graph::Surface> *outIcon);
	void OpenProgressDialog(const char *titleId,
				paf::intrusive_ptr<paf::graph::Surface> icon,
				int32_t curIndex, int32_t totalCount);

	static void ExtractProgressCb(uint64_t extracted, uint64_t total, void *userData);
	static void DownloadProgressCb(uint64_t transferred, uint64_t total, void *userData);

	paf::Plugin *m_plugin;
	paf::vector<PlusDownloadEntry *> *m_downloadList;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
	void *m_userData;
	DoneCallback m_callback;
	paf::vector<PlusOverwriteItem> m_errors;
	bool m_cancelRequested;
	int32_t m_progressDialogId;
	int32_t m_confirmDialogId;
	int64_t m_totalWorkBytes;
	int64_t m_completedWorkBytes;
	int64_t m_currentItemTotal;
	bool m_downloadFinished;
	uint64_t m_lastProgressTick;
	uint64_t m_lastEtaTick;
	int64_t m_downloadBytesAccum;
	int64_t m_downloadTimeAccum;
	int64_t m_curDownloadBytes;
	int64_t m_curDownloadTime;
	int64_t m_extractBytesAccum;
	int64_t m_extractTimeAccum;
	int64_t m_curExtractBytes;
	int64_t m_curExtractTime;
	int64_t m_barCurDownloadTotal;
	int64_t m_barCurDownloadDone;
	int64_t m_barCurExtractTotal;
	int64_t m_barCurExtractDone;
};
typedef char PlusDownloadOverwriteCheckJobSize[sizeof(PlusDownloadOverwriteCheckJob) == 0xE0 ? 1 : -1];

struct Ps1VmcTargetInfo {
	int32_t storageType;
	uint32_t reserved;
	uint64_t freeSpace;
};
typedef char Ps1VmcTargetInfoSize[sizeof(Ps1VmcTargetInfo) == 0x10 ? 1 : -1];

class PlusTransferExecJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	PlusTransferExecJob(DoneCallback cb, int32_t category,
			    const paf::vector<PlusOverwriteItem> *items, void *userData);
	virtual ~PlusTransferExecJob() {}
	virtual int32_t Run();
	virtual void Finish(int result);

	int32_t ShowItemErrorDialog(PlusOverwriteItem item);
	void ShowSummaryDialog();
	static void OnSummaryDialogClose(SceInt32 dialogId, SceInt32 button, void *userData);

	DoneCallback m_callback;
	int32_t m_category;
	paf::vector<PlusOverwriteItem> m_items;
	void *m_userData;
	GameDataItemInfo m_itemInfo;
	bool m_waitingDialog;
	int32_t m_dialogId;
	bool m_hasAuthError;
};
typedef char PlusTransferExecJobSize[sizeof(PlusTransferExecJob) == 0x70 ? 1 : -1];

class HostTransferExecJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	HostTransferExecJob(DoneCallback cb, int32_t category, const paf::string *titleId,
			    const paf::vector<TransferCopyItem> *items, void *userData);
	virtual ~HostTransferExecJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	static void MapCopyErrorToMsgId(int32_t errorCode, paf::IDParam *outMsgId,
					bool *outUseSysError);
	int32_t ShowItemErrorDialog(TransferCopyItem item);
	void ShowSummaryDialog();
	static void OnSummaryDialogClose(SceInt32 dialogId, SceInt32 button, void *userData);

	DoneCallback m_callback;
	int32_t m_category;
	paf::vector<TransferCopyItem> m_items;
	void *m_userData;
	GameDataItemInfo m_itemInfo;
	bool m_waitingDialog;
	int32_t m_dialogId;
	paf::string m_titleId;
};
typedef char HostTransferExecJobSize[sizeof(HostTransferExecJob) == 0x78 ? 1 : -1];

class HostConfirmCtrl {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	HostConfirmCtrl(paf::Plugin *plugin, const paf::string &title, int32_t mode,
			DoneCallback cb, void *userData);
	~HostConfirmCtrl();
	void Open();

	uint32_t m_state[16];
};

class HostAuthConfirmCtrl {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	HostAuthConfirmCtrl();
	~HostAuthConfirmCtrl();
	__attribute__((noinline)) void StartSysupchk();
	int32_t Open(int32_t mode, int32_t type, DoneCallback cb, void *userData);
	static void OnUnloadDone(void *userData);
	static void OnSysupchkFinish(int32_t status, void *userData);

	int32_t m_mode;
	int32_t m_type;
	int32_t m_result;
	DoneCallback m_callback;
	void *m_userData;
};
typedef char HostAuthConfirmCtrlSize[sizeof(HostAuthConfirmCtrl) == 0x14 ? 1 : -1];

class HostBackupCopyJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     paf::vector<uint32_t> *copiedIds,
				     paf::vector<TransferCopyItem> *overwriteList,
				     void *userData);

	HostBackupCopyJob(DoneCallback cb, paf::vector<HostBackupItem> *backupList,
			  uint64_t totalSize, void *userData);
	virtual ~HostBackupCopyJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	uint32_t m_state[25];
};
typedef char HostBackupCopyJobSize[sizeof(HostBackupCopyJob) == 0x80 ? 1 : -1];

class HostPostInstallJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     uint64_t totalSize, paf::vector<PatchCheckEntry> *restoreList,
				     paf::vector<HostTransferResultItem> *resultList,
				     void *userData);

	HostPostInstallJob(DoneCallback cb, paf::vector<HostTransferResultItem> *resultList,
			   paf::vector<HostTransferRetryItem> retryList, void *userData);
	virtual ~HostPostInstallJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	int32_t QueryDelayPatch(const PatchCheckTarget *target, uint32_t swVerHi,
				uint32_t swVerLo, int32_t pspSwVer,
				paf::vector<PatchCheckEntry> *outEntries);

	DoneCallback m_callback;
	void *m_userData;
	paf::vector<HostTransferRetryItem> m_retryItems;
	paf::vector<PatchCheckEntry> m_patchEntries;
	paf::vector<HostTransferResultItem> m_results;
	uint64_t m_requiredSize;
	uint64_t m_totalPatchSize;
};
typedef char HostPostInstallJobSize[sizeof(HostPostInstallJob) == 0x68 ? 1 : -1];

class HostRestoreJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     paf::vector<PatchCheckEntry> *finalizeList,
				     paf::vector<HostTransferResultItem> *resultList,
				     void *userData);

	HostRestoreJob(DoneCallback cb, paf::vector<HostTransferResultItem> *resultList,
		       paf::vector<PatchCheckEntry> *restoreList, uint64_t totalSize,
		       void *userData);
	virtual ~HostRestoreJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void GetProgress(int32_t unused1, int32_t unused2, float *outPercent,
			 uint64_t *outTransferred, uint64_t *outTotal);
	void GetCurrentTitle(paf::wstring *outTitle);

	DoneCallback m_callback;
	void *m_userData;
	paf::vector<PatchCheckEntry> m_patchEntries;
	paf::vector<HostTransferResultItem> m_results;
	int32_t m_status;
	bool m_isRunning;
	uint64_t m_totalSize;
	uint64_t m_completedBytes;
	paf::wstring m_currentTitle;
	bool m_progressLocked;
	float m_cachedPercent;
	uint64_t m_cachedTransferred;
	uint64_t m_cachedItemSize;
	uint64_t m_cachedCompleted;
	paf::wstring m_cachedTitle;
};
typedef char HostRestoreJobSize[sizeof(HostRestoreJob) == 0xA0 ? 1 : -1];

class HostFinalizeJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     paf::vector<HostTransferResultItem> *resultList,
				     void *userData);

	HostFinalizeJob(DoneCallback cb, paf::vector<HostTransferResultItem> *resultList,
			paf::vector<PatchCheckEntry> *finalizeList, void *userData);
	virtual ~HostFinalizeJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	DoneCallback m_callback;
	void *m_userData;
	paf::vector<PatchCheckEntry> m_patchEntries;
	paf::vector<HostTransferResultItem> m_results;
	uint64_t m_requiredSize;
};
typedef char HostFinalizeJobSize[sizeof(HostFinalizeJob) == 0x50 ? 1 : -1];

class HostTransferExecJob2 : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, void *userData);

	HostTransferExecJob2(DoneCallback cb, int32_t category, const paf::string *titleId,
			     const paf::vector<HostTransferResultItem> *items, void *userData);
	virtual ~HostTransferExecJob2();
	virtual int32_t Run();
	virtual void Finish(int result);

	int32_t ShowItemErrorDialog(HostTransferResultItem item);
	int32_t ShowPatchErrorDialog(HostTransferResultItem item);
	int32_t ShowGeneralErrorDialog(HostTransferResultItem item);
	void ShowSummaryDialog();
	static void OnSummaryDialogClose(SceInt32 dialogId, SceInt32 button, void *userData);

	DoneCallback m_callback;
	int32_t m_category;
	paf::vector<HostTransferResultItem> m_items;
	void *m_userData;
	GameDataItemInfo m_itemInfo;
	bool m_waitingDialog;
	int32_t m_dialogId;
	paf::string m_titleId;
};
typedef char HostTransferExecJob2Size[sizeof(HostTransferExecJob2) == 0x78 ? 1 : -1];

class HostTransferRetryJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, uint64_t requiredSize,
				     paf::vector<TransferCopyItem> errorItems,
				     void *userData);

	HostTransferRetryJob(DoneCallback cb, void *userData, int32_t mediaType, bool isOverwrite,
			     const paf::vector<HostImportSelectedItem> *items,
			     const paf::string *destPath,
			     const paf::vector<TransferCopyItem> *errorItems);
	HostTransferRetryJob(DoneCallback cb, void *userData, int32_t mediaType, bool isOverwrite,
			     const paf::vector<paf::string> *ids,
			     const paf::vector<TransferCopyItem> *errorItems);
	HostTransferRetryJob(DoneCallback cb, void *userData,
			     const paf::vector<HostBackupItem> *items,
			     const Ps1VmcTargetInfo *targetInfo, const paf::string *destPath,
			     const paf::vector<TransferCopyItem> *errorItems);
	virtual ~HostTransferRetryJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void SetProgressSnapshot(const HostTransferProgressSnapshot &snapshot);
	int32_t FindItemError(uint32_t index, int32_t *outError);
	int32_t FillBgCopyItem(uint32_t index, void *outItem);
	static int32_t HostTypeToBgType(int32_t hostType);
	int32_t WriteBgCopyHeader();
	static int32_t IsCanceledCb(void *userData);

	DoneCallback m_callback;
	void *m_userData;
	int32_t m_mode;
	int32_t m_hostType;
	bool m_isOverwrite;
	paf::vector<HostImportSelectedItem> m_hostItems;
	paf::vector<paf::string> m_localIds;
	paf::vector<HostBackupItem> m_vmcItems;
	Ps1VmcTargetInfo m_targetInfo;
	paf::string m_destPath;
	paf::vector<TransferCopyItem> m_errorItems;
	uint64_t m_requiredSize;
	HostTransferProgressSnapshot m_sessionInfo;
	uint32_t m_transferCount0;
	uint32_t m_transferCount1;
	uint64_t m_progressBytes0;
	uint64_t m_progressBytes1;
};
typedef char HostTransferRetryJobSize[sizeof(HostTransferRetryJob) == 0xE0 ? 1 : -1];

class OperateContentsJobBase : public paf::job::JobItem {
public:
	OperateContentsJobBase(const char *jobName, uint32_t totalCount, int32_t category);
	virtual ~OperateContentsJobBase();
	virtual int32_t Run() = 0;
	virtual void Finish(int result) = 0;

	void GetProgressSnapshot(HostTransferProgressSnapshot *outSnapshot);
	void GetProgress(uint64_t *outTotalCount, uint64_t *outCurCount,
			 float *outTotalPercent, uint64_t *outTransferredBytes,
			 uint64_t *outTotalBytes, uint64_t *outCurItemSize,
			 uint64_t *outCompletedBytes, float *outCurItemPercent);
	void SetOverwriteList(const paf::vector<TransferCopyItem> &list);
	void RecordTransferComplete();
	void SetTransferStarted(bool started);

	int32_t m_category;
	uint64_t m_totalCount;
	uint64_t m_currentCount;
	float m_currentItemPercent;
	uint64_t m_totalBytes;
	uint64_t m_completedBytes;
	uint64_t m_currentItemSize;
	uint64_t m_transferredBytes;
	bool m_isPaused;
	bool m_isDisconnected;
	uint32_t m_processedCount;
	int32_t m_lastTransferError;
	paf::string m_currentItemName;
	uint64_t m_remainingBytes;
	float m_totalPercent;
	uint32_t m_errorCode;
	paf::vector<TransferCopyItem> m_overwriteList;
	bool m_transferStarted;
};
typedef char OperateContentsJobBaseSize[sizeof(OperateContentsJobBase) == 0x98 ? 1 : -1];

class OperateContentsJob : public OperateContentsJobBase {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     paf::vector<TransferCopyItem> *overwriteList,
				     void *userData);

	OperateContentsJob(DoneCallback cb, int32_t *mode,
			   const paf::vector<paf::string> *ids,
			   int32_t *category, bool *isOverwrite, void *userData);
	virtual ~OperateContentsJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	DoneCallback m_callback;
	void *m_userData;
	paf::vector<paf::string> m_ids;
	int32_t m_mode;
	GameDataItemInfo m_itemInfo;
	HostExportDetailHeader m_detailHeader;
	uint64_t m_requiredSize;
	int32_t m_dialogId;
	uint32_t m_dialogFlags;
	bool m_confirmPending;
	bool m_confirmAccepted;
	paf::string m_extraStr;
	bool m_isOverwrite;
	bool m_isSkipPrompt;
};
typedef char OperateContentsJobSize[sizeof(OperateContentsJob) == 0x160 ? 1 : -1];

class GameDataLicenseInfo {
public:
	GameDataLicenseInfo();
	virtual ~GameDataLicenseInfo();
	void Reset();

	int32_t LoadRifFile(const paf::string &rifPath, uint64_t *outAccountId,
			    uint64_t *outStartTick, uint64_t *outEndTick,
			    uint32_t *outSkuFlags, int32_t *outContentSize,
			    paf::rtc::DateTime *outMtime);
	int32_t Load(const paf::string &contentPath, const uint64_t *accountId);
	int32_t CheckNotRequired(const paf::string &contentPath);
#ifdef FW_TYPE_TOOL
	int32_t CheckToolRifPresent(const paf::string &contentPath);
	int32_t LoadToolRifInfo(const paf::string &contentPath);
#endif

	uint64_t m_accountId;
	uint64_t m_startTick;
	uint64_t m_endTick;
	int32_t m_contentSize;
	paf::rtc::DateTime m_purchaseDate;
	bool m_isValid;
	int32_t m_lastError;
};
typedef char GameDataLicenseInfoSize[sizeof(GameDataLicenseInfo) == 0x40 ? 1 : -1];

class GetContentInfoSourceJob : public paf::job::JobItem {
public:
	typedef void (*Callback)(int32_t result, int32_t detailType,
				 const HostExportDetailHeader *header,
				 const paf::vector<HostExportDetailSubItem> &subItems,
				 const HostExportDetailStatus *status,
				 void *userData);

	GetContentInfoSourceJob(paf::Plugin *plugin, Callback cb, int32_t category,
				const char *contentId, void *userData,
				bool isPs1OrPsp, bool isImport);
	virtual ~GetContentInfoSourceJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void SetSubContentIds(const paf::vector<paf::string> *ids);

	int32_t QueryLicenseInfo(const char *contentId, HostExportDetailSubItem *outItem);
	__attribute__((noinline)) void FillDefaultLicenseStrings(HostExportDetailSubItem *outItem);
	int32_t QuerySubItem(const char *subContentId);
	int32_t SortSubContentIds(const paf::vector<paf::string> *inIds,
				  paf::vector<paf::string> *outIds);
	int32_t QueryUpdateStatus();
	int32_t QueryExtraAppInfo(paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *appInfo);
	__attribute__((noinline)) int32_t FormatVersionString(paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *appInfo,
				    paf::wstring *outVersion);
	int32_t QueryMainAppInfo();

	paf::Plugin *m_plugin;
	Callback m_callback;
	void *m_userData;
	paf::string m_contentId;
	bool m_isPs1OrPsp;
	paf::vector<paf::string> m_subContentIds;
	int32_t m_contentType;
	HostExportDetailHeader m_header;
	paf::vector<HostExportDetailSubItem> m_subItems;
	HostExportDetailStatus m_status;
	bool m_isImport;
};
typedef char GetContentInfoSourceJobSize[sizeof(GetContentInfoSourceJob) == 0xD8 ? 1 : -1];

class OperateHostContentsJob : public OperateContentsJobBase {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     paf::vector<TransferCopyItem> *overwriteList,
				     void *userData);

	OperateHostContentsJob(DoneCallback cb, int32_t *mode,
			       const paf::vector<HostImportSelectedItem> *items,
			       int32_t *category, bool *isOverwrite,
			       const paf::string *destPath, void *userData);
	virtual ~OperateHostContentsJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void ReorderAddcontItems();
	int32_t CheckAddcontPatchStatus(uint32_t itemId);
	__attribute__((noinline)) bool ConsumeOverwriteItem(uint32_t itemId);

	DoneCallback m_callback;
	paf::vector<HostImportSelectedItem> m_selectedItems;
	paf::vector<HostImportSelectedItem> m_overwriteItems;
	int32_t m_mode;
	GameDataItemInfo m_itemInfo;
	paf::vector<PatchCheckEntry> m_patchEntries;
	paf::vector<HostTransferRetryItem> m_retryItems;
	uint64_t m_requiredSize;
	void *m_userData;
	int32_t m_dialogId;
	uint32_t m_dialogFlags;
	bool m_confirmPending;
	bool m_confirmAccepted;
	bool m_isOverwrite;
	paf::string m_destPath;
	uint32_t m_currentObjectHandle;
};
typedef char OperateHostContentsJobSize[sizeof(OperateHostContentsJob) == 0x130 ? 1 : -1];

class OperatePs1SavedataContentsJob : public OperateContentsJobBase {
public:
	typedef void (*DoneCallback)(int32_t result, int32_t unused, uint64_t requiredSize,
				     paf::vector<TransferCopyItem> *overwriteList,
				     void *userData);

	OperatePs1SavedataContentsJob(DoneCallback cb, int32_t *mode,
				      const paf::vector<HostBackupItem> *items,
				      const paf::string *vmcPath,
				      const Ps1VmcTargetInfo *targetInfo, void *userData);
	virtual ~OperatePs1SavedataContentsJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	bool ConsumeOverwriteItem(const char *saveName);

	DoneCallback m_callback;
	paf::vector<HostBackupItem> m_items;
	paf::vector<HostBackupItem> m_overwriteItems;
	int32_t m_mode;
	GameDataItemInfo m_itemInfo;
	HostExportDetailHeader m_detailHeader;
	paf::string m_vmcPath;
	Ps1VmcTargetInfo m_targetInfo;
	uint64_t m_requiredSize;
	void *m_userData;
	int32_t m_dialogId;
	uint32_t m_dialogFlags;
	bool m_confirmPending;
	bool m_confirmAccepted;
	paf::string m_extraStr;
};
typedef char OperatePs1SavedataContentsJobSize[sizeof(OperatePs1SavedataContentsJob) == 0x190 ? 1 : -1];

class OverwriteTargetBase;

struct OverwriteSideInfo {
	OverwriteSideInfo() : size(0) {}

	paf::string dateStr;
	uint64_t size;
};
typedef char OverwriteSideInfoSize[sizeof(OverwriteSideInfo) == 0x18 ? 1 : -1];

struct OverwriteItemInfo {
	OverwriteItemInfo() : saveSlotType(-1), isCorrupted(false) {}

	paf::string title;
	paf::intrusive_ptr<paf::graph::Surface> icon;
	int32_t saveSlotType;
	bool isCorrupted;
	OverwriteSideInfo src;
	OverwriteSideInfo dst;
};
typedef char OverwriteItemInfoSize[sizeof(OverwriteItemInfo) == 0x48 ? 1 : -1];

class OverwriteConfirmationJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, uint32_t remainingCount,
				     uint64_t shortageSize, void *userData,
				     OverwriteConfirmationJob *job);

	OverwriteConfirmationJob(DoneCallback cb, int32_t category,
				 const paf::vector<paf::string> *ids,
				 bool isOverwritePrompt, void *userData);
	OverwriteConfirmationJob(DoneCallback cb, int32_t category,
				 const paf::vector<HostImportSelectedItem> *items,
				 const paf::string *destPath,
				 bool isOverwritePrompt, void *userData);
	OverwriteConfirmationJob(DoneCallback cb, int32_t category,
				 const paf::vector<HostBackupItem> *items,
				 const Ps1VmcTargetInfo *targetInfo,
				 const paf::string *vmcPath, void *userData);
	virtual ~OverwriteConfirmationJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void SwapLocalItems(paf::vector<paf::string> *outItems);
	void SwapHostItems(paf::vector<HostImportSelectedItem> *outItems);
	void SwapPs1Items(paf::vector<HostBackupItem> *outItems);
	bool HasOverwriteItems() const;
	void SwapHostOverwriteItems(paf::vector<HostImportSelectedItem> *outItems);
	void SwapPs1OverwriteItems(paf::vector<HostBackupItem> *outItems);
	void TakeErrorItems(paf::vector<TransferCopyItem> *outItems);

	void FormatSideDetail(const OverwriteSideInfo *side, paf::wstring *outText);
	void GetDeviceLabel(bool isSource, paf::intrusive_ptr<paf::graph::Surface> *outIcon,
			    paf::wstring *outLabel);
	int32_t ShowConfirmDialog(const OverwriteItemInfo *info, bool *showApplyAll);

	int32_t m_targetKind;
	DoneCallback m_callback;
	void *m_userData;
	int32_t m_category;
	paf::common::SharedPtr<OverwriteTargetBase> m_target;
	uint64_t m_shortageSize;
	paf::vector<TransferCopyItem> m_errorItems;
	int32_t m_dialogId;
	int32_t m_dialogButton;
	bool m_dialogWaiting;
	bool m_applyToAll;
};
typedef char OverwriteConfirmationJobSize[sizeof(OverwriteConfirmationJob) == 0x60 ? 1 : -1];

int32_t gamedataGetFreeSpaceTarget(int32_t mode, int32_t mcMgrType, bool isMini);

class ShowFreeSpaceJob : public paf::job::JobItem {
public:
	ShowFreeSpaceJob(paf::Plugin *plugin, int32_t target);
	virtual ~ShowFreeSpaceJob() {}
	virtual int32_t Run();
	virtual void Finish(int result);

	uint64_t m_freeSpace;
	int32_t m_target;
	paf::Plugin *m_plugin;
};
typedef char ShowFreeSpaceJobSize[sizeof(ShowFreeSpaceJob) == 0x30 ? 1 : -1];

class UpdatePatchJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int32_t result, uint64_t requiredSize,
				     paf::vector<PatchCheckEntry> patchEntries,
				     paf::vector<TransferCopyItem> errorItems,
				     void *userData);

	UpdatePatchJob(DoneCallback cb, const paf::vector<PatchCheckEntry> *patchEntries,
		       uint64_t totalSize, void *userData);
	virtual ~UpdatePatchJob();
	virtual int32_t Run();
	virtual void Finish(int result);

	void GetProgress(int32_t unused1, int32_t unused2, float *outPercent,
			 uint64_t *outTransferred, uint64_t *outTotal);

	DoneCallback m_callback;
	paf::vector<PatchCheckEntry> m_patchEntries;
	paf::vector<TransferCopyItem> m_errorItems;
	uint64_t m_requiredSize;
	void *m_userData;
	bool m_isRunning;
	uint64_t m_totalSize;
	uint64_t m_completedBytes;
	bool m_progressLocked;
	float m_cachedPercent;
	uint64_t m_cachedTransferred;
	uint64_t m_cachedItemSize;
	uint64_t m_cachedCompleted;
};
typedef char UpdatePatchJobSize[sizeof(UpdatePatchJob) == 0x80 ? 1 : -1];

bool gamedataPatchGetFlag(void);
int32_t gamedataPatchHttpInit(void);
int32_t gamedataPatchHttpTerm(SceUID modId);
int32_t gamedataPatchBuildQueryParam(const PatchCheckTarget *target, int32_t flag,
				     uint32_t swVerHi, uint32_t swVerLo,
				     uint32_t pspSwVer, int32_t reservedParam,
				     SceGameUpdateInitParam *outParam);
bool gamedataPatchIsCheckDisabled(void);
void gamedataPatchNetInit(void);
void gamedataPatchNetTerm(void);
void gamedataPatchNotifyFile(const char *path);
void gamedataPatchLicenseCacheInit(void);

/* Wave 16A: Pipe, Backup/Restore, Overwrite Confirm Dialog */
class GameDataPipeRingBuffer {
public:
	GameDataPipeRingBuffer(SceSize size, int32_t *outError);
	~GameDataPipeRingBuffer();

	SceSize GetWritableSize();
	SceSize GetReadableSize();
	void Read(void *dst, SceSize size, SceSize *outRead);
	void Write(const void *src, SceSize size, SceSize *outWritten);

	SceUID m_memBlockId;
	uint8_t *m_base;
	SceSize m_size;
	uint8_t *m_writePtr;
	uint8_t *m_readPtr;
};
typedef char GameDataPipeRingBufferSize[sizeof(GameDataPipeRingBuffer) == 0x14 ? 1 : -1];

class GameDataPipe {
public:
	GameDataPipe(SceSize size, const char *name, int32_t *outError);
	~GameDataPipe();

	int32_t ReadOnce(void *dst, SceSize size, SceSize *outRead);
	int32_t Read(void *dst, SceSize size, SceSize *outRead);
	int32_t WriteOnce(const void *src, SceSize size, SceSize *outWritten);
	int32_t Write(const void *src, SceSize size, SceSize *outWritten);
	int32_t SetState(int32_t state, int32_t errorCode);
	void GetState(int32_t *outState, int32_t *outError);

	GameDataPipeRingBuffer *m_ringBuf;
	SceUID m_condId;
	SceUID m_mutexId;
	char m_name[32];
	int32_t m_state;
	bool m_flushFlag;
	SceSize m_readableBytes;
	SceSize m_writableBytes;
	int32_t m_errorCode;
	uint64_t m_totalRead;
	uint64_t m_totalWritten;
	uint64_t m_firstReadTime;
	uint64_t m_lastReadTime;
	uint64_t m_firstWriteTime;
	uint64_t m_lastWriteTime;
	uint64_t m_readWaitTime;
	uint64_t m_writeWaitTime;
	uint64_t m_readTotalTime;
	uint64_t m_writeTotalTime;
};
typedef char GameDataPipeSize[sizeof(GameDataPipe) == 0x90 ? 1 : -1];

int32_t gamedataStartPipeThread(const char *name, SceKernelThreadEntry entry, SceUID *outThid,
				void *arg, int32_t priorityOffset, int32_t cpuAffinityMask);

int32_t gamedataBackupVitaApp(const char *titleId, int32_t parentId, bool savedataOnly);
int32_t gamedataBackupPspGame(const char *titleId, int32_t parentId);
int32_t gamedataBackupPsmApp(const char *titleId, int32_t parentId);
int32_t gamedataCancelBackup(bool isUserCancel);
int32_t gamedataRestoreBackup(int32_t parentId, int32_t unused1, int32_t unused2, int32_t unused3,
			      const char *imagePath, const char *fromPrefix, const char *toPrefix,
			      bool savedataOnly);
int32_t gamedataCancelRestore(bool isUserCancel);
float gamedataGetBackupProgress(uint64_t totalSize);
float gamedataGetRestoreProgress(uint64_t totalSize);
void gamedataResetBackupProgress(void);
int32_t gamedataGetBackupTotalSize(int32_t parentId, uint64_t *outTotalSize,
				   uint64_t *outImageSize);
int32_t gamedataLoadBackupRestoreModules(void);
int32_t gamedataUnloadBackupRestoreModules(void);

class MtpHttpDownloader {
public:
	MtpHttpDownloader();
	~MtpHttpDownloader();

	int32_t Init();
	void Abort();
	int32_t DownloadPkg(const char *dstDir, uint64_t expectedSize);
	int32_t CreateRequest(const char *url);
	int32_t StartPkgDownload(const char *dstDir, const char *url, uint64_t expectedSize);
	int32_t DownloadCompatInfoBody();
	int32_t DownloadCompatInfo();
	int32_t GetProgress(float *outPercent, uint64_t *outDownloaded, uint64_t *outTotal);
	int32_t ResetProgress();

	SceUID m_modId;
	int32_t m_tmplId;
	int32_t m_reqId;
	int32_t m_connId;
	bool m_aborted;
	float m_progress;
	uint64_t m_downloadedBytes;
	uint64_t m_totalBytes;
};

PAF_VECTOR_NOINLINE_PUSH_BACK(HostImportSelectedItem, paf::allocator<HostImportSelectedItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(GameDataSizeEntry, paf::allocator<GameDataSizeEntry>)
PAF_VECTOR_NOINLINE_PUSH_BACK(HostTransferResultItem, paf::allocator<HostTransferResultItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(HostBackupItem, paf::allocator<HostBackupItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(PlusOverwriteItem, paf::allocator<PlusOverwriteItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(PatchCheckTarget, paf::allocator<PatchCheckTarget>)
PAF_VECTOR_NOINLINE_PUSH_BACK(HostExportDetailSubItem, paf::allocator<HostExportDetailSubItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(TransferCopyItem, paf::allocator<TransferCopyItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbValue, paf::allocator<LsdbValue>)
PAF_VECTOR_NOINLINE_ASSIGN(HostTransferRetryItem)
PAF_VECTOR_NOINLINE_ASSIGN(TransferCopyItem)
PAF_VECTOR_NOINLINE_ASSIGN(string)
PAF_VECTOR_NOINLINE_CLEAR(HostImportSelectedItem, paf::allocator<HostImportSelectedItem>)
PAF_VECTOR_NOINLINE_CLEAR(HostBackupItem, paf::allocator<HostBackupItem>)

#endif /* VSH_APP_GAME_GAMEDATA_JOBS_H */
