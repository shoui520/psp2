/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * plugin entry points, CommonDialogMain work-memory bridge, internal sysmodule
 * setup, private surface pool, error dialog wrapper, and contacts_list_plugin
 * async loader (0x81000000..0x81000dd0).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <libhttp.h>
#include <libssl.h>
#include <common_dialog.h>
#include <std/string.h>
#include <math/ngp/v4.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <file/localfile.h>
#include <versatileparam/idparam.h>
#include <common/main_thread_call_list.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/surface/surface_pool.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "../../../../sys/internal/usermode/src/bXCe/bxce_internal.h"
#include "../../../app/common/src/np/np_community/np_community.h"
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

const char paf::s_empty_name[] = "";

namespace fl_dlg {

SceFriendFoFProfileManager *g_profileMgr = NULL;
SceFriendPresenceMgr *g_presenceMgr = NULL;
SceFriendTrophyManager *g_trophyMgr = NULL;
SceFriendStorage *g_storage = NULL;
FriendListViewController *g_viewCtrl = NULL;

} /* namespace fl_dlg */

namespace {

static const SceSize kPrivateSurfacePoolSize   = 0x80000u;
static const SceSize kLeastHttpFreePoolSize    = 0x18000u;
static const SceSize kLeastSslFreePoolSize     = 0x20000u;
static const SceUInt32 kBgPageHash             = 0x9573096Eu;
static const SceUInt32 kBgPlaneHash            = 0x80F87C88u;
static const SceInt32 kFriendListDrawPriority  = 80;
static const SceInt32 kContactsListPriority    = 70;

static const char kContactsListPluginName[] = "contacts_list_plugin";
static const char kContactsListRcoPath[]    = "vs0:data/external/cdlg/contacts_list_plugin.rco";
static const char kFriendListPluginName[]   = "friendlist_dialog_plugin";

/* 0x81066980: bXCe allocator forwarding to PAF heap in framework mode 5 */
class PafBxceAllocator : public bXCe::MemAllocator {
public:
	PafBxceAllocator() {}
	virtual ~PafBxceAllocator() {}

	virtual void *allocate(size_t size, void *userData)
	{
		(void)userData;
		return sce_paf_malloc(size);
	}

	virtual void deallocate(void *ptr, void *userData)
	{
		(void)userData;
		sce_paf_free(ptr);
	}
};

/* 0x810669ac: CommonGuiDialogHandler forwarding to a function pointer */
class FriendListErrorDialogHandler : public CommonGuiDialogHandler {
public:
	FriendListErrorDialogHandler(CommonGuiDialogFunction func, void *arg)
		: m_func(func), m_arg(arg)
	{
	}

	virtual ~FriendListErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		m_func(value, button, m_arg);
	}

private:
	CommonGuiDialogFunction m_func;
	void *m_arg;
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

static void *s_surfacePoolMem = NULL;                /* 0x81068000 */
static graph::SurfacePool *s_surfacePool = NULL;     /* 0x81068004 */
static SceUInt32 s_cachedSdkVersion = 0;             /* 0x81068008 */
static Plugin::ModuleInterface s_moduleInterface;    /* 0x810690f0 */
static bool s_contactsListLoading = false;           /* 0x81069104 */
static SceInt32 s_errorDialogId = 0;                 /* 0x81069110 */

/* 0x8104ae54 */
__attribute__((noinline)) static int loadSysmoduleInternalWithArg(SceUInt32 id, SceSize args,
								  void *argp, SceUInt32 flags,
								  int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleLoadModuleInternalWithArg(id, args, argp, &opt);
}

/* 0x8104ae68 */
__attribute__((noinline)) static int unloadSysmoduleInternalWithArg(SceUInt32 id, SceSize args,
								    void *argp, SceUInt32 flags,
								    int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleUnloadModuleInternalWithArg(id, args, argp, &opt);
}

/* 0x81000dc6 */
__attribute__((noinline)) static void CloseErrorDialog(SceInt32 dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

/* 0x81000c98 */
__attribute__((noinline)) static SceInt32 OpenErrorDialog(Plugin *plugin, SceInt32 error,
							  CommonGuiDialogFunction func)
{
	CommonGuiMessageDialogParam param;
	param.type = error;
	param.option.flags = 5;
	return SceCommonGuiDialog_A6422883(plugin, &param,
					   new FriendListErrorDialogHandler(func, NULL), NULL);
}

/* 0x81000c8e */
static void OnContactsListUnloaded(const char *name)
{
	(void)name;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_FRIENDLIST);
}

/* 0x810000c0 */
__attribute__((noinline)) static SceInt32 LoadInternalModules(void)
{
	if (Framework::Instance()->GetMode() == 5) {
		SceInt32 ret = loadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_BXCE, 0, NULL, 16, NULL);
		if (ret < 0)
			return ret;
		ret = loadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_SQLITE_VSH, 0, NULL, 16, NULL);
		if (ret < 0)
			return ret;
		ret = loadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_DBUTIL, 0, NULL, 16, NULL);
		if (ret < 0)
			return ret;
		ret = loadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY, 0, NULL, 16, NULL);
		if (ret < 0)
			return ret;

		static PafBxceAllocator s_bxceAllocator;
		ret = ScebXCe_EB4E6C8D(&s_bxceAllocator, NULL);
		if (ret < 0)
			return ret;
		ret = ScebXCe_EF4AF9F9(0, NULL);
		if (ret < 0)
			return ret;
		return npCommunityInitWithAllocator(sce_paf_malloc, sce_paf_free);
	}
	return sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);
}

/* 0x810001c8 */
__attribute__((noinline)) static SceInt32 UnloadInternalModules(void)
{
	if (Framework::Instance()->GetMode() == 5) {
		npCommunityTerm();
		ScebXCe_2ECC8276();
		unloadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY, 0, NULL, 0, NULL);
		unloadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_BXCE, 0, NULL, 0, NULL);
		unloadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_SQLITE_VSH, 0, NULL, 0, NULL);
		return unloadSysmoduleInternalWithArg(
			SCE_SYSMODULE_INTERNAL_DBUTIL, 0, NULL, 0, NULL);
	}
	return sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);
}

/* 0x8100023a */
static void OnErrorDialogClosed(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	(void)arg;
	CloseErrorDialog(s_errorDialogId);
	s_errorDialogId = -1;
}

/* 0x81000254 */
static void OnUpdate(void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	FriendListApiScope scope("OnUpdate", ret);
	CommonDialogFriendListParam *work = scope.work();
	if (ret != SCE_OK || work == NULL)
		return;

	bool skipFinish = false;
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_FRIENDLIST) != 0) {
		if (s_errorDialogId != -1) {
			CloseErrorDialog(s_errorDialogId);
			s_errorDialogId = -1;
		}
		if (s_cachedSdkVersion == 0)
			s_cachedSdkVersion = SceLibKernel_9F793F84();
		if (s_cachedSdkVersion != 0) {
			work->result.result = (s_cachedSdkVersion >= 0x01650000u)
				? SCE_COMMON_DIALOG_RESULT_ABORTED
				: SCE_COMMON_DIALOG_RESULT_OK;
		}
		if (Plugin::Find(kContactsListPluginName) != NULL)
			Plugin::UnloadAsync(kContactsListPluginName, OnContactsListUnloaded, 0);
		if (s_contactsListLoading)
			skipFinish = true;
	}

	if (!skipFinish && work->result.result != SCE_COMMON_DIALOG_RESULT_OK &&
	    s_errorDialogId == -1)
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_FRIENDLIST);
}

/* 0x8100035e */
static void OnConcatsListSelected(SceInt32 result, SceInt32 status, const SceNpId *npId)
{
	SceInt32 ret = SCE_OK;
	FriendListApiScope scope("OnConcatsListSelected", ret);
	CommonDialogFriendListParam *work = scope.work();
	if (ret != SCE_OK || work == NULL)
		return;

	if (result == 0 && status == 0) {
		SceNpId copy;
		sce_paf_memcpy(&copy, npId, sizeof(copy));
		copy.opt[4] = 0;
		copy.opt[5] = 0;
		copy.opt[6] = 0;
		copy.opt[7] = 0;
		sce_paf_memcpy(&work->result.npId, &copy, sizeof(work->result.npId));
		work->result.result = SCE_COMMON_DIALOG_RESULT_OK;
	} else if (result == 2 || result == 3) {
		work->result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	} else if (result == 1) {
		work->result.result = status;
	}

	if (Plugin::Find(kContactsListPluginName) != NULL)
		Plugin::UnloadAsync(kContactsListPluginName, OnContactsListUnloaded, 0);
}

/* 0x81000a96 */
static void LoadContactsListPluginFinishCallback(Plugin *loadedPlugin)
{
	SceInt32 ret = SCE_OK;
	FriendListApiScope scope("LoadContactsListPluginFinishCallback", ret);
	CommonDialogFriendListParam *work = scope.work();

	if (loadedPlugin != NULL) {
		fl_dlg::ContactsListInterface *iface =
			(fl_dlg::ContactsListInterface *)loadedPlugin->GetInterface(1);
		if (iface != NULL) {
			fl_dlg::ContactsListParam param;
			if (work->param.mode == 1)
				param.listType = 3;
			else if (work->param.mode == 2)
				param.listType = 4;
			param.type = 3;
			param.mode = 1;
			param.selected = OnConcatsListSelected;

			Plugin *selfPlugin = Plugin::Find(kFriendListPluginName);
			if (selfPlugin != NULL) {
				ui::Scene *page = selfPlugin->PageRoot(
					IDParam(s_empty_name, kBgPageHash));
				if (page != NULL) {
					ui::Widget *bgPlane = page->FindChild(
						IDParam(s_empty_name, kBgPlaneHash), 0);
					if (bgPlane != NULL) {
						param.bgPlane = bgPlane;
						iface->open(&param);
					}
				}
			}
		}
	}
}

/* 0x81000458 */
__attribute__((noinline)) static void FriendListStart(Plugin *plugin)
{
	SceInt32 ret = SCE_OK;
	FriendListApiScope scope("Start", ret);
	CommonDialogFriendListParam *work = scope.work();

	if (work->result.result != SCE_COMMON_DIALOG_RESULT_OK) {
		s_errorDialogId = OpenErrorDialog(
			plugin, work->result.result, OnErrorDialogClosed);
	} else {
		Plugin::PageOpenParam openParam;
		ui::Scene *page = plugin->PageOpen(
			IDParam(s_empty_name, kBgPageHash), openParam);
		ui::Widget *bgPlane = page->FindChild(
			IDParam(s_empty_name, kBgPlaneHash), 0);

		math::v4 color;
		if (work->param.commonParam.bgColor != NULL) {
			color = math::v4(
				(float)work->bgColor.r / 255.0f,
				(float)work->bgColor.g / 255.0f,
				(float)work->bgColor.b / 255.0f,
				(float)work->bgColor.a / 255.0f);
		} else {
			color = math::v4(
				38.0f / 255.0f,
				40.0f / 255.0f,
				46.0f / 255.0f,
				1.0f);
		}

		bgPlane->SetColor(color);
		bgPlane->Hide(0.0f, 0.0f);
		if (color.extract_w() > 0.95f)
			ScePafWidget_0253DC9C(bgPlane, true);
	}

	common::MainThreadCallList::Register(OnUpdate, plugin);
}

/* 0x810006e4 */
static void friendListPluginInit(Plugin *plugin)
{
	(void)plugin;
	paf::string dbPath;
	s_contactsListLoading = false;
	s_cachedSdkVersion = 0;
	s_errorDialogId = -1;

	SceInt32 ret = LoadInternalModules();
	if (ret >= 0) {
		ret = fl_dlg::MountFriendsDbPath(dbPath);
		if (ret >= 0) {
			LocalFile::Exists(dbPath.c_str());
			if (Framework::Instance()->GetMode() == 5) {
				s_surfacePoolMem = GraphMem::AllocOSMemory(
					GraphMem::DeviceType_SystemMemory,
					kPrivateSurfacePoolSize,
					"SceNpFriendListPrivateSurfacePoolMem", NULL);
				if (s_surfacePoolMem != NULL) {
					s_surfacePool = new graph::SurfacePool(
						s_surfacePoolMem,
						kPrivateSurfacePoolSize,
						"SceNpFriendListSurfacePool", NULL);
					if (s_surfacePool != NULL) {
						ret = fl_dlg::FriendsImageCacheManager::Initialize(
							NULL, NULL, NULL, s_surfacePool);
					}
				}
			}
		}
	}

	if (ret >= 0 && (Framework::Instance()->GetMode() != 5 || s_surfacePool != NULL)) {
		ret = fl_dlg::InitFriendsDcnClient();
		if (ret >= 0) {
			ret = fl_dlg::OpenFriendsStorageDb(dbPath.c_str());
			if (ret >= 0) {
				ret = fl_dlg::InitFriendsSystem();
				if (ret >= 0) {
					ret = fl_dlg::RefreshAccountSignedIn();
					if (ret >= 0) {
						bool signedIn = fl_dlg::IsAccountSignedIn();
						if (fl_dlg::IsNpOnline() == 0 || !signedIn)
							ret = fl_dlg::kErrPluginLoad;

						SceHttpMemoryPoolStats httpStats;
						SceInt32 httpRet = sceHttpGetMemoryPoolStats(&httpStats);
						if (httpRet != SCE_OK) {
							ret = httpRet;
						} else if (httpStats.poolSize -
							   httpStats.currentInuseSize <
							   kLeastHttpFreePoolSize) {
							ret = fl_dlg::kErrDialogState;
						} else {
							SceSslMemoryPoolStats sslStats;
							SceInt32 sslRet =
								sceSslGetMemoryPoolStats(&sslStats);
							if (sslRet != SCE_OK) {
								ret = sslRet;
							} else if (sslStats.poolSize -
								   sslStats.currentInuseSize <
								   kLeastSslFreePoolSize) {
								ret = kLeastSslFreePoolSize;
							}
						}

						if (ret >= 0) {
							s_contactsListLoading = true;
							Plugin::InitParam loadParam;
							loadParam.name = kContactsListPluginName;
							loadParam.resource_file = kContactsListRcoPath;
							loadParam.caller_name = kFriendListPluginName;
							loadParam.draw_priority = kContactsListPriority;
							loadParam.init_func = fl_dlg::ContactsListPluginInit;
							loadParam.start_func = fl_dlg::ContactsListPluginStart;
							loadParam.stop_func = fl_dlg::ContactsListPluginStop;
							loadParam.exit_func = fl_dlg::ContactsListPluginExit;
							Plugin::LoadAsync(
								loadParam,
								LoadContactsListPluginFinishCallback,
								Plugin::LoadUnloadOption_Default);
						}
					}
				}
			}
		}
	}

	SceInt32 scopeRet = SCE_OK;
	FriendListApiScope scope("Init", scopeRet);
	CommonDialogFriendListParam *work = scope.work();
	work->result.result = ret;
}

/* 0x810009fa */
static void friendListPluginStart(Plugin *plugin)
{
	FriendListStart(plugin);
}

/* 0x81000a02 */
static void friendListPluginStop(Plugin *plugin)
{
	common::MainThreadCallList::Unregister(OnUpdate, plugin);
}

/* 0x81000a16 */
static void friendListPluginExit(Plugin *plugin)
{
	(void)plugin;
	s_errorDialogId = -1;
	fl_dlg::TermFriendsSystem();
	if (Framework::Instance()->GetMode() == 5)
		fl_dlg::FriendsImageCacheManager::Terminate();
	if (s_surfacePool != NULL) {
		delete s_surfacePool;
		s_surfacePool = NULL;
	}
	if (s_surfacePoolMem != NULL) {
		GraphMem::FreeOSMemory(GraphMem::DeviceType_SystemMemory, s_surfacePoolMem);
		s_surfacePoolMem = NULL;
	}
	fl_dlg::CloseFriendsStorageDb();
	fl_dlg::TermFriendsDcnClient();
	fl_dlg::UnmountFriendsDbPath();
	UnloadInternalModules();
}

/* 0x81000a90 */
static void friendListPluginSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = kFriendListDrawPriority;
}

/* 0x81000014 */
__attribute__((noinline)) static void friendListModuleStart(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zpreinit_array; fn < __stop__Zpreinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
	Module *module = *(Module *const *)argp;
	s_moduleInterface.set_param_func = friendListPluginSetParam;
	s_moduleInterface.init_func = friendListPluginInit;
	s_moduleInterface.start_func = friendListPluginStart;
	s_moduleInterface.stop_func = friendListPluginStop;
	s_moduleInterface.exit_func = friendListPluginExit;
	module->SetInterface(0, &s_moduleInterface);
}

/* 0x810000ae */
__attribute__((noinline)) static void friendListModuleStop(void)
{
	__cxa_finalize(&__dso_handle);
}

} /* namespace */

/* 0x81000000 */
extern "C" int module_start(SceSize arglen, const void *argp)
{
	friendListModuleStart(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x8100000a */
extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	friendListModuleStop();
	return SCE_KERNEL_STOP_SUCCESS;
}
