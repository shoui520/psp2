/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Shared event IDs, page IDs, widget/resource hashes, data models, managers,
 * and UI page classes.
 */
#ifndef INVITATION_IMPL_COMMON_H
#define INVITATION_IMPL_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <invitation_dialog.h>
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
#include <widget/w_check_box.h>
#include <widget/w_corner_button.h>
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
#include "si_core.h"

/* Non-SDK internal NP / Shell / WebAPI / CommonDialog imports */
extern "C" {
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

int sceAppMgrAppDataMount(SceUInt32 mountId, const char *mountPoint);
int sceAppMgrGetStatusByName(const char *name, void *statusBuf);
int sceAppMgrAppParamGetString(SceUID pid, SceInt32 param, char *str, SceSize len);
int sceRegMgrSystemParamGetInt(SceInt32 id, SceInt32 *outVal);
int sceInvitationDialogAbort(void);
}

namespace si_dlg {

using si_core::IntrusivePtr;

/* Thread-safe intrusive reference-counted base for dialog-layer objects
 * (distinct vtable 0x81057BFC from si_core::RefObj 0x8105A6BC). */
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

protected:
	volatile SceInt32 m_refCount;
};

} /* namespace si_dlg */

#ifdef SI_NOINLINE_REFOBJ_DTOR
namespace si_core {
template <>
__attribute__((noinline)) inline IntrusivePtr<si_dlg::RefObj>::IntrusivePtr(
	si_dlg::RefObj *p, bool addRef)
	: m_ptr(p)
{
	if (m_ptr != NULL && addRef)
		m_ptr->AddRef();
}

template <>
__attribute__((noinline)) inline IntrusivePtr<si_dlg::RefObj>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}
} /* namespace si_core */
#endif

namespace si_dlg {

/* Default neutral gray panel color (0.6, 0.6, 0.6, 1.0) emitted per TU */
static const paf::math::v4 kDefaultGrayColor(0.6f, 0.6f, 0.6f, 1.0f);

/* Sony's 3-call FindChild + IsInherit cast pattern */
#define SI_FIND_CHILD_CAST(parent, hash, Type) \
	(((parent)->FindChild(paf::IDParam(hash), 0) != NULL && \
	  (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(Type::TypeName())) \
	 ? static_cast<Type *>((parent)->FindChild(paf::IDParam(hash), 0)) : NULL)

/* Dialog / page / manager event IDs (exact Sony values for libcdlg_invitation_impl) */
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
	EV_SEND_PROGRESS              = 17,
	EV_TASK_CANCEL                = 18,
	EV_NET_FETCH_PROFILE          = 19,
	EV_NET_FETCH_TITLE_ICON       = 20,
	EV_NET_FETCH_TITLE_ICON_DONE  = 21,
	EV_NET_LOAD_IMAGE             = 22,
	EV_NET_LOAD_IMAGE_DONE        = 23,
	EV_NET_LOOKUP_NPIDS           = 24,
	EV_NET_LOOKUP_NPIDS_DONE      = 25,
	EV_NET_CHECK_BLOCKED          = 26,
	EV_NET_CHECK_BLOCKED_DONE     = 27,
	EV_NET_FETCH_PROFILE_DONE     = 28,
	EV_TIMER_TICK                 = 29,
	EV_TASK_INIT_DONE             = 32,
	EV_TASK_SEND_DONE             = 33,
	EV_TASK_LIST_DONE             = 34,
	EV_TASK_DETAIL_DONE           = 35,
	EV_TASK_SESSION_INFO_DONE     = 36,
	EV_TASK_INDEX_ICON_DONE       = 37,
	EV_TASK_SESSION_IMAGE_DONE    = 38,
	EV_TASK_UPDATE_FLAG_DONE      = 39
};

/* Logical page IDs managed by PageManager */
enum PageId {
	PAGE_ID_NONE         = 0,
	PAGE_ID_ERROR_ONLY   = 1,
	PAGE_ID_INV_GET      = 3,
	PAGE_ID_INV_DETAIL   = 4,
	PAGE_ID_INV_LIST     = 5,
	PAGE_ID_INV_SEND     = 6,
	PAGE_ID_ADDRESS_LIST = 7,
	PAGE_ID_ONLINE_ID    = 8,
	PAGE_ID_MEMBER_LIST  = 9
};

/* Dialog control type IDs */
enum DialogCtrlType {
	DIALOG_TYPE_MSG   = 513,
	DIALOG_TYPE_ERROR = 514,
	DIALOG_TYPE_ANY_A = 0xFFFE,
	DIALOG_TYPE_ANY_B = 0xFFFF
};

/* Task type bitmasks (exact Sony vtable values) */
enum TaskTypeBit {
	TASK_BIT_NONE          = 0,
	TASK_BIT_SEND          = 2,
	TASK_BIT_LIST          = 4,
	TASK_BIT_DETAIL        = 8,
	TASK_BIT_INIT          = 16,
	TASK_BIT_SESSION_INFO  = 32,
	TASK_BIT_INDEX_ICON    = 64,
	TASK_BIT_SESSION_IMAGE = 128,
	TASK_BIT_UPDATE_FLAG   = 256,
	TASK_BIT_ALL           = -1
};

/* Session Invitation dialog error codes */
static const SceInt32 kErrLackHttpPool     = static_cast<SceInt32>(0x80109201u);
static const SceInt32 kErrLackSslPool      = static_cast<SceInt32>(0x80109202u);
static const SceInt32 kErrInvalidMode      = static_cast<SceInt32>(0x80109203u);
static const SceInt32 kErrCoreCreateFailed = static_cast<SceInt32>(0x80109204u);
static const SceInt32 kErrCommIdFailed     = static_cast<SceInt32>(0x80109205u);
static const SceInt32 kErrTitleInfoFailed  = static_cast<SceInt32>(0x80109206u);
static const SceInt32 kErrParentalControl  = static_cast<SceInt32>(0x80109207u);
static const SceInt32 kErrNotSignedIn      = static_cast<SceInt32>(0x8055050Bu);
static const SceInt32 kErrThreadStart      = static_cast<SceInt32>(0x8001000Bu);

/* Plugin state slice stored inside CommonDialogInvitationParam (+0xCC, 2256B) */
struct InvitationPluginState {
	SceInt32 dialogStatus;
	SceNpId addresses[SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER];
	SceUInt32 addressCount;
	SceNpId sentNpId[SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER];
	SceUInt32 sentNpIdCount;
	char savedSessionId[65];
	SceUInt8 sessionIdPad;
	wchar_t savedBody[513];
};

typedef char CheckSiPluginStateSize[sizeof(InvitationPluginState) == 2256 ? 1 : -1];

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
class SiDialogApp;
class EventManager;
class NetworkManager;
class PageManager;
class TaskManager;
class DialogManager;
class SiDataManager;
class SiServiceClient;
class UserItem;
class SiTitleInfo;
class SiMemberInfo;
class SiInvitationEntry;
class SiSessionEntry;
class IconEntry;
class DialogEvent;
class PageBase;
class DialogCtrlBase;

SiDialogApp *GetApp();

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

/* --- EventManager (SceSessionInvitationDlgEventManager) --- */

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
	paf::list<IntrusivePtr<EventListener> > m_listeners;
	si_core::Mutex m_listenerMutex;
	paf::list<IntrusivePtr<DialogEvent> > m_mainQueue;
	si_core::Mutex m_mainMutex;
	paf::list<IntrusivePtr<DialogEvent> > m_subQueue;
	si_core::Semaphore m_subSema;
	si_core::Mutex m_subMutex;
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

/* --- UserItem, SiTitleInfo, SiMemberInfo, SiSessionEntry, SiInvitationEntry --- */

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
	void SetMemberRole(SceUInt32 roleMask);

	const paf::string &GetOnlineId() const { return m_onlineId; }
	const SceNpId &GetNpId() const { return m_npId; }
	SceUInt32 GetMemberRole() const { return m_memberRoleFlags; }

	SceUInt32 m_flags;
	paf::string m_onlineId;
	SceNpId m_npId;
	paf::string m_avatarUrl;
	paf::string m_panelUrl;
	SceUInt32 m_panelColor;
	SceUInt8 m_plusFlag;
	SceUInt32 m_memberRoleFlags;
	paf::common::WeakPtr<ProfileTextures> m_textures;
};

class SiTitleInfo : public RefObj {
public:
	__attribute__((always_inline)) inline explicit SiTitleInfo(
		const si_core::ISiNpTitleDetail *detail)
		: m_npTitleId(detail->GetNpTitleId() != NULL ? detail->GetNpTitleId() : ""),
		  m_npTitleName(detail->GetNpTitleName() != NULL ? detail->GetNpTitleName() : ""),
		  m_npTitleIconUrl(detail->GetNpTitleIconUrl() != NULL ? detail->GetNpTitleIconUrl() : ""),
		  m_npCommunicationId(detail->GetNpCommunicationId() != NULL ? detail->GetNpCommunicationId() : ""),
		  m_contentId(detail->GetContentId() != NULL ? detail->GetContentId() : "")
	{
	}
	virtual ~SiTitleInfo() {}

	paf::string m_npTitleId;
	paf::string m_npTitleName;
	paf::string m_npTitleIconUrl;
	paf::string m_npCommunicationId;
	paf::string m_contentId;
};

class SiMemberInfo : public RefObj {
public:
	SiMemberInfo(const char *onlineId, SceInt32 platform);
	virtual ~SiMemberInfo() {}

	paf::string m_onlineId;
	SceInt32 m_platform;
};

class SiSessionEntry : public RefObj {
public:
	explicit SiSessionEntry(IntrusivePtr<si_core::SiSession> session);
	virtual ~SiSessionEntry() {}

	si_core::SiSession *GetSession() const { return m_session.Get(); }
	IntrusivePtr<UserItem> GetCreator() const { return m_creator; }
	IntrusivePtr<SiTitleInfo> GetTitleInfo() const { return m_titleInfo; }

	IntrusivePtr<UserItem> m_creator;
	IntrusivePtr<si_core::SiSession> m_session;
	IntrusivePtr<SiTitleInfo> m_titleInfo;
};

class SiInvitationEntry : public RefObj {
public:
	explicit SiInvitationEntry(IntrusivePtr<si_core::SiInvitation> inv);
	virtual ~SiInvitationEntry() {}

	si_core::SiInvitation *GetInvitation() const { return m_invitation.Get(); }
	void SetInvitation(IntrusivePtr<si_core::SiInvitation> inv);
	IntrusivePtr<UserItem> GetSender() const { return m_sender; }
	IntrusivePtr<SiSessionEntry> GetSessionEntry() const { return m_sessionEntry; }
	IntrusivePtr<SiTitleInfo> GetTitleInfo() const { return m_titleInfo; }
	const paf::string &GetSessionId() const { return m_sessionId; }
	bool IsExpired() const;
	bool HasVitaPlatform() const;
	bool IsVitaSupported() const;
	bool HasPs4Platform() const;
	bool IsStale() const { return m_stale; }
	void SetStale(bool stale) { m_stale = stale; }

	IntrusivePtr<si_core::SiInvitation> m_invitation;
	IntrusivePtr<SiSessionEntry> m_sessionEntry;
	IntrusivePtr<UserItem> m_sender;
	IntrusivePtr<SiTitleInfo> m_titleInfo;
	SceUInt32 m_platformMask;
	bool m_stale;
	paf::string m_sessionId;
};

} /* namespace si_dlg */

PAF_VECTOR_NOINLINE_DTOR_TYPE(si_core::IntrusivePtr<si_dlg::UserItem>)
PAF_VECTOR_NOINLINE_CLEAR(si_core::IntrusivePtr<si_dlg::UserItem>, paf::allocator<si_core::IntrusivePtr<si_dlg::UserItem> >)
PAF_VECTOR_NOINLINE_PUSH_BACK(si_core::IntrusivePtr<si_dlg::UserItem>, paf::allocator<si_core::IntrusivePtr<si_dlg::UserItem> >)
PAF_VECTOR_NOINLINE_PUSH_BACK(si_core::IntrusivePtr<si_dlg::SiInvitationEntry>, paf::allocator<si_core::IntrusivePtr<si_dlg::SiInvitationEntry> >)

namespace si_dlg {

class UserItemListPayload : public RefObj {
public:
	UserItemListPayload() {}
	explicit UserItemListPayload(const paf::vector<IntrusivePtr<UserItem> > &items)
		: m_items(items) {}
	virtual ~UserItemListPayload() {}
	paf::vector<IntrusivePtr<UserItem> > m_items;
};

/* --- NetworkManager (SceSessionInvitationDlgNetworkManager) --- */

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
	si_core::Semaphore m_sema;
	si_core::Mutex m_mutex;
	paf::vector<IntrusivePtr<UserItem> > m_pendingUsers;
	paf::list<paf::common::SharedPtr<ProfileTextures> > m_profileCache;
	SceInt32 m_titleCtxId;
	bool m_started;
	paf::common::SharedPtr<paf::HttpFile> m_httpFile;
	static bool s_aborted;
};

/* --- Task base & TaskManager --- */

class SiTask : public RefObj {
public:
	SiTask();
	virtual ~SiTask();

	virtual SceInt32 GetTypeBit() const { return 1; }
	virtual SceInt32 GetDoneEventId() const { return 0; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev) = 0;
	virtual SceInt32 OnCancel() { return 0; }
	virtual bool MatchesTask(const IntrusivePtr<SiTask> &other);

	void Cancel();
	bool PruneQueueAndCurrent(paf::list<IntrusivePtr<SiTask> > &queue,
				  const IntrusivePtr<SiTask> &current);

	bool IsCanceled() const { return m_canceled; }
	SceInt32 GetTaskId() const { return m_taskId; }
	void SetTaskId(SceInt32 id) { m_taskId = id; }

	SceInt32 m_taskId;
	paf::string m_itemId;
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

	IntrusivePtr<SiTask> GetCurrentTask();
	IntrusivePtr<SiTask> Enqueue(IntrusivePtr<SiTask> task);
	void CancelByMask(SceInt32 mask);
	bool HasTaskByMask(SceInt32 mask);

private:
	void HandleCancelEvent(IntrusivePtr<DialogEvent> ev);
	SceInt32 OnSubEvent(IntrusivePtr<DialogEvent> ev);
	IntrusivePtr<SiTask> EnqueueInternal(IntrusivePtr<SiTask> task, bool front);
	void RunTask(IntrusivePtr<SiTask> task);
	IntrusivePtr<SiTask> PopNextTask();

	IntrusivePtr<SiTask> m_current;
	paf::list<IntrusivePtr<SiTask> > m_queue;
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
	void OnOpenEvent(IntrusivePtr<DialogEvent> ev);

	IntrusivePtr<DialogCtrlBase> m_current;
	bool m_registered;
};

/* --- SiDataManager --- */

class SiDataManager : public RefObj {
public:
	SiDataManager();
	virtual ~SiDataManager();

	void Initialize();
	void Terminate();

	bool IsSignedIn() const { return m_signedIn; }
	bool IsDbCorrupt() const { return m_dbCorrupt; }
	void SetDbCorrupt(bool corrupt) { m_dbCorrupt = corrupt; }

	IntrusivePtr<UserItem> GetSelfUser();
	IntrusivePtr<UserItem> GetOrCreateUser(const char *onlineId);
	IntrusivePtr<UserItem> AddSessionMember(IntrusivePtr<SiMemberInfo> member);
	paf::vector<IntrusivePtr<UserItem> > GetSessionMembersSnapshot();
	void ClearSessionMembers();

	paf::vector<IntrusivePtr<SiInvitationEntry> > GetListSnapshot(bool *outHasStale = NULL);
	void AddOrUpdateListItem(IntrusivePtr<si_core::SiInvitation> inv);
	void SetAllStale(bool stale);
	void FinalizeListRefresh(bool pruneStale);

	IntrusivePtr<SiInvitationEntry> GetDetailItem();
	void SetDetailItem(IntrusivePtr<SiInvitationEntry> entry);

	IntrusivePtr<SiSessionEntry> GetSessionInfo();
	void SetSessionInfo(IntrusivePtr<SiSessionEntry> session);

	IntrusivePtr<IconEntry> GetIndexIcon();
	void SetIndexIcon(IntrusivePtr<IconEntry> icon);
	IntrusivePtr<IconEntry> GetSessionImage();
	void SetSessionImage(IntrusivePtr<IconEntry> icon);

private:
	IntrusivePtr<UserItem> m_selfUser;
	paf::map<paf::string, IntrusivePtr<UserItem> > m_users;
	paf::vector<IntrusivePtr<UserItem> > m_sessionMembers;
	paf::thread::RMutex m_userLock;
	bool m_signedIn;
	bool m_dbCorrupt;
	IntrusivePtr<SiSessionEntry> m_sessionInfo;
	IntrusivePtr<SiInvitationEntry> m_detailItem;
	paf::vector<IntrusivePtr<SiInvitationEntry> > m_items;
	paf::thread::RMutex m_itemLock;
	IntrusivePtr<IconEntry> m_indexIcon;
	IntrusivePtr<IconEntry> m_sessionImage;
	paf::thread::RMutex m_iconLock;
};

/* --- Request waiter / manager & SiServiceClient --- */

class SiReqWaiter : public RefObj {
public:
	SiReqWaiter();
	virtual ~SiReqWaiter();

	paf::thread::Semaphore m_sema;
	bool m_waiting;
	SceInt32 m_result;
};

class SiReqManager : public RefObj {
public:
	SiReqManager();
	virtual ~SiReqManager();

	__attribute__((noinline)) paf::thread::RMutex &GetLock() { return m_lock; }
	IntrusivePtr<SiReqWaiter> Register(SceInt32 reqId);
	SceInt32 FindReqId(const IntrusivePtr<SiReqWaiter> &waiter);
	SceInt32 Wait(IntrusivePtr<SiReqWaiter> waiter);
	void NotifyResult(SceInt32 reqId, SceInt32 result);

	SceInt32 GetActiveReqId() const { return m_activeReqId; }
	void SetActiveReqId(SceInt32 reqId) { m_activeReqId = reqId; }

private:
	paf::map<SceInt32, IntrusivePtr<SiReqWaiter> > m_waiters;
	paf::thread::RMutex m_lock;
	SceInt32 m_activeReqId;
};

class SiServiceClient : public RefObj {
public:
	SiServiceClient();
	virtual ~SiServiceClient();

	SceInt32 CreateCore();
	void DestroyCore();
	void AbortCurrent();
	SceInt32 Initialize();
	bool IsInitialized() const { return m_initialized; }

	SceInt32 SendInvitation();
	SceInt32 FetchInvitationList();
	SceInt32 FetchSessionInfo(const char *sessionId);
	SceInt32 FetchInvitationDetail(const char *invitationId);
	SceInt32 FetchIndexIcon(const char *invitationId);
	SceInt32 FetchSessionImage(const char *sessionId);
	SceInt32 UpdateInvitationFlag(const char *invitationId, SceUInt32 flagMask);

	static void StaticCoreCallback(const si_core::SiCallbackEvent *ev, void *userData);
	void OnCoreCallback(const si_core::SiCallbackEvent *ev);

	static int StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
				       SceNpWebApiHttpMethod method,
				       const SceNpWebApiContentParameter *content,
				       const void *extraData, SceInt64 *outReqId);
	static int StaticCreateHandle(int libCtxId);
	static int StaticDeleteHandle(int libCtxId, int handleId);

private:
	void OnSessionImageCallback(const si_core::SiCallbackEvent *ev);
	void OnIndexIconCallback(const si_core::SiCallbackEvent *ev);
	void OnSessionInfoCallback(const si_core::SiCallbackEvent *ev);
	void OnDetailCallback(const si_core::SiCallbackEvent *ev);
	void OnListCallback(const si_core::SiCallbackEvent *ev);
	void OnSendProgressCallback(const si_core::SiCallbackEvent *ev);

	bool m_initialized;
	bool m_coreCreated;
	SceInt32 m_libCtxId;
	si_core::ISiCore *m_core;
	SiReqManager m_reqMgr;
};

class SiSendParamWrapper : public si_core::ISiSendInvitationParam {
public:
	SiSendParamWrapper();
	virtual ~SiSendParamWrapper() {}

	virtual SceSize GetRecipientCount() const { return m_recipients.size(); }
	virtual const char *GetRecipient(SceSize idx) const { return m_recipients[idx].c_str(); }
	virtual const char *GetMessage() const { return m_message.c_str(); }
	virtual const si_core::DataSource *GetInvitationData() const
	{
		return (m_dataSource.ptr != NULL) ? &m_dataSource : NULL;
	}

	paf::vector<paf::string> m_recipients;
	paf::string m_message;
	si_core::DataSource m_dataSource;
};

SceInt32 ValidateSendParam(const SiSendParamWrapper *param);

/* --- PageBase & PopupPageBase --- */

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
	static void SwitchToErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId);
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
	void DisableLaunchButton(paf::ui::ButtonBase *btn);
	void StopPowerTickTimer();
	static void OnPowerTickTimer(SceInt32 type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData);
	void StartPowerTickTimer();
	static void OnBusyDelayTimer(SceInt32 type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData);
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

/* --- PageManager --- */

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

/* --- SendState held inside SiDialogApp --- */

class SendState : public RefObj {
public:
	SendState() {}
	virtual ~SendState() {}

	paf::vector<IntrusivePtr<UserItem> > m_recipients;
	paf::vector<IntrusivePtr<UserItem> > m_addedRecipients;
	paf::wstring m_body;
	paf::string m_sessionId;
};

/* --- SiDialogApp --- */

class SiDialogApp {
public:
	explicit SiDialogApp(paf::Plugin *plugin);
	~SiDialogApp();

	SceInt32 Initialize(const InvitationPluginState *state,
			    const SceInvitationDialogParam *param,
			    const SceNpCommunicationId *commId);
	SceInt32 Terminate();

	bool IsMainThread() const;
	void SetResult(IntrusivePtr<SiInvitationEntry> entry,
		       IntrusivePtr<SiSessionEntry> session,
		       SceInt32 errorCode, SceInt32 userAction, SceInt32 dialogStatus);
	void WriteDialogResults(CommonDialogInvitationParam *work);
	void UpdateSendState(const SendState &state);
	void SetAddedRecipients(const paf::vector<IntrusivePtr<UserItem> > &users);
	void WriteSendData(CommonDialogInvitationParam *work);

	paf::Plugin *GetPlugin() const { return m_plugin; }
	const SceInvitationDialogParam &GetParam() const { return m_param; }
	const InvitationPluginState &GetPluginState() const { return m_state; }
	const SceNpCommunicationId &GetCommId() const { return m_commId; }
	const paf::string &GetCommIdStr() const { return m_commIdStr; }
	const paf::string &GetTitleIdStr() const { return m_titleIdStr; }
	const paf::string &GetTitleNameStr() const { return m_titleNameStr; }
	SceInt32 GetDialogStatus() const { return m_dialogStatus; }
	void SetDialogStatus(SceInt32 st) { m_dialogStatus = st; }

	EventManager &GetEventMgr() { return m_eventMgr; }
	SiServiceClient *GetServiceClient() const { return m_serviceClient.Get(); }
	TaskManager *GetTaskMgr() const { return m_taskMgr.Get(); }
	PageManager *GetPageMgr() const { return m_pageMgr.Get(); }
	DialogManager *GetDialogMgr() const { return m_dialogMgr.Get(); }
	NetworkManager *GetNetworkMgr() const { return m_networkMgr.Get(); }
	SiDataManager *GetDataMgr() const { return m_dataMgr.Get(); }
	SendState &GetSendState() { return m_sendState; }
	const SendState &GetSendState() const { return m_sendState; }

private:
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
	SceInvitationDialogParam m_param;
	InvitationPluginState m_state;
	SceInt32 m_dialogStatus;
	SceNpCommunicationId m_commId;
	paf::string m_commIdStr;
	SceUID m_mainThreadId;
	paf::string m_titleIdStr;
	paf::string m_titleNameStr;
	EventManager m_eventMgr;
	IntrusivePtr<SiDataManager> m_dataMgr;
	IntrusivePtr<SiServiceClient> m_serviceClient;
	IntrusivePtr<TaskManager> m_taskMgr;
	IntrusivePtr<NetworkManager> m_networkMgr;
	IntrusivePtr<PageManager> m_pageMgr;
	IntrusivePtr<DialogManager> m_dialogMgr;
	IntrusivePtr<SiSessionEntry> m_resultSession;
	IntrusivePtr<SiInvitationEntry> m_resultItem;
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

/* --- Concrete SiTask subclasses & static Enqueue helpers (si_req_mgr.cpp) --- */

SceInt32 EnqueueInitServiceTask();
SceInt32 EnqueueFetchListTask();
IntrusivePtr<SiTask> EnqueueFetchDetailTask(IntrusivePtr<SiInvitationEntry> entry,
					    IntrusivePtr<SiSessionEntry> session = IntrusivePtr<SiSessionEntry>());
SceInt32 EnqueueFetchSessionInfoTask(const paf::string &sessionId);
IntrusivePtr<SiTask> EnqueueFetchIndexIconTask(IntrusivePtr<SiInvitationEntry> entry);
IntrusivePtr<SiTask> EnqueueFetchSessionImageTask(IntrusivePtr<SiSessionEntry> session);
SceInt32 EnqueueFetchSessionImageTask(const paf::string &sessionId);
SceInt32 EnqueueSendInvitationTask();
SceInt32 EnqueueUpdateFlagTask(IntrusivePtr<SiInvitationEntry> entry, SceUInt32 flagMask);

/* --- Shared UI / formatting / image helpers (si_req_mgr.cpp) --- */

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

/* --- Concrete UI page classes (8 pages) --- */

class ErrorOnlyPage : public PageBase {
public:
	ErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId);
	virtual ~ErrorOnlyPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ERROR_ONLY; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x11CABCA8u); }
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
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xFB43BBEFu); }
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
	paf::ui::ListView *m_listView;
	paf::ui::Button *m_okBtn;
	paf::vector<IntrusivePtr<UserItem> > m_origRecipients;
	paf::vector<IntrusivePtr<UserItem> > m_recipients;
};

class OnlineIdInputPage : public PageBase {
public:
	OnlineIdInputPage();
	virtual ~OnlineIdInputPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ONLINE_ID; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xC66A325Du); }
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

class InvitationListPage : public PageBase {
public:
	InvitationListPage();
	virtual ~InvitationListPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_INV_LIST; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xA8B0C645u); }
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
		explicit ListFactory(InvitationListPage *owner) : m_owner(owner) {}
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
		InvitationListPage *m_owner;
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
	paf::vector<IntrusivePtr<SiInvitationEntry> > m_items;
};

class InvitationGetPage : public PageBase {
public:
	InvitationGetPage();
	virtual ~InvitationGetPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_INV_GET; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x28F5B7A3u); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	bool InitWidgets();
	void StartFetchDetail();
	SceInt32 LoadDetailEntry();
	void UpdateUi();
	void SyncCardSize();
	void OnDetailDone(IntrusivePtr<DialogEvent> ev);
	void OnIndexIconDone(IntrusivePtr<DialogEvent> ev);
	void OnTitleIconDone(IntrusivePtr<DialogEvent> ev);
	void OnProfileDone(IntrusivePtr<DialogEvent> ev);
	void OnLaunchDecide();
	__attribute__((noinline)) void OnCornerBack();

	paf::ui::Widget *m_balloon;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Button *m_refreshBtn;
	paf::ui::Plane *m_spinnerPlane;
	paf::ui::Button *m_launchBtn;
	paf::ui::Plane *m_indexIconPlane;
	paf::ui::Plane *m_appIconHolder;
	paf::ui::AppIconSimple *m_appIcon;
	IntrusivePtr<SiInvitationEntry> m_entry;
	paf::ui::CornerButton *m_cornerBtn;
	paf::ui::Plane *m_avatar;
	paf::ui::ScrollView *m_scrollView;
	paf::ui::Text *m_senderText;
	paf::ui::Text *m_msgText;
	paf::ui::Text *m_platformHint;
	paf::ui::Text *m_updatedTimeText;
	paf::ui::Text *m_dateText;
	paf::ui::Text *m_titleNameText;
	paf::ui::Box *m_cardBox;
	paf::ui::Text *m_expireText;
	IntrusivePtr<IconEntry> m_indexIconEntry;
	IntrusivePtr<SiTask> m_detailTask;
	IntrusivePtr<SiTask> m_indexIconTask;
};

class InvitationDetailPage : public PageBase {
public:
	InvitationDetailPage();
	virtual ~InvitationDetailPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_INV_DETAIL; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xB1A2FE88u); }
	virtual SceInt32 OnEvent(IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	bool InitWidgets();
	void ApplyActivateParam(IntrusivePtr<RefObj> param);
	void StartFetchDetail();
	SceInt32 LoadDetailEntry();
	void ShowErrorDialog(SceInt32 errorCode, SceUInt32 msgResId);
	void LaunchSession();
	void PopulateMemberChips();
	void UpdateElapsedTime();
	void UpdateSessionUi();
	void UpdateUi();
	void LayoutMemberChips();
	void SyncCardSize();
	void OnOpenMemberList();
	void OnLaunchDecide();
	__attribute__((noinline)) void OnCornerBack();
	void OnDetailDone(IntrusivePtr<DialogEvent> ev);
	void OnSessionImageDone(IntrusivePtr<DialogEvent> ev);
	void OnTitleIconDone(IntrusivePtr<DialogEvent> ev, bool matchUrl);
	void OnProfileDone(IntrusivePtr<DialogEvent> ev);

	IntrusivePtr<SiInvitationEntry> m_entry;
	IntrusivePtr<SiSessionEntry> m_sessionEntry;
	bool m_memberChipsLaidOut;
	paf::ui::CornerButton *m_cornerBtn;
	bool m_pendingLaunch;
	SceUInt32 m_platformFlags;
	paf::ui::Widget *m_balloon;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Button *m_refreshBtn;
	paf::ui::Plane *m_spinnerPlane;
	paf::ui::Plane *m_titleIcon;
	paf::ui::Plane *m_sessionImagePlane;
	paf::ui::Button *m_launchBtn;
	paf::ui::Box *m_memberChipHost;
	paf::ui::Plane *m_avatar;
	paf::ui::ScrollView *m_scrollView;
	paf::ui::Text *m_senderText;
	paf::ui::Widget *m_headerExtra;
	paf::ui::Button *m_memberBtn;
	paf::ui::Text *m_msgText;
	paf::ui::Text *m_platformHint;
	paf::ui::Text *m_updatedTimeText;
	paf::ui::Text *m_dateText;
	paf::ui::Text *m_elapsedTimeText;
	paf::ui::Text *m_memberCountText;
	paf::ui::Text *m_titleNameText;
	paf::ui::Box *m_cardBox;
	paf::ui::Text *m_sessionNameText;
	paf::ui::Text *m_expireText;
	IntrusivePtr<IconEntry> m_titleIconEntry;
	IntrusivePtr<SiTask> m_detailTask;
	IntrusivePtr<SiTask> m_sessionImageTask;
	paf::string m_titleIconUrl;
};

class InvitationSendPage : public PageBase {
public:
	static const SceSize kMaxVisibleChips = 6;

	InvitationSendPage();
	virtual ~InvitationSendPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_INV_SEND; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xFE6FA039u); }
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
	void UpdateSessionUi(IntrusivePtr<SiSessionEntry> session);
	inline void LayoutRecipientChips();
	void SaveSendState();
	SceInt32 OpenProgressDialog();
	void BeginSend();
	void ConfirmDiscard();
	void ShowSendError(SceInt32 errorCode);
	void OnSendCanceled();
	void OnSendDone(IntrusivePtr<DialogEvent> ev);
	__attribute__((noinline)) void OnLookupDone(IntrusivePtr<DialogEvent> ev);
	void OnSessionInfoDone(IntrusivePtr<DialogEvent> ev);
	void OnSessionImageDone(IntrusivePtr<DialogEvent> ev);
	void OnTitleIconDone(IntrusivePtr<DialogEvent> ev);
	void OnProfileDone(IntrusivePtr<DialogEvent> ev);
	void SyncCardSize();

	paf::ui::ScrollView *m_scrollView;
	paf::ui::Widget *m_balloon;
	paf::ui::Plane *m_avatar;
	paf::ui::Box *m_addrContainer;
	paf::ui::Button *m_addrBtn;
	paf::ui::Box *m_addrChipBox;
	paf::ui::Box *m_addrChips[kMaxVisibleChips];
	paf::ui::Plane *m_moreDots;
	paf::ui::Text *m_titleNameText;
	paf::ui::Box *m_cardBox;
	paf::ui::Text *m_expireText;
	paf::ui::Plane *m_defaultIconPlane;
	paf::ui::Box *m_platformBox;
	paf::ui::Text *m_sessionNameText;
	paf::ui::Text *m_memberCountText;
	paf::ui::Plane *m_sessionImagePlane;
	paf::ui::AppIconSimple *m_appIcon;
	paf::ui::TextBox *m_textBox;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Button *m_sendBtn;
	paf::vector<IntrusivePtr<UserItem> > m_recipients;
	SceUInt32 m_lookupSeq;
	paf::string m_sessionId;
	IntrusivePtr<IconEntry> m_sessionImageEntry;
};

class MemberListPage : public PageBase {
public:
	MemberListPage();
	virtual ~MemberListPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_MEMBER_LIST; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x66E41E43u); }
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
		explicit ListFactory(MemberListPage *owner) : m_owner(owner) {}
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
		MemberListPage *m_owner;
	};

	void SyncListView();

	paf::ui::ListView *m_listView;
	paf::vector<IntrusivePtr<UserItem> > m_members;
	IntrusivePtr<SiInvitationEntry> m_entry;
};

} /* namespace si_dlg */

#endif /* INVITATION_IMPL_COMMON_H */
