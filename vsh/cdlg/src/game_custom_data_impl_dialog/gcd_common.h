/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Shared event IDs, page IDs, widget/resource hashes, data models, managers,
 * and UI page classes.
 */
#ifndef GCD_IMPL_COMMON_H
#define GCD_IMPL_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <game_custom_data_dialog.h>
#include <np/np_common.h>
#include <np/np_manager.h>
#include <np/np_basic.h>
#include <plugin.h>
#include <math/ngp/v2.h>
#include <math/ngp/v4.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/core/handler.h>
#include <widget/w_button.h>
#include <widget/w_plane_button.h>
#include <widget/w_list_view.h>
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
#include "gcd_core.h"

/* Non-SDK internal NP / Shell / WebAPI / CommonDialog imports */
extern "C" {
int sceNpBasicCheckIfPlayerIsBlocked(const SceNpId *npId, SceBool *isBlocked);
int SceNpManager_96DF1B76(SceNpCommunicationId **outCommId);
int SceNpManager_9554802B(const char *serviceName, const char *commIdStr, const char *title);
int SceNpManager_E45E4003(int *outSignedIn);
int SceNpCommonPs4_639086A3(const char *npCommId, int *outHandle);
int SceNpCommonPs4_13798894(int handle, char *outToken, SceSize bufSize);
int SceNpCommonPs4_530CAFDA(int handle);

int sceNpWebApiSendRequest(SceInt64 requestId, const void *pData, SceSize dataSize);
int sceNpWebApiGetHttpStatusCode(SceInt64 requestId, int *pStatus);
int sceNpWebApiGetErrorCode(void);
int SceNpWebApi_A11FBA1A(SceSize poolSize, void *pool, const char *name);
int SceNpWebApi_66CEC1A6(int libCtxId);
int SceNpWebApi_C42F1E67(int libCtxId);
int SceNpWebApi_B280EA3D(int libCtxId);
int SceNpWebApi_0D910413(int libCtxId, const char *pApiGroup, const char *pPath,
			 SceNpWebApiHttpMethod method,
			 const SceNpWebApiContentParameter *pContentParameter,
			 const void *extraData, SceInt64 *pRequestId);
int SceNpWebApi_BED99F66(int libCtxId);
int SceNpWebApi_1D427258(int libCtxId, int handleId);

int sceShellUtilRequestLaunchApp(const char *uri, SceUInt32 flags);
int sceAppMgrAppDataMount(SceUInt32 mountId, const char *mountPoint);
int sceAppMgrGetStatusByName(const char *name, void *statusBuf);
int sceAppMgrAppParamGetString(SceUID pid, SceInt32 param, char *str, SceSize len);
int sceRegMgrSystemParamGetInt(SceInt32 id, SceInt32 *outVal);
int sceGameCustomDataDialogAbort(void);
}

namespace gcd_dlg {

using gcd_core::RefObj;
using gcd_core::IntrusivePtr;

/* Default neutral gray panel color (0.6, 0.6, 0.6, 1.0) emitted per TU */
static const paf::math::v4 kDefaultGrayColor(0.6f, 0.6f, 0.6f, 1.0f);

/* Dialog / page / manager event IDs */
enum EventId {
	EV_NONE                       = 0,
	EV_PAGE_ACTIVATE              = 1,
	EV_PAGE_DEACTIVATE            = 2,
	EV_DIALOG_OPEN                = 3,
	EV_DIALOG_CLOSE               = 4,
	EV_DIALOG_PROGRESS            = 5,
	EV_PAGE_DISMISS               = 6,
	EV_APP_FINISH                 = 7,
	EV_SEND_CANCEL_PROGRESS       = 8,
	EV_SEND_DISCARD_CONFIRM       = 9,
	EV_SEND_ERROR_OK              = 10,
	EV_ONLINE_ID_ERROR_OK         = 11,
	EV_DETAIL_DELETE_CONFIRM      = 12,
	EV_ERROR_ONLY_OK              = 13,
	EV_GET_ERROR_OK               = 14,
	EV_TASK_INIT_DONE             = 16,
	EV_TASK_FATAL_ERROR           = 21,
	EV_TASK_SEND_DONE             = 22,
	EV_TASK_LIST_DONE             = 23,
	EV_TASK_DETAIL_DONE           = 24,
	EV_TASK_GET_DONE              = 25,
	EV_TASK_DELETE_DONE           = 26,
	EV_NET_FETCH_PROFILE          = 28,
	EV_NET_LOOKUP_NPIDS           = 29,
	EV_NET_LOOKUP_NPIDS_DONE      = 30,
	EV_NET_CHECK_BLOCKED          = 31,
	EV_NET_CHECK_BLOCKED_DONE     = 32,
	EV_NET_FETCH_TITLE_ICON       = 33,
	EV_NET_FETCH_TITLE_ICON_DONE  = 34,
	EV_NET_LOAD_IMAGE             = 35,
	EV_NET_LOAD_IMAGE_DONE        = 36,
	EV_NET_FETCH_PROFILE_DONE     = 37,
	EV_TIMER_TICK                 = 38
};

/* Logical page IDs managed by PageManager */
enum PageId {
	PAGE_ID_NONE          = 0,
	PAGE_ID_ERROR_ONLY    = 1,
	PAGE_ID_DATA_SEND     = 2,
	PAGE_ID_DATA_LIST     = 3,
	PAGE_ID_DATA_GET      = 4,
	PAGE_ID_DATA_DETAIL   = 5,
	PAGE_ID_ADDRESS_LIST  = 7,
	PAGE_ID_ONLINE_ID     = 8
};

/* Dialog control type IDs */
enum DialogCtrlType {
	DIALOG_TYPE_MSG   = 513,
	DIALOG_TYPE_ERROR = 514,
	DIALOG_TYPE_ANY_A = 0xFFFE,
	DIALOG_TYPE_ANY_B = 0xFFFF
};

/* Game Custom Data dialog error codes */
static const SceInt32 kErrLackHttpPool    = (SceInt32)0x80109301u;
static const SceInt32 kErrLackSslPool     = (SceInt32)0x80109302u;
static const SceInt32 kErrInvalidMode     = (SceInt32)0x80109303u;
static const SceInt32 kErrCommIdFailed    = (SceInt32)0x80109305u;
static const SceInt32 kErrTitleInfoFailed = (SceInt32)0x80109306u;
static const SceInt32 kErrParentalControl = (SceInt32)0x80109307u;
static const SceInt32 kErrNotSignedIn     = (SceInt32)0x8055050Bu;

/* Forward declarations */
class GcdDialogApp;
class EventManager;
class NetworkManager;
class PageManager;
class TaskManager;
class DialogManager;
class GcdDataManager;
class GcdServiceClient;
class UserItem;
class GcdItemEntry;
class IconEntry;
class DialogEvent;

GcdDialogApp *GetApp();

/* --- Event object dispatched through EventManager (40 bytes) --- */

class DialogEvent : public RefObj {
public:
	DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
		    const IntrusivePtr<RefObj> &obj);
	virtual ~DialogEvent();

	void Cancel();
	bool IsCanceled() const { return (m_flags & 1u) != 0; }
	bool IsMainThread() const { return (m_flags & 0x10000000u) != 0; }

	SceInt32 m_id;
	SceInt32 m_pad;
	SceInt64 m_valueA;
	SceInt64 m_valueB;
	IntrusivePtr<RefObj> m_obj;
	SceUInt32 m_flags;
};

/* --- Event listener interface --- */

class EventListener {
public:
	virtual ~EventListener() {}
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev) = 0;
};

/* --- EventManager (SceGameCustomDataDlgEventManager, 200 bytes) --- */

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

	static void MainThreadCallback(void *userData);
	void DispatchMainQueue();
	void DispatchToListeners(paf::list<EventListener *> &listeners,
				 const IntrusivePtr<DialogEvent> &ev);

private:
	gcd_core::LwMutex m_listenerLock;
	gcd_core::LwMutex m_mainQueueLock;
	gcd_core::LwMutex m_subQueueLock;
	gcd_core::Sema m_subSema;
	paf::list<EventListener *> m_mainListeners;
	paf::list<EventListener *> m_subListeners;
	paf::list<IntrusivePtr<DialogEvent> > m_mainQueue;
	paf::list<IntrusivePtr<DialogEvent> > m_subQueue;
	SceInt64 m_lastTickUs;
	bool m_running;
	bool m_mainCbRegistered;
};

/* --- Helper objects passed in DialogEvent payloads --- */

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

/* --- UserItem (96 bytes) & IconEntry (36 bytes) & GcdItemEntry (20 bytes) --- */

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
	void ApplyAvatarToWidget(paf::ui::Widget *widget);
	bool IsProfileLoaded() const { return m_profileLoaded; }
	void SetProfileLoaded(bool loaded) { m_profileLoaded = loaded; }
	bool IsBlocked() const { return m_blocked; }
	void SetBlocked(bool blocked) { m_blocked = blocked; }

private:
	paf::string m_onlineId;
	SceNpId m_npId;
	paf::intrusive_ptr<paf::graph::Surface> m_avatar;
	paf::intrusive_ptr<paf::graph::Surface> m_panel;
	SceUInt32 m_panelColor;
	bool m_hasNpId;
	bool m_profileLoaded;
	bool m_blocked;
};

class IconEntry : public RefObj {
public:
	IconEntry(const char *key, const paf::intrusive_ptr<paf::graph::Surface> &surface,
		  const paf::string &url);
	virtual ~IconEntry();

	paf::string m_key;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	paf::string m_url;
};

class GcdItemEntry : public RefObj {
public:
	GcdItemEntry(gcd_core::GcdItem *item, bool isDetail);
	virtual ~GcdItemEntry();

	gcd_core::GcdItem *GetItem() const { return m_item.Get(); }
	IntrusivePtr<UserItem> GetSender() const { return m_sender; }
	bool IsDetail() const { return m_isDetail; }
	bool IsExpired() const;
	bool IsVitaSupported() const;
	bool IsMarkedDeleted() const { return m_markedDeleted; }
	void SetMarkedDeleted(bool del) { m_markedDeleted = del; }

private:
	IntrusivePtr<gcd_core::GcdItem> m_item;
	IntrusivePtr<UserItem> m_sender;
	bool m_isDetail;
	bool m_markedDeleted;
};

/* --- NetworkManager (SceGameCustomDataDlgNetworkManager, 136 bytes) --- */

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

/* --- Task base & TaskManager (88 bytes) --- */

class GcdTask : public RefObj {
public:
	GcdTask();
	virtual ~GcdTask();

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

	SceInt32 Enqueue(const IntrusivePtr<GcdTask> &task);
	void CancelTasks(SceInt32 taskType = -1);

private:
	paf::thread::Mutex m_lock;
	paf::thread::Semaphore m_sema;
	paf::list<IntrusivePtr<GcdTask> > m_queue;
	IntrusivePtr<GcdTask> m_current;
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
	SceInt32 m_handle;
};

class ErrorDialogCtrl : public DialogCtrlBase {
public:
	ErrorDialogCtrl();
	virtual ~ErrorDialogCtrl();

	virtual SceInt32 GetDialogType() const { return DIALOG_TYPE_ERROR; }
	virtual SceInt32 Open(const IntrusivePtr<DialogOpenPayload> &param);
	virtual void Close();

	static void OnDialogCallback(SceInt32 eventId, void *userData);
	void HandleCallback(SceInt32 value, SceInt32 button);

private:
	SceInt32 m_okEventId;
	SceInt32 m_cancelEventId;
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

	static void OnDialogCallback(SceInt32 eventId, void *userData);
	void HandleCallback(SceInt32 value, SceInt32 button);

private:
	SceInt32 m_okEventId;
	SceInt32 m_cancelEventId;
	bool m_hasProgress;
	bool m_hideCancel;
};

class DialogManager : public EventListener {
public:
	DialogManager();
	virtual ~DialogManager();
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev);

	void OpenDialog(const IntrusivePtr<DialogOpenPayload> &param);
	void CloseDialog(SceInt32 type = DIALOG_TYPE_ANY_B);
	void UpdateProgress(SceInt32 percent);
	bool HasActiveDialog() const { return m_active.Get() != NULL; }

private:
	IntrusivePtr<DialogCtrlBase> m_active;
	paf::list<IntrusivePtr<DialogOpenPayload> > m_pending;
};

/* --- GcdDataManager (160 bytes) --- */

class GcdDataManager {
public:
	GcdDataManager();
	~GcdDataManager();

	void ClearAll();

	/* User cache */
	IntrusivePtr<UserItem> GetOrCreateUser(const char *onlineId, const SceNpId *npId = NULL);
	IntrusivePtr<UserItem> FindUser(const char *onlineId);

	/* List items (max 100) */
	void AddOrUpdateListItem(const IntrusivePtr<GcdItemEntry> &entry);
	void FinalizeListRefresh(bool pruneDeleted);
	void MarkAllListItemsDeleted();
	void RemoveListItemById(const paf::string &itemId);
	paf::vector<IntrusivePtr<GcdItemEntry> > GetListSnapshot();
	SceSize GetListCount();

	/* Current detail item */
	IntrusivePtr<GcdItemEntry> GetDetailItem();
	void SetDetailItem(const IntrusivePtr<GcdItemEntry> &entry);

	/* Icon / thumbnail caches */
	IntrusivePtr<IconEntry> GetThumbnail();
	void SetThumbnail(const IntrusivePtr<IconEntry> &icon);
	IntrusivePtr<IconEntry> GetIndexIcon();
	void SetIndexIcon(const IntrusivePtr<IconEntry> &icon);

	IntrusivePtr<IconEntry> FindTitleIcon(const paf::string &titleId);
	void PutTitleIcon(const paf::string &titleId, const IntrusivePtr<IconEntry> &icon);

private:
	paf::thread::RMutex m_userLock;
	paf::thread::RMutex m_itemLock;
	paf::thread::RMutex m_iconLock;
	paf::map<paf::string, IntrusivePtr<UserItem> > m_users;
	paf::vector<IntrusivePtr<GcdItemEntry> > m_items;
	IntrusivePtr<GcdItemEntry> m_detailItem;
	IntrusivePtr<IconEntry> m_thumbnail;
	IntrusivePtr<IconEntry> m_indexIcon;
	paf::map<paf::string, IntrusivePtr<IconEntry> > m_titleIcons;
};

/* --- Request waiter / manager & GcdServiceClient (80 bytes) --- */

class GcdReqWaiter : public RefObj {
public:
	GcdReqWaiter();
	virtual ~GcdReqWaiter();

	SceInt32 Wait();
	void Complete(SceInt32 result);

private:
	paf::thread::Mutex m_lock;
	paf::thread::Semaphore m_sema;
	SceInt32 m_result;
	bool m_done;
};

class GcdReqManager {
public:
	GcdReqManager();
	~GcdReqManager();

	paf::thread::RMutex &GetLock() { return m_lock; }
	IntrusivePtr<GcdReqWaiter> Register(SceInt32 reqId);
	SceInt32 WaitAndRemove(const IntrusivePtr<GcdReqWaiter> &waiter);
	void NotifyResult(SceInt32 reqId, SceInt32 result);
	void CancelAll();

private:
	paf::thread::RMutex m_lock;
	paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> > m_waiters;
};

class GcdServiceClient {
public:
	GcdServiceClient();
	~GcdServiceClient();

	SceInt32 CreateCore();
	void DestroyCore();
	SceInt32 Initialize();
	void AbortAll();

	SceInt32 FetchItemList(SceInt32 offset, SceInt32 limit);
	SceInt32 SendItem(const gcd_core::IGcdSendParam *param, bool withToken);
	SceInt32 FetchItemDetail(const char *itemId, SceUInt32 fieldsMask);
	SceInt32 UpdateItemFlag(const char *itemId, SceUInt32 flagsMask);
	SceInt32 DeleteItem(const char *itemId);
	SceInt32 FetchIndexIcon(const char *itemId);
	SceInt32 FetchThumbnail(const char *itemId);
	SceInt32 GetSendProgress(SceSize *outSent, SceSize *outTotal);

	static void StaticCoreCallback(const gcd_core::GcdCallbackEvent *ev, void *userData);
	void OnCoreCallback(const gcd_core::GcdCallbackEvent *ev);

	static int StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
				       SceNpWebApiHttpMethod method,
				       const SceNpWebApiContentParameter *content,
				       const void *extraData, SceInt64 *outReqId);
	static int StaticCreateHandle(int libCtxId);
	static int StaticDeleteHandle(int libCtxId, int handleId);

private:
	void OnListCallback(const gcd_core::GcdCallbackEvent *ev);
	void OnSendCallback(const gcd_core::GcdCallbackEvent *ev);
	void OnDetailCallback(const gcd_core::GcdCallbackEvent *ev);
	void OnIndexIconCallback(const gcd_core::GcdCallbackEvent *ev);
	void OnThumbnailCallback(const gcd_core::GcdCallbackEvent *ev);

	bool m_coreCreated;
	bool m_webApiInited;
	SceInt32 m_libCtxId;
	gcd_core::IGcdCore *m_core;
	GcdReqManager m_reqMgr;
	SceInt32 m_activeCount;
};

/* --- PageBase (9-slot vtable) & PopupPageBase (10-slot vtable) --- */

class PageBase : public EventListener, public paf::ui::EventListener {
public:
	PageBase();
	virtual ~PageBase();

	virtual SceInt32 GetPageId() const = 0;
	virtual paf::IDParam GetPageResourceId() const = 0;
	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param);
	virtual void OnDeactivate(SceInt32 toPageId);
	virtual void OnClosePage();

	void Activate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param);
	void Deactivate(SceInt32 toPageId);
	void ClosePageWidget();

	bool IsActive() const { return (m_stateFlags & 1u) != 0; }
	paf::ui::Widget *GetPageWidget() const { return m_pageWidget; }

	/* Common UI helpers from 0x810207e8..0x81021ecc */
	void ShowBusyDelayWidgets();
	void StartBusySpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
			      paf::ui::Widget *refreshBtn);
	void StopBusySpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
			     paf::ui::Widget *refreshBtn);
	void HideRefreshSpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
				paf::ui::Widget *refreshBtn);
	void ShowErrorAndFinish(SceInt32 errorCode);
	void ShowErrorDialog(SceInt32 errorCode, SceInt32 okEventId,
			     paf::ui::ButtonBase *reEnableBtn = NULL);
	void AdjustScrollContentHeight(paf::ui::Widget *child, float extraHeight);
	void AttachUserAvatarBg(paf::ui::Widget *widget, const IntrusivePtr<UserItem> &user);
	void StartPowerTickTimer();
	void StopPowerTickTimer();

	static void OnBusyDelayTimer(SceInt32 type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData);
	static void OnPowerTickTimer(SceInt32 type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData);
	static void OnCloseAnimFinished(SceInt32 type, paf::ui::Handler *self,
					paf::ui::Event *e, void *userData);

protected:
	paf::ui::Widget *m_pageWidget;
	SceUInt32 m_stateFlags;
	paf::ui::Widget *m_busyShowWidget;
	paf::ui::Widget *m_busyHideWidget;
	SceUInt32 m_powerTickElapsedMs;
	SceInt32 m_busyTimerId;
};

class PopupPageBase : public PageBase {
public:
	PopupPageBase();
	virtual ~PopupPageBase();

	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 result, SceInt32 value);

	void OpenPopupList(paf::ui::Widget *anchor,
			   const paf::vector<ShellPopupListItem> &items,
			   SceInt32 popupMode, const wchar_t *title = NULL,
			   SceInt32 focusIndex = 0, SceInt32 anchorOffsetY = 0,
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

/* --- SendState held inside GcdDialogApp --- */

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

/* --- GcdDialogApp (2792 bytes) --- */

class GcdDialogApp {
public:
	explicit GcdDialogApp(paf::Plugin *plugin);
	~GcdDialogApp();

	SceInt32 Start(const CommonDialogGameCustomDataParam *work,
		       const SceNpCommunicationId *commId);
	void Stop();

	void WriteResults(CommonDialogGameCustomDataParam *work);
	void WriteSendData(CommonDialogGameCustomDataParam *work);

	void RequestFinish(SceInt32 dialogResult, SceInt32 errorCode,
			   const paf::string &launchUri = paf::string());
	void FinishWithError(SceInt32 errorCode, SceInt32 dialogResult = SCE_COMMON_DIALOG_RESULT_OK,
			     bool abortDialog = false);

	paf::Plugin *GetPlugin() const { return m_plugin; }
	const CommonDialogGameCustomDataParam &GetWorkParam() const { return m_workParam; }
	const SceGameCustomDataDialogParam &GetDialogParam() const { return m_workParam.param; }
	const SceNpCommunicationId &GetCommId() const { return m_commId; }
	const paf::string &GetCommIdStr() const { return m_commIdStr; }
	const paf::string &GetTitleId() const { return m_titleId; }
	const paf::string &GetTitleName() const { return m_titleName; }
	const paf::string &GetLaunchUri() const { return m_launchUri; }
	void SetLaunchUri(const paf::string &uri) { m_launchUri = uri; }
	SceUID GetMainThreadId() const { return m_mainThreadId; }

	EventManager &GetEventMgr() { return m_eventMgr; }
	GcdServiceClient &GetServiceClient() { return m_serviceClient; }
	TaskManager *GetTaskMgr() const { return m_taskMgr; }
	PageManager *GetPageMgr() const { return m_pageMgr; }
	DialogManager *GetDialogMgr() const { return m_dialogMgr; }
	NetworkManager *GetNetworkMgr() const { return m_networkMgr; }
	GcdDataManager *GetDataMgr() const { return m_dataMgr; }
	SendState &GetSendState() { return m_sendState; }

	SceInt32 GetErrorCode() const { return m_errorCode; }
	SceInt32 GetDialogResult() const { return m_dialogResult; }
	SceInt32 GetStatus() const { return m_status; }

private:
	void InitGraphics();
	void TermGraphics();
	SceInt32 OpenInitialPages();

	paf::Plugin *m_plugin;
	CommonDialogGameCustomDataParam m_workParam;
	SceInt32 m_dialogResult;
	SceNpCommunicationId m_commId;
	paf::string m_commIdStr;
	SceUID m_mainThreadId;
	paf::string m_titleId;
	paf::string m_titleName;
	paf::string m_launchUri;
	EventManager m_eventMgr;
	GcdServiceClient m_serviceClient;
	TaskManager *m_taskMgr;
	PageManager *m_pageMgr;
	DialogManager *m_dialogMgr;
	NetworkManager *m_networkMgr;
	GcdDataManager *m_dataMgr;
	SceInt32 m_errorCode;
	SceInt32 m_status;
	bool m_graphicsInited;
	SendState m_sendState;
};

/* --- Concrete GcdTask job factories (gcd_req_mgr.cpp) --- */

IntrusivePtr<GcdTask> CreateInitTask();
IntrusivePtr<GcdTask> CreateListTask(SceInt32 offset, SceInt32 limit);
IntrusivePtr<GcdTask> CreateDetailTask(const paf::string &itemId, bool fetchIcons);
IntrusivePtr<GcdTask> CreateSendTask(bool withToken);
IntrusivePtr<GcdTask> CreateUpdateFlagTask(const paf::string &itemId, SceUInt32 flagsMask);
IntrusivePtr<GcdTask> CreateDeleteTask(const paf::string &itemId);
IntrusivePtr<GcdTask> CreateGetTask(const paf::string &itemId);

/* --- Shared UI / formatting / parental helpers (gcd_req_mgr.cpp) --- */

paf::wstring FormatDateTick(SceInt64 utcTickUs);
paf::wstring FormatCurrentDateTime();
bool NormalizeOnlineId(const paf::wstring &input, paf::string &outOnlineId);
bool CheckParentalControlRestricted();
paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> file, paf::Plugin *plugin,
	SceInt32 *outError, SceInt32 mode, SceInt32 kind);

/* --- Concrete UI page factories --- */

PageBase *CreateErrorOnlyPage();
PageBase *CreateDataSendPage();
PageBase *CreateDataListPage();
PageBase *CreateDataGetPage();
PageBase *CreateDataDetailPage();
PageBase *CreateAddressListPage();
PageBase *CreateOnlineIdInputPage();

} /* namespace gcd_dlg */

#endif /* GCD_IMPL_COMMON_H */
