/*
 * content_manager_main.cpp: Entry point and application lifecycle for
 * SceContentManager (vs0:app/NPXS10026/eboot.bin).
 * 3.650.011-TOOL: sub_81008CAA (main), sub_8100B95A..sub_8100BD36 (plugin lifecycle).
 */
#include <scetypes.h>
#include <appmgr.h>
#include <kernel/sysmem/memblock.h>
#include <kernel/sysmodule.h>
#include <framework.h>
#include <module/module.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <inputdevice/touchscreen.h>
#include <widget/w_file_list.h>
#include <std/string.h>

#include "shell_svc/shell_util.h"
#include "account_bind_plugin.h"
#include "content_manager_mtp.h"
#include "content_manager_shell_ui.h"
#include "content_manager_ui.h"
#include "content_manager_state.h"
#include "content_manager_pages.h"
#include "content_size_manager.h"

int contentManagerNetInit(void);
int contentManagerNetTerm(void);

extern "C" {
int sceAppMgrLoadSafeMemory(void *buf, SceSize size, SceInt64 offset, int flags);
int sceRegMgrSrvGetRegion(int key, int *outRegion);
int vshSblQafMgrIsAllowSystemAppDebug(void);
}

#define CM_EXCLUSIVE_MEMBLOCK_TYPE	0x0C20D060u
#define CM_EXCLUSIVE_MEMBLOCK_SIZE	0x500000u

#define CM_INTERNAL_SYSMOD_0		((SceSysmoduleInternalModuleId)0x80000005u)
#define CM_INTERNAL_SYSMOD_1		((SceSysmoduleInternalModuleId)0x80000009u)
#define CM_INTERNAL_SYSMOD_2		((SceSysmoduleInternalModuleId)0x8000000Au)
#define CM_INTERNAL_SYSMOD_3		((SceSysmoduleInternalModuleId)0x80000006u)
#define CM_INTERNAL_SYSMOD_4		((SceSysmoduleInternalModuleId)0x8000000Cu)

struct CmAppStatus {
	SceUInt8 pad[0x4C];
	int safeMemLoaded;
	SceUInt8 tail[0x34];
};

static SceUInt8 s_safeMemory[16];
static int s_allowSystemAppDebug = 0;
static SceUID s_exclusiveMemUid = -1;

/* 0x8100b95a */
static void cmPluginInit(paf::Plugin *plugin)
{
	g_cmPlugin = plugin;
	paf::string rootDir;
	paf::ui::filelist::Manager::InitParam param(rootDir);
	paf::ui::filelist::Manager::Initialize(param);
	int region = 0;
	int ret = sceRegMgrSrvGetRegion(-1, &region);
	bool isKorea = (ret >= 0 && region == 13);
	cmInitUiEventHandlers(g_cmPlugin, g_cmInitEventTable, isKorea);
	g_cmSizeManager = new ContentSizeManager(cmOnSizeUpdated);
}

/* 0x8100ba20 */
static void cmPluginStart(paf::Plugin *plugin)
{
	(void)plugin;
	AccountBindLoadPlugin(cmOnAccountBindPluginLoaded);
	MtpClient *client = cmGetMtpClient();
	if (g_cmMtpMonitor == NULL) {
		g_cmMtpMonitor = new CmMtpStatusMonitor();
		if (g_cmMtpMonitor != NULL) {
			if (g_cmMtpMonitor->Init(client) < 0) {
				delete g_cmMtpMonitor;
				g_cmMtpMonitor = NULL;
			}
			g_cmMtpStatusMutex.Lock();
			sce_paf_memset(&g_cmCachedMtpStatus, 0, sizeof(g_cmCachedMtpStatus));
			g_cmMtpStatusMutex.Unlock();
		}
	}
	if (g_cmMtpMonitor != NULL) {
		MtpClientStatus status;
		if (cmMtpGetHostStatus(&status, sizeof(status)) == 0) {
			g_cmMtpStatusMutex.Lock();
			sce_paf_memcpy(&g_cmCachedMtpStatus, &status, sizeof(status));
			g_cmMtpStatusMutex.Unlock();
		}
		g_cmMtpMonitor->Register(cmOnMtpStatusEvent, cmOnMtpDisconnectEvent);
	}
	cmOpenShellScenes(reinterpret_cast<void *>(cmOnPageReady));
	if (g_cmHeaderScene != NULL)
		cmScheduleStateTick(g_cmHeaderScene, 0.0f);
}

/* 0x8100bb8a */
static void cmPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_cmMtpMonitor != NULL)
		g_cmMtpMonitor->Unregister(-1);
	cmCloseAllPages();
}

/* 0x8100bba6 */
static void cmPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_cmSizeManager != NULL) {
		g_cmSizeManager->Shutdown();
		delete g_cmSizeManager;
		g_cmSizeManager = NULL;
	}
	if (g_cmMtpMonitor != NULL) {
		g_cmMtpMonitor->Shutdown();
		delete g_cmMtpMonitor;
		g_cmMtpMonitor = NULL;
	}
	paf::ui::filelist::Manager::Finalize();
}

static void onMainPluginLoaded(paf::Plugin *plugin)
{
	(void)plugin;
}

/* 0x8100bc0e */
static void cmAppEventCallback(void *userData)
{
	(void)userData;
	int numEvents = 0;
	sceAppMgrReceiveEventNum(&numEvents);
	for (int i = 0; i < numEvents; ++i) {
		SceAppMgrAppEvent event;
		sceAppMgrReceiveEvent(&event);
		switch (event.eventId) {
		case 0x20000001u:
			paf::Framework::Instance()->RequestShutdown();
			break;
		case 0x10000001u:
			if (g_cmSkipFirstTouchUnlock) {
				g_cmSkipFirstTouchUnlock = false;
			} else {
				paf::Framework::Instance()->GetEnvironmentInstance()->m_suspended = false;
				paf::inputdevice::touchscreen::Unlock(0);
			}
			break;
		case 0x10000002u:
			paf::Framework::Instance()->GetEnvironmentInstance()->m_suspended = true;
			paf::inputdevice::touchscreen::Lock(0);
			break;
		case 0x20000004u:
			while (cmHandleAppParam() == 0)
				;
			break;
		case 0x10000003u: {
			g_cmInfoDialogId = 0;
			g_cmAppResumed = true;
			if (g_cmCurrentPage != NULL)
				cmShowWidgetHeld(g_cmCurrentPage);
			paf::Plugin *gdPlugin = paf::Plugin::Find("gamedata_plugin");
			if (gdPlugin != NULL) {
				void (**iface)(SceAppMgrAppEvent *) =
					static_cast<void (**)(SceAppMgrAppEvent *)>(
						gdPlugin->GetInterface(1));
				if (iface != NULL)
					(*iface)(&event);
			}
			break;
		}
		default:
			break;
		}
	}
}

/* 0x81008caa */
int main(void)
{
	CmAppStatus status;
	sceAppMgrGetStatusByName("NPXS10026", &status);
	sce_paf_memset(s_safeMemory, 0, sizeof(s_safeMemory));
	if (status.safeMemLoaded == 0)
		sceAppMgrLoadSafeMemory(s_safeMemory, sizeof(s_safeMemory), 0, 0);

	s_allowSystemAppDebug = vshSblQafMgrIsAllowSystemAppDebug();
	int mtpRet = cmMtpInit();
	if (mtpRet != 0)
		return mtpRet;
	sceShellUtilInitEvents(0);

	paf::Framework::InitParam fwParam;
	paf::Framework::SampleInit(&fwParam);
	fwParam.option = 0;

	paf::Framework *fw = new paf::Framework(fwParam);
	if (fw == NULL)
		return 0;

	SceSysmoduleInternalModuleId internalMods[5] = {
		CM_INTERNAL_SYSMOD_0,
		CM_INTERNAL_SYSMOD_1,
		CM_INTERNAL_SYSMOD_2,
		CM_INTERNAL_SYSMOD_3,
		CM_INTERNAL_SYSMOD_4,
	};
	for (int i = 0; i < 5; ++i)
		sceSysmoduleLoadModuleInternal(internalMods[i]);

	paf::Module *npTrophy = new paf::Module("vs0:sys/external/np_trophy.suprx", NULL, 0, NULL);
	paf::Module *backupRestore = new paf::Module("vs0:vsh/common/backup_restore.suprx",
						     NULL, 0, NULL);

	if (sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT) != 0)
		return 0;

	int ret = contentManagerNetInit();
	if (ret != 0) {
		contentManagerNetTerm();
		return ret;
	}

	if (g_cmGamedataPrivateHeapBase == NULL) {
		SceUID uid = sceKernelAllocMemBlock("SceContentManagerExclusiveMemBlock",
						    (SceKernelMemBlockType)CM_EXCLUSIVE_MEMBLOCK_TYPE,
						    CM_EXCLUSIVE_MEMBLOCK_SIZE, NULL);
		if (uid >= 0) {
			s_exclusiveMemUid = uid;
			if (sceKernelGetMemBlockBase(uid, &g_cmGamedataPrivateHeapBase) < 0) {
				sceKernelFreeMemBlock(s_exclusiveMemUid);
				s_exclusiveMemUid = -1;
				g_cmGamedataPrivateHeapBase = NULL;
			}
		}
	}

	fw->LoadCommonResourceAsync(NULL);
	paf::common::MainThreadCallList::Register(cmAppEventCallback, NULL);

	paf::Plugin::InitParam pluginParam;
	pluginParam.name = "CONTENTS MANAGER";
	pluginParam.resource_file = "vs0:app/NPXS10026/resource.rco";
	pluginParam.caller_name = "__main__";
	pluginParam.init_func = cmPluginInit;
	pluginParam.start_func = cmPluginStart;
	pluginParam.stop_func = cmPluginStop;
	pluginParam.exit_func = cmPluginExit;
	paf::Plugin::LoadAsync(pluginParam, onMainPluginLoaded, 0);

	fw->Run();

	paf::common::MainThreadCallList::Unregister(cmAppEventCallback, NULL);

	if (g_cmGamedataPrivateHeapBase != NULL && s_exclusiveMemUid != -1 &&
	    sceKernelFreeMemBlock(s_exclusiveMemUid) >= 0) {
		g_cmGamedataPrivateHeapBase = NULL;
		s_exclusiveMemUid = -1;
	}

	delete fw;
	contentManagerNetTerm();
	sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
	delete npTrophy;
	delete backupRestore;

	for (int i = 0; i < 5; ++i)
		sceSysmoduleUnloadModuleInternal(internalMods[i]);

	cmMtpTerm();
	SceShellUtilUketorne_FB551721();
	return 0;
}
