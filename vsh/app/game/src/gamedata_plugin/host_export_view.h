#ifndef VSH_APP_GAME_GAMEDATA_HOST_EXPORT_VIEW_H
#define VSH_APP_GAME_GAMEDATA_HOST_EXPORT_VIEW_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <plugin.h>
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <common/ref_obj.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <widget/w_button.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <savedata_dialog/savedata_filelist.h>
#include "gamedata_plugin.h"

struct AppDataMapEntry {
	AppDataMapEntry() : saveSize(0), locationType(0) {}

	paf::string title;
	paf::string saveDir;
	paf::datetime::DateTime saveDate;
	uint32_t saveSize;
	uint32_t locationType;
};

typedef char AppDataMapEntrySize[sizeof(AppDataMapEntry) == 0x38 ? 1 : -1];

class AppDataItemVisualizer;

struct AppDataVisualizerParam {
	typedef void (*Callback)(AppDataItemVisualizer *visualizer, void *userData);

	AppDataVisualizerParam(paf::Plugin *plugin, int32_t type,
			       Callback onCreated, void *onCreatedArg,
			       Callback onLoaded, void *onLoadedArg);

	inline __attribute__((always_inline)) ~AppDataVisualizerParam() {}

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 size;
	int32_t checkBoxMode;
	int32_t type;
	Callback onCreated;
	Callback onLoaded;
	void *onCreatedArg;
	void *onLoadedArg;
};

typedef char AppDataVisualizerParamSize[sizeof(AppDataVisualizerParam) == 0x50 ? 1 : -1];

class AppDataVisualizerFactory {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir, const paf::string &name) = 0;
	virtual paf::math::v4 GetVisualSize() = 0;
	virtual ~AppDataVisualizerFactory() {}
};

class AppDataItemVisualizerFactory : public AppDataVisualizerFactory {
public:
	AppDataItemVisualizerFactory(const AppDataVisualizerParam &param);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir, const paf::string &name);
	virtual paf::math::v4 GetVisualSize();
	virtual ~AppDataItemVisualizerFactory() {}

	void SetCheckBoxEnabled(int32_t enabled);

	AppDataVisualizerParam m_param;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
	paf::vector<paf::string> *m_excludedList;
};

typedef char AppDataItemVisualizerFactorySize[sizeof(AppDataItemVisualizerFactory) == 0x60 ? 1 : -1];

struct PlusDownloadEntry;

struct ContentDetailInfo {
	ContentDetailInfo();

	char title[0x104];
	char subtitle[0x80];
	char description[0x400];
	paf::string dateStr;
	paf::string sizeStr;
	uint64_t size;
	bool isProtected;
	bool isAddcont;
	bool hasSaveData;
	int32_t appType;
	paf::wstring detailTextPrimary;
	paf::wstring detailTextSecondary;
	paf::wstring detailTextTertiary;
	paf::wstring detailTextQuaternary;
	paf::string dirPath;
	paf::string subDirPath;
};

typedef char ContentDetailInfoSize[sizeof(ContentDetailInfo) == 0x5F8 ? 1 : -1];

struct AppDataVisualizerInfo {
	char title[0x104];
	char subtitle[0x80];
	char description[0x400];
	paf::string dateStr;
	paf::string sizeStr;
	uint64_t size;
	bool isProtected;
	bool isAddcont;
	bool isInstalled;
	bool hasSaveData;
	int32_t appType;
};

typedef char AppDataVisualizerInfoSize[sizeof(AppDataVisualizerInfo) == 0x5B0 ? 1 : -1];

class AppDataItemVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*LoadedCallback)(AppDataItemVisualizer *vis, void *userData);

	static const char *TypeName();

	AppDataItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      const paf::IDParam &templateId, const paf::IDParam &itemId,
			      const paf::string &dir, const paf::string &name,
			      int32_t type, LoadedCallback onLoaded, void *onLoadedArg,
			      paf::map<paf::string, AppDataMapEntry> *itemMap);
	virtual ~AppDataItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual void UpdateText(const AppDataVisualizerInfo *info);
	virtual void UpdateIcon();
	virtual void UpdatePlusIcon();

	int32_t GetIcon(paf::intrusive_ptr<paf::graph::Surface> *outIcon);
	void SetEnabled(bool enabled);
	bool IsSelectable();
	bool IsCheckBoxActive();
	void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);
	void SetAppIcon(paf::ui::Widget *root, const paf::intrusive_ptr<paf::graph::Surface> &icon);

	static void OnJobRemovedCallback(uint32_t slotIndex,
					 paf::common::SharedPtr<paf::job::JobItem> job,
					 void *userData);
	static void OnLayoutEvent(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData);

	paf::math::v2 m_buttonSize;
	int32_t m_type;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::string m_dirPath;
	paf::string m_contentId;
	paf::string m_subDir;
	paf::string m_titleId;
	LoadedCallback m_onLoaded;
	void *m_onLoadedArg;
	paf::common::JobSlots m_jobSlots;
	AppDataVisualizerInfo m_info;
	paf::vector<paf::string> m_addcontPaths;
	paf::map<paf::string, AppDataMapEntry> *m_itemMap;
	bool m_sizeLoaded;
	bool m_isVitaOrPlus;
	bool m_isUnwritable;
	bool m_isExcluded;
	bool m_allJobsDone;
};

typedef char AppDataItemVisualizerSize[sizeof(AppDataItemVisualizer) == 0x660 ? 1 : -1];

class AppDataCellSource : public paf::ui::filelist::CellSource {
public:
	typedef void (*QueryCallback)(int32_t result, uint32_t count, void *userData);

	static const char *TypeName();

	AppDataCellSource(paf::common::SharedPtr<AppDataVisualizerFactory> factory,
			  int32_t category, const paf::string &dir, const paf::string &subDir,
			  bool startQuery);
	virtual ~AppDataCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();
	virtual bool IsItemLocked(const char *titleId);
	virtual void Cancel();

	paf::common::SharedPtr<AppDataVisualizerFactory> GetFactory();
	void SetQueryCallback(QueryCallback callback, void *userData);
	void Query(bool force);
	void OnQueryJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);

	static void QueryJobRemovedCallback(uint32_t slotIndex,
					    paf::common::SharedPtr<paf::job::JobItem> job,
					    void *userData);

	paf::common::SharedPtr<AppDataVisualizerFactory> m_factory;
	paf::string m_dir;
	paf::string m_subDir;
	bool m_dirty;
	paf::vector<paf::string> m_entries;
	paf::vector<paf::string> m_pending;
	paf::vector<paf::string> m_plusEntries;
	paf::map<paf::string, AppDataMapEntry> m_itemMap;
	paf::vector<paf::string> m_excludedEntries;
	paf::common::JobSlots m_slots;
	int32_t m_category;
	QueryCallback m_callback;
	void *m_callbackArg;
};

typedef char AppDataCellSourceSize[sizeof(AppDataCellSource) == 0x9C ? 1 : -1];

struct HostExportDetailSubItem {
	paf::string title;
	uint64_t size;
	paf::string primaryText;
	paf::string secondaryText;
	paf::string tertiaryText;
	paf::string quaternaryText;
	bool isProtected;
	bool isInstalled;
};

typedef char HostExportDetailSubItemSize[sizeof(HostExportDetailSubItem) == 80 ? 1 : -1];

struct HostExportDetailHeader {
	HostExportDetailHeader()
		: title(""), size(0), appType(0), attrFlags(0),
		  dateStr(""), versionStr(""), parentalLabel(""),
		  expirationLabel(""), licenseLabel("")
	{
	}

	paf::string title;
	uint64_t size;
	int32_t appType;
	uint32_t attrFlags;
	paf::string dateStr;
	paf::string versionStr;
	paf::string parentalLabel;
	paf::string expirationLabel;
	paf::string licenseLabel;
};
typedef char HostExportDetailHeaderSize[sizeof(HostExportDetailHeader) == 0x60 ? 1 : -1];

struct HostExportDetailStatus {
	uint32_t status;
	uint32_t reasonCode;
	uint64_t size;
};

struct ContentDetailRow {
	ContentDetailRow() : type(0), labelId("") {}

	int32_t type;
	paf::IDParam labelId;
	paf::wstring value;
};
typedef char ContentDetailRowSize[sizeof(ContentDetailRow) == 0x20 ? 1 : -1];

PAF_VECTOR_NOINLINE_PUSH_BACK(ContentDetailRow, paf::allocator<ContentDetailRow>)

class ContentDetailDialog {
public:
	typedef void (*CloseCallback)(int32_t result, int32_t button, void *userData);

	ContentDetailDialog(paf::Plugin *plugin, int32_t mode, CloseCallback cb, void *userData);
	virtual ~ContentDetailDialog();

	void SetupNormalPage(paf::ui::Widget *page);
	void SetupSimplePage(paf::ui::Widget *page);
	int32_t OpenTemplate(paf::ui::Widget *parent);
	void BuildPage(paf::ui::Widget *page);
	void Open();
	void Close();
	void AddRowW(int32_t type, const paf::IDParam &labelId, const paf::wstring &value);
	void AddRow(int32_t type, const paf::IDParam &labelId, const paf::string &value);
	void BuildDefaultRows(const ContentDetailInfo &info);
	void BuildSimpleRows(const ContentDetailInfo &info);
	void BuildMode4Rows(const ContentDetailInfo &info);
	void BuildMode3Rows(const ContentDetailInfo &info);
	void SetBasicInfo(const char *contentId, const ContentDetailInfo &info);
	void SetIcon(const paf::intrusive_ptr<paf::graph::Surface> &icon);
	void SetDetailInfo(int32_t category, const ContentDetailInfo &info, int32_t detailType,
			   const char *versionStr, uint32_t count);
	void SetSubLabels(const paf::string &parental, const paf::string &expiration,
			  const paf::string &license);
	void AddSubItem(const ContentDetailInfo &item);
	void SetStatusInfo(uint32_t status, uint64_t size);
	void SetAddcontInfo(const char *contentId, const ContentDetailInfo &info);
	void Refresh();

	static void OnSimpleTitleUpdate(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData);
	static void OnNormalTitleUpdate(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData);
	static void OnRowTextUpdate(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);
	static void OnBackPressed(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData);

	paf::string m_headerLabels[5];
	paf::string m_headerValues[5];
	ContentDetailInfo m_info;
	int32_t m_detailType;
	paf::common::SharedPtr<paf::job::JobItem> m_job;
	paf::vector<ContentDetailRow> m_rows;
	paf::Plugin *m_plugin;
	int32_t m_dialogId;
	int32_t m_mode;
	paf::ui::ListView *m_listView;
	int32_t m_category;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	uint32_t m_detailFlags;
	uint32_t m_attrFlags;
	bool m_hasDetailInfo;
	CloseCallback m_callback;
	void *m_userData;
	paf::ui::Widget *m_page;
};

typedef char ContentDetailDialogSize[sizeof(ContentDetailDialog) == 0x6C8 ? 1 : -1];

class HostExportSubCtrl {
public:
	typedef void (*CancelCallback)(int32_t result, void *userData);

	HostExportSubCtrl(paf::Plugin *plugin, CancelCallback cb, void *userData);
	~HostExportSubCtrl();

	void AddContentId(const paf::string &id);
	void SetTitle(const char *title);
	void SetIcon(const paf::intrusive_ptr<paf::graph::Surface> &icon);
	int32_t Open();
	void Close();

	paf::Plugin *m_plugin;
	CancelCallback m_callback;
	void *m_userData;
	char m_title[0x104];
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::vector<paf::string> m_contentIds;
	int32_t m_dialogId;
};

typedef char HostExportSubCtrlSize[sizeof(HostExportSubCtrl) == 0x128 ? 1 : -1];

struct HostImportSelectedItem {
	HostImportSelectedItem()
		: itemId(0), itemType(0), objectHandle(0), size(0)
	{
	}

	uint32_t itemId;
	paf::string contentId;
	paf::string dateStr;
	paf::string subtitle;
	int32_t itemType;
	uint32_t objectHandle;
	uint64_t size;
};

typedef char HostImportSelectedItemSize[sizeof(HostImportSelectedItem) == 0x38 ? 1 : -1];

struct HostBackupItem {
	HostBackupItem() : itemType(0) {}

	uint8_t itemType;
	paf::string contentId;
	paf::string dirName;
};

typedef char HostBackupItemSize[sizeof(HostBackupItem) == 0x1C ? 1 : -1];

struct TransferCopyItem {
	TransferCopyItem() : itemType(0), flags(0) {}

	int32_t itemType;
	paf::string contentId;
	uint32_t flags;
};

typedef char TransferCopyItemSize[sizeof(TransferCopyItem) == 0x14 ? 1 : -1];

struct PlusOverwriteItem {
	PlusOverwriteItem() : itemType(0), flags(0), size(0) {}

	int32_t itemType;
	paf::string contentId;
	paf::string title;
	int32_t flags;
	uint64_t size;
};

typedef char PlusOverwriteItemSize[sizeof(PlusOverwriteItem) == 0x28 ? 1 : -1];

struct GameDataItemInfo {
	GameDataItemInfo() : size(0) {}

	paf::string title;
	paf::intrusive_ptr<paf::graph::Surface> icon;
	paf::string dateStr;
	uint64_t size;
};

typedef char GameDataItemInfoSize[sizeof(GameDataItemInfo) == 0x28 ? 1 : -1];

struct GameDataSizeEntry {
	GameDataSizeEntry() : size(0) {}

	paf::string contentId;
	uint64_t size;
};

typedef char GameDataSizeEntrySize[sizeof(GameDataSizeEntry) == 0x18 ? 1 : -1];

struct MtpObjectInfo {
	uint32_t format;
	uint32_t handle;
	uint64_t size;
	uint32_t storageId;
	paf::string name;
	paf::string dateCreated;
	paf::string dateModified;
	paf::string keywords;
	paf::string parentName;
	paf::string fullPath;
};

typedef char MtpObjectInfoSize[sizeof(MtpObjectInfo) == 0x60 ? 1 : -1];

void gamedataLoadLocalItemInfo(const char *contentId, int32_t category,
			       GameDataItemInfo *outInfo, bool calcSize);
void gamedataLoadHostItemInfo(uint32_t objectHandle, const char *contentId,
			      uint32_t category, GameDataItemInfo *outInfo);
int32_t gamedataCalcItemSize(const paf::string &contentId, int32_t category,
			     uint64_t *outSize, int32_t (*cancelCb)(void *), void *userData);
uint64_t gamedataCalcItemsTotalSize(const paf::vector<paf::string> &ids,
				    paf::vector<GameDataSizeEntry> *outEntries,
				    int32_t category, int32_t (*cancelCb)(void *), void *userData);
int32_t gamedataCalcImportItemsTotalSize(paf::vector<HostImportSelectedItem> *items,
					 uint64_t *outTotalSize);
int32_t gamedataLoadVmcItemInfo(void *vmcHandle, const char *saveName,
				GameDataItemInfo *outInfo);

class HostExportActionBar {
public:
	typedef void (*EventCallback)(int32_t eventId, void *userData);

	HostExportActionBar(EventCallback cb, void *userData);
	virtual ~HostExportActionBar();

	void Close();
	void Open(int32_t category);
	void SetCopyButtonEnabled(bool enabled);
	void SetSelectAllMode(bool selectAll);
	void SetSelectAllButtonEnabled(bool enabled);
	void StartPlusCopy(paf::vector<paf::string> ids, int32_t dir, int32_t category,
			   paf::map<paf::string, AppDataMapEntry> *itemMap = NULL,
			   int32_t hasTotalSize = 0, uint64_t totalSize = 0);
	void StartCopy(paf::vector<paf::string> ids, int32_t dir, int32_t category)
	{
		StartPlusCopy(ids, dir, category, NULL, 0, 0);
	}
	void StartVmcCopy(paf::vector<HostBackupItem> items, int32_t mode,
			  const paf::string &titleId, const void *vmcParam);
	void StartImport(paf::vector<HostImportSelectedItem> items, int32_t mode,
			 int32_t category, const char *dirPath = NULL);
	void StartPlusAutoUpload(paf::vector<paf::string> *plusEntries,
				 paf::vector<paf::string> *selectedIds,
				 paf::map<paf::string, AppDataMapEntry> *itemMap);
	void CancelOperation();
	void CancelImport() { CancelOperation(); }
	void OnPlusQueryDone();
	void OnPlusQueryError();
	int32_t GetPlusLastError();
	void ClearPlusLastError();

	/* Internal helpers & callbacks */
	void NotifyEvent(int32_t eventId);
	void ShowDeleteConfirmDialog(int32_t category, const paf::vector<paf::string> *ids,
				     const paf::vector<HostBackupItem> *backupItems);
	void StartDelete(const paf::vector<paf::string> *ids, int32_t dir, int32_t category);
	void ShowBackupProgressDialog(uint32_t msgHash);
	void ShowTransferProgressDialog(void *userData);
	void ShowErrorDialog(int32_t errorCode, uint64_t requiredSize, HostExportActionBar *self);
	void ShowToast(uint32_t texHash);
	void UnlockShellAndReset();
	void UnlockShellAndFinalize(bool notifyEvent);
	void UnlockShellAndNotifyComplete();
	void CancelCurrentJob();
	void ShowProgressDialog(uint32_t msgHash, bool withCancel, bool withTitle,
				const paf::wstring &titleText,
				struct CommonGuiDialogHandler *handler);
	void StartCopyJob();
	void StartDeleteJob();
	void StartImportJob();
	void StartBackupJob();
	void StartRestoreJob();
	void StartVmcCopyJob();
	void StartPlusUploadJob();
	void StartPlusDownloadJob();

	static void OnCopyButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnSelectAllButtonDecide(int32_t type, paf::ui::Handler *handler,
					    paf::ui::Event *event, void *userData);
	static void OnDeleteButtonDecide(int32_t type, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userData);
	static void OnShellUtilEvent(int32_t result, int32_t mode,
				     int32_t type, void *userData);
	static void OnProgressTimer(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);
	static void OnCopyCancelButton(int32_t dialogId, int32_t button, void *userData);
	static void OnCopyCancelConfirmButton(int32_t dialogId, int32_t button, void *userData);
	static void OnDeleteConfirmButton(int32_t dialogId, int32_t button, void *userData);
	static void OnOverwriteConfirmButton(int32_t dialogId, int32_t button, void *userData);
	static void OnRestoreConfirmButton(int32_t dialogId, int32_t button, void *userData);
	static void OnErrorDialogButton(int32_t dialogId, int32_t button, void *userData);
	static void OnSpaceErrorDialogButton(int32_t dialogId, int32_t button, void *userData);
	static void OnToastComplete(void *userData);
	static void OnPlusUploadButtonDecide(int32_t type, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userData);
	static void OnPlusCancelConfirmButton(int32_t dialogId, int32_t button, void *userData);
	static void OnPlusOverwriteButton(int32_t dialogId, int32_t button, void *userData);
	static void OnPlusErrorDialogButton(int32_t dialogId, int32_t button, void *userData);
	static void OnConfirmCtrlDone(int32_t result, void *userData);

	EventCallback m_callback;
	void *m_userData;
	int32_t m_dialogId;
	int32_t m_cancelDialogId;
	int32_t m_plusLastError;
	paf::job::JobQueue *m_jobQueue;
	paf::common::SharedPtr<paf::job::JobItem> m_currentJob;
	int32_t m_mode;
	paf::vector<paf::string> m_copyIds;
	paf::vector<HostImportSelectedItem> m_importItems;
	paf::vector<HostBackupItem> m_backupItems;
	paf::string m_currentTitleId;
	uint32_t m_transferState[5];
	int32_t m_category;
	int32_t m_subCategory;
	paf::string m_destPath;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::string m_srcPath;
	uint32_t m_copyOptions[3];
	bool m_shellLocked;
	bool m_selectAllMode;
	bool m_isBusy;
	bool m_hasError;
	int32_t m_lastError;
	bool m_isWaiting;
	bool m_isDone;
	void *m_confirmCtrl;
	int32_t m_waitDialogId;
	bool m_isPlusOperating;
	uint64_t m_totalSelectedSize;
	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	int32_t m_shellEventResult;
	int32_t m_plusUploadMode;
	paf::vector<void *> m_plusUploadItems;
	paf::vector<PlusDownloadEntry *> m_plusDownloadItems;
};

typedef char HostExportActionBarSize[sizeof(HostExportActionBar) == 0x128 ? 1 : -1];

class HostExportView {
public:
	HostExportView();
	virtual ~HostExportView();

	static HostExportView *GetInstance();
	static void DestroyInstance();

	void DeselectAll();
	void ReloadList(bool addGenListener);
	void SetupList(int32_t category);
	void ShowErrorDialog(int32_t errorCode, bool reloadOnClose, uint32_t msgHash);
	void CheckRelatedItems(AppDataItemVisualizer *vis, HostExportView *view);
	void StartCategory(int32_t category, bool isInitial);
	void RequestClose();
	void RefreshAfterReturn();
	void SelectAll();
	void SelectAllPlus();
	void DeselectAllPlus();
	void SyncPlusSelection(HostExportView *view);
	void UpdateSelectAllButton(int32_t cellCount);

	static void OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnVisualizerCreated(AppDataItemVisualizer *vis, void *userData);
	static void OnInfoButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnDetailDialogClose(int32_t result, int32_t button, void *userData);
	static void OnDetailDialogClosePlus(int32_t result, int32_t button, void *userData);
	static void OnActionBarEvent(int32_t eventId, void *userData);
	static void OnBackButton(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);
	static void OnBackButtonPlus(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnBackButtonSingle(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnAppInfoTimer(int32_t type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);
	static void OnQueryComplete(int32_t result, uint32_t count, void *userData);
	static void OnQueryCompletePlus(int32_t result, uint32_t count, void *userData);
	static void OnVisualizerLoaded(AppDataItemVisualizer *vis, void *userData);
	static void OnWaitDialogEvent(int32_t dialogId, int32_t button, void *userData);
	static void OnSubCtrlCancel(int32_t result, void *userData);
	static void OnErrorDialogButton(int32_t dialogId, int32_t button, void *userData);
	static void OnDummyCallback();
	static void OnCategoryInitComplete(int32_t result, bool isInitial, void *userData);
	static void OnPlusInitComplete(int32_t result, bool isInitial, void *userData);
	static void OnPlusCopyCheckComplete(int32_t result, uint64_t totalSize,
					    void *userData);
	static void OnListGenerated(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);
	static void OnDetailFetchComplete(int32_t result, int32_t detailType,
					  const HostExportDetailHeader *header,
					  const paf::vector<HostExportDetailSubItem> &subItems,
					  const HostExportDetailStatus *status,
					  void *userData);

	paf::ui::FileList *m_fileList;
	ContentDetailDialog *m_detailDialog;
	HostExportSubCtrl *m_subCtrl;
	HostExportActionBar *m_actionBar;
	bool m_hasPendingReload;
	paf::vector<paf::string> m_selectedIds;
	int32_t m_category;
	int32_t m_detailMode;
	AppDataCellSource *m_cellSource;
	bool m_isClosing;
	bool m_isOperating;
	int32_t m_dialogId;
	paf::job::JobQueue *m_jobQueue;
	bool m_hasFreeSpace;
	int32_t m_detailSegIdx;
	int32_t m_detailCellIdx;
	bool m_isSingleMode;
	bool m_isFetchingDetail;
	int32_t m_cellCount;
	AppInfoSClientG m_appInfoClient;
};

typedef char HostExportViewSize[sizeof(HostExportView) == 0x58 ? 1 : -1];

extern HostExportView *g_hostExportView;
extern paf::vector<paf::string> g_plusAutoUploadIds;

#endif /* VSH_APP_GAME_GAMEDATA_HOST_EXPORT_VIEW_H */
