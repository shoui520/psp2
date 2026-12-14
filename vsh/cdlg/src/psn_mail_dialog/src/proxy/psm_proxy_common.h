/*
 * Shared declarations, event IDs, resource/widget hashes, data models,
 * managers, and page base classes for SceNpMessageDlgImplPlugin
 * (vs0:sys/external/np_message_dialog_impl.suprx).
 */
#ifndef PSM_PROXY_COMMON_H
#define PSM_PROXY_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <np/np_common.h>
#include <np/np_message.h>
#include <np_message_dialog.h>
#include <plugin.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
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
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <popup_list.h>
#include "msg_api_types.h"
#include "msg_api_sync.h"
#include "msg_api_session.h"

namespace psm_proxy {

/* Default neutral gray panel color (0.6, 0.6, 0.6, 1.0) emitted per TU */
static const paf::math::v4 kDefaultGrayColor(0.6f, 0.6f, 0.6f, 1.0f);

/* Sony's 3-call FindChild + IsInherit cast pattern */
#define PSM_FIND_CHILD_CAST(parent, hash, Type) \
	(((parent)->FindChild(paf::IDParam(hash), 0) != NULL && \
	  (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(Type::TypeName())) \
	 ? static_cast<Type *>((parent)->FindChild(paf::IDParam(hash), 0)) : NULL)

/* Dialog / page / manager event IDs */
enum EventId {
	EV_NONE                     = 0,
	EV_PAGE_ACTIVATE            = 1,
	EV_PAGE_DEACTIVATE          = 2,
	EV_DIALOG_OPEN              = 3,
	EV_DIALOG_CLOSE             = 4,
	EV_DIALOG_PROGRESS          = 5,
	EV_PAGE_DISMISS             = 6,
	EV_APP_FINISH               = 7,
	EV_SEND_CANCEL_PROGRESS     = 8,
	EV_SEND_DISCARD_CONFIRM     = 9,
	EV_SEND_ERROR_OK            = 10,
	EV_ONLINE_ID_ERROR_OK       = 11,
	EV_GET_CANCEL_WAIT          = 12,
	EV_GET_FINISH               = 13,
	EV_ERROR_ONLY_OK            = 14,

	EV_TASK_INIT                = 15,
	EV_TASK_INIT_DONE           = 16,
	EV_TASK_SYNC                = 17,
	EV_TASK_SYNC_DONE           = 18,
	EV_TASK_FETCH_DETAIL        = 19,
	EV_TASK_FETCH_DETAIL_DONE   = 20,
	EV_TASK_GET_LIST            = 21,
	EV_TASK_GET_LIST_DONE       = 22,
	EV_TASK_GET_MSG             = 23,
	EV_TASK_GET_MSG_DONE        = 24,
	EV_TASK_SEND                = 25,
	EV_TASK_SEND_PROGRESS       = 26,
	EV_TASK_SEND_DONE           = 27,
	EV_TASK_EXTRACT_GET         = 28,
	EV_TASK_EXTRACT_GET_DONE    = 29,
	EV_TASK_MARK_READ           = 30,
	EV_TASK_MARK_READ_DONE      = 31,
	EV_TASK_MARK_USED           = 32,
	EV_TASK_MARK_USED_DONE      = 33,
	EV_TASK_GET_URI             = 34,
	EV_TASK_GET_URI_DONE        = 35,
	EV_TASK_GET_LATEST          = 36,
	EV_TASK_GET_LATEST_DONE     = 37,
	EV_TASK_PUSH_NOTIFY         = 38,
	EV_TASK_CANCEL              = 39,
	EV_FATAL_ERROR              = 40,
	EV_FATAL_ERROR_OK           = 41,

	EV_NET_FETCH_PROFILE        = 42,
	EV_NET_FETCH_TITLE_ICON     = 43,
	EV_NET_FETCH_TITLE_ICON_DONE = 44,
	EV_NET_LOAD_IMAGE           = 45,
	EV_NET_LOAD_IMAGE_DONE      = 46,
	EV_NET_LOOKUP_NPIDS         = 47,
	EV_NET_LOOKUP_NPIDS_DONE    = 48,
	EV_NET_CHECK_BLOCKED        = 49,
	EV_NET_CHECK_BLOCKED_DONE   = 50,
	EV_LIST_APPLY_DIFF          = 51,
	EV_NET_FETCH_PROFILE_DONE   = 52
};

/* Logical page IDs managed by PageManager */
enum PageId {
	PAGE_ID_NONE           = 0,
	PAGE_ID_ERROR_ONLY     = 1,
	PAGE_ID_MESSAGE_LIST   = 2,
	PAGE_ID_MESSAGE_DETAIL = 3,
	PAGE_ID_MESSAGE_SEND   = 4,
	PAGE_ID_MESSAGE_GET    = 5,
	PAGE_ID_ADDRESS_LIST   = 6,
	PAGE_ID_ONLINE_ID      = 7
};

/* Dialog control type IDs */
enum DialogCtrlType {
	DIALOG_TYPE_MSG   = 513,     /* 0x201 */
	DIALOG_TYPE_ERROR = 514,     /* 0x202 */
	DIALOG_TYPE_ANY_A = 0xFFFE,
	DIALOG_TYPE_ANY_B = 0xFFFF
};

/* Shared plugin work memory layout (2756 bytes, shared with libcdlg_np_message) */
struct NpMessageDialogPluginState {
	SceInt32 dialogStatus;                                      /* +0x000 (work +492) */
	SceNpId sendNpIds[SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS];    /* +0x004 (576B) */
	SceUInt32 sendNpIdCount;                                    /* +0x244 (4B) */
	SceNpId savedRecipients[SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS]; /* +0x248 (576B) */
	SceUInt32 savedRecipientCount;                              /* +0x488 (4B) */
	wchar_t savedBody[513];                                     /* +0x48C (1026B) */
	SceUInt16 reservedPad;                                      /* +0x88E (2B) */
};

struct CommonDialogNpMessageWork {
	SceNpMessageDialogParam param;         /* +0x000 (140B) */
	SceNpMessageDialogResult result;       /* +0x08C (352B) */
	NpMessageDialogPluginState state;      /* +0x1EC (2192B) */
	SceInt32 drawPriority;                 /* +0xA7C (4B) */
	SceCommonDialogColor bgColor;          /* +0xA80 (4B) */
	char apiName[64];                      /* +0xA84 (64B) */
};

typedef char CheckNpMessageWorkSize[sizeof(CommonDialogNpMessageWork) == 2756 ? 1 : -1];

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

/* Forward declarations for early per-TU IntrusivePtr specializations */
class DialogCtrlBase;
class PageBase;
class DialogEvent;
class MessageItem;
class UserItem;
class StringPayload;
} /* namespace psm_proxy */

#ifdef PSM_PAGE_ERROR_NOINLINE
namespace msg_api {
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::MessageItem>::~IntrusivePtr();
} /* namespace msg_api */
#endif

#ifdef PSM_TASK_NOINLINE
namespace msg_api {
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogEvent>::~IntrusivePtr();
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogEvent> &
IntrusivePtr<psm_proxy::DialogEvent>::operator=(
	const IntrusivePtr<psm_proxy::DialogEvent> &other);
} /* namespace msg_api */
#endif

#ifdef PSM_PAGE_GET_NOINLINE
namespace msg_api {
template<> inline __attribute__((noinline))
IntrusivePtr<RefObj>::IntrusivePtr(RefObj *p, bool addRef);
template<> inline __attribute__((noinline))
IntrusivePtr<RefObj>::~IntrusivePtr();
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogCtrlBase>::IntrusivePtr(psm_proxy::DialogCtrlBase *p, bool addRef);
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogCtrlBase>::~IntrusivePtr();
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::PageBase>::IntrusivePtr(psm_proxy::PageBase *p, bool addRef);
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::PageBase>::~IntrusivePtr();
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::MessageItem>::IntrusivePtr(psm_proxy::MessageItem *p, bool addRef);
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::MessageItem> &
IntrusivePtr<psm_proxy::MessageItem>::operator=(
	const IntrusivePtr<psm_proxy::MessageItem> &other);
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::StringPayload>::~IntrusivePtr();
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::UserItem>::~IntrusivePtr();
template<> inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogEvent>::IntrusivePtr(
	const IntrusivePtr<psm_proxy::DialogEvent> &other);
template<> inline __attribute__((noinline))
void IntrusivePtr<psm_proxy::DialogEvent>::Reset(psm_proxy::DialogEvent *p);
} /* namespace msg_api */
#endif

namespace psm_proxy {

/* Event object dispatched through NpMessageDialogEvent (40 bytes) */
class DialogEvent : public msg_api::RefObj {
public:
	DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
		    const msg_api::IntrusivePtr<msg_api::RefObj> &obj);
	virtual ~DialogEvent();

	void Cancel();
	bool IsCanceled() const { return (m_flags & 1u) != 0; }
	bool IsMainThread() const { return (m_flags & 0x10000000u) != 0; }
#ifdef PSM_PAGE_GET_NOINLINE
	__attribute__((noinline))
#endif
	msg_api::IntrusivePtr<msg_api::RefObj> GetObject() const
	{
		return m_obj;
	}

	SceInt32 m_id;                                      /* +0x08 */
	SceInt32 m_pad;                                     /* +0x0C */
	SceInt64 m_valueA;                                  /* +0x10 */
	SceInt64 m_valueB;                                  /* +0x18 */
	msg_api::IntrusivePtr<msg_api::RefObj> m_obj;       /* +0x20 */
	SceUInt32 m_flags;                                  /* +0x24 */
};

/* Event listener interface */
class EventListener : public msg_api::RefObj {
public:
	virtual ~EventListener() {}
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev) = 0;
};

/* Generic vector wrapper payloads passed in DialogEvent::m_obj */
class UserItem;
class MessageItem;

class UserItemListPayload : public msg_api::RefObj {
public:
	UserItemListPayload() {}
#ifdef PSM_PAGE_GET_NOINLINE
	__attribute__((noinline))
#endif
	explicit UserItemListPayload(
		const paf::vector<msg_api::IntrusivePtr<UserItem> > &items)
		: m_items(items) {}
	virtual ~UserItemListPayload() {}

	paf::vector<msg_api::IntrusivePtr<UserItem> > m_items;
};

class MessageItemListPayload : public msg_api::RefObj {
public:
	MessageItemListPayload() {}
	virtual ~MessageItemListPayload() {}

	paf::vector<msg_api::IntrusivePtr<MessageItem> > m_items;
};

class StringPayload : public msg_api::RefObj {
public:
	StringPayload() {}
#ifdef PSM_PAGE_GET_NOINLINE
	__attribute__((noinline))
#endif
	explicit StringPayload(const paf::string &str) : m_str(str) {}
	explicit StringPayload(const char *str) : m_str(str != NULL ? str : "") {}
	virtual ~StringPayload() {}

	paf::string m_str;
};

class ImagePayload : public msg_api::RefObj {
public:
	ImagePayload() {}
	ImagePayload(const char *key, const paf::intrusive_ptr<paf::graph::Surface> &surf)
		: m_key(key != NULL ? key : ""), m_surface(surf) {}
	virtual ~ImagePayload() {}

	paf::string m_key;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

class LocalImageRequestPayload : public msg_api::RefObj {
public:
	LocalImageRequestPayload() {}
#ifdef PSM_PAGE_SEND_NOINLINE
	__attribute__((noinline))
#endif
	LocalImageRequestPayload(const char *key, const char *path)
		: m_key(key != NULL ? key : ""), m_path(path != NULL ? path : "") {}
	virtual ~LocalImageRequestPayload() {}

	paf::string m_key;
	paf::string m_path;
};

class SendStatePayload : public msg_api::RefObj {
public:
	SendStatePayload() : m_isSendReady(false) {}
	virtual ~SendStatePayload() {}

	SceInt32 m_isSendReady;
	paf::vector<msg_api::IntrusivePtr<UserItem> > m_recipients;
	paf::vector<msg_api::IntrusivePtr<UserItem> > m_addedRecipients;
	paf::wstring m_body;
};

/* User profile / recipient item (96 bytes) */
class UserItem : public msg_api::RefObj {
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

	SceUInt32 m_flags;                              /* +0x08: bit0=self, bit1=hasPanelColor */
	paf::string m_onlineId;                         /* +0x0C */
	SceNpId m_npId;                                 /* +0x18 (36B) */
	paf::string m_avatarUrl;                        /* +0x3C */
	paf::string m_panelUrl;                         /* +0x48 */
	SceUInt32 m_panelColor;                         /* +0x54 */
	SceUInt8 m_plusFlag;                            /* +0x58 */
	paf::common::WeakPtr<ProfileTextures> m_textures; /* +0x5C */
};

/* Message item displayed in list/detail/get views (128 bytes) */
class MessageItem : public msg_api::RefObj {
public:
	MessageItem(const msg_api::MsgApiMessageInfo &info, bool fullBody = false);
	virtual ~MessageItem();

	void ApplyIndexIcon(paf::Plugin *plugin, paf::ui::Widget *iconWidget);
	void SetImageCache(const paf::common::WeakPtr<ImagePayload> &cache);
	void SetDataSize(SceUInt32 dataSize);
	void MarkUsedFlag();
#ifdef PSM_PAGE_GET_NOINLINE
	__attribute__((noinline))
#endif
	msg_api::IntrusivePtr<UserItem> GetSender() const
	{
		return m_sender;
	}

	paf::string m_messageId;                                /* +0x08 */
	SceUInt64 m_recvDate;                                   /* +0x18 */
	msg_api::IntrusivePtr<UserItem> m_sender;               /* +0x20 */
	paf::wstring m_body;                                    /* +0x24 */
	SceUInt32 m_flags;                                      /* +0x30: bit0=read, bit2=used */
	SceInt32 m_dialogType;                                  /* +0x34: 1=AppData, 2=Invite, 3=Store */
	SceInt64 m_states;                                      /* +0x38 */
	SceInt32 m_messageKind;                                 /* +0x40 */
	SceUInt64 m_expireDate;                                 /* +0x48 */
	paf::wstring m_titleName;                               /* +0x50 */
	paf::string m_titleId;                                  /* +0x5C */
	paf::string m_npCommId;                                 /* +0x68 */
	SceUInt32 m_dataSize;                                   /* +0x74 */
	paf::common::WeakPtr<ImagePayload> m_image;             /* +0x78 */
	bool m_hasDetail;                                       /* +0x7C */
};

/* Development-mode semaphore guard preventing concurrent NpMessage + NpMessageDialog use */
class ConflictGuard {
public:
	ConflictGuard();
	~ConflictGuard();

	void Acquire();

private:
	SceUID m_semaId;
	bool m_created;
	bool m_sdkNewEnough;
};

/* Dual-queue (main thread + background worker thread) event bus */
class NpMessageDialogEvent : public paf::thread::Thread {
public:
	NpMessageDialogEvent();
	virtual ~NpMessageDialogEvent();

	SceInt32 Start();
	SceInt32 Stop();
	void AddListener(EventListener *listener);
	void RemoveListener(EventListener *listener);
	void ClearListeners();

	void PostSub(const msg_api::IntrusivePtr<DialogEvent> &ev);
	void PostSub(SceInt32 id, SceInt64 valueA = 0, SceInt64 valueB = 0,
		     msg_api::IntrusivePtr<msg_api::RefObj> obj = msg_api::IntrusivePtr<msg_api::RefObj>());
	void PostMain(SceInt32 id, SceInt64 valueA = 0, SceInt64 valueB = 0,
		      msg_api::IntrusivePtr<msg_api::RefObj> obj = msg_api::IntrusivePtr<msg_api::RefObj>());

	void ProcessMainQueue();
	static void MainThreadCallback(void *userData);
	virtual void EntryFunction();

private:
	paf::list<msg_api::IntrusivePtr<EventListener> > m_listeners;
	msg_api::Mutex m_listenerMutex;
	paf::list<msg_api::IntrusivePtr<DialogEvent> > m_mainQueue;
	msg_api::Mutex m_mainMutex;
	paf::list<msg_api::IntrusivePtr<DialogEvent> > m_subQueue;
	msg_api::Semaphore m_subSema;
	msg_api::Mutex m_subMutex;
};

/* Base class for managed CommonGuiDialog controllers */
class PageBase;

class DialogCtrlBase : public msg_api::RefObj {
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

/* Error dialog controller wrapping SceCommonGuiDialog_A6422883 */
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

/* Layout/progress/confirm message dialog controller wrapping SceCommonGuiDialog_FA31832E */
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
};

/* Singleton modal dialog manager listening for EV_DIALOG_OPEN/CLOSE/PROGRESS */
class DialogManager : public EventListener {
public:
	DialogManager();
	virtual ~DialogManager();

	void Register();
	void Unregister();
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);

	void OpenDialog(msg_api::IntrusivePtr<DialogCtrlBase> ctrl,
			msg_api::IntrusivePtr<PageBase> owner);
	void CloseDialog(SceInt32 dialogType);

private:
	void OpenInternal(msg_api::IntrusivePtr<DialogCtrlBase> ctrl,
			  msg_api::IntrusivePtr<PageBase> owner);
	void OpenChecked(msg_api::IntrusivePtr<DialogCtrlBase> ctrl,
			 msg_api::IntrusivePtr<PageBase> owner);
	void CloseInternal(SceInt32 dialogType);

	msg_api::IntrusivePtr<DialogCtrlBase> m_current;
};

/* Base class for all 7 dialog UI pages */
class PageBase : public msg_api::RefObj, public paf::ui::EventListener {
public:
	PageBase();
	virtual ~PageBase();

	virtual SceInt32 GetPageId() { return 0; }
	virtual paf::IDParam GetPageResId() = 0;
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev) { (void)ev; return 0; }
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose() {}
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param)
	{
		(void)fromPageId;
		(void)param;
		return 0;
	}
	virtual SceInt32 OnDeactivate(SceInt32 toPageId) { (void)toPageId; return 0; }

	void Activate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
	void Deactivate(SceInt32 toPageId);
	void StartBusySpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
			      paf::ui::Widget *refreshBtn);
	void StopBusySpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
			     paf::ui::Widget *refreshBtn);
	void ShowBusyDelayWidgets();
	static void OnBusyDelayTimer(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData);

	paf::ui::Widget *GetPageWidget() const { return m_pageWidget; }
	bool IsActive() const { return (m_stateFlags & 1u) != 0; }

protected:
	paf::ui::Widget *m_pageWidget;      /* +0x10 */
	SceUInt32 m_stateFlags;             /* +0x14 */
	paf::ui::Widget *m_busyShowWidget;  /* +0x18 */
	paf::ui::Widget *m_busyHideWidget;  /* +0x1C */
	SceInt32 m_busyTimerId;             /* +0x20 */
};

/* Popup-list-capable page base (AddressListPage) */
class PopupPageBase : public PageBase {
public:
	PopupPageBase();
	virtual ~PopupPageBase();

	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 closeResult,
				   SceInt32 selectedValue) = 0;

	void OpenPopupList(paf::ui::Widget *anchor,
			   const paf::vector<ShellPopupListItem> &items,
			   SceInt32 popupMode, const wchar_t *title,
			   SceInt32 focusIndex, SceInt32 anchorOffsetY,
			   float anchorOffsetX);

	static void StaticPopupSelect(int index, const ShellPopupListItem *item, void *ctx);
	static void StaticPopupClose(int result, void *ctx);

protected:
	paf::ui::Widget *m_popupAnchor;     /* +0x24 */
	SceInt32 m_selectedValue;           /* +0x28 */
};

/* Manages registered pages, active transitions, and event routing */
class PageManager : public EventListener {
public:
	PageManager();
	virtual ~PageManager();

	void Register();
	void Unregister();
	void AddPage(msg_api::IntrusivePtr<PageBase> page);
	msg_api::IntrusivePtr<PageBase> GetPage(SceInt32 pageId);
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);

private:
	static void DetachButtonListeners(paf::ui::Widget *widget, paf::ui::EventListener *listener);

	paf::map<SceInt32, msg_api::IntrusivePtr<PageBase> > m_pages;
	msg_api::IntrusivePtr<PageBase> m_activePage;
	msg_api::IntrusivePtr<PageBase> m_prevPage;
};

/* Network worker: NP community profiles, title icon XML, local images, NP ID lookup, block check */
class NpMessageDialogNetwork : public EventListener, public paf::thread::Thread {
public:
	NpMessageDialogNetwork();
	virtual ~NpMessageDialogNetwork();

	void Register();
	void Unregister();
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual void EntryFunction();

private:
	paf::intrusive_ptr<paf::graph::Surface> LoadSurfaceFromFile(
		paf::common::SharedPtr<paf::File> file, paf::Plugin *plugin, SceInt32 *outErr);
	paf::intrusive_ptr<paf::graph::Surface> LoadSurfaceFromPath(
		const char *path, paf::Plugin *plugin, SceInt32 *outErr);
	paf::intrusive_ptr<paf::graph::Surface> LoadSurfaceFromUrl(
		const char *url, paf::Plugin *plugin, SceInt32 *outErr);

	msg_api::IntrusivePtr<DialogEvent> m_activeEvent;
	paf::list<msg_api::IntrusivePtr<DialogEvent> > m_queue;
	msg_api::Semaphore m_sema;
	msg_api::Mutex m_mutex;
	paf::vector<msg_api::IntrusivePtr<UserItem> > m_pendingUsers;
	paf::list<paf::common::SharedPtr<ProfileTextures> > m_profileCache;
	msg_api::IntrusivePtr<ImagePayload> m_titleIconPayload;
	paf::common::SharedPtr<ImagePayload> m_lastMsgImage;
	SceInt32 m_titleCtxId;
};

/* MsgApi task worker: bridges UI events 15..39 to msg_api::MsgApiSession */
class NpMessageDialogTask : public EventListener, public paf::thread::Thread {
public:
	NpMessageDialogTask();
	virtual ~NpMessageDialogTask();

	void Register();
	void Unregister();
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual void EntryFunction();

	msg_api::IntrusivePtr<UserItem> GetOrCreateUser(const char *onlineId);
#ifdef PSM_PAGE_SEND_NOINLINE
	__attribute__((noinline))
#endif
	msg_api::IntrusivePtr<UserItem> GetSelfUser() const { return m_selfUser; }
	void GetMessageListSnapshot(paf::vector<msg_api::IntrusivePtr<MessageItem> > &out);
	paf::common::SharedPtr<paf::File> OpenIndexIcon(MessageItem *msg);
	bool IsSignedIn() const { return m_isSignedIn; }

private:
	static void StaticMsgApiCallback(const msg_api::MsgApiCallbackData *event, void *userData);
	void OnMsgApiCallback(const msg_api::MsgApiCallbackData *event);
	void WaitWithCancelCheck();
	void PostTaskResult(SceInt32 doneEventId, SceInt32 resultCode, SceInt64 reqPtr,
			    const msg_api::IntrusivePtr<msg_api::RefObj> &obj);

	msg_api::IntrusivePtr<DialogEvent> m_activeEvent;
	paf::list<msg_api::IntrusivePtr<DialogEvent> > m_queue;
	msg_api::Semaphore m_sema;
	msg_api::Mutex m_mutex;
	msg_api::Semaphore m_waitSema;
	bool m_isSignedIn;
	msg_api::IntrusivePtr<UserItem> m_selfUser;
	paf::map<paf::string, msg_api::IntrusivePtr<UserItem> > m_userCache;
	msg_api::Mutex m_userCacheMutex;
	msg_api::IntrusivePtr<MessageItem> m_detailMsg;
	paf::vector<msg_api::IntrusivePtr<MessageItem> > m_msgList;
	msg_api::Mutex m_msgListMutex;
	msg_api::MsgApiSession *m_session;
	bool m_sessionInited;
	SceInt64 m_groupId;
	SceInt32 m_msgKind;
	SceInt32 m_waitResult;
	SceInt32 m_activeTaskId;
};

/* Top-level plugin application singleton */
class NpMessageDialogApp {
public:
	explicit NpMessageDialogApp(paf::Plugin *plugin);
	~NpMessageDialogApp();

	SceInt32 Initialize(const NpMessageDialogPluginState *state,
			    const SceNpMessageDialogParam *param,
			    const SceNpCommunicationId *commId);
	SceInt32 Terminate();

	bool IsMainThread() const;
	void SetResult(const msg_api::IntrusivePtr<MessageItem> &msg,
		       SceInt32 userAction, SceInt32 resultCode, SceInt32 dialogStatus);
	void WriteDialogResults(CommonDialogNpMessageWork *work);
	void UpdateSendState(const SendStatePayload &state);
	void SetAddedRecipients(const paf::vector<msg_api::IntrusivePtr<UserItem> > &users);
	void WriteSendData(CommonDialogNpMessageWork *work);
	void SetLaunchUri(const char *uri);

	paf::Plugin *GetPlugin() const { return m_plugin; }
	const SceNpMessageDialogParam &GetParam() const { return m_param; }
	SceNpMessageDialogParam &GetParamMutable() { return m_param; }
	const SceNpCommunicationId &GetCommId() const { return m_commId; }
	const paf::string &GetCommIdStr() const { return m_commIdStr; }
	const paf::string &GetTitleIdStr() const { return m_titleIdStr; }
	const paf::string &GetTitleNameStr() const { return m_titleNameStr; }
	const paf::string &GetLaunchUri() const { return m_launchUri; }
	SceInt32 GetDialogStatus() const { return m_dialogStatus; }
	void SetDialogStatus(SceInt32 st) { m_dialogStatus = st; }

	NpMessageDialogEvent &GetEventBus() { return m_eventBus; }
	NpMessageDialogTask *GetTaskMgr() const { return m_taskMgr.Get(); }
	PageManager *GetPageMgr() const { return m_pageMgr.Get(); }
	DialogManager *GetDialogMgr() const { return m_dialogMgr.Get(); }
	NpMessageDialogNetwork *GetNetworkMgr() const { return m_networkMgr.Get(); }

	SendStatePayload &GetSendState() { return m_sendState; }
	const SendStatePayload &GetSendState() const { return m_sendState; }

private:
	paf::Plugin *m_plugin;
	SceNpMessageDialogParam m_param;
	SceInt32 m_dialogStatus;
	SceNpCommunicationId m_commId;
	paf::string m_commIdStr;
	SceUID m_mainThreadId;
	paf::string m_titleIdStr;
	paf::string m_titleNameStr;
	paf::string m_launchUri;
	NpMessageDialogEvent m_eventBus;
	msg_api::IntrusivePtr<NpMessageDialogTask> m_taskMgr;
	msg_api::IntrusivePtr<PageManager> m_pageMgr;
	msg_api::IntrusivePtr<DialogManager> m_dialogMgr;
	msg_api::IntrusivePtr<NpMessageDialogNetwork> m_networkMgr;
	msg_api::IntrusivePtr<MessageItem> m_resultMessage;
	SceInt32 m_resultUserAction;
	SceInt32 m_resultCode;
	SendStatePayload m_sendState;
	ConflictGuard m_conflictGuard;
};

/* Global app accessor */
NpMessageDialogApp *GetApp();

/* Open a page with Sony's default bottom-slide transition (0x81036F00) */
#ifdef PSM_PAGE_DETAIL_NOINLINE
inline __attribute__((noinline))
#else
inline
#endif
paf::ui::Widget *OpenPageDefault(const paf::IDParam &resId)
{
	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = -1;
	openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
	return GetApp()->GetPlugin()->PageOpen(resId, openParam);
}

/* Utility functions (psm_util.cpp) */
paf::wstring FormatUtcDateTime(SceUInt64 utcTick, const wchar_t *fmt);
paf::wstring FormatCurrentLocalDateTime();
SceSize CopyUtf16ToUtf8Truncated(const paf::wstring &src, char *dst, SceSize maxBytes);
paf::string ToLowerAscii(const paf::string &src);

/* Concrete UI page classes (defined in their respective psm_page_*.cpp TUs) */
class ErrorOnlyPage : public PageBase {
public:
	ErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId);
	virtual ~ErrorOnlyPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ERROR_ONLY; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xC922E3B3u); }
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	SceInt32 m_errorCode;
	SceUInt32 m_msgResId;
};

class MessageGetPage : public PageBase {
public:
	MessageGetPage();
	virtual ~MessageGetPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_MESSAGE_GET; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xC922E3B3u); }
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	__attribute__((always_inline)) void PostTrackedTask(
		SceInt32 eventId, SceInt64 valueA = 0, SceInt64 valueB = 0,
		const msg_api::IntrusivePtr<msg_api::RefObj> &obj =
			msg_api::IntrusivePtr<msg_api::RefObj>());

	bool m_canceled;
	msg_api::IntrusivePtr<MessageItem> m_msg;
	msg_api::IntrusivePtr<DialogEvent> m_pendingEvent;
	SceInt32 m_lookupSeq;
};

class OnlineIdInputPage : public PageBase {
public:
	OnlineIdInputPage();
	virtual ~OnlineIdInputPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ONLINE_ID; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xE9C8176Fu); }
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	inline void ShiftInputWidgets(float deltaY);

	paf::ui::Button *m_okBtn;
	paf::ui::PlaneButton *m_backBtn;
	paf::ui::Text *m_labelText;
	paf::ui::TextBox *m_textBox;
};

class AddressListPage : public PopupPageBase {
public:
	AddressListPage();
	virtual ~AddressListPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_ADDRESS_LIST; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0xE3FABBCAu); }
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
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
		}
		virtual void Start(StartParam &param)
		{
			(void)param;
		}
		virtual void Stop(StopParam &param)
		{
			(void)param;
		}
	private:
		AddressListPage *m_owner;
	};

	void UpdateAddRowVisibility(bool show, paf::ui::Widget *addItem);
	void AddRecipient(const msg_api::IntrusivePtr<UserItem> &user);

	bool m_isFixedRecipients;
	SceUInt32 m_maxRecipients;
	paf::ui::ListView *m_listView;
	paf::ui::Button *m_okBtn;
	paf::vector<msg_api::IntrusivePtr<UserItem> > m_origRecipients;
	paf::vector<msg_api::IntrusivePtr<UserItem> > m_recipients;
};

class MessageDetailPage : public PageBase {
public:
	MessageDetailPage();
	virtual ~MessageDetailPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_MESSAGE_DETAIL; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x8733AFAE); }
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	inline void StartBusy();
	void StopBusy(bool onlySpinner = false);
	void PostFetchDetail();
	void LaunchAttachment();
	void RefreshUI();

	paf::ui::Widget *m_rootPlane;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_refreshBtn;
	paf::ui::Widget *m_spinnerPlane;
	paf::ui::Widget *m_updatedTimeText;
	paf::ui::Widget *m_footerBtn;
	paf::ui::Widget *m_senderText;
	paf::ui::Widget *m_balloonWidget;
	paf::ui::Widget *m_avatarPlane;
	paf::ui::Widget *m_dateText;
	paf::ui::Widget *m_bodyText;
	paf::ui::Widget *m_attachCardPlane;
	paf::ui::Widget *m_attachIconPlane;
	paf::ui::AppIconSimple *m_appIcon;
	paf::ui::Widget *m_attachTitleText;
	paf::ui::Widget *m_attachExpireText;
	paf::ui::Widget *m_actionBtn;
	msg_api::IntrusivePtr<MessageItem> m_msg;
	msg_api::IntrusivePtr<DialogEvent> m_pendingEvent;
};

class MessageListPage : public PageBase {
public:
	MessageListPage();
	virtual ~MessageListPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_MESSAGE_LIST; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x30642470u); }
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

	paf::ui::ListItem *CreateListItem(paf::ui::listview::ItemFactory::CreateParam &param);
	void DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param);

private:
	class ListFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ListFactory(MessageListPage *owner) : m_owner(owner) {}
		virtual ~ListFactory() {}
		virtual paf::ui::ListItem *Create(CreateParam &param)
		{
			return m_owner->CreateListItem(param);
		}
		virtual void Dispose(DisposeParam &param)
		{
			m_owner->DisposeListItem(param);
		}
		virtual void Start(StartParam &param)
		{
			(void)param;
		}
		virtual void Stop(StopParam &param)
		{
			(void)param;
		}
	private:
		MessageListPage *m_owner;
	};

	void StartSync(bool forceSync);
	inline void StopBusy();
	inline void ApplyListDiff();

	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_refreshBtn;
	paf::ui::Widget *m_spinnerPlane;
	paf::ui::Widget *m_updatedTimeText;
	paf::vector<msg_api::IntrusivePtr<MessageItem> > m_items;
	msg_api::IntrusivePtr<DialogEvent> m_pendingEvent;
};

class MessageSendPage : public PageBase {
public:
	static const SceUInt32 kMaxRecipientChips = 6;

	MessageSendPage();
	virtual ~MessageSendPage();

	virtual SceInt32 GetPageId() { return PAGE_ID_MESSAGE_SEND; }
	virtual paf::IDParam GetPageResId() { return paf::IDParam(0x4B62DE31u); }
	virtual SceInt32 OnEvent(msg_api::IntrusivePtr<DialogEvent> ev);
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnClose();
	virtual SceInt32 OnActivate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param);
	virtual SceInt32 OnDeactivate(SceInt32 toPageId);

private:
	void RefreshRecipientsUI();
	__attribute__((always_inline)) void LayoutRecipientChips();
	void SyncSendStateToApp();
	void StartSendLookup();
	void BeginSend();
	inline void ShiftForIme(bool open);
	inline void ScrollToCaret(SceInt32 eventType);

	paf::ui::Widget *m_rootPlane;
	paf::ui::ScrollViewBase *m_scrollView;
	paf::ui::Widget *m_selfBalloon;
	paf::ui::Widget *m_selfAvatar;
	paf::ui::Widget *m_editRecipientsBtn;
	paf::ui::Widget *m_recipientsPlane;
	paf::ui::Widget *m_chipBoxes[kMaxRecipientChips];
	paf::ui::Widget *m_chipBtns[kMaxRecipientChips];
	paf::ui::Widget *m_overflowPlane;
	paf::ui::Widget *m_attachCardPlane;
	paf::ui::Widget *m_attachIconPlane;
	paf::ui::AppIconSimple *m_appIcon;
	paf::ui::Widget *m_attachTitleText;
	paf::ui::Widget *m_attachExpireText;
	paf::ui::TextBox *m_fixedTextBox;
	paf::ui::TextBox *m_editTextBox;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_sendBtn;
	paf::wstring m_fixedText;
	paf::wstring m_editText;
	paf::vector<msg_api::IntrusivePtr<UserItem> > m_recipients;
	SceUInt32 m_lookupSeq;
	bool m_imeShifted;
	bool m_initialized;
	msg_api::IntrusivePtr<DialogEvent> m_pendingEvent;
};

} /* namespace psm_proxy */

/* Sony keeps these specific template instantiations out of line in their spillover TUs */
namespace paf {

#ifdef PSM_PAGE_SEND_NOINLINE
template<>
inline __attribute__((noinline))
vector<msg_api::IntrusivePtr<psm_proxy::UserItem>,
       allocator<msg_api::IntrusivePtr<psm_proxy::UserItem> > > &
vector<msg_api::IntrusivePtr<psm_proxy::UserItem>,
       allocator<msg_api::IntrusivePtr<psm_proxy::UserItem> > >::operator=(const _Myt &src)
{
	_Myt(src).swap(*this);
	return *this;
}
#endif

#ifdef PSM_PAGE_ONLINE_ID_NOINLINE
template<>
inline __attribute__((noinline)) int
vector<msg_api::IntrusivePtr<psm_proxy::UserItem>,
       allocator<msg_api::IntrusivePtr<psm_proxy::UserItem> > >::push_back(
	const msg_api::IntrusivePtr<psm_proxy::UserItem> &val)
{
	if (count + 1 > limit && !reserve(limit + 10))
		return 0;
	::new ((void *)(ptr + count)) msg_api::IntrusivePtr<psm_proxy::UserItem>(val);
	return ++count;
}
#endif

#ifdef PSM_PAGE_ADDR_NOINLINE
template<>
inline __attribute__((noinline)) void
vector<msg_api::IntrusivePtr<psm_proxy::UserItem>,
       allocator<msg_api::IntrusivePtr<psm_proxy::UserItem> > >::clear()
{
	if (ptr != NULL) {
		for (size_type i = 0; i < count; ++i)
			ptr[i].~IntrusivePtr();
		alloc.deallocate(ptr, limit);
		ptr = NULL;
		count = 0;
		limit = 0;
	}
}
#endif

#ifdef PSM_PAGE_LIST_NOINLINE
template<>
inline __attribute__((noinline)) int
vector<msg_api::IntrusivePtr<psm_proxy::MessageItem>,
       allocator<msg_api::IntrusivePtr<psm_proxy::MessageItem> > >::push_back(
	const msg_api::IntrusivePtr<psm_proxy::MessageItem> &val)
{
	if (count + 1 > limit && !reserve(limit + 10))
		return 0;
	::new ((void *)(ptr + count)) msg_api::IntrusivePtr<psm_proxy::MessageItem>(val);
	return ++count;
}
#endif

} /* namespace paf */

namespace msg_api {

#ifdef PSM_PAGE_ERROR_NOINLINE
template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::MessageItem>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}
#endif

#ifdef PSM_PAGE_GET_NOINLINE
template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogCtrlBase>::IntrusivePtr(psm_proxy::DialogCtrlBase *p, bool addRef)
	: m_ptr(p)
{
	if (m_ptr != NULL && addRef)
		m_ptr->AddRef();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogCtrlBase>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::PageBase>::IntrusivePtr(psm_proxy::PageBase *p, bool addRef)
	: m_ptr(p)
{
	if (m_ptr != NULL && addRef)
		m_ptr->AddRef();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::PageBase>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::MessageItem>::IntrusivePtr(psm_proxy::MessageItem *p, bool addRef)
	: m_ptr(p)
{
	if (m_ptr != NULL && addRef)
		m_ptr->AddRef();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::MessageItem> &
IntrusivePtr<psm_proxy::MessageItem>::operator=(
	const IntrusivePtr<psm_proxy::MessageItem> &other)
{
	if (m_ptr != other.m_ptr)
		Reset(other.m_ptr);
	return *this;
}

template<>
inline __attribute__((noinline))
IntrusivePtr<RefObj>::IntrusivePtr(RefObj *p, bool addRef)
	: m_ptr(p)
{
	if (m_ptr != NULL && addRef)
		m_ptr->AddRef();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<RefObj>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::StringPayload>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::UserItem>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogEvent>::IntrusivePtr(
	const IntrusivePtr<psm_proxy::DialogEvent> &other)
	: m_ptr(other.m_ptr)
{
	if (m_ptr != NULL)
		m_ptr->AddRef();
}

template<>
inline __attribute__((noinline))
void IntrusivePtr<psm_proxy::DialogEvent>::Reset(psm_proxy::DialogEvent *p)
{
	if (p != NULL)
		p->AddRef();
	psm_proxy::DialogEvent *old = m_ptr;
	m_ptr = p;
	if (old != NULL)
		old->Release();
}

template<>
template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::StringPayload>::IntrusivePtr(
	const IntrusivePtr<RefObj> &other)
	: m_ptr(static_cast<psm_proxy::StringPayload *>(other.Get()))
{
	if (m_ptr != NULL)
		m_ptr->AddRef();
}

template<>
template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::MessageItem>::IntrusivePtr(
	const IntrusivePtr<RefObj> &other)
	: m_ptr(static_cast<psm_proxy::MessageItem *>(other.Get()))
{
	if (m_ptr != NULL)
		m_ptr->AddRef();
}

template<>
template<>
inline __attribute__((noinline))
IntrusivePtr<RefObj>::IntrusivePtr(
	const IntrusivePtr<psm_proxy::MessageItem> &other)
	: m_ptr(other.Get())
{
	if (m_ptr != NULL)
		m_ptr->AddRef();
}

template<>
template<>
inline __attribute__((noinline))
IntrusivePtr<RefObj>::IntrusivePtr(
	const IntrusivePtr<psm_proxy::DialogEvent> &other)
	: m_ptr(other.Get())
{
	if (m_ptr != NULL)
		m_ptr->AddRef();
}
#endif

#ifdef PSM_PAGE_SEND_NOINLINE
template<>
template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::UserItem>::IntrusivePtr(
	const IntrusivePtr<RefObj> &other)
	: m_ptr(static_cast<psm_proxy::UserItem *>(other.Get()))
{
	if (m_ptr != NULL)
		m_ptr->AddRef();
}
#endif

#ifdef PSM_TASK_NOINLINE
template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogEvent>::~IntrusivePtr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

template<>
inline __attribute__((noinline))
IntrusivePtr<psm_proxy::DialogEvent> &
IntrusivePtr<psm_proxy::DialogEvent>::operator=(
	const IntrusivePtr<psm_proxy::DialogEvent> &other)
{
	RefObj *next = other.m_ptr;
	if (next != NULL)
		next->AddRef();
	psm_proxy::DialogEvent *old = m_ptr;
	m_ptr = other.m_ptr;
	if (old != NULL)
		old->Release();
	return *this;
}
#endif

} /* namespace msg_api */

/* Undocumented / internal system function declarations */
extern "C" {
int SceNpManager_96DF1B76(SceNpCommunicationId **outCommId);
int SceNpManager_9554802B(const char *tag, const char *detail, const char *component);
int SceNpManager_A775A452(SceInt32 *outStatus);
int sceAppMgrIsDevelopmentMode(void);
int sceAppMgrGetStatusByName(const char *name, void *statusBuf);
int sceAppMgrLaunchAppByUri(int flags, const char *uri);
int sceAppMgrAppParamGetString(SceUID pid, SceInt32 param, char *string, SceSize length);
int sceNpManagerGetNpId(SceNpId *npId);
int sceNpManagerGetChatRestrictionFlag(SceInt32 *flag);
int sceNpBasicCheckIfPlayerIsBlocked(const SceNpId *npId, SceBool *isBlocked);
int sceSysmoduleIsLoaded(SceUInt16 id);
int sce_paf_vswprintf(wchar_t *dst, size_t max, const wchar_t *fmt, va_list ap);
}

#endif /* PSM_PROXY_COMMON_H */
