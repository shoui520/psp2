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
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <file/httpfile.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/core/handler.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_appicon_simple.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <popup_list.h>
#include "../cdlg_mgr/common_dialog_mgr.h"
#include "../cdlg_main/common_dialog_main.h"
#include "gcd_core.h"

/* Non-SDK internal NP / Shell / WebAPI / CommonDialog imports */
extern "C" {
struct SceShellUtilLaunchAppParam {
	const char *cmd;
};

int sceNpBasicCheckIfPlayerIsBlocked(const SceNpId *npId, SceBool *isBlocked);
int SceNpManager_96DF1B76(SceNpCommunicationId **outCommId);
int SceNpManager_9554802B(const char *serviceName, const char *commIdStr, const char *title);
int SceNpManager_E45E4003(int *outSignedIn);
int SceNpCommonPs4_639086A3(const void *param);
int SceNpCommonPs4_13798894(int handle, const char *onlineId, char *outToken, int flags);
int SceNpCommonPs4_530CAFDA(int handle);

int sceNpWebApiSendRequest(SceInt64 requestId, const void *pData, SceSize dataSize);
int sceNpWebApiGetHttpStatusCode(SceInt64 requestId, int *pStatus);
int sceNpWebApiGetErrorCode(int statusCode, const void *body, SceSize bodySize);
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

int sceShellUtilRequestLaunchApp(const SceShellUtilLaunchAppParam *param);
int sceAppMgrAppDataMount(SceUInt32 mountId, const char *mountPoint);
int sceAppMgrGetStatusByName(const char *name, void *statusBuf);
int sceAppMgrAppParamGetString(SceUID pid, SceInt32 param, char *str, SceSize len);
int sceRegMgrSystemParamGetInt(SceInt32 id, SceInt32 *outVal);
int sceGameCustomDataDialogAbort(void);
}

namespace gcd_dlg {

using gcd_core::IntrusivePtr;

/* Dialog-layer reference-counted base class (distinct vtable from gcd_core::RefObj) */
class RefObj {
public:
	RefObj() : m_refCount(0) {}
	virtual ~RefObj() {}

	void AddRef()
	{
		sceAtomicMemoryBarrier();
		sceAtomicIncrement32Relaxed(&m_refCount);
		sceAtomicMemoryBarrier();
	}

	void Release()
	{
		sceAtomicMemoryBarrier();
		SceInt32 prev = sceAtomicDecrement32Relaxed(&m_refCount);
		sceAtomicMemoryBarrier();
		if (prev - 1 <= 0)
			delete this;
	}

private:
	volatile SceInt32 m_refCount;
};

/* Default neutral gray panel color (0.6, 0.6, 0.6, 1.0) emitted per TU */
static const paf::math::v4 kDefaultGrayColor(0.6f, 0.6f, 0.6f, 1.0f);

/* Sony's 3-call FindChild + IsInherit cast pattern */
#define GCD_FIND_CHILD_CAST(parent, hash, Type) \
	(((parent)->FindChild(paf::IDParam(hash), 0) != NULL && \
	  (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(Type::TypeName())) \
	 ? static_cast<Type *>((parent)->FindChild(paf::IDParam(hash), 0)) : NULL)

/* Dialog / page / manager event IDs (exact Sony values) */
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
	EV_GET_ERROR_OK               = 13,
	EV_ERROR_ONLY_OK              = 14,
	EV_SEND_PROGRESS              = 16,
	EV_TASK_CANCEL                = 18,
	EV_TASK_INIT_DONE             = 21,
	EV_TASK_SEND_DONE             = 22,
	EV_TASK_LIST_DONE             = 23,
	EV_TASK_DETAIL_DONE           = 24,
	EV_TASK_INDEX_ICON_DONE       = 25,
	EV_TASK_THUMBNAIL_DONE        = 26,
	EV_TASK_UPDATE_FLAG_DONE      = 27,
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

/* Task type bitmasks */
enum TaskTypeBit {
	TASK_BIT_NONE        = 0,
	TASK_BIT_SEND        = 2,
	TASK_BIT_LIST        = 4,
	TASK_BIT_DETAIL      = 8,
	TASK_BIT_INIT        = 16,
	TASK_BIT_INDEX_ICON  = 32,
	TASK_BIT_THUMBNAIL   = 64,
	TASK_BIT_UPDATE_FLAG = 128,
	TASK_BIT_ALL         = -1
};

/* Game Custom Data dialog error codes */
static const SceInt32 kErrLackHttpPool    = (SceInt32)0x80109301u;
static const SceInt32 kErrLackSslPool     = (SceInt32)0x80109302u;
static const SceInt32 kErrInvalidMode     = (SceInt32)0x80109303u;
static const SceInt32 kErrCommIdFailed    = (SceInt32)0x80109305u;
static const SceInt32 kErrTitleInfoFailed = (SceInt32)0x80109306u;
static const SceInt32 kErrParentalControl = (SceInt32)0x80109307u;
static const SceInt32 kErrNotSignedIn     = (SceInt32)0x8055050Bu;
static const SceInt32 kErrThreadStart     = (SceInt32)0x8001000Bu;

/* Plugin state slice stored inside CommonDialogGameCustomDataParam (+0xCC, 2192B) */
struct GameCustomDataPluginState {
	SceInt32 dialogStatus;
	SceNpId addresses[SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER];
	SceUInt32 addressCount;
	SceNpId sentNpId[SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER];
	SceUInt32 sentNpIdCount;
	wchar_t savedBody[513];
	SceUInt16 reservedPad;
};

typedef char CheckGcdPluginStateSize[sizeof(GameCustomDataPluginState) == 2192 ? 1 : -1];

/* Cached profile avatar + panel surface pair */
struct ProfileTextures {
	paf::intrusive_ptr<paf::graph::Surface> avatar;
	paf::intrusive_ptr<paf::graph::Surface> panel;

	~ProfileTextures()
	{
		panel.clear();
		avatar.clear();
	}
};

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
class PageBase;
class DialogCtrlBase;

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
	IntrusivePtr<RefObj> GetObject() const { return m_obj; }

	SceInt32 m_id;
	SceInt32 m_pad;
	SceInt64 m_valueA;
	SceInt64 m_valueB;
	IntrusivePtr<RefObj> m_obj;
	SceUInt32 m_flags;
};

/* --- Event listener interface --- */

class EventListener : public RefObj {
public:
	virtual ~EventListener() {}
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev) = 0;
};

/* --- EventManager (SceGameCustomDataDlgEventManager, 200 bytes) --- */

class EventManager : public paf::thread::Thread {
public:
	EventManager();
	virtual ~EventManager();
	virtual void EntryFunction();

	SceInt32 Start();
	SceInt32 Stop();

	void AddListener(EventListener *listener);
	void RemoveListener(EventListener *listener);
	void ClearListeners();

	void PostSub(SceInt32 id, SceInt64 valueA = 0, SceInt64 valueB = 0,
		     IntrusivePtr<RefObj> obj = IntrusivePtr<RefObj>());
	void PostMain(const IntrusivePtr<DialogEvent> &ev);
	void PostMain(SceInt32 id, SceInt64 valueA = 0, SceInt64 valueB = 0,
		      IntrusivePtr<RefObj> obj = IntrusivePtr<RefObj>());

	void DispatchEvent(IntrusivePtr<DialogEvent> ev);
	void ProcessMainQueue();
	static void MainThreadCallback(void *userData);

private:
	IntrusivePtr<DialogEvent> PopSubEvent();

	paf::list<IntrusivePtr<EventListener> > m_listeners;
	gcd_core::Mutex m_listenerMutex;
	paf::list<IntrusivePtr<DialogEvent> > m_mainQueue;
	gcd_core::Mutex m_mainMutex;
	paf::list<IntrusivePtr<DialogEvent> > m_subQueue;
	gcd_core::Semaphore m_subSema;
	gcd_core::Mutex m_subMutex;
	SceInt64 m_lastTickUs;
	bool m_started;
};

/* --- Helper objects passed in DialogEvent payloads --- */

class StringPayload : public RefObj {
public:
	StringPayload() {}
	explicit StringPayload(const paf::string &s) : m_str(s) {}
	explicit StringPayload(const char *s) : m_str(s != NULL ? s : "") {}
	virtual ~StringPayload() {}
	paf::string m_str;
};

class IconEntry : public RefObj {
public:
	__attribute__((always_inline)) inline IconEntry(
		const char *key, const paf::intrusive_ptr<paf::graph::Surface> &surface,
		const paf::string &url)
		: m_key(key != NULL ? key : ""),
		  m_surface(surface),
		  m_url(url)
	{
	}
	virtual ~IconEntry();

	paf::string m_key;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	paf::string m_url;
};

/* --- UserItem (96 bytes) & GcdItemEntry (20 bytes) --- */

class UserItem : public RefObj {
public:
	UserItem(const char *onlineId, bool isSelf = false);
	virtual ~UserItem();

	paf::wstring GetOnlineIdWide() const;
	void SetNpId(const SceNpId &npId);
	bool HasResolvedNpId() const;
	bool UpdateProfile(const char *avatarUrl, const char *panelUrl,
			   const SceUInt32 *panelColor, const SceUInt8 *plusFlag);
	void ApplyToWidgets(paf::Plugin *plugin, paf::ui::Widget *avatarWidget,
			    paf::ui::Widget *panelWidget, paf::ui::Widget *bannerWidget,
			    paf::ui::Widget *colorWidget);
	void SetTextures(const paf::common::WeakPtr<ProfileTextures> &textures);
	void ApplyPanelColor(paf::ui::Widget *widget, bool brighten);

	const paf::string &GetOnlineId() const { return m_onlineId; }
	const SceNpId &GetNpId() const { return m_npId; }

	SceUInt32 m_flags;
	paf::string m_onlineId;
	SceNpId m_npId;
	paf::string m_avatarUrl;
	paf::string m_panelUrl;
	SceUInt32 m_panelColor;
	SceUInt8 m_plusFlag;
	paf::common::WeakPtr<ProfileTextures> m_textures;
};

class GcdItemEntry : public RefObj {
public:
	GcdItemEntry(gcd_core::GcdItem *item, bool isDetail);
	virtual ~GcdItemEntry();

	gcd_core::GcdItem *GetItem() const { return m_item.Get(); }
	IntrusivePtr<UserItem> GetSender() const { return m_sender; }
	bool IsDetail() const { return m_isDetail; }
	bool IsExpired() const;
	bool HasVitaPlatform() const;
	bool IsVitaSupported() const;
	bool HasPs4Platform() const;
	bool IsStale() const { return m_stale; }
	void SetStale(bool stale) { m_stale = stale; }

	IntrusivePtr<gcd_core::GcdItem> m_item;
	IntrusivePtr<UserItem> m_sender;
	bool m_isDetail;
	bool m_reserved;
	bool m_stale;
};

} /* namespace gcd_dlg */

PAF_VECTOR_NOINLINE_DTOR_TYPE(gcd_core::IntrusivePtr<gcd_dlg::UserItem>)
PAF_VECTOR_NOINLINE_CLEAR(gcd_core::IntrusivePtr<gcd_dlg::UserItem>, paf::allocator<gcd_core::IntrusivePtr<gcd_dlg::UserItem> >)
PAF_VECTOR_NOINLINE_PUSH_BACK(gcd_core::IntrusivePtr<gcd_dlg::GcdItemEntry>, paf::allocator<gcd_core::IntrusivePtr<gcd_dlg::GcdItemEntry> >)

namespace gcd_dlg {

class UserItemListPayload : public RefObj {
public:
	UserItemListPayload() {}
	explicit UserItemListPayload(const paf::vector<IntrusivePtr<UserItem> > &items)
		: m_items(items) {}
	virtual ~UserItemListPayload() {}
	paf::vector<IntrusivePtr<UserItem> > m_items;
};

/* --- NetworkManager (SceGameCustomDataDlgNetworkManager, 136 bytes) --- */

class NetworkManager : public EventListener, public paf::thread::Thread {
public:
	NetworkManager();
	virtual ~NetworkManager();
	virtual void EntryFunction();
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);

	SceInt32 Start();
	void Stop();

	static paf::intrusive_ptr<paf::graph::Surface> LoadHttpImage(
		paf::common::SharedPtr<paf::HttpFile> file, const char *url,
		paf::Plugin *plugin, SceInt32 *outErr, void *cancelCtx, SceInt32 mode);

private:
	void HandleFetchProfiles(const paf::vector<IntrusivePtr<UserItem> > &users);

	IntrusivePtr<DialogEvent> m_activeEvent;
	paf::list<IntrusivePtr<DialogEvent> > m_queue;
	gcd_core::Semaphore m_sema;
	gcd_core::Mutex m_mutex;
	paf::vector<IntrusivePtr<UserItem> > m_pendingUsers;
	paf::list<paf::common::SharedPtr<ProfileTextures> > m_profileCache;
	SceInt32 m_titleCtxId;
	bool m_started;
	paf::common::SharedPtr<paf::HttpFile> m_httpFile;
	static bool s_aborted;
};

/* --- Task base & TaskManager (88 bytes) --- */

class GcdTask : public RefObj {
public:
	GcdTask();
	virtual ~GcdTask();

	virtual SceInt32 GetTypeBit() const { return 1; }
	virtual SceInt32 GetDoneEventId() const { return 0; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev) = 0;
	virtual SceInt32 OnCancel() { return 0; }
	virtual bool MatchesTask(const IntrusivePtr<GcdTask> &other);

	void Cancel();
	bool PruneQueueAndCurrent(paf::list<IntrusivePtr<GcdTask> > &queue,
				  const IntrusivePtr<GcdTask> &current);

	bool IsCanceled() const { return m_canceled; }
	SceInt32 GetTaskId() const { return m_taskId; }
	void SetTaskId(SceInt32 id) { m_taskId = id; }

	SceInt32 m_taskId;
	paf::string m_itemId;
	IntrusivePtr<GcdItemEntry> m_entry;
	bool m_canceled;
};

class TaskManager : public EventListener, public paf::thread::Thread {
public:
	TaskManager();
	virtual ~TaskManager();
	virtual void EntryFunction();
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);

	SceInt32 Start();
	void Stop();

	IntrusivePtr<GcdTask> GetCurrentTask();
	IntrusivePtr<GcdTask> Enqueue(IntrusivePtr<GcdTask> task);
	void CancelByMask(SceInt32 mask);

private:
	void HandleCancelEvent(IntrusivePtr<DialogEvent> ev);
	SceInt32 OnSubEvent(IntrusivePtr<DialogEvent> ev);
	IntrusivePtr<GcdTask> EnqueueInternal(IntrusivePtr<GcdTask> task, bool front);
	void RunTask(IntrusivePtr<GcdTask> task);
	IntrusivePtr<GcdTask> PopNextTask();

	IntrusivePtr<GcdTask> m_current;
	paf::list<IntrusivePtr<GcdTask> > m_queue;
	paf::thread::Mutex m_lock;
	paf::thread::Semaphore m_sema;
	IntrusivePtr<RefObj> m_reserved;
	bool m_started;
};

/* --- DialogCtrlBase, ErrorDialogCtrl, MsgDialogCtrl, DialogManager --- */

class DialogCtrlBase : public RefObj {
public:
	DialogCtrlBase();
	virtual ~DialogCtrlBase();

	virtual SceInt32 GetDialogId() = 0;
	virtual SceInt32 GetTypeId() { return 0; }
	virtual SceInt32 OpenImpl(PageBase *owner) = 0;
	virtual SceInt32 CloseImpl() = 0;

	SceInt32 Open(PageBase *owner);
	SceInt32 Close();

protected:
	PageBase *m_owner;
	PageBase *m_activeOwner;
};

class ErrorDialogCtrl : public DialogCtrlBase {
public:
	ErrorDialogCtrl(SceInt32 errorCode, const paf::wstring &message,
			SceInt32 okEvent, SceInt32 cancelEvent);
	virtual ~ErrorDialogCtrl();

	virtual SceInt32 GetDialogId() { return m_unusedId; }
	virtual SceInt32 GetTypeId();
	virtual SceInt32 OpenImpl(PageBase *owner);
	virtual SceInt32 CloseImpl();

	void OnDialogButton(SceInt32 value, SceInt32 button);

private:
	SceInt32 m_unusedId;
	paf::wstring m_message;
	SceInt32 m_errorCode;
	SceInt32 m_okEvent;
	SceInt32 m_cancelEvent;
};

class MsgDialogCtrl : public DialogCtrlBase {
public:
	MsgDialogCtrl(SceUInt32 msgResId, CommonGuiDialogLayout layout,
		      SceInt32 okEvent, SceInt32 cancelEvent);
	virtual ~MsgDialogCtrl();

	virtual SceInt32 GetDialogId() { return m_dialogId; }
	virtual SceInt32 GetTypeId();
	virtual SceInt32 OpenImpl(PageBase *owner);
	virtual SceInt32 CloseImpl();

	void SetProgress(SceInt32 percent);
	void OnDialogButton(SceInt32 value, SceInt32 button);

private:
	SceUInt32 m_msgResId;
	CommonGuiDialogLayout m_layout;
	SceInt32 m_dialogId;
	SceInt32 m_reserved;
	SceInt32 m_okEvent;
	SceInt32 m_cancelEvent;
	bool m_cancelShown;
};

class DialogManager : public EventListener {
public:
	DialogManager();
	virtual ~DialogManager();

	void Register();
	void Unregister();
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);

	void OpenDialog(IntrusivePtr<DialogCtrlBase> ctrl, IntrusivePtr<PageBase> owner);
	void CloseDialog(SceInt32 dialogType = DIALOG_TYPE_ANY_B);

private:
	void CloseInternal(SceInt32 dialogType);
	void OpenInternal(IntrusivePtr<DialogCtrlBase> ctrl, IntrusivePtr<PageBase> owner);
	void OpenChecked(IntrusivePtr<DialogCtrlBase> ctrl, IntrusivePtr<PageBase> owner);

	IntrusivePtr<DialogCtrlBase> m_current;
	bool m_registered;
};

/* --- GcdDataManager (160 bytes) --- */

class GcdDataManager : public RefObj {
public:
	GcdDataManager();
	virtual ~GcdDataManager();

	void Initialize();
	void Terminate();

	bool IsSignedIn() const { return m_signedIn; }
	bool IsDbCorrupt() const { return m_dbCorrupt; }
	void SetDbCorrupt(bool corrupt) { m_dbCorrupt = corrupt; }

	IntrusivePtr<UserItem> GetSelfUser();
	IntrusivePtr<UserItem> GetOrCreateUser(const char *onlineId);

	paf::vector<IntrusivePtr<GcdItemEntry> > GetListSnapshot(bool *outHasStale = NULL);
	void AddOrUpdateListItem(IntrusivePtr<GcdItemEntry> entry);
	void SetAllStale(bool stale);
	void FinalizeListRefresh(bool pruneStale);

	IntrusivePtr<GcdItemEntry> GetDetailItem();
	void SetDetailItem(IntrusivePtr<GcdItemEntry> entry);

	IntrusivePtr<IconEntry> GetIndexIcon();
	void SetIndexIcon(IntrusivePtr<IconEntry> icon);
	IntrusivePtr<IconEntry> GetThumbnail();
	void SetThumbnail(IntrusivePtr<IconEntry> icon);

private:
	IntrusivePtr<UserItem> m_selfUser;
	paf::map<paf::string, IntrusivePtr<UserItem> > m_users;
	paf::thread::RMutex m_userLock;
	IntrusivePtr<GcdItemEntry> m_detailItem;
	paf::vector<IntrusivePtr<GcdItemEntry> > m_items;
	paf::thread::RMutex m_itemLock;
	IntrusivePtr<IconEntry> m_indexIcon;
	IntrusivePtr<IconEntry> m_thumbnail;
	paf::thread::RMutex m_iconLock;
	bool m_signedIn;
	bool m_dbCorrupt;
};

/* --- Request waiter / manager & GcdServiceClient (80 bytes) --- */

class GcdReqWaiter : public RefObj {
public:
	GcdReqWaiter();
	virtual ~GcdReqWaiter();

	paf::thread::Semaphore m_sema;
	bool m_waiting;
	SceInt32 m_result;
};

class GcdReqManager : public RefObj {
public:
	GcdReqManager();
	virtual ~GcdReqManager();

	__attribute__((noinline)) paf::thread::RMutex &GetLock() { return m_lock; }
	IntrusivePtr<GcdReqWaiter> Register(SceInt32 reqId);
	SceInt32 FindReqId(IntrusivePtr<GcdReqWaiter> waiter);
	SceInt32 Wait(IntrusivePtr<GcdReqWaiter> waiter);
	void NotifyResult(SceInt32 reqId, SceInt32 result);

	SceInt32 GetActiveReqId() const { return m_activeReqId; }
	void SetActiveReqId(SceInt32 reqId) { m_activeReqId = reqId; }

private:
	paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> > m_waiters;
	paf::thread::RMutex m_lock;
	SceInt32 m_activeReqId;
};

class GcdServiceClient {
public:
	GcdServiceClient();
	~GcdServiceClient();

	SceInt32 CreateCore();
	void DestroyCore();
	void AbortCurrent();
	SceInt32 Initialize();

	SceInt32 SendItem();
	SceInt32 FetchItemList();
	SceInt32 FetchItemDetail(const char *itemId);
	SceInt32 FetchIndexIcon(const char *itemId);
	SceInt32 FetchThumbnail(const char *itemId);
	SceInt32 UpdateItemFlag(const char *itemId, SceInt32 flagKind);

	static void StaticCoreCallback(const gcd_core::GcdCallbackEvent *ev, void *userData);
	void OnCoreCallback(const gcd_core::GcdCallbackEvent *ev);

	static int StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
				       SceNpWebApiHttpMethod method,
				       const SceNpWebApiContentParameter *content,
				       const void *extraData, SceInt64 *outReqId);
	static int StaticCreateHandle(int libCtxId);
	static int StaticDeleteHandle(int libCtxId, int handleId);

private:
	void OnSendProgress(const gcd_core::GcdCallbackEvent *ev);
	void OnIndexIconCallback(const gcd_core::GcdCallbackEvent *ev);
	void OnThumbnailCallback(const gcd_core::GcdCallbackEvent *ev);
	void OnDetailCallback(const gcd_core::GcdCallbackEvent *ev);
	void OnListCallback(const gcd_core::GcdCallbackEvent *ev);

	bool m_coreCreated;
	bool m_initialized;
	SceInt32 m_libCtxId;
	gcd_core::IGcdCore *m_core;
	GcdReqManager m_reqMgr;
};

class GcdSendParamWrapper : public gcd_core::IGcdSendParam {
public:
	GcdSendParamWrapper();
	virtual ~GcdSendParamWrapper();

	virtual SceSize GetRecipientCount() const { return m_recipients.size(); }
	virtual const char *GetRecipient(SceSize idx) const { return m_recipients[idx].c_str(); }
	virtual const char *GetMessage() const { return m_message.c_str(); }
	virtual const char *GetDataName() const;
	virtual const char *GetDataDescription() const;
	virtual SceSize GetLocalizedDataNameCount() const;
	virtual SceInt32 GetLocalizedDataNameLang(SceSize idx) const;
	virtual const char *GetLocalizedDataName(SceSize idx) const;
	virtual SceSize GetLocalizedDataDescCount() const;
	virtual SceInt32 GetLocalizedDataDescLang(SceSize idx) const;
	virtual const char *GetLocalizedDataDesc(SceSize idx) const;
	virtual SceInt32 GetExpireMinutes() const;
	virtual SceSize GetAvailablePlatformCount() const { return m_platforms.size(); }
	virtual SceInt32 GetAvailablePlatform(SceSize idx) const { return m_platforms[idx]; }
	virtual SceInt32 GetAttachmentType() const { return m_attachType; }
	virtual bool GetWithItemId() const { return m_withItemId; }
	virtual const gcd_core::DataSource *GetDataSource() const { return &m_dataSource; }
	virtual const gcd_core::DataSource *GetThumbnailSource() const { return &m_thumbSource; }
	virtual SceInt32 GetThumbnailFormat() const { return 1; }

private:
	paf::vector<paf::string> m_recipients;
	paf::string m_message;
	SceInt32 m_attachType;
	bool m_withItemId;
	gcd_core::DataSource m_dataSource;
	gcd_core::DataSource m_thumbSource;
	const SceGameCustomDataDialogDataParam *m_dataParam;
	paf::vector<gcd_core::PlatformBit> m_platforms;
};

/* --- PageBase (40 bytes, 9-slot vtable) & PopupPageBase (48 bytes, 10-slot vtable) --- */

class PageBase : public RefObj, public paf::ui::EventListener {
public:
	PageBase();
	virtual ~PageBase();

	virtual SceInt32 GetPageId() { return 0; }
	virtual paf::IDParam GetPageResId() = 0;
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev) { (void)ev; return 0; }
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose() {}
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
	{
		(void)fromPageId;
		(void)param;
		return 0;
	}
	virtual SceInt32 OnDeactivate(SceInt32 toPageId) { (void)toPageId; return 0; }

	void Activate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	void ShowBusyDelayWidgets();
	void Deactivate(SceInt32 toPageId);
	void SetExpiredDateText(paf::ui::Text *textWidget, IntrusivePtr<GcdItemEntry> entry);
	void SwitchToErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId);
	void HandleInitOrErrorEvent(IntrusivePtr<DialogEvent> ev, paf::ui::ButtonBase *btn);
	void StopBusySpinner(paf::ui::Text *statusText, paf::ui::Widget *spinnerPlane,
			     paf::ui::Widget *refreshBtn);
	void HideBusyIfIdle(paf::ui::Widget *statusText, paf::ui::Widget *spinnerPlane,
			    paf::ui::Widget *refreshBtn);
	void FinishBusySpinner(paf::ui::Text *statusText, paf::ui::Widget *spinnerPlane,
			       paf::ui::Widget *refreshBtn);
	void StartBusySpinner(paf::ui::Widget *statusText, paf::ui::Widget *spinnerPlane,
			      paf::ui::Widget *refreshBtn);
	void FinishDialogWithError(SceInt32 errorCode);
	void AdjustScrollContentHeight(paf::ui::Widget *child, float extraHeight);
	void AttachUserAvatarBg(paf::ui::Widget *widget, const IntrusivePtr<UserItem> &user);
	void SetLaunchButtonEnabled(paf::ui::ButtonBase *btn, bool enable);
	void StopPowerTickTimer();
	static void OnPowerTickTimer(SceInt32 type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData);
	void StartPowerTickTimer();
	static void OnBusyDelayTimer(SceInt32 type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData);
	void ClosePageWidget();
	static void OnCloseAnimFinished(SceInt32 type, paf::ui::Handler *self,
					paf::ui::Event *e, void *userData);

	bool IsActive() const { return (m_stateFlags & 1u) != 0; }
	paf::ui::Widget *GetPageWidget() const { return m_pageWidget; }

protected:
	paf::ui::Widget *m_pageWidget;
	SceUInt32 m_stateFlags;
	paf::ui::Widget *m_busyShowWidget;
	paf::ui::Widget *m_busyHideWidget;
	SceUInt32 m_powerTickElapsedMs;
	paf::ui::Widget *m_busyTimerWidget;
};

class PopupPageBase : public PageBase {
public:
	PopupPageBase();
	virtual ~PopupPageBase();

	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 closeResult,
				   SceInt32 selectedValue) = 0;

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

/* --- PageManager (32 bytes) --- */

class PageManager : public EventListener {
public:
	PageManager();
	virtual ~PageManager();

	void Register();
	void Unregister();
	void AddPage(IntrusivePtr<PageBase> page);
	IntrusivePtr<PageBase> GetPage(SceInt32 pageId);
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);

private:
	static void DetachButtonListeners(paf::ui::Widget *widget, paf::ui::EventListener *listener);
	void HandleAppFinish(IntrusivePtr<DialogEvent> ev);
	void HandlePageDeactivate(IntrusivePtr<DialogEvent> ev);
	void HandlePageActivate(IntrusivePtr<DialogEvent> ev);
	SceInt32 DispatchToPages(IntrusivePtr<DialogEvent> ev);

	paf::map<SceInt32, IntrusivePtr<PageBase> > m_pages;
	IntrusivePtr<PageBase> m_activePage;
	IntrusivePtr<PageBase> m_prevPage;
	bool m_registered;
};

/* --- SendState held inside GcdDialogApp (52 bytes) --- */

class SendState : public RefObj {
public:
	SendState() {}
	virtual ~SendState() {}

	paf::vector<IntrusivePtr<UserItem> > m_recipients;
	paf::vector<IntrusivePtr<UserItem> > m_addedRecipients;
	paf::wstring m_body;
};

/* --- GcdDialogApp (2792 bytes) --- */

class GcdDialogApp {
public:
	explicit GcdDialogApp(paf::Plugin *plugin);
	~GcdDialogApp();

	SceInt32 Initialize(const GameCustomDataPluginState *state,
			    const SceGameCustomDataDialogParam *param,
			    const SceNpCommunicationId *commId);
	SceInt32 Terminate();

	bool IsMainThread() const;
	void SetResult(IntrusivePtr<GcdItemEntry> entry, SceInt32 errorCode,
		       SceInt32 userAction, SceInt32 dialogStatus);
	void WriteDialogResults(CommonDialogGameCustomDataParam *work);
	void UpdateSendState(const SendState &state);
	void SetAddedRecipients(const paf::vector<IntrusivePtr<UserItem> > &users);
	void WriteSendData(CommonDialogGameCustomDataParam *work);
	void SetLaunchUri(const char *uri);

	paf::Plugin *GetPlugin() const { return m_plugin; }
	const SceGameCustomDataDialogParam &GetParam() const { return m_param; }
	const GameCustomDataPluginState &GetPluginState() const { return m_state; }
	const SceNpCommunicationId &GetCommId() const { return m_commId; }
	const paf::string &GetCommIdStr() const { return m_commIdStr; }
	const paf::string &GetTitleIdStr() const { return m_titleIdStr; }
	const paf::string &GetTitleNameStr() const { return m_titleNameStr; }
	const paf::string &GetLaunchUri() const { return m_launchUri; }
	SceInt32 GetDialogStatus() const { return m_dialogStatus; }
	void SetDialogStatus(SceInt32 st) { m_dialogStatus = st; }

	EventManager &GetEventMgr() { return m_eventMgr; }
	GcdServiceClient &GetServiceClient() { return m_serviceClient; }
	TaskManager *GetTaskMgr() const { return m_taskMgr.Get(); }
	PageManager *GetPageMgr() const { return m_pageMgr.Get(); }
	DialogManager *GetDialogMgr() const { return m_dialogMgr.Get(); }
	NetworkManager *GetNetworkMgr() const { return m_networkMgr.Get(); }
	GcdDataManager *GetDataMgr() const { return m_dataMgr.Get(); }
	SendState &GetSendState() { return m_sendState; }
	const SendState &GetSendState() const { return m_sendState; }

private:
	void OpenErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId);
	SceInt32 SetupRecvPages();
	void RestoreAddressList();
	SceInt32 SetupSendPages();
	void SeedSendState();
	void InitGraphics();
	SceInt32 OpenInitialPages();
	SceInt32 InitManagers();
	SceInt32 QueryTitleInfo();
	SceInt32 QueryCommId();
	SceInt32 ShutdownManagers();

	paf::Plugin *m_plugin;
	SceGameCustomDataDialogParam m_param;
	GameCustomDataPluginState m_state;
	SceInt32 m_dialogStatus;
	SceNpCommunicationId m_commId;
	paf::string m_commIdStr;
	SceUID m_mainThreadId;
	paf::string m_titleIdStr;
	paf::string m_titleNameStr;
	paf::string m_launchUri;
	EventManager m_eventMgr;
	GcdServiceClient m_serviceClient;
	IntrusivePtr<TaskManager> m_taskMgr;
	IntrusivePtr<PageManager> m_pageMgr;
	IntrusivePtr<DialogManager> m_dialogMgr;
	IntrusivePtr<NetworkManager> m_networkMgr;
	IntrusivePtr<GcdDataManager> m_dataMgr;
	IntrusivePtr<GcdItemEntry> m_resultItem;
	SceInt32 m_resultErrorCode;
	SceInt32 m_resultUserAction;
	SendState m_sendState;
};

/* Open a page with Sony's default bottom-slide transition */
inline paf::ui::Widget *OpenPageDefault(const paf::IDParam &resId)
{
	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = -1;
	openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
	return GetApp()->GetPlugin()->PageOpen(resId, openParam);
}

/* --- Concrete GcdTask subclasses & static Enqueue helpers (gcd_req_mgr.cpp) --- */

SceInt32 EnqueueInitServiceTask();
SceInt32 EnqueueFetchListTask();
IntrusivePtr<GcdTask> EnqueueFetchDetailTask(IntrusivePtr<GcdItemEntry> entry);
IntrusivePtr<GcdTask> EnqueueFetchIndexIconTask(IntrusivePtr<GcdItemEntry> entry);
IntrusivePtr<GcdTask> EnqueueFetchThumbnailTask(IntrusivePtr<GcdItemEntry> entry);
SceInt32 EnqueueSendItemTask();
SceInt32 EnqueueUpdateFlagTask(IntrusivePtr<GcdItemEntry> entry, SceInt32 flagKind);

/* --- Shared UI / formatting / image helpers (gcd_req_mgr.cpp) --- */

paf::wstring FormatUtcDateTime(SceUInt64 utcTick, const wchar_t *fmt);
paf::wstring FormatCurrentLocalDateTime();
paf::string ToLowerAscii(const paf::string &src);
paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> &file, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind);
paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromBuffer(
	const void *buf, SceInt64 size, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind);
bool ValidateOnlineId(const char *str);

/* --- Concrete UI page classes --- */

class ErrorOnlyPage : public PageBase {
public:
	ErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId);
	virtual ~ErrorOnlyPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ERROR_ONLY; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x250BFA4Fu); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	SceInt32 m_errorCode;
	SceUInt32 m_msgResId;
};

class AddressListPage : public PopupPageBase {
public:
	AddressListPage();
	virtual ~AddressListPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ADDRESS_LIST; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x3E7586C1u); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);
	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 closeResult,
				   SceInt32 selectedValue);

	paf::ui::ListItem *CreateListItem(paf::ui::listview::ItemFactory::CreateParam &param);
	void DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param);

private:
	class ListFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ListFactory(AddressListPage *owner) : m_owner(owner) {}
		virtual ~ListFactory() {}
		virtual paf::ui::ListItem *Create(CreateParam &param)
		{
			return m_owner->CreateListItem(param);
		}
		virtual void Dispose(DisposeParam &param)
		{
			m_owner->DisposeListItem(param);
			paf::ui::listview::ItemFactory::Dispose(param);
		}
		virtual void Start(StartParam &param) { (void)param; }
		virtual void Stop(StopParam &param) { (void)param; }

	private:
		AddressListPage *m_owner;
	};

	void UpdateAddRowVisibility(bool show, paf::ui::Widget *addItem);
	void AddRecipient(const IntrusivePtr<UserItem> &user);

	bool m_isFixedRecipients;
	SceUInt32 m_maxRecipients;
	paf::vector<IntrusivePtr<UserItem> > m_origRecipients;
	paf::vector<IntrusivePtr<UserItem> > m_recipients;
	paf::ui::ListView *m_listView;
	paf::ui::Button *m_okBtn;
};

class OnlineIdInputPage : public PageBase {
public:
	OnlineIdInputPage();
	virtual ~OnlineIdInputPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ONLINE_ID; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xD9A7A1E6u); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	void SubmitOnlineId();
	void ShiftInputWidgets(float deltaY);

	paf::ui::Button *m_okBtn;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Text *m_labelText;
	paf::ui::TextBox *m_textBox;
};

class DataListPage : public PageBase {
public:
	DataListPage();
	virtual ~DataListPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_DATA_LIST; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x05029453u); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

	paf::ui::ListItem *CreateListItem(paf::ui::listview::ItemFactory::CreateParam &param);
	void DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param);

private:
	class ListFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ListFactory(DataListPage *owner) : m_owner(owner) {}
		virtual ~ListFactory() {}

		virtual paf::ui::ListItem *Create(CreateParam &param)
		{
			return m_owner->CreateListItem(param);
		}
		virtual void Dispose(DisposeParam &param)
		{
			m_owner->DisposeListItem(param);
			paf::ui::listview::ItemFactory::Dispose(param);
		}
		virtual void Start(StartParam &param) { (void)param; }
		virtual void Stop(StopParam &param) { (void)param; }

	private:
		DataListPage *m_owner;
	};

	bool InitWidgets();
	void RefreshItemBadges();
	void SyncListView();
	void OnProfileDone(IntrusivePtr<DialogEvent> ev);
	void HighlightItem(paf::ui::ListItem *item, bool brighten);
	__attribute__((noinline)) void OnItemClick(paf::ui::Widget *w);

	paf::ui::ListView *m_listView;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Button *m_refreshBtn;
	paf::ui::Plane *m_spinnerPlane;
	paf::ui::Text *m_updatedTimeText;
	paf::vector<IntrusivePtr<GcdItemEntry> > m_items;
};

class DataDetailPage : public PageBase {
public:
	DataDetailPage();
	virtual ~DataDetailPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_DATA_DETAIL; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x6DBC25A7u); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	bool InitWidgets();
	void StartFetchDetail();
	void UpdateUi();
	void RefreshExpireAndLaunchBtn();
	void SyncCardSize();
	void OnDetailDone(IntrusivePtr<DialogEvent> ev);
	void OnThumbnailDone(IntrusivePtr<DialogEvent> ev);
	void OnTitleIconDone(IntrusivePtr<DialogEvent> ev, bool matchUrl);
	void OnProfileDone(IntrusivePtr<DialogEvent> ev);
	void OnLaunchDecide();
	__attribute__((noinline)) void OnCornerBack();

	paf::ui::Plane *m_balloon;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Button *m_refreshBtn;
	paf::ui::Plane *m_spinnerPlane;
	paf::ui::Plane *m_titleIcon;
	paf::ui::Plane *m_thumbPlane;
	paf::ui::Button *m_launchBtn;
	IntrusivePtr<GcdItemEntry> m_entry;
	paf::ui::Plane *m_avatar;
	paf::ui::Text *m_senderText;
	paf::ui::Text *m_msgText;
	paf::ui::Text *m_updatedTimeText;
	paf::ui::Text *m_dateText;
	paf::ui::Text *m_titleNameText;
	paf::ui::Text *m_expireText;
	paf::ui::Text *m_platformHint;
	paf::ui::Box *m_platformBox;
	paf::ui::Text *m_dataNameText;
	paf::ui::Text *m_dataDescText;
	paf::ui::Box *m_linkBox;
	paf::ui::Box *m_cardBox;
	IntrusivePtr<IconEntry> m_thumbEntry;
	IntrusivePtr<IconEntry> m_titleIconEntry;
	IntrusivePtr<GcdTask> m_detailTask;
	IntrusivePtr<GcdTask> m_thumbTask;
	paf::string m_titleIconUrl;
};

class DataSendPage : public PageBase {
public:
	static const SceSize kMaxVisibleChips = 6;

	DataSendPage();
	virtual ~DataSendPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_DATA_SEND; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xDC1B805Eu); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	static void OnSendCompleteTimer(SceInt32 type, paf::ui::Handler *self,
					paf::ui::Event *e, void *userData);

	bool InitWidgets();
	void ApplyActivateParam(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	void UpdateRecipientUi();
	inline void LayoutRecipientChips();
	void SaveSendState();
	SceInt32 OpenProgressDialog();
	void BeginSend();
	void ConfirmDiscard();
	void ShowSendError(SceInt32 errorCode);
	void OnSendCanceled();
	void OnSendDone(IntrusivePtr<DialogEvent> ev);
	__attribute__((noinline)) void OnLookupDone(IntrusivePtr<DialogEvent> ev);
	void OnTitleIconDone(IntrusivePtr<DialogEvent> ev);
	void OnProfileDone(IntrusivePtr<DialogEvent> ev);
	void SyncCardSize();

	paf::ui::ScrollView *m_scrollView;
	paf::ui::Plane *m_balloon;
	paf::ui::Plane *m_avatar;
	paf::ui::Widget *m_addrContainer;
	paf::ui::Button *m_addrBtn;
	paf::ui::Widget *m_addrChipBox;
	paf::ui::Box *m_addrChips[kMaxVisibleChips];
	paf::ui::Widget *m_moreDots;
	paf::ui::Text *m_expireText;
	paf::ui::Plane *m_defaultIconPlane;
	paf::ui::AppIconSimple *m_appIcon;
	paf::ui::Plane *m_thumbPlane;
	paf::ui::TextBox *m_textBox;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Button *m_sendBtn;
	paf::ui::Text *m_titleNameText;
	paf::ui::Box *m_cardBox;
	paf::vector<IntrusivePtr<UserItem> > m_recipients;
	SceUInt32 m_lookupSeq;
};

class DataGetPage : public PageBase {
public:
	DataGetPage();
	virtual ~DataGetPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_DATA_GET; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xBD282EEBu); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	bool InitWidgets();
	void StartFetchDetail();
	void UpdateUi();
	void SyncCardSize();
	void OnDetailDone(IntrusivePtr<DialogEvent> ev);
	void OnIndexIconDone(IntrusivePtr<DialogEvent> ev);
	void OnTitleIconDone(IntrusivePtr<DialogEvent> ev);
	void OnProfileDone(IntrusivePtr<DialogEvent> ev);
	void OnLaunchDecide();
	__attribute__((noinline)) void OnCornerBack();

	paf::ui::Plane *m_balloon;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Button *m_refreshBtn;
	paf::ui::Plane *m_spinnerPlane;
	paf::ui::Button *m_launchBtn;
	paf::ui::Plane *m_indexIconPlane;
	paf::ui::AppIconSimple *m_appIcon;
	IntrusivePtr<GcdItemEntry> m_entry;
	paf::ui::Plane *m_avatar;
	paf::ui::Text *m_senderText;
	paf::ui::Text *m_msgText;
	paf::ui::Text *m_dateText;
	paf::ui::Text *m_titleNameText;
	paf::ui::Text *m_platformHint;
	paf::ui::Text *m_updatedTimeText;
	paf::ui::Box *m_cardBox;
	paf::ui::Text *m_expireText;
	IntrusivePtr<IconEntry> m_indexIconEntry;
	IntrusivePtr<GcdTask> m_detailTask;
	IntrusivePtr<GcdTask> m_indexIconTask;
};

} /* namespace gcd_dlg */

namespace paf {

template<>
int vector<gcd_core::IntrusivePtr<gcd_dlg::UserItem>,
	   allocator<gcd_core::IntrusivePtr<gcd_dlg::UserItem> > >::push_back(
	const gcd_core::IntrusivePtr<gcd_dlg::UserItem> &val);

} /* namespace paf */

#endif /* GCD_IMPL_COMMON_H */
