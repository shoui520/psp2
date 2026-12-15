/*
 * online_storage_controller.h: OnlineStorageController, FurlManager, DetailPage,
 * and overwrite/join dialogs (0x81000998..0x810091A8).
 */
#ifndef ONLINE_STORAGE_CONTROLLER_H
#define ONLINE_STORAGE_CONTROLLER_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <plugin.h>
#include <job/job.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/cdlg/src/savedata_dialog/furl_stack.h>

#include "online_storage_types.h"
#include "plus_jobs.h"

/* Wrapper around FurlStack (0x810078EC..0x81007ACC, 104 bytes) */
class OnlineStorageFurlManager {
public:
	static OnlineStorageFurlManager *Create(paf::Plugin *plugin, void *owner);
	static void Destroy(void);
	static inline OnlineStorageFurlManager *Instance(void);

	void PushWidget(paf::ui::Widget *widget);
	void PopWidget(void);

private:
	OnlineStorageFurlManager(paf::Plugin *plugin, void *owner);
	~OnlineStorageFurlManager();

	paf::Plugin *m_plugin;
	void *m_owner;
	FurlStack m_stack;
	FurlStackNotifyCallback m_popCb;
	void *m_popUserData;
	bool m_locked;
};

/* Detail row entry (16 bytes) */
struct OnlineStorageDetailRow {
	SceInt32 kind;
	paf::wstring text;
};
PAF_VECTOR_NOINLINE_PUSH_BACK(OnlineStorageDetailRow, paf::allocator<OnlineStorageDetailRow>)

/* Detail page (0x81007ACC..0x81008AE4) */
class OnlineStorageDetailPage {
public:
	typedef void (*CloseCallback)(int button, void *userData);

	OnlineStorageDetailPage(paf::Plugin *plugin, CloseCallback cb, void *userData);
	~OnlineStorageDetailPage();

	void SetServerItem(const OnlineStorageServerItemInfo &item);
	void SetLocalItem(const OnlineStorageItemInfo &item);
	void Open(void);
	void Close(void);
	void PopulatePage(paf::ui::Scene *scene);
	static void OnBackPressed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	const paf::vector<OnlineStorageDetailRow> &GetRows(void) const { return m_rows; }
	paf::Plugin *GetPlugin(void) const { return m_plugin; }

private:
	paf::Plugin *m_plugin;
	CloseCallback m_callback;
	void *m_userData;
	paf::intrusive_ptr<paf::graph::Surface> m_iconSurface;
	paf::string m_title;
	paf::vector<OnlineStorageDetailRow> m_rows;
};

/* Overwrite confirmation dialog parameters (0x81008AE4) */
struct OnlineStorageOverwriteParam {
	CommonGuiDialogParam base;
	paf::intrusive_ptr<paf::graph::Surface> headerIcon;
	paf::intrusive_ptr<paf::graph::Surface> leftBadge;
	paf::wstring heading;
	paf::intrusive_ptr<paf::graph::Surface> srcIcon;
	paf::wstring srcTitle;
	paf::wstring srcDetail;
	paf::intrusive_ptr<paf::graph::Surface> dstIcon;
	paf::wstring dstTitle;
	paf::wstring dstDetail;
	paf::wstring message;
	CommonGuiDialogHandler *handler;
};

/* PS Plus join/info dialog parameters (0x81008EB0) */
struct OnlineStorageJoinParam {
	CommonGuiDialogParam base;
	paf::intrusive_ptr<paf::graph::Surface> icon;
	paf::wstring heading;
	paf::wstring message;
	paf::wstring subText;
	CommonGuiDialogHandler *handler;
};

int onlineStorageOpenOverwriteDialog(const OnlineStorageOverwriteParam *param);
int onlineStorageOpenJoinDialog(const OnlineStorageJoinParam *param);

/* Main singleton controller (0x81000998..0x810078EC, 272 bytes) */
class OnlineStorageController {
public:
	static OnlineStorageController *Create(paf::Plugin *plugin, const char *titleId);
	static inline OnlineStorageController *Instance(void);
	static void Stop(void);
	static void Destroy(void);

	virtual ~OnlineStorageController();

	void SetJobQueue(paf::job::JobQueue *queue) { m_jobQueue = queue; }
	const paf::string &GetTitleId(void) const { return m_titleId; }
	void EnqueueJob(paf::common::SharedPtr<paf::job::JobItem> &item)
	{
		if (m_jobQueue != NULL)
			m_jobQueue->Enqueue(item);
	}
	void Start(void);

	void StartSignUpCheck(void);
	void OpenHelpListDialog(void);
	void ShowErrorDialog(int errCode, bool useGenericTitle);
	void ShowSimpleNoticeDialog(void *handlerArg);
	void StartInitPrepare(bool checkNet, int mode);
	void CloseMainPage(void);
	void StartSignInCheck(void);
	void SetupAutoUploadSwitch(paf::ui::Widget *page);
	void UpdateLocalItemWidgets(paf::ui::Widget *page);
	void UpdateServerItemWidgets(paf::ui::Widget *page);
	void SetupActionButtons(paf::ui::Widget *page);
	void PopulateMainPage(paf::ui::Widget *page);
	void OpenMainPage(void);
	void OnAutoUploadSwitchChanged(void);
	static void OnServerDetailClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	static void OnLocalDetailClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void StartNetConnect(bool isUpload, bool flag);
	void OpenConfirmDialog(void);
	static void OpenHelpDialogFromButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void ShowUploadCompleteDialog(void);
	void ShowTransferErrorDialog(int errCode);
	void StartPowerTickTimer(void);
	void StartUploadJob(void);
	void StartDownloadJob(void);
	void CheckRunningAppsForDownload(void);
	void StartTermProcessJob(void);
	void ShowDownloadCompleteDialog(void);
	void ShowAutoUploadUpdatedDialog(void);
	void ShowNetOrBatteryErrorDialog(int errCode);
	void ShowDownloadOverwriteDialog(void);
	void ShowMobileDataConfirmUpload(void);
	void ShowMobileDataConfirmDownload(void);
	void CheckPowerAndNetForDownload(void);
	void ShowUploadOverwriteDialog(void);
	void CheckPowerAndNetForUpload(void);

	/* Static callbacks from jobs & dialogs */
	static void OnSignUpFinished(int result, SceInt32 signedUp, void *userData);
	static void OnSignInFinished(int result, bool signedIn, void *userData);
	static void OnPlusMemberCheckFinished(int result, SceInt32 isMember, void *userData);
	static void OnInitPrepareFinished(int result, const OnlineStorageItemInfo &localItem,
					  const OnlineStorageServerItemInfo &serverItem,
					  const paf::vector<RelatedAppEntry> &relatedApps,
					  bool needRefresh, int mode, void *userData);
	static void OnRefreshInitFinished(int result, const OnlineStorageItemInfo &localItem,
					  const OnlineStorageServerItemInfo &serverItem,
					  const paf::vector<RelatedAppEntry> &relatedApps,
					  bool needRefresh, int mode, void *userData);
	static void OnUploadFinished(int result, bool flag, void *userData);
	static void OnDownloadFinished(int result, bool flag, void *userData);
	static void OnAutoUploadSettingFinished(int result, bool corrupted,
						const OnlineStorageItemInfo &item, void *userData);
	static void OnTermProcessFinished(int result, void *userData,
					  paf::vector<OnlineStorageTermProcessItem> items);
	static void OnNetConnectFinished(int result, bool isUpload, bool flag, void *userData);
	static void OnDetailPageClosed(int button, void *userData);
	static void OnConfirmDialogResult(int button, void *userData);
	static int OnShellEvent(int eventId, int eventArg, int eventFlags, void *userData);

	const OnlineStorageItemInfo &GetLocalItem(void) const { return m_localItem; }
	const OnlineStorageServerItemInfo &GetServerItem(void) const { return m_serverItem; }
	void CancelActiveJob(void) { if (m_activeJob.get() != NULL) m_activeJob->Cancel(); }
	void SetInputEnabled(bool en) { m_isProcessing = en; }
	int GetDialogId(void) const { return m_dialogId; }
	paf::Plugin *GetPlugin(void) const { return m_plugin; }

private:
	OnlineStorageController(paf::Plugin *plugin, const char *titleId);

	paf::job::JobQueue *m_jobQueue;
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_mainScene;
	paf::ui::Widget *m_mainPage;
	int m_dialogId;
	paf::string m_titleId;
	OnlineStorageDetailPage *m_detailPage;
	OnlineStorageConfirmDialog *m_confirmDialog;
	paf::common::SharedPtr<paf::job::JobItem> m_activeJob;
	int m_state;
	int m_pendingOp;
	int m_waitDialogId;
	bool m_isProcessing;
	bool m_autoUploadChecked;
	bool m_helpShown;
	bool m_firstLaunchHelp;
	bool m_closing;
	OnlineStorageItemInfo m_localItem;
	OnlineStorageServerItemInfo m_serverItem;
	paf::vector<OnlineStorageTermProcessItem> m_runningApps;
	paf::vector<RelatedAppEntry> m_relatedApps;
};

extern OnlineStorageFurlManager *g_onlineStorageFurlManager;
extern OnlineStorageController *g_onlineStorageController;

inline OnlineStorageFurlManager *OnlineStorageFurlManager::Instance(void)
{
	return g_onlineStorageFurlManager;
}

inline OnlineStorageController *OnlineStorageController::Instance(void)
{
	return g_onlineStorageController;
}

#endif /* ONLINE_STORAGE_CONTROLLER_H */
