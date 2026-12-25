/*
 * SceSettings entry point, process parameters, PRNG init, and background module loader.
 * SETTINGS_MINI builds SceMiniSettings (NPXS10104), which has less memory to itself.
 * Covers 0x81000000..0x81000490 (CEX).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <framework.h>
#include <plugin.h>
#include <job/job.h>
#include <common/shared_ptr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <shell_svc/shell_util.h>
#include <bXCe/bxce_internal.h>
#include "system_settings_main.h"

extern "C" {
int sceKernelGetRandomNumber(void *output, SceSize size);

#ifdef SETTINGS_MINI
extern const char sceProcessName[] = "SceMiniSettings";
extern const char sceUserMainThreadName[] = "SceMiniSettingsMain";
#else
extern const char sceProcessName[] = "SceSettings";
extern const char sceUserMainThreadName[] = "SceSettingsMain";
#endif
extern const int sceUserMainThreadPriority = 0x100000F3;
unsigned int sceLibcHeapSize = 0x40000;
}

using namespace paf;

namespace {

static unsigned char s_prngXKey[20];
static unsigned char s_prngXSeed[20];
static SceUID s_prngMutex = 0;
static job::JobQueue *s_moduleLoadQueue = NULL;
static SceUID s_settingsCoreModId = -1;
static bXCe::MemAllocator *s_bxceAllocator = NULL;

class SettingsBxceAllocator : public bXCe::MemAllocator {
public:
	SettingsBxceAllocator()
	{
	}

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

class SettingsModuleLoadJobItem : public job::JobItem {
public:
	SettingsModuleLoadJobItem() : job::JobItem("SceSettingsModuleLoadJobItem", NULL)
	{
	}

	virtual ~SettingsModuleLoadJobItem()
	{
	}

	virtual int Run()
	{
		int status;

		sceShellUtilInitEvents(0);
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE);
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);

		s_settingsCoreModId = sceKernelLoadStartModule(
			"vs0:app/NPXS10015/system_settings_core.suprx",
			0, NULL, 0, NULL, &status);
		if (s_settingsCoreModId >= 0) {
			s_bxceAllocator = new SettingsBxceAllocator();
			ScebXCe_EB4E6C8D(s_bxceAllocator, NULL);
		}
		return 0;
	}

	virtual void Finish(int result)
	{
		(void)result;
	}
};

int settingsPrngCallback(unsigned char *buf, int len)
{
	int ret = sceKernelLockMutex(s_prngMutex, 1, NULL);
	if (ret != 0)
		return ret;

	unsigned char block[20];
	int pos = 0;
	while (pos < len) {
		settingsPrngFips186Step(block, s_prngXKey, s_prngXSeed);
		int rem = len - pos;
		int copyLen = rem < 20 ? rem : 20;
		sce_paf_memcpy(buf + pos, block, copyLen);
		pos += 20;
	}
	return sceKernelUnlockMutex(s_prngMutex, 1);
}

} /* namespace */

int settingsPrngInit(void)
{
	SceUID uid = sceKernelCreateMutex("SceSettings PRNG", 0, 0, NULL);
	s_prngMutex = uid;
	if (uid < 0)
		return uid;

	int ret = sceKernelGetRandomNumber(s_prngXSeed, sizeof(s_prngXSeed));
	if (ret < 0) {
		sceKernelDeleteMutex(s_prngMutex);
		return ret;
	}

	ret = sceKernelGetRandomNumber(s_prngXKey, sizeof(s_prngXKey));
	if (ret < 0) {
		sceKernelDeleteMutex(s_prngMutex);
		return ret;
	}

	settingsPrngSetCallback(settingsPrngCallback);
	return ret;
}

int settingsPrngTerm(void)
{
	return sceKernelDeleteMutex(s_prngMutex);
}

namespace {

void emptyLoadCallback(void)
{
}

void emptyPluginCallback(Plugin *plugin)
{
	(void)plugin;
}

void emptySetParamCallback(Plugin::InitParam2 *param)
{
	(void)param;
}

} /* namespace */

void settingsModuleUnload(void)
{
	if (s_settingsCoreModId >= 0) {
		int status;
		sceKernelStopUnloadModule(s_settingsCoreModId, 0, NULL, 0, NULL, &status);
		s_settingsCoreModId = -1;
	}
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);
	SceShellUtilUketorne_FB551721();
	if (s_bxceAllocator != NULL) {
		delete s_bxceAllocator;
		s_bxceAllocator = NULL;
	}
}

void settingsModuleLoadStart(void)
{
	job::JobQueue::Option opt;
	opt.priority = 0x10000104;
	s_moduleLoadQueue = new job::JobQueue("SceSettingsModuleLoadJob", &opt);

	common::SharedPtr<job::JobItem> item(new SettingsModuleLoadJobItem());
	s_moduleLoadQueue->Enqueue(item);
}

void settingsWaitModuleLoad(void)
{
	s_moduleLoadQueue->WaitEmpty();
	if (s_moduleLoadQueue != NULL)
		delete s_moduleLoadQueue;
	s_moduleLoadQueue = NULL;
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	settingsPrngInit();
	settingsModuleLoadStart();

	Framework::InitParam fwParam;
	fwParam.mode = Framework::Mode_Application;
#ifdef SETTINGS_MINI
	fwParam.surface_pool_size = (uint32_t)(1.35 * 1024 * 1024);
	fwParam.text_surface_pool_size = 0x80000;
	fwParam.graph_heap_size_on_main_memory = 0x80000;
#else
	fwParam.surface_pool_size += 0x200000;
#endif
	fwParam.allow_button_control = true;
	fwParam.screen_orientation_mode = 7;

	Framework *fw = new Framework(fwParam);
	fw->LoadCommonResourceAsync(emptyLoadCallback);

	Plugin::InitParam pluginParam;
	pluginParam.name = "system_settings_main";
	pluginParam.resource_file = "vs0:app/NPXS10015/system_settings_main.rco";
	pluginParam.caller_name = "__main__";
	pluginParam.set_param_func = emptySetParamCallback;
	pluginParam.init_func = systemSettingsMainInit;
	pluginParam.start_func = systemSettingsMainStart;
	pluginParam.stop_func = systemSettingsMainStop;
	pluginParam.exit_func = systemSettingsMainExit;

	Plugin::LoadAsync(pluginParam, emptyPluginCallback, Plugin::LoadUnloadOption_None);

	fw->Run();
	if (fw != NULL)
		delete fw;

	settingsModuleUnload();
	settingsPrngTerm();
	return 0;
}
