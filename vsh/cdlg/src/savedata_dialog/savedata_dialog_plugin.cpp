/*
 * SceSaveDataDialogPlugin (vs0:sys/external/libcdlg_savedata.suprx):
 * plugin lifecycle, work-memory polling, and result dispatch (TU 1).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <common_dialog.h>
#include <common_dialog/error.h>
#include <vsh/app/common/include/apputil/apputil_internal.h>
#include <std/string.h>
#include <std/string>
#include <plugin.h>
#include <module/module.h>
#include <versatileparam/idparam.h>
#include <common/main_thread_call_list.h>
#include <common/encoded_string.h>
#include <widget/core/event.h>
#include <widget/w_file_list.h>
#include "savedata_dialog_plugin.h"
#include "savedata_job.h"
#include "savedata_dialog_ctrl.h"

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

Plugin *g_saveDataDialogPlugin = NULL;

static Plugin::ModuleInterface s_moduleInterface;

static void OnInitEvent1(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userdata);
static void OnInitEvent2(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userdata);

static InitEventFunctionEntry s_initEventTable[] = {
	{IDParam((uint32_t)0x5FCD170Eu), OnInitEvent1},
	{IDParam((uint32_t)0x4C947543u), OnInitEvent2},
	{IDParam((uint32_t)0u), NULL}
};

/*
 * Locks SceCommonDialogMain's save-data work memory under an API tag name
 * and releases it when leaving scope.
 */
class SaveDataDialogPluginApiScope {
public:
	SaveDataDialogPluginApiScope(const char *apiName, SceInt32 &ret)
		: m_apiName(apiName), m_work(NULL)
	{
		ret = CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_SAVEDATA);
		if (ret != SCE_OK)
			return;
		m_work = (CommonDialogSaveDataParam *)CommonDialogMain::GetWorkMemory(
			COMMON_DIALOG_TYPE_SAVEDATA);
		if (m_work == NULL) {
			ret = SAVEDATA_DIALOG_ERROR_NO_WORK_MEMORY;
			CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_SAVEDATA);
			return;
		}
		sce_paf_strncpy(m_work->apiName, apiName, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		ret = SCE_OK;
	}

	~SaveDataDialogPluginApiScope()
	{
		if (m_work == NULL)
			return;
		if (sce_paf_strncmp(m_work->apiName, m_apiName, sizeof(m_work->apiName)) == 0) {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_SAVEDATA);
		}
	}

	CommonDialogSaveDataParam *work(void) const
	{
		return m_work;
	}

private:
	const char *m_apiName;
	CommonDialogSaveDataParam *m_work;
};

static void saveDataDialogInit(SceSize argSize, const void *argp);
static void saveDataDialogTerm(void);
static void saveDataDialogPluginInit(Plugin *plugin);
static void saveDataDialogPluginStart(Plugin *plugin);
static void saveDataDialogPluginStop(Plugin *plugin);
static void saveDataDialogPluginExit(Plugin *plugin);
static void saveDataDialogPluginSetParam(Plugin::InitParam2 *param);
static void OnUpdate(void *userData);
static int OnSaveDataSlotChanged(int event, SceAppUtilSaveDataSlotId slotId, void *arg);
static void SaveDataDialogCallback(SceInt32 result, SceSaveDataDialogMode mode,
	SceInt32 buttonAction, const SaveDataSlotDisplayInfo *slotInfo, void *userData);

extern "C" int module_start(SceSize arglen, const void *argp)
{
	saveDataDialogInit(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	saveDataDialogTerm();
	return SCE_KERNEL_STOP_SUCCESS;
}

static __attribute__((noinline)) void saveDataDialogInit(SceSize argSize, const void *argp)
{
	(void)argSize;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zpreinit_array; fn < __stop__Zpreinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}

	Module *module = (argp != NULL) ? *(Module *const *)argp : NULL;
	s_moduleInterface.set_param_func = saveDataDialogPluginSetParam;
	s_moduleInterface.init_func = saveDataDialogPluginInit;
	s_moduleInterface.start_func = saveDataDialogPluginStart;
	s_moduleInterface.stop_func = saveDataDialogPluginStop;
	s_moduleInterface.exit_func = saveDataDialogPluginExit;
	if (module != NULL)
		module->SetInterface(0, &s_moduleInterface);
}

static __attribute__((noinline)) void saveDataDialogTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

static __attribute__((noinline)) SceInt32 ResetResultBuffers(CommonDialogSaveDataParam *work)
{
	sce_paf_memset(&work->result, 0, sizeof(work->result));
	work->result.slotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	sce_paf_memset(&work->slotInfo, 0, sizeof(work->slotInfo));
	sce_paf_memset(&work->slotParam, 0, sizeof(work->slotParam));
	work->result.slotInfo = &work->slotInfo;
	work->slotInfo.slotParam = &work->slotParam;

	sce_paf_memset(&work->paramSfo, 0, sizeof(work->paramSfo));
	sce_paf_memset(&work->pspResult, 0, sizeof(work->pspResult));
	sce_paf_memset(&work->pspResult.dirName, 0, sizeof(work->pspResult.dirName));
	work->pspResult.paramSfo = &work->paramSfo;
	work->pspResult.buttonId = SCE_SAVEDATA_DIALOG_BUTTON_ID_INVALID;
	return 0;
}

static void WritePspResult(CommonDialogSaveDataParam *work, SceInt32 status,
	SceSaveDataDialogMode mode, SceInt32 buttonAction,
	const SaveDataSlotDisplayInfo *slotInfo)
{
	ResetResultBuffers(work);
	work->pspResult.mode = mode;
	work->pspResult.userdata = work->pspParam.userdata;

	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_SAVEDATA)) {
		work->pspResult.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		return;
	}

	if (status < 0 && status != SAVEDATA_DIALOG_ERROR_PARAM) {
		work->pspResult.result = SAVEDATA_DIALOG_ERROR_COMMON_GENERAL;
		return;
	}

	work->pspResult.result = status;
	if (status < 0 || status == SCE_COMMON_DIALOG_RESULT_ABORTED || slotInfo == NULL)
		return;
	if (buttonAction == 3 && (mode == SCE_SAVEDATA_DIALOG_MODE_FIXED ||
				  mode == SCE_SAVEDATA_DIALOG_MODE_LIST))
		return;

	work->pspResult.isExist = (slotInfo->existState == 1) ? 1u : 0u;
	{
		common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, slotInfo->dirName, common::EncodedString::Encoding_Utf16);
		const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
		sce_paf_strncpy((char *)work->pspResult.dirName.data, utf8,
			sizeof(work->pspResult.dirName.data) - 1);
		ScePafMisc_B45A7521(&enc);
	}

	if (slotInfo->existState != 0) {
		common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, slotInfo->title, common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy((char *)work->pspResult.paramSfo->title,
			ScePafMisc_A7C6AF5C(&enc), sizeof(work->pspResult.paramSfo->title) - 1);
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_7709D1B2(&enc, slotInfo->subTitle, common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy((char *)work->pspResult.paramSfo->saveDataTitle,
			ScePafMisc_A7C6AF5C(&enc),
			sizeof(work->pspResult.paramSfo->saveDataTitle) - 1);
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_7709D1B2(&enc, slotInfo->detail, common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy((char *)work->pspResult.paramSfo->detail,
			ScePafMisc_A7C6AF5C(&enc), sizeof(work->pspResult.paramSfo->detail) - 1);
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_7709D1B2(&enc, slotInfo->dirName, common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy((char *)work->pspResult.paramSfo->saveDataDirectory,
			ScePafMisc_A7C6AF5C(&enc),
			sizeof(work->pspResult.paramSfo->saveDataDirectory) - 1);
		ScePafMisc_B45A7521(&enc);

		work->pspResult.paramSfo->parentalLev = (SceUInt8)slotInfo->userParam;
	}
}

static void WriteVitaResult(CommonDialogSaveDataParam *work, SceInt32 status,
	SceSaveDataDialogMode mode, SceInt32 buttonAction,
	const SaveDataSlotDisplayInfo *slotInfo)
{
	ResetResultBuffers(work);
	work->result.mode = mode;
	work->result.userdata = work->param.userdata;
	work->result.buttonId = SCE_SAVEDATA_DIALOG_BUTTON_ID_INVALID;

	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_SAVEDATA)) {
		work->result.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		return;
	}

	if (status < 0 && status != SAVEDATA_DIALOG_ERROR_PARAM) {
		work->result.result = SAVEDATA_DIALOG_ERROR_COMMON_GENERAL;
		return;
	}

	work->result.result = status;
	if (status < 0 || status == SCE_COMMON_DIALOG_RESULT_ABORTED || slotInfo == NULL)
		return;
	if (buttonAction == 3 && (mode == SCE_SAVEDATA_DIALOG_MODE_FIXED ||
				  mode == SCE_SAVEDATA_DIALOG_MODE_LIST))
		return;

	work->result.slotId = slotInfo->slotId;
	work->result.slotInfo->isExist = (slotInfo->existState == 1) ? 1u : 0u;
	if (slotInfo->existState != 0) {
		SceAppUtilSaveDataSlotParam *outParam = work->result.slotInfo->slotParam;
		common::EncodedString enc;

		ScePafMisc_7709D1B2(&enc, slotInfo->title, common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy((char *)outParam->title, ScePafMisc_A7C6AF5C(&enc),
			sizeof(outParam->title));
		ScePafMisc_B45A7521(&enc);
		outParam->title[sizeof(outParam->title) - 1] = '\0';

		ScePafMisc_7709D1B2(&enc, slotInfo->subTitle, common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy((char *)outParam->subTitle, ScePafMisc_A7C6AF5C(&enc),
			sizeof(outParam->subTitle));
		ScePafMisc_B45A7521(&enc);
		outParam->subTitle[sizeof(outParam->subTitle) - 1] = '\0';

		ScePafMisc_7709D1B2(&enc, slotInfo->detail, common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy((char *)outParam->detail, ScePafMisc_A7C6AF5C(&enc),
			sizeof(outParam->detail));
		ScePafMisc_B45A7521(&enc);
		outParam->detail[sizeof(outParam->detail) - 1] = '\0';

		ScePafMisc_09BAD2FF(&enc, slotInfo->iconPath, common::EncodedString::Encoding_Utf8);
		sce_paf_strncpy((char *)outParam->iconPath, ScePafMisc_A7C6AF5C(&enc),
			sizeof(outParam->iconPath));
		ScePafMisc_B45A7521(&enc);
		outParam->iconPath[sizeof(outParam->iconPath) - 1] = '\0';

		outParam->status = (SceAppUtilSaveDataSlotStatus)slotInfo->status;
		outParam->userParam = slotInfo->userParam;
		outParam->sizeKiB = slotInfo->sizeKiB;
		outParam->modifiedTime = slotInfo->modifiedTime;
	}
}

static void MapButtonActionToResult(SceSaveDataDialogMode mode, SceInt32 buttonAction,
	SceInt32 *outResult, SceInt32 *outButtonId)
{
	switch (mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		if (buttonAction == 3)
			*outResult = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		if (buttonAction == 2)
			*outButtonId = SCE_SAVEDATA_DIALOG_BUTTON_ID_OK;
		else if (buttonAction == 3)
			*outResult = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
		else if (buttonAction == 4)
			*outButtonId = SCE_SAVEDATA_DIALOG_BUTTON_ID_YES;
		else if (buttonAction == 5)
			*outButtonId = SCE_SAVEDATA_DIALOG_BUTTON_ID_NO;
		break;
	default:
		break;
	}
}

static void OnUpdate(void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	SaveDataDialogPluginApiScope scope("OnUpdate", ret);
	CommonDialogSaveDataParam *work = scope.work();

	if (ret == SCE_OK) {
		if ((work->requestFlags & SAVEDATA_DIALOG_FLAG_PARAM) != 0) {
			if (work->isPsp == 1) {
				ret = ValidatePspSaveDataParam(&work->pspParam, 0);
				if (ret < 0) {
					if (ret == SAVEDATA_DIALOG_ERROR_PARAM)
						PrintSaveDataParamError();
				} else {
					ret = OpenPspSaveDataDialog(&work->pspParam,
						SaveDataDialogCallback, SAVEDATA_DIALOG_CALLBACK_TAG);
				}
			} else {
				ret = ValidateSaveDataParam(&work->param, 0);
				if (ret < 0) {
					if (ret == SAVEDATA_DIALOG_ERROR_PARAM)
						PrintSaveDataParamError();
				} else {
					ret = OpenVitaSaveDataDialog(&work->param,
						SaveDataDialogCallback, SAVEDATA_DIALOG_CALLBACK_TAG);
				}
			}
			work->requestFlags &= ~SAVEDATA_DIALOG_FLAG_PARAM;
		}

		if (ret == SCE_OK && (work->requestFlags & SAVEDATA_DIALOG_FLAG_CONTINUE) != 0) {
			if (work->isPsp == 1) {
				ret = ValidatePspSaveDataParam(&work->pspParam, 1);
				if (ret < 0) {
					if (ret == SAVEDATA_DIALOG_ERROR_PARAM)
						PrintSaveDataParamError();
				} else {
					ret = OpenPspSaveDataDialog(&work->pspParam,
						SaveDataDialogCallback, SAVEDATA_DIALOG_CALLBACK_TAG);
				}
			} else {
				ret = ValidateSaveDataParam(&work->param, 1);
				if (ret < 0) {
					if (ret == SAVEDATA_DIALOG_ERROR_PARAM)
						PrintSaveDataParamError();
				} else {
					ret = OpenVitaSaveDataDialog(&work->param,
						SaveDataDialogCallback, SAVEDATA_DIALOG_CALLBACK_TAG);
				}
			}
			work->requestFlags &= ~SAVEDATA_DIALOG_FLAG_CONTINUE;
		}

		if (ret == SCE_OK) {
			if ((work->requestFlags & SAVEDATA_DIALOG_FLAG_FINISH) != 0) {
				if (ValidateSaveDataFinishParam(&work->finishParam) != 0) {
					PrintSaveDataParamError();
					ret = SAVEDATA_DIALOG_ERROR_PARAM;
				} else {
					DestroySaveDataDialog();
					common::MainThreadCallList::Unregister(OnUpdate, NULL);
					SceInt32 closeRet = SceCommonDialogMain_05EFC635(
						COMMON_DIALOG_TYPE_SAVEDATA);
					if (closeRet != SCE_OK)
						__builtin_trap();
					ret = SCE_OK;
				}
				work->requestFlags &= ~SAVEDATA_DIALOG_FLAG_FINISH;
			} else {
				if ((work->requestFlags & SAVEDATA_DIALOG_FLAG_SUB_CLOSE) != 0) {
					work->requestFlags &= ~SAVEDATA_DIALOG_FLAG_SUB_CLOSE;
					ret = SCE_OK;
				}
				if ((work->requestFlags & SAVEDATA_DIALOG_FLAG_PROGRESS_INC) != 0) {
					if (GetSaveDataDialogInstance() != NULL)
						GetSaveDataDialogInstance()->IncrementProgressBar(
							work->progressBarTarget,
							work->progressBarRate);
					work->requestFlags &= ~SAVEDATA_DIALOG_FLAG_PROGRESS_INC;
					ret = SCE_OK;
				}
				if ((work->requestFlags & SAVEDATA_DIALOG_FLAG_PROGRESS_SET) != 0) {
					if (GetSaveDataDialogInstance() != NULL)
						GetSaveDataDialogInstance()->SetProgressBarValue(
							work->progressBarTarget,
							work->progressBarRate);
					work->requestFlags &= ~SAVEDATA_DIALOG_FLAG_PROGRESS_SET;
					ret = SCE_OK;
				}
				if (work->closeRequested == 1) {
					bool isAborted = SceCommonDialogMain_75F10F83(
						COMMON_DIALOG_TYPE_SAVEDATA);
					ret = CloseSaveDataDialog(isAborted);
					work->closeRequested = 2;
				}
			}
		}
	}

	if (ret < 0) {
		if (work->isPsp == 1)
			WritePspResult(work, ret, work->pspParam.mode, 0, NULL);
		else
			WriteVitaResult(work, ret, work->param.mode, 0, NULL);
		work->closeRequested = 0;
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceInt32 closeRet = SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_SAVEDATA);
		if (closeRet != SCE_OK)
			__builtin_trap();
	}
}

static void saveDataDialogPluginInit(Plugin *plugin)
{
	g_saveDataDialogPlugin = plugin;
	plugin->SetInitEventHandler(s_initEventTable);

	paf::string emptyPath("");
	ui::filelist::Manager::InitParam initParam(emptyPath);
	ui::filelist::Manager::Initialize(initParam);

	SceInt32 ret = SCE_OK;
	SaveDataDialogPluginApiScope scope("Init", ret);
	(void)ret;
}

static void saveDataDialogPluginStart(Plugin *plugin)
{
	common::MainThreadCallList::Register(OnUpdate, NULL);
	SceAppUtil_CD0E5C59(OnSaveDataSlotChanged, NULL);

	PluginJobQueueConfig queueConfig;
	queueConfig.surfacePool = NULL;
	queueConfig.decodeHeap = plugin->m_private_heap;
	queueConfig.dataLoadHeap = plugin->m_private_heap;
	queueConfig.reserved = NULL;
	queueConfig.jobQueue = NULL;
	PluginJobQueue::Initialize(&queueConfig);
	CommonDialogMain::ShowDimmer();
}

static void saveDataDialogPluginStop(Plugin *plugin)
{
	(void)plugin;
	DestroySaveDataDialog();
	SceAppUtil_CD0E5C59(NULL, NULL);
}

static void saveDataDialogPluginExit(Plugin *plugin)
{
	(void)plugin;
	g_saveDataDialogPlugin = NULL;
	ui::filelist::Manager::Finalize();
	{
		SceInt32 ret = SCE_OK;
		SaveDataDialogPluginApiScope scope("Exit", ret);
		if (ret == SCE_OK && scope.work() != NULL)
			SceCommonDialogMain_68330971(COMMON_DIALOG_TYPE_SAVEDATA,
				SAVEDATA_DIALOG_SUB_STATUS_NONE);
	}
	PluginJobQueue::Finalize();
	SceAppUtil_C0418B1C(202);
}

static void saveDataDialogPluginSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = 6;
}

static void OnInitEvent1(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
}

static void OnInitEvent2(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
}

static int OnSaveDataSlotChanged(int event, SceAppUtilSaveDataSlotId slotId, void *arg)
{
	(void)arg;
	if (event == SCE_APPUTIL_INTERNAL_EVENT_SAVEDATA_SLOT) {
		if (GetSaveDataDialogInstance() != NULL)
			GetSaveDataDialogInstance()->OnSlotUpdated(slotId);
	}
	return SCE_OK;
}

static void SaveDataDialogCallback(SceInt32 result, SceSaveDataDialogMode mode,
	SceInt32 buttonAction, const SaveDataSlotDisplayInfo *slotInfo, void *userData)
{
	(void)userData;
	{
		SceInt32 lockRet = SCE_OK;
		SaveDataDialogPluginApiScope scope("SaveDataDialogCallback", lockRet);
		CommonDialogSaveDataParam *work = scope.work();
		if (lockRet == SCE_OK && work != NULL) {
			if (work->isPsp == 1) {
				WritePspResult(work, result, mode, buttonAction, slotInfo);
				if (work->pspResult.result == SCE_COMMON_DIALOG_RESULT_OK)
					MapButtonActionToResult(mode, buttonAction,
						&work->pspResult.result, &work->pspResult.buttonId);
			} else {
				WriteVitaResult(work, result, mode, buttonAction, slotInfo);
				if (work->result.result == SCE_COMMON_DIALOG_RESULT_OK)
					MapButtonActionToResult(mode, buttonAction,
						&work->result.result, &work->result.buttonId);
			}
			work->closeRequested = 0;
			if (!SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_SAVEDATA))
				SceCommonDialogMain_68330971(COMMON_DIALOG_TYPE_SAVEDATA,
					SAVEDATA_DIALOG_SUB_STATUS_FINISHED);
		}
	}

	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_SAVEDATA) ||
	    result == SAVEDATA_DIALOG_ERROR_PARAM) {
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceInt32 closeRet = SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_SAVEDATA);
		if (closeRet != SCE_OK)
			__builtin_trap();
	}
}
