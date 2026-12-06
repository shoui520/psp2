/*
 * ScePhotoImportDialogPlugin (vs0:sys/external/libcdlg_photoimport.suprx):
 * plugin entry points, CommonDialogMain work-memory bridge, ScePhotoImportDialog,
 * PhotoImportMainPage, and ScePhotoImportPhotoGetResultJob.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <common_dialog.h>
#include <photoimport_dialog.h>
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
#include "../../near_dialog/near_dialog_plugin.h"
#include "photo_app_quirk.h"
#include "photo_cell_source.h"
#include "photoimport_dialog_plugin.h"

extern "C" {
#include "../../../../paf/src/std/stdc++/atexit.h"
int sceAppMgrMmsMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

using namespace paf;
using namespace filelist;
using namespace photoimport;

#define PHOTOIMPORT_DEFAULT_BG_COLOR	{ 0x26, 0x28, 0x28, 0xFF }

#define PHOTOIMPORT_PAGE_MAIN_ID		0xA72F5C9Bu
#define PHOTOIMPORT_WIDGET_BG_ID		0x9C9138BFu
#define PHOTOIMPORT_WIDGET_CONTAINER_ID		0x61A8CEA0u
#define PHOTOIMPORT_WIDGET_BACK_BTN_ID		0xA97AFCDAu
#define PHOTOIMPORT_WIDGET_CANCEL_BTN_ID	0xC74A06B0u
#define PHOTOIMPORT_SELECT_BAR_TEMPLATE_ID	0xF6DC2E7Fu
#define PHOTOIMPORT_SELECT_BAR_WIDGET_ID	0x261CABBBu
#define PHOTOIMPORT_SELECT_BAR_IMPORT_BTN_ID	0x3294CFABu
#define PHOTOIMPORT_SELECT_BAR_CLEAR_BTN_ID	0x11A6FB3Bu
#define PHOTOIMPORT_TITLE_BG_INFOBAR_ID		0xFA27B116u
#define PHOTOIMPORT_TITLE_ITEM_INFOBAR_ID	0xC1B56018u
#define PHOTOIMPORT_TITLE_BG_FULL_ID		0xFDD1A817u
#define PHOTOIMPORT_TITLE_ITEM_FULL_ID		0xDD83EF7Cu
#define PHOTOIMPORT_MSG_TOP_TITLE_ID		0x092D7DD1u
#define PHOTOIMPORT_MSG_ALL_TITLE_ID		0x6D110058u
#define PHOTOIMPORT_MSG_CAMERA_TITLE_ID		0x98955B30u
#define PHOTOIMPORT_MSG_SCREENSHOT_TITLE_ID	0x7189B694u
#define PHOTOIMPORT_MSG_ALBUMS_TITLE_ID		0x63E80E43u
#define PHOTOIMPORT_MSG_MONTHS_TITLE_ID		0x30272B9Du
#define PHOTOIMPORT_MSG_UNKNOWN_APP_TITLE_ID	0xF274F688u
#define PHOTOIMPORT_MSG_ERR_NO_PHOTO_ID		0xDC27698Fu
#define PHOTOIMPORT_MSG_ERR_GENERIC_ID		0xC51AA4A4u
#define PHOTOIMPORT_KEY_CANCEL_MASK		32u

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
static const IDParam kYearTitleMsgId("msg_yyyy_variable");
static const IDParam kMonthTitleMsgIds[12] = {
	IDParam("msg_mmyyyy_jan_variable"),
	IDParam("msg_mmyyyy_feb_variable"),
	IDParam("msg_mmyyyy_mar_variable"),
	IDParam("msg_mmyyyy_apr_variable"),
	IDParam("msg_mmyyyy_may_variable"),
	IDParam("msg_mmyyyy_jun_variable"),
	IDParam("msg_mmyyyy_jul_variable"),
	IDParam("msg_mmyyyy_aug_variable"),
	IDParam("msg_mmyyyy_sep_variable"),
	IDParam("msg_mmyyyy_oct_variable"),
	IDParam("msg_mmyyyy_nov_variable"),
	IDParam("msg_mmyyyy_dec_variable")
};

static ScePhotoImportDialog *s_dialog = NULL;
static SceInt32 s_sysmoduleError = SCE_OK;
static Plugin::ModuleInterface s_moduleInterface;

static void photoImportPluginSetParam(Plugin::InitParam2 *param);
static void photoImportPluginInit(Plugin *plugin);
static void photoImportPluginStart(Plugin *plugin);
static void photoImportPluginStop(Plugin *plugin);
static void photoImportPluginExit(Plugin *plugin);
static void OnUpdate(void *userData);

/* Libsysmodule internal load/unload convenience wrappers (0x810250A4, 0x810250B8). */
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
class PhotoImportApiScope {
public:
	PhotoImportApiScope(const char *apiName, SceInt32 &err)
		: m_err(err),
		  m_apiName(apiName),
		  m_work(NULL)
	{
		err = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_PHOTOIMPORT);
		if (err != SCE_OK)
			return;
		m_work = (CommonDialogPhotoImportParam *)
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_PHOTOIMPORT);
		if (m_work == NULL) {
			err = PHOTOIMPORT_DIALOG_ERROR_NO_WORK_MEMORY;
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_PHOTOIMPORT);
			return;
		}
		sce_paf_strncpy(m_work->apiName, apiName, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		err = SCE_OK;
	}

	~PhotoImportApiScope()
	{
		if (m_work == NULL)
			return;
		SceInt32 ret;
		if (sce_paf_strncmp(m_work->apiName, m_apiName, sizeof(m_work->apiName)) != 0) {
			ret = PHOTOIMPORT_DIALOG_ERROR_API_NAME;
		} else {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			ret = SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_PHOTOIMPORT);
			if (ret == SCE_OK)
				return;
		}
		if (m_err == SCE_OK)
			m_err = ret;
	}

	CommonDialogPhotoImportParam *work() const
	{
		return m_work;
	}

private:
	SceInt32 &m_err;
	const char *m_apiName;
	CommonDialogPhotoImportParam *m_work;
};

static __attribute__((noinline)) SceInt32 GetImportParam(ScePhotoImportDialogParam *outParam)
{
	SceInt32 ret = SCE_OK;
	{
		PhotoImportApiScope scope("GetImportParam", ret);
		if (ret == SCE_OK)
			sce_paf_memcpy(outParam, &scope.work()->param, sizeof(*outParam));
	}
	return ret;
}

static __attribute__((noinline)) SceInt32 GetCommonParam(SceInt32 *outInfobarShown,
							 SceCommonDialogColor *outBgColor)
{
	SceInt32 ret = SCE_OK;
	{
		PhotoImportApiScope scope("GetCommonParam", ret);
		if (ret == SCE_OK) {
			*outInfobarShown = scope.work()->infobarShown;
			*outBgColor = scope.work()->bgColor;
		}
	}
	return ret;
}

static inline void FinishCommonDialog(CommonDialogPhotoImportParam *work,
				      const ScePhotoImportDialogResult *result)
{
	sce_paf_memcpy(&work->result, result, sizeof(work->result));
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	if (SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_PHOTOIMPORT) != SCE_OK)
		__breakpoint(0);
}

static void PhotoImportDialogCallback(const ScePhotoImportDialogResult *result, void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	PhotoImportApiScope scope("PhotoImportDialogCallback", ret);
	if (ret == SCE_OK)
		FinishCommonDialog(scope.work(), result);
}

static void OnUpdate(void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	PhotoImportApiScope scope("OnUpdate", ret);
	if (ret < 0 || (ret == SCE_OK && SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_PHOTOIMPORT))) {
		ScePhotoImportDialogResult abortResult;
		sce_paf_memset(&abortResult, 0, sizeof(abortResult));
		abortResult.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		FinishCommonDialog(scope.work(), &abortResult);
	}
}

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

static void photoImportPluginInit(Plugin *plugin)
{
	SceInt32 processType = (SceInt32)plugin->GetArg("process_type", NULL);
	LoadRequiredInternalModules(processType == 0x10000);

	s_dialog = new ScePhotoImportDialog(plugin);
	if (s_dialog != NULL) {
		SceInt32 infobarShown = 0;
		SceCommonDialogColor bgColor = PHOTOIMPORT_DEFAULT_BG_COLOR;

		if (processType == 0) {
			ScePhotoImportDialogParam param;
			GetCommonParam(&infobarShown, &bgColor);
			GetImportParam(&param);
			s_dialog->SetImportParam(&param, PhotoImportDialogCallback, NULL);
		}
		s_dialog->SetCommonParam(infobarShown, &bgColor);
		s_dialog->Init(plugin);
	}
}

static void photoImportPluginStart(Plugin *plugin)
{
	if (s_dialog != NULL)
		s_dialog->Start(plugin);

	SceInt32 processType = (SceInt32)plugin->GetArg("process_type", NULL);
	if (processType == 0) {
		common::MainThreadCallList::Register(OnUpdate, NULL);
		SceCommonDialogMain_877BB562();
	}
}

static void photoImportPluginStop(Plugin *plugin)
{
	if (s_dialog != NULL)
		s_dialog->Stop(plugin);
}

static void photoImportPluginExit(Plugin *plugin)
{
	if (s_dialog != NULL) {
		s_dialog->Exit(plugin);
		delete s_dialog;
	}
	s_dialog = NULL;
	UnloadRequiredInternalModules();
}

static void photoImportPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

static __attribute__((noinline)) void photoImportModuleStart(SceSize arglen, const void *argp)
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
	s_moduleInterface.init_func = photoImportPluginInit;
	s_moduleInterface.start_func = photoImportPluginStart;
	s_moduleInterface.stop_func = photoImportPluginStop;
	s_moduleInterface.exit_func = photoImportPluginExit;
	s_moduleInterface.set_param_func = photoImportPluginSetParam;
	(*(Module *const *)argp)->SetInterface(0, &s_moduleInterface);
}

static __attribute__((noinline)) void photoImportModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	photoImportModuleStart(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	photoImportModuleStop(arglen, argp);
	return SCE_KERNEL_STOP_SUCCESS;
}

/* --- ScePhotoImportDialog --- */

ScePhotoImportDialog::ScePhotoImportDialog(Plugin *plugin)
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

ScePhotoImportDialog::~ScePhotoImportDialog()
{
}

__attribute__((noinline))
SceInt32 ScePhotoImportDialog::SetCommonParam(SceInt32 infobarShown,
					      const SceCommonDialogColor *bgColor)
{
	math::v4 color((float)bgColor->r / 255.0f,
		       (float)bgColor->g / 255.0f,
		       (float)bgColor->b / 255.0f,
		       (float)bgColor->a / 255.0f);
	m_mainPage.SetCommonParam(infobarShown, color);
	return SCE_OK;
}

__attribute__((noinline))
SceInt32 ScePhotoImportDialog::SetImportParam(const ScePhotoImportDialogParam *param,
					      PhotoImportResultCallback callback,
					      void *userData)
{
	SceInt32 mode = param->mode;
	SceUInt32 visibleCategory = param->visibleCategory;

	sce_paf_memcpy(&m_param, param, sizeof(m_param));
	if (mode != 1)
		mode = 0;
	if (m_param.itemCount > SCE_PHOTOIMPORT_DIALOG_MAX_ITEM_NUM)
		m_param.itemCount = SCE_PHOTOIMPORT_DIALOG_MAX_ITEM_NUM;

	m_mainPage.SetImportParam(mode, visibleCategory);
	m_callback = callback;
	m_callbackUserData = userData;
	return SCE_OK;
}

SceInt32 ScePhotoImportDialog::MountPhotoDb(paf::string &outDbPath)
{
	paf::string mountDir;
	SceInt32 ret = sceAppMgrMmsMount(400, m_mountPoint);
	if (ret == SCE_OK) {
		m_mounted = true;
		if (sce_paf_strlen(m_mountPoint) != 0) {
			mountDir = m_mountPoint;
			outDbPath = mountDir + "AVContent.db";
			LocalFile::IsFile(outDbPath.c_str());
		}
	}
	return ret;
}

SceInt32 ScePhotoImportDialog::InitStandaloneParam(Plugin *plugin)
{
	m_standalone = true;
	SceInt32 selectMode = (SceInt32)plugin->GetArg("select_mode", NULL);
	SceInt32 category = (SceInt32)plugin->GetArg("category", NULL);
	SceInt32 itemDataAddr = (SceInt32)plugin->GetArg("item_data", NULL);

	ScePhotoImportDialogParam param;
	sceClibMemset(&param, 0, sizeof(param));
	param.sdkVersion = 0x03650011u;
	param.commonParam.magic = SCE_COMMON_DIALOG_MAGIC_NUMBER + (SceUInt32)(SceUIntPtr)&param.commonParam;
	param.mode = selectMode;
	param.visibleCategory = (SceUInt32)category;
	param.itemCount = 1;
	param.itemData = (ScePhotoImportDialogItemData *)(SceUIntPtr)itemDataAddr;
	return SetImportParam(&param, NULL, NULL);
}

int ScePhotoImportDialog::Init(Plugin *plugin)
{
	SceInt32 processType = (SceInt32)plugin->GetArg("process_type", NULL);
	if (processType == 0x10000)
		InitStandaloneParam(plugin);

	paf::string dbPath;
	if (s_sysmoduleError == SCE_OK) {
		MountPhotoDb(dbPath);

		DBManagerParam dbParam;
		dbParam.dbPath = dbPath;
		dbParam.recoveryName = "ux0:/mms/photo/AVContent.db";
		dbParam.busyTimeout = 30000;
		DBManager::Initialize(dbParam);

		paf::string emptyStoragePath;
		ui::filelist::Manager::InitParam flParam(emptyStoragePath);
		flParam.m_create_queue = true;
		ui::filelist::Manager::Initialize(flParam);

		m_mainPage.AddListener(this);
	}
	m_msgDialog.AddListener(this);
	return SCE_OK;
}

void ScePhotoImportDialog::ShowErrorDialog(SceInt32 errorCode)
{
	GuiDialogParam param(IDParam(s_empty_name, 0));
	param.plugin = m_plugin;
	param.type = errorCode;
	param.option.flags = 9;

	if (errorCode == PHOTOIMPORT_DIALOG_ERROR_NO_PHOTO) {
		param.textId = IDParam(s_empty_name, PHOTOIMPORT_MSG_ERR_NO_PHOTO_ID);
	} else {
		param.defaultButton = 1;
		param.textId = IDParam(s_empty_name, PHOTOIMPORT_MSG_ERR_GENERIC_ID);
	}
	if (param.defaultButton == 1 || param.textId.GetIDHash() == PHOTOIMPORT_MSG_ERR_GENERIC_ID)
		param.buttonCount = 1;

	m_msgDialog.Open(param);
}

int ScePhotoImportDialog::Start(Plugin *plugin)
{
	(void)plugin;
	if (s_sysmoduleError != SCE_OK) {
		ShowErrorDialog(s_sysmoduleError);
	} else if (m_mounted && LocalFile::Exists(m_mountPoint)) {
		m_mainPage.Open();
	} else {
		ShowErrorDialog(PHOTOIMPORT_DIALOG_ERROR_NO_PHOTO);
	}
	return SCE_OK;
}

int ScePhotoImportDialog::Stop(Plugin *plugin)
{
	(void)plugin;
	if (s_sysmoduleError == SCE_OK)
		m_mainPage.Close();
	return SCE_OK;
}

int ScePhotoImportDialog::Exit(Plugin *plugin)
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

SceInt32 ScePhotoImportDialog::StartGetResultJob()
{
	intrusive_ptr<BasicSelectionManager> sel = m_mainPage.GetSelectionManager();
	if (sel.get() != NULL) {
		common::SharedPtr<job::JobItem> job(
			new ScePhotoImportPhotoGetResultJob(sel, &m_param, this));
		m_jobSlots.Enqueue(0, job::JobQueue::default_queue, job);
	}
	return SCE_OK;
}

void ScePhotoImportDialog::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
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
				ScePhotoImportDialogResult cancelResult;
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
		ScePhotoImportDialogResult cancelResult;
		m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
		sce_paf_memset(&cancelResult, 0, sizeof(cancelResult));
		cancelResult.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
		if (m_callback != NULL)
			m_callback(&cancelResult, m_callbackUserData);
		Notify(1);
	}
}

void ScePhotoImportDialog::JobRemovedCallback(uint32_t slotIndex,
					      common::SharedPtr<job::JobItem> job,
					      void *userdata)
{
	if (userdata != NULL)
		static_cast<ScePhotoImportDialog *>(userdata)->OnJobRemoved(slotIndex, job);
}

void ScePhotoImportDialog::OnJobRemoved(uint32_t slotIndex, common::SharedPtr<job::JobItem> job)
{
	(void)slotIndex;
	if (job.get() != NULL && !job->IsCanceled()) {
		ScePhotoImportPhotoGetResultJob *resultJob =
			static_cast<ScePhotoImportPhotoGetResultJob *>(job.get());
		SceInt32 jobResult = resultJob->m_jobResult;
		m_result.result = (jobResult == SCE_OK) ? SCE_COMMON_DIALOG_RESULT_OK : jobResult;
		m_result.importedItemNum = resultJob->m_importedCount;
		m_mainPage.SlideOut(DIALOG_PAGE_SLIDE_UP, 500.0f);
	}
}

/* --- PhotoMainPageLayout & PhotoImportMainPage --- */

PhotoMainPageLayout::PhotoMainPageLayout()
	: bgColor(1.0f, 1.0f, 1.0f, 1.0f),
	  listSize(kListSizeWithInfobar),
	  listPos(kListPosWithInfobar),
	  titleBgId(s_empty_name, PHOTOIMPORT_TITLE_BG_INFOBAR_ID),
	  titleItemId(s_empty_name, PHOTOIMPORT_TITLE_ITEM_INFOBAR_ID),
	  cancelBtnPos(kCancelBtnPosWithInfobar)
{
}

PhotoImportMainPage::PhotoImportMainPage(Plugin *plugin)
	: EventDispatcher(),
	  DialogPage(plugin, IDParam(s_empty_name, PHOTOIMPORT_PAGE_MAIN_ID), Plugin::PageOpenParam()),
	  EventListener(),
	  m_furlStack(false),
	  m_titleBar(),
	  m_selectBar(plugin,
		      IDParam(s_empty_name, PHOTOIMPORT_SELECT_BAR_TEMPLATE_ID),
		      IDParam(s_empty_name, PHOTOIMPORT_SELECT_BAR_WIDGET_ID)),
	  m_topView(plugin),
	  m_gridView(plugin),
	  m_playlistView(plugin),
	  m_playlistGridView(plugin),
	  m_yearView(plugin),
	  m_monthView(plugin),
	  m_screenshotView(plugin),
	  m_currentView(NULL),
	  m_mode(0),
	  m_visibleCategory(SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT),
	  m_viewStack(),
	  m_heap(NULL),
	  m_thumbCache(NULL),
	  m_layoutConfig()
{
	m_openParam.transition_type = Plugin::TransitionType_SlideFromBottom;
	m_openParam.timer = new paf::Timer(500.0f, 21);

	m_heap = plugin->m_private_heap;
	m_gridView.SetHeap(m_heap);
	m_screenshotView.SetHeap(m_heap);
	m_topView.SetEmptyInfoCallback(EmptyInfoShownCallback, this);
	m_furlStack.SetUseOverlay(true);
}

PhotoImportMainPage::~PhotoImportMainPage()
{
	m_heap = NULL;
	m_thumbCache = NULL;
}

void PhotoImportMainPage::SetCommonParam(SceInt32 infobarShown, const math::v4 &bgColor)
{
	if (infobarShown == 0) {
		m_layoutConfig.listSize = kListSizeNoInfobar;
		m_layoutConfig.listPos = kListPosNoInfobar;
		m_layoutConfig.titleBgId = IDParam(s_empty_name, PHOTOIMPORT_TITLE_BG_FULL_ID);
		m_layoutConfig.titleItemId = IDParam(s_empty_name, PHOTOIMPORT_TITLE_ITEM_FULL_ID);
		m_layoutConfig.cancelBtnPos = kCancelBtnPosNoInfobar;

		PhotoListBase *views[5] = {
			&m_topView,
			&m_gridView,
			&m_screenshotView,
			&m_yearView,
			&m_monthView
		};
		for (int i = 0; i < 5; ++i) {
			PhotoListLayoutParam layout = views[i]->GetLayoutParam();
			layout.size = kListSizeNoInfobar;
			layout.pos = kListPosNoInfobar;
			views[i]->SetLayoutParam(layout);
			views[i]->SetEmptyInfoCallback(EmptyInfoShownCallback, this);
		}
	}
	m_layoutConfig.bgColor = bgColor;
}

__attribute__((noinline))
SceInt32 PhotoImportMainPage::SetImportParam(SceInt32 mode, SceUInt32 visibleCategory)
{
	m_visibleCategory = visibleCategory;
	m_mode = mode;
	return SCE_OK;
}

int PhotoImportMainPage::Open()
{
	int ret = DialogPage::Open();
	m_titleBar.Init(m_plugin, GetRoot(), m_layoutConfig.titleBgId);
	m_selectBar.AddListener(this);
	m_topView.AddListener(this);
	m_gridView.AddListener(this);
	m_playlistView.AddListener(this);
	m_playlistGridView.AddListener(this);
	m_yearView.AddListener(this);
	m_monthView.AddListener(this);
	m_screenshotView.AddListener(this);
	return ret;
}

int PhotoImportMainPage::Close()
{
	m_furlStack.Clear();
	m_titleBar.Finalize();
	m_topView.RemoveListener(this);
	m_gridView.RemoveListener(this);
	m_playlistView.RemoveListener(this);
	m_playlistGridView.RemoveListener(this);
	m_yearView.RemoveListener(this);
	m_monthView.RemoveListener(this);
	m_screenshotView.RemoveListener(this);
	m_selectBar.RemoveListener(this);
	m_topView.Destroy();
	m_gridView.Destroy();
	m_playlistView.Destroy();
	m_playlistGridView.Destroy();
	m_yearView.Destroy();
	m_monthView.Destroy();
	m_screenshotView.Destroy();
	return DialogPage::Close();
}

__attribute__((noinline))
intrusive_ptr<BasicSelectionManager> PhotoImportMainPage::GetSelectionManager()
{
	if (m_currentView != NULL)
		return m_currentView->GetSelectionManager();
	return intrusive_ptr<BasicSelectionManager>();
}

void PhotoImportMainPage::HideBackShowCancel()
{
	ui::CornerButton *backBtn = NULL;
	ui::Widget *found = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_BACK_BTN_ID), 2);
	if (found != NULL && found->IsInherit(ui::CornerButton::TypeName()))
		backBtn = static_cast<ui::CornerButton *>(found);

	if (backBtn != NULL) {
		ScePafWidget_F1176ACC(backBtn, (common::transition::Type)0xFF, 0.0f, NULL, NULL);
		ui::Widget *cancelBtn =
			FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
		if (cancelBtn != NULL) {
			ScePafWidget_164BFFA5(backBtn, PHOTOIMPORT_KEY_CANCEL_MASK);
			ScePafWidget_21125870(cancelBtn, PHOTOIMPORT_KEY_CANCEL_MASK);
		}
	}
}

void PhotoImportMainPage::ShowBackHideCancel()
{
	ui::CornerButton *backBtn = NULL;
	ui::Widget *found = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_BACK_BTN_ID), 2);
	if (found != NULL && found->IsInherit(ui::CornerButton::TypeName()))
		backBtn = static_cast<ui::CornerButton *>(found);

	if (backBtn != NULL) {
		ScePafWidget_44B22ACA(backBtn, (common::transition::Type)0xFF, 0.0f, NULL, NULL);
		ui::Widget *cancelBtn =
			FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
		if (cancelBtn != NULL) {
			ScePafWidget_164BFFA5(cancelBtn, PHOTOIMPORT_KEY_CANCEL_MASK);
			ScePafWidget_21125870(backBtn, PHOTOIMPORT_KEY_CANCEL_MASK);
		}
	}
}

ui::FileList *PhotoImportMainPage::GetCurrentFileList()
{
	SceSize count = m_furlStack.GetCount();
	if (count == 0)
		return NULL;
	ui::Widget *topWidget = m_furlStack.GetWidget((SceUInt32)(count - 1));
	if (topWidget == NULL || !topWidget->IsInherit(ui::Plane::TypeName()))
		return NULL;

	ui::Widget *found = topWidget->FindChild(IDParam("PHOTOFILELIST"), 0);
	if (found == NULL || !found->IsInherit(ui::FileList::TypeName()))
		return NULL;
	return static_cast<ui::FileList *>(found);
}

void PhotoImportMainPage::OnSelectBarEvent(int32_t event, const IDParam *buttonId)
{
	if (event != 0 || buttonId == NULL)
		return;

	uint32_t hash = buttonId->GetIDHash();
	if (hash == PHOTOIMPORT_SELECT_BAR_IMPORT_BTN_ID) {
		Notify(0, NULL);
	} else if (hash == PHOTOIMPORT_SELECT_BAR_CLEAR_BTN_ID) {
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

void PhotoImportMainPage::PushView(PhotoListBase *view, const PhotoTitleItem &titleItem)
{
	ui::Widget *container = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_CONTAINER_ID), 2);
	if (view == NULL)
		return;

	m_currentView = view;

	char viewNameBuf[128];
	sce_paf_snprintf(viewNameBuf, sizeof(viewNameBuf), "view_%p_%p_%p_%u",
			 m_plugin, GetRoot(), this, (unsigned int)m_furlStack.GetCount());
	paf::string viewName(viewNameBuf);
	ui::Widget *plane = m_plugin->CreateWidget(
		container, "plane", IDParam(viewName), IDParam(s_empty_name, 0));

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

	PhotoViewStackEntry entry;
	entry.view = view;
	entry.plane = plane;
	entry.fileList = fileList;
	m_viewStack.push_back(entry);
}

void PhotoImportMainPage::PushAlbumView(intrusive_ptr<DBRecordAccessor> accessor)
{
	if (accessor.get() == NULL)
		return;

	paf::string titleUtf8(accessor->GetString("title", "-"));
	paf::wstring titleUtf16;
	common::Utf8ToUtf16(titleUtf8, &titleUtf16, 0);

	SceInt64 listId = accessor->GetInt64("list_id", 0);
	m_playlistGridView.SetListId(listId);

	PhotoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;
	titleItem.title = titleUtf16;
	PushView(&m_playlistGridView, titleItem);
}

__attribute__((noinline))
void PhotoImportMainPage::OnPlaylistViewEvent(int32_t event, const PhotoListEvent *listEvent)
{
	if (event == 0 && listEvent != NULL && listEvent->visualizer != NULL)
		PushAlbumView(listEvent->visualizer->m_recordAccessor);
}

void PhotoImportMainPage::OnGridEvent(int32_t event, void *arg)
{
	(void)arg;
	if (event == 3 || event == 4)
		return;
	if (event == 1) {
		intrusive_ptr<BasicSelectionManager> sel = m_gridView.GetSelectionManager();
		if (sel.get() != NULL) {
			if (sel->GetSelectedCount() != 0) {
				m_selectBar.EnableButton(
					IDParam(s_empty_name, PHOTOIMPORT_SELECT_BAR_IMPORT_BTN_ID));
				m_selectBar.Show();
				HideBackShowCancel();
			} else {
				m_selectBar.DisableButton(
					IDParam(s_empty_name, PHOTOIMPORT_SELECT_BAR_IMPORT_BTN_ID));
				m_selectBar.Hide();
				if (m_furlStack.GetCount() <= 1)
					HideBackShowCancel();
				else
					ShowBackHideCancel();
			}
		}
	} else if (event == 0) {
		Notify(0, NULL);
	}
}

void PhotoImportMainPage::PushScreenshotGroupView(intrusive_ptr<DBRecordAccessor> accessor)
{
	if (accessor.get() == NULL)
		return;

	paf::string appTitle(accessor->GetString("appli_title", ""));
	paf::string extraWhere = (appTitle.length() != 0)
		? paf::string(" AND appli_title=?")
		: paf::string(" AND appli_title ISNULL");

	PhotoCellSourceParam queryParam(PHOTO_QUERY_SCREENSHOT_ITEMS, PHOTO_SORT_CREATED_TIME_ASC);
	common::SharedPtr<OwnedValueList> bindValues(new OwnedValueList());
	if (appTitle.length() != 0) {
		dbutil::Value val;
		sce_paf_memset(&val, 0, sizeof(val));
		val.type = SQLITE_TEXT;
		val.size = (int)appTitle.length();
		val.data.text = appTitle.c_str();
		dbutil::OwnedValue owned(val, NULL);
		bindValues->push_back(owned);
	}
	queryParam.m_extraWhere = extraWhere;
	queryParam.m_bindValues = bindValues;

	m_gridView.SetEmptyTemplateId(kEmptyInfoTemplateId);
	m_gridView.SetQueryParam(queryParam);

	PhotoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;
	if (appTitle.length() != 0) {
		paf::wstring wideTitle;
		common::Utf8ToUtf16(appTitle, &wideTitle, 0);
		titleItem.title = wideTitle;
	} else {
		const wchar_t *unknownTitle =
			GetString(IDParam(s_empty_name, PHOTOIMPORT_MSG_UNKNOWN_APP_TITLE_ID));
		titleItem.title = (unknownTitle != NULL) ? paf::wstring(unknownTitle) : paf::wstring();
	}
	PushView(&m_gridView, titleItem);
}

__attribute__((noinline))
void PhotoImportMainPage::OnScreenshotViewEvent(int32_t event, const PhotoListEvent *listEvent)
{
	if (event == 0 && listEvent != NULL && listEvent->visualizer != NULL)
		PushScreenshotGroupView(listEvent->visualizer->m_recordAccessor);
}

void PhotoImportMainPage::PushMonthGroupView(intrusive_ptr<DBRecordAccessor> accessor)
{
	if (accessor.get() == NULL)
		return;

	paf::string createdTime(accessor->GetString("created_time", ""));
	datetime::DateTime dt = datetime::DateTime::ParseSQLiteDateTime(createdTime.c_str());

	char datePattern[64];
	sce_paf_snprintf(datePattern, sizeof(datePattern), "%04d-%02d-__", dt.m_year, dt.m_month);

	PhotoCellSourceParam queryParam(PHOTO_QUERY_MONTH_ITEMS, PHOTO_SORT_CREATED_TIME_ASC);
	common::SharedPtr<OwnedValueList> bindValues(new OwnedValueList());
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_TEXT;
	val.size = (int)sce_paf_strlen(datePattern);
	val.data.text = datePattern;
	dbutil::OwnedValue owned(val, NULL);
	bindValues->push_back(owned);
	queryParam.m_extraWhere = " AND date(created_time) LIKE ?";
	queryParam.m_bindValues = bindValues;

	m_gridView.SetEmptyTemplateId(kEmptyInfoTemplateId);
	m_gridView.SetQueryParam(queryParam);

	PhotoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;

	wchar_t yearBuf[32];
	sce_paf_swprintf(yearBuf, 32, L"%d", dt.m_year);
	const wchar_t *fmt = GetString(kMonthTitleMsgIds[dt.m_month - 1]);
	titleItem.title = NearDialogFormat(fmt, yearBuf);
	PushView(&m_gridView, titleItem);
}

__attribute__((noinline))
void PhotoImportMainPage::OnMonthViewEvent(int32_t event, const PhotoListEvent *listEvent)
{
	if (event == 0 && listEvent != NULL && listEvent->visualizer != NULL)
		PushMonthGroupView(listEvent->visualizer->m_recordAccessor);
}

void PhotoImportMainPage::PushYearGroupView(intrusive_ptr<DBRecordAccessor> accessor)
{
	if (accessor.get() == NULL)
		return;

	paf::string createdTime(accessor->GetString("created_time", ""));
	datetime::DateTime dt = datetime::DateTime::ParseSQLiteDateTime(createdTime.c_str());

	char datePattern[64];
	sce_paf_snprintf(datePattern, sizeof(datePattern), "%04d-__-__", dt.m_year);

	PhotoCellSourceParam queryParam(PHOTO_QUERY_YEAR_ITEMS, PHOTO_SORT_CREATED_TIME_ASC);
	common::SharedPtr<OwnedValueList> bindValues(new OwnedValueList());
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_TEXT;
	val.size = (int)sce_paf_strlen(datePattern);
	val.data.text = datePattern;
	dbutil::OwnedValue owned(val, NULL);
	bindValues->push_back(owned);
	queryParam.m_extraWhere = " AND date(created_time) LIKE ?";
	queryParam.m_bindValues = bindValues;

	m_gridView.SetEmptyTemplateId(kEmptyInfoTemplateId);
	m_gridView.SetQueryParam(queryParam);

	PhotoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;

	wchar_t yearBuf[32];
	sce_paf_swprintf(yearBuf, 32, L"%d", dt.m_year);
	const wchar_t *fmt = GetString(kYearTitleMsgId);
	titleItem.title = NearDialogFormat(fmt, yearBuf);
	PushView(&m_gridView, titleItem);
}

__attribute__((noinline))
void PhotoImportMainPage::OnYearViewEvent(int32_t event, const PhotoListEvent *listEvent)
{
	if (event == 0 && listEvent != NULL && listEvent->visualizer != NULL)
		PushYearGroupView(listEvent->visualizer->m_recordAccessor);
}

void PhotoImportMainPage::PushAlbumsView()
{
	PhotoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *str = GetString(IDParam(s_empty_name, PHOTOIMPORT_MSG_ALBUMS_TITLE_ID));
	titleItem.title = (str != NULL) ? paf::wstring(str) : paf::wstring();
	PushView(&m_playlistView, titleItem);
}

void PhotoImportMainPage::PushScreenshotsView()
{
	PhotoTitleItem titleItem;
	m_screenshotView.SetEmptyTemplateId(kEmptyInfoTemplateId);
	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *str = GetString(IDParam(s_empty_name, PHOTOIMPORT_MSG_SCREENSHOT_TITLE_ID));
	titleItem.title = (str != NULL) ? paf::wstring(str) : paf::wstring();
	PushView(&m_screenshotView, titleItem);
}

void PhotoImportMainPage::PushCameraView()
{
	PhotoTitleItem titleItem;
	PhotoCellSourceParam queryParam(PHOTO_QUERY_CAMERA_ALL, PHOTO_SORT_CREATED_TIME_ASC);
	m_gridView.SetEmptyTemplateId(kEmptyInfoTemplateId);
	m_gridView.SetQueryParam(queryParam);
	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *str = GetString(IDParam(s_empty_name, PHOTOIMPORT_MSG_CAMERA_TITLE_ID));
	titleItem.title = (str != NULL) ? paf::wstring(str) : paf::wstring();
	PushView(&m_gridView, titleItem);
}

void PhotoImportMainPage::PushAllView()
{
	PhotoTitleItem titleItem;
	PhotoCellSourceParam queryParam(PHOTO_QUERY_ALL, PHOTO_SORT_CREATED_TIME_ASC);
	m_gridView.SetQueryParam(queryParam);
	m_gridView.SetEmptyTemplateId(kEmptyInfoTemplateId);
	titleItem.templateId = m_layoutConfig.titleItemId;

	const wchar_t *str = GetString(IDParam(s_empty_name, PHOTOIMPORT_MSG_ALL_TITLE_ID));
	titleItem.title = (str != NULL) ? paf::wstring(str) : paf::wstring();

	const PhotoAppQuirk *quirk = GetPhotoAppQuirk();
	if (quirk != NULL) {
		Locale prevLocale = (Locale)m_plugin->m_locale;
		m_plugin->SetLocale(quirk->titleLocale);
		const wchar_t *quirkTitle = GetString(quirk->titleMsgId);
		titleItem.title = (quirkTitle != NULL) ? paf::wstring(quirkTitle) : paf::wstring();
		m_plugin->SetLocale(prevLocale);
	}
	PushView(&m_gridView, titleItem);
}

void PhotoImportMainPage::PushMonthsView()
{
	PhotoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *str = GetString(IDParam(s_empty_name, PHOTOIMPORT_MSG_MONTHS_TITLE_ID));
	titleItem.title = (str != NULL) ? paf::wstring(str) : paf::wstring();
	PushView(&m_monthView, titleItem);
}

void PhotoImportMainPage::PushYearsView()
{
	PhotoTitleItem titleItem;
	titleItem.templateId = m_layoutConfig.titleItemId;
	const wchar_t *str = GetString(IDParam("msg_by_year"));
	titleItem.title = (str != NULL) ? paf::wstring(str) : paf::wstring();
	PushView(&m_yearView, titleItem);
}

void PhotoImportMainPage::OnTopViewEvent(int32_t event, const PhotoListEvent *listEvent)
{
	if (event != 0 || listEvent == NULL)
		return;

	switch (listEvent->segmentIndex) {
	case 0:
		PushMonthsView();
		break;
	case 1:
		PushYearsView();
		break;
	case 2:
		PushAllView();
		break;
	case 3:
		PushCameraView();
		break;
	case 4:
		PushScreenshotsView();
		break;
	case 5:
		PushAlbumsView();
		break;
	default:
		break;
	}
}

void PhotoImportMainPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_topView) {
		OnTopViewEvent(event, static_cast<const PhotoListEvent *>(arg));
	} else if (sender == &m_yearView) {
		OnYearViewEvent(event, static_cast<const PhotoListEvent *>(arg));
	} else if (sender == &m_monthView) {
		OnMonthViewEvent(event, static_cast<const PhotoListEvent *>(arg));
	} else if (sender == &m_screenshotView) {
		OnScreenshotViewEvent(event, static_cast<const PhotoListEvent *>(arg));
	} else if (sender == &m_gridView) {
		OnGridEvent(event, arg);
	} else if (sender == &m_playlistView) {
		OnPlaylistViewEvent(event, static_cast<const PhotoListEvent *>(arg));
	} else if (sender == &m_playlistGridView) {
		return;
	} else if (sender == &m_selectBar) {
		OnSelectBarEvent(event, static_cast<const IDParam *>(arg));
	}
}

void PhotoImportMainPage::PushInitialView()
{
	SceUInt32 mask = m_visibleCategory & SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT;
	if (mask == 0)
		return;

	SceInt32 bitCount = 0;
	for (SceUInt32 v = mask; v != 0; v >>= 1) {
		if ((v & 1u) != 0)
			++bitCount;
	}

	if (bitCount > 1) {
		struct CategoryBitEntry {
			SceUInt32 mask;
			SceInt32 categoryIndex;
		};
		const CategoryBitEntry kCategoryTable[6] = {
			{ 0x01u, 2 },
			{ 0x02u, 3 },
			{ 0x04u, 4 },
			{ 0x08u, 5 },
			{ 0x10u, 0 },
			{ 0x20u, 1 }
		};
		for (SceUInt32 i = 0; i < 6; ++i) {
			if ((kCategoryTable[i].mask & m_visibleCategory) != 0)
				m_topView.EnableCategory(kCategoryTable[i].categoryIndex);
		}
		PhotoTitleItem titleItem;
		titleItem.templateId = m_layoutConfig.titleItemId;
		const wchar_t *str = GetString(IDParam(s_empty_name, PHOTOIMPORT_MSG_TOP_TITLE_ID));
		titleItem.title = (str != NULL) ? paf::wstring(str) : paf::wstring();
		PushView(&m_topView, titleItem);
	} else if (bitCount == 1) {
		switch (mask) {
		case 1:
			PushAllView();
			break;
		case 2:
			PushCameraView();
			break;
		case 4:
			PushScreenshotsView();
			break;
		case 8:
			PushAlbumsView();
			break;
		case 16:
			PushMonthsView();
			break;
		case 32:
			PushYearsView();
			break;
		default:
			break;
		}
	}
}

void PhotoImportMainPage::OnInit(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;

	ui::Widget *bg = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_BG_ID), 2);
	if (bg != NULL)
		bg->SetColor(m_layoutConfig.bgColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	ui::Widget *container = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_CONTAINER_ID), 2);
	if (container != NULL) {
		container->m_clip_children = true;
		container->SetSize(m_layoutConfig.listSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	ui::Widget *backBtn = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_BACK_BTN_ID), 0);
	if (backBtn != NULL) {
		backBtn->SetParent(backBtn->m_parent, NULL, 6);
		MakeButton(backBtn);
	}

	ui::Widget *cancelBtn = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
	if (cancelBtn != NULL) {
		cancelBtn->SetParent(cancelBtn->m_parent, NULL, 6);
		cancelBtn->SetPos(m_layoutConfig.cancelBtnPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		MakeButton(cancelBtn);
	}

	m_selectBar.Init(GetRoot());
	m_selectBar.RegisterButton(IDParam(s_empty_name, PHOTOIMPORT_SELECT_BAR_IMPORT_BTN_ID));
	m_selectBar.RegisterButton(IDParam(s_empty_name, PHOTOIMPORT_SELECT_BAR_CLEAR_BTN_ID));

	PhotoQueryStageProvider::SetFilterPhotoOnly(1);
	PushInitialView();
}

void PhotoImportMainPage::PopView(FurlStack *stack, PhotoImportMainPage *page)
{
	ui::Widget *popped = stack->Pop();
	if (popped != NULL) {
		if (popped->m_meta_alpha == 0.0f) {
			popped->DestroyWidget();
		} else {
			popped->SetMetaAlpha(0.0f, new paf::Timer(200.0f),
					     ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
					     PopAnimEndCallback, page);
		}
	}

	if (m_furlStack.GetCount() <= 1)
		HideBackShowCancel();
	else
		ShowBackHideCancel();

	m_titleBar.Pop();
	if (m_viewStack.size() >= 1)
		m_currentView = m_viewStack[m_viewStack.size() - 1].view;
}

void PhotoImportMainPage::OnDecide(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)e;
	ui::Widget *widget = static_cast<ui::Widget *>(self);
	uint32_t idHash = widget->m_name.GetIDHash();

	if (idHash == PHOTOIMPORT_WIDGET_CANCEL_BTN_ID) {
		Notify(2, NULL);
	} else if (idHash == PHOTOIMPORT_WIDGET_BACK_BTN_ID) {
		if (m_furlStack.GetCount() <= 1)
			Notify(2, NULL);
		else
			PopView(&m_furlStack, this);
	}
}

void PhotoImportMainPage::OnHidden()
{
	Notify(3, NULL);
}

void PhotoImportMainPage::PopAnimEndCallback(paf::Timer *timer, ui::AnimListener *listener,
					     void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)argA;
	(void)userdata;
	(void)argC;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

void PhotoImportMainPage::EmptyInfoShownCallback(const IDParam &templateId, ui::Widget *widget,
						 void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoImportMainPage *>(userdata)->OnEmptyInfoShown(templateId, widget);
}

void PhotoImportMainPage::OnEmptyInfoShown(const IDParam &templateId, ui::Widget *widget)
{
	(void)templateId;
	(void)widget;
	ui::Widget *cancelBtn = FindChild(IDParam(s_empty_name, PHOTOIMPORT_WIDGET_CANCEL_BTN_ID), 0);
	if (cancelBtn != NULL)
		cancelBtn->SetFocus(NULL);
}

/* --- ScePhotoImportPhotoGetResultJob --- */

ScePhotoImportPhotoGetResultJob::ScePhotoImportPhotoGetResultJob(
	intrusive_ptr<BasicSelectionManager> selection,
	const ScePhotoImportDialogParam *param,
	ScePhotoImportDialog *dialog)
	: common::SlotJobItem("ScePhotoImportPhotoGetResultJob", NULL),
	  m_selection(selection),
	  m_param(param),
	  m_dialog(dialog),
	  m_importedCount(0),
	  m_jobResult(SCE_OK)
{
}

ScePhotoImportPhotoGetResultJob::~ScePhotoImportPhotoGetResultJob()
{
}

static SceInt32 ReadTextColumn(dbutil::Record *rec, const char *colName,
			       char *dst, SceSize dstCapacity)
{
	dbutil::Value val;
	if (rec->GetValue(paf::string(colName), &val) != SCE_OK)
		return PHOTOIMPORT_DIALOG_ERROR_DB_QUERY;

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
	return PHOTOIMPORT_DIALOG_ERROR_DB_QUERY;
}

static SceInt32 ReadIntColumn(dbutil::Record *rec, const char *colName, SceUInt32 &outVal)
{
	dbutil::Value val;
	if (rec->GetValue(paf::string(colName), &val) != SCE_OK)
		return PHOTOIMPORT_DIALOG_ERROR_DB_QUERY;

	if (val.type == SQLITE_INTEGER) {
		outVal = (SceUInt32)val.data.integer;
		return SCE_OK;
	}
	if (val.type == SQLITE_NULL) {
		outVal = 0;
		return SCE_OK;
	}
	return PHOTOIMPORT_DIALOG_ERROR_DB_QUERY;
}

SceInt32 ScePhotoImportPhotoGetResultJob::Run()
{
	SceInt32 result = PHOTOIMPORT_DIALOG_ERROR_INVALID_ITEM;
	SceUInt32 importedCount = 0;

	for (SelectionMap::iterator it = m_selection->m_selected.begin();
	     it != m_selection->m_selected.end();
	     ++it) {
		if (importedCount >= m_param->itemCount)
			break;

		ScePhotoImportDialogItemData *item = &m_param->itemData[importedCount];
		SceInt64 mrid = it->first;
		dbutil::Connection *conn = DBManager::GetConnection(0);
		dbutil::RowidResult rowidResult;

		if (item == NULL) {
			result = PHOTOIMPORT_DIALOG_ERROR_INVALID_ITEM;
			break;
		}
		if (conn == NULL) {
			result = PHOTOIMPORT_DIALOG_ERROR_DB_QUERY;
			break;
		}

		char mridBuf[64];
		sce_paf_snprintf(mridBuf, sizeof(mridBuf), "%lld", (long long)mrid);
		paf::string sql = paf::string("SELECT mrid FROM tbl_VPContent WHERE mrid=") + mridBuf;

		if (conn->Execute(sql, 0, NULL, &rowidResult, NULL, NULL) == SCE_OK &&
		    rowidResult.m_rowids.size() > 0) {
			SceInt64 rowid = rowidResult.GetRowid(0);
			dbutil::RefPtr<dbutil::Record> rec;
			if (rowidResult.OpenRecord(
				    rowid,
				    paf::string("content_path, title, width, height, orientation_type"),
				    &rec) == SCE_OK && rec.m_ptr != NULL) {
				SceUInt32 width = 0;
				SceUInt32 height = 0;
				SceUInt32 orientation = 0;
				if (ReadTextColumn(rec.m_ptr, "content_path",
						   (char *)item->fileData.fileName,
						   SCE_PHOTOIMPORT_DIALOG_MAX_FS_PATH) == SCE_OK &&
				    ReadTextColumn(rec.m_ptr, "title",
						   (char *)item->fileData.photoTitle,
						   SCE_PHOTOIMPORT_DIALOG_MAX_PHOTO_TITLE_SIZE) == SCE_OK &&
				    ReadIntColumn(rec.m_ptr, "width", width) == SCE_OK &&
				    ReadIntColumn(rec.m_ptr, "height", height) == SCE_OK &&
				    ReadIntColumn(rec.m_ptr, "orientation_type", orientation) == SCE_OK) {
					item->dataSub.width = width;
					item->dataSub.height = height;
					item->dataSub.orientation =
						(ScePhotoImportDialogOrientation)orientation;

					const char *uxPrefix = "ux0:/picture";
					SceSize prefixLen = (SceSize)sce_paf_strlen(uxPrefix);
					if (sce_paf_strncmp((const char *)item->fileData.fileName,
							    uxPrefix, prefixLen) == 0) {
						paf::string suffix((const char *)item->fileData.fileName + prefixLen);
						paf::string mapped = paf::string("photo0:") + suffix;
						sce_paf_strncpy((char *)item->fileData.fileName,
								mapped.c_str(),
								SCE_PHOTOIMPORT_DIALOG_MAX_FS_PATH);
					}
				}
			}
		}

		sce_paf_snprintf(mridBuf, sizeof(mridBuf), "%lld", (long long)mrid);
		sql = paf::string("SELECT id FROM tbl_Photo WHERE base_id=") + mridBuf;
		SceInt32 queryRet = conn->Execute(sql, 0, NULL, &rowidResult, NULL, NULL);
		if (queryRet != SCE_OK) {
			result = PHOTOIMPORT_DIALOG_ERROR_DB_EXEC;
		} else if (rowidResult.m_rowids.size() > 0) {
			SceInt64 rowid = rowidResult.GetRowid(0);
			dbutil::RefPtr<dbutil::Record> rec;
			queryRet = rowidResult.OpenRecord(rowid, paf::string("codec_type"), &rec);
			if (queryRet == SCE_OK && rec.m_ptr != NULL) {
				SceUInt32 codecType = 0;
				queryRet = ReadIntColumn(rec.m_ptr, "codec_type", codecType);
				if (queryRet == SCE_OK) {
					switch (codecType) {
					case 0x11u:
						item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_JPEG;
						break;
					case 0x12u:
						item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_PNG;
						break;
					case 0x13u:
						item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_TIFF;
						break;
					case 0x14u:
						item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_BMP;
						break;
					case 0x15u:
						item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_GIF;
						break;
					case 0x1Bu:
						if (SceLibKernel_9F793F84() < 0x01800000u)
							item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_JPEG;
						else
							item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_MPO;
						break;
					default:
						item->dataSub.format = SCE_PHOTOIMPORT_DIALOG_FORMAT_TYPE_UNKNOWN;
						break;
					}
				}
			}
			result = queryRet;
		} else {
			result = SCE_OK;
		}

		if (result != SCE_OK)
			break;
		++importedCount;
	}

	if (result == SCE_OK)
		m_importedCount = importedCount;
	return result;
}

void ScePhotoImportPhotoGetResultJob::Finish(SceInt32 result)
{
	m_jobResult = result;
	common::SlotJobItem::Finish(result);
}
