/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * Module entry points, CommonDialogMain work-memory bridge, and PAF plugin hooks
 * (0x81000000..0x810003DC).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <common_dialog.h>
#include <std/string.h>
#include <plugin.h>
#include <module/module.h>
#include <versatileparam/idparam.h>
#include <common/main_thread_call_list.h>
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "compat_pocketstation.h"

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

Plugin *g_compatPlugin = NULL;
static IDParam s_compatEmptyId(static_cast<uint32_t>(0));

static void compatPluginSetParam(Plugin::InitParam2 *param);
static void compatPluginInit(Plugin *plugin);
static void compatPluginStart(Plugin *plugin);
static void compatPluginStop(Plugin *plugin);
static void compatPluginExit(Plugin *plugin);

static Plugin::ModuleInterface s_moduleInterface = {
	compatPluginSetParam,
	compatPluginInit,
	compatPluginStart,
	compatPluginStop,
	compatPluginExit
};

static const InitEventFunctionEntry s_initEventHandlers[] = {
	{ NULL, NULL }
};

class CompatApiScope {
public:
	CompatApiScope(const char *apiName, SceInt32 &err)
		: m_work(NULL)
		, m_apiName(apiName)
	{
		err = CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_COMPAT);
		if (err != SCE_OK)
			return;
		m_work = static_cast<CommonDialogCompatParam *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_COMPAT));
		if (m_work == NULL) {
			err = COMPAT_DIALOG_ERROR_NO_WORK_MEMORY;
			CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_COMPAT);
			return;
		}
		sce_paf_strncpy(m_work->apiName, apiName, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		err = SCE_OK;
	}

	~CompatApiScope()
	{
		if (m_work == NULL)
			return;
		if (sce_paf_strncmp(m_work->apiName, m_apiName, sizeof(m_work->apiName)) == 0) {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_COMPAT);
		}
	}

	CommonDialogCompatParam *work() const
	{
		return m_work;
	}

private:
	CommonDialogCompatParam *m_work;
	const char *m_apiName;
};

static void OnUpdate(void *userData);

/* 0x8100029C */
static __attribute__((noinline)) void CompatDialogCallback(SceInt32 status,
	const CompatSettings *outSettings)
{
	SceInt32 ret = SCE_OK;
	CompatApiScope scope("CompatDialogCallback", ret);
	CommonDialogCompatParam *work = scope.work();
	if (ret != SCE_OK || work == NULL)
		return;

	sce_paf_memset(&work->result, 0, sizeof(work->result));
	work->result.result = status;
	if (status >= 0) {
		sce_paf_memset(&work->result, 0, sizeof(work->result));
		if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT) != 0)
			work->result.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		else
			work->result.result = status;
	}

	if (CompatMenuTerm() == 0) {
		work->abortResult = 0;
		sceClibMemcpy_safe(&work->result.settings, outSettings, sizeof(CompatSettings));
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		if (SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_COMPAT) != 0)
			*reinterpret_cast<volatile SceUInt32 *>(0) = 0;
	}
}

/* 0x810000C2 */
static __attribute__((noinline)) void OnUpdate(void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	CompatApiScope scope("OnUpdate", ret);
	CommonDialogCompatParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		if (work->state == COMPAT_DIALOG_STATE_RUNNING) {
			ret = CompatMenuOpen(&work->param, CompatDialogCallback);
			work->state = 0;
		} else if (work->state == COMPAT_DIALOG_STATE_RESUME) {
			CompatPocketStationOnResume();
			work->state = 0;
		} else if (work->state == 0 && work->abortResult == 1) {
			work->abortResult = 2;
			SceBool isAborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT);
			ret = CompatMenuAbort(isAborted);
		}
	}

	if (ret < 0) {
		sce_paf_memset(&work->result, 0, sizeof(work->result));
		work->result.result = ret;
		if (work != NULL)
			work->abortResult = 0;
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		if (SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_COMPAT) != 0)
			*reinterpret_cast<volatile SceUInt32 *>(0) = 0;
	}
}

/* 0x81000296 */
static __attribute__((noinline)) void compatPluginSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = 10;
}

/* 0x810001FE */
static __attribute__((noinline)) void compatPluginInit(Plugin *plugin)
{
	g_compatPlugin = plugin;
	plugin->SetInitEventHandler(s_initEventHandlers);
	SceInt32 ret = SCE_OK;
	CompatApiScope scope("Init", ret);
	(void)scope;
}

/* 0x81000276 */
static __attribute__((noinline)) void compatPluginStart(Plugin *plugin)
{
	(void)plugin;
	CompatMenuInitState();
	common::MainThreadCallList::Register(OnUpdate, NULL);
}

/* 0x8100028C */
static __attribute__((noinline)) void compatPluginStop(Plugin *plugin)
{
	plugin->PageCloseAll();
}

/* 0x81000294 */
static __attribute__((noinline)) void compatPluginExit(Plugin *plugin)
{
	(void)plugin;
}

/* 0x81000014 */
static __attribute__((noinline)) SceInt32 compatModuleStart(SceSize arglen, const void *argp)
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
	Module *module = *static_cast<Module *const *>(argp);
	module->SetInterface(0, &s_moduleInterface);
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x810000AE */
static __attribute__((noinline)) SceInt32 compatModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
	return SCE_KERNEL_STOP_SUCCESS;
}

/* 0x81000000 */
extern "C" int module_start(SceSize arglen, const void *argp)
{
	compatModuleStart(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x8100000A */
extern "C" int module_stop(SceSize arglen, const void *argp)
{
	compatModuleStop(arglen, argp);
	return SCE_KERNEL_STOP_SUCCESS;
}
