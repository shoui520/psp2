/*
 * npp2_contacts_pa.cpp: Played-Activities (contacts_pa_plugin) sub-plugin
 * (0x8102c696..0x810316f0) and SceNpUtility init/term helpers
 * (0x810316f0..0x810317e0) for SceNpProfile2DialogPlugin
 * (vs0:sys/external/libcdlg_npprofile2.suprx).
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <common/transition.h>
#include <framework.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_scene.h>
#include <widget/w_text_box.h>
#include <widget/wutil.h>

#include "npp2_common.h"
#include "filelist_internal.h"
#include "activity_drawobj.h"

/* Sony's header inlined ~Lv2CommentVisualizerFactory() into derived dtors (0x81061dac) */
inline filelist::Lv2CommentVisualizerFactory::~Lv2CommentVisualizerFactory() {}

namespace npp2 {

namespace {

/* RCO hashes and constants used by contacts_pa_plugin (0x8102c696..0x810316f0) */
enum {
	kPaRcoPageMain             = 0xB0D306BCu,
	kPaRcoCloseButton          = 0x067BB882u,
	kPaRcoRefreshButton        = 0x16741CB5u,
	kPaRcoContentPlane         = 0x484E5D7Du,
	kPaRcoHeaderGroup          = 0xE16B0438u,
	kPaRcoEmptyText            = 0xE14084F3u,
	kPaRcoTemplateNoItem       = 0x5437D393u,
	kPaRcoStrNoActivity        = 0xF7B00E5Du,
	kPaRcoStrNotAvailable      = 0x5B08C8FBu,
	kPaRcoTitleText            = 0x7D878398u,
	kPaRcoStrTitleSelf         = 0x16613E50u,
	kPaRcoStrTitleOtherFmt     = 0xB036D3DFu,
	kPaRcoSubTitleText         = 0xA63FD26Eu,
	kPaRcoStrSubTitleSelf      = 0x10B08B96u,
	kPaRcoPrivacyText          = 0xE6626C23u,
	kPaRcoStrPrivacyAll        = 0xAEE0B551u,
	kPaRcoStrPrivacyFriends    = 0x73F2AF03u,
	kPaRcoStrPrivacyClose      = 0x48E362B4u,
	kPaRcoStrPrivacyNone       = 0xF040449Eu,
	kPaRcoStrPrivacyDefault    = 0xAF471967u,
	kPaRcoDialogAnchor         = 0x57AFB13Fu,
	kPaRcoOptionBtnTemplate    = 0x2EF44D83u,
	kPaRcoOptionBtnId          = 0x47ADD6AAu,
	kPaSurfacePoolSize         = 0x80000u,
	kPaJobQueueStackSize       = 0x4000u,
	kPaDefaultPanelColor       = 0x989898FFu
};

static const float kPaTwoPi = 6.2831854820251465f; /* 0x40C90FDB */

typedef void (*PaAppEventCallback)(int32_t eventType, int32_t paramFirst, int32_t paramSecond,
				   void *userArg);

/* 64B: Parameters passed to PaAppController::Open (0x8102cc2a) */
struct PaOpenParam {
	PaOpenParam()
		: m_userTag(0),
		  m_title(),
		  m_mode(0),
		  m_flags(0)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}

	int64_t m_userTag;
	paf::string m_title;
	int32_t m_mode;
	int32_t m_flags;
	SceNpId m_npId;
};
typedef char PaOpenParamSize[sizeof(PaOpenParam) == 64 ? 1 : -1];

/* 328B: Cached NP account record returned by SceNpManager_E45E4003 (0x8102f35e) */
struct PaCachedMeInfo {
	SceNpId m_npId;
	char m_jid[20];
	SceNpAvatarUrl m_avatarUrl;
	SceUInt32 m_panelBgColor;
	SceUInt32 m_panelType;
	SceUInt32 m_panelFlags;
	char m_panelUrl[128];
	SceUInt32 m_trailingFlags;
};
typedef char PaCachedMeInfoSize[sizeof(PaCachedMeInfo) == 0x148 ? 1 : -1];

/* 4B: Singleton holder for SceFriendPaQueue (0x8102ca76..0x8102cb54) */
struct PaJobQueueHolder {
	paf::job::JobQueue *m_queue;
};

class PaAppController;
class PaSyncManager;
class PaListController;
class PaPageManager;
class PaListView;
class ContactsPaLv1StatusVisualizerFactory;
class ContactsPaLv1StatusVisualizer;
class ContactsPaStatusDialog;

/* Forward declarations for InitEventFunctionEntry & interface table */
static void OnPaPageInit(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
			 void *userData);
static int PaInterfaceOpenParam(const void *param, PaAppEventCallback cb, void *cbArg);
static int PaInterfaceOpenView(const SubPluginHostArg *arg);
static int PaInterfaceCloseView(const char *viewName);

/* Static globals mirroring 0x8108f0e4..0x8109075d */
static void *s_paSurfacePoolMem = NULL;
static paf::graph::SurfacePool *s_paSurfacePool = NULL;
static paf::InitEventFunctionEntry s_paInitEventHandlers[2] = {
	{ paf::IDParam(kPaRcoPageMain), OnPaPageInit },
	{ paf::IDParam(0u), NULL }
};
static ContactsPaInterface s_paInterface = {
	PaInterfaceOpenParam,
	PaInterfaceOpenView,
	PaInterfaceCloseView
};
static PaJobQueueHolder *s_paJobQueueHolder = NULL;
static PaAppController *s_paApp = NULL;
static PaSyncManager *s_paSyncMgr = NULL;
static PaListController *s_paListCtrl = NULL;
static PaPageManager *s_paPageMgr = NULL;
static bool s_paSyncTerminating = false;

static inline __attribute__((always_inline)) void ShowWidgetImmediate(paf::ui::Widget *widget)
{
	if (widget != NULL)
		widget->Show(0xFFu, NULL, NULL, 0.0f);
}

static inline __attribute__((always_inline)) void HideWidgetImmediate(paf::ui::Widget *widget)
{
	if (widget != NULL)
		widget->Hide(0xFFu, NULL, NULL, 0.0f);
}

/* ---------------- PaJobQueueHolder (0x8102ca76..0x8102cb54) ---------------- */

/* 0x8102ca76 */
__attribute__((noinline))
static SceInt32 CreatePaJobQueue()
{
	if (s_paJobQueueHolder == NULL) {
		PaJobQueueHolder *holder = new PaJobQueueHolder();
		if (holder != NULL)
			holder->m_queue = NULL;
		s_paJobQueueHolder = holder;
	}
	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = paf::thread::GetPriority()->high;
	opt.stackSize = kPaJobQueueStackSize;
	s_paJobQueueHolder->m_queue = new paf::job::JobQueue("SceFriendPaQueue", &opt);
	return 0;
}

/* 0x8102cb02 */
__attribute__((noinline))
static SceInt32 DestroyPaJobQueue()
{
	PaJobQueueHolder *holder = s_paJobQueueHolder;
	if (holder != NULL) {
		if (holder->m_queue != NULL) {
			holder->m_queue->CancelAllItems();
			holder->m_queue->WaitEmpty();
			delete holder->m_queue;
			holder->m_queue = NULL;
			holder = s_paJobQueueHolder;
		}
		delete holder;
		s_paJobQueueHolder = NULL;
	}
	return 0;
}

/* ---------------- PaPageManager (0x8102dfbe..0x8102e0ec) ---------------- */

/* 8B: Page lifecycle wrapper for contacts_pa_plugin */
class PaPageManager {
public:
	/* 0x8102dfbe */
	__attribute__((noinline)) paf::ui::Scene *OpenPage(const paf::IDParam &pageId)
	{
		paf::Plugin::PageOpenParam openParam;
		paf::ui::Scene *scene = NULL;
		if (m_plugin != NULL && pageId.GetIDHash() != 0u) {
			scene = m_plugin->PageOpen(pageId, openParam);
			m_currentPage = scene;
			if (pageId.GetIDHash() != 0u)
				m_plugin->PageActivate(pageId);
		}
		return scene;
	}

	/* 0x8102e01e */
	__attribute__((noinline)) void ClosePage(const paf::IDParam &pageId)
	{
		if (pageId.GetIDHash() != 0u) {
			paf::Plugin::PageCloseParam closeParam;
			m_plugin->PageClose(pageId, closeParam);
		}
	}

	/* 0x8102e066 */
	__attribute__((noinline)) void CloseAllPages()
	{
		if (s_paPageMgr != NULL)
			s_paPageMgr->m_plugin->PageCloseAll();
	}

	/* 0x8102e07e */
	__attribute__((noinline)) static void Create(paf::Plugin *plugin)
	{
		if (s_paPageMgr == NULL) {
			PaPageManager *mgr = new PaPageManager();
			if (mgr != NULL) {
				mgr->m_plugin = plugin;
				mgr->m_currentPage = NULL;
			}
			s_paPageMgr = mgr;
		}
	}

	/* 0x8102e0ae */
	__attribute__((noinline)) static void Destroy()
	{
		if (s_paPageMgr != NULL) {
			s_paPageMgr->m_plugin->PageCloseAll();
			delete s_paPageMgr;
			s_paPageMgr = NULL;
		}
	}

	/* 0x8102e0e0 */
	__attribute__((noinline)) static PaPageManager *Instance()
	{
		return s_paPageMgr;
	}

	paf::Plugin *m_plugin;
	paf::ui::Scene *m_currentPage;
};

/* ---------------- JobGetActivityPrivacyLevel & JobGetMeInfo ---------------- */

/* 112B: Slot 0 job querying activity privacy level (0x81061a10..0x81061bd0) */
class JobGetActivityPrivacyLevel : public paf::common::SlotJobItem {
public:
	JobGetActivityPrivacyLevel()
		: paf::common::SlotJobItem("JobGetActivityPrivacyLevel", NULL),
		  m_mutex("SceFriendGetActivityPrivacyLevelMutex", 0),
		  m_netHandle(0),
		  m_privacyLevel(100),
		  m_connected(false),
		  m_isSelf(true)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}

	/* 0x81061a10 / 0x81061a40 */
	virtual ~JobGetActivityPrivacyLevel()
	{
	}

	/* 0x81061a74 */
	virtual void Cancel()
	{
		m_mutex.Lock();
		if (m_netHandle != 0)
			SceNpActivityNet_35B49CA4(m_netHandle);
		if (!IsCanceled())
			paf::job::JobItem::Cancel();
		m_mutex.Unlock();
	}

	/* 0x81061aa4 */
	virtual int32_t Run()
	{
		char ticketOnlineId[36];
		int ticketCtx = SceNpManager_8D7981D4();
		if (ticketCtx >= 0) {
			SceNpManager_82DA7CFD(ticketCtx, ticketOnlineId);
			SceNpManager_80036A44(ticketCtx);
		}
		if (sce_paf_strncmp(ticketOnlineId, m_npId.handle.data, 0x10u) != 0) {
			m_isSelf = false;
			return -1;
		}

		struct PrivacyLevelResult {
			SceInt32 level;
			SceInt32 reserved;
		};
		PrivacyLevelResult *outVal = new PrivacyLevelResult();
		if (outVal != NULL) {
			outVal->level = 0;
			outVal->reserved = 0;
		}

		m_mutex.Lock();
		SceInt32 ret = 0;
		if (!IsCanceled()) {
			ret = SceNpActivityNet_F8049E41(&m_netHandle);
			if (ret >= 0 && !IsCanceled()) {
				ret = SceNpActivityNet_BE4CC2D1(m_netHandle, 1);
				if (ret >= 0)
					m_connected = true;
			}
		}
		m_mutex.Unlock();

		if (ret == 0) {
			ret = SceNpActivityNet_48B5F8B3(m_netHandle, &m_npId, &outVal->level);
			if (ret == 0)
				m_privacyLevel = outVal->level;
		}

		if (outVal != NULL)
			delete outVal;

		m_mutex.Lock();
		if (m_connected) {
			SceNpActivityNet_F3586055(m_netHandle);
			m_connected = false;
		}
		if (m_netHandle != 0) {
			SceNpActivityNet_72346DA7(m_netHandle);
			m_netHandle = 0;
		}
		m_mutex.Unlock();
		return ret;
	}

	paf::thread::Mutex m_mutex;
	SceInt32 m_netHandle;
	SceInt32 m_privacyLevel;
	SceNpId m_npId;
	bool m_connected;
	bool m_isSelf;
};
typedef char JobGetActivityPrivacyLevelSize[sizeof(JobGetActivityPrivacyLevel) == 112 ? 1 : -1];

/* 368B: Slot 1 job fetching cached NP account/panel info (0x81061bd0..0x81061c18) */
class JobGetMeInfo : public paf::common::SlotJobItem {
public:
	explicit JobGetMeInfo(bool isInitial)
		: paf::common::SlotJobItem("JobGetMeInfo", NULL),
		  m_isInitial(isInitial)
	{
		sce_paf_memset(&m_meInfo, 0, sizeof(m_meInfo));
	}

	/* 0x81061bd0 / 0x81061bec */
	virtual ~JobGetMeInfo()
	{
	}

	/* 0x81061c0c */
	virtual int32_t Run()
	{
		return SceNpManager_E45E4003(
			reinterpret_cast<NpManagerAccountInfo *>(&m_meInfo));
	}

	PaCachedMeInfo m_meInfo;
	bool m_isInitial;
	int32_t m_statusCode;
};
typedef char JobGetMeInfoSize[sizeof(JobGetMeInfo) == 368 ? 1 : -1];

/* ---------------- PaProfileJumpHelper (0x8102ddc8..0x8102dfb4) ---------------- */

/* 4B: Profile jump & max-depth error dialog helper owned by PaSyncManager */
class PaProfileJumpHelper {
public:
	/* 0x8102ddc8 */
	__attribute__((noinline)) explicit PaProfileJumpHelper(paf::Plugin *plugin)
		: m_plugin(plugin)
	{
	}

	/* 0x8102ddcc */
	__attribute__((noinline)) ~PaProfileJumpHelper()
	{
	}

	/* 0x8102ddd0 */
	__attribute__((noinline)) SceInt32 LaunchProfile(const SceNpId *npId, SceInt64 activityId)
	{
		if (npId == NULL)
			return -1;
		SceInt64 actIdCopy = activityId;
		SubPluginHostArg hostArg;
		sce_paf_memset(hostArg.m_pluginName, 0, sizeof(hostArg.m_pluginName));
		sce_paf_memset(hostArg.m_viewName, 0, sizeof(hostArg.m_viewName));
		sce_paf_memset(hostArg.m_extraData, 0, sizeof(hostArg.m_extraData));
		sce_paf_strncpy(hostArg.m_pluginName, "contacts_profile_plugin",
				sizeof(hostArg.m_pluginName));
		sce_paf_strncpy(hostArg.m_viewName, "show_local", sizeof(hostArg.m_viewName));
		sce_paf_memcpy(&hostArg.m_npId, npId, sizeof(hostArg.m_npId));
		sce_paf_memset(hostArg.m_extraData, 0, sizeof(hostArg.m_extraData));
		sce_paf_memcpy(hostArg.m_extraData, &actIdCopy, sizeof(actIdCopy));
		hostArg.m_extraDataSize = sizeof(actIdCopy);
		return SubPluginNotifySelectProfile(&hostArg);
	}

	/* 0x8102dfb4 */
	static void OnErrorDialogClosed(SceInt32 dialogId, SceInt32 button, void *userArg)
	{
		(void)button;
		(void)userArg;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	/* 0x8102de88 */
	__attribute__((noinline)) SceInt32 CheckCanPushOrShowError();

	paf::Plugin *m_plugin;
};

/* ---------------- PaAppController (0x8102cb54..0x8102d9b4) ---------------- */

/* 112B: Top-level controller for contacts_pa_plugin */
class PaAppController {
public:
	/* 0x8102cb54 */
	__attribute__((noinline)) static void Create(paf::Plugin *plugin)
	{
		if (s_paApp == NULL) {
			PaAppController *app = new PaAppController();
			if (app != NULL) {
				app->m_plugin = plugin;
				app->m_param.m_userTag = 0;
				app->m_param.m_mode = 0;
				app->m_param.m_flags = 0;
				sce_paf_memset(&app->m_param.m_npId, 0, sizeof(app->m_param.m_npId));
				app->m_eventCb = NULL;
				app->m_eventArg = NULL;
				app->m_enterAnimMode = 0;
				app->m_refreshSpinning = false;
				app->m_initializing = true;
				app->m_targetActivityId = 0;
				app->m_openDialogActivityId = 0;
			}
			s_paApp = app;
		}
		PaPageManager::Create(plugin);
	}

	/* 0x8102cbcc */
	__attribute__((noinline)) static void Destroy();

	/* 0x8102cc2a */
	__attribute__((noinline)) SceInt32 Open(const PaOpenParam &param,
						PaAppEventCallback cb, void *cbArg);

	/* 0x8102cd3e */
	__attribute__((noinline)) SceInt32 Close();

	/* 0x8102ceb4 */
	__attribute__((noinline)) SceInt32 CloseByName(const char *viewName)
	{
		if (sce_paf_strncmp(viewName, "t_pa_list", 4u) != 0)
			return -1;
		SceInt32 ret = Close();
		if (ret == 0 && m_errorDialogId != -1)
			SceCommonGuiDialog_BC311DC0(m_errorDialogId);
		return ret;
	}

	/* 0x8102cef0 */
	__attribute__((noinline)) static void SetupBackButton()
	{
		SubPluginDeleteBackButtonCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		SubPluginSetBackButtonCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					       OnBackButtonDecide, NULL);
	}

	/* 0x8102d1e8 */
	static void OnCloseButtonDecide(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *e, void *userData)
	{
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		if (s_paApp != NULL)
			s_paApp->Close();
	}

	/* 0x8102d1fc */
	static void OnBackButtonDecide(int32_t type, paf::ui::Handler *self,
				       paf::ui::Event *e, void *userData);

	/* 0x8102d3c2 */
	__attribute__((noinline)) static void StartRefreshAnim()
	{
		if (s_paApp->m_refreshSpinning)
			return;
		s_paApp->m_refreshSpinning = true;
		paf::IDParam pageId(kPaRcoPageMain);
		paf::ui::Scene *page = s_paApp->m_plugin->PageRoot(pageId);
		if (page == NULL)
			return;
		paf::IDParam refreshId(kPaRcoRefreshButton);
		paf::ui::Widget *refreshBtn = page->FindChild(refreshId, 0);
		if (refreshBtn == NULL)
			return;

		paf::math::v4 rot(0.0f, 0.0f, -kPaTwoPi, 0.0f);
		paf::Timer *firstTimer = new paf::Timer(1000.0f, 22, 0, -1, NULL);
		refreshBtn->SetRot(rot, 0, firstTimer, 0x10006, 0, 0.0f, NULL, NULL);

		paf::math::v4 loopRot(0.0f, 0.0f, -kPaTwoPi, 0.0f);
		paf::Timer *loopTimer = new paf::Timer(1000.0f, 0, 0, -1, NULL);
		refreshBtn->SetRot(loopRot, 0, loopTimer, 0x10010006, 0, 0.0f, NULL, NULL);
	}

	/* 0x8102d5e0 */
	static void OnRefreshButtonDecide(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *e, void *userData);

	/* 0x8102d610 */
	static void OnCloseAnimEnd(int32_t type, paf::ui::Handler *self,
				   paf::ui::Event *e, void *userData);

	/* 0x8102d6e0 */
	static void OnBackAnimEnd(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userData);

	/* 0x8102d7b4 */
	__attribute__((noinline)) static void StopRefreshAnim()
	{
		if (!s_paApp->m_refreshSpinning)
			return;
		paf::IDParam pageId(kPaRcoPageMain);
		paf::ui::Scene *page = s_paApp->m_plugin->PageRoot(pageId);
		if (page == NULL)
			return;
		paf::IDParam refreshId(kPaRcoRefreshButton);
		paf::ui::Widget *refreshBtn = page->FindChild(refreshId, 0);
		if (refreshBtn == NULL)
			return;

		refreshBtn->KillAnimType(0x10006);
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 curRot = refreshBtn->GetRot(0, NULL, zero, 0);
		paf::math::v4 targetRot(0.0f, 0.0f, -kPaTwoPi, 0.0f);
		float delta = -kPaTwoPi - curRot.extract_z();
		if (delta < 0.0f)
			delta = -delta;
		float ratio = delta / kPaTwoPi;
		paf::Timer *finishTimer = new paf::Timer(ratio * 1000.0f, 0, 0, -1, NULL);
		refreshBtn->SetRot(targetRot, 0, finishTimer, 0x10006, 0, 0.0f, NULL, NULL);
		s_paApp->m_refreshSpinning = false;
	}

	paf::Plugin *m_plugin;
	PaOpenParam m_param;
	PaAppEventCallback m_eventCb;
	void *m_eventArg;
	int32_t m_errorDialogId;
	int32_t m_enterAnimMode;
	bool m_refreshSpinning;
	bool m_initializing;
	SceInt64 m_targetActivityId;
	SceInt64 m_openDialogActivityId;
};
typedef char PaAppControllerSize[sizeof(PaAppController) == 112 ? 1 : -1];

/* 0x8102de88 */
SceInt32 PaProfileJumpHelper::CheckCanPushOrShowError()
{
	if (SubPluginCanPushTarget())
		return 0;
	paf::IDParam msgId(kPaRcoStrNotAvailable);
	const wchar_t *msgRaw = m_plugin->GetString(msgId);
	paf::wstring msg;
	if (msgRaw != NULL)
		msg.assign(msgRaw, sce_paf_wcslen(msgRaw));
	paf::wstring emptyTitle;
	int32_t dialogId = SceCommonGuiDialog_6CE14F66(
		m_plugin, emptyTitle, msg, &SceCommonGuiDialog_AF75CA6D,
		OnErrorDialogClosed, NULL);
	if (s_paApp != NULL)
		s_paApp->m_errorDialogId = dialogId;
	return kErrPaNotAvailable;
}

/* ---------------- PaSyncManager (0x8102d9b4..0x8102dc64) ---------------- */

/* 52B: ActivityDb sync coordinator */
class PaSyncManager {
public:
	/* 0x8102d9b4 */
	__attribute__((noinline)) static void Create(paf::Plugin *plugin)
	{
		if (plugin == NULL)
			return;
		if (s_paSyncMgr == NULL) {
			PaSyncManager *mgr = new PaSyncManager();
			if (mgr != NULL) {
				mgr->m_plugin = plugin;
				mgr->m_jumpHelper = NULL;
				mgr->m_syncing = false;
				sce_paf_memset(&mgr->m_npId, 0, sizeof(mgr->m_npId));
			}
			s_paSyncMgr = mgr;
		}
		if (s_paSyncMgr->m_jumpHelper == NULL)
			s_paSyncMgr->m_jumpHelper = new PaProfileJumpHelper(plugin);
	}

	/* 0x8102da20 */
	__attribute__((noinline)) static void Destroy();

	/* 0x8102daca */
	__attribute__((noinline)) void SetNpId(const SceNpId *npId)
	{
		if (npId != NULL)
			sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	}

	/* 0x8102dad8 */
	__attribute__((noinline)) void GetNpId(SceNpId *outNpId) const
	{
		if (outNpId != NULL)
			sce_paf_memcpy(outNpId, &m_npId, sizeof(m_npId));
	}

	/* 0x8102daec */
	__attribute__((noinline)) void BuildQueryCondition(ActivityDbQueryCondition *outCond)
	{
		paf::string jid;
		SubPluginNpIdToJid(&m_npId, &jid, false);
		outCond->type = ACTIVITY_DB_QUERY_NEWS;
		outCond->ownerId = jid;
	}

	/* 0x8102db44 */
	__attribute__((noinline)) void StartSync()
	{
		if (m_syncing)
			return;
		ActivityDbSyncParam param;
		paf::string jid;
		SubPluginNpIdToJid(&m_npId, &jid, false);
		param.condition.type = ACTIVITY_DB_QUERY_NEWS;
		param.condition.ownerId = jid;
		param.arg = this;
		m_syncing = true;
		param.callback = OnSyncCallback;
		m_syncHandle.SyncActivity(&param);
	}

	/* 0x8102dc1e */
	static void OnSyncCallback(int result, bool changed, const paf::string *titleId,
				   const SceInt64 *syncedTime,
				   const ActivityDbSyncSummary *summary, void *userArg);

	/* 0x8102dc64 */
	static void OnSyncMainThread(void *userArg);

	paf::Plugin *m_plugin;
	PaProfileJumpHelper *m_jumpHelper;
	SceNpId m_npId;
	ActivityDbSyncHandle m_syncHandle;
	bool m_syncing;
};
typedef char PaSyncManagerSize[sizeof(PaSyncManager) == 52 ? 1 : -1];

/* ---------------- Visualizer & Dialog Subclasses (0x8102fee8..0x810316f0) ---------------- */

/* Helper shared by LV1 visualizer, status dialog, and comment visualizer (0x81030772 / 0x81031122) */
static inline __attribute__((always_inline)) void ExtractProfileJidFromRecord(
	const paf::intrusive_ptr<filelist::Live2Record> &record,
	int32_t jumpMode, paf::string &outJid, bool &outValid)
{
	outValid = false;
	if (record.get() == NULL)
		return;
	if (record->GetRecordKind() != filelist::LIVE2_RECORD_STATUS) {
		const filelist::Live2CommentRecord *commentRec =
			static_cast<const filelist::Live2CommentRecord *>(record.get());
		outJid = commentRec->m_comment.ownerId;
		outValid = true;
		return;
	}
	const filelist::Live2StatusRecord *statusRec =
		static_cast<const filelist::Live2StatusRecord *>(record.get());
	if (jumpMode == 2) {
		paf::string uri = statusRec->m_status.actionUrl;
		const char *key = "jid=";
		size_t keyLen = sce_paf_strlen(key);
		size_t pos = paf::string::npos;
		if (keyLen == 0) {
			pos = 0;
		} else {
			size_t remain = uri.size();
			if (remain != 0 && keyLen <= remain) {
				const char *base = uri.c_str();
				const char *scan = base;
				while (remain != 0) {
					const char *hit = sce_paf_strchr(scan, 'j');
					if (hit == NULL)
						break;
					if (sce_paf_strncmp(hit, key, keyLen) == 0) {
						pos = static_cast<size_t>(hit - base);
						break;
					}
					remain -= static_cast<size_t>(hit - scan) + 1;
					scan = hit + 1;
				}
			}
		}
		if (pos != paf::string::npos) {
			outJid = uri.substr(pos + sce_paf_strlen(key), paf::string::npos);
			outValid = true;
		}
		return;
	}
	if (jumpMode == 1)
		outJid = statusRec->m_status.ownerId;
	outValid = true;
}

/* 120B: contacts_pa_plugin Lv2 comment visualizer subclass (0x8108be98) */
class ContactsPaLv2CommentVisualizer : public filelist::Lv2CommentActivityVisualizer {
public:
	ContactsPaLv2CommentVisualizer(
		paf::ui::Widget *parent, paf::Plugin *plugin,
		paf::cache::CacheManager *cacheManager,
		paf::common::SharedPtr<filelist::Live2Iterator> iterator,
		SceInt64 cellId,
		const paf::intrusive_ptr<filelist::Live2Record> &parentRecord,
		paf::Plugin *paPlugin,
		paf::cache::CacheManager *paCacheManager,
		paf::ui::Widget *dialogParent)
		: filelist::Lv2CommentActivityVisualizer(
			  parent, plugin, cacheManager, iterator, cellId, parentRecord),
		  m_paPlugin(paPlugin),
		  m_paCacheManager(paCacheManager),
		  m_dialogParent(dialogParent)
	{
	}

	/* 0x81061e28 / 0x81061e44 */
	virtual ~ContactsPaLv2CommentVisualizer()
	{
	}

	/* 0x81031430 */
	virtual void LaunchAuthorProfile();

	/* 0x81031626 */
	static void OnCommentProfileJumpAnimEnd(int32_t type, paf::ui::Handler *self,
						paf::ui::Event *e, void *userData)
	{
		(void)type;
		(void)self;
		(void)e;
		ContactsPaLv2CommentVisualizer *vis =
			static_cast<ContactsPaLv2CommentVisualizer *>(userData);
		if (vis == NULL)
			return;
		paf::intrusive_ptr<filelist::Live2Record> rec = vis->m_record;
		paf::string jid;
		if (rec->GetRecordKind() == filelist::LIVE2_RECORD_STATUS) {
			jid = static_cast<const filelist::Live2StatusRecord *>(rec.get())
				      ->m_status.ownerId;
		} else {
			jid = static_cast<const filelist::Live2CommentRecord *>(rec.get())
				      ->m_comment.ownerId;
		}
		SceNpId targetNpId;
		SubPluginJidToNpId(&targetNpId, jid.c_str(), false);
		if (s_paSyncMgr != NULL && s_paSyncMgr->m_jumpHelper != NULL) {
			SceInt64 actId = (s_paApp != NULL) ? s_paApp->m_openDialogActivityId : 0;
			if (s_paSyncMgr->m_jumpHelper->LaunchProfile(&targetNpId, actId) == 0) {
				SubPluginDeleteBackButtonCallback(
					paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
			}
		}
	}

	paf::Plugin *m_paPlugin;
	paf::cache::CacheManager *m_paCacheManager;
	paf::ui::Widget *m_dialogParent;
};
typedef char ContactsPaLv2CommentVisualizerSize[sizeof(ContactsPaLv2CommentVisualizer) == 120 ? 1 : -1];

/* 32B: Factory for ContactsPaLv2CommentVisualizer (0x8108be80, CreateVisualizer = 0x81031310) */
class ContactsPaLv2CommentVisualizerFactory : public filelist::Lv2CommentVisualizerFactory {
public:
	ContactsPaLv2CommentVisualizerFactory(
		paf::Plugin *plugin, paf::cache::CacheManager *cacheManager,
		paf::ui::Widget *dialogParent,
		const paf::intrusive_ptr<filelist::Live2Record> &parentRecord)
		: filelist::Lv2CommentVisualizerFactory(plugin, cacheManager, parentRecord),
		  m_paPlugin(plugin),
		  m_paCacheManager(cacheManager),
		  m_dialogParent(dialogParent),
		  m_paParentRecord(parentRecord)
	{
	}

	/* 0x81061dac / 0x81061de8 */
	virtual ~ContactsPaLv2CommentVisualizerFactory()
	{
	}

	/* 0x81031310 */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		const paf::common::SharedPtr<filelist::Live2Iterator> &iterator,
		int index, SceInt64 cellId)
	{
		(void)index;
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
			new ContactsPaLv2CommentVisualizer(
				parent, m_paPlugin, m_paCacheManager, iterator, cellId,
				m_paParentRecord, m_paPlugin, m_paCacheManager, m_dialogParent));
	}

	paf::Plugin *m_paPlugin;
	paf::cache::CacheManager *m_paCacheManager;
	paf::ui::Widget *m_dialogParent;
	paf::intrusive_ptr<filelist::Live2Record> m_paParentRecord;
};
typedef char ContactsPaLv2CommentVisualizerFactorySize[sizeof(ContactsPaLv2CommentVisualizerFactory) == 32 ? 1 : -1];

/* 216B: contacts_pa_plugin ActivityStatusDialog subclass (0x8108be0c) */
class ContactsPaStatusDialog : public filelist::ActivityStatusDialog {
public:
	/* 0x81030aa0 */
	__attribute__((noinline)) ContactsPaStatusDialog(
		paf::ui::Widget *parent,
		ContactsPaLv1StatusVisualizer *ownerVis,
		paf::Plugin *plugin,
		paf::cache::CacheManager *cacheManager,
		const paf::intrusive_ptr<filelist::Live2Record> &targetRecord);

	/* 0x81030d08 / 0x81030d2c */
	virtual ~ContactsPaStatusDialog()
	{
	}

	/* 0x8103111e */
	virtual int GetVoteQueryType()
	{
		return 2;
	}

	/* 0x81030f60 */
	virtual void OnAvatarDecide()
	{
		m_jumpMode = 1;
		BeginProfileJump();
	}

	/* 0x81030f0e */
	virtual void OnStatusActionDecide()
	{
		paf::intrusive_ptr<filelist::Live2Record> keepRecord = m_targetRecord;
		if (reinterpret_cast<filelist::BaseActivityVisualizer *>(m_ownerVis)
			    ->GetCategory() == filelist::ACTIVITY_URI_CATEGORY_PROFILE) {
			m_jumpMode = 2;
			BeginProfileJump();
		} else {
			filelist::ActivityStatusDialog::OnStatusActionDecide();
		}
	}

	/* 0x81030a7c */
	virtual void OnPopupMenuOpened()
	{
		paf::ui::Widget *backBtn = SubPluginGetBackButton();
		if (backBtn != NULL)
			ScePafWidget_164BFFA5(backBtn, 32u);
	}

	/* 0x81030a8e */
	virtual void OnPopupMenuClosed()
	{
		paf::ui::Widget *backBtn = SubPluginGetBackButton();
		if (backBtn != NULL)
			ScePafWidget_21125870(backBtn, 32u);
	}

	/* 0x81030f6e */
	virtual float GetDialogHeight()
	{
		return 480.0f;
	}

	/* 0x81030f7a */
	virtual float GetDialogCenterY()
	{
		return 176.0f;
	}

	/* 0x81030f86 */
	virtual float GetListViewHeight()
	{
		return 372.0f;
	}

	/* 0x81030f92 */
	virtual bool UseWideCommentBox()
	{
		return true;
	}

	/* 0x81030f96 */
	virtual bool HasBackButton()
	{
		return false;
	}

	/* 0x81031082 */
	virtual const paf::IDParam &GetOptionButtonTemplateId()
	{
		static paf::IDParam s_optionTemplateId(kPaRcoOptionBtnTemplate);
		return s_optionTemplateId;
	}

	/* 0x81030fe6 */
	virtual const paf::IDParam &GetOptionButtonId()
	{
		static paf::IDParam s_optionBtnId(kPaRcoOptionBtnId);
		return s_optionBtnId;
	}

	/* 0x81030f9a */
	virtual void OnDialogOpened();

	/* 0x81030fbc */
	virtual void OnDialogClosed();

	/* 0x81030d54 */
	__attribute__((noinline)) void BeginProfileJump();

	/* 0x81030fd8 */
	static void OnDialogBackButton(int32_t type, paf::ui::Handler *self,
				       paf::ui::Event *e, void *userData)
	{
		(void)type;
		(void)self;
		(void)e;
		ContactsPaStatusDialog *dialog = static_cast<ContactsPaStatusDialog *>(userData);
		if (dialog != NULL)
			dialog->OnBackButtonDecide();
	}

	/* 0x81031122 */
	static void OnProfileJumpAnimEnd(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *e, void *userData)
	{
		(void)type;
		(void)self;
		(void)e;
		ContactsPaStatusDialog *dialog = static_cast<ContactsPaStatusDialog *>(userData);
		if (dialog == NULL)
			return;
		paf::intrusive_ptr<filelist::Live2Record> rec = dialog->m_targetRecord;
		paf::string jid;
		bool valid = false;
		ExtractProfileJidFromRecord(rec, dialog->m_jumpMode, jid, valid);
		if (!valid)
			return;
		SceNpId targetNpId;
		SubPluginJidToNpId(&targetNpId, jid.c_str(), false);
		if (s_paSyncMgr != NULL && s_paSyncMgr->m_jumpHelper != NULL) {
			SceInt64 actId = (s_paApp != NULL) ? s_paApp->m_openDialogActivityId : 0;
			if (s_paSyncMgr->m_jumpHelper->LaunchProfile(&targetNpId, actId) == 0) {
				SubPluginDeleteBackButtonCallback(
					paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
			}
		}
	}

	paf::Plugin *m_paPlugin;
	paf::cache::CacheManager *m_paCacheManager;
	ContactsPaLv1StatusVisualizer *m_ownerVis;
	paf::ui::Widget *m_dialogParent;
	int32_t m_jumpMode;
	paf::intrusive_ptr<filelist::Live2Record> m_targetRecord;
};

/* 136B: contacts_pa_plugin Lv1 status card visualizer subclass (0x8108bd84) */
class ContactsPaLv1StatusVisualizer : public filelist::Lv1StatusActivityVisualizer {
public:
	/* 0x8102ffc0 */
	__attribute__((noinline)) ContactsPaLv1StatusVisualizer(
		paf::ui::Widget *parent, paf::Plugin *plugin,
		paf::cache::CacheManager *cacheManager,
		paf::common::SharedPtr<filelist::Live2Iterator> iterator,
		SceInt64 cellId)
		: filelist::Lv1StatusActivityVisualizer(
			  parent, plugin, cacheManager, iterator, cellId),
		  m_paPlugin(plugin),
		  m_paCacheManager(cacheManager),
		  m_isMyActivity(false),
		  m_paContext(NULL),
		  m_jumpMode(0),
		  m_pendingOpenDetail(false)
	{
	}

	/* 0x810300b0 / 0x810300cc */
	virtual ~ContactsPaLv1StatusVisualizer()
	{
	}

	/* 0x8103094c */
	virtual void OnRecordUpdated()
	{
		filelist::Lv1StatusActivityVisualizer::OnRecordUpdated();
		if (!m_pendingOpenDetail)
			return;
		m_pendingOpenDetail = false;
		if (m_listItem == NULL)
			return;
		paf::ui::ListView *listView = m_listItem->GetListView();
		if (listView == NULL || listView->m_parent == NULL)
			return;
		if (m_paPlugin == NULL || m_paCacheManager == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> visRef =
			paf::ui::filelist::GetVisualizer(m_listItem);
		if (visRef.get() == NULL)
			return;
		paf::intrusive_ptr<filelist::Live2Record> rec = m_record;
		if (rec->GetRecordKind() == filelist::LIVE2_RECORD_STATUS) {
			SubPluginDeleteBackButtonCallback(
				paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
			paf::ui::Widget *dialogParent = m_listItem->GetListView()->m_parent;
			ContactsPaStatusDialog *dialog = new ContactsPaStatusDialog(
				dialogParent, this, m_paPlugin, m_paCacheManager, rec);
			dialog->Open(m_listItem);
			ScePafWidget_AC0C81D5(m_listItem->GetListView()->m_parent, 0.0f);
		}
	}

	/* 0x81030286 */
	virtual void LaunchAuthorProfile()
	{
		paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(m_listItem);
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> visRef =
			paf::ui::filelist::GetVisualizer(item);
		ContactsPaLv1StatusVisualizer *vis =
			static_cast<ContactsPaLv1StatusVisualizer *>(visRef.get());
		if (vis != NULL) {
			vis->m_jumpMode = 1;
			vis->BeginProfileJump();
		}
	}

	/* 0x81030238 */
	virtual void OnActionIconDecide(int eventId, paf::ui::Handler *handler,
					paf::ui::Event *event)
	{
		paf::intrusive_ptr<filelist::Live2Record> keepRecord = m_record;
		if (GetCategory() == filelist::ACTIVITY_URI_CATEGORY_PROFILE) {
			m_jumpMode = 2;
			BeginProfileJump();
		} else {
			filelist::Lv1StatusActivityVisualizer::OnActionIconDecide(
				eventId, handler, event);
		}
	}

	/* 0x810302ce */
	virtual void OnPanelDecide(int eventId, paf::ui::Handler *handler, paf::ui::Event *event)
	{
		(void)eventId;
		(void)event;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> visRef =
			paf::ui::filelist::GetVisualizer(item);
		if (visRef.get() == NULL)
			return;
		ContactsPaLv1StatusVisualizer *vis =
			static_cast<ContactsPaLv1StatusVisualizer *>(visRef.get());
		paf::intrusive_ptr<filelist::Live2Record> rec = vis->m_record;
		if (rec->GetRecordKind() == filelist::LIVE2_RECORD_STATUS) {
			SubPluginDeleteBackButtonCallback(
				paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		}
		if (m_listItem == NULL)
			return;
		paf::ui::ListView *listView = m_listItem->GetListView();
		if (listView == NULL || listView->m_parent == NULL)
			return;
		if (m_paPlugin == NULL || m_paCacheManager == NULL || rec.get() == NULL)
			return;
		paf::ui::Widget *dialogParent = m_listItem->GetListView()->m_parent;
		ContactsPaStatusDialog *dialog = new ContactsPaStatusDialog(
			dialogParent, this, m_paPlugin, m_paCacheManager, rec);
		dialog->Open(m_listItem);
		ScePafWidget_AC0C81D5(m_listItem->GetListView()->m_parent, 0.0f);
	}

	/* 0x810300ec */
	__attribute__((noinline)) void BeginProfileJump();

	/* 0x8103045a */
	__attribute__((noinline)) static void RestoreListAfterDialog();

	/* 0x810305aa */
	__attribute__((noinline)) static void HideListForDialog();

	/* 0x810306d8 */
	__attribute__((noinline)) void MarkAutoOpenDetail(
		const paf::intrusive_ptr<filelist::Live2Record> &record)
	{
		if (record->GetRecordKind() == filelist::LIVE2_RECORD_STATUS) {
			SubPluginDeleteBackButtonCallback(
				paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		}
		if (m_listItem == NULL)
			return;
		paf::ui::ListView *listView = m_listItem->GetListView();
		if (listView == NULL || listView->m_parent == NULL)
			return;
		if (m_paPlugin == NULL || m_paCacheManager == NULL || record.get() == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> visRef =
			paf::ui::filelist::GetVisualizer(m_listItem);
		if (visRef.get() != NULL) {
			paf::intrusive_ptr<filelist::Live2Record> keepRecord = m_record;
			m_pendingOpenDetail = true;
		}
	}

	/* 0x81030772 */
	static void OnProfileJumpAnimEnd(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *e, void *userData)
	{
		(void)type;
		(void)self;
		(void)e;
		ContactsPaLv1StatusVisualizer *vis =
			static_cast<ContactsPaLv1StatusVisualizer *>(userData);
		if (vis == NULL)
			return;
		paf::intrusive_ptr<filelist::Live2Record> rec = vis->m_record;
		paf::string jid;
		bool valid = false;
		ExtractProfileJidFromRecord(rec, vis->m_jumpMode, jid, valid);
		if (!valid)
			return;
		SceNpId targetNpId;
		SubPluginJidToNpId(&targetNpId, jid.c_str(), false);
		if (s_paSyncMgr != NULL && s_paSyncMgr->m_jumpHelper != NULL) {
			if (s_paSyncMgr->m_jumpHelper->LaunchProfile(&targetNpId, 0) == 0) {
				SubPluginDeleteBackButtonCallback(
					paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
			}
		}
	}

	paf::Plugin *m_paPlugin;
	paf::cache::CacheManager *m_paCacheManager;
	bool m_isMyActivity;
	void *m_paContext;
	int32_t m_jumpMode;
	bool m_pendingOpenDetail;
};
typedef char ContactsPaLv1StatusVisualizerSize[sizeof(ContactsPaLv1StatusVisualizer) == 136 ? 1 : -1];

/* 0x81030aa0 */
ContactsPaStatusDialog::ContactsPaStatusDialog(
	paf::ui::Widget *parent,
	ContactsPaLv1StatusVisualizer *ownerVis,
	paf::Plugin *plugin,
	paf::cache::CacheManager *cacheManager,
	const paf::intrusive_ptr<filelist::Live2Record> &targetRecord)
	: filelist::ActivityStatusDialog(
		  parent, plugin, cacheManager, ownerVis->m_record,
		  ownerVis->GetDisplayMode(), ownerVis->GetAccessorProxy(),
		  paf::common::SharedPtr<filelist::Live2VisualizerFactory>(
			  new ContactsPaLv2CommentVisualizerFactory(
				  plugin, cacheManager, parent, ownerVis->m_record))),
	  m_paPlugin(plugin),
	  m_paCacheManager(cacheManager),
	  m_ownerVis(ownerVis),
	  m_dialogParent(parent),
	  m_jumpMode(0),
	  m_targetRecord(targetRecord)
{
	if (s_paApp != NULL && m_targetRecord->GetRecordKind() == filelist::LIVE2_RECORD_STATUS) {
		s_paApp->m_openDialogActivityId =
			static_cast<const filelist::Live2StatusRecord *>(m_targetRecord.get())
				->m_status.rowid;
	}
}

/* 0x81030f9a */
void ContactsPaStatusDialog::OnDialogOpened()
{
	ContactsPaLv1StatusVisualizer::HideListForDialog();
	SubPluginSetBackButtonCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
				       OnDialogBackButton, this);
}

/* 0x81030fbc */
void ContactsPaStatusDialog::OnDialogClosed()
{
	SubPluginDeleteBackButtonCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
	ContactsPaLv1StatusVisualizer::RestoreListAfterDialog();
}

/* 28B: Factory for ContactsPaLv1StatusVisualizer (0x8108bd6c, CreateVisualizer = 0x8102fee8) */
class ContactsPaLv1StatusVisualizerFactory : public filelist::Lv1StatusVisualizerFactory {
public:
	ContactsPaLv1StatusVisualizerFactory(paf::Plugin *plugin,
					     paf::cache::CacheManager *cacheManager)
		: filelist::Lv1StatusVisualizerFactory(plugin, cacheManager),
		  m_lastIterator(),
		  m_paPlugin(plugin),
		  m_paCacheManager(cacheManager)
	{
	}

	/* 0x81061c54 / 0x81061cc4 */
	virtual ~ContactsPaLv1StatusVisualizerFactory()
	{
	}

	/* 0x8102fee8 */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		const paf::common::SharedPtr<filelist::Live2Iterator> &iterator,
		int index, SceInt64 cellId)
	{
		(void)index;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
			new ContactsPaLv1StatusVisualizer(
				parent, m_paPlugin, m_paCacheManager, iterator, cellId));
		m_lastIterator = iterator;
		return vis;
	}

	paf::common::SharedPtr<filelist::Live2Iterator> m_lastIterator;
	paf::Plugin *m_paPlugin;
	paf::cache::CacheManager *m_paCacheManager;
};
typedef char ContactsPaLv1StatusVisualizerFactorySize[sizeof(ContactsPaLv1StatusVisualizerFactory) == 28 ? 1 : -1];

/* ---------------- PaListView (0x8102e0f0..0x8102fee8) ---------------- */

/* 408B: Activity FileList view & async job manager */
class PaListView {
public:
	/* 0x8102e0f0 */
	__attribute__((noinline)) PaListView(paf::Plugin *plugin, paf::ui::Widget *rootWidget)
		: m_plugin(plugin),
		  m_rootWidget(rootWidget),
		  m_fileList(NULL),
		  m_title(),
		  m_itemCount(-1),
		  m_jobSlots(),
		  m_emptyStateReady(false),
		  m_syncDone(false),
		  m_isSelf(false),
		  m_cellSource(NULL),
		  m_visFactory(NULL),
		  m_pendingActivityId(0)
	{
		sce_paf_memset(&m_meInfo, 0, sizeof(m_meInfo));
	}

	/* 0x8102e13c */
	__attribute__((noinline)) ~PaListView()
	{
	}

	/* 0x8102e168 */
	__attribute__((noinline)) SceInt32 Init()
	{
		return 0;
	}

	/* 0x8102e16c */
	__attribute__((noinline)) SceInt32 Term()
	{
		return 0;
	}

	/* 0x8102e170 */
	__attribute__((noinline)) void Start()
	{
		SceNpId targetNpId;
		s_paSyncMgr->GetNpId(&targetNpId);
		m_jobSlots.SetRemovedFunction(OnJobRemoved, this);

		paf::job::JobQueue *queue = s_paJobQueueHolder->m_queue;
		JobGetActivityPrivacyLevel *privacyJob = new JobGetActivityPrivacyLevel();
		paf::common::SharedPtr<paf::job::JobItem> jobRef(privacyJob);
		if (jobRef.get() != NULL) {
			sce_paf_memcpy(&privacyJob->m_npId, &targetNpId, sizeof(targetNpId));
			m_jobSlots.Enqueue(0u, queue, jobRef);
		}
	}

	/* 0x8102e2c2 */
	__attribute__((noinline)) void SetupListView();

	/* 0x8102eb2e */
	__attribute__((noinline)) void CancelJobs()
	{
		if (m_jobSlots.Contains(0u)) {
			paf::common::SharedPtr<paf::job::JobItem> item = m_jobSlots.Get(0u);
			if (item.get() != NULL)
				item->Cancel();
		}
		SubPluginUnregisterClockCallback(OnClockChanged, this);
	}

	/* 0x8102ebd6 */
	__attribute__((noinline)) void PlayTransition(int32_t mode, paf::ui::Widget *headerWidget,
						      paf::ui::Widget *listWidget,
						      paf::ui::Widget *pageWidget,
						      paf::ui::HandlerCB finishCb, void *finishArg)
	{
		paf::ui::Scene *scene = NULL;
		if (listWidget != NULL)
			scene = listWidget->m_scene;
		else if (headerWidget != NULL)
			scene = headerWidget->m_scene;

		float animTime = 0.0f;
		switch (mode) {
		case 0:
			if (headerWidget != NULL) {
				animTime = ScePafCommon_6CF3A3C8(
					0.0f, headerWidget,
					static_cast<paf::common::transition::Type>(6), true, false);
			}
			if (listWidget != NULL) {
				animTime = ScePafCommon_6CF3A3C8(
					0.0f, listWidget,
					static_cast<paf::common::transition::Type>(22), true, false);
			}
			break;
		case 1:
			if (headerWidget != NULL) {
				animTime = ScePafCommon_6CF3A3C8(
					0.0f, headerWidget,
					static_cast<paf::common::transition::Type>(6), true, false);
			}
			if (listWidget != NULL) {
				animTime = ScePafCommon_B48C9BDC(
					0.0f, listWidget,
					static_cast<paf::common::transition::Type>(25), false, false);
			}
			break;
		case 2:
			if (headerWidget != NULL) {
				animTime = ScePafCommon_B48C9BDC(
					0.0f, headerWidget,
					static_cast<paf::common::transition::Type>(6), true, false);
			}
			if (listWidget != NULL) {
				animTime = ScePafCommon_6CF3A3C8(
					0.0f, listWidget,
					static_cast<paf::common::transition::Type>(25), true, false);
			}
			break;
		case 3:
			if (headerWidget != NULL) {
				animTime = ScePafCommon_B48C9BDC(
					0.0f, headerWidget,
					static_cast<paf::common::transition::Type>(6), true, false);
			}
			if (listWidget != NULL) {
				animTime = ScePafCommon_B48C9BDC(
					0.0f, listWidget,
					static_cast<paf::common::transition::Type>(22), false, false);
			}
			SubPluginDeleteBackButtonCallback(
				paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
			break;
		case 4:
			if (pageWidget != NULL) {
				animTime = ScePafCommon_B48C9BDC(
					0.0f, pageWidget,
					static_cast<paf::common::transition::Type>(15), false, false);
			}
			if (headerWidget != NULL) {
				animTime = ScePafCommon_B48C9BDC(
					0.0f, headerWidget,
					static_cast<paf::common::transition::Type>(15), false, false);
			}
			if (listWidget != NULL) {
				animTime = ScePafCommon_B48C9BDC(
					0.0f, listWidget,
					static_cast<paf::common::transition::Type>(15), false, false);
			}
			SubPluginDeleteBackButtonCallback(
				paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
			break;
		default:
			break;
		}

		if (scene != NULL && finishCb != NULL) {
			if (scene->m_map_t_listener.find(paf::ui::Handler::CB_TIMEOUT | 1) ==
			    scene->m_map_t_listener.end()) {
				scene->SetTimeoutEvent(1, animTime, finishCb, finishArg);
			}
		}
		ScePafMisc_CAABF0B0(127u, animTime);
	}

	/* 0x8102edc8 */
	__attribute__((noinline)) void RefreshAfterSync()
	{
		if (m_cellSource != NULL) {
			m_cellSource->RequestRefresh(2);
			m_emptyStateReady = true;
		}
	}

	/* 0x8102ede0 */
	__attribute__((noinline)) void UpdateEmptyMessage()
	{
		if (m_plugin == NULL || m_fileList == NULL)
			return;
		paf::IDParam emptyId(kPaRcoEmptyText);
		paf::ui::Widget *emptyText = m_fileList->FindChild(emptyId, 0);
		if (m_itemCount == 0) {
			if (emptyText == NULL) {
				paf::Plugin::TemplateOpenParam tplParam;
				paf::IDParam tplId(kPaRcoTemplateNoItem);
				m_plugin->TemplateOpen(m_fileList, tplId, tplParam);
				paf::IDParam findEmptyId(kPaRcoEmptyText);
				emptyText = m_fileList->FindChild(findEmptyId, 0);
				if (emptyText == NULL)
					return;
				if (m_rootWidget != NULL) {
					paf::IDParam closeId(kPaRcoCloseButton);
					paf::ui::Widget *closeBtn =
						m_rootWidget->FindChild(closeId, 0);
					paf::IDParam refreshId(kPaRcoRefreshButton);
					paf::ui::Widget *refreshBtn =
						m_rootWidget->FindChild(refreshId, 0);
					if (closeBtn != NULL && refreshBtn != NULL) {
						refreshBtn->SetFocus(NULL);
						refreshBtn->SetFocusDirectionWidget(2, closeBtn);
						closeBtn->SetFocusDirectionWidget(3, refreshBtn);
					}
				}
			}
			paf::IDParam strId(kPaRcoStrNoActivity);
			const wchar_t *msgRaw = m_plugin->GetString(strId);
			paf::wstring msg;
			if (msgRaw != NULL)
				msg.assign(msgRaw, sce_paf_wcslen(msgRaw));
			emptyText->SetString(msg);
			ShowWidgetImmediate(emptyText);
		} else if (m_itemCount > 0 && emptyText != NULL) {
			HideWidgetImmediate(emptyText);
		}
	}

	/* 0x8102f194 */
	__attribute__((noinline)) void OnCountChanged(int count)
	{
		m_itemCount = count;
		if (!m_syncDone)
			return;
		if (count > 0 && m_pendingActivityId > 0) {
			if (m_visFactory == NULL || m_visFactory->m_lastIterator.get() == NULL)
				return;
			filelist::Live2Iterator *iter = m_visFactory->m_lastIterator.get();
			int total = iter->GetCount();
			bool found = false;
			for (int idx = 0; idx < total; ++idx) {
				SceInt64 cellId = iter->GetOrCreateCellId(idx);
				paf::intrusive_ptr<filelist::Live2Record> rec =
					iter->GetRecordByCellId(cellId);
				if (rec.get() == NULL)
					return;
				if (rec->GetRecordKind() == filelist::LIVE2_RECORD_STATUS &&
				    static_cast<const filelist::Live2StatusRecord *>(rec.get())
						    ->m_status.rowid == m_pendingActivityId) {
					m_pendingActivityId = 0;
					if (m_fileList != NULL) {
						m_fileList->SetFocus(
							0, idx,
							paf::ui::ListView::FOCUS_ALIGN_TYPE_CENTER,
							NULL);
						paf::ui::ListItem *item =
							m_fileList->GetListItem(0, idx);
						if (item != NULL) {
							paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
								paf::ui::filelist::GetVisualizer(item);
							if (vis.get() != NULL) {
								static_cast<ContactsPaLv1StatusVisualizer *>(
									vis.get())
									->MarkAutoOpenDetail(rec);
								found = true;
							}
						}
					}
					break;
				}
			}
			if (!found)
				ShowWidgetImmediate(m_fileList);
		}
		if (m_emptyStateReady)
			UpdateEmptyMessage();
		m_emptyStateReady = true;
	}

	/* 0x8102f34e */
	static void OnCountChangedStatic(int count, int userdata)
	{
		PaListView *view = reinterpret_cast<PaListView *>(userdata);
		if (view != NULL)
			view->OnCountChanged(count);
	}

	/* 0x8102fd44 */
	static void OnTitleTextReady(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData)
	{
		(void)type;
		(void)e;
		(void)userData;
		paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);
		if (text == NULL)
			return;
		if (text->GetSize(0)->extract_x() > 820.0f) {
			scePafWidgetSetFontSize(text, 28.0f, paf::graph::TextStyleAttribute_Point,
						0, 0);
		}
		ShowWidgetImmediate(text);
	}

	/* 0x8102fdbc */
	static int32_t OnClockChanged(int32_t eventCode, void *userData)
	{
		(void)eventCode;
		PaListView *view = static_cast<PaListView *>(userData);
		if (view == NULL)
			return -1;
		paf::ui::TextBoxEditListener *editListener = paf::ui::wutil::GetEditListener();
		if (editListener != NULL && editListener->GetTextBox() != NULL)
			editListener->GetTextBox()->EndEdit();

		paf::job::JobQueue *queue = s_paJobQueueHolder->m_queue;
		paf::common::SharedPtr<paf::job::JobItem> meJob(new JobGetMeInfo(false));
		if (meJob.get() != NULL)
			view->m_jobSlots.Enqueue(1u, queue, meJob);
		return 0;
	}

	/* 0x8102f35e */
	static void OnJobRemoved(uint32_t slotIndex,
				 paf::common::SharedPtr<paf::job::JobItem> job,
				 void *userdata)
	{
		PaListView *view = static_cast<PaListView *>(userdata);
		if (view == NULL)
			return;
		if (slotIndex == 0u) {
			JobGetActivityPrivacyLevel *privacyJob =
				static_cast<JobGetActivityPrivacyLevel *>(job.get());
			if (privacyJob != NULL) {
				if (privacyJob->IsCanceled())
					return;
				SceInt32 privacyLevel = privacyJob->m_privacyLevel;
				paf::Plugin *plugin = view->m_plugin;
				paf::IDParam titleId(kPaRcoTitleText);
				paf::ui::Widget *titleText =
					view->m_rootWidget->FindChild(titleId, 0);
				if (titleText != NULL) {
					HideWidgetImmediate(titleText);
					if (privacyJob->m_isSelf) {
						paf::IDParam selfStrId(kPaRcoStrTitleSelf);
						const wchar_t *raw = plugin->GetString(selfStrId);
						paf::wstring text;
						if (raw != NULL)
							text.assign(raw, sce_paf_wcslen(raw));
						titleText->SetString(text);
					} else {
						SceNpId npId;
						s_paSyncMgr->GetNpId(&npId);
						paf::string idUtf8;
						idUtf8.assign(npId.handle.data,
							      sce_paf_strlen(npId.handle.data));
						paf::common::String conv(idUtf8);
						paf::wstring idWide = conv.GetWString();
						paf::IDParam fmtId(kPaRcoStrTitleOtherFmt);
						const wchar_t *fmt = plugin->GetString(fmtId);
						paf::wstring formatted =
							shellFormatText(fmt, idWide.c_str());
						titleText->SetString(formatted);
					}
					titleText->AddEventListener(
						paf::ui::Handler::CB_STATE_READY,
						new paf::ui::EventCBListener(OnTitleTextReady, NULL),
						true);
				}

				paf::IDParam subTitleId(kPaRcoSubTitleText);
				paf::ui::Widget *subTitle =
					view->m_rootWidget->FindChild(subTitleId, 0);
				if (subTitle != NULL) {
					if (privacyJob->m_isSelf) {
						paf::IDParam subStrId(kPaRcoStrSubTitleSelf);
						const wchar_t *raw = plugin->GetString(subStrId);
						paf::wstring text;
						if (raw != NULL)
							text.assign(raw, sce_paf_wcslen(raw));
						subTitle->SetString(text);
					} else {
						paf::wstring empty;
						subTitle->SetString(empty);
					}
				}

				paf::wstring privacyStr;
				SceUInt32 privacyHash = kPaRcoStrPrivacyDefault;
				switch (privacyLevel) {
				case 99:
					privacyHash = kPaRcoStrPrivacyNone;
					break;
				case 20:
					privacyHash = kPaRcoStrPrivacyClose;
					break;
				case 10:
					privacyHash = kPaRcoStrPrivacyFriends;
					break;
				case 1:
					privacyHash = kPaRcoStrPrivacyAll;
					break;
				default:
					privacyHash = kPaRcoStrPrivacyDefault;
					break;
				}
				{
					paf::IDParam privId(privacyHash);
					const wchar_t *raw = plugin->GetString(privId);
					if (raw != NULL)
						privacyStr.assign(raw, sce_paf_wcslen(raw));
				}

				paf::IDParam privWidgetId(kPaRcoPrivacyText);
				paf::ui::Widget *privText =
					view->m_rootWidget->FindChild(privWidgetId, 0);
				if (privText != NULL) {
					if (!privacyJob->m_isSelf)
						privacyStr.assign(static_cast<const wchar_t *>(NULL),
								  0u);
					privText->SetString(privacyStr);
				}
			}

			view->m_isSelf = privacyJob->m_isSelf;
			paf::job::JobQueue *queue = s_paJobQueueHolder->m_queue;
			paf::common::SharedPtr<paf::job::JobItem> meJob(new JobGetMeInfo(true));
			if (meJob.get() != NULL)
				view->m_jobSlots.Enqueue(1u, queue, meJob);
		} else if (slotIndex == 1u) {
			JobGetMeInfo *meJob = static_cast<JobGetMeInfo *>(job.get());
			if (meJob == NULL || meJob->IsCanceled())
				return;
			if (meJob->m_isInitial) {
				sce_paf_memcpy(&view->m_meInfo, &meJob->m_meInfo,
					       sizeof(view->m_meInfo));
				view->SetupListView();
			} else if (sce_paf_strncmp(meJob->m_meInfo.m_panelUrl,
						   view->m_meInfo.m_panelUrl, 0x80u) != 0 ||
				   sce_paf_strncmp(meJob->m_meInfo.m_avatarUrl.data,
						   view->m_meInfo.m_avatarUrl.data, 0x7Fu) != 0) {
				sce_paf_memcpy(&view->m_meInfo, &meJob->m_meInfo,
					       sizeof(view->m_meInfo));
				if (view->m_isSelf) {
					SceUInt32 colorVal = kPaDefaultPanelColor;
					if (meJob->m_meInfo.m_panelType == 1u ||
					    meJob->m_meInfo.m_panelType == 2u) {
						colorVal = meJob->m_meInfo.m_panelBgColor;
					}
					paf::math::v4 bgColor(
						static_cast<float>((colorVal >> 24) & 0xFFu) / 255.0f,
						static_cast<float>((colorVal >> 16) & 0xFFu) / 255.0f,
						static_cast<float>((colorVal >> 8) & 0xFFu) / 255.0f,
						static_cast<float>(colorVal & 0xFFu) / 255.0f);
					SubPluginSetBackground(&bgColor, meJob->m_meInfo.m_panelUrl);
				}
				activityUiEnqueueCacheInfoJob();
			}
		}
	}

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_rootWidget;
	paf::ui::FileList *m_fileList;
	paf::wstring m_title;
	int32_t m_itemCount;
	paf::common::JobSlots m_jobSlots;
	bool m_emptyStateReady;
	bool m_syncDone;
	PaCachedMeInfo m_meInfo;
	bool m_isSelf;
	filelist::Live2CellSource *m_cellSource;
	ContactsPaLv1StatusVisualizerFactory *m_visFactory;
	SceInt64 m_pendingActivityId;
};
typedef char PaListViewSize[sizeof(PaListView) == 408 ? 1 : -1];

/* ---------------- PaListController (0x8102dca4..0x8102ddba) ---------------- */

/* 8B: Singleton wrapper owning PaListView */
class PaListController {
public:
	/* 0x8102dca4 */
	__attribute__((noinline)) static void Create(paf::Plugin *plugin)
	{
		if (s_paListCtrl == NULL) {
			PaListController *ctrl = new PaListController();
			if (ctrl != NULL) {
				ctrl->m_plugin = plugin;
				ctrl->m_view = NULL;
			}
			s_paListCtrl = ctrl;
		}
	}

	/* 0x8102dcd4 */
	__attribute__((noinline)) paf::ui::FileList *GetFileList() const
	{
		return (m_view != NULL) ? m_view->m_fileList : NULL;
	}

	/* 0x8102dce0 */
	__attribute__((noinline)) void CloseView()
	{
		if (m_view != NULL) {
			filelist::activityUiTermFileList(m_view->m_fileList);
			m_view->CancelJobs();
			m_view->Term();
			delete m_view;
			m_view = NULL;
		}
	}

	/* 0x8102dd0c */
	__attribute__((noinline)) static void Destroy()
	{
		PaListController *ctrl = s_paListCtrl;
		if (ctrl != NULL) {
			if (ctrl->m_view != NULL) {
				filelist::activityUiTermFileList(ctrl->m_view->m_fileList);
				ctrl->m_view->CancelJobs();
				ctrl->m_view->Term();
				delete ctrl->m_view;
				ctrl->m_view = NULL;
				ctrl = s_paListCtrl;
			}
			delete ctrl;
			s_paListCtrl = NULL;
		}
	}

	/* 0x8102dd64 */
	__attribute__((noinline)) void OpenView(paf::ui::Widget *rootWidget)
	{
		if (rootWidget == NULL || m_plugin == NULL)
			return;
		m_view = new PaListView(m_plugin, rootWidget);
		if (m_view != NULL) {
			m_view->Init();
			m_view->Start();
		}
	}

	/* 0x8102dd9a */
	__attribute__((noinline)) void PlayTransition(int32_t mode, paf::ui::Widget *headerWidget,
						      paf::ui::Widget *listWidget,
						      paf::ui::Widget *pageWidget,
						      paf::ui::HandlerCB finishCb, void *finishArg)
	{
		if (m_view != NULL) {
			m_view->PlayTransition(mode, headerWidget, listWidget, pageWidget,
					       finishCb, finishArg);
		}
	}

	/* 0x8102ddba */
	__attribute__((noinline)) paf::ui::Widget *GetRootWidget() const
	{
		return (m_view != NULL) ? m_view->m_rootWidget : NULL;
	}

	paf::Plugin *m_plugin;
	PaListView *m_view;
};

/* ---------------- Out-of-line method definitions tying controllers together ---------------- */

/* 0x8102e2c2 */
void PaListView::SetupListView()
{
	if (m_plugin == NULL)
		return;

	activityUiEnqueueCacheInfoJob();

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());
	ContactsPaLv1StatusVisualizerFactory *visFactoryRaw =
		new ContactsPaLv1StatusVisualizerFactory(
			m_plugin, FriendsImageCacheManager::GetCacheManager());
	m_visFactory = visFactoryRaw;
	paf::common::SharedPtr<filelist::Live2VisualizerFactory> visFactory(visFactoryRaw);
	if (visFactory.get() == NULL)
		return;

	filelist::Live2StatusAccessorFactory *accFactoryRaw =
		new filelist::Live2StatusAccessorFactory(128);
	paf::common::SharedPtr<filelist::Live2AccessorFactory> accFactory(accFactoryRaw);
	if (accFactory.get() == NULL)
		return;

	s_paSyncMgr->BuildQueryCondition(&accFactoryRaw->m_condition);
	paf::intrusive_ptr<filelist::Live2CellSource> cellSource(
		new filelist::Live2CellSource(visFactory, accFactory));
	if (cellSource.get() == NULL)
		return;

	m_cellSource = cellSource.get();
	cellSource->SetRefreshMode(2);
	cellSource->SetCountCallback(OnCountChangedStatic, reinterpret_cast<int>(this));

	paf::ui::filelist::SegmentListAccessor::OptionParam segOpt;
	segOpt.m_layout_type = paf::ui::ListView::LAYOUT_TYPE_LIST;
	segOpt.m_header = NULL;
	segSource->InsertSegment(
		0, paf::intrusive_ptr<paf::ui::filelist::CellSource>(cellSource.get()), segOpt);

	paf::IDParam listId("palist_name");
	paf::IDParam emptyStyleId;
	m_fileList = static_cast<paf::ui::FileList *>(
		m_plugin->CreateWidget(m_rootWidget, "file_list", listId, emptyStyleId));
	if (m_fileList != NULL) {
		m_fileList->SetAlign(m_fileList->m_align_x, 2u, m_fileList->m_align_z, NULL);
		paf::math::v4 pos(0.0f, 176.0f, 0.0f, 0.0f);
		m_fileList->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		paf::math::v4 sz(960.0f, 448.0f, 0.0f, 0.0f);
		m_fileList->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		paf::math::v2 margin(384.0f, 384.0f);
		m_fileList->SetGenerateMargin(margin);
		paf::math::v4 col(0.0f, 0.0f, 0.0f, 0.0f);
		m_fileList->SetColor(col, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		m_fileList->SetSegmentSource(
			paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSource.get()));
		filelist::activityUiInitFileList(m_fileList);
	}

	if (s_paApp != NULL)
		m_pendingActivityId = s_paApp->m_targetActivityId;
	if (m_pendingActivityId != 0)
		HideWidgetImmediate(m_fileList);

	s_paSyncMgr->StartSync();

	paf::IDParam closeId(kPaRcoCloseButton);
	paf::ui::Widget *closeBtn = m_rootWidget->FindChild(closeId, 0);
	if (closeBtn != NULL)
		closeBtn->SetForward(m_fileList);

	paf::IDParam refreshId(kPaRcoRefreshButton);
	paf::ui::Widget *refreshBtn = m_rootWidget->FindChild(refreshId, 0);
	if (refreshBtn != NULL)
		refreshBtn->SetForward(m_fileList);

	if (s_paApp != NULL)
		PaAppController::SetupBackButton();

	paf::IDParam headerId(kPaRcoHeaderGroup);
	paf::ui::Widget *header = m_rootWidget->FindChild(headerId, 0);
	if (header != NULL) {
		ShowWidgetImmediate(header);
		if (s_paApp->m_enterAnimMode == 1) {
			s_paListCtrl->PlayTransition(0, header, s_paListCtrl->GetFileList(),
						     NULL, NULL, NULL);
		} else if (s_paApp->m_enterAnimMode == 2) {
			s_paListCtrl->PlayTransition(1, header, s_paListCtrl->GetFileList(),
						     NULL, NULL, NULL);
		}
		s_paApp->m_enterAnimMode = 0;
		SubPluginRegisterClockCallback(OnClockChanged, this);
		s_paApp->m_initializing = false;
	}
}

/* 0x8102cbcc */
void PaAppController::Destroy()
{
	if (s_paApp != NULL) {
		if (s_paListCtrl != NULL)
			PaListController::Destroy();
		PaPageManager::Destroy();
		delete s_paApp;
		s_paApp = NULL;
	}
}

/* 0x8102cc2a */
SceInt32 PaAppController::Open(const PaOpenParam &param, PaAppEventCallback cb, void *cbArg)
{
	m_param.m_userTag = param.m_userTag;
	m_param.m_title = param.m_title;
	m_param.m_mode = param.m_mode;
	m_param.m_flags = param.m_flags;
	m_param.m_npId = param.m_npId;
	m_eventCb = cb;
	m_eventArg = cbArg;
	if (s_paSyncMgr != NULL)
		s_paSyncMgr->SetNpId(&m_param.m_npId);
	if (s_paListCtrl == NULL)
		PaListController::Create(m_plugin);
	paf::IDParam pageId(kPaRcoPageMain);
	PaPageManager::Instance()->OpenPage(pageId);
	return 0;
}

/* 0x8102cd3e */
SceInt32 PaAppController::Close()
{
	if (m_plugin == NULL || s_paListCtrl == NULL)
		return -1;
	paf::IDParam pageId(kPaRcoPageMain);
	paf::ui::Scene *page = m_plugin->PageRoot(pageId);
	if (page == NULL)
		return -1;
	paf::IDParam refreshId(kPaRcoRefreshButton);
	paf::ui::Widget *refreshBtn = page->FindChild(refreshId, 0);
	HideWidgetImmediate(refreshBtn);
	s_paListCtrl->PlayTransition(4, NULL, NULL, page, OnCloseAnimEnd, NULL);
	SubPluginOnVisibleChanged(false);
	return 0;
}

/* 0x8102d1fc */
void PaAppController::OnBackButtonDecide(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	paf::IDParam pageId(kPaRcoPageMain);
	paf::ui::Scene *page = s_paApp->m_plugin->PageRoot(pageId);
	if (page == NULL)
		return;
	paf::IDParam headerId(kPaRcoHeaderGroup);
	paf::ui::Widget *header = page->FindChild(headerId, 0);
	if (header == NULL)
		return;
	paf::IDParam refreshId(kPaRcoRefreshButton);
	paf::ui::Widget *refreshBtn = page->FindChild(refreshId, 0);
	HideWidgetImmediate(refreshBtn);
	s_paListCtrl->PlayTransition(3, header, s_paListCtrl->GetFileList(), NULL,
				     OnBackAnimEnd, NULL);
}

/* 0x8102d5e0 */
void PaAppController::OnRefreshButtonDecide(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (!s_paApp->m_initializing && !s_paApp->m_refreshSpinning) {
		StartRefreshAnim();
		s_paSyncMgr->StartSync();
	}
}

/* 0x8102d610 */
void PaAppController::OnCloseAnimEnd(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (s_paListCtrl != NULL)
		s_paListCtrl->CloseView();
	paf::IDParam pageId(kPaRcoPageMain);
	PaPageManager::Instance()->ClosePage(pageId);
	if (s_paApp->m_eventCb != NULL)
		s_paApp->m_eventCb(3, 0, 0, s_paApp->m_eventArg);
	if (s_paListCtrl != NULL)
		PaListController::Destroy();
	PaPageManager::Instance()->CloseAllPages();
	SubPluginNotifyClose();
}

/* 0x8102d6e0 */
void PaAppController::OnBackAnimEnd(int32_t type, paf::ui::Handler *self,
				    paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (s_paListCtrl != NULL)
		s_paListCtrl->CloseView();
	paf::IDParam pageId(kPaRcoPageMain);
	PaPageManager::Instance()->ClosePage(pageId);
	if (s_paApp->m_eventCb != NULL)
		s_paApp->m_eventCb(2, 0, 0, s_paApp->m_eventArg);
	if (s_paListCtrl != NULL)
		PaListController::Destroy();
	PaPageManager::Instance()->CloseAllPages();
	SubPluginNotifyBack();
}

/* 0x8102da20 */
void PaSyncManager::Destroy()
{
	while (paf::thread::CallQueue::main_thread_callqueue.NumItems() != 0u)
		paf::thread::Sleep(20);
	PaSyncManager *mgr = s_paSyncMgr;
	if (mgr != NULL) {
		s_paSyncTerminating = true;
		mgr->m_syncHandle.Cancel();
		if (s_paListCtrl != NULL && s_paListCtrl->m_view != NULL) {
			s_paListCtrl->m_view->m_syncDone = false;
			mgr->m_syncing = false;
		}
		if (mgr->m_jumpHelper != NULL) {
			delete mgr->m_jumpHelper;
			mgr->m_jumpHelper = NULL;
		}
		delete mgr;
		s_paSyncMgr = NULL;
		s_paSyncTerminating = false;
	}
}

/* 0x8102dc1e */
void PaSyncManager::OnSyncCallback(int result, bool changed, const paf::string *titleId,
				   const SceInt64 *syncedTime,
				   const ActivityDbSyncSummary *summary, void *userArg)
{
	(void)result;
	(void)titleId;
	(void)syncedTime;
	(void)summary;
	(void)userArg;
	if (s_paSyncTerminating)
		return;
	if (s_paListCtrl != NULL && s_paListCtrl->m_view != NULL) {
		s_paListCtrl->m_view->m_syncDone = false;
		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			"PAListNoItem", OnSyncMainThread,
			reinterpret_cast<void *>(static_cast<uintptr_t>(changed ? 1u : 0u)));
	}
}

/* 0x8102dc64 */
void PaSyncManager::OnSyncMainThread(void *userArg)
{
	(void)userArg;
	if (s_paApp == NULL)
		return;
	PaAppController::StopRefreshAnim();
	s_paSyncMgr->m_syncing = false;
	if (s_paListCtrl != NULL && s_paListCtrl->m_view != NULL) {
		s_paListCtrl->m_view->m_syncDone = true;
		s_paListCtrl->m_view->RefreshAfterSync();
	}
}

/* 0x810300ec */
void ContactsPaLv1StatusVisualizer::BeginProfileJump()
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL || item->GetListView() == NULL || s_paSyncMgr == NULL)
		return;
	if (s_paSyncMgr->m_jumpHelper == NULL)
		return;
	if (s_paSyncMgr->m_jumpHelper->CheckCanPushOrShowError() != 0)
		return;
	paf::IDParam pageId(kPaRcoPageMain);
	paf::ui::Scene *page = m_paPlugin->PageRoot(pageId);
	if (page == NULL)
		return;
	paf::IDParam headerId(kPaRcoHeaderGroup);
	paf::ui::Widget *header = page->FindChild(headerId, 0);
	if (header != NULL) {
		s_paListCtrl->PlayTransition(2, header, item->GetListView(), NULL,
					     OnProfileJumpAnimEnd, this);
	}
}

/* 0x8103045a */
void ContactsPaLv1StatusVisualizer::RestoreListAfterDialog()
{
	paf::ui::FileList *fileList = s_paListCtrl->GetFileList();
	if (fileList != NULL) {
		ScePafWidget_A96A0B4A(fileList, -1);
		ShowWidgetImmediate(fileList);
	}
	if (s_paListCtrl != NULL) {
		if (s_paApp != NULL)
			PaAppController::SetupBackButton();
		paf::ui::Widget *root = s_paListCtrl->GetRootWidget();
		if (root != NULL) {
			paf::IDParam refreshId(kPaRcoRefreshButton);
			paf::ui::Widget *refreshBtn = root->FindChild(refreshId, 0);
			ShowWidgetImmediate(refreshBtn);
		}
	}
}

/* 0x810305aa */
void ContactsPaLv1StatusVisualizer::HideListForDialog()
{
	paf::ui::FileList *fileList = s_paListCtrl->GetFileList();
	if (fileList != NULL) {
		ScePafWidget_A96A0B4A(fileList, 1);
		HideWidgetImmediate(fileList);
	}
	paf::ui::Widget *root = s_paListCtrl->GetRootWidget();
	if (root != NULL) {
		paf::IDParam refreshId(kPaRcoRefreshButton);
		paf::ui::Widget *refreshBtn = root->FindChild(refreshId, 0);
		HideWidgetImmediate(refreshBtn);
	}
}

/* 0x81030d54 */
void ContactsPaStatusDialog::BeginProfileJump()
{
	if (s_paListCtrl->GetRootWidget() == NULL)
		return;
	paf::IDParam anchorId(kPaRcoDialogAnchor);
	paf::ui::Widget *anchor = m_dialogParent->FindChild(anchorId, 0);
	if (s_paSyncMgr == NULL || s_paSyncMgr->m_jumpHelper == NULL)
		return;
	if (s_paSyncMgr->m_jumpHelper->CheckCanPushOrShowError() != 0)
		return;
	paf::IDParam pageId(kPaRcoPageMain);
	paf::ui::Scene *page = m_paPlugin->PageRoot(pageId);
	if (page == NULL)
		return;
	paf::IDParam headerId(kPaRcoHeaderGroup);
	paf::ui::Widget *header = page->FindChild(headerId, 0);
	if (header != NULL) {
		s_paListCtrl->PlayTransition(2, header, anchor, NULL,
					     OnProfileJumpAnimEnd, this);
	}
}

/* 0x81031430 */
void ContactsPaLv2CommentVisualizer::LaunchAuthorProfile()
{
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(m_listItem);
	if (s_paListCtrl->GetRootWidget() == NULL)
		return;
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> visRef =
		paf::ui::filelist::GetVisualizer(item);
	ContactsPaLv2CommentVisualizer *vis =
		static_cast<ContactsPaLv2CommentVisualizer *>(visRef.get());
	if (vis == NULL)
		return;
	paf::IDParam anchorId(kPaRcoDialogAnchor);
	paf::ui::Widget *anchor = m_dialogParent->FindChild(anchorId, 0);
	if (s_paSyncMgr == NULL || s_paSyncMgr->m_jumpHelper == NULL)
		return;
	if (s_paSyncMgr->m_jumpHelper->CheckCanPushOrShowError() != 0)
		return;
	paf::IDParam pageId(kPaRcoPageMain);
	paf::ui::Scene *page = vis->m_paPlugin->PageRoot(pageId);
	if (page == NULL)
		return;
	paf::IDParam headerId(kPaRcoHeaderGroup);
	paf::ui::Widget *header = page->FindChild(headerId, 0);
	if (header != NULL) {
		s_paListCtrl->PlayTransition(2, header, anchor, NULL,
					     OnCommentProfileJumpAnimEnd, vis);
	}
}

/* ---------------- Plugin Init Event & Interface Entry Points ---------------- */

/* 0x8102cf16 */
static void OnPaPageInit(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
			 void *userData)
{
	(void)type;
	(void)event;
	(void)userData;
	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(handler);
	paf::IDParam closeId(kPaRcoCloseButton);
	paf::ui::Widget *closeBtn = page->FindChild(closeId, 0);
	if (closeBtn != NULL) {
		closeBtn->AddEventListener(
			paf::ui::ButtonBase::CB_BTN_DECIDE,
			new paf::ui::EventCBListener(PaAppController::OnCloseButtonDecide, NULL),
			false);
	}
	paf::ui::Widget *hostBack = SubPluginGetBackButton();
	if (closeBtn != NULL && hostBack != NULL)
		closeBtn->SetFocusDirectionWidget(2, hostBack);

	paf::IDParam refreshId(kPaRcoRefreshButton);
	paf::ui::Widget *refreshBtn = page->FindChild(refreshId, 0);
	if (refreshBtn != NULL) {
		refreshBtn->AddEventListener(
			paf::ui::ButtonBase::CB_BTN_DECIDE,
			new paf::ui::EventCBListener(PaAppController::OnRefreshButtonDecide, NULL),
			false);
	}

	if (s_paListCtrl != NULL) {
		paf::IDParam contentId(kPaRcoContentPlane);
		paf::ui::Widget *content = page->FindChild(contentId, 0);
		if (content != NULL) {
			paf::IDParam headerId(kPaRcoHeaderGroup);
			paf::ui::Widget *header = content->FindChild(headerId, 0);
			HideWidgetImmediate(header);
			s_paListCtrl->OpenView(content);
		}
	}
}

/* 0x8102c902 */
static int PaInterfaceOpenParam(const void *param, PaAppEventCallback cb, void *cbArg)
{
	return s_paApp->Open(*static_cast<const PaOpenParam *>(param), cb, cbArg);
}

/* 0x8102c91a */
static int PaInterfaceOpenView(const SubPluginHostArg *arg)
{
	int ret = 0;
	if (sce_paf_strncmp(arg->m_viewName, "t_pa_list", 0x10u) == 0) {
		PaOpenParam param;
		param.m_mode = 7;
		if (&arg->m_npId != NULL)
			sce_paf_memcpy(&param.m_npId, &arg->m_npId, sizeof(param.m_npId));
		s_paApp->m_enterAnimMode = arg->m_reserved;
		SceInt64 actId = 0;
		if (arg->m_extraDataSize != 0u)
			sce_paf_memcpy(&actId, arg->m_extraData, sizeof(actId));
		s_paApp->m_targetActivityId = actId;
		ret = s_paApp->Open(param, NULL, NULL);
	}
	return ret;
}

/* 0x8102c9e0 */
static int PaInterfaceCloseView(const char *viewName)
{
	if (s_paApp == NULL || viewName == NULL)
		return -1;
	return s_paApp->CloseByName(viewName);
}

} /* namespace */

/* ---------------- Exported contacts_pa_plugin Lifecycle Hooks ---------------- */

void ContactsPaSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x8102c696 */
void ContactsPaInit(paf::Plugin *plugin)
{
	plugin->SetInitEventHandler(s_paInitEventHandlers);
	plugin->SetInterface(1, &s_paInterface);

	if (SubPluginIsSupported() == 2 && paf::Framework::Instance()->GetMode() != 5) {
		s_paSurfacePoolMem = paf::GraphMem::AllocOSMemory(
			static_cast<paf::GraphMem::DeviceType>(0), kPaSurfacePoolSize,
			"SceNpFriendActivitySurfacePoolMem", NULL);
		if (s_paSurfacePoolMem == NULL)
			return;
		s_paSurfacePool = new paf::graph::SurfacePool(
			s_paSurfacePoolMem, kPaSurfacePoolSize,
			"SceNpFriendActivitySurfacePool", NULL,
			static_cast<paf::graph::SurfacePool::MemoryType>(0));
		if (s_paSurfacePool == NULL)
			return;
		if (FriendsImageCacheManager::Initialize(NULL, NULL, NULL, s_paSurfacePool) < 0)
			return;
	}

	CreatePaJobQueue();
	PaAppController::Create(plugin);
	paf::string emptyStorage;
	paf::ui::filelist::Manager::InitParam mgrParam(emptyStorage);
	paf::ui::filelist::Manager::Initialize(mgrParam);
	PaSyncManager::Create(plugin);
}

/* 0x8102c7b2 */
void ContactsPaStart(paf::Plugin *plugin)
{
	arlGraphicsInit(0);
	paf::string execMode = static_cast<paf::string>(plugin->GetArg("exec_mode", NULL));
	if (sce_paf_strcmp("exec_auto", execMode.c_str()) == 0) {
		PaOpenParam param;
		param.m_mode = 7;
		s_paApp->Open(param, NULL, NULL);
	}
}

/* 0x8102c888 */
void ContactsPaStop(paf::Plugin *plugin)
{
	(void)plugin;
	PaAppController::Destroy();
	arlGraphicsTerm();
}

/* 0x8102c894 */
void ContactsPaExit(paf::Plugin *plugin)
{
	(void)plugin;
	paf::thread::Sleep(100);
	PaSyncManager::Destroy();
	paf::ui::filelist::Manager::Finalize();
	DestroyPaJobQueue();

	if (SubPluginIsSupported() == 2 && paf::Framework::Instance()->GetMode() != 5) {
		FriendsImageCacheManager::Terminate();
		if (s_paSurfacePool != NULL) {
			delete s_paSurfacePool;
			s_paSurfacePool = NULL;
		}
		if (s_paSurfacePoolMem != NULL) {
			paf::GraphMem::FreeOSMemory(
				static_cast<paf::GraphMem::DeviceType>(0), s_paSurfacePoolMem);
			s_paSurfacePoolMem = NULL;
		}
	}
}

/* ---------------- SceNpUtility Init/Term (0x810316f0..0x810317e0) ---------------- */

/* 0x810316f0: SceNpUtility internal initialization */
__attribute__((noinline))
SceInt32 NpUtilInitInternal(SceUInt32 mode, void *(*allocFn)(SceSize), void (*freeFn)(void *),
			    SceSize poolSize, void *poolMem)
{
	if (SceNpUtility_16954FFF() != 0)
		return kErrNpUtilAlreadyInit;

	if (mode > 1u) {
		if (mode > 2u)
			return kErrNpUtilInvalidArg;
		SceNpUtility_B5711AF9(0, poolSize, poolMem);
	} else if (mode != 0u) {
		SceNpUtility_4A3FDD3B(0, allocFn, freeFn);
	} else {
		SceNpUtility_5FC4B7D5(0);
	}

	SceInt32 ret = SceNpUtility_E38548AB(0);
	if (ret >= 0) {
		ret = SceNpUtility_9F142A92(0);
		if (ret >= 0) {
			ret = SceNpUtility_17385829(0);
			if (ret >= 0) {
				SceNpUtility_5D6FC99E(1);
				return SCE_OK;
			}
			SceNpUtility_6DF884DA(0);
		}
		SceNpUtility_26B4AC00(0);
	}
	return ret;
}

/* 0x8103178c: SceNpUtility init wrapper called by InitProfileUiState */
SceInt32 NpUtilInit(void *(*allocFn)(SceSize), void (*freeFn)(void *))
{
	return NpUtilInitInternal(1u, allocFn, freeFn, 0, NULL);
}

/* 0x810317a6: SceNpUtility termination called by TermProfileUiState */
SceInt32 NpUtilTerm()
{
	if (SceNpUtility_16954FFF() != 1)
		return kErrNpUtilNotInit;
	SceNpUtility_6DF884DA(0);
	SceNpUtility_26B4AC00(0);
	SceNpUtility_7A86C37E(0);
	SceNpUtility_418E1324(0);
	SceNpUtility_5D6FC99E(0);
	return SCE_OK;
}

} /* namespace npp2 */
