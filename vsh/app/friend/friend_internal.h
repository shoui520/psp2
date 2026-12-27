/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): shared internal declarations.
 */
#ifndef VSH_APP_FRIEND_FRIEND_INTERNAL_H
#define VSH_APP_FRIEND_FRIEND_INTERNAL_H

#include <stdint.h>
#include <scetypes.h>
#include <np/np_common.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <std/list>
#include <std/vector>
#include <job/job.h>
#include <thread/thread.h>
#include <math/math.h>
#include <versatileparam/idparam.h>
#include <allocator/heap_allocator.h>
#include <graphics/surface/surface_pool.h>
#include "friend_select_internal.h"

namespace paf {
namespace ui {
class Box;
class BusyIndicator;
class ButtonBase;
class ListView;
namespace listview {
class ItemFactory;
}
}
}

enum FriendLaunchMode {
	kFriendLaunchModeDefault   = 0,
	kFriendLaunchModeFriendReq = 1,
	kFriendLaunchModeProfile   = 2
};

enum FriendMenuItem {
	kFriendMenuSearch    = 0,
	kFriendMenuFriends   = 1,
	kFriendMenuFriendReq = 2,
	kFriendMenuBlock     = 3,
	kFriendMenuOption    = 4
};

enum FriendErrorCode {
	kFriendErrOutOfMemory = (int32_t)0x80AF0022,
	kFriendErrNotReady    = (int32_t)0x80AF0025,
	kFriendErrNotFound    = (int32_t)0x80AF0021,
	kFriendErrNoBody      = (int32_t)0x80AF5054
};

enum FriendFlowEvent {
	kFriendEventNone        = 0,
	kFriendEventComplete    = 1,
	kFriendEventError       = 2,
	kFriendEventSubFlow     = 3,
	kFriendEventSearch      = 4,
	kFriendEventSignIn      = 4,
	kFriendEventFriends     = 5,
	kFriendEventFriendReq   = 6,
	kFriendEventBlock       = 7,
	kFriendEventUserName    = 8
};

struct FriendPluginInterface {
	void (*setMode)(int32_t mode, const char *jid);
	void (*stop)(void);
};

struct FriendAppHeader {
	void *vptr;
	paf::Plugin *m_plugin;
};

extern FriendAppHeader *g_friendApp;
extern int32_t g_friendCloseReason;

inline paf::Plugin *FriendGetPlugin(void)
{
	return (g_friendApp != NULL) ? g_friendApp->m_plugin : NULL;
}

/* Base callback/event listener used by the menu and pages */
class FriendMenuListener {
public:
	FriendMenuListener();
	virtual ~FriendMenuListener();

	void SetOptionVisible(bool visible);

	Callback1<int32_t> *m_callback;
};

struct FriendMenuState {
	bool showMenu;
	bool showOption;
	Callback1<int32_t> *callback;
};

/* friend_plugin.cpp */
void FriendPluginSetParam(paf::Plugin::InitParam2 *param);
void FriendPluginInit(paf::Plugin *plugin);
void FriendPluginStart(paf::Plugin *plugin);
void FriendPluginStop(paf::Plugin *plugin);
void FriendPluginExit(paf::Plugin *plugin);
int32_t FriendGetLaunchMode(void);
const SceNpId *FriendGetLaunchNpId(void);

/* friend_app_ctrl / friend_menu.cpp */
void FriendMenuCreate(void);
void FriendMenuDestroy(void);
paf::ui::Widget *FriendMenuGetButton(int32_t item);
void FriendMenuSelect(int32_t item);
void FriendMenuApplyState(FriendMenuListener *listener, const FriendMenuState *state);
void FriendMenuSetGlow(FriendMenuListener *listener, int32_t item, bool on);
void FriendAppCtrlInit(void);
void FriendAppCtrlTerm(void);
bool FriendHasFrontTouch(void);
const wchar_t *FriendGetString(const paf::IDParam &id);
paf::intrusive_ptr<paf::graph::Surface> FriendGetTexture(const paf::IDParam &id);
paf::ui::Scene *FriendPageOpen(const paf::IDParam &id, int32_t layerFromTop);
void FriendPageClose(const paf::IDParam &id);
void FriendPageCloseAll(void);
int32_t FriendTemplateOpen(paf::ui::Widget *parent, const paf::IDParam &id,
			   const paf::Plugin::TemplateOpenParam &param);

/* friend_bg_page.cpp */
void FriendBgPageCreate(void);
void FriendBgPageDestroy(void);

/* friend_webapi.cpp */
void FriendDataEnvInit(void);
void FriendDataEnvTerm(void);
void *FriendDataAlloc(SceSize size);
paf::job::JobQueue *FriendDataGetJobQueue(void);
void FriendWebApiInit(void);
void FriendWebApiTerm(void);
void FriendSafeMemInit(void);
void FriendSafeMemTerm(void);
int32_t FriendSafeMemGetFlag(void);
void FriendSafeMemSetFlag(int32_t val);
extern int32_t g_friendWebApiCtx;
extern void *g_friendWebApiReadBuf;
extern paf::job::JobItem *g_friendActiveSearchJob;
inline int32_t FriendWebApiGetContext(void)
{
	return g_friendWebApiCtx;
}
inline void *FriendWebApiGetReadBuffer(void)
{
	return g_friendWebApiReadBuf;
}
inline void FriendSearchClearActiveJob(void)
{
	g_friendActiveSearchJob = NULL;
}

class FriendWebApiRequestHook {
public:
	virtual ~FriendWebApiRequestHook() {}
	virtual int32_t Apply(SceInt64 *reqId) = 0;
};

class FriendWebApiResponseHandler {
public:
	virtual ~FriendWebApiResponseHandler() {}
	virtual int32_t InitParser(void *parserCtx) = 0;
};

class FriendWebApiJob : public FriendLibQueuedTask {
public:
	explicit FriendWebApiJob(Callback1<int32_t> *callback);
	virtual ~FriendWebApiJob();

	virtual int32_t Run() = 0;
	virtual void Cancel();

	int32_t ExecuteRequest(const char *apiGroup, const char *path,
			       FriendWebApiResponseHandler *handler,
			       FriendWebApiRequestHook *hook);

	SceInt64 m_requestId;
};

class FriendRegBaseTask : public FriendLibQueuedTask {
public:
	explicit FriendRegBaseTask(Callback1<int32_t> *callback)
		: FriendLibQueuedTask(NULL, callback, "SceFriendReg") {}
	virtual ~FriendRegBaseTask() {}
};

/* friend_task_base.cpp */
class FriendTaskBase {
public:
	FriendTaskBase();
	virtual ~FriendTaskBase();

	virtual void Start(Callback1<int32_t> *callback);
	virtual void Cancel();
	virtual void OnIdle();
	virtual void OnSignedOut();
	virtual void OnCancelDone();
	virtual void Finish(int32_t result);

	static void OnServiceStatePoll(void *userdata);

	Callback1<int32_t> *m_callback;
	int32_t m_result;
	bool m_active;
	bool m_watchSignOut;
};

template <typename Obj, typename A1, typename Arg = void *>
class FriendTaskCallback1 : public Callback1<A1> {
public:
	typedef void (Obj::*Method)(A1, Arg);

	FriendTaskCallback1(Obj *obj, Method method, Arg arg = (Arg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~FriendTaskCallback1() {}

	virtual void Invoke(A1 first)
	{
		if (m_obj->m_result == 0x7FFFFFFF) {
			if (m_obj != NULL && m_method != NULL)
				(m_obj->*m_method)(first, m_arg);
		} else if (!m_obj->m_active) {
			m_obj->Cancel();
		}
	}

	Obj *m_obj;
	Method m_method;
	Arg m_arg;
};

class FriendPageBase : public FriendTaskBase {
public:
	explicit FriendPageBase(const paf::IDParam &pageId);
	virtual ~FriendPageBase();

	virtual void Start(Callback1<int32_t> *callback);
	virtual void Cancel();
	virtual void OnIdle();
	virtual void Finish(int32_t result);
	virtual void OpenPage();
	virtual void ClosePage(int32_t result);
	virtual void OnSetup() = 0;
	virtual void OnOpenDone();
	virtual void ClosePageImmediate();
	virtual void OnClosing();
	virtual void OnMenuPressed(int32_t item);

	void PlayOpenAnim();
	void PlayCloseAnim();
	void OnImagesCanceled(void *);
	void OnCloseTimer(int32_t eventId, paf::ui::Handler *handler,
			  paf::ui::Event *event, void *userdata);

	paf::IDParam m_pageId;
	paf::ui::Scene *m_scene;
	paf::ui::Widget *m_header;
	paf::ui::Widget *m_body;
	paf::ui::Widget *m_footer;
};

/* friend_data.cpp */
class FriendTextInputField {
public:
	FriendTextInputField(int32_t maxLen, int32_t flag);
	virtual ~FriendTextInputField();
	virtual void SetWide(const wchar_t *text);

	void GetUtf8(paf::string &out) const;
	void SetUtf8(const char *text);
	bool EqualsWide(const paf::wstring &other) const;

	wchar_t *m_buf;
	int32_t m_maxLen;
	int32_t m_len;
	int32_t m_flag;
};

class OnlineIdInputField : public FriendTextInputField {
public:
	OnlineIdInputField() : FriendTextInputField(16, 1) {}
	virtual ~OnlineIdInputField() {}

	bool Validate() const;
};

extern char g_pendingOnlineId[17];

/* Search result entry (48B): npId + onlineIdMatch [fromIndex, toIndex] */
class FriendSearchResultEntry {
public:
	FriendSearchResultEntry()
		: m_matchFromIndex(0),
		  m_matchToIndex(0)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~FriendSearchResultEntry() {}

	SceNpId m_npId;
	int32_t m_matchFromIndex;
	int32_t m_matchToIndex;
};

class FriendSearchResultPage {
public:
	FriendSearchResultPage()
		: m_start(-1),
		  m_items(),
		  m_total(-1),
		  m_fetchCallback(NULL)
	{}
	virtual ~FriendSearchResultPage() {}

	void Clear();
	int32_t InitJsonParser(void *parserCtx, uint32_t reserveCount);
	void AddExactResult(const FriendUserProfile *profile);
	void PadResults(int32_t limit);
	int32_t HandleJsonEvent(int eventType, int tokenKind, int depth,
				uint32_t keyIndex, int arrayIndex,
				const JsonTokenValue *val);

	int32_t m_start;
	paf::vector<FriendSearchResultEntry> m_items;
	int32_t m_total;
	Callback1<int32_t> *m_fetchCallback;
};

class FriendSearchResultList {
public:
	FriendSearchResultList();
	virtual ~FriendSearchResultList();

	void Clear();
	int32_t BeginFetch();
	void FinishFetch(int32_t result);
	const FriendSearchResultEntry &GetAt(int32_t index);

	paf::thread::RMutex m_mutex;
	paf::list<FriendSearchResultPage *> m_pages;
	FriendSearchResultPage *m_activePage;
	int32_t m_total;
	int32_t m_firstTotal;
};

class FriendSearchUserProfile : public FriendUserProfile {
public:
	FriendSearchUserProfile() : FriendUserProfile()
	{
		Reset();
	}
	virtual ~FriendSearchUserProfile() {}

	virtual void Reset()
	{
		FriendUserProfile::Reset();
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
};

class FriendSearchProfilePage {
public:
	FriendSearchProfilePage()
		: m_start(-1),
		  m_items(),
		  m_scratchProfile(NULL)
	{}
	virtual ~FriendSearchProfilePage() {}

	void Clear();
	void Init(FriendSearchResultList *results, int32_t start, int32_t count);
	FriendUserProfile *GetAt(int32_t index);
	int32_t InitJsonParser(void *parserCtx);
	int32_t HandleJsonEvent(int eventType, int tokenKind, int depth,
				uint32_t keyIndex, int arrayIndex,
				const JsonTokenValue *val);

	int32_t m_start;
	paf::vector<FriendSearchUserProfile> m_items;
	FriendUserProfile *m_scratchProfile;
};

class FriendSearchProfileList {
public:
	FriendSearchProfileList();
	virtual ~FriendSearchProfileList();

	void Clear();
	int32_t BeginFetch();
	void EndFetch(int32_t result);
	void InvalidateAt(int32_t index);
	FriendUserProfile &GetAt(int32_t index);

	paf::thread::RMutex m_mutex;
	paf::list<FriendSearchProfilePage *> m_pages;
	FriendSearchProfilePage *m_activePage;
};

class FriendBlockListData {
public:
	FriendBlockListData() : m_cache(), m_selectedIndex(-1)
	{
		m_cache.SetDefaultRelation(FRIEND_RELATION_BLOCKED);
	}
	virtual ~FriendBlockListData() {}

	int32_t SelectIndex(int32_t index);
	const FriendUserProfile &GetSelected();

	FriendListCache m_cache;
	int32_t m_selectedIndex;
};

class FriendListData {
public:
	FriendListData() : m_self(), m_cache(), m_selectedIndex(-1)
	{
		m_cache.SetDefaultRelation(FRIEND_RELATION_FRIEND);
		m_cache.SetSortMode(1);
	}
	virtual ~FriendListData() {}

	int32_t SelectIndex(int32_t index);
	const FriendUserProfile &GetSelected();

	FriendUserProfile m_self;
	FriendListCache m_cache;
	int32_t m_selectedIndex;
};

class FriendProfileTargetData {
public:
	FriendProfileTargetData()
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~FriendProfileTargetData() {}

	void SetNpId(const SceNpId *npId);

	SceNpId m_npId;
};

class FriendReqListData {
public:
	FriendReqListData() : m_tab(0), m_selectedIndex(-1)
	{
		m_caches[0].SetDefaultRelation(FRIEND_RELATION_REQUESTED);
		m_caches[1].SetDefaultRelation(FRIEND_RELATION_REQUESTING);
	}
	virtual ~FriendReqListData() {}

	int32_t SelectIndex(int32_t tab, int32_t index);
	void Clear();
	const FriendUserProfile &GetSelected();

	FriendListCache m_caches[2];
	int32_t m_tab;
	int32_t m_selectedIndex;
};

class FriendSearchListData {
public:
	FriendSearchListData()
		: m_input(),
		  m_results(),
		  m_profiles(),
		  m_selectedIndex(-1)
	{}
	virtual ~FriendSearchListData() {}

	void Clear();
	void Reset();
	int32_t SelectIndex(int32_t index);
	const SceNpId *GetSelectedNpId();

	OnlineIdInputField m_input;
	FriendSearchResultList m_results;
	FriendSearchProfileList m_profiles;
	int32_t m_selectedIndex;
};

extern FriendBlockListData *g_blockData;
extern FriendListData *g_listData;
extern FriendProfileTargetData *g_targetData;
extern FriendReqListData *g_reqData;
extern FriendSearchListData *g_searchData;

void FriendDataDestroyAll(void);
void FriendListDataEnvInit(void);
void FriendListDataCreate(void);
void FriendListDataDestroy(void);
void FriendProfileTargetCreate(void);
void FriendProfileTargetDestroy(void);
void FriendReqListDataCreate(void);
void FriendReqListDataDestroy(void);
void FriendSearchListDataCreate(void);
void FriendSearchListDataDestroy(void);
void FriendBlockListDataCreate(void);
void FriendBlockListDataDestroy(void);

inline void FriendProfileTargetSetNpId(const SceNpId *npId)
{
	g_targetData->SetNpId(npId);
}
inline const SceNpId *FriendProfileTargetGetNpId(void)
{
	return (g_targetData != NULL) ? &g_targetData->m_npId : NULL;
}
inline FriendListCache *FriendBlockListDataGetCache(void)
{
	return (g_blockData != NULL) ? &g_blockData->m_cache : NULL;
}
inline int32_t FriendBlockListDataSelect(int32_t index)
{
	return (g_blockData != NULL) ? g_blockData->SelectIndex(index) : kFriendErrNotFound;
}
inline const SceNpId *FriendBlockListDataGetSelectedNpId(void)
{
	return &g_blockData->GetSelected().m_npId;
}
inline FriendUserProfile *FriendListDataGetSelf(void)
{
	return (g_listData != NULL) ? &g_listData->m_self : NULL;
}
inline FriendListCache *FriendListDataGetCache(void)
{
	return (g_listData != NULL) ? &g_listData->m_cache : NULL;
}
inline int32_t FriendListDataSelect(int32_t index)
{
	return (g_listData != NULL) ? g_listData->SelectIndex(index) : kFriendErrNotFound;
}
inline const SceNpId *FriendListDataGetSelectedNpId(void)
{
	return &g_listData->GetSelected().m_npId;
}
inline FriendListCache *FriendReqListDataGetCache(int32_t tab)
{
	return (g_reqData != NULL && tab >= 0 && tab < 2) ? &g_reqData->m_caches[tab] : NULL;
}
inline int32_t FriendReqListDataSelect(int32_t tab, int32_t index)
{
	return (g_reqData != NULL && tab >= 0 && tab < 2) ? g_reqData->SelectIndex(tab, index) : kFriendErrNotFound;
}
inline const SceNpId *FriendReqListDataGetSelectedNpId(void)
{
	return &g_reqData->GetSelected().m_npId;
}
inline OnlineIdInputField *FriendSearchListDataGetInput(void)
{
	return (g_searchData != NULL) ? &g_searchData->m_input : NULL;
}
inline void FriendSearchListDataReset(void)
{
	if (g_searchData != NULL)
		g_searchData->Reset();
}
inline int32_t FriendSearchListDataGetTotal(void)
{
	return (g_searchData != NULL) ? g_searchData->m_results.m_total : -1;
}
inline int32_t FriendSearchListDataSelect(int32_t index)
{
	return (g_searchData != NULL) ? g_searchData->SelectIndex(index) : kFriendErrNotFound;
}
inline const SceNpId *FriendSearchListDataGetSelectedNpId(void)
{
	return g_searchData->GetSelectedNpId();
}

/* Page task factories (implemented in friend_*_page.cpp) */
FriendTaskBase *FriendCreateProfileTask(void);

/* Dialog & IME helpers (friend_dialogs.cpp) */
struct FriendConfirmParam {
	paf::wstring text;
	int32_t showCancelBtn;
};
void FriendConfirmDialogEnvInit(void);
void FriendConfirmDialogEnvTerm(void);
void FriendErrorDialogEnvInit(void);
void FriendErrorDialogEnvTerm(void);
void FriendNetCheckEnvInit(void);
void FriendNetCheckEnvTerm(void);
void FriendDialogCloseActive(void);
void FriendDialogCloseError(void);
void FriendDialogCloseConfirm(int32_t result = -2);
void FriendNetCheckAbort(void);
bool FriendHasActiveModalDialog(void);
extern void *g_friendActiveNetCheck;
inline bool FriendHasActiveNetCheck(void)
{
	return (g_friendActiveNetCheck != NULL);
}
paf::ui::Widget *FriendConfirmDialogGetProgressBar(void);
int32_t FriendOpenConfirmDialog(uint32_t kind, const FriendConfirmParam &param,
				Callback1<int32_t> *callback);
int32_t FriendShowErrorDialog(int32_t errorCode, Callback0 *callback);
int32_t FriendOpenNetCheckDialog(Callback1<int32_t> *callback);
void FriendCloseImeIfActive(void);
bool FriendIsImeActive(void);
void FriendImeEnvInit(void);
void FriendImeEnvTerm(void);
bool FriendSearchHasActiveJob(void);
void FriendSearchCancelActiveJob(void);
void FriendSearchStartJob(paf::job::JobItem *job);
void FriendFormatErrorMessage(const int32_t *errorCode, paf::wstring &outMsg,
			      int32_t *outMode, int32_t *outShowCode);
int32_t FriendInitUserProfileParser(FriendUserProfile *profile, void *parserCtx);

class FriendImeTextBox {
public:
	FriendImeTextBox();
	virtual ~FriendImeTextBox();

	void Init(paf::ui::Widget *textBox, FriendTextInputField *field,
		  Callback1<const wchar_t *> *onCommit, int32_t imeOption);
	void Term();
	void BeginEdit();
	void SyncFromField();
	void RestoreFocus();
	void OnImeBeginEdit(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnImeEnterPressed(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnImeDecide(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

	paf::ui::Widget *m_textBox;
	FriendTextInputField *m_field;
	Callback1<const wchar_t *> *m_onCommit;
	int32_t m_editState;
};

class FriendSignInPage : public FriendPageBase {
public:
	FriendSignInPage();
	virtual ~FriendSignInPage() {}
	virtual void OnCancelDone();
	virtual void Finish(int32_t result);
	virtual void OnSetup();

	void OnSignInDecide(int32_t eventId, paf::ui::Handler *handler,
			    paf::ui::Event *event, void *userdata);

	FriendMenuListener m_menuListener;
};

class FriendSignupPage : public FriendPageBase {
public:
	FriendSignupPage();
	virtual ~FriendSignupPage() {}
	virtual void OnCancelDone();
	virtual void OnClosing();
	virtual void OnSetup();

	void OnSignupDecide(int32_t eventId, paf::ui::Handler *handler,
			    paf::ui::Event *event, void *userdata);
	void OnMsgLayout(int32_t eventId, paf::ui::Handler *handler,
			 paf::ui::Event *event, void *userdata);
	void OnSignupDone(int32_t result, void *);
	virtual void OnMenuPressed(int32_t item);
	void OnPopupSelect(int32_t index, void *);

	FriendMenuListener m_menuListener;
};

class FriendUserNamePage : public FriendPageBase {
public:
	FriendUserNamePage();
	virtual ~FriendUserNamePage() {}
	virtual void OnCancelDone();
	virtual void OnClosing();
	virtual void OnSetup();
	virtual void ClosePage(int32_t result);

	void OnEditBegin(int32_t eventId, paf::ui::Handler *handler,
			 paf::ui::Event *event, void *userdata);
	void OnEditEnd(int32_t eventId, paf::ui::Handler *handler,
		       paf::ui::Event *event, void *userdata);
	void OnBeginEditTimer(int32_t eventId, paf::ui::Handler *handler,
			      paf::ui::Event *event, void *userdata);
	void OnOkDecide(int32_t eventId, paf::ui::Handler *handler,
			paf::ui::Event *event, void *userdata);
	void OnCancelDecide(int32_t eventId, paf::ui::Handler *handler,
			    paf::ui::Event *event, void *userdata);
	void OnTextCommitted(const wchar_t *text, void *);
	void OnSaveDone(int32_t result, void *);

	FriendMenuListener m_menuListener;
	OnlineIdInputField m_inputField;
	paf::ui::Widget *m_scrollView;
	paf::ui::Box *m_scrollBase;
	paf::ui::ButtonBase *m_okButton;
	FriendImeTextBox m_imeBox;
};

class FriendListPage : public FriendPageBase {
public:
	FriendListPage();
	virtual ~FriendListPage() {}
	virtual void OnCancelDone();
	virtual void OnOpenDone();
	virtual void OnSetup();
	virtual void ClosePageImmediate();
	virtual void OnMenuPressed(int32_t item);

	void UpdateSortLabel();
	void PopulateCell(paf::ui::Widget *cell, int32_t segment, int32_t index, void *);
	void ClearCell(paf::ui::Widget *cell, int32_t segment, int32_t index, void *);
	void OnCellDecide(int32_t segment, int32_t index, void *);
	void UpdateListView();
	void OnSelfProfileFetched(int32_t result, void *);
	void OnListFetched(int32_t result, void *);
	void OnSortSelected(int32_t index, void *);
	void OnRefreshDecide(int32_t eventId, paf::ui::Handler *handler,
			     paf::ui::Event *event, void *userdata);
	void OnSortDecide(int32_t eventId, paf::ui::Handler *handler,
			  paf::ui::Event *event, void *userdata);

	FriendMenuListener m_menuListener;
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_sortLabel;
	paf::ui::Widget *m_updateButton;
	paf::ui::Widget *m_emptyMsg;
	int32_t m_restoreIndex;
	paf::ui::listview::ItemFactory *m_itemFactory;
};

class FriendReqPage : public FriendPageBase {
public:
	FriendReqPage();
	virtual ~FriendReqPage() {}
	virtual void OnCancelDone();
	virtual void OnOpenDone();
	virtual void OnSetup();
	virtual void ClosePageImmediate();
	virtual void OnMenuPressed(int32_t item);

	void OnRefreshDecide(int32_t eventId, paf::ui::Handler *handler,
			     paf::ui::Event *event, void *userdata);
	void OnCellDecide(int32_t kind, int32_t index, void *);
	void OnPopupSelect(int32_t index, void *);
	void OnConfirmDeleteAll(int32_t result, void *);
	void OnDeleteAllDone(int32_t result, void *);
	void OnDeleteProgress(int32_t count, void *);
	void OnDeleteCancel(int32_t result, void *);
	void OnErrorDialogClosed(void *);
	void OnReqMsgFetched(int32_t result, void *);
	void OnReqMsgAction(int32_t action, void *);
	void OnAcceptDone(int32_t result, void *);
	void OnDeclineDone(int32_t result, void *);
	void PopulateCell(paf::ui::Widget *cell, int32_t segment, int32_t index, void *);
	void ClearCell(paf::ui::Widget *cell, int32_t segment, int32_t index, void *);
	void SyncSegment(FriendListCache *cache, int32_t itemSeg, int32_t emptySeg);
	void UpdateListView();
	void OnListFetched(int32_t result, void *);

	FriendMenuListener m_menuListener;
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_updateButton;
	int32_t m_restoreSeg;
	int32_t m_restoreIndex;
	paf::ui::listview::ItemFactory *m_itemFactory;
	int32_t m_pendingAction;
	int32_t m_pendingIndex;
	paf::string m_reqMessage;
};

class FriendSearchPage : public FriendPageBase {
public:
	FriendSearchPage();
	virtual ~FriendSearchPage() {}
	virtual void Cancel();
	virtual void OnCancelDone();
	virtual void OnSetup();
	virtual void ClosePage(int32_t result);
	virtual void ClosePageImmediate();
	virtual void OnMenuPressed(int32_t item);

	void SetBusy(bool busy);
	void UpdateEmptyMessage(const paf::IDParam &id);
	void UpdateNumHits(int32_t count);
	void UpdateClearButton();
	void PopulateCell(paf::ui::Widget *cell, int32_t index, void *);
	void ClearCell(paf::ui::Widget *cell, int32_t index, void *);
	void OnCellDecide(int32_t index, void *);
	void OnQueryChanged(int32_t eventId, paf::ui::Handler *handler,
			    paf::ui::Event *event, void *userdata);
	void OnEditBegin(int32_t eventId, paf::ui::Handler *handler,
			 paf::ui::Event *event, void *userdata);
	void OnEditEnd(int32_t eventId, paf::ui::Handler *handler,
		       paf::ui::Event *event, void *userdata);
	void OnDebounceTimer(int32_t eventId, paf::ui::Handler *handler,
			     paf::ui::Event *event, void *userdata);
	void OnClearDecide(int32_t eventId, paf::ui::Handler *handler,
			   paf::ui::Event *event, void *userdata);
	void OnSearchDone(int32_t result, void *);
	void OnProfileBatchDone(int32_t result, void *);

	FriendMenuListener m_menuListener;
	FriendImeTextBox m_imeBox;
	paf::ui::listview::ItemFactory *m_itemFactory;
	paf::ui::Widget *m_clearButton;
	paf::ui::Widget *m_numHits;
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_msg;
	paf::ui::BusyIndicator *m_busy;
	bool m_searchPending;
	bool m_debounceActive;
	int32_t m_selectedIndex;
};

class FriendBlockPage : public FriendPageBase {
public:
	FriendBlockPage();
	virtual ~FriendBlockPage() {}
	virtual void OnCancelDone();
	virtual void OnOpenDone();
	virtual void OnSetup();
	virtual void ClosePageImmediate();
	virtual void OnMenuPressed(int32_t item);

	void OnRefreshDecide(int32_t eventId, paf::ui::Handler *handler,
			     paf::ui::Event *event, void *userdata);
	void OnCellDecide(int32_t index, void *);
	void PopulateCell(paf::ui::Widget *cell, int32_t index, void *);
	void ClearCell(paf::ui::Widget *cell, int32_t index, void *);
	void UpdateListView();
	void OnListFetched(int32_t result, void *);

	FriendMenuListener m_menuListener;
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_updateButton;
	paf::ui::Widget *m_emptyMsg;
	int32_t m_restoreIndex;
	paf::ui::listview::ItemFactory *m_itemFactory;
};

namespace paf {
namespace ui {
class ListItem;
}
}

PAF_LIST_INLINE_DTOR(paf::ui::ListItem *)

namespace paf {
template <>
inline __attribute__((always_inline)) void
list<ui::ListItem *, allocator<ui::ListItem *> >::pop_front()
{
	if (count != 0 && head != NULL) {
		_Node *node = head->next;

		node->next->prev = node->prev;
		node->prev->next = node->next;
		destroy(&node->value);
		PAF_NODE_FREE(node);
		--count;
	}
}
}

#endif
