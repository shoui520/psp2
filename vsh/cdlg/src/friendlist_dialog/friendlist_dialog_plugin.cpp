/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * plugin entry points, CommonDialogMain work-memory bridge, surface pool setup,
 * contacts_list_plugin loader, and SceFriendListDialogCtrl.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <kernel/sysmem.h>
#include <common_dialog.h>
#include <std/string.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <file/localfile.h>
#include <common/main_thread_call_list.h>
#include <graphics/surface/surface_pool.h>
#include "fl_common.h"

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"
}

using namespace paf;

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

namespace fl_dlg {

static FriendsImageCacheManager *g_imageCache = NULL;
static SceFriendFoFProfileManager *g_profileMgr = NULL;
static SceFriendPresenceMgr *g_presenceMgr = NULL;
static SceFriendTrophyManager *g_trophyMgr = NULL;
static SceFriendStorage *g_storage = NULL;
FriendListViewController *g_viewCtrl = NULL;

FriendsImageCacheManager *GetImageCache() { return g_imageCache; }
SceFriendFoFProfileManager *GetProfileMgr() { return g_profileMgr; }
SceFriendPresenceMgr *GetPresenceMgr() { return g_presenceMgr; }
SceFriendTrophyManager *GetTrophyMgr() { return g_trophyMgr; }
SceFriendStorage *GetStorage() { return g_storage; }

} /* namespace fl_dlg */

static SceFriendListDialogCtrl *s_dialogCtrl = NULL;
static SceUInt32 s_cachedSdkVersion = 0;
static SceUID s_surfacePoolMemId = -1;
static void *s_surfacePoolMemBase = NULL;
static paf::graph::SurfacePool *s_surfacePool = NULL;
static paf::Plugin *s_contactsListPlugin = NULL;
static bool s_contactsListLoaded = false;

static const SceSize kPrivateSurfacePoolSize = 0x200000u;
static const char kContactsListPluginName[] = "contacts_list_plugin";
static const char kContactsListRcoPath[] = "vs0:data/external/cdlg/contacts_list_plugin.rco";
static const char kFriendListPluginName[] = "friendlist_dialog_plugin";

static void friendListPluginSetParam(Plugin::InitParam2 *param);
static void friendListPluginInit(Plugin *plugin);
static void friendListPluginStart(Plugin *plugin);
static void friendListPluginStop(Plugin *plugin);
static void friendListPluginExit(Plugin *plugin);

static Plugin::ModuleInterface s_moduleInterface = {
	friendListPluginSetParam,
	friendListPluginInit,
	friendListPluginStart,
	friendListPluginStop,
	friendListPluginExit
};

class FriendListApiScope {
public:
	FriendListApiScope(const char *apiName, SceInt32 &err)
		: m_work(NULL),
		  m_apiName(apiName)
	{
		err = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_FRIENDLIST);
		if (err != SCE_OK)
			return;
		m_work = (CommonDialogFriendListParam *)
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_FRIENDLIST);
		if (m_work == NULL) {
			err = -1;
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_FRIENDLIST);
			return;
		}
		sce_paf_strncpy(m_work->apiName, apiName, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		err = SCE_OK;
	}

	~FriendListApiScope()
	{
		if (m_work == NULL)
			return;
		if (sce_paf_strncmp(m_work->apiName, m_apiName, sizeof(m_work->apiName)) == 0) {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_FRIENDLIST);
		}
	}

	CommonDialogFriendListParam *work() const { return m_work; }

private:
	CommonDialogFriendListParam *m_work;
	const char *m_apiName;
};

static void LoadContactsListPluginFinishCallback(Plugin *loadedPlugin)
{
	SceInt32 err = SCE_OK;
	FriendListApiScope scope("LoadContactsListPluginFinishCallback", err);
	CommonDialogFriendListParam *work = scope.work();

	if (loadedPlugin == NULL) {
		if (err == SCE_OK && work != NULL)
			work->result.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_FRIENDLIST);
		return;
	}

	s_contactsListPlugin = loadedPlugin;
	s_contactsListLoaded = true;

	if (fl_dlg::GetProfileMgr() != NULL) {
		fl_dlg::GetProfileMgr()->SetMode("exec_mode", true);
		paf::string tblName;
		paf::string listName;
		fl_dlg::GetProfileMgr()->GetActiveListTarget(0, tblName, listName);
	}
	if (fl_dlg::GetTrophyMgr() != NULL)
		fl_dlg::GetTrophyMgr()->NotifyResume();

	if (err == SCE_OK && work != NULL && fl_dlg::g_viewCtrl != NULL) {
		Plugin *selfPlugin = Plugin::Find(kFriendListPluginName);
		fl_dlg::g_viewCtrl->Initialize(
			selfPlugin, s_contactsListPlugin, &work->param);
		SceInt32 initialTab = (work->param.mode == SCE_NP_FRIENDLIST_DIALOG_MODE_PLAYERHISTORY)
					      ? 3
					      : 0;
		fl_dlg::g_viewCtrl->RefreshActiveTab(initialTab);
		fl_dlg::g_viewCtrl->RequestCheckNewSubscribed();
	}
}

static void OnConcatsListSelected(const SceNpId *selectedIds, SceUInt32 count, SceInt32 resultCode)
{
	SceInt32 err = SCE_OK;
	FriendListApiScope scope("OnConcatsListSelected", err);
	CommonDialogFriendListParam *work = scope.work();
	if (err != SCE_OK || work == NULL)
		return;

	if (selectedIds != NULL && count > 0) {
		work->result.npId = selectedIds[0];
		if (fl_dlg::g_viewCtrl != NULL)
			fl_dlg::g_viewCtrl->OnItemSelected(selectedIds[0]);
		if (fl_dlg::GetProfileMgr() != NULL) {
			fl_dlg::GetProfileMgr()->EnqueueProfileFetch(selectedIds[0]);
			fl_dlg::ProfilePluginLauncher &launcher =
				fl_dlg::GetProfileMgr()->GetLauncher();
			if (resultCode == 1)
				launcher.ShowLocal(&selectedIds[0]);
			else if (resultCode == 2)
				launcher.RequestFriend(&selectedIds[0]);
			else if (resultCode == 3)
				launcher.AcceptFriend(&selectedIds[0]);
			else if (resultCode == 4)
				launcher.ShowMe(&selectedIds[0]);
			else if (resultCode == 5)
				launcher.OpenMessage(&selectedIds[0]);
			else if (resultCode == 6)
				launcher.RemoveFriend(&selectedIds[0]);
		}
		if (fl_dlg::GetTrophyMgr() != NULL)
			fl_dlg::GetTrophyMgr()->RequestFriendTrophyInfo(selectedIds[0]);
	}
	work->result.result = (resultCode == SCE_OK)
				      ? SCE_COMMON_DIALOG_RESULT_OK
				      : SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_FRIENDLIST);
}

static SceInt32 CreatePrivateSurfacePool()
{
	if (s_surfacePool != NULL)
		return SCE_OK;

	s_surfacePoolMemId = sceKernelAllocMemBlock(
		"SceNpFriendListPrivateSurfacePoolMem",
		SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
		kPrivateSurfacePoolSize, NULL);
	if (s_surfacePoolMemId < 0)
		return fl_dlg::kErrPluginLoad;

	if (sceKernelGetMemBlockBase(s_surfacePoolMemId, &s_surfacePoolMemBase) < 0 ||
	    s_surfacePoolMemBase == NULL) {
		sceKernelFreeMemBlock(s_surfacePoolMemId);
		s_surfacePoolMemId = -1;
		return fl_dlg::kErrDialogState;
	}

	s_surfacePool = new graph::SurfacePool(
		s_surfacePoolMemBase, kPrivateSurfacePoolSize,
		"SceNpFriendListSurfacePool", NULL);
	if (s_surfacePool == NULL)
		return fl_dlg::kErrPluginLoad;

	return SCE_OK;
}

static void DestroyPrivateSurfacePool()
{
	if (s_surfacePool != NULL) {
		delete s_surfacePool;
		s_surfacePool = NULL;
	}
	if (s_surfacePoolMemId >= 0) {
		sceKernelFreeMemBlock(s_surfacePoolMemId);
		s_surfacePoolMemId = -1;
		s_surfacePoolMemBase = NULL;
	}
}

SceFriendListDialogCtrl::SceFriendListDialogCtrl(Plugin *plugin)
	: m_plugin(plugin),
	  m_scene(NULL),
	  m_sessionHandle(-1),
	  m_active(false)
{
	sce_paf_memset(&m_param, 0, sizeof(m_param));
}

SceFriendListDialogCtrl::~SceFriendListDialogCtrl()
{
	Stop();
}

SceInt32 SceFriendListDialogCtrl::Start(const CommonDialogFriendListParam *work)
{
	if (work != NULL)
		m_param = work->param;

	/* Verify caller's libhttp memory pool meets minimum requirement (96 KiB) */
	SceHttpMemoryPoolStats httpPoolStats;
	sce_paf_memset(&httpPoolStats, 0, sizeof(httpPoolStats));
	if (sceHttpGetMemoryPoolStats(&httpPoolStats) == SCE_OK &&
	    httpPoolStats.poolSize > 0 &&
	    httpPoolStats.poolSize < SCE_NP_FRIENDLIST_DIALOG_LEAST_HTTP_POOL_SIZE) {
		return fl_dlg::kErrDialogState;
	}

	SceInt32 ret = CreatePrivateSurfacePool();
	if (ret < 0)
		return ret;

	if (fl_dlg::g_imageCache == NULL)
		fl_dlg::g_imageCache = new fl_dlg::FriendsImageCacheManager();
	if (fl_dlg::g_imageCache != NULL)
		fl_dlg::g_imageCache->Initialize(s_surfacePool, "");

	paf::string mountedDbPath;
	if (fl_dlg::MountFriendsDbPath(mountedDbPath) < 0)
		mountedDbPath = fl_dlg::SceFriendStorage::GetDefaultFriendsDbPath();

	if (fl_dlg::g_storage == NULL)
		fl_dlg::g_storage = new fl_dlg::SceFriendStorage();
	if (fl_dlg::g_storage != NULL) {
		fl_dlg::g_storage->Open(mountedDbPath.c_str());
		SceInt64 selfRowId = -1;
		fl_dlg::g_storage->FindRowId("tbl_game_psn_players", "online_id", "", &selfRowId);
		fl_dlg::g_storage->FindLatestRowIdById("tbl_game_psn_players", "rowid", 0,
						       "updatetime", &selfRowId);
		paf::string tmpCol;
		fl_dlg::g_storage->QuerySingleColumn("tbl_game_psn_players", "online_id",
						     "rowid", 0, tmpCol);
		if (selfRowId == 0) {
			fl_dlg::FriendRecord emptyRec;
			fl_dlg::g_storage->EnqueuePlayersSync(emptyRec, true);
			fl_dlg::g_storage->InsertFriendReqMsg("", "", "");
			fl_dlg::g_storage->EnqueueDeletePresence("");
		}
	}

	if (fl_dlg::g_profileMgr == NULL)
		fl_dlg::g_profileMgr = new fl_dlg::SceFriendFoFProfileManager();
	if (fl_dlg::g_profileMgr != NULL)
		fl_dlg::g_profileMgr->Initialize("NPXS10018");

	if (fl_dlg::g_presenceMgr == NULL)
		fl_dlg::g_presenceMgr = new fl_dlg::SceFriendPresenceMgr();
	if (fl_dlg::g_presenceMgr != NULL)
		fl_dlg::g_presenceMgr->Initialize();

	if (fl_dlg::g_trophyMgr == NULL)
		fl_dlg::g_trophyMgr = new fl_dlg::SceFriendTrophyManager();
	if (fl_dlg::g_trophyMgr != NULL)
		fl_dlg::g_trophyMgr->Initialize();

	if (fl_dlg::g_viewCtrl == NULL)
		fl_dlg::g_viewCtrl = new fl_dlg::FriendListViewController();

	s_contactsListLoaded = false;
	if (LocalFile::Exists(kContactsListRcoPath)) {
		Plugin *existing = Plugin::Find(kContactsListPluginName);
		if (existing != NULL) {
			LoadContactsListPluginFinishCallback(existing);
		} else {
			Plugin::InitParam loadParam;
			loadParam.name = kContactsListPluginName;
			loadParam.resource_file = kContactsListRcoPath;
			loadParam.caller_name = kFriendListPluginName;
			Plugin::LoadAsync(loadParam, LoadContactsListPluginFinishCallback,
					  Plugin::LoadUnloadOption_Default);
		}
	}

	m_sessionHandle = 0;
	m_active = true;
	return SCE_OK;
}

void SceFriendListDialogCtrl::Stop()
{
	if (!m_active)
		return;
	m_active = false;
	m_sessionHandle = -1;

	if (fl_dlg::g_viewCtrl != NULL) {
		if (m_param.mode == SCE_NP_FRIENDLIST_DIALOG_MODE_PLAYERHISTORY)
			fl_dlg::g_viewCtrl->RequestClearHistory();
		fl_dlg::g_viewCtrl->Terminate();
		delete fl_dlg::g_viewCtrl;
		fl_dlg::g_viewCtrl = NULL;
	}
	if (fl_dlg::g_trophyMgr != NULL) {
		fl_dlg::g_trophyMgr->Terminate();
		delete fl_dlg::g_trophyMgr;
		fl_dlg::g_trophyMgr = NULL;
	}
	if (fl_dlg::g_presenceMgr != NULL) {
		fl_dlg::g_presenceMgr->Terminate();
		delete fl_dlg::g_presenceMgr;
		fl_dlg::g_presenceMgr = NULL;
	}
	if (fl_dlg::g_profileMgr != NULL) {
		fl_dlg::g_profileMgr->Terminate();
		delete fl_dlg::g_profileMgr;
		fl_dlg::g_profileMgr = NULL;
	}
	if (fl_dlg::g_storage != NULL) {
		fl_dlg::g_storage->Close();
		delete fl_dlg::g_storage;
		fl_dlg::g_storage = NULL;
	}
	fl_dlg::UnmountFriendsDbPath();
	if (fl_dlg::g_imageCache != NULL) {
		fl_dlg::g_imageCache->Terminate();
		delete fl_dlg::g_imageCache;
		fl_dlg::g_imageCache = NULL;
	}

	s_contactsListPlugin = NULL;
	s_contactsListLoaded = false;
	DestroyPrivateSurfacePool();
}

void SceFriendListDialogCtrl::Cancel()
{
	OnConcatsListSelected(NULL, 0, fl_dlg::kErrDialogAbortCode);
	Stop();
}

bool SceFriendListDialogCtrl::IsActive() const
{
	return m_active;
}

static void OnUpdate(void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	FriendListApiScope scope("OnUpdate", ret);
	CommonDialogFriendListParam *work = scope.work();
	if (ret != SCE_OK || work == NULL)
		return;

	if (fl_dlg::g_viewCtrl != NULL &&
	    fl_dlg::g_viewCtrl->GetSelectedCount() > 0) {
		const paf::vector<SceNpId> &ids = fl_dlg::g_viewCtrl->GetSelectedIds();
		OnConcatsListSelected(&ids[0], static_cast<SceUInt32>(ids.size()), SCE_OK);
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		return;
	}

	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_FRIENDLIST)) {
		if (s_dialogCtrl != NULL)
			s_dialogCtrl->Cancel();
		if (s_cachedSdkVersion == 0)
			s_cachedSdkVersion = SceLibKernel_9F793F84();
		if (s_cachedSdkVersion != 0) {
			work->result.result = (s_cachedSdkVersion >= 0x01650000u)
				? SCE_COMMON_DIALOG_RESULT_ABORTED
				: SCE_COMMON_DIALOG_RESULT_OK;
		}
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_FRIENDLIST);
	}
}

static void friendListPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

static void friendListPluginInit(Plugin *plugin)
{
	SceInt32 initRet = SCE_OK;
	FriendListApiScope initScope("Init", initRet);
	(void)initScope;
	Framework *fw = Framework::Instance();
	if (fw == NULL || fw->GetMode() != 5)
		sceSysmoduleLoadModuleInternal(0x80000018u);
	s_dialogCtrl = new SceFriendListDialogCtrl(plugin);
}

static void friendListPluginStart(Plugin *plugin)
{
	(void)plugin;
	SceInt32 ret = SCE_OK;
	FriendListApiScope scope("Start", ret);
	CommonDialogFriendListParam *work = scope.work();
	if (ret == SCE_OK && work != NULL && s_dialogCtrl != NULL) {
		SceInt32 st = s_dialogCtrl->Start(work);
		if (st < 0) {
			work->result.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_FRIENDLIST);
			return;
		}
	}
	common::MainThreadCallList::Register(OnUpdate, NULL);
}

static void friendListPluginStop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	if (s_dialogCtrl != NULL)
		s_dialogCtrl->Stop();
}

static void friendListPluginExit(Plugin *plugin)
{
	(void)plugin;
	if (s_dialogCtrl != NULL) {
		delete s_dialogCtrl;
		s_dialogCtrl = NULL;
	}
	Framework *fw = Framework::Instance();
	if (fw == NULL || fw->GetMode() != 5)
		sceSysmoduleUnloadModuleInternal(0x80000018u);
}

static SceInt32 friendListModuleStart(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zpreinit_array; fn < __stop__Zpreinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	Module *module = *(Module *const *)argp;
	module->SetInterface(0, &s_moduleInterface);
	return SCE_KERNEL_START_SUCCESS;
}

static SceInt32 friendListModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
	return SCE_KERNEL_STOP_SUCCESS;
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	return friendListModuleStart(arglen, argp);
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	return friendListModuleStop(arglen, argp);
}
