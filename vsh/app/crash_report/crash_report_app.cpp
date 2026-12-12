/*
 * crash_report_app.cpp: SceCrashReport (NPXS10077) entry point, plugin callbacks,
 * launch parameter parsing, and ModeManager table.
 */
#include "crash_report.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <std/list>
#include <framework.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <appmgr.h>
#include <sysmodule/sysmodule.h>
#include <net/net.h>
#include <libnetctl.h>
#include <libssl.h>
#include <libhttp.h>
#include <regmgr/regmgr.h>

using namespace paf;

extern "C" {
int sceAppMgrGetAppParam(char *param);
int sceAppMgrDestroyAppByAppId(int appId);
int sceShellUtilInitEvents(int unk);
int vshCoredumpDeleteCrashReportCaf(void);
}

#define CRASH_REPORT_APPMGR_EVENT_BOOT_PARAM	0x20000004u

static const ModeEntry s_modeEntries[CRASH_REPORT_MODE_COUNT] = {
	{ MODE_MANAGER_NONE, ModeCreate<TopMode> },
	{ CRASH_REPORT_MODE_TOP, ModeCreate<ConfirmationMode> },
	{ CRASH_REPORT_MODE_TOP, ModeCreate<EulaMode> },
	{ CRASH_REPORT_MODE_TOP, ModeCreate<UploadMode> },
	{ CRASH_REPORT_MODE_TOP, ModeCreate<ResultMode> }
};

static const ModeTable s_modeTable = {
	s_modeEntries,
	CRASH_REPORT_MODE_COUNT
};

CrashReportModeManager *g_modeManager = NULL;

static int s_isCafMode = 1;
static uint32_t s_uploaderMode = 0;
static string s_titleId;
static string s_corefilePath;
static string s_comment;
static uint8_t s_netMemory[0x4000];

CrashReportModeManager::CrashReportModeManager(const ModeTable &table, Plugin *plugin)
	: ModeManager(table), m_plugin(plugin), m_rootPage(NULL)
{
}

CrashReportModeManager::~CrashReportModeManager()
{
	g_modeManager = NULL;
}

static void AppPluginInit(Plugin *plugin)
{
	CrashReportModeManager *mgr = new CrashReportModeManager(s_modeTable, plugin);
	if (mgr != NULL) {
		g_modeManager = mgr;
		mgr->ChangeMode(MODE_MANAGER_NONE);
	}
}

static void AppPluginStart(Plugin *plugin)
{
	(void)plugin;
	int autoFlag = 0;
	if (s_uploaderMode == 0 &&
	    sceRegMgrGetKeyInt("/CONFIG/COREDUMP/UPLOADER", "auto_flag", &autoFlag) == 0 &&
	    autoFlag != 0) {
		g_modeManager->ChangeMode(CRASH_REPORT_MODE_UPLOAD);
	} else {
		g_modeManager->ChangeMode(CRASH_REPORT_MODE_CONFIRMATION);
	}
}

int CrashReportIsCafMode(void)
{
	return s_isCafMode;
}

void CrashReportParseLaunchParam(const char *param)
{
	if (param == NULL) {
		s_isCafMode = 1;
		return;
	}

	string src(param);
	list<string> tokens;
	common::string_util::tokenize(tokens, src, 0, ',');
	if (tokens.size() == 3) {
		list<string>::iterator it = tokens.begin();
		s_titleId = it->c_str();
		++it;
		s_corefilePath = it->c_str();
		++it;
		s_uploaderMode = sce_paf_strtoul(it->c_str(), NULL, 10);
		s_isCafMode = 0;
	}
}

const char *CrashReportGetTitleId(void)
{
	return s_titleId.c_str();
}

const char *CrashReportGetCorefilePath(void)
{
	return s_corefilePath.c_str();
}

uint32_t CrashReportGetUploaderMode(void)
{
	return s_uploaderMode;
}

void CrashReportSetComment(const string &comment)
{
	s_comment = comment;
}

const string &CrashReportGetComment(void)
{
	return s_comment;
}

int CrashReportDeleteAndExit(void)
{
	vshCoredumpDeleteCrashReportCaf();
	return sceAppMgrDestroyAppByAppId(-2);
}

static void AppEventUpdateCallback(void *userData)
{
	(void)userData;
	int eventNum = 0;
	SceAppMgrAppEvent event;
	char param[1024];

	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; ++i) {
		sceAppMgrReceiveEvent(&event);
		if (event.eventId == CRASH_REPORT_APPMGR_EVENT_BOOT_PARAM)
			sceAppMgrGetAppParam(param);
	}
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	int eventNum = 0;
	SceAppMgrAppEvent event;
	char appParam[1024];

	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; ++i) {
		sceAppMgrReceiveEvent(&event);
		if (event.eventId == CRASH_REPORT_APPMGR_EVENT_BOOT_PARAM &&
		    sceAppMgrGetAppParam(appParam) == 0) {
			CrashReportParseLaunchParam(appParam);
			break;
		}
	}

	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);

	SceNetInitParam netParam;
	netParam.memory = s_netMemory;
	netParam.size = sizeof(s_netMemory);
	netParam.flags = 0;
	sceNetInit(&netParam);
	sceNetCtlInit();
	sceSslInit(0x40000);
	sceHttpInit(0x20000);

	Framework::InitParam fwParam;
	fwParam.screen_width = 960;
	fwParam.screen_height = 544;
	sceShellUtilInitEvents(0);
	fwParam.surface_pool_size = 0x400000;
	fwParam.mode = Framework::Mode_Application;

	Framework *fw = new Framework(fwParam);
	if (fw != NULL) {
		fw->LoadCommonResourceAsync(NULL);

		Plugin::InitParam pluginParam;
		pluginParam.name = "crashreport";
		pluginParam.resource_file = "vs0:app/NPXS10077/crash_report.rco";
		pluginParam.caller_name = "__main__";
		pluginParam.init_func = AppPluginInit;
		pluginParam.start_func = AppPluginStart;
		pluginParam.stop_func = NULL;
		pluginParam.exit_func = NULL;
		Plugin::LoadAsync(pluginParam, NULL, 0);

		common::MainThreadCallList::Register(AppEventUpdateCallback, NULL);
		fw->Run();
		common::MainThreadCallList::Unregister(AppEventUpdateCallback, NULL);
		delete fw;
	}

	return 0;
}
