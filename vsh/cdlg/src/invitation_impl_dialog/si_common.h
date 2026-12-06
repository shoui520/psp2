/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Shared UI/controller definitions for the Session Invitation common dialog.
 */
#ifndef INVITATION_IMPL_COMMON_H
#define INVITATION_IMPL_COMMON_H

#include <stddef.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <invitation_dialog.h>
#include <np/np_common.h>
#include <np/np_basic.h>
#include <np/np_manager.h>
#include <np/np_webapi.h>
#include <plugin.h>
#include <math/ngp/v2.h>
#include <math/ngp/v4.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/core/handler.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_appicon_simple.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <popup_list.h>
#include "../cdlg_mgr/common_dialog_mgr.h"
#include "../cdlg_main/common_dialog_main.h"
#include "si_core.h"

extern "C" {
	int SceNpCommonPs4_639086A3(const char *npCommId, int *outHandle);
	int SceNpCommonPs4_13798894(int handle, void *outBuf, SceSize bufSize);
	int SceNpCommonPs4_530CAFDA(int handle);

	int SceNpWebApi_A11FBA1A(SceSize poolSize, void *pool, const char *name);
	int SceNpWebApi_B280EA3D(int libCtxId);
	int SceNpWebApi_C42F1E67(int libCtxId);
	int SceNpWebApi_66CEC1A6(int libCtxId);
	int SceNpWebApi_0D910413(int libCtxId, const char *apiGroup, const char *path,
				 SceNpWebApiHttpMethod method,
				 const SceNpWebApiContentParameter *content,
				 const void *extraData, SceInt64 *outReqId);
	int SceNpWebApi_BED99F66(int libCtxId);
	int SceNpWebApi_1D427258(int libCtxId, int handleId);

	int SceNpManager_9554802B(const char *serviceName, const char *commIdStr, const char *title);
	int SceNpManager_E45E4003(int *outSignedIn);
	int sceAppMgrAppDataMount(int id, char *mountPoint);
	int sceNpWebApiSendRequest(SceInt64 requestId, const void *pData, SceSize dataSize);
	int sceNpWebApiGetHttpStatusCode(SceInt64 requestId, int *pStatus);
	int sceNpWebApiGetErrorCode(void);
	int sceRegMgrSystemParamGetInt(int id, int *outVal);
	int sceAppMgrLaunchAppByUri(int flags, const char *uri);
	int sceNpBasicCheckIfPlayerIsBlocked(const SceNpId *npId, SceBool *isBlocked);
}

namespace si_dlg {

using si_core::RefObj;
using si_core::IntrusivePtr;

/* Error codes (0x80109202..0x80109207) */
static const SceInt32 kErrInvalidParam    = static_cast<SceInt32>(0x80109202u);
static const SceInt32 kErrInvalidMode     = static_cast<SceInt32>(0x80109203u);
static const SceInt32 kErrInitFailed      = static_cast<SceInt32>(0x80109204u);
static const SceInt32 kErrSendAddrInvalid = static_cast<SceInt32>(0x80109205u);
static const SceInt32 kErrSendMsgTooLong  = static_cast<SceInt32>(0x80109206u);
static const SceInt32 kErrRestricted      = static_cast<SceInt32>(0x80109207u);
static const SceInt32 kErrNotSignedIn     = static_cast<SceInt32>(0x8055050Bu);
static const SceInt32 kErrHttpPool        = static_cast<SceInt32>(0x80552907u);
static const SceInt32 kErrSslPool         = static_cast<SceInt32>(0x80559C07u);
static const SceInt32 kErrAlreadySent     = static_cast<SceInt32>(0x8056142Du);

/* Exact Page IDs from 8 vtables */
enum PageId {
	PAGE_ID_NONE          = 0,
	PAGE_ID_ERROR_ONLY    = 1,
	PAGE_ID_GET           = 3,
	PAGE_ID_DETAIL        = 4,
	PAGE_ID_LIST          = 5,
	PAGE_ID_SEND          = 6,
	PAGE_ID_ADDRESS_LIST  = 7,
	PAGE_ID_ONLINE_ID     = 8,
	PAGE_ID_MEMBER_LIST   = 9
};

/* Exact Page resource hashes */
static const SceUInt32 kPageResErrorOnly    = 0x11CABCA8u;
static const SceUInt32 kPageResGet          = 0x28F5B7A3u;
static const SceUInt32 kPageResDetail       = 0xB1A2FE88u;
static const SceUInt32 kPageResList         = 0xA8B0C645u;
static const SceUInt32 kPageResSend         = 0xFE6FA039u;
static const SceUInt32 kPageResAddressList  = 0xFB43BBEFu;
static const SceUInt32 kPageResOnlineId     = 0xC66A325Du;
static const SceUInt32 kPageResMemberList   = 0x66E41E43u;

/* Dialog controller types */
enum DialogType {
	DIALOG_TYPE_NONE  = 0,
	DIALOG_TYPE_ERROR = 1,
	DIALOG_TYPE_MSG   = 2
};

/* Internal event IDs */
enum EventId {
	EV_NONE                       = 0,
	EV_PAGE_OPEN                  = 1,
	EV_PAGE_CLOSE                 = 2,
	EV_APP_FINISH                 = 3,
	EV_TIMER_TICK                 = 4,
	EV_BUSY_DELAY                 = 5,
	EV_DIALOG_OPEN                = 10,
	EV_DIALOG_CLOSE               = 11,
	EV_DIALOG_PROGRESS            = 12,
	EV_DIALOG_RESULT              = 13,
	EV_ERROR_FINISH_OK            = 14,
	EV_TASK_ENQUEUE               = 20,
	EV_TASK_CANCEL                = 21,
	EV_SI_INIT_DONE               = 30,
	EV_SI_LIST_DONE               = 31,
	EV_SI_DETAIL_DONE             = 32,
	EV_SI_SESSION_INFO_DONE       = 33,
	EV_SI_SEND_DONE               = 34,
	EV_SI_UPDATE_FLAG_DONE        = 35,
	EV_SI_DELETE_DONE             = 36,
	EV_SI_INDEX_ICON_DONE         = 37,
	EV_SI_SESSION_IMAGE_DONE      = 38,
	EV_SI_JOIN_DONE               = 39,
	EV_SI_LEAVE_DONE              = 40,
	EV_NET_FETCH_PROFILE          = 50,
	EV_NET_FETCH_PROFILE_DONE     = 51,
	EV_NET_LOOKUP_NPIDS           = 52,
	EV_NET_LOOKUP_NPIDS_DONE      = 53,
	EV_NET_CHECK_BLOCKED          = 54,
	EV_NET_CHECK_BLOCKED_DONE     = 55,
	EV_NET_FETCH_TITLE_ICON       = 56,
	EV_NET_FETCH_TITLE_ICON_DONE  = 57,
	EV_NET_LOAD_IMAGE             = 58,
	EV_NET_LOAD_IMAGE_DONE        = 59,
	EV_ADDR_DELETE_ALL_CONFIRM    = 70,
	EV_ONLINE_ID_ERROR_OK         = 71,
	EV_DETAIL_DELETE_CONFIRM      = 72,
	EV_SEND_CANCEL_PROGRESS       = 73,
	EV_SEND_CANCEL_CONFIRM        = 74,
	EV_SEND_ERROR_OK              = 75,
	EV_DETAIL_JOIN_CONFIRM        = 76
};

/* --- Forward declarations --- */
class SiDialogApp;
class UserItem;
class IconEntry;
class SiInvitationEntry;
class PageBase;

/* --- DialogEvent --- */

class DialogEvent : public RefObj {
public:
	DialogEvent(SceInt32 id, SceInt64 valueA = 0, SceInt64 valueB = 0,
		    const IntrusivePtr<RefObj> &obj = IntrusivePtr<RefObj>());
	virtual ~DialogEvent();

	bool IsCanceled() const { return m_canceled; }
	void Cancel() { m_canceled = true; }

	SceInt32 m_id;
	SceInt64 m_valueA;
	SceInt64 m_valueB;
	IntrusivePtr<RefObj> m_obj;
	bool m_canceled;
};

class EventListener {
public:
	virtual ~EventListener() {}
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev) = 0;
};

/* --- EventManager (SceSessionInvitationDlgEventManager) --- */

class EventManager : public paf::thread::Thread {
public:
	EventManager();
	virtual ~EventManager();
	virtual void EntryFunction();

	SceInt32 Start();
	void Stop();

	void RegisterMainListener(EventListener *listener);
	void UnregisterMainListener(EventListener *listener);
	void RegisterSubListener(EventListener *listener);
	void UnregisterSubListener(EventListener *listener);

	void PostMainEvent(SceInt32 id, SceInt64 valueA = 0, SceInt64 valueB = 0,
			   const IntrusivePtr<RefObj> &obj = IntrusivePtr<RefObj>());
	void PostSubEvent(SceInt32 id, SceInt64 valueA = 0, SceInt64 valueB = 0,
			  const IntrusivePtr<RefObj> &obj = IntrusivePtr<RefObj>());

	static void MainThreadCallback(void *userArg);

private:
	void DispatchMainQueue();
	void DispatchToListeners(paf::list<EventListener *> &listeners,
				 const IntrusivePtr<DialogEvent> &ev);

	paf::thread::Mutex m_mainLock;
	paf::thread::Mutex m_subLock;
	paf::thread::Semaphore m_subSema;
	paf::list<EventListener *> m_mainListeners;
	paf::list<EventListener *> m_subListeners;
	paf::list<IntrusivePtr<DialogEvent> > m_mainQueue;
	paf::list<IntrusivePtr<DialogEvent> > m_subQueue;
	SceInt64 m_lastTickUs;
	bool m_running;
	bool m_mainCbRegistered;
};

/* --- Event payloads --- */

class StringPayload : public RefObj {
public:
	explicit StringPayload(const paf::string &s) : m_str(s) {}
	virtual ~StringPayload() {}
	paf::string m_str;
};

class StringListPayload : public RefObj {
public:
	StringListPayload() {}
	virtual ~StringListPayload() {}
	paf::vector<paf::string> m_strings;
};

class UserListPayload : public RefObj {
public:
	UserListPayload() {}
	virtual ~UserListPayload() {}
	paf::vector<IntrusivePtr<UserItem> > m_users;
};

class SurfacePayload : public RefObj {
public:
	SurfacePayload(const paf::string &key, const paf::intrusive_ptr<paf::graph::Surface> &surf)
		: m_key(key), m_surface(surf) {}
	virtual ~SurfacePayload() {}
	paf::string m_key;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

class DialogOpenPayload : public RefObj {
public:
	DialogOpenPayload()
		: m_dialogType(DIALOG_TYPE_MSG),
		  m_errorCode(0),
		  m_msgResId(0),
		  m_layout(SceCommonGuiDialog_2A68B4A4),
		  m_okEventId(EV_NONE),
		  m_cancelEventId(EV_NONE),
		  m_hasProgress(false),
		  m_hideCancel(false) {}
	virtual ~DialogOpenPayload() {}

	SceInt32 m_dialogType;
	SceInt32 m_errorCode;
	SceUInt32 m_msgResId;
	CommonGuiDialogLayout m_layout;
	SceInt32 m_okEventId;
	SceInt32 m_cancelEventId;
	paf::wstring m_message;
	bool m_hasProgress;
	bool m_hideCancel;
};

/* --- UserItem, IconEntry, SiInvitationEntry --- */

class UserItem : public RefObj {
public:
	UserItem();
	UserItem(const char *onlineId, const SceNpId *npId = NULL);
	virtual ~UserItem();

	const paf::string &GetOnlineId() const { return m_onlineId; }
	const SceNpId &GetNpId() const { return m_npId; }
	bool HasNpId() const { return m_hasNpId; }
	void SetNpId(const SceNpId &npId);

	paf::intrusive_ptr<paf::graph::Surface> GetAvatarSurface();
	paf::intrusive_ptr<paf::graph::Surface> GetPanelSurface();
	void SetAvatarSurface(const paf::intrusive_ptr<paf::graph::Surface> &surf);
	void SetPanelSurface(const paf::intrusive_ptr<paf::graph::Surface> &surf);
	void SetPanelColor(SceUInt32 color) { m_panelColor = color; }
	SceUInt32 GetPanelColor() const { return m_panelColor; }
	bool IsProfileLoaded() const { return m_profileLoaded; }
	void SetProfileLoaded(bool loaded) { m_profileLoaded = loaded; }
	bool IsBlocked() const { return m_blocked; }
	void SetBlocked(bool blocked) { m_blocked = blocked; }

	void ApplyAvatarToWidget(paf::ui::Widget *widget);

private:
	paf::string m_onlineId;
	SceNpId m_npId;
	bool m_hasNpId;
	bool m_profileLoaded;
	bool m_blocked;
	SceUInt32 m_panelColor;
	paf::intrusive_ptr<paf::graph::Surface> m_avatar;
	paf::intrusive_ptr<paf::graph::Surface> m_panel;
};

class IconEntry : public RefObj {
public:
	IconEntry(const char *key, const paf::intrusive_ptr<paf::graph::Surface> &surf,
		  const paf::string &url = paf::string());
	virtual ~IconEntry();

	paf::string m_key;
	paf::string m_url;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

class SiInvitationEntry : public RefObj {
public:
	SiInvitationEntry(si_core::SiInvitation *inv, bool isDetail);
	virtual ~SiInvitationEntry();

	si_core::SiInvitation *GetInvitation() const { return m_inv.Get(); }
	IntrusivePtr<UserItem> GetSender() const { return m_sender; }
	bool IsExpired() const;
	bool IsVitaSupported() const;
	bool IsMarkedDeleted() const { return m_markedDeleted; }
	void SetMarkedDeleted(bool del) { m_markedDeleted = del; }

private:
	IntrusivePtr<si_core::SiInvitation> m_inv;
	IntrusivePtr<UserItem> m_sender;
	bool m_isDetail;
	bool m_markedDeleted;
};

/* --- NetworkManager (SceSessionInvitationDlgNetworkManager) --- */

class NetworkManager : public EventListener, public paf::thread::Thread {
public:
	NetworkManager();
	virtual ~NetworkManager();
	virtual void EntryFunction();
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev);

	SceInt32 Start();
	void Stop();

	paf::intrusive_ptr<paf::graph::Surface> LoadHttpImage(const char *url, SceInt32 imageType);
	paf::intrusive_ptr<paf::graph::Surface> DecodeImageBuffer(const void *data, SceSize size,
								  SceInt32 imageType);

private:
	void HandleFetchProfiles(const IntrusivePtr<DialogEvent> &ev);

	paf::thread::Mutex m_queueLock;
	paf::thread::Semaphore m_queueSema;
	paf::list<IntrusivePtr<DialogEvent> > m_queue;
	paf::common::SharedPtr<paf::File> m_httpFile;
	SceInt32 m_titleCtxId;
	SceInt32 m_transCtxId;
	bool m_running;
	bool m_profileInited;
};

/* --- Task base & TaskManager (SceSessionInvitationDlgTaskManager) --- */

class SiTask : public RefObj {
public:
	SiTask();
	virtual ~SiTask();

	virtual SceInt32 GetType() const { return 0; }
	virtual void Execute() = 0;
	virtual void OnCancel() {}
	virtual void NotifyDone(SceInt32 result);

	bool IsCanceled() const { return m_canceled; }
	void SetCanceled(bool c) { m_canceled = c; }
	SceInt32 GetTaskId() const { return m_taskId; }
	void SetTaskId(SceInt32 id) { m_taskId = id; }

protected:
	SceInt32 m_taskId;
	bool m_canceled;
};

class TaskManager : public EventListener, public paf::thread::Thread {
public:
	TaskManager();
	virtual ~TaskManager();
	virtual void EntryFunction();
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev);

	SceInt32 Start();
	void Stop();

	SceInt32 Enqueue(const IntrusivePtr<SiTask> &task);
	void CancelTasks(SceInt32 taskType = -1);

private:
	paf::thread::Mutex m_lock;
	paf::thread::Semaphore m_sema;
	paf::list<IntrusivePtr<SiTask> > m_queue;
	IntrusivePtr<SiTask> m_current;
	SceInt32 m_nextTaskId;
	bool m_running;
};

/* --- DialogCtrlBase, ErrorDialogCtrl, MsgDialogCtrl, DialogManager --- */

class DialogCtrlBase : public RefObj {
public:
	DialogCtrlBase();
	virtual ~DialogCtrlBase();

	virtual SceInt32 GetDialogType() const = 0;
	virtual bool IsMatchingType(SceInt32 type) const;
	virtual SceInt32 Open(const IntrusivePtr<DialogOpenPayload> &param) = 0;
	virtual void Close() = 0;

	SceInt32 OpenWithParam(const IntrusivePtr<DialogOpenPayload> &param);
	void CloseAndClear();

protected:
	IntrusivePtr<DialogOpenPayload> m_param;
	SceInt32 m_dialogId;
};

class ErrorDialogCtrl : public DialogCtrlBase {
public:
	ErrorDialogCtrl();
	virtual ~ErrorDialogCtrl();

	virtual SceInt32 GetDialogType() const { return DIALOG_TYPE_ERROR; }
	virtual SceInt32 Open(const IntrusivePtr<DialogOpenPayload> &param);
	virtual void Close();

	void HandleCallback(SceInt32 value, SceInt32 button);
};

class MsgDialogCtrl : public DialogCtrlBase {
public:
	MsgDialogCtrl();
	virtual ~MsgDialogCtrl();

	virtual SceInt32 GetDialogType() const { return DIALOG_TYPE_MSG; }
	virtual SceInt32 Open(const IntrusivePtr<DialogOpenPayload> &param);
	virtual void Close();

	void SetProgress(SceInt32 percent);
	void SetCancelButtonVisible(bool visible);
	void HandleCallback(SceInt32 value, SceInt32 button);
};

class DialogManager : public EventListener {
public:
	DialogManager();
	virtual ~DialogManager();
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev);

	void OpenDialog(const IntrusivePtr<DialogOpenPayload> &param);
	void CloseDialog(SceInt32 dialogType = DIALOG_TYPE_NONE);
	void UpdateProgress(SceInt32 percent);
	bool HasActiveDialog() const { return m_active.Get() != NULL; }

private:
	IntrusivePtr<DialogCtrlBase> m_active;
	paf::list<IntrusivePtr<DialogOpenPayload> > m_pending;
};

/* --- SiDataManager --- */

class SiDataManager {
public:
	SiDataManager();
	~SiDataManager();

	void ClearAll();

	IntrusivePtr<UserItem> GetOrCreateUser(const char *onlineId, const SceNpId *npId = NULL);
	IntrusivePtr<UserItem> FindUser(const char *onlineId);

	void AddOrUpdateListItem(const IntrusivePtr<SiInvitationEntry> &entry);
	void FinalizeListRefresh(bool pruneDeleted);
	void MarkAllListItemsDeleted();
	void RemoveListItemById(const paf::string &invId);
	paf::vector<IntrusivePtr<SiInvitationEntry> > GetListSnapshot();
	SceSize GetListCount();

	IntrusivePtr<SiInvitationEntry> GetDetailItem();
	void SetDetailItem(const IntrusivePtr<SiInvitationEntry> &entry);

	IntrusivePtr<si_core::SiSession> GetCurrentSession();
	void SetCurrentSession(const IntrusivePtr<si_core::SiSession> &sess);

	IntrusivePtr<IconEntry> GetIndexIcon();
	void SetIndexIcon(const IntrusivePtr<IconEntry> &icon);
	IntrusivePtr<IconEntry> GetSessionImage();
	void SetSessionImage(const IntrusivePtr<IconEntry> &icon);

	IntrusivePtr<IconEntry> FindTitleIcon(const paf::string &titleId);
	void PutTitleIcon(const paf::string &titleId, const IntrusivePtr<IconEntry> &icon);

private:
	paf::thread::RMutex m_userLock;
	paf::thread::RMutex m_itemLock;
	paf::thread::RMutex m_iconLock;
	paf::map<paf::string, IntrusivePtr<UserItem> > m_users;
	paf::vector<IntrusivePtr<SiInvitationEntry> > m_items;
	IntrusivePtr<SiInvitationEntry> m_detailItem;
	IntrusivePtr<si_core::SiSession> m_currentSession;
	IntrusivePtr<IconEntry> m_indexIcon;
	IntrusivePtr<IconEntry> m_sessionImage;
	paf::map<paf::string, IntrusivePtr<IconEntry> > m_titleIcons;
};

/* --- Request waiter / manager & SiServiceClient --- */

class SiReqWaiter : public RefObj {
public:
	SiReqWaiter();
	virtual ~SiReqWaiter();

	SceInt32 Wait();
	void Complete(SceInt32 result);

private:
	paf::thread::Mutex m_lock;
	paf::thread::Semaphore m_sema;
	SceInt32 m_result;
	bool m_done;
};

class SiReqManager {
public:
	SiReqManager();
	~SiReqManager();

	paf::thread::RMutex &GetLock() { return m_lock; }
	IntrusivePtr<SiReqWaiter> Register(SceInt32 reqId);
	SceInt32 WaitAndRemove(const IntrusivePtr<SiReqWaiter> &waiter);
	void NotifyResult(SceInt32 reqId, SceInt32 result);
	void CancelAll();

private:
	paf::thread::RMutex m_lock;
	paf::map<SceInt32, IntrusivePtr<SiReqWaiter> > m_waiters;
};

class SiServiceClient {
public:
	SiServiceClient();
	~SiServiceClient();

	SceInt32 CreateCore();
	void DestroyCore();
	SceInt32 Initialize();

	SceInt32 FetchInvitationList(const char *sinceDate, SceInt32 seenFilter);
	SceInt32 FetchInvitationDetail(const char *invId, SceUInt32 fieldsMask);
	SceInt32 FetchSessionInfo(const char *sessionId, SceUInt32 fieldsMask);
	SceInt32 SendInvitation(const si_core::SiSendInvitationParam *param, bool withToken);
	SceInt32 UpdateInvitationFlag(const char *invId, SceUInt32 flagsMask);
	SceInt32 DeleteInvitation(const char *invId);
	SceInt32 FetchIndexIcon(const char *invId);
	SceInt32 FetchSessionImage(const char *sessionId);
	SceInt32 JoinSession(const char *sessionId);
	SceInt32 LeaveSession(const char *sessionId, const char *onlineId);
	void AbortAll();
	SceInt32 GetSendProgress(SceSize *outSent, SceSize *outTotal);

	static void StaticCoreCallback(const si_core::SiCallbackEvent *ev, void *userData);
	static int StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
				       SceNpWebApiHttpMethod method,
				       const SceNpWebApiContentParameter *content,
				       const void *extraData, SceInt64 *outReqId);
	static int StaticCreateHandle(int libCtxId);
	static int StaticDeleteHandle(int libCtxId, int handleId);

private:
	void OnCoreCallback(const si_core::SiCallbackEvent *ev);
	void OnListCallback(const si_core::SiCallbackEvent *ev);
	void OnDetailCallback(const si_core::SiCallbackEvent *ev);
	void OnSessionInfoCallback(const si_core::SiCallbackEvent *ev);
	void OnIndexIconCallback(const si_core::SiCallbackEvent *ev);
	void OnSessionImageCallback(const si_core::SiCallbackEvent *ev);

	si_core::ISiCore *m_core;
	SceInt32 m_libCtxId;
	bool m_coreInited;
	SiReqManager m_reqMgr;
};

/* --- PageBase & PopupPageBase --- */

class PageBase : public EventListener, public paf::ui::EventListener {
public:
	PageBase();
	virtual ~PageBase();

	virtual SceInt32 GetPageId() const = 0;
	virtual paf::IDParam GetPageResourceId() const = 0;
	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param);
	virtual void OnDeactivate(SceInt32 toPageId);
	virtual void OnClosePage();
	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev);
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev);

	void Activate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param);
	void Deactivate(SceInt32 toPageId);
	void ClosePageWidget();

	paf::ui::Widget *GetPageWidget() const { return m_pageWidget; }
	bool IsActive() const { return m_active; }

	void StartBusySpinner(paf::ui::Widget *spinner, paf::ui::Widget *hideA = NULL,
			      paf::ui::Widget *hideB = NULL);
	void ShowBusyDelayWidgets();
	void HideRefreshSpinner(paf::ui::Widget *spinner, paf::ui::Widget *showA = NULL,
				paf::ui::Widget *showB = NULL);
	void ShowErrorAndFinish(SceInt32 errorCode);
	void ShowErrorDialog(SceInt32 errorCode, SceInt32 okEventId = EV_NONE,
			     paf::ui::ButtonBase *focusBtn = NULL);
	void AttachUserAvatarBg(paf::ui::Widget *bgWidget, const IntrusivePtr<UserItem> &user);
	void AdjustScrollContentHeight(paf::ui::Widget *scrollBox, float extraPadding);
	void StartPowerTickTimer();
	void StopPowerTickTimer();
	static void OnPowerTickTimer(SceInt32 type, paf::ui::Handler *self,
				     paf::ui::Event *ev, void *userData);

protected:
	paf::ui::Widget *m_pageWidget;
	paf::ui::Widget *m_busySpinner;
	paf::ui::Widget *m_busyHideA;
	paf::ui::Widget *m_busyHideB;
	SceInt32 m_pageId;
	bool m_active;
	bool m_powerTickActive;
};

class PopupPageBase : public PageBase {
public:
	PopupPageBase();
	virtual ~PopupPageBase();

	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 result, SceInt32 value);

	void OpenPopupList(paf::ui::Widget *anchor,
			   const paf::vector<ShellPopupListItem> &items,
			   SceInt32 selectedIdx = -1,
			   const wchar_t *headerText = NULL,
			   SceInt32 alignMode = 0,
			   SceInt32 extraFlags = 0,
			   float anchorOffsetX = 0.0f);

	static void StaticPopupSelect(int index, const ShellPopupListItem *item, void *ctx);
	static void StaticPopupClose(int result, void *ctx);

protected:
	paf::ui::Widget *m_popupAnchor;
	SceInt32 m_selectedValue;
};

/* --- PageManager --- */

class PageManager : public EventListener {
public:
	PageManager();
	virtual ~PageManager();
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev);

	void RegisterPage(PageBase *page);
	void DestroyAllPages();
	PageBase *FindPage(SceInt32 pageId);
	void SwitchToPage(SceInt32 pageId, const IntrusivePtr<RefObj> &param = IntrusivePtr<RefObj>());
	void DismissActivePage();
	SceInt32 GetActivePageId() const { return m_activePageId; }

private:
	paf::map<SceInt32, PageBase *> m_pages;
	SceInt32 m_activePageId;
};

/* --- SendState held inside SiDialogApp --- */

class SendState {
public:
	SendState();
	virtual ~SendState();

	void Clear();
	bool AddRecipient(const IntrusivePtr<UserItem> &user);
	bool RemoveRecipient(const paf::string &onlineId);
	bool HasRecipient(const paf::string &onlineId) const;

	SceInt32 m_flags;
	paf::vector<IntrusivePtr<UserItem> > m_selectedUsers;
	paf::vector<IntrusivePtr<UserItem> > m_initialUsers;
	paf::wstring m_messageText;
};

/* --- SiDialogApp --- */

class SiDialogApp {
public:
	explicit SiDialogApp(paf::Plugin *plugin);
	~SiDialogApp();

	SceInt32 Start(const CommonDialogInvitationParam *work,
		       const SceNpCommunicationId *commId);
	void Stop();

	void WriteResults(CommonDialogInvitationParam *work);
	void WriteSendData(CommonDialogInvitationParam *work);

	void RequestFinish(SceInt32 result, SceInt32 errorCode,
			   const paf::string &launchUri = paf::string());
	void FinishWithError(SceInt32 errorCode, SceInt32 result = SCE_COMMON_DIALOG_RESULT_ABORTED,
			     bool showErrorPage = false);

	paf::Plugin *GetPlugin() const { return m_plugin; }
	EventManager &GetEventMgr() { return m_eventMgr; }
	NetworkManager *GetNetworkMgr() { return m_networkMgr; }
	TaskManager *GetTaskMgr() { return m_taskMgr; }
	DialogManager *GetDialogMgr() { return m_dialogMgr; }
	PageManager *GetPageMgr() { return m_pageMgr; }
	SiDataManager *GetDataMgr() { return m_dataMgr; }
	SiServiceClient &GetServiceClient() { return m_serviceClient; }
	SendState &GetSendState() { return m_sendState; }

	const CommonDialogInvitationParam &GetWorkParam() const { return m_workParam; }
	const SceNpCommunicationId &GetCommId() const { return m_commId; }
	const paf::string &GetTitleId() const { return m_titleId; }
	const paf::string &GetSessionId() const { return m_sessionId; }
	const paf::string &GetLaunchUri() const { return m_launchUri; }
	const SceNpId &GetSelfNpId() const { return m_selfNpId; }
	SceInt32 GetDialogMode() const { return m_workParam.param.mode; }
	SceInt32 GetErrorCode() const { return m_errorCode; }
	SceCommonDialogResult GetResult() const { return m_result; }
	SceInt32 GetDialogStatus() const { return m_dialogStatus; }
	SceUInt32 GetMaxRecipients() const { return m_maxRecipients; }
	bool IsAddressEditable() const { return m_addressEditable; }
	bool IsAssumeSend() const { return m_assumeSend; }
	bool IsSuspendBlocked() const { return m_suspendBlocked; }

private:
	SceInt32 InitGraphics();
	SceInt32 OpenInitialPages();

	paf::Plugin *m_plugin;
	EventManager m_eventMgr;
	NetworkManager *m_networkMgr;
	TaskManager *m_taskMgr;
	DialogManager *m_dialogMgr;
	PageManager *m_pageMgr;
	SiDataManager *m_dataMgr;
	SiServiceClient m_serviceClient;
	CommonDialogInvitationParam m_workParam;
	SceNpCommunicationId m_commId;
	SceNpId m_selfNpId;
	paf::string m_titleId;
	paf::string m_sessionId;
	paf::string m_launchUri;
	SceInt32 m_errorCode;
	SceCommonDialogResult m_result;
	SceInt32 m_dialogStatus;
	SceUInt32 m_maxRecipients;
	bool m_addressEditable;
	bool m_assumeSend;
	bool m_suspendBlocked;
	bool m_graphicsInited;
	bool m_running;
	SendState m_sendState;
};

/* --- Concrete SiTask job factories (si_req_mgr.cpp) --- */

IntrusivePtr<SiTask> CreateInitTask();
IntrusivePtr<SiTask> CreateListTask(const paf::string &sinceDate, SceInt32 seenFilter);
IntrusivePtr<SiTask> CreateDetailTask(const paf::string &invId, bool fetchIcons);
IntrusivePtr<SiTask> CreateSessionInfoTask(const paf::string &sessionId, bool fetchImage);
IntrusivePtr<SiTask> CreateSendTask(bool withToken);
IntrusivePtr<SiTask> CreateUpdateFlagTask(const paf::string &invId, SceUInt32 flagsMask);
IntrusivePtr<SiTask> CreateDeleteTask(const paf::string &invId);
IntrusivePtr<SiTask> CreateJoinTask(const paf::string &sessionId);
IntrusivePtr<SiTask> CreateLeaveTask(const paf::string &sessionId, const paf::string &onlineId);

/* --- Shared UI / formatting / parental helpers (si_req_mgr.cpp) --- */

paf::wstring FormatDateTick(SceInt64 utcTickUs);
paf::wstring FormatCurrentDateTime();
bool NormalizeOnlineId(const paf::wstring &input, paf::string &outOnlineId);
bool CheckParentalControlRestricted();
paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> file, paf::Plugin *plugin,
	SceInt32 *outError, SceInt32 mode, SceInt32 kind);

/* --- Concrete UI page factories --- */

PageBase *CreateErrorOnlyPage();
PageBase *CreateInvitationGetPage();
PageBase *CreateInvitationDetailPage();
PageBase *CreateInvitationListPage();
PageBase *CreateInvitationSendPage();
PageBase *CreateAddressListPage();
PageBase *CreateOnlineIdInputPage();
PageBase *CreateMemberListPage();

SiDialogApp *GetApp();

} /* namespace si_dlg */

#endif /* INVITATION_IMPL_COMMON_H */
