/*
 * netcheck_dialog_plugin.cpp: plugin entry points, CommonDialogMain work-memory
 * bridge, NP environment check, and module_start/module_stop
 * (0x81000000..0x810009DB).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <common_dialog.h>
#include <netcheck_dialog.h>
#include <std/string.h>
#include <math/using_vectormath/v4.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <common/main_thread_call_list.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

using namespace paf;

#define SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL 0x8000001BU
#define SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET         0x80000007U

namespace nc_dlg {

static bool s_npEnvLoaded = false;
static bool s_friendPrivacyInited = false;
static bool s_activityNetInited = false;

static const char s_npEnvTable1[5][17] = {
	"rc", "sp-int", "np", "prod-qa", "e1-np"
};

static const char s_npEnvTable2[4][17] = {
	"sp-int", "np", "prod-qa", "e1-np"
};

static void applyDialogBackground(const CommonDialogNetCheckParam *work, bool useAgeRestriction)
{
	CommonDialogMain::ShowInfobar();
	CommonDialogMain::ShowDimmer();

	math::v4 color(0.0f, 0.0f, 0.0f, 1.0f);
	bool usePsnBg = false;
	SceNetCheckDialogMode mode = work->param.mode;
	if (mode == SCE_NETCHECK_DIALOG_MODE_PSN || mode == SCE_NETCHECK_DIALOG_MODE_PSN_ONLINE) {
		if (Framework::Instance()->GetMode() == 5 || useAgeRestriction) {
			/* PSN blue background RGBA: (0.0, 55/255, 145/255, 1.0) */
			color = math::v4(0.0f, 55.0f / 255.0f, 145.0f / 255.0f, 1.0f);
		} else {
			usePsnBg = true;
		}
	} else {
		if (work->param.commonParam.bgColor != NULL) {
			const SceCommonDialogColor *c = work->param.commonParam.bgColor;
			color = math::v4((float)c->r / 255.0f, (float)c->g / 255.0f,
					 (float)c->b / 255.0f, (float)c->a / 255.0f);
		} else {
			/* Default gray background: (74/255, 73/255, 86/255, 1.0) */
			color = math::v4(0.2901961f, 0.28627452f, 0.3372549f, 1.0f);
		}
	}
	GuiOpenBackground(color, usePsnBg);
}

static bool isSupportedNpEnv(int tableId)
{
	char env[20];
	sce_paf_memset(env, 0, 17);
	sceNpCommonGetNpEnviroment(env);
	if (tableId == 2) {
		for (int i = 0; i < 4; ++i) {
			if (sce_paf_strcmp(env, s_npEnvTable2[i]) == 0)
				return true;
		}
	} else if (tableId == 1) {
		for (int i = 0; i < 5; ++i) {
			if (sce_paf_strcmp(env, s_npEnvTable1[i]) == 0)
				return true;
		}
	}
	return false;
}

static void netCheckOnUpdate(void *userArg)
{
	(void)userArg;
	if (CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK) != 0)
		return;

	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_NETCHECK);
	if (work == NULL) {
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK);
		return;
	}

	sce_paf_strncpy(work->apiName, "OnUpdate", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	sce_paf_memset(&work->result, 0, sizeof(work->result));

	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_NETCHECK))
		g_ctrl->RequestAbort();

	if (GuiIsBgPending())
		applyDialogBackground(work, work->initArg.useAgeRestriction != 0);

	if (g_ctrl->m_needNetCtlCheck)
		NetCtlCheckCallback();
	if (g_ctrl->m_needPatchCacheCheck)
		PatchCacheCheckTick();
	if (g_ctrl->m_hasScheduledCb)
		g_ctrl->DispatchScheduledCallback();
	if (g_ctrl->m_needImpsCheck)
		ImpsPollTickWrapper();

	if (g_ctrl->m_waitingAgeCheck) {
		int status = g_ctrl->PollNpStatus();
		if (status == 0 || status == 1) {
			g_ctrl->m_waitingAgeCheck = false;
			g_ctrl->DispatchAgeCheckCallback(status);
		}
	}

	if (g_ctrl->m_finished) {
		work->ps3ConnectInfo = g_ctrl->m_ps3Info;
		int resCode = 0;
		g_ctrl->GetResult(&resCode);
		work->result.result = resCode;
		work->result.psnModeSucceeded = (SceBool)g_ctrl->m_psnResultCode;
		common::MainThreadCallList::Unregister(netCheckOnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NETCHECK);
	}

	if (sce_paf_strncmp(work->apiName, "OnUpdate", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK);
	}
}

static void netCheckPluginSetParam(Plugin::InitParam2 *param)
{
	param->graphics_flag = 6;
}

static void netCheckPluginInit(Plugin *plugin)
{
	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_NETCHECK);
	if (work != NULL) {
		SceNetCheckDialogMode mode = work->param.mode;
		if (mode != SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE &&
		    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
			s_npEnvLoaded = isSupportedNpEnv(1);
			if (s_npEnvLoaded) {
				if (Framework::Instance()->GetMode() == 5) {
					sceSysmoduleLoadModuleInternalWithArg(
						SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL,
						0, NULL, 16, NULL);
					sceSysmoduleLoadModuleInternalWithArg(
						SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET,
						0, NULL, 16, NULL);
				} else {
					sceSysmoduleLoadModuleInternal(
						SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
					sceSysmoduleLoadModuleInternal(
						SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET);
				}
				int inited = 0;
				SceNpFriendPrivacyLevel_CAE56596(&inited);
				if (inited == 0) {
					struct {
						void *(*allocFn)(SceSize);
						void (*freeFn)(void *);
					} allocs = { sce_paf_malloc, sce_paf_free };
					if (SceNpFriendPrivacyLevel_9AB5E611(&allocs) >= 0)
						s_friendPrivacyInited = true;
				}
				SceNpActivityNet_26B9D4A3(&inited);
				if (inited == 0 &&
				    SceNpActivityNet_348268A0(sce_paf_malloc, sce_paf_free) >= 0) {
					s_activityNetInited = true;
				}
			}
		}
	}
	CreateSubsystems(plugin);
}

static void netCheckPluginStart(Plugin *plugin)
{
	(void)plugin;
	if (CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK) != 0)
		return;

	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_NETCHECK);
	if (work == NULL) {
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK);
		return;
	}

	sce_paf_strncpy(work->apiName, "Start", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	common::MainThreadCallList::Register(netCheckOnUpdate, NULL);

	g_ctrl->m_initArg = work->initArg;
	g_ctrl->m_bgColor = work->param.commonParam.bgColor;
	g_ctrl->m_mode = work->param.mode;

	SceNetCheckDialogMode mode = work->param.mode;
	if (mode != SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
		g_ctrl->m_npEnvSupported1 = s_npEnvLoaded;
		g_ctrl->m_npEnvSupported2 = isSupportedNpEnv(2);
		g_ctrl->m_defaultAgeRestriction = work->param.defaultAgeRestriction;
		g_ctrl->m_ageRestrictionCount = work->param.ageRestrictionCount;
		g_ctrl->m_ageRestriction = work->param.ageRestriction;
		g_ctrl->m_useAgeRestriction = (work->initArg.useAgeRestriction != 0);
	}

	switch (mode) {
	case SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN:
		g_ctrl->m_npCommId = work->param.npCommunicationId;
		break;
	case SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT:
		g_ctrl->m_ps3Param = work->ps3ConnectParam;
		break;
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN:
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE:
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN:
		g_ctrl->m_npCommId = work->param.npCommunicationId;
		g_ctrl->SetGroupName(&work->groupName);
		if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN)
			g_ctrl->m_timeoutUs = work->param.timeoutUs;
		break;
	default:
		break;
	}

	g_ctrl->StartMode(mode);

	if (sce_paf_strncmp(work->apiName, "Start", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK);
	}
}

static void netCheckPluginStop(Plugin *plugin)
{
	(void)plugin;
	StopSubsystems();
}

static void netCheckPluginExit(Plugin *plugin)
{
	(void)plugin;
	DestroySubsystems();
	CommonDialogMain::HideDimmer();

	if (CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK) != 0)
		return;

	CommonDialogNetCheckParam *work = (CommonDialogNetCheckParam *)
		CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_NETCHECK);
	if (work == NULL) {
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK);
		return;
	}

	sce_paf_strncpy(work->apiName, "Exit", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	SceNetCheckDialogMode mode = work->param.mode;
	bool isPsnMode = (mode == SCE_NETCHECK_DIALOG_MODE_PSN ||
			  mode == SCE_NETCHECK_DIALOG_MODE_PSN_ONLINE);
	GuiCloseBackground(isPsnMode);

	if (mode != SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE &&
	    mode != SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
		if (s_npEnvLoaded) {
			if (s_friendPrivacyInited) {
				SceNpFriendPrivacyLevel_4FCC8C4F();
				s_friendPrivacyInited = false;
			}
			if (s_activityNetInited) {
				SceNpActivityNet_2351D75A();
				s_activityNetInited = false;
			}
			if (Framework::Instance()->GetMode() == 5) {
				sceSysmoduleUnloadModuleInternalWithArg(
					SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL,
					0, NULL, 0, NULL);
				sceSysmoduleUnloadModuleInternalWithArg(
					SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET,
					0, NULL, 0, NULL);
			} else {
				sceSysmoduleUnloadModuleInternal(
					SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
				sceSysmoduleUnloadModuleInternal(
					SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET);
			}
		}
	}

	if (sce_paf_strncmp(work->apiName, "Exit", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NETCHECK);
	}
}

static Plugin::ModuleInterface s_moduleInterface = {
	netCheckPluginSetParam,
	netCheckPluginInit,
	netCheckPluginStart,
	netCheckPluginStop,
	netCheckPluginExit
};

} /* namespace nc_dlg */

__attribute__((noinline))
static void netCheckModuleInit(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**ctor)(void) = __start__Zinit_array; ctor < __stop__Zinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
	Module *module = *(Module *const *)argp;
	module->SetInterface(0, &nc_dlg::s_moduleInterface);
}

__attribute__((noinline))
static void netCheckModuleTerm(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	netCheckModuleInit(arglen, argp);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	netCheckModuleTerm(arglen, argp);
	return 0;
}
