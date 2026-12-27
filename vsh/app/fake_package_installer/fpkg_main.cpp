/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): application entry,
 * launch parameter parsing, PAF/PromoterUtil/DCN/MTP initialization, and
 * AppMgr event loop.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <kernel/sysmodule.h>
#include <vshbridge.h>
#include <framework.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <inputdevice/touchscreen.h>
#include <widget/core/environment.h>
#include <vsh/lowlayer/src/shell_svc/shellsvc.h>
#include <vsh/app/common/src/dbutil/dcn_client.h>
#include <vsh/app/common/src/dbutil/dcn_server.h>
#include <livespace_db/appinfo_sclient_g.h>
#include "fpkg_common.h"

#define FPKG_APP_EVENT_QUIT		0x20000001U
#define FPKG_APP_EVENT_RESUME		0x10000001U
#define FPKG_APP_EVENT_SUSPEND		0x10000002U

#define FPKG_PLUGIN_HEAP_SIZE		0x400000
#define FPKG_PLUGIN_OPTION_FLAG		0x10

struct FpkgLaunchModeEntry {
	int mode;
	const char *tag;
};

struct FpkgLaunchOptionEntry {
	const char *label;
	int kind;
};

static const FpkgLaunchModeEntry s_launchModeTable[7] = {
	{ FPKG_LAUNCH_BATCH, "[BATCH]" },
	{ FPKG_LAUNCH_LIST, "[LIST]" },
	{ FPKG_LAUNCH_UNINST, "[UNINST]" },
	{ FPKG_LAUNCH_IMPS, "[IMPS]" },
	{ FPKG_LAUNCH_FMTS, "[FMTS]" },
	{ FPKG_LAUNCH_IMPR, "[IMPR]" },
	{ FPKG_LAUNCH_FMTR, "[FMTR]" }
};

static const FpkgLaunchOptionEntry s_launchOptionTable[1] = {
	{ "(UID)", 0 }
};

static bool s_shellSvcConnected = false;
static bool s_skipFirstResume = true;

static void GetLaunchParamOption(paf::string *arg, FpkgLaunchParam *outParam)
{
	if (arg == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] parameter is not found: arg = %s\n",
			      "FPKG", "MAIN  ", "GetLaunchParamOption", "(null)");
		return;
	}

	size_t modePos = paf::string::npos;
	for (size_t i = 0; i < 7; i++) {
		modePos = arg->find(s_launchModeTable[i].tag);
		if (modePos != paf::string::npos)
			break;
	}

	if (modePos == paf::string::npos) {
		sceClibPrintf("[%4s/%6s: %-26s] parameter is not found: arg = %s\n",
			      "FPKG", "MAIN  ", "GetLaunchParamOption", arg->c_str());
		return;
	}

	for (size_t i = 0; i < 1; i++) {
		size_t labelPos = arg->find(s_launchOptionTable[i].label);
		if (labelPos == paf::string::npos)
			continue;

		size_t closePos = arg->find(")", labelPos);
		if (closePos == paf::string::npos || closePos >= modePos)
			continue;

		size_t nextOpen = arg->find("(", closePos);
		if (nextOpen == paf::string::npos || nextOpen > modePos)
			nextOpen = modePos;

		paf::string val = arg->substr(closePos + 1, nextOpen - closePos - 1);
		if (s_launchOptionTable[i].kind != 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid Option Label: %s\n",
				      "FPKG", "MAIN  ", "GetLaunchParamOption",
				      150, s_launchOptionTable[i].label);
		} else {
			if (val == paf::string("ALLU")) {
				outParam->targetUid = -2;
			} else {
				int parsed = (int)sce_paf_strtol(val.c_str(), NULL, 0);
				outParam->targetUid = parsed;
				if (parsed == 0 && val != paf::string("0x00"))
					outParam->targetUid = -1;
			}
		}
	}

	arg->erase(0, modePos);
}

static void PollAppEvent(void *userdata)
{
	(void)userdata;
	if (!s_shellSvcConnected)
		return;

	int eventNum = 0;
	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; i++) {
		SceAppMgrAppEvent event;
		sceAppMgrReceiveEvent(&event);
		switch (event.eventId) {
		case FPKG_APP_EVENT_QUIT:
			sce_paf_printf_dummy();
			paf::Framework::Instance()->RequestShutdown();
			break;
		case FPKG_APP_EVENT_RESUME:
			sce_paf_printf_dummy();
			if (s_skipFirstResume) {
				s_skipFirstResume = false;
			} else {
				paf::ui::Environment *env =
					paf::Framework::Instance()->GetEnvironmentInstance();
				env->m_suspended = false;
				paf::inputdevice::touchscreen::Unlock(0);
			}
			break;
		case FPKG_APP_EVENT_SUSPEND:
			sce_paf_printf_dummy();
			{
				paf::ui::Environment *env =
					paf::Framework::Instance()->GetEnvironmentInstance();
				env->m_suspended = true;
				paf::inputdevice::touchscreen::Lock(0);
			}
			break;
		default:
			break;
		}
	}
}

int main(void)
{
#if FW_TYPE_CEX
	if (vshSysconIsIduMode() <= 0
	    && vshSblUtMgrHasComTestFlag() <= 0
	    && sceSblQafMgrIsAllowLimitedDebugMenuDisplay() == 0) {
		return -1;
	}
#endif

	char appStatus[0x400];
	if (sceAppMgrGetStatusByName("NPXS10031", appStatus) != 0)
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrGetStatusByName\n",
			      "FPKG", "MAIN  ", "main", 256);

	FpkgLaunchParam launchParam;
	launchParam.launchMode = FPKG_LAUNCH_NONE;
	launchParam.targetUid = -1;
	launchParam.pkgPath.assign(NULL, 0);

	char rawAppParam[0x400];
	sce_paf_memset(rawAppParam, 0, sizeof(rawAppParam));
	int ret = sceAppMgrGetAppParam(rawAppParam);
	paf::string appParam(rawAppParam);
	if (ret == 0 && !appParam.empty()) {
		GetLaunchParamOption(&appParam, &launchParam);
		paf::string extractedPath;
		int mode = FPKG_LAUNCH_NONE;
		for (size_t i = 0; i < 7; i++) {
			size_t pos = appParam.find(s_launchModeTable[i].tag);
			if (pos != paf::string::npos) {
				sceClibPrintf("[%4s/%6s: %-26s] -------- [BATCH] Launch mode : %d\n",
					      "FPKG", "MAIN  ", "GetLaunchParamMain",
					      s_launchModeTable[i].mode);
				size_t endBracket = appParam.find("]", pos);
				if (endBracket != paf::string::npos)
					extractedPath = appParam.substr(endBracket + 1, paf::string::npos);
				mode = s_launchModeTable[i].mode;
				break;
			}
		}
		launchParam.launchMode = mode;
		launchParam.pkgPath = extractedPath;
	}

	g_fpkgQafAllowSystemAppDebug = vshSblQafMgrIsAllowSystemAppDebug();
	if (g_fpkgQafAllowSystemAppDebug != 0)
		sceClibPrintf("[%4s/%6s: %-26s] ** QafMgr IsAllowSystemAppDebug:%d **\n",
			      "FPKG", "MAIN  ", "main", g_fpkgQafAllowSystemAppDebug);

	if (SceShellSvc_B31E7F1C() != NULL) {
		s_shellSvcConnected = true;
	} else if (!s_shellSvcConnected) {
		dbutil::DCNServer::Initialize();
	}
	dbutil::DCNClient::Initialize(NULL);

	FpkgMtpBrowseInit();

	paf::Framework::InitParam fwParam;
	paf::Framework::SampleInit(&fwParam);

	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret != 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) PromoterUtil Load failed : %08x\n",
			      "FPKG", "MAIN  ", "main", 303, ret);
		return ret;
	}

	scePromoterUtilityInit();
	sceShellUtilInitEvents(0);

	if (s_shellSvcConnected)
		fwParam.option = 0;

	paf::Framework *fw = new paf::Framework(fwParam);
	fw->LoadCommonResourceAsync(NULL);

	paf::ui::Environment *env = fw->GetEnvironmentInstance();
	env->m_focus_enabled = true;

	paf::Plugin::InitParam pluginParam;
	pluginParam.name = "sample_plugin";
	pluginParam.resource_file = "vs0:app/NPXS10031/sample_plugin.rco";
	pluginParam.private_heap_size = FPKG_PLUGIN_HEAP_SIZE;
	pluginParam.option |= FPKG_PLUGIN_OPTION_FLAG;
	pluginParam.module_file = "__main__";
	pluginParam.set_param_func = SamplePluginSetParam;
	pluginParam.init_func = SamplePluginInit;
	pluginParam.start_func = SamplePluginStart;
	pluginParam.stop_func = SamplePluginStop;
	pluginParam.exit_func = SamplePluginExit;

	pluginParam.arguments[paf::string("launch_mode")] = paf::Plugin::Argument(launchParam.launchMode);
	pluginParam.arguments[paf::string("pkg_path")] = paf::Plugin::Argument(launchParam.pkgPath.c_str());
	pluginParam.arguments[paf::string("target_uid")] = paf::Plugin::Argument(launchParam.targetUid);

	paf::Plugin::LoadAsync(pluginParam, NULL, 0);

	paf::common::MainThreadCallList::Register(PollAppEvent, NULL);
	fw->Run();
	paf::common::MainThreadCallList::Unregister(PollAppEvent, NULL);

	delete fw;

	scePromoterUtilityExit();
	FpkgMtpBrowseTerm();
	dbutil::DCNClient::Finalize(false);
	if (!s_shellSvcConnected)
		dbutil::DCNServer::Finalize(false);

	ret = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret != 0)
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) PromoterUtil Unload failed : %08x\n",
			      "FPKG", "MAIN  ", "main", 361, ret);

	if (launchParam.launchMode != FPKG_LAUNCH_NONE)
		sceAppMgrDestroyAppByAppId(-2);

	return 0;
}
