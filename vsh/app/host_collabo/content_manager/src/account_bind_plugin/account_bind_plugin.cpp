/*
 * account_bind_plugin.cpp: Lifecycle and interface registration for the
 * SceContentManager account_bind_plugin.
 * Sony path:
 *   vsh/app/host_collabo/content_manager/src/account_bind_plugin/account_bind_plugin.cpp
 * 3.650.011-TOOL: 0x81013E56..0x810140EC
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <libkernel/libkernel.h>
#include <np.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <std/string.h>

#include "account_bind_plugin.h"

using namespace paf;

static const char *kPluginSourcePath =
	"W:\\Build\\" CM_BUILD_ID
	"\\vsh\\app\\host_collabo\\content_manager\\src\\account_bind_plugin\\account_bind_plugin.cpp";

static inline __attribute__((always_inline)) const char *pluginBasename(const char *path)
{
	return CM_BASENAME(path);
}

static AccountBind *s_accountBind = NULL;

static void accountBindStart(AccountBindCallback callback, void *userData)
{
	if (s_accountBind != NULL)
		s_accountBind->Start(callback, userData);
}

static void accountBindStop(void)
{
	if (s_accountBind != NULL)
		s_accountBind->Stop();
}

static AccountBindPluginInterface s_accountBindInterface = {
	accountBindStart,
	accountBindStop,
};

static void accountBindCheckCallback(void *userData)
{
	(void)userData;
	sceNpCheckCallback();
}

static void account_bind_plugin_set_param(Plugin::InitParam2 *param)
{
	(void)param;
}

void accountBindInitJobQueue(void)
{
	mtpJobQueueInit(NULL);
}

static void account_bind_plugin_init(Plugin *plugin)
{
	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
	if (ret != 0) {
		sceClibPrintf("%s %s():%d ", pluginBasename(kPluginSourcePath),
			      "account_bind_plugin_init", 76);
		sceClibPrintf("sceSysmoduleLoadModule(SCE_SYSMODULE_NP) failed %X.\n", ret);
		return;
	}

	sceNpInit(NULL, NULL);
	if (s_accountBind == NULL)
		s_accountBind = new AccountBind(plugin);
	accountBindInitJobQueue();
	plugin->SetInterface(1, &s_accountBindInterface);
}

static void account_bind_plugin_start(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Register(accountBindCheckCallback, NULL);
}

static void account_bind_plugin_stop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(accountBindCheckCallback, NULL);
	if (s_accountBind != NULL)
		s_accountBind->Stop();
}

/* 0x81014116 */
void accountBindFiniJobQueue(void)
{
	mtpJobQueueFini();
}

static void account_bind_plugin_exit(Plugin *plugin)
{
	(void)plugin;
	if (s_accountBind != NULL) {
		accountBindFiniJobQueue();
		delete s_accountBind;
		s_accountBind = NULL;
	}
	sceNpTerm();
	sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
}

void AccountBindLoadPlugin(Plugin::LoadFinishCallback callback)
{
	Plugin::InitParam param;
	param.name = "account_bind_plugin";
	param.resource_file = "vs0:app/NPXS10026/account_bind_plugin.rco";
	param.caller_name = "__main__";
	param.set_param_func = account_bind_plugin_set_param;
	param.init_func = account_bind_plugin_init;
	param.start_func = account_bind_plugin_start;
	param.stop_func = account_bind_plugin_stop;
	param.exit_func = account_bind_plugin_exit;
	Plugin::LoadAsync(param, callback, 0);
}
