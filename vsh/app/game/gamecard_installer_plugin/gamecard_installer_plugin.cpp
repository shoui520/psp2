/*
 * SceGameCardInstallerPlugin: module entry points and the PAF plugin lifecycle hooks.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <module/module.h>
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_plugin.h"

using namespace paf;

#define JOB_QUEUE_PRIORITY	0x100000FB
#define JOB_QUEUE_STACK_SIZE	0x4000

void gameCardInstallerRunInitArray(void);
void gameCardInstallerRunFiniArray(void);

job::JobQueue *g_gameCardInstallerJobQueue = NULL;

static int s_executeMode;

static void pluginSetParam(Plugin::InitParam2 *param)
{
}

static void pluginInit(Plugin *plugin)
{
	bool exist = false;

	s_executeMode = plugin->GetArg("execute_mode", &exist);
	if (exist && s_executeMode == GAMECARD_INSTALLER_EXECUTE_MODE_AC) {
		GameCardAcInstaller *installer = GameCardAcInstaller::Create(plugin);

		if (installer != NULL) {
			job::JobQueue::Option option;

			option.numThreads = 1;
			option.priority = JOB_QUEUE_PRIORITY;
			option.stackSize = JOB_QUEUE_STACK_SIZE;
			g_gameCardInstallerJobQueue =
				new job::JobQueue("SceGameCardInstallerPluginJobQueue", &option);
			if (g_gameCardInstallerJobQueue != NULL)
				installer->SetJobQueue(g_gameCardInstallerJobQueue);
		}
	} else {
		GameCardAppInstaller *installer = GameCardAppInstaller::Create(plugin);

		if (installer != NULL) {
			job::JobQueue::Option option;

			option.numThreads = 1;
			option.priority = JOB_QUEUE_PRIORITY;
			option.stackSize = JOB_QUEUE_STACK_SIZE;
			g_gameCardInstallerJobQueue =
				new job::JobQueue("SceGameCardInstallerPluginJobQueue", &option);
			if (g_gameCardInstallerJobQueue != NULL)
				installer->SetJobQueue(g_gameCardInstallerJobQueue);
		}
	}
}

static void pluginStart(Plugin *plugin)
{
	if (s_executeMode == GAMECARD_INSTALLER_EXECUTE_MODE_AC) {
		GameCardAcInstaller *installer = GameCardAcInstaller::Get();

		if (installer != NULL)
			installer->Start();
	} else {
		GameCardAppInstaller *installer = GameCardAppInstaller::Get();

		if (installer != NULL)
			installer->Start();
	}
}

static void pluginStop(Plugin *plugin)
{
	if (s_executeMode == GAMECARD_INSTALLER_EXECUTE_MODE_AC)
		GameCardAcInstaller::Destroy();
	else
		GameCardAppInstaller::Destroy();
}

static void pluginExit(Plugin *plugin)
{
	if (g_gameCardInstallerJobQueue != NULL) {
		g_gameCardInstallerJobQueue->WaitEmpty();
		delete g_gameCardInstallerJobQueue;
		g_gameCardInstallerJobQueue = NULL;
	}
}

static Plugin::ModuleInterface s_moduleInterface = {
	pluginSetParam,
	pluginInit,
	pluginStart,
	pluginStop,
	pluginExit
};

static __attribute__((noinline)) void setModuleInterface(Module *module)
{
	module->SetInterface(1, &s_moduleInterface);
}

extern "C" int module_start(SceSize argSize, const void *argBlock)
{
	gameCardInstallerRunInitArray();
	setModuleInterface(*static_cast<Module *const *>(argBlock));
	return 0;
}

extern "C" int module_stop(SceSize argSize, const void *argBlock)
{
	gameCardInstallerRunFiniArray();
	return 0;
}
