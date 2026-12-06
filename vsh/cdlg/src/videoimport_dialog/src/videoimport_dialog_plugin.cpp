/*
 * SceVideoImportDialogPlugin (vs0:sys/external/libcdlg_videoimport.suprx):
 * plugin entry points, CommonDialogMain work-memory bridge, SceVideoImportDialog,
 * VideoImportMainPage, SceVideoImportVideoGetResultJob, and ConvertVideoPathToMount.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <common_dialog.h>
#include <videoimport_dialog.h>
#include <std/new>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <math/ngp/v4.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <file/localfile.h>
#include <datetime/datetime.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/core/animlistener.h>
#include <widget/w_scene.h>
#include <widget/w_plane.h>
#include <widget/w_corner_button.h>
#include <widget/w_file_list.h>
#ifndef DBUTIL_IMPORT_ADDREF
#define DBUTIL_IMPORT_ADDREF
#endif
#include "dbutil/connection.h"
#include "dbutil/rowid_result.h"
#include "dbutil/record.h"
#include "dbutil/value.h"
#include "filelist/db_manager.h"
#include "video_cell_source.h"
#include "videoimport_dialog_plugin.h"

extern "C" {
#include "../../../../paf/src/std/stdc++/atexit.h"
int sceAppMgrMmsMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrAppParamGetString(SceUID pid, int param, char *buf, SceSize size);
}

using namespace paf;
using namespace filelist;
using namespace videoimport;

#define VIDEOIMPORT_DEFAULT_BG_COLOR		{ 0x26, 0x28, 0x28, 0xFF }

#define VIDEOIMPORT_PAGE_MAIN_ID		0xA5FE572Au
#define VIDEOIMPORT_WIDGET_BG_ID		0x9C9138BFu
#define VIDEOIMPORT_WIDGET_CONTAINER_ID		0x61A8CEA0u
#define VIDEOIMPORT_WIDGET_BACK_BTN_ID		0xA97AFCDAu
#define VIDEOIMPORT_WIDGET_CANCEL_BTN_ID	0xC74A06B0u
#define VIDEOIMPORT_SELECT_BAR_TEMPLATE_ID	0xF6DC2E7Fu
#define VIDEOIMPORT_SELECT_BAR_WIDGET_ID	0x261CABBBu
#define VIDEOIMPORT_SELECT_BAR_IMPORT_BTN_ID	0x3294CFABu
#define VIDEOIMPORT_SELECT_BAR_CLEAR_BTN_ID	0x11A6FB3Bu
#define VIDEOIMPORT_TITLE_BG_INFOBAR_ID		0xFA27B116u
#define VIDEOIMPORT_TITLE_ITEM_INFOBAR_ID	0xC1B56018u
#define VIDEOIMPORT_TITLE_BG_FULL_ID		0xFDD1A817u
#define VIDEOIMPORT_TITLE_ITEM_FULL_ID		0xDD83EF7Cu
#define VIDEOIMPORT_MSG_TOP_TITLE_ID		0xD4DF4C79u
#define VIDEOIMPORT_MSG_ALL_TITLE_ID		0x6D110058u
#define VIDEOIMPORT_MSG_FOLDERS_TITLE_ID	0xEC7F98D1u
#define VIDEOIMPORT_MSG_INFO_TITLE_ID		0x87A898A2u
#define VIDEOIMPORT_MSG_ERR_NO_VIDEO_ID		0xDC27698Fu
#define VIDEOIMPORT_MSG_ERR_GENERIC_ID		0xC51AA4A4u
#define VIDEOIMPORT_KEY_CANCEL_MASK		32u
#define VIDEOIMPORT_REG_PARENTAL_LEVEL_KEY	0x00711659u

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

static const SceUInt32 kRequiredInternalModules[3] = {
	0x80000009u,
	0x8000000Au,
	0x80000023u
};

static const IDParam kEmptyInfoTemplateId("template_empty_info");
static const math::v4 kScreenFullSize(960.0f, 544.0f, 0.0f, 0.0f);
static const math::v4 kListSizeWithInfobar(960.0f, 448.0f, 0.0f, 0.0f);
static const math::v4 kListSizeNoInfobar(960.0f, 480.0f, 0.0f, 0.0f);
static const math::v4 kListPosWithInfobar(0.0f, 224.0f, 0.0f, 0.0f);
static const math::v4 kListPosNoInfobar(0.0f, 256.0f, 0.0f, 0.0f);
static const math::v4 kCancelBtnPosWithInfobar(-448.0f, 208.0f, 0.0f, 0.0f);
static const math::v4 kCancelBtnPosNoInfobar(-448.0f, 240.0f, 0.0f, 0.0f);
static const math::v4 kInfobarSize(960.0f, 32.0f, 0.0f, 0.0f);

static SceVideoImportDialog *s_dialog = NULL;
static SceInt32 s_sysmoduleError = SCE_OK;
static Plugin::ModuleInterface s_moduleInterface;

static void videoImportPluginSetParam(Plugin::InitParam2 *param);
static void videoImportPluginInit(Plugin *plugin);
static void videoImportPluginStart(Plugin *plugin);
static void videoImportPluginStop(Plugin *plugin);
static void videoImportPluginExit(Plugin *plugin);
static void OnUpdate(void *userData);

/* Libsysmodule internal load/unload convenience wrappers (0x8102E904, 0x8102E918). */
static __attribute__((noinline)) SceInt32 LoadInternalModuleWithArg(
	SceUInt32 id, SceSize args, void *argp, SceUInt32 flags, int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleLoadModuleInternalWithArg(id, args, argp, &opt);
}

static __attribute__((noinline)) SceInt32 UnloadInternalModuleWithArg(
	SceUInt32 id, SceSize args, void *argp, SceUInt32 flags, int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleUnloadModuleInternalWithArg(id, args, argp, &opt);
}

/* Scoped work-memory lock matching Sony's CommonDialogApiScope protocol. */
class VideoImportApiScope {
public:
	VideoImportApiScope(const char *apiName, SceInt32 &err)
		: m_err(err),
		  m_apiName(apiName),
		  m_work(NULL)
	{
		err = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_VIDEOIMPORT);
		if (err != SCE_OK)
			return;
		m_work = (CommonDialogVideoImportParam *)
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_VIDEOIMPORT);
		if (m_work == NULL) {
			err = VIDEOIMPORT_DIALOG_ERROR_NO_WORK_MEMORY;
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_VIDEOIMPORT);
			return;
		}
		sce_paf_strncpy(m_work->apiName, apiName, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		err = SCE_OK;
	}

	~VideoImportApiScope()
	{
		if (m_work == NULL)
			return;
		SceInt32 ret;
		if (sce_paf_strncmp(m_work->apiName, m_apiName, sizeof(m_work->apiName)) != 0) {
			ret = VIDEOIMPORT_DIALOG_ERROR_API_NAME;
		} else {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			ret = SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_VIDEOIMPORT);
			if (ret == SCE_OK)
				return;
		}
		if (m_err == SCE_OK)
			m_err = ret;
	}

	CommonDialogVideoImportParam *work() const
	{
		return m_work;
	}

private:
	SceInt32 &m_err;
	const char *m_apiName;
	CommonDialogVideoImportParam *m_work;
};

/* 0x810000C0 */
static __attribute__((noinline)) SceInt32 GetImportParam(SceVideoImportDialogParam *outParam)
{
	SceInt32 ret = SCE_OK;
	{
		VideoImportApiScope scope("GetImportParam", ret);
		if (ret == SCE_OK)
			sce_paf_memcpy(outParam, &scope.work()->param, sizeof(*outParam));
	}
	return ret;
}

/* 0x81000156 */
static __attribute__((noinline)) SceInt32 GetCommonParam(SceInt32 *outInfobarShown,
							 SceCommonDialogColor *outBgColor)
{
	SceInt32 ret = SCE_OK;
	{
		VideoImportApiScope scope("GetCommonParam", ret);
		if (ret == SCE_OK) {
			*outInfobarShown = scope.work()->infobarShown;
			*outBgColor = scope.work()->bgColor;
		}
	}
	return ret;
}

static inline void FinishCommonDialog(CommonDialogVideoImportParam *work,
				      const SceVideoImportDialogResult *result,
				      const char *funcName,
				      unsigned int line)
{
	sce_paf_memcpy(&work->result, result, sizeof(work->result));
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	if (SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_VIDEOIMPORT) != SCE_OK) {
		sceClibPrintf("\n%s:%u: ASSERTION FAILURE in %s",
			      "videoimport_dialog_plugin.cpp", line, funcName);
		__breakpoint(0);
	}
}

/* 0x81000208 */
static void VideoImportDialogCallback(const SceVideoImportDialogResult *result, void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	VideoImportApiScope scope("VideoImportDialogCallback", ret);
	if (ret == SCE_OK)
		FinishCommonDialog(scope.work(), result, "VideoImportDialogCallback", 248);
}

/* 0x810002B2 */
static void OnUpdate(void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	VideoImportApiScope scope("OnUpdate", ret);
	if (ret < 0 || (ret == SCE_OK && SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_VIDEOIMPORT))) {
		SceVideoImportDialogResult abortResult;
		sce_paf_memset(&abortResult, 0, sizeof(abortResult));
		abortResult.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		FinishCommonDialog(scope.work(), &abortResult, "OnUpdate", 302);
	}
}

/* 0x81000F16 */
__attribute__((noinline))
SceInt32 LoadRequiredInternalModules(bool standalone)
{
	SceInt32 mode = Framework::Instance()->GetMode();
	for (SceUInt32 i = 0; i < 3; ++i) {
		SceUInt32 modId = kRequiredInternalModules[i];
		if (mode == 5) {
			int status = 0;
			LoadInternalModuleWithArg(modId, 0, NULL, 16, &status);
		} else if (!standalone) {
			SceInt32 loaded = sceSysmoduleIsLoadedInternal(modId);
			if (loaded < 0) {
				s_sysmoduleError = loaded;
				return loaded;
			}
		}
	}
	return SCE_OK;
}

/* 0x81000F96 */
__attribute__((noinline))
void UnloadRequiredInternalModules()
{
	SceInt32 mode = Framework::Instance()->GetMode();
	for (SceInt32 i = 2; i >= 0; --i) {
		if (mode == 5) {
			int status = 0;
			UnloadInternalModuleWithArg(kRequiredInternalModules[i], 0, NULL, 0, &status);
		}
	}
}

/* 0x810003AA */
static void videoImportPluginInit(Plugin *plugin)
{
	SceInt32 processType = (SceInt32)plugin->GetArg("process_type", NULL);
	LoadRequiredInternalModules(processType == 0x10000);

	s_dialog = new SceVideoImportDialog(plugin);
	if (s_dialog != NULL) {
		SceInt32 infobarShown = 0;
		SceCommonDialogColor bgColor = VIDEOIMPORT_DEFAULT_BG_COLOR;

		if (processType == 0) {
			SceVideoImportDialogParam param;
			GetCommonParam(&infobarShown, &bgColor);
			GetImportParam(&param);
			s_dialog->SetImportParam(&param, VideoImportDialogCallback, NULL);
		}
		s_dialog->SetCommonParam(infobarShown, &bgColor);
		s_dialog->Init(plugin);
	}
}

/* 0x810004A2 */
static void videoImportPluginStart(Plugin *plugin)
{
	if (s_dialog != NULL)
		s_dialog->Start(plugin);

	SceInt32 processType = (SceInt32)plugin->GetArg("process_type", NULL);
	if (processType == 0) {
		common::MainThreadCallList::Register(OnUpdate, NULL);
		SceCommonDialogMain_877BB562();
	}
}

/* 0x81000524 */
static void videoImportPluginStop(Plugin *plugin)
{
	if (s_dialog != NULL)
		s_dialog->Stop(plugin);
}

/* 0x8100053C */
static void videoImportPluginExit(Plugin *plugin)
{
	if (s_dialog != NULL) {
		s_dialog->Exit(plugin);
		delete s_dialog;
	}
	s_dialog = NULL;
	UnloadRequiredInternalModules();
}

/* 0x81000576 */
static void videoImportPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x81000014 */
static __attribute__((noinline)) void runModuleInit(SceSize arglen, const void *argp)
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

	Module *mod = *(Module *const *)argp;
	s_moduleInterface.set_param_func = videoImportPluginSetParam;
	s_moduleInterface.init_func = videoImportPluginInit;
	s_moduleInterface.start_func = videoImportPluginStart;
	s_moduleInterface.stop_func = videoImportPluginStop;
	s_moduleInterface.exit_func = videoImportPluginExit;
	mod->SetInterface(0, &s_moduleInterface);
}

/* 0x810000AE */
static __attribute__((noinline)) void runModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	runModuleInit(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	runModuleStop(arglen, argp);
	return SCE_KERNEL_STOP_SUCCESS;
}

/* 0x81003854 */
SceInt32 ConvertVideoPathToMount(char *path, SceSize size)
{
	const char *prefix = "ux0:/video";
	SceSize prefixLen = static_cast<SceSize>(sce_paf_strlen(prefix));
	if (sce_paf_strncmp(path, prefix, prefixLen) != 0)
		return -1;

	paf::string suffix(path + sce_paf_strlen(prefix));
	paf::string mapped = paf::string("video0:") + suffix;
	sce_paf_strncpy(path, mapped.c_str(), size);
	return 0;
}

/* --- SceVideoImportDialog --- */

/* 0x81000578 */
SceVideoImportDialog::SceVideoImportDialog(Plugin *plugin)
	: EventListener(),
	  PluginApp(plugin),
	  m_standalone(false),
	  m_mounted(false),
	  m_mainPage(plugin),
	  m_callback(NULL),
	  m_callbackUserData(NULL),
	  m_msgDialog(),
	  m_jobSlots()
{
	m_jobSlots.Grow(1);
	m_jobSlots.SetRemovedFunction(JobRemovedCallback, this);
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
	sce_paf_memset(&m_param, 0, sizeof(m_param));
	sce_paf_memset(&m_result, 0, sizeof(m_result));
	m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	m_result.importedItemNum = 0;
}

/* 0x81000618 / 0x81000666 */
SceVideoImportDialog::~SceVideoImportDialog()
{
}

/* 0x810006BA */
__attribute__((noinline))
SceInt32 SceVideoImportDialog::SetCommonParam(SceInt32 infobarShown,
					      const SceCommonDialogColor *bgColor)
{
	math::v4 color(
		(float)bgColor->r / 255.0f,
		(float)bgColor->g / 255.0f,
		(float)bgColor->b / 255.0f,
		(float)bgColor->a / 255.0f);
	m_mainPage.SetCommonParam(infobarShown, color);
	return SCE_OK;
}

/* 0x8100073E */
SceInt32 SceVideoImportDialog::SetImportParam(const SceVideoImportDialogParam *param,
					      VideoImportResultCallback callback,
					      void *userData)
{
	SceInt32 mode = param->mode;
	SceUInt32 visibleCategory = param->visibleCategory;
	SceUInt32 filterType = param->filterType;
	SceUInt32 titleIdNum = param->filterTitleIdNum;

	paf::vector<paf::string> titleIds;
	for (SceUInt32 i = 0; i < titleIdNum; ++i) {
		paf::string idStr(reinterpret_cast<const char *>(param->filterTitleId[i]));
		titleIds.push_back(idStr);
	}

	sce_paf_memcpy(&m_param, param, sizeof(m_param));
	if (m_param.itemCount > SCE_VIDEOIMPORT_DIALOG_MAX_ITEM_NUM)
		m_param.itemCount = SCE_VIDEOIMPORT_DIALOG_MAX_ITEM_NUM;

	m_mainPage.SetImportParam(mode == 1 ? 1 : 0, visibleCategory, filterType, titleIds);
	m_callback = callback;
	m_callbackUserData = userData;
	return SCE_OK;
}

/* 0x810008C4 */
SceInt32 SceVideoImportDialog::MountDatabase(paf::string *outDbPath)
{
	paf::string mountDir;
	SceInt32 ret = sceAppMgrMmsMount(402, m_mountPoint);
	if (ret == SCE_OK) {
		m_mounted = true;
		if (sce_paf_strlen(m_mountPoint) != 0) {
			mountDir = m_mountPoint;
			*outDbPath = mountDir + "AVContent.db";
			(void)LocalFile::IsFile(outDbPath->c_str());
		}
	}
	return ret;
}

/* 0x81000A4A */
SceInt32 SceVideoImportDialog::InitStandalone(Plugin *plugin)
{
	m_standalone = true;
	SceInt32 selectMode = (SceInt32)plugin->GetArg("select_mode", NULL);
	SceUInt32 category = (SceUInt32)(SceInt32)plugin->GetArg("category", NULL);
	SceUIntPtr itemDataAddr = (SceUIntPtr)(SceInt32)plugin->GetArg("item_data", NULL);

	SceVideoImportDialogParam param;
	sceVideoImportDialogParamInit(&param);
	param.mode = selectMode;
	param.visibleCategory = category;
	param.itemCount = 1;
	param.filterType = SCE_VIDEOIMPORT_DIALOG_FILTER_NONE;
	param.itemData = reinterpret_cast<SceVideoImportDialogItemData *>(itemDataAddr);

	SetImportParam(&param, NULL, NULL);
	return SCE_OK;
}

/* 0x81000B5E */
int SceVideoImportDialog::Init(Plugin *plugin)
{
	SceInt32 processType = (SceInt32)plugin->GetArg("process_type", NULL);
	if (processType == 0x10000)
		InitStandalone(plugin);

	paf::string dbPath;
	if (s_sysmoduleError == SCE_OK) {
		MountDatabase(&dbPath);
		paf::string fallbackPath("ux0:/mms/video/AVContent.db");
		DBManagerParam dbParam;
		dbParam.dbPath = dbPath;
		dbParam.recoveryName = fallbackPath;
		dbParam.busyTimeout = 30000;
		DBManager::Initialize(dbParam);

		paf::string emptyPath;
		ui::filelist::Manager::InitParam flParam(emptyPath);
		flParam.m_create_queue = true;
		ui::filelist::Manager::Initialize(flParam);

		m_mainPage.AddListener(this);
	}
	m_msgDialog.AddListener(this);
	return SCE_OK;
}

/* 0x81000D06 */
void SceVideoImportDialog::OpenErrorDialog(SceInt32 errorCode)
{
	GuiDialogParam param;
	param.plugin = m_plugin;
	param.type = errorCode;
	param.option.flags = 22;

	if (errorCode == VIDEOIMPORT_DIALOG_ERROR_NO_VIDEO) {
		param.textId.m_idhash = VIDEOIMPORT_MSG_ERR_NO_VIDEO_ID;
		param.defaultButton = 0;
	} else {
		param.textId.m_idhash = VIDEOIMPORT_MSG_ERR_GENERIC_ID;
		param.defaultButton = 1;
	}
	if (param.defaultButton == 1 || param.textId.m_idhash == VIDEOIMPORT_MSG_ERR_GENERIC_ID)
		param.buttonCount = 1;

	m_msgDialog.Open(param);
}

/* 0x81000E78 */
int SceVideoImportDialog::Start(Plugin *plugin)
{
	(void)plugin;
	if (s_sysmoduleError != SCE_OK) {
		OpenErrorDialog(s_sysmoduleError);
	} else if (m_mounted && LocalFile::Exists(m_mountPoint)) {
		m_mainPage.Open();
	} else {
		OpenErrorDialog(VIDEOIMPORT_DIALOG_ERROR_NO_VIDEO);
	}
	return SCE_OK;
}

/* 0x81000EBC */
int SceVideoImportDialog::Stop(Plugin *plugin)
{
	(void)plugin;
	if (s_sysmoduleError == SCE_OK)
		m_mainPage.Close();
	return SCE_OK;
}

/* 0x81000ED6 */
int SceVideoImportDialog::Exit(Plugin *plugin)
{
	(void)plugin;
	m_msgDialog.RemoveListener(this);
	if (s_sysmoduleError == SCE_OK) {
		m_mainPage.RemoveListener(this);
		ui::filelist::Manager::Finalize();
		DBManager::Finalize();
		if (m_mounted)
			sceAppMgrUmount(m_mountPoint);
		m_mounted = false;
	}
	return SCE_OK;
}

/* 0x81000FF0 */
SceInt32 SceVideoImportDialog::StartGetResultJob()
{
	intrusive_ptr<BasicSelectionManager> sel = m_mainPage.GetSelectionManager();
	if (sel.get() != NULL) {
		common::SharedPtr<job::JobItem> job(
			new SceVideoImportVideoGetResultJob(sel, &m_param, this));
		m_jobSlots.Enqueue(0, job::JobQueue::default_queue, job);
	}
	return SCE_OK;
}

/* 0x8100113E */
void SceVideoImportDialog::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	(void)arg;
	if (sender == &m_mainPage) {
		switch (event) {
		case 0:
			StartGetResultJob();
			break;
		case 1:
		case 2:
			m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
			m_mainPage.SlideOut(DIALOG_PAGE_SLIDE_UP, 500.0f);
			break;
		case 3:
			if (m_result.result != SCE_COMMON_DIALOG_RESULT_OK) {
				SceVideoImportDialogResult cancelResult;
				sce_paf_memset(&cancelResult, 0, sizeof(cancelResult));
				cancelResult.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
				if (m_callback != NULL)
					m_callback(&cancelResult, m_callbackUserData);
				Notify(1);
			} else {
				if (m_callback != NULL)
					m_callback(&m_result, m_callbackUserData);
				Notify(0);
			}
			break;
		default:
			break;
		}
	} else if (sender == &m_msgDialog) {
		SceVideoImportDialogResult cancelResult;
		m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
		sce_paf_memset(&cancelResult, 0, sizeof(cancelResult));
		cancelResult.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
		if (m_callback != NULL)
			m_callback(&cancelResult, m_callbackUserData);
		Notify(1);
	}
}

/* 0x81001242 */
void SceVideoImportDialog::JobRemovedCallback(uint32_t slotIndex,
					      common::SharedPtr<job::JobItem> job,
					      void *userdata)
{
	if (userdata != NULL)
		static_cast<SceVideoImportDialog *>(userdata)->OnJobRemoved(slotIndex, job);
}

/* 0x810012E6 */
void SceVideoImportDialog::OnJobRemoved(uint32_t slotIndex, common::SharedPtr<job::JobItem> job)
{
	(void)slotIndex;
	SceVideoImportVideoGetResultJob *resJob =
		static_cast<SceVideoImportVideoGetResultJob *>(job.get());
	if (resJob != NULL && !resJob->IsCanceled()) {
		m_result.result = resJob->m_jobResult;
		m_result.importedItemNum = resJob->m_importedCount;
		m_mainPage.SlideOut(DIALOG_PAGE_SLIDE_UP, 500.0f);
	}
}

/* --- VideoMainPageLayout --- */

/* 0x81001374 */
VideoMainPageLayout::VideoMainPageLayout()
	: bgColor(1.0f, 1.0f, 1.0f, 1.0f),
	  listSize(kListSizeWithInfobar),
	  listPos(kListPosWithInfobar),
	  titleBgId((uint32_t)VIDEOIMPORT_TITLE_BG_INFOBAR_ID),
	  titleItemId((uint32_t)VIDEOIMPORT_TITLE_ITEM_INFOBAR_ID),
	  cancelBtnPos(kCancelBtnPosWithInfobar)
{
}

/* --- VideoImportMainPage --- */

/* 0x81001438 */
VideoImportMainPage::VideoImportMainPage(Plugin *plugin)
	: EventDispatcher(),
	  DialogPage(plugin, IDParam((uint32_t)VIDEOIMPORT_PAGE_MAIN_ID), Plugin::PageOpenParam()),
	  EventListener(),
	  m_furlStack(NULL),
	  m_titleBar(),
	  m_selectBar(plugin,
		      IDParam((uint32_t)VIDEOIMPORT_SELECT_BAR_TEMPLATE_ID),
		      IDParam((uint32_t)VIDEOIMPORT_SELECT_BAR_WIDGET_ID)),
	  m_topView(plugin),
	  m_itemView(plugin),
	  m_folderView(plugin),
	  m_contentView(plugin),
	  m_currentView(NULL),
	  m_mode(0),
	  m_visibleCategory(SCE_VIDEOIMPORT_DIALOG_CATEGORY_DEFAULT),
	  m_filterType(0),
	  m_titleIdFilters(),
	  m_parentalLevel(0),
	  m_viewStack(),
	  m_heap(NULL),
	  m_reservedPtr(NULL),
	  m_layoutConfig()
{
	sce_paf_memset(m_selfTitleId, 0, sizeof(m_selfTitleId));

	m_openParam.transition_type = Plugin::TransitionType_SlideFromBottom;
	m_openParam.timer = new paf::Timer(500.0f, 21);

	m_heap = plugin->m_private_heap;
	m_folderView.SetHeap(m_heap);
	m_itemView.SetHeap(m_heap);
	m_contentView.SetHeap(m_heap);
	m_topView.SetEmptyInfoCallback(EmptyInfoShownCallback, this);
	m_furlStack.SetUseOverlay(true);
}

/* 0x81001714 / 0x8100182C */
VideoImportMainPage::~VideoImportMainPage()
{
	m_heap = NULL;
	m_reservedPtr = NULL;
}

/* 0x8100183C */
void VideoImportMainPage::SetCommonParam(SceInt32 infobarShown, const math::v4 &bgColor)
{
	if (infobarShown == 0) {
		m_layoutConfig.listSize = kListSizeNoInfobar;
		m_layoutConfig.listPos = kListPosNoInfobar;
		m_layoutConfig.titleBgId.m_idhash = VIDEOIMPORT_TITLE_BG_FULL_ID;
		m_layoutConfig.titleItemId.m_idhash = VIDEOIMPORT_TITLE_ITEM_FULL_ID;
		m_layoutConfig.cancelBtnPos = kCancelBtnPosNoInfobar;

		VideoListBase *views[4] = {
			&m_topView, &m_itemView, &m_folderView, &m_contentView
		};
		for (SceInt32 i = 0; i < 4; ++i) {
			VideoListLayoutParam lp = views[i]->GetLayoutParam();
			lp.size = kListSizeNoInfobar;
			lp.pos = kListPosNoInfobar;
			views[i]->SetLayoutParam(lp);
			views[i]->SetEmptyInfoCallback(EmptyInfoShownCallback, this);
		}
	}
	m_layoutConfig.bgColor = bgColor;
}

/* 0x81001986 */
SceInt32 VideoImportMainPage::SetImportParam(SceInt32 mode,
					     SceUInt32 visibleCategory,
					     SceUInt32 filterType,
					     const paf::vector<paf::string> &titleIdFilters)
{
	m_mode = mode;
	m_visibleCategory = visibleCategory;
	m_filterType = filterType;
	if ((filterType & SCE_VIDEOIMPORT_DIALOG_FILTER_TITLE_ID) != 0)
		m_titleIdFilters = titleIdFilters;

	SceUID pid = sceKernelGetProcessId();
	SceInt32 ret = sceAppMgrAppParamGetString(pid, 12, m_selfTitleId, 10);
	if ((m_filterType & SCE_VIDEOIMPORT_DIALOG_FILTER_SELF_RECORDING) != 0) {
		paf::string selfId(m_selfTitleId);
		m_titleIdFilters.push_back(selfId);
	}
	return ret;
}

/* 0x81001A6E */
int VideoImportMainPage::Open()
{
	int ret = DialogPage::Open();
	m_titleBar.Init(m_plugin, GetRoot(), m_layoutConfig.titleBgId);
	m_selectBar.AddListener(this);
	m_topView.AddListener(this);
	m_folderView.AddListener(this);
	m_itemView.AddListener(this);
	m_contentView.AddListener(this);

	sceRegMgrSystemParamGetInt(VIDEOIMPORT_REG_PARENTAL_LEVEL_KEY, &m_parentalLevel);
	VideoItemView::SetParentalLevel(m_parentalLevel);
	VideoContentInfoVisualizer::SetParentalLevel(m_parentalLevel);
	return ret;
}

/* 0x81001B02 */
int VideoImportMainPage::Close()
{
	m_furlStack.Clear();
	m_titleBar.Finalize();
	m_topView.RemoveListener(this);
	m_folderView.RemoveListener(this);
	m_itemView.RemoveListener(this);
	m_contentView.RemoveListener(this);
	m_selectBar.RemoveListener(this);
	m_topView.Destroy();
	m_folderView.Destroy();
	m_itemView.Destroy();
	m_contentView.Destroy();
	return DialogPage::Close();
}

/* 0x81001B7C */
__attribute__((noinline))
intrusive_ptr<BasicSelectionManager> VideoImportMainPage::GetSelectionManager()
{
	if (m_currentView != NULL)
		return m_currentView->GetSelectionManager();
	return intrusive_ptr<BasicSelectionManager>();
}

/* 0x81001B94 */
void VideoImportMainPage::HideBackShowCancel()
{
	ui::CornerButton *backBtn = NULL;
	ui::Widget *found = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_BACK_BTN_ID), 2);
	if (found != NULL && found->IsInherit(ui::CornerButton::TypeName()))
		backBtn = static_cast<ui::CornerButton *>(found);

	if (backBtn != NULL) {
		ScePafWidget_F1176ACC(backBtn, (common::transition::Type)0xFF, 0.0f, NULL, NULL);
		ui::Widget *cancelBtn =
			FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
		if (cancelBtn != NULL) {
			ScePafWidget_164BFFA5(backBtn, VIDEOIMPORT_KEY_CANCEL_MASK);
			ScePafWidget_21125870(cancelBtn, VIDEOIMPORT_KEY_CANCEL_MASK);
		}
	}
}

/* 0x81001D9A */
void VideoImportMainPage::ShowBackHideCancel()
{
	ui::CornerButton *backBtn = NULL;
	ui::Widget *found = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_BACK_BTN_ID), 2);
	if (found != NULL && found->IsInherit(ui::CornerButton::TypeName()))
		backBtn = static_cast<ui::CornerButton *>(found);

	if (backBtn != NULL) {
		ScePafWidget_44B22ACA(backBtn, (common::transition::Type)0xFF, 0.0f, NULL, NULL);
		ui::Widget *cancelBtn =
			FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
		if (cancelBtn != NULL) {
			ScePafWidget_164BFFA5(cancelBtn, VIDEOIMPORT_KEY_CANCEL_MASK);
			ScePafWidget_21125870(backBtn, VIDEOIMPORT_KEY_CANCEL_MASK);
		}
	}
}

/* 0x81001FA0 */
ui::FileList *VideoImportMainPage::GetCurrentFileList()
{
	SceSize count = m_furlStack.GetCount();
	if (count == 0)
		return NULL;
	ui::Widget *topWidget = m_furlStack.GetWidget((SceUInt32)(count - 1));
	if (topWidget == NULL || !topWidget->IsInherit(ui::Plane::TypeName()))
		return NULL;

	ui::Widget *found = topWidget->FindChild(IDParam("VIDEOFILELIST"), 0);
	if (found == NULL || !found->IsInherit(ui::FileList::TypeName()))
		return NULL;
	return static_cast<ui::FileList *>(found);
}

/* 0x810021B0 */
void VideoImportMainPage::OnSelectBarEvent(int32_t event, const IDParam *buttonId)
{
	if (event != 0 || buttonId == NULL)
		return;

	uint32_t hash = buttonId->GetIDHash();
	if (hash == VIDEOIMPORT_SELECT_BAR_IMPORT_BTN_ID) {
		Notify(0, NULL);
	} else if (hash == VIDEOIMPORT_SELECT_BAR_CLEAR_BTN_ID) {
		if (m_currentView != NULL) {
			intrusive_ptr<BasicSelectionManager> sel = m_currentView->GetSelectionManager();
			if (sel.get() != NULL)
				sel->Clear();
			m_currentView->UpdateCheckBoxes(GetCurrentFileList());
			m_selectBar.Hide();
			if (m_furlStack.GetCount() <= 1)
				HideBackShowCancel();
			else
				ShowBackHideCancel();
		}
	}
}

/* 0x8100226C */
void VideoImportMainPage::PushView(VideoListBase *view, const VideoTitleItem &titleItem)
{
	ui::Widget *container = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_CONTAINER_ID), 2);
	if (view == NULL)
		return;

	m_currentView = view;

	char viewNameBuf[128];
	sce_paf_snprintf(viewNameBuf, sizeof(viewNameBuf), "view_%p_%p_%p_%u",
			 m_plugin, GetRoot(), this, (unsigned int)m_furlStack.GetCount());
	paf::string viewName(viewNameBuf);
	ui::Widget *plane = m_plugin->CreateWidget(
		container, "plane", IDParam(viewName), IDParam((uint32_t)0));

	plane->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	plane->SetSize(math::v4(960.0f, 448.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	plane->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	ui::FileList *fileList = view->Create(plane);
	m_furlStack.Push(plane);
	m_titleBar.Push(titleItem);
	if (m_furlStack.GetCount() <= 1)
		HideBackShowCancel();
	else
		ShowBackHideCancel();

	VideoViewStackEntry entry;
	entry.view = view;
	entry.plane = plane;
	entry.fileList = fileList;
	m_viewStack.push_back(entry);
}

/* 0x81002532 */
void VideoImportMainPage::PushContentInfoView(intrusive_ptr<DBRecordAccessor> accessor)
{
	VideoTitleItem titleItem;
	SceInt64 mrid = accessor->GetInt64("mrid", 0);
	m_contentView.SetTargetMrid(mrid);
	m_contentView.SetEmptyTemplateId(kEmptyInfoTemplateId);

	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *title = GetString(IDParam((uint32_t)VIDEOIMPORT_MSG_INFO_TITLE_ID));
	titleItem.title.assign(title != NULL ? title : L"");
	PushView(&m_contentView, titleItem);
}

/* 0x81002706 */
__attribute__((noinline))
void VideoImportMainPage::OnItemViewEvent(int32_t event, const VideoItemEvent *itemEvent)
{
	if (event == 4) {
		if (itemEvent != NULL && itemEvent->visualizer != NULL)
			PushContentInfoView(itemEvent->visualizer->m_recordAccessor);
	} else if (event == 0) {
		Notify(0, NULL);
	}
}

/* 0x81002776 */
void VideoImportMainPage::PushFolderItemsView(intrusive_ptr<DBRecordAccessor> accessor)
{
	VideoTitleItem titleItem;
	SceInt32 queryType = VIDEO_QUERY_NON_DRM_LIST_ITEMS;
	paf::vector<paf::string> *filters = NULL;
	if ((m_filterType & (SCE_VIDEOIMPORT_DIALOG_FILTER_SELF_RECORDING
			     | SCE_VIDEOIMPORT_DIALOG_FILTER_TITLE_ID)) != 0) {
		queryType = VIDEO_QUERY_IMPORT_LIST_ITEMS;
		filters = &m_titleIdFilters;
	}

	SceInt64 mrid = accessor->GetInt64("mrid", 0);
	const char *subTitle = accessor->GetString("substring_title", "");
	paf::string folderName(subTitle != NULL ? subTitle : "");

	VideoCellSourceParam qparam;
	qparam.m_queryType = queryType;
	qparam.m_sortOrder = VIDEO_SORT_TITLE_ASC;
	qparam.m_listId = mrid;
	qparam.m_limit = 999;
	qparam.m_titleIdFilters = filters;

	m_itemView.SetQueryParam(qparam);
	m_itemView.SetEmptyTemplateId(kEmptyInfoTemplateId);

	titleItem.templateId = m_layoutConfig.titleItemId;
	paf::wstring wideTitle;
	common::Utf8ToUtf16(folderName, &wideTitle, 0);
	titleItem.title = wideTitle;
	PushView(&m_itemView, titleItem);
}

/* 0x810029E6 */
__attribute__((noinline))
void VideoImportMainPage::OnFolderViewEvent(int32_t event, const VideoListEvent *listEvent)
{
	if (event == 0 && listEvent != NULL && listEvent->visualizer != NULL)
		PushFolderItemsView(listEvent->visualizer->m_recordAccessor);
}

/* 0x81002A3E */
void VideoImportMainPage::PushFoldersView()
{
	VideoTitleItem titleItem;
	SceInt32 queryType = VIDEO_QUERY_NON_DRM_FOLDERS;
	paf::vector<paf::string> *filters = NULL;
	if ((m_filterType & (SCE_VIDEOIMPORT_DIALOG_FILTER_SELF_RECORDING
			     | SCE_VIDEOIMPORT_DIALOG_FILTER_TITLE_ID)) != 0) {
		queryType = VIDEO_QUERY_IMPORT_FOLDERS;
		filters = &m_titleIdFilters;
	}

	VideoCellSourceParam qparam;
	qparam.m_queryType = queryType;
	qparam.m_sortOrder = VIDEO_SORT_TITLE_ASC;
	qparam.m_listId = 0;
	qparam.m_limit = 999;
	qparam.m_titleIdFilters = filters;

	m_folderView.SetQueryParam(qparam);
	m_folderView.SetEmptyTemplateId(kEmptyInfoTemplateId);

	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *title = GetString(IDParam((uint32_t)VIDEOIMPORT_MSG_FOLDERS_TITLE_ID));
	titleItem.title.assign(title != NULL ? title : L"");
	PushView(&m_folderView, titleItem);
}

/* 0x81002C54 */
void VideoImportMainPage::PushAllVideosView()
{
	VideoTitleItem titleItem;
	SceInt32 queryType = VIDEO_QUERY_NON_DRM_VIDEOS;
	paf::vector<paf::string> *filters = NULL;
	if ((m_filterType & (SCE_VIDEOIMPORT_DIALOG_FILTER_SELF_RECORDING
			     | SCE_VIDEOIMPORT_DIALOG_FILTER_TITLE_ID)) != 0) {
		queryType = VIDEO_QUERY_IMPORT_VIDEOS;
		filters = &m_titleIdFilters;
	}

	VideoCellSourceParam qparam;
	qparam.m_queryType = queryType;
	qparam.m_sortOrder = VIDEO_SORT_TITLE_ASC;
	qparam.m_listId = 0;
	qparam.m_limit = 999;
	qparam.m_titleIdFilters = filters;

	m_itemView.SetQueryParam(qparam);
	m_itemView.SetEmptyTemplateId(kEmptyInfoTemplateId);

	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *title = GetString(IDParam((uint32_t)VIDEOIMPORT_MSG_ALL_TITLE_ID));
	titleItem.title.assign(title != NULL ? title : L"");
	titleItem.sortMode = 1;
	titleItem.sortOrder = VideoItemView::GetSortOrder();
	titleItem.sortCallback = VideoItemView::SortOrderCB;
	titleItem.sortCallbackArg = &m_itemView;
	PushView(&m_itemView, titleItem);
}

/* 0x81002E84 */
__attribute__((noinline))
void VideoImportMainPage::OnTopViewEvent(int32_t event, const VideoListEvent *listEvent)
{
	if (event != 0 || listEvent == NULL)
		return;
	if (listEvent->segmentIndex == 0)
		PushAllVideosView();
	else if (listEvent->segmentIndex == 1)
		PushFoldersView();
}

/* 0x81002EAC */
void VideoImportMainPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_topView)
		OnTopViewEvent(event, static_cast<const VideoListEvent *>(arg));
	else if (sender == &m_folderView)
		OnFolderViewEvent(event, static_cast<const VideoListEvent *>(arg));
	else if (sender == &m_itemView)
		OnItemViewEvent(event, static_cast<const VideoItemEvent *>(arg));
	else if (sender != &m_contentView && sender == &m_selectBar)
		OnSelectBarEvent(event, static_cast<const IDParam *>(arg));
}

/* 0x81002EFC */
void VideoImportMainPage::PushInitialView()
{
	SceUInt32 masked = m_visibleCategory & SCE_VIDEOIMPORT_DIALOG_CATEGORY_DEFAULT;
	if (masked == 0)
		return;

	SceInt32 bitCount = 0;
	for (SceUInt32 tmp = masked; tmp != 0; tmp >>= 1) {
		if ((tmp & 1u) != 0)
			++bitCount;
	}

	if (bitCount == 1) {
		if (masked == SCE_VIDEOIMPORT_DIALOG_CATEGORY_ALL)
			PushAllVideosView();
		else if (masked == SCE_VIDEOIMPORT_DIALOG_CATEGORY_FOLDER)
			PushFoldersView();
		return;
	}

	static const struct {
		SceUInt32 mask;
		SceInt32 bit;
	} kCatMap[2] = {
		{ SCE_VIDEOIMPORT_DIALOG_CATEGORY_ALL, 0 },
		{ SCE_VIDEOIMPORT_DIALOG_CATEGORY_FOLDER, 1 }
	};
	for (SceUInt32 i = 0; i < 2; ++i) {
		if ((m_visibleCategory & kCatMap[i].mask) != 0)
			m_topView.EnableCategory(kCatMap[i].bit);
	}

	if (m_filterType != 0)
		m_topView.SetQueryConfig(VIDEO_QUERY_IMPORT_VIDEOS, &m_titleIdFilters);
	else
		m_topView.SetQueryConfig(VIDEO_QUERY_NON_DRM_VIDEOS, NULL);

	VideoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *title = GetString(IDParam((uint32_t)VIDEOIMPORT_MSG_TOP_TITLE_ID));
	titleItem.title.assign(title != NULL ? title : L"");
	PushView(&m_topView, titleItem);
}

/* 0x81003130 */
void VideoImportMainPage::OnInit(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;

	ui::Widget *bg = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_BG_ID), 2);
	if (bg != NULL)
		bg->SetColor(m_layoutConfig.bgColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	ui::Widget *container = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_CONTAINER_ID), 2);
	if (container != NULL) {
		container->m_clip_children = true;
		container->SetSize(m_layoutConfig.listSize, NULL, ui::Widget::ANIM_SIZE,
				   0, 0.0f, NULL, NULL);
	}

	ui::Widget *backBtn = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_BACK_BTN_ID), 0);
	if (backBtn != NULL) {
		backBtn->SetParent(backBtn->m_parent, NULL, 6);
		MakeButton(backBtn);
	}

	ui::Widget *cancelBtn = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
	if (cancelBtn != NULL) {
		cancelBtn->SetParent(cancelBtn->m_parent, NULL, 6);
		cancelBtn->SetPos(m_layoutConfig.cancelBtnPos, NULL, ui::Widget::ANIM_MOVE,
				  0, 0.0f, NULL, NULL);
		MakeButton(cancelBtn);
	}

	m_selectBar.Init(GetRoot());
	m_selectBar.RegisterButton(IDParam((uint32_t)VIDEOIMPORT_SELECT_BAR_IMPORT_BTN_ID));
	m_selectBar.RegisterButton(IDParam((uint32_t)VIDEOIMPORT_SELECT_BAR_CLEAR_BTN_ID));

	PushInitialView();
}

/* 0x81003468 */
void VideoImportMainPage::PopView(FurlStack *stack, VideoImportMainPage *page)
{
	ui::Widget *popped = stack->Pop();
	if (popped != NULL) {
		if (popped->m_meta_alpha == 0.0f) {
			popped->DestroyWidget();
		} else {
			paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
			popped->SetMetaAlpha(0.0f, timer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
					     PopAnimEndCallback, page);
		}
	}

	if (m_furlStack.GetCount() <= 1)
		HideBackShowCancel();
	else
		ShowBackHideCancel();

	m_titleBar.Pop();
	if (m_viewStack.size() != 0) {
		m_viewStack.pop_back();
		m_currentView = m_viewStack[m_viewStack.size() - 1].view;
	}
}

/* 0x81003580 */
void VideoImportMainPage::OnDecide(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)e;
	uint32_t hash = static_cast<ui::Widget *>(self)->m_name.GetIDHash();
	if (hash == VIDEOIMPORT_WIDGET_CANCEL_BTN_ID) {
		Notify(2, NULL);
	} else if (hash == VIDEOIMPORT_WIDGET_BACK_BTN_ID) {
		if (m_furlStack.GetCount() <= 1)
			Notify(2, NULL);
		else
			PopView(&m_furlStack, this);
	} else if (hash == VIDEOIMPORT_SELECT_BAR_CLEAR_BTN_ID) {
		Notify(1, NULL);
	}
}

/* 0x810035F0 */
void VideoImportMainPage::OnHidden()
{
	Notify(3, NULL);
}

/* 0x810035FE */
void VideoImportMainPage::PopAnimEndCallback(paf::Timer *timer, ui::AnimListener *listener,
					     void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)argA;
	(void)userdata;
	(void)argC;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

/* 0x8100360A */
void VideoImportMainPage::EmptyInfoShownCallback(const IDParam &templateId, ui::Widget *widget,
						 void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoImportMainPage *>(userdata)->OnEmptyInfoShown(templateId, widget);
}

/* 0x8100361E */
void VideoImportMainPage::OnEmptyInfoShown(const IDParam &templateId, ui::Widget *widget)
{
	(void)templateId;
	(void)widget;
	ui::Widget *cancelBtn = FindChild(IDParam((uint32_t)VIDEOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
	if (cancelBtn != NULL)
		cancelBtn->SetFocus(NULL);
}

/* --- SceVideoImportVideoGetResultJob --- */

/* 0x81000FF0 inline / 0x81026588 / 0x810265B8 */
SceVideoImportVideoGetResultJob::SceVideoImportVideoGetResultJob(
	intrusive_ptr<BasicSelectionManager> selection,
	const SceVideoImportDialogParam *param,
	SceVideoImportDialog *dialog)
	: common::SlotJobItem("SceVideoImportVideoGetResultJob", NULL),
	  m_selection(selection),
	  m_param(param),
	  m_dialog(dialog),
	  m_importedCount(0),
	  m_jobResult(SCE_OK)
{
}

SceVideoImportVideoGetResultJob::~SceVideoImportVideoGetResultJob()
{
}

static SceInt32 ReadTextColumn(dbutil::Record *rec, const char *colName,
			       char *dst, SceSize dstCapacity)
{
	dbutil::Value val;
	if (rec->GetValue(paf::string(colName), &val) != SCE_OK)
		return VIDEOIMPORT_DIALOG_ERROR_DB_QUERY;

	if (val.type == SQLITE_TEXT) {
		if (val.size >= 0 && (SceSize)val.size < dstCapacity) {
			sce_paf_memcpy(dst, val.data.text, (SceSize)val.size);
			dst[val.size] = '\0';
		}
		return SCE_OK;
	}
	if (val.type == SQLITE_NULL) {
		dst[0] = '\0';
		return SCE_OK;
	}
	return VIDEOIMPORT_DIALOG_ERROR_DB_QUERY;
}

static SceInt32 ReadIntColumn(dbutil::Record *rec, const char *colName, SceUInt32 &outVal)
{
	dbutil::Value val;
	if (rec->GetValue(paf::string(colName), &val) != SCE_OK)
		return VIDEOIMPORT_DIALOG_ERROR_DB_QUERY;

	if (val.type == SQLITE_INTEGER) {
		outVal = (SceUInt32)val.data.integer;
		return SCE_OK;
	}
	if (val.type == SQLITE_NULL) {
		outVal = 0;
		return SCE_OK;
	}
	return VIDEOIMPORT_DIALOG_ERROR_DB_QUERY;
}

/* 0x810265EC */
SceInt32 SceVideoImportVideoGetResultJob::Run()
{
	SceInt32 result = VIDEOIMPORT_DIALOG_ERROR_INVALID_ITEM;
	SceUInt32 importedCount = 0;

	for (SelectionMap::iterator it = m_selection->m_selected.begin();
	     it != m_selection->m_selected.end();
	     ++it) {
		if (importedCount >= m_param->itemCount)
			break;

		SceVideoImportDialogItemData *item = &m_param->itemData[importedCount];
		SceInt64 mrid = it->first;
		dbutil::Connection *conn = DBManager::GetConnection(0);
		dbutil::RowidResult rowidResult;

		if (item == NULL) {
			result = VIDEOIMPORT_DIALOG_ERROR_INVALID_ITEM;
			break;
		}
		if (conn == NULL) {
			result = VIDEOIMPORT_DIALOG_ERROR_DB_QUERY;
			break;
		}

		sce_paf_memset(item, 0, sizeof(*item));

		char mridBuf[64];
		sce_paf_snprintf(mridBuf, sizeof(mridBuf), "%lld", (long long)mrid);
		paf::string sql = paf::string("SELECT mrid FROM tbl_VPContent WHERE mrid=") + mridBuf;

		SceInt32 execRet = conn->Execute(sql, 0, NULL, &rowidResult, NULL, NULL);
		if (execRet != SCE_OK) {
			result = VIDEOIMPORT_DIALOG_ERROR_DB_EXEC;
			break;
		}

		SceInt32 itemRet = SCE_OK;
		if (rowidResult.m_rowids.size() > 0) {
			SceInt64 rowid = rowidResult.GetRowid(0);
			dbutil::RefPtr<dbutil::Record> rec;
			itemRet = rowidResult.OpenRecord(
				rowid,
				paf::string("content_path, title, width, height, size ,duration ,appli_title_id , last_updated_time"),
				&rec);
			if (itemRet == SCE_OK && rec.m_ptr != NULL) {
				char updatedBuf[32];
				sce_paf_memset(updatedBuf, 0, sizeof(updatedBuf));

				itemRet = ReadTextColumn(rec.m_ptr, "content_path",
							 reinterpret_cast<char *>(item->fileName),
							 SCE_VIDEOIMPORT_DIALOG_MAX_FS_PATH);
				if (itemRet == SCE_OK)
					itemRet = ReadTextColumn(rec.m_ptr, "title",
								 reinterpret_cast<char *>(item->videoTitle),
								 SCE_VIDEOIMPORT_DIALOG_MAX_VIDEO_TITLE_SIZE);
				if (itemRet == SCE_OK)
					itemRet = ReadIntColumn(rec.m_ptr, "width", item->width);
				if (itemRet == SCE_OK)
					itemRet = ReadIntColumn(rec.m_ptr, "height", item->height);
				if (itemRet == SCE_OK)
					itemRet = ReadIntColumn(rec.m_ptr, "size", item->fileSize);
				if (itemRet == SCE_OK)
					itemRet = ReadIntColumn(rec.m_ptr, "duration", item->duration);
				if (itemRet == SCE_OK)
					itemRet = ReadTextColumn(rec.m_ptr, "appli_title_id",
								 reinterpret_cast<char *>(item->titleId),
								 SCE_VIDEOIMPORT_DIALOG_TITLE_ID_DATA_SIZE);
				if (itemRet == SCE_OK)
					itemRet = ReadTextColumn(rec.m_ptr, "last_updated_time",
								 updatedBuf, sizeof(updatedBuf));
				if (itemRet == SCE_OK) {
					rtc::Tick tick = ParseSqlDateTime(updatedBuf, NULL, 0);
					item->updated = tick;
					if (ConvertVideoPathToMount(
						    reinterpret_cast<char *>(item->fileName),
						    SCE_VIDEOIMPORT_DIALOG_MAX_FS_PATH) < 0) {
						sce_paf_memset(item->fileName, 0,
							       SCE_VIDEOIMPORT_DIALOG_MAX_FS_PATH);
					}
				}
			}
		}

		result = itemRet;
		if (result != SCE_OK)
			break;
		++importedCount;
	}

	if (result == SCE_OK)
		m_importedCount = importedCount;
	return result;
}

/* 0x81026F20 */
void SceVideoImportVideoGetResultJob::Finish(SceInt32 result)
{
	m_jobResult = result;
	common::SlotJobItem::Finish(result);
}
