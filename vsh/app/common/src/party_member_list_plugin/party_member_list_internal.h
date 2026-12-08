/*
 * Internal declarations for ScePartyMemberListPlugin
 * (vs0:sys/external/party_member_list.suprx).
 */
#ifndef PARTY_MEMBER_LIST_INTERNAL_H
#define PARTY_MEMBER_LIST_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <scetypes.h>
#include <kernel/sysmem/memblock.h>
#include <np/np_common.h>
#include <std/string>
#include <std/stdio.h>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <std/memory>
#include <math/ngp/v4.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <common/encoded_string.h>
#include <common/main_thread_call_list.h>
#include <common/transition.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <file/httpfile.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <job/job.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <plugin.h>
#include <framework.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "party_member_list.h"

/* SceNpCommon / SceNpManager / SceProcessmgr user imports */
extern "C" {
int sceKernelIsCDialogAvailable(void);
int sceNpGetPlatformType(const SceNpId *npId);
int sceNpCmpNpId(const SceNpId *npId1, const SceNpId *npId2);
int sceNpManagerGetNpId(SceNpId *npId);
void ScePartyMemberListPlugin_DCA98292(void);
}

/* Error codes used by SceNpPartyInviteListClient and ScePartyMemberListPlugin */
#define PML_ERROR_UNKNOWN		(-2141874431)	/* 0x80559701 */
#define PML_ERROR_ALREADY_INITIALIZED	(-2141874430)	/* 0x80559702 */
#define PML_ERROR_NOT_INITIALIZED	(-2141874429)	/* 0x80559703 */
#define PML_ERROR_INVALID_ARGUMENT	(-2141874428)	/* 0x80559704 */
#define PML_ERROR_NO_PARTY		(-2141874427)	/* 0x80559705 */
#define PML_ERROR_OUT_OF_MEMORY		(-2141903611)	/* 0x80552505 */
#define PML_MEMBLOCK_TYPE_USER_CDIALOG_RW	0x0E20D060U

/* Internal event identifiers */
#define PML_EVENT_ABORT			0x1001
#define PML_EVENT_LIST_QUIT		0x2001
#define PML_EVENT_SINGLE_SELECT		0x2002
#define PML_EVENT_DIALOG_POSITIVE	0x2003
#define PML_EVENT_DIALOG_NEGATIVE	0x2004
#define PML_EVENT_ERROR_OCCURRED	0x2005
#define PML_EVENT_MULTI_SELECT		0x2006
#define PML_EVENT_UPDATE_LIST		0x3001

/* Resource ID hashes in party_memberlist_plugin.rco */
#define PML_RCO_PAGE_LIST		0xDA960059U
#define PML_RCO_DIALOG_ERROR		0x010D0ADAU
#define PML_RCO_MSG_ERROR_DIALOG	0xC51AA4A4U
#define PML_RCO_TEX_PANEL_MASK		0xA48A22AAU
#define PML_RCO_TEXT_EMPTY		0x3301491BU
#define PML_RCO_STR_NO_PARTY		0x6C37AFE5U
#define PML_RCO_STR_NO_MEMBERS		0x53269E99U
#define PML_RCO_BTN_CONFIRM		0x64C67D31U
#define PML_RCO_TMPL_CONFIRM_BTN	0xC39E74DBU
#define PML_RCO_LIST_VIEW		0x4BA923F4U
#define PML_RCO_TMPL_HEADER		0xD2EF4916U
#define PML_RCO_BTN_BACK		0x2A9E607DU
#define PML_RCO_TMPL_SINGLE_LIST	0x9A557882U
#define PML_RCO_TMPL_MULTI_LIST		0x697FFDD2U
#define PML_RCO_TMPL_ITEM_MULTI		0xAE2B3B6BU
#define PML_RCO_TMPL_ITEM_SINGLE	0x52DD29C9U
#define PML_RCO_LIST_ITEM_CHILD		0xE376552EU
#define PML_RCO_PLANE_AVATAR		0xD99F8801U
#define PML_RCO_BTN_ITEM		0x6A8BAD8BU
#define PML_RCO_PLANE_PANEL		0xEDE0DFF1U
#define PML_RCO_TEX_DEFAULT_AVATAR	0xAA3E58D1U
#define PML_RCO_PLANE_STATUS_ICON	0x4AF904C4U
#define PML_RCO_TEX_STATUS_2		0xD139A362U
#define PML_RCO_TEX_STATUS_3		0x27591EAEU
#define PML_RCO_TEX_STATUS_DEFAULT	0x35A47496U
#define PML_RCO_TEXT_ONLINE_ID		0xCF92445DU
#define PML_RCO_TEXT_TITLE_NAME		0xFC18A56EU
#define PML_RCO_PLANE_TITLE_ICON	0x9577CF34U
#define PML_RCO_TEX_TITLE_ICON		0x059BAD77U
#define PML_RCO_PLANE_PLATFORM_ICON	0x44AE4D6CU
#define PML_RCO_TEX_PLATFORM_PS3	0x03E7A0B3U
#define PML_RCO_TEX_PLATFORM_VITA	0x24DF384CU
#define PML_RCO_CHECK_BOX		0xB89885C5U
#define PML_RCO_STR_MAX_SELECT		0x59CAB969U

/* PAF callback event IDs */
#define PML_CB_SCENE_ENTER		0x10000001
#define PML_CB_SCENE_EXIT		0x10000003
#define PML_CB_BTN_DECIDE		0x10000008

/* Empty ID string pointer used when constructing hash-only IDParams */
static inline paf::IDParam PmlHashId(uint32_t hash)
{
	return paf::IDParam((const char *)NULL, hash);
}

/* Typed child widget lookup matching Sony's FindChild + IsInherit pattern */
template<class T>
static inline T *PmlFindChild(paf::ui::Widget *parent, uint32_t hash)
{
	if (parent->FindChild(PmlHashId(hash), 0) != NULL &&
	    parent->FindChild(PmlHashId(hash), 0)->IsInherit(T::TypeName()))
		return (T *)parent->FindChild(PmlHashId(hash), 0);
	return NULL;
}

/* ---- Plugin interface structs (matches invitation_dialog_plugin.cpp) ---- */

struct PmlSelectionEntry {
	SceInt32 reserved;
	SceNpId npId;
};

struct PmlSelectionData {
	PmlSelectionData() : type(0), maxNum(0), num(0), entries(NULL) {}

	SceInt32 type;
	SceUInt32 maxNum;
	SceUInt32 num;
	PmlSelectionEntry *entries;
};

typedef void (*PmlSelectedCallback)(SceInt32 result, SceInt32 status,
				    const void *selection, void *userArg);

struct PmlOpenParam {
	SceInt32 type;
	SceInt32 mode;
	SceInt32 selectMode;
	PmlSelectedCallback callback;
	void *userArg;
	paf::ui::Widget *parentWidget;
	PmlSelectionData *selection;
};

struct PmlPluginInterface {
	SceInt32 (*open)(PmlOpenParam *param);
};

/* ---- Result wrapper ---- */

class PmlResult {
public:
	PmlResult();
	~PmlResult();

	SceInt32 GetCode() const;
	void SetCode(SceInt32 code);

private:
	SceInt32 m_code;
};

/* ---- Cloneable / Event / Member data types ---- */

class PmlCloneable {
public:
	virtual ~PmlCloneable() {}
	virtual paf::common::SharedPtr<PmlCloneable> Clone() const
	{
		return paf::common::SharedPtr<PmlCloneable>(new PmlCloneable());
	}
	virtual bool IsValid() const { return false; }
};

class PmlEvent : public PmlCloneable {
public:
	PmlEvent(SceInt32 eventId, SceInt32 errorCode, SceInt32 extra);
	virtual ~PmlEvent();
	virtual paf::common::SharedPtr<PmlCloneable> Clone() const;
	virtual bool IsValid() const;

	SceInt32 GetEventId() const;
	SceInt32 GetErrorCode() const;
	void SetHasPayload(SceInt32 hasPayload);

	SceInt32 m_hasPayload;
	SceInt32 m_eventId;
	SceInt32 m_errorCode;
	SceInt32 m_extra;
};

class PmlMemberInfo : public PmlCloneable {
public:
	PmlMemberInfo();
	PmlMemberInfo(const SceNpId *npId, const char *titleName, uint8_t status);
	virtual ~PmlMemberInfo();
	virtual paf::common::SharedPtr<PmlCloneable> Clone() const;
	virtual bool IsValid() const;

	const SceNpId *GetNpId() const;
	const char *GetTitleName() const;
	uint8_t GetStatus() const;
	void SetSelected(uint8_t selected);
	uint8_t IsSelected() const;
	void SetPreselected(uint8_t preselected);
	uint8_t IsPreselected() const;

	SceNpId m_npId;
	char m_titleName[128];
	uint8_t m_status;
	uint8_t m_selected;
	uint8_t m_preselected;
};

class PmlMemberList : public paf::vector<PmlMemberInfo>, public PmlCloneable {
public:
	virtual paf::common::SharedPtr<PmlCloneable> Clone() const
	{
		return paf::common::SharedPtr<PmlCloneable>((PmlCloneable *)new PmlMemberList(*this));
	}
	virtual bool IsValid() const
	{
		PmlMemberList *self = const_cast<PmlMemberList *>(this);

		for (iterator it = self->begin(); it != self->end(); ++it) {
			if (!it->IsValid())
				return false;
		}
		return true;
	}

};

template<class T>
class PmlTypedEvent : public PmlEvent {
public:
	PmlTypedEvent(SceInt32 eventId, SceInt32 errorCode, SceInt32 extra)
		: PmlEvent(eventId, errorCode, extra), m_data()
	{
		SetHasPayload(1);
	}

	virtual ~PmlTypedEvent() {}

	virtual paf::common::SharedPtr<PmlCloneable> Clone() const
	{
		PmlTypedEvent<T> *copy = new PmlTypedEvent<T>(*this);
		if (copy != NULL)
			copy->SetHasPayload(1);
		return paf::common::SharedPtr<PmlCloneable>(copy);
	}

	virtual bool IsValid() const
	{
		bool valid = false;

		if (PmlEvent::IsValid() && m_data.IsValid())
			valid = true;
		return valid;
	}

	virtual void SetData(const T &data) { m_data = data; }
	virtual void GetData(T &out) const { out = m_data; }
	virtual T *GetDataPtr() { return &m_data; }

	T m_data;
};

/* ---- Observer / Observable ---- */

class PmlObserver {
public:
	virtual ~PmlObserver() = 0;
	virtual void OnNotify(PmlEvent *event) = 0;
};
inline PmlObserver::~PmlObserver() {}

class PmlObservableBase {
public:
	virtual ~PmlObservableBase() = 0;
	virtual void Attach(PmlObserver *observer) = 0;
	virtual void Detach(PmlObserver *observer) = 0;
	virtual void Notify(PmlEvent *event) = 0;
};
inline PmlObservableBase::~PmlObservableBase() {}

class PmlObservable : public PmlObservableBase {
public:
	explicit PmlObservable(const char *mutexName)
		: m_observers(), m_mutex(mutexName, 0), m_notifying(false)
	{
		if (m_observers.capacity() < 16)
			m_observers.reserve(16);
	}
	virtual ~PmlObservable() {}
	__attribute__((noinline)) virtual void Attach(PmlObserver *observer)
	{
		m_mutex.Lock();
		m_observers.push_back(observer);
		m_mutex.Unlock();
	}
	__attribute__((noinline)) virtual void Detach(PmlObserver *observer)
	{
		m_mutex.Lock();
		paf::vector<PmlObserver *>::iterator it = m_observers.begin();
		while (it != m_observers.end()) {
			if (*it == observer)
				it = m_observers.erase(it);
			else
				++it;
		}
		m_mutex.Unlock();
	}
	virtual void Notify(PmlEvent *event)
	{
		m_mutex.Lock();
		m_notifying = true;
		for (paf::vector<PmlObserver *>::iterator it = m_observers.begin();
		     it != m_observers.end(); ++it) {
			(*it)->OnNotify(event);
		}
		m_notifying = false;
		m_mutex.Unlock();
	}

protected:
	paf::vector<PmlObserver *> m_observers;
	paf::thread::Mutex m_mutex;
	bool m_notifying;
};

class PmlMainThreadNotifier {
public:
	PmlMainThreadNotifier();
	virtual ~PmlMainThreadNotifier();
	virtual void OnMainThreadEvent(PmlEvent *event);

	void WaitEmpty();
	PmlResult PostEvent(PmlEvent *event);

private:
	static void DispatchCallback(void *arg);
};

/* ---- Trace logging ---- */

struct PmlTraceRecord {
	SceInt32 formatType;
	paf::datetime::DateTime dateTime;
	SceInt32 threadId;
	const char *tag;
	SceInt32 level;
	const char *funcName;
	const char *fileName;
	SceInt32 line;
	const char *message;
};

class PmlTraceLock {
public:
	virtual ~PmlTraceLock() {}
	virtual void Lock() = 0;
	virtual void Unlock() = 0;
};

class PmlTraceMutex : public PmlTraceLock {
public:
	PmlTraceMutex() : m_mutex("ScePmlTrace", 0) {}
	virtual ~PmlTraceMutex() {}
	virtual void Lock() { m_mutex.Lock(); }
	virtual void Unlock() { m_mutex.Unlock(); }

private:
	paf::thread::Mutex m_mutex;
};

class PmlTraceFilter {
public:
	virtual ~PmlTraceFilter() {}
	virtual bool Match(SceInt32 type, const char *tag, SceInt32 level, const char *msg) = 0;
};

class PmlTraceLevelFilter : public PmlTraceFilter {
public:
	PmlTraceLevelFilter(SceInt32 type, const paf::string &levelStr);
	virtual ~PmlTraceLevelFilter();
	virtual bool Match(SceInt32 type, const char *tag, SceInt32 level, const char *msg);

private:
	SceInt32 m_type;
	SceInt32 m_maxLevel;
};

class PmlTraceTagFilter : public PmlTraceFilter {
public:
	PmlTraceTagFilter(SceInt32 type, const paf::vector<paf::string> &tags);
	virtual ~PmlTraceTagFilter();
	virtual bool Match(SceInt32 type, const char *tag, SceInt32 level, const char *msg);

private:
	SceInt32 m_type;
	paf::vector<paf::string> m_tags;
};

class PmlTraceStringFilter : public PmlTraceFilter {
public:
	PmlTraceStringFilter(SceInt32 type, const paf::string &pattern);
	virtual ~PmlTraceStringFilter();
	virtual bool Match(SceInt32 type, const char *tag, SceInt32 level, const char *msg);

private:
	SceInt32 m_type;
	paf::string m_pattern;
};

class PmlTraceAppender {
public:
	virtual ~PmlTraceAppender() = 0;
	virtual void Write(const PmlTraceRecord &record) = 0;
};
inline PmlTraceAppender::~PmlTraceAppender() {}

class PmlTraceConsoleAppender : public PmlTraceAppender {
public:
	PmlTraceConsoleAppender(const paf::string &name,
				const paf::vector<paf::string> &tags,
				const paf::string &level1,
				const paf::string &level2,
				const paf::string &pattern);
	virtual ~PmlTraceConsoleAppender();
	virtual void Write(const PmlTraceRecord &record);

protected:
	paf::vector<PmlTraceFilter *> m_filters;
};

class PmlTraceFileAppender : public PmlTraceAppender {
public:
	PmlTraceFileAppender(const paf::string &name,
			     const paf::vector<paf::string> &tags,
			     const paf::string &level1,
			     const paf::string &level2,
			     const paf::string &pattern,
			     const paf::string &filePath,
			     const paf::string &openMode);
	virtual ~PmlTraceFileAppender();
	virtual void Write(const PmlTraceRecord &record);

private:
	paf::vector<PmlTraceFilter *> m_filters;
	paf::string m_filePath;
};

class PmlTraceReloadState {
public:
	PmlTraceReloadState(SceInt32 flags, const paf::vector<SceInt32> &levels);
	~PmlTraceReloadState();

	SceInt32 m_flags;
	paf::vector<SceInt32> m_levels;
};

class PmlTrace {
public:
	PmlTrace();
	~PmlTrace();

	static void Init();
	static void Term();
	static void BeginReload(SceInt32 flags, const paf::vector<SceInt32> &levels);
	static void EndReload();
};

paf::string PmlTraceFormat(const char *fmt, ...);
extern paf::vector<PmlTraceAppender *> g_pmlTraceAppenders;

static inline paf::string PmlExtractBaseName(const char *path)
{
	paf::string full(path);
	size_t pos = full.rfind("\\", paf::string::npos, sce_paf_strlen("\\"));
	if (pos == paf::string::npos)
		pos = full.rfind("/", paf::string::npos, sce_paf_strlen("/"));
	return full.substr(pos + 1, full.size());
}

static inline paf::string PmlExtractFuncName(const char *func)
{
	paf::string full(func);
	size_t pos = full.rfind(":", paf::string::npos, sce_paf_strlen(":"));
	return full.substr(pos + 1, full.size());
}

/* ---- Party Invite List IPC Client ---- */

struct PmlInviteListMember {
	SceNpId npId;
	char titleName[128];
	uint8_t status;
	uint8_t padding[3];
};

struct PmlInviteListResponse {
	uint8_t count;
	uint8_t padding[3];
	PmlInviteListMember members[7];
};

typedef int (*PmlInviteListCallback)(void *userArg);

int sceNpPartyInviteListCheckCallback(void);
int sceNpPartyInviteListInit(SceKernelMemBlockType memBlockType,
			     PmlInviteListCallback callback, void *userArg);
int sceNpPartyInviteListGetMembers(PmlInviteListResponse *outResponse);
int sceNpPartyInviteListTerm(void);

/* ---- PartyLib Wrapper ---- */

class PmlPartyLibWrapperInterface : public PmlObservable {
public:
	PmlPartyLibWrapperInterface();
	virtual ~PmlPartyLibWrapperInterface();
	virtual PmlResult Initialize();
	virtual PmlResult Finalize();
	virtual PmlResult GetPartyMembers(PmlMemberList *outList);

	static PmlPartyLibWrapperInterface *GetInstance();
	static int OnPartyEvent(void *userArg);
	static void OnMainThreadPoll(void *userArg);
};

/* ---- Avatar Image Loader Job & Queue ---- */

class PmlAvatarJob : public paf::common::SlotJobItem {
public:
	typedef void (*FinishCallback)(SceInt32 result,
				       paf::common::SharedPtr<PmlAvatarJob> job,
				       void *userArg);

	explicit PmlAvatarJob(const char *onlineId);
	virtual ~PmlAvatarJob();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	void ClearSelfRef();
	void SetFinishCallback(FinishCallback cb, void *userArg);
	void NotifyFinish(SceInt32 result);
	void SetSelfRef(paf::common::SharedPtr<PmlAvatarJob> &self);

	paf::intrusive_ptr<paf::graph::Surface> LoadSurfaceFromUrl(
		const char *url, paf::graph::SurfacePool *pool);
	paf::intrusive_ptr<paf::graph::Surface> LoadAvatarAndPanel(
		const char *onlineId, paf::graph::SurfacePool *pool);

	paf::string m_onlineId;
	paf::intrusive_ptr<paf::graph::Surface> m_avatarSurface;
	paf::common::SharedPtr<paf::File> m_httpFile;
	uint32_t m_panelBgColor;
	paf::intrusive_ptr<paf::graph::Surface> m_panelSurface;
	FinishCallback m_finishCb;
	void *m_finishArg;
	paf::common::SharedPtr<PmlAvatarJob> m_selfRef;
	SceInt32 m_communityReqId;
};

class PmlAvatarQueue {
public:
	static int Create();
	static int Destroy();
	static void CancelAll();
	static paf::job::JobQueue *GetQueue() { return s_instance->m_queue; }

	paf::job::JobQueue *m_queue;
	static PmlAvatarQueue *s_instance;
};

/* ---- Plugin / Page Helpers ---- */

class PmlGuiParam {
public:
	virtual ~PmlGuiParam() {}
};

class PmlListGuiParam : public PmlGuiParam {
public:
	PmlListGuiParam() : m_isUpdate(0)
	{
		m_openParam.type = 0;
		m_openParam.mode = 0;
		m_openParam.selectMode = 0;
		m_openParam.callback = NULL;
		m_openParam.userArg = NULL;
		m_openParam.parentWidget = NULL;
		m_openParam.selection = NULL;
	}
	virtual ~PmlListGuiParam() {}

	SceInt32 m_isUpdate;
	PmlOpenParam m_openParam;
};

class PmlMessageDialogParam : public PmlGuiParam {
public:
	PmlMessageDialogParam() : m_messageId(0), m_errorCode(0), m_message() {}
	virtual ~PmlMessageDialogParam() {}

	SceInt32 m_messageId;
	SceInt32 m_errorCode;
	paf::string m_message;
};

class PmlGuiComponent : public PmlObservableBase {
public:
	explicit PmlGuiComponent(const char *mutexName) __attribute__((noinline));
	virtual ~PmlGuiComponent() {}
	virtual void Attach(PmlObserver *observer)
	{
		m_mutex.Lock();
		m_observers.push_back(observer);
		m_mutex.Unlock();
	}
	virtual void Detach(PmlObserver *observer)
	{
		m_mutex.Lock();
		paf::vector<PmlObserver *>::iterator it = m_observers.begin();
		while (it != m_observers.end()) {
			if (*it == observer)
				it = m_observers.erase(it);
			else
				++it;
		}
		m_mutex.Unlock();
	}
	virtual void Notify(PmlEvent *event)
	{
		m_mutex.Lock();
		m_notifying = true;
		for (paf::vector<PmlObserver *>::iterator it = m_observers.begin();
		     it != m_observers.end(); ++it) {
			(*it)->OnNotify(event);
		}
		m_notifying = false;
		m_mutex.Unlock();
	}
	virtual PmlResult Open(PmlGuiParam *param) = 0;
	virtual PmlResult Close() = 0;
	virtual PmlResult Update(PmlGuiParam *param) = 0;

protected:
	paf::vector<PmlObserver *> m_observers;
	paf::thread::Mutex m_mutex;
	bool m_notifying;
};

class PmlPluginPageBase;

typedef void (PmlPluginPageBase::*PmlMemberEventHandler)(
	int32_t type, paf::ui::Handler *handler, paf::ui::Event *event, void *userArg);

struct PmlEventEntry {
	uint32_t idHash;
	int32_t eventId;
	PmlMemberEventHandler handler;
	void *userArg;
};

class PmlPluginPageBase {
public:
	virtual void OnAvatarLoaded(const paf::string &onlineId,
				    paf::common::SharedPtr<PmlAvatarJob> job);
	virtual ~PmlPluginPageBase() = 0;
	virtual paf::IDParam GetPageId() = 0;
	virtual void OnInitEvent(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userArg);
	virtual void OnPageInit(int32_t type, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userArg);
	virtual void OnEnterEvent(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userArg);
	virtual void OnExitEvent(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userArg);
	virtual void OnWidgetEvent(int32_t type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userArg);
	virtual void RegisterChildEvent(paf::ui::Widget *root, paf::IDParam id,
					int32_t eventId, void *userArg);
	virtual void UnregisterChildEvent(paf::ui::Widget *root, paf::IDParam id,
					  int32_t eventId);

	void RequestAvatar(const paf::string &onlineId);
	void CancelAvatar(const paf::string &onlineId);
	void ApplyAvatarSurface(paf::intrusive_ptr<paf::graph::Surface> avatar,
				uint64_t panelColor,
				paf::intrusive_ptr<paf::graph::Surface> panel,
				paf::ui::Plane *avatarPlane,
				paf::ui::Button *itemButton,
				paf::ui::Plane *panelPlane);
	void ReplaceNewlines(paf::wstring &text);

	static paf::Plugin *FindPlugin();
	static PmlResult OpenPlugin();
	static PmlResult ClosePlugin();
	static PmlResult OpenPage(PmlPluginPageBase *page);
	static PmlResult ClosePage(PmlPluginPageBase *page);

	static void AvatarFinishCallback(SceInt32 result,
					 paf::common::SharedPtr<PmlAvatarJob> job,
					 void *userArg);
	static void PageInitCallback(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userArg);
	static void PageEnterCallback(int32_t type, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userArg);
	static void ChildEventCallback(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userArg);
	static void PageExitCallback(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userArg);

protected:
	SceInt32 m_pageState;
	void *m_pageScene;
};
inline PmlPluginPageBase::~PmlPluginPageBase() {}

class PmlEventPageBase : public PmlPluginPageBase {
public:
	virtual ~PmlEventPageBase();
	virtual void OnInitEvent(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userArg);
	virtual void OnWidgetEvent(int32_t type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userArg);
	virtual void AddEventEntry(paf::ui::Widget *root, const paf::IDParam &id,
				   int32_t eventId, PmlMemberEventHandler handler,
				   void *userArg);
	virtual void RemoveEventById(paf::ui::Widget *root, const paf::IDParam &id);
	virtual void RemoveEventEntry(paf::ui::Widget *root, const paf::IDParam &id,
				      int32_t eventId);
	virtual const PmlEventEntry *GetEventTable() = 0;
	virtual void *GetEventTarget() = 0;

protected:
	paf::vector<PmlEventEntry> m_events;
};
inline PmlEventPageBase::~PmlEventPageBase() {}

/* ---- View Controller & GUI Components ---- */

class PmlViewControllerInterface {
public:
	virtual ~PmlViewControllerInterface() = 0;
	virtual void OnReserved1() = 0;
	virtual void OnReserved2() = 0;
	virtual void NotifyResult() = 0;
	virtual SceInt32 GetResultStatus() = 0;
	virtual void SetResultStatus(SceInt32 status) = 0;
	virtual const SceNpId *GetSelectedNpId() = 0;
	virtual void SetSelectedNpId(const SceNpId *npId) = 0;
	virtual void ShowList() = 0;
	virtual void HideList() = 0;
	virtual void UpdateList(SceInt32 flag) = 0;
	virtual void ShowError(SceInt32 msgId, SceInt32 errorCode, const paf::string &msg) = 0;
	virtual void HideError() = 0;
	virtual SceInt32 GetErrorCode() = 0;
	virtual void SetErrorCode(SceInt32 errorCode) = 0;
	virtual SceInt32 GetErrorMessageId() = 0;
	virtual void SetErrorMessageId(SceInt32 msgId) = 0;
	virtual const paf::string &GetErrorMessage() = 0;
	virtual void SetErrorMessage(const paf::string &msg) = 0;
	virtual void SetOpenParam(PmlOpenParam param) = 0;
	virtual PmlOpenParam GetOpenParam() = 0;
	virtual PmlOpenParam *GetOpenParamPtr() = 0;
};
inline PmlViewControllerInterface::~PmlViewControllerInterface() {}

class PmlViewController : public PmlViewControllerInterface, public PmlObservable {
public:
	PmlViewController(PmlObserver *observer, PmlPartyLibWrapperInterface *partyLib);
	virtual ~PmlViewController();
	virtual void OnReserved1();
	virtual void OnReserved2();
	virtual void NotifyResult();
	virtual SceInt32 GetResultStatus();
	virtual void SetResultStatus(SceInt32 status);
	virtual const SceNpId *GetSelectedNpId();
	virtual void SetSelectedNpId(const SceNpId *npId);
	virtual void ShowList();
	virtual void HideList();
	virtual void UpdateList(SceInt32 flag);
	virtual void ShowError(SceInt32 msgId, SceInt32 errorCode, const paf::string &msg);
	virtual void HideError();
	virtual SceInt32 GetErrorCode();
	virtual void SetErrorCode(SceInt32 errorCode);
	virtual SceInt32 GetErrorMessageId();
	virtual void SetErrorMessageId(SceInt32 msgId);
	virtual const paf::string &GetErrorMessage();
	virtual void SetErrorMessage(const paf::string &msg);
	virtual void SetOpenParam(PmlOpenParam param);
	virtual PmlOpenParam GetOpenParam();
	virtual PmlOpenParam *GetOpenParamPtr();

private:
	PmlObserver *m_observer;
	paf::map<paf::IDParam, PmlGuiComponent *> m_views;
	PmlPartyLibWrapperInterface *m_partyLib;
	SceInt32 m_errorMessageId;
	SceInt32 m_errorCode;
	paf::string m_errorMessage;
	SceNpId m_selectedNpId;
	SceInt32 m_resultStatus;
	PmlOpenParam m_openParam;
};

class PmlListGui : public PmlGuiComponent, public PmlEventPageBase {
public:
	explicit PmlListGui(PmlPartyLibWrapperInterface *partyLib);
	virtual ~PmlListGui();

	/* PmlGuiComponent */
	virtual PmlResult Open(PmlGuiParam *param);
	virtual PmlResult Close();
	virtual PmlResult Update(PmlGuiParam *param);

	/* PmlPluginPageBase */
	virtual paf::IDParam GetPageId();
	virtual const PmlEventEntry *GetEventTable();
	virtual void *GetEventTarget();
	virtual void OnPageInit(int32_t type, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userArg);
	virtual void OnEnterEvent(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userArg);
	virtual void OnExitEvent(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userArg);
	virtual void OnAvatarLoaded(const paf::string &onlineId,
				    paf::common::SharedPtr<PmlAvatarJob> job);

	void RefreshList();
	void OnBackButton(int32_t type, paf::ui::Handler *handler,
			  paf::ui::Event *event, void *userArg);
	void OnSendButton(int32_t type, paf::ui::Handler *handler,
			  paf::ui::Event *event, void *userArg);

	static void SetupListItem(paf::ui::listview::ItemFactory::CreateParam &param,
				  paf::ui::ListItem *item, void *userArg);
	static void OnItemDecide(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userArg);
	static void OnTitleTextReady(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userArg);
	static void RebuildListViewCallback(void *arg);

private:
	PmlListGuiParam m_param;
	PmlSelectionData m_selectionCopy;
	SceInt32 m_selectedCount;
	PmlMemberList m_members;
	PmlPartyLibWrapperInterface *m_partyLib;
};

class PmlDialogEventHandler : public CommonGuiDialogHandler {
public:
	virtual ~PmlDialogEventHandler() {}
};

class PmlMessageDialogOpenHandler : public CommonGuiMessageDialogOpenHandler {
public:
	virtual ~PmlMessageDialogOpenHandler() {}
};

class PmlMessageDialogCallbackObject : public PmlDialogEventHandler,
				       public PmlMessageDialogOpenHandler,
				       public PmlObservable {
public:
	explicit PmlMessageDialogCallbackObject(PmlObserver *observer);
	virtual ~PmlMessageDialogCallbackObject();
	virtual void operator()(SceInt32 value, SceInt32 button);
	virtual void operator()(CommonGuiMessageDialogParam *param);

private:
	PmlObserver *m_observer;
};

class PmlMessageDialog : public PmlGuiComponent, public PmlObserver {
public:
	PmlMessageDialog();
	virtual ~PmlMessageDialog();
	virtual PmlResult Open(PmlGuiParam *param);
	virtual PmlResult Close();
	virtual PmlResult Update(PmlGuiParam *param);
	virtual void OnNotify(PmlEvent *event);

private:
	PmlResult OpenDialog();
	PmlResult CloseDialog();

	PmlMessageDialogParam m_param;
	paf::Plugin *m_plugin;
	SceInt32 m_dialogId;
	paf::wstring m_text;
};

/* ---- SMC State Machine ---- */

class PmlFsmState {
public:
	PmlFsmState(const char *name, SceInt32 id) : m_name(name), m_id(id) {}
	virtual ~PmlFsmState() { m_name = NULL; }

protected:
	const char *m_name;
	SceInt32 m_id;
};

class PmlFsmContext {
public:
	explicit PmlFsmContext(PmlFsmState &state)
		: m_state(&state), m_previousState(NULL), m_transition(NULL), m_debugFlag(false)
	{
	}
	virtual ~PmlFsmContext() { m_transition = NULL; }
	virtual void EnterStartState() = 0;

	PmlFsmState &GetState() const { return *m_state; }
	void ClearState()
	{
		m_previousState = m_state;
		m_state = NULL;
	}
	void SetState(PmlFsmState &state) { m_state = &state; }
	void PushState(PmlFsmState &state)
	{
		m_stateStack.push_front(m_state);
		m_state = &state;
	}
	void PopState()
	{
		m_state = m_stateStack.front();
		m_stateStack.pop_front();
	}
	void SetTransition(const char *transition) { m_transition = transition; }
	void SetDebugFlag(bool flag) { m_debugFlag = flag; }

protected:
	paf::list<PmlFsmState *> m_stateStack;
	PmlFsmState *m_state;
	PmlFsmState *m_previousState;
	const char *m_transition;
	bool m_debugFlag;
};

class PmlGuiStateMachineContext;

class PmlGuiState : public PmlFsmState {
public:
	PmlGuiState(const char *name, SceInt32 id) : PmlFsmState(name, id) {}
	virtual ~PmlGuiState() {}

	virtual void Entry(PmlGuiStateMachineContext &context) {}
	virtual void Exit(PmlGuiStateMachineContext &context) {}
	virtual void Abort(PmlGuiStateMachineContext &context);
	virtual void Entered(PmlGuiStateMachineContext &context);
	virtual void ErrorExit(PmlGuiStateMachineContext &context);
	virtual void ErrorOccured(PmlGuiStateMachineContext &context,
				  SceInt32 msgId, SceInt32 errorCode,
				  paf::string msg);
	virtual void ListQuite(PmlGuiStateMachineContext &context);
	virtual void ListSelect(PmlGuiStateMachineContext &context, const SceNpId *npId);
	virtual void Unload(PmlGuiStateMachineContext &context);
	virtual void UpdateList(PmlGuiStateMachineContext &context);
	virtual void WakeUpList(PmlGuiStateMachineContext &context);
	virtual void Default(PmlGuiStateMachineContext &context);
};

class PmlGuiStateDefault : public PmlGuiState {
public:
	PmlGuiStateDefault(const char *name, SceInt32 id) : PmlGuiState(name, id) {}
	virtual ~PmlGuiStateDefault() {}

	virtual void Abort(PmlGuiStateMachineContext &context);
	virtual void ErrorExit(PmlGuiStateMachineContext &context);
	virtual void ErrorOccured(PmlGuiStateMachineContext &context,
				  SceInt32 msgId, SceInt32 errorCode,
				  paf::string msg);
	virtual void Unload(PmlGuiStateMachineContext &context);
};

class PmlGuiStateIdle : public PmlGuiStateDefault {
public:
	PmlGuiStateIdle(const char *name, SceInt32 id) : PmlGuiStateDefault(name, id) {}
	virtual ~PmlGuiStateIdle() {}

	virtual void WakeUpList(PmlGuiStateMachineContext &context);
};

class PmlGuiStatePartyMemberError : public PmlGuiStateDefault {
public:
	PmlGuiStatePartyMemberError(const char *name, SceInt32 id)
		: PmlGuiStateDefault(name, id) {}
	virtual ~PmlGuiStatePartyMemberError() {}

	virtual void Entry(PmlGuiStateMachineContext &context);
	virtual void Exit(PmlGuiStateMachineContext &context);
	virtual void Entered(PmlGuiStateMachineContext &context);
};

class PmlGuiStatePartyMemberList : public PmlGuiStateDefault {
public:
	PmlGuiStatePartyMemberList(const char *name, SceInt32 id)
		: PmlGuiStateDefault(name, id) {}
	virtual ~PmlGuiStatePartyMemberList() {}

	virtual void Entry(PmlGuiStateMachineContext &context);
	virtual void Exit(PmlGuiStateMachineContext &context);
	virtual void ListQuite(PmlGuiStateMachineContext &context);
	virtual void ListSelect(PmlGuiStateMachineContext &context, const SceNpId *npId);
	virtual void UpdateList(PmlGuiStateMachineContext &context);
};

class PmlGuiStateUnload : public PmlGuiStateDefault {
public:
	PmlGuiStateUnload(const char *name, SceInt32 id) : PmlGuiStateDefault(name, id) {}
	virtual ~PmlGuiStateUnload() {}

	virtual void Entry(PmlGuiStateMachineContext &context);
};

class PmlGuiStateMachineSm {
public:
	static PmlGuiStateIdle Idle;
	static PmlGuiStatePartyMemberError PartyMemberError;
	static PmlGuiStatePartyMemberList PartyMemberList;
	static PmlGuiStateUnload Unload;
};

class PmlGuiStateMachineContext : public PmlFsmContext {
public:
	explicit PmlGuiStateMachineContext(PmlViewControllerInterface &owner)
		: PmlFsmContext(PmlGuiStateMachineSm::Idle), m_owner(&owner)
	{
	}
	virtual ~PmlGuiStateMachineContext() {}

	virtual void EnterStartState() { GetState().Entry(*this); }

	PmlGuiState &GetState() const { return *(PmlGuiState *)m_state; }
	PmlViewControllerInterface &GetOwner() const { return *m_owner; }

	void Abort()
	{
		SetTransition("Abort");
		GetState().Abort(*this);
		SetTransition(NULL);
	}
	void Entered()
	{
		SetTransition("Entered");
		GetState().Entered(*this);
		SetTransition(NULL);
	}
	void ErrorExit()
	{
		SetTransition("ErrorExit");
		GetState().ErrorExit(*this);
		SetTransition(NULL);
	}
	void ErrorOccured(SceInt32 msgId, SceInt32 errorCode, const paf::string &msg)
	{
		SetTransition("ErrorOccured");
		GetState().ErrorOccured(*this, msgId, errorCode, msg);
		SetTransition(NULL);
	}
	void ListQuite()
	{
		SetTransition("ListQuite");
		GetState().ListQuite(*this);
		SetTransition(NULL);
	}
	void ListSelect(const SceNpId *npId)
	{
		SetTransition("ListSelect");
		GetState().ListSelect(*this, npId);
		SetTransition(NULL);
	}
	void Unload()
	{
		SetTransition("Unload");
		GetState().Unload(*this);
		SetTransition(NULL);
	}
	void UpdateList()
	{
		SetTransition("UpdateList");
		GetState().UpdateList(*this);
		SetTransition(NULL);
	}
	void WakeUpList()
	{
		SetTransition("WakeUpList");
		GetState().WakeUpList(*this);
		SetTransition(NULL);
	}

private:
	PmlViewControllerInterface *m_owner;
};

/* ---- Top-level GUI Controller ---- */

class PmlGuiController : public PmlObserver, public PmlMainThreadNotifier {
public:
	PmlGuiController();
	virtual ~PmlGuiController();
	virtual void OnNotify(PmlEvent *event);
	virtual void OnMainThreadEvent(PmlEvent *event);

	PmlResult Initialize();
	PmlResult Finalize();
	PmlResult Open(PmlOpenParam *param);
	PmlResult Close();

	void HandleError(PmlEvent *event);
	void HandleMultiSelect(PmlEvent *event);
	void HandleSingleSelect(PmlEvent *event);

private:
	PmlViewController *m_view;
	PmlGuiStateMachineContext *m_fsm;
	PmlOpenParam m_param;
	PmlSelectionData *m_resultSelection;
	PmlSelectionData *m_inputSelection;
};

extern PmlGuiController g_pmlController;
extern PmlTrace *g_pmlTrace;

/* ---- Message Formatting & Locale Table ---- */

paf::wstring PmlFormatMessage(const wchar_t *fmt,
			      const wchar_t *first = L"", const wchar_t *second = L"",
			      const wchar_t *third = L"", const wchar_t *fourth = L"",
			      const wchar_t *fifth = L"", const wchar_t *sixth = L"",
			      const wchar_t *seventh = L"", const wchar_t *eighth = L"",
			      const wchar_t *ninth = L"", const wchar_t *tenth = L"",
			      const wchar_t *eleventh = L"");

/* ---- C++ Runtime Init/Fini ---- */

extern "C" {
void pmlCallInitArray(void);
void pmlCallFiniArray(void);
}

#endif
