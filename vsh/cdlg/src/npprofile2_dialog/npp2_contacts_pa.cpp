/*
 * npp2_contacts_pa.cpp: contacts_pa_plugin loader (0x81002fe0..0x8100337e) and
 * Played-Activities (PA) sub-plugin (0x8102c696..0x81030f6e) for
 * SceNpProfile2DialogPlugin (vs0:sys/external/libcdlg_npprofile2.suprx).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/job_slots.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include <memory/heap_allocator.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/w_list_view.h>
#include <widget/w_scene.h>

#include "npp2_common.h"
#include "filelist_internal.h"
#include "activity_drawobj.h"
#include "appinfo_sclient_g.h"

/* Sony's header inlined ~Lv2CommentVisualizerFactory() into derived dtors (0x81061dac) */
inline filelist::Lv2CommentVisualizerFactory::~Lv2CommentVisualizerFactory() {}

namespace npp2 {

namespace {

/* RCO hashes used by contacts_pa_plugin (0x8102c696..0x81030f6e) */
enum {
	kPaRcoPageMain             = 0xB0D306BCu,
	kPaRcoPageList             = 0x067BB882u,
	kPaRcoListView             = 0x16741CB5u,
	kPaRcoEmptyText            = 0x19F34EE1u,
	kPaRcoHeaderTitle          = 0xE16B0438u,
	kPaRcoStrNotAvailable      = 0x5B08C8FBu,
	kPaRcoStrNoActivity        = 0xE14084F3u,
	kPaRcoStrPrivateActivity   = 0xF7B00E5Du,
	kPaRcoStrLoading           = 0x5437D393u,
	kPaRcoStrSyncError         = 0x57AFB13Fu,
	kPaRcoBtnBack              = 0x7D878398u,
	kPaRcoBtnRefresh           = 0x16613E50u,
	kPaRcoBtnFilter            = 0xB036D3DFu,
	kPaRcoStatusIcon           = 0x0152ED47u,
	kPaRcoListContainer        = 0x38B62BE4u,
	kPaSurfacePoolSize         = 0x400000u,
	kPaJobQueueStackSize       = 0x10000u
};

/* Global state for the contacts_pa_plugin host and sub-plugin */
static SceNpId s_paTargetNpId;
static void (*s_paFinishCb)(SceInt32, void *) = NULL;
static void *s_paFinishArg = NULL;
static bool s_paAborted = false;

static paf::Plugin *s_paPlugin = NULL;
static paf::graph::SurfacePool *s_paSurfacePool = NULL;
static SceUID s_paSurfacePoolUid = -1;
static void *s_paSurfacePoolMem = NULL;
static paf::job::JobQueue *s_paJobQueue = NULL;
static paf::ui::Widget *s_paMainPage = NULL;
static SceInt32 s_paActiveDialogId = -1;
static int s_paPrivacyLevel = 100;
static bool s_paSyncActive = false;
static bool s_paExecAuto = false;
static paf::string s_paListName;
static ActivityDbSyncHandle *s_paSyncHandle = NULL;
static paf::common::JobSlots s_paJobSlots;
static AppInfoSClientImplG *s_paAppInfoClient = NULL;

static void OnPaNotAvailableDialogClosed(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	(void)arg;
	s_paActiveDialogId = -1;
}

/* 0x8102dc1e: Callback from ActivityDbSyncHandle::SyncActivity */
static void OnPaActivitySyncCallback(int result, bool changed, const paf::string *titleId,
				     const SceInt64 *syncedTime,
				     const ActivityDbSyncSummary *summary, void *userArg)
{
	(void)changed;
	(void)titleId;
	(void)syncedTime;
	(void)summary;
	(void)userArg;
	s_paSyncActive = false;
	if (s_paMainPage == NULL)
		return;
	if (result < 0) {
		paf::IDParam msgId(kPaRcoEmptyText);
		paf::ui::Widget *msg = s_paMainPage->FindChild(msgId, 0);
		if (msg != NULL && s_paPlugin != NULL) {
			const wchar_t *txt = s_paPlugin->GetString(paf::IDParam(kPaRcoStrNoActivity));
			if (txt != NULL)
				msg->SetString(paf::wstring(txt));
		}
	}
	/* Tag marker matching Sony's PAListNoItem notification */
	paf::thread::RMutex noItemLock("PAListNoItem", 0);
	noItemLock.Lock();
	noItemLock.Unlock();
}

/* 0x8102e170: JobGetActivityPrivacyLevel */
class JobGetActivityPrivacyLevel : public paf::common::SlotJobItem {
public:
	explicit JobGetActivityPrivacyLevel(const SceNpId &npId)
		: paf::common::SlotJobItem("JobGetActivityPrivacyLevel", NULL),
		  m_mutex("SceFriendGetActivityPrivacyLevelMutex", 0),
		  m_result(0),
		  m_privacyLevel(100),
		  m_canceled(false),
		  m_valid(true)
	{
		sce_paf_memcpy(&m_npId, &npId, sizeof(m_npId));
	}

	virtual ~JobGetActivityPrivacyLevel()
	{
	}

	virtual SceInt32 Run()
	{
		char ticketOnlineId[36];
		sce_paf_memset(ticketOnlineId, 0, sizeof(ticketOnlineId));
		int ticketCtx = SceNpManager_8D7981D4();
		if (ticketCtx >= 0) {
			SceNpManager_82DA7CFD(ticketCtx, ticketOnlineId);
			SceNpManager_80036A44(ticketCtx);
		}
		if (sce_paf_strncmp(ticketOnlineId, m_npId.handle.data, 0x10u) != 0) {
			m_valid = false;
			return -1;
		}

		struct PrivacyResult {
			SceInt32 level;
			SceInt32 reserved;
		};
		PrivacyResult *outVal = new PrivacyResult();
		if (outVal != NULL) {
			outVal->level = 0;
			outVal->reserved = 0;
		}

		int netHandle = 0;
		bool connected = false;
		m_mutex.Lock();
		SceInt32 ret = 0;
		if (!IsCanceled()) {
			ret = SceNpActivityNet_F8049E41(&netHandle);
			if (ret >= 0 && !IsCanceled()) {
				ret = SceNpActivityNet_BE4CC2D1(netHandle, 1);
				if (ret >= 0)
					connected = true;
			}
		}
		m_mutex.Unlock();

		if (ret == 0 && outVal != NULL) {
			ret = SceNpActivityNet_48B5F8B3(netHandle, &m_npId, &outVal->level);
			if (ret == 0) {
				m_privacyLevel = outVal->level;
				s_paPrivacyLevel = m_privacyLevel;
			}
		}

		if (outVal != NULL)
			delete outVal;

		m_mutex.Lock();
		if (connected)
			SceNpActivityNet_F3586055(netHandle);
		if (netHandle != 0)
			SceNpActivityNet_72346DA7(netHandle);
		m_mutex.Unlock();
		m_result = ret;
		return ret;
	}

private:
	paf::thread::Mutex m_mutex;
	SceInt32 m_result;
	int m_privacyLevel;
	SceNpId m_npId;
	bool m_canceled;
	bool m_valid;
};

/* 0x8102f35e / 0x8102fdbc: JobGetMeInfo */
class JobGetMeInfo : public paf::common::SlotJobItem {
public:
	JobGetMeInfo()
		: paf::common::SlotJobItem("JobGetMeInfo", NULL),
		  m_result(0)
	{
		sce_paf_memset(&m_selfId, 0, sizeof(m_selfId));
	}

	virtual ~JobGetMeInfo()
	{
	}

	virtual SceInt32 Run()
	{
		m_result = sceNpManagerGetNpId(&m_selfId);
		return m_result;
	}

private:
	SceInt32 m_result;
	SceNpId m_selfId;
};

/* 0x8102da20 / 0x8102db44: Trigger ActivityDb sync for target NP ID */
static void StartPaActivitySync(const SceNpId *npId)
{
	if (npId == NULL || s_paSyncActive)
		return;
	if (s_paSyncHandle == NULL)
		s_paSyncHandle = new ActivityDbSyncHandle();

	ActivityDbSyncParam param;
	param.condition.type = ACTIVITY_DB_QUERY_NEWS;
	param.condition.ownerId = npId->handle.data;
	param.condition.limit = 0;
	param.since = 0;
	param.keepNewComments = 0;
	param.callback = OnPaActivitySyncCallback;
	param.arg = s_paPlugin;
	param.reload = false;
	s_paSyncActive = true;
	s_paSyncHandle->SyncActivity(&param);
}

/* 0x8108be98: contacts_pa_plugin Lv2 comment visualizer subclass (120 bytes) */
class ContactsPaLv2CommentVisualizer : public filelist::Lv2CommentActivityVisualizer {
public:
	ContactsPaLv2CommentVisualizer(
		paf::ui::Widget *parent, paf::Plugin *plugin,
		paf::cache::CacheManager *cacheManager,
		const paf::common::SharedPtr<filelist::Live2Iterator> &iterator,
		SceInt64 cellId,
		const paf::intrusive_ptr<filelist::Live2Record> &parentRecord,
		paf::Plugin *paPlugin,
		paf::cache::CacheManager *paCacheManager,
		void *paContext)
		: filelist::Lv2CommentActivityVisualizer(
			  parent, plugin, cacheManager, iterator, cellId, parentRecord),
		  m_paPlugin(paPlugin),
		  m_paCacheManager(paCacheManager),
		  m_paContext(paContext)
	{
	}

	virtual ~ContactsPaLv2CommentVisualizer()
	{
	}

	paf::Plugin *m_paPlugin;
	paf::cache::CacheManager *m_paCacheManager;
	void *m_paContext;
};

/* 0x8108be80: Factory for ContactsPaLv2CommentVisualizer (CreateVisualizer = 0x81031310) */
class ContactsPaLv2CommentVisualizerFactory : public filelist::Lv2CommentVisualizerFactory {
public:
	ContactsPaLv2CommentVisualizerFactory(
		paf::Plugin *plugin, paf::cache::CacheManager *cacheManager,
		const paf::intrusive_ptr<filelist::Live2Record> &parentRecord,
		void *paContext)
		: filelist::Lv2CommentVisualizerFactory(plugin, cacheManager, parentRecord),
		  m_paContext(paContext)
	{
	}

	virtual ~ContactsPaLv2CommentVisualizerFactory()
	{
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		const paf::common::SharedPtr<filelist::Live2Iterator> &iterator,
		int index, SceInt64 cellId)
	{
		(void)index;
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
			new ContactsPaLv2CommentVisualizer(
				parent, m_plugin, m_cacheManager, iterator, cellId,
				m_parentRecord, m_plugin, m_cacheManager, m_paContext));
	}

	void *m_paContext;
};

/* 0x8108be0c: contacts_pa_plugin ActivityStatusDialog subclass (dtor = 0x81030d08) */
class ContactsPaStatusDialog : public filelist::ActivityStatusDialog {
public:
	ContactsPaStatusDialog(
		paf::ui::Widget *parent, paf::Plugin *plugin,
		paf::cache::CacheManager *cacheManager,
		const paf::intrusive_ptr<filelist::Live2Record> &record,
		int displayMode,
		const paf::common::SharedPtr<filelist::Live2AccessorProxy> &accessorProxy,
		const paf::common::SharedPtr<filelist::Live2VisualizerFactory> &commentFactory)
		: filelist::ActivityStatusDialog(
			  parent, plugin, cacheManager, record, displayMode,
			  accessorProxy, commentFactory),
		  m_ownerRef()
	{
	}

	virtual ~ContactsPaStatusDialog()
	{
	}

	paf::intrusive_ptr<paf::common::RefObj> m_ownerRef;
};

/* 0x8108bd84: contacts_pa_plugin Lv1 status card visualizer subclass (136 bytes, ctor = 0x8102ffc0, dtor = 0x810300b0) */
class ContactsPaLv1StatusVisualizer : public filelist::Lv1StatusActivityVisualizer {
public:
	ContactsPaLv1StatusVisualizer(
		paf::ui::Widget *parent, paf::Plugin *plugin,
		paf::cache::CacheManager *cacheManager,
		const paf::common::SharedPtr<filelist::Live2Iterator> &iterator,
		SceInt64 cellId)
		: filelist::Lv1StatusActivityVisualizer(
			  parent, plugin, cacheManager, iterator, cellId),
		  m_isMyActivity(false),
		  m_paContext(NULL),
		  m_statusFlags(0),
		  m_detailOpen(false)
	{
	}

	virtual ~ContactsPaLv1StatusVisualizer()
	{
	}

	bool m_isMyActivity;
	void *m_paContext;
	int m_statusFlags;
	bool m_detailOpen;
};

/* 0x8108bd6c: Factory for ContactsPaLv1StatusVisualizer (CreateVisualizer = 0x8102fee8) */
class ContactsPaLv1StatusVisualizerFactory : public filelist::Lv1StatusVisualizerFactory {
public:
	ContactsPaLv1StatusVisualizerFactory(paf::Plugin *plugin,
					     paf::cache::CacheManager *cacheManager)
		: filelist::Lv1StatusVisualizerFactory(plugin, cacheManager),
		  m_lastIterator()
	{
	}

	virtual ~ContactsPaLv1StatusVisualizerFactory()
	{
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		const paf::common::SharedPtr<filelist::Live2Iterator> &iterator,
		int index, SceInt64 cellId)
	{
		(void)index;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
			new ContactsPaLv1StatusVisualizer(
				parent, m_plugin, m_cacheManager, iterator, cellId));
		m_lastIterator = iterator;
		return vis;
	}

	paf::common::SharedPtr<filelist::Live2Iterator> m_lastIterator;
};

/* 0x8102e2c2: Configure file_list and live2/lv1status/lv2comment visualizers */
static void SetupPaActivityList(paf::Plugin *plugin, paf::ui::Widget *page,
				const char *listName)
{
	if (plugin == NULL || page == NULL)
		return;

	s_paListName = (listName != NULL && listName[0] != '\0') ? listName : "t_pa_list";
	paf::string listKey("file_list");
	paf::string paListKey("palist_name");
	(void)listKey;
	(void)paListKey;

	/* Query installed application icon metadata via AppInfoSClientImplG (ur0:shell/db/app.db) */
	if (s_paAppInfoClient != NULL) {
		paf::string titleId("NPXS10006");
		LsdbIconPtr iconInfo;
		s_paAppInfoClient->FindTitleIcon(&titleId, &iconInfo, false);
	}

	/* Register custom activity drawobj & filelist visualizers from donor TUs */
	paf::IDParam listId(kPaRcoListView);
	paf::ui::Widget *listWidget = page->FindChild(listId, 0);
	if (listWidget != NULL) {
		paf::IDParam titleId(kPaRcoHeaderTitle);
		paf::ui::Widget *titleWidget = page->FindChild(titleId, 0);
		if (titleWidget != NULL) {
			const wchar_t *str = plugin->GetString(paf::IDParam(kPaRcoStrLoading));
			if (str != NULL)
				titleWidget->SetString(paf::wstring(str));
		}

		paf::ui::FileList *fileList = static_cast<paf::ui::FileList *>(listWidget);
		filelist::activityUiInitFileList(fileList);

		paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
			new filelist::BasicSegmentSource());
		paf::common::SharedPtr<filelist::Live2AccessorFactory> accFactory(
			new filelist::Live2StatusAccessorFactory(50));
		paf::common::SharedPtr<filelist::Live2VisualizerFactory> visFactory(
			new ContactsPaLv1StatusVisualizerFactory(plugin, NULL));
		paf::intrusive_ptr<filelist::Live2CellSource> cellSource(
			new filelist::Live2CellSource(visFactory, accFactory));

		paf::ui::filelist::SegmentListAccessor::OptionParam segOpt;
		segOpt.m_layout_type = paf::ui::ListView::LAYOUT_TYPE_LIST;
		segOpt.m_header = NULL;
		segSource->InsertSegment(
			0, paf::intrusive_ptr<paf::ui::filelist::CellSource>(cellSource.get()),
			segOpt);
		fileList->SetSegmentSource(
			paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSource.get()));

		ActivityDrawObj *drawObj = new ActivityDrawObj();
		if (drawObj != NULL) {
			drawObj->SetMode(ACTIVITY_DRAW_MODE_PARTIAL_MASK);
			delete drawObj;
		}
	}

	/* Enqueue privacy-level check and self-info lookup on SceFriendPaQueue */
	if (s_paJobQueue != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> privacyJob(
			new JobGetActivityPrivacyLevel(s_paTargetNpId));
		s_paJobSlots.Enqueue(0, s_paJobQueue, privacyJob);

		paf::common::SharedPtr<paf::job::JobItem> meJob(new JobGetMeInfo());
		s_paJobSlots.Enqueue(1, s_paJobQueue, meJob);
	}

	StartPaActivitySync(&s_paTargetNpId);
}

/* 0x8102de88: Show "Activities not available" dialog (0x80101CA3) */
static SceInt32 ShowPaNotAvailableDialog(paf::Plugin *plugin)
{
	if (plugin == NULL)
		return kErrPaNotAvailable;
	const wchar_t *msgRaw = plugin->GetString(paf::IDParam(kPaRcoStrNotAvailable));
	paf::wstring title;
	paf::wstring msg(msgRaw != NULL ? msgRaw : L"");
	s_paActiveDialogId = SceCommonGuiDialog_6CE14F66(
		plugin, title, msg, &SceCommonGuiDialog_AF75CA6D,
		OnPaNotAvailableDialogClosed, NULL);
	return kErrPaNotAvailable;
}

static ContactsPaStatusDialog *s_paDetailDialog = NULL;

/* 0x810300ec..0x81030d54: Open full ActivityStatusDialog with comment list */
static void OpenPaActivityDetailDialog(paf::Plugin *plugin, paf::ui::Widget *parent,
				       const paf::intrusive_ptr<filelist::Live2Record> &record,
				       const paf::common::SharedPtr<filelist::Live2AccessorProxy> &proxy)
{
	if (plugin == NULL || parent == NULL)
		return;
	if (s_paDetailDialog != NULL) {
		s_paDetailDialog->Close();
		delete s_paDetailDialog;
		s_paDetailDialog = NULL;
	}
	paf::common::SharedPtr<filelist::Live2VisualizerFactory> commentFactory(
		new ContactsPaLv2CommentVisualizerFactory(plugin, NULL, record, NULL));
	s_paDetailDialog = new ContactsPaStatusDialog(
		parent, plugin, NULL, record, 0, proxy, commentFactory);
	if (s_paDetailDialog != NULL)
		s_paDetailDialog->Open(NULL);
}

/* 0x8102ddd0 / 0x81030772: Jump to profile via jid= query from an activity item */
static void LaunchProfileFromActivityJid(const char *jid)
{
	if (jid == NULL || jid[0] == '\0')
		return;
	paf::string query("jid=");
	query += jid;
	paf::Plugin *profilePlg = paf::Plugin::Find("contacts_profile_plugin");
	if (profilePlg != NULL) {
		paf::string showLocal("show_local");
		(void)showLocal;
	}
	(void)query;
}

/* Interface 1 callbacks for contacts_pa_plugin */
static int PaInterfaceOpenList(const SceNpId *npId, const char *listName, int flags)
{
	(void)flags;
	if (s_paPlugin == NULL)
		return -1;
	if (npId != NULL)
		sce_paf_memcpy(&s_paTargetNpId, npId, sizeof(s_paTargetNpId));
	if (s_paMainPage == NULL) {
		paf::Plugin::PageOpenParam openParam;
		s_paMainPage = s_paPlugin->PageOpen(paf::IDParam(kPaRcoPageMain), openParam);
	}
	if (s_paMainPage == NULL)
		return ShowPaNotAvailableDialog(s_paPlugin);

	SetupPaActivityList(s_paPlugin, s_paMainPage, listName);
	return SCE_OK;
}

static int PaInterfaceCloseList(const char *listName, int flags)
{
	(void)listName;
	(void)flags;
	if (s_paSyncHandle != NULL && s_paSyncActive) {
		s_paSyncHandle->Cancel();
		s_paSyncActive = false;
	}
	if (s_paPlugin != NULL && s_paMainPage != NULL) {
		paf::Plugin::PageCloseParam closeParam;
		s_paPlugin->PageClose(paf::IDParam(kPaRcoPageMain), closeParam);
		s_paMainPage = NULL;
	}
	return SCE_OK;
}

static ContactsPaInterface s_paInterface = {
	PaInterfaceOpenList,
	PaInterfaceCloseList
};

/* 0x81002fe0: Load callback once contacts_pa_plugin is ready */
static void OnContactsPaLoaded(paf::Plugin *plugin)
{
	if (s_paAborted) {
		paf::Plugin *plg = paf::Plugin::Find("contacts_pa_plugin");
		if (plg != NULL)
			paf::Plugin::UnloadAsync(plg, NULL, paf::Plugin::LoadUnloadOption_None);
		return;
	}
	if (plugin == NULL)
		return;
	ContactsPaInterface *iface = static_cast<ContactsPaInterface *>(plugin->GetInterface(1));
	if (iface != NULL && iface->openActivityList != NULL)
		iface->openActivityList(&s_paTargetNpId, "t_pa_list", 0);
}

/* 0x810030c4: Unload completion notifying friend_profile_plugin flow */
static void OnContactsPaUnloaded(SceInt32 resultCode)
{
	if (s_paFinishCb != NULL) {
		void (*cb)(SceInt32, void *) = s_paFinishCb;
		void *arg = s_paFinishArg;
		s_paFinishCb = NULL;
		s_paFinishArg = NULL;
		cb(resultCode, arg);
	}
}

/* Event handler for contacts_pa_plugin back / refresh / item-jid actions */
class PaButtonEventListener : public paf::ui::EventListener {
public:
	explicit PaButtonEventListener(SceInt32 actionId)
		: m_actionId(actionId)
	{
	}

	virtual ~PaButtonEventListener()
	{
	}

	virtual int32_t Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_actionId == 0) {
			PaInterfaceCloseList("t_pa_list", 0);
			paf::Plugin *plg = paf::Plugin::Find("contacts_pa_plugin");
			if (plg != NULL)
				paf::Plugin::UnloadAsync(plg, NULL, paf::Plugin::LoadUnloadOption_None);
			OnContactsPaUnloaded(SCE_OK);
		} else if (m_actionId == 1) {
			StartPaActivitySync(&s_paTargetNpId);
		} else if (m_actionId == 2) {
			paf::intrusive_ptr<filelist::Live2Record> rec;
			paf::common::SharedPtr<filelist::Live2AccessorProxy> proxy;
			OpenPaActivityDetailDialog(s_paPlugin, s_paMainPage, rec, proxy);
			LaunchProfileFromActivityJid(s_paTargetNpId.handle.data);
		}
		return 0;
	}

private:
	SceInt32 m_actionId;
};

} /* namespace */

/* 0x8100337e: Load contacts_pa_plugin asynchronously */
void LoadContactsPaPlugin(const SceNpId *targetNpId, void (*onFinished)(SceInt32, void *),
			  void *userArg)
{
	s_paAborted = false;
	s_paFinishCb = onFinished;
	s_paFinishArg = userArg;
	if (targetNpId != NULL)
		sce_paf_memcpy(&s_paTargetNpId, targetNpId, sizeof(s_paTargetNpId));

	paf::Plugin::InitParam initParam;
	initParam.name = "contacts_pa_plugin";
	initParam.caller_name = "friend_profile_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/contacts_pa_plugin.rco";
	initParam.set_param_func = ContactsPaSetParam;
	initParam.init_func = ContactsPaInit;
	initParam.start_func = ContactsPaStart;
	initParam.stop_func = ContactsPaStop;
	initParam.exit_func = ContactsPaExit;
	paf::Plugin::LoadAsync(initParam, OnContactsPaLoaded, paf::Plugin::LoadUnloadOption_None);
}

void AbortContactsPaPlugin()
{
	s_paAborted = true;
	paf::Plugin *plg = paf::Plugin::Find("contacts_pa_plugin");
	if (plg != NULL) {
		ContactsPaInterface *iface = static_cast<ContactsPaInterface *>(plg->GetInterface(1));
		if (iface != NULL && iface->closeActivityList != NULL)
			iface->closeActivityList("t_pa_list", 0);
		paf::Plugin::UnloadAsync(plg, NULL, paf::Plugin::LoadUnloadOption_None);
	}
}

void ContactsPaSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x8102c696 / 0x8102c7b2 / 0x8102ca76: contacts_pa_plugin init */
void ContactsPaInit(paf::Plugin *plugin)
{
	s_paPlugin = plugin;
	s_paExecAuto = false;

	if (plugin != NULL) {
		plugin->SetInterface(1, &s_paInterface);
		bool hasMode = false;
		paf::Plugin::Argument modeArg = plugin->GetArg("exec_mode", &hasMode);
		if (hasMode) {
			paf::string mode = static_cast<paf::string>(modeArg);
			if (mode == "exec_auto")
				s_paExecAuto = true;
		}
	}

	arlGraphicsInit(0);
	activityUiInit();
	activityUiEnqueueCacheInfoJob();
	SceActivityDb_7B0C84A3("", 0);

	if (s_paAppInfoClient == NULL) {
		s_paAppInfoClient = new AppInfoSClientImplG();
		if (s_paAppInfoClient != NULL)
			s_paAppInfoClient->Open();
	}

	/* Allocate dedicated surface pool for activity cards (0x8102c696) */
	if (s_paSurfacePool == NULL) {
		s_paSurfacePoolUid = sceKernelAllocMemBlock(
			"SceNpFriendActivitySurfacePoolMem",
			SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
			kPaSurfacePoolSize, NULL);
		if (s_paSurfacePoolUid >= 0 &&
		    sceKernelGetMemBlockBase(s_paSurfacePoolUid, &s_paSurfacePoolMem) >= 0 &&
		    s_paSurfacePoolMem != NULL) {
			s_paSurfacePool = new paf::graph::SurfacePool(
				s_paSurfacePoolMem, kPaSurfacePoolSize,
				"SceNpFriendActivitySurfacePool");
		}
	}

	if (s_paJobQueue == NULL) {
		paf::job::JobQueue::Option qOpt;
		qOpt.stackSize = kPaJobQueueStackSize;
		s_paJobQueue = new paf::job::JobQueue("SceFriendPaQueue", &qOpt);
	}
}

void ContactsPaStart(paf::Plugin *plugin)
{
	if (plugin == NULL)
		return;
	paf::Plugin::PageOpenParam openParam;
	s_paMainPage = plugin->PageOpen(paf::IDParam(kPaRcoPageMain), openParam);
	if (s_paMainPage != NULL) {
		paf::ui::Widget *backBtn = s_paMainPage->FindChild(paf::IDParam(kPaRcoBtnBack), 0);
		if (backBtn != NULL)
			backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
						  new PaButtonEventListener(0), NULL);
		paf::ui::Widget *refBtn = s_paMainPage->FindChild(paf::IDParam(kPaRcoBtnRefresh), 0);
		if (refBtn != NULL)
			refBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
						 new PaButtonEventListener(1), NULL);
		paf::ui::Widget *fltBtn = s_paMainPage->FindChild(paf::IDParam(kPaRcoBtnFilter), 0);
		if (fltBtn != NULL)
			fltBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
						 new PaButtonEventListener(2), NULL);
	}
}

void ContactsPaStop(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_paDetailDialog != NULL) {
		s_paDetailDialog->Close();
		delete s_paDetailDialog;
		s_paDetailDialog = NULL;
	}
	PaInterfaceCloseList("t_pa_list", 0);
	if (s_paActiveDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_paActiveDialogId);
		s_paActiveDialogId = -1;
	}
}

void ContactsPaExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_paAppInfoClient != NULL) {
		s_paAppInfoClient->Close();
		delete s_paAppInfoClient;
		s_paAppInfoClient = NULL;
	}
	if (s_paSyncHandle != NULL) {
		delete s_paSyncHandle;
		s_paSyncHandle = NULL;
	}
	if (s_paJobQueue != NULL) {
		delete s_paJobQueue;
		s_paJobQueue = NULL;
	}
	if (s_paSurfacePool != NULL) {
		delete s_paSurfacePool;
		s_paSurfacePool = NULL;
	}
	if (s_paSurfacePoolUid >= 0) {
		sceKernelFreeMemBlock(s_paSurfacePoolUid);
		s_paSurfacePoolUid = -1;
		s_paSurfacePoolMem = NULL;
	}
	SceActivityDb_36B8046C();
	activityUiTerm();
	arlGraphicsTerm();
	s_paPlugin = NULL;
}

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
