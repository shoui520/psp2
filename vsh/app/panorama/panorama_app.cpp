/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): main application class (PanoramaApp).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <apputil.h>
#include <kernel/modulemgr.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <common/job_slots.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <framework.h>
#include <graphics/color.h>
#include <job/job.h>
#include <widget/core/environment.h>
#include <vsh/app/common/src/console_info/console_info.h>
#include <vsh/app/common/src/dbutil/dcn_client.h>
#include <vsh/app/kids_app/shell_util.h>
#include <vsh/app/shell/db_check.h>
#include <vsh/cdlg/src/photoreview_dialog/src/input_listener.h>
#include "panorama_app.h"
#include "panorama_db_manager.h"
#include "panorama_job_queue.h"
#include "panorama_screen_orientation.h"
#include "panorama_space_sensor.h"

using namespace paf;

extern "C" {
int sceAppMgrMmsMount(int id, char *mountPoint);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
int _vshAppMgrRegisterPath(const char *path, void *arg, void *unused);
int dbSetupHandleRecoveryError(int setupError, const char *dbPath, int *outAction);
}

#define PANORAMA_CONTENT_OPERATION_MODULE	"vs0:vsh/common/content_operation.suprx"
#define PANORAMA_APP_SETTINGS_MODULE		"vs0:vsh/common/app_settings.suprx"
#define PANORAMA_STITCH_CORE_MODULE		"vs0:app/NPXS10095/stitch_core_prx.suprx"
#define PANORAMA_STITCH_MODULE			"vs0:app/NPXS10095/stitch_prx.suprx"
#define PANORAMA_PHOTO_DB_PATH			"ux0:/mms/photo/AVContent.db"
#define PANORAMA_TEMP_ROOT			"photo0:temp"
#define PANORAMA_TEMP_DIR			"photo0:temp/panorama"
#define PANORAMA_TEMP_CAMERA_DIR		"photo0:temp/panorama/camera"
#define PANORAMA_URI_PREFIX			"scepanorama:"
#define PANORAMA_URI_PREFIX_LEN			12
#define PANORAMA_DB_BUSY_TIMEOUT_MS		30000
#define PANORAMA_MMS_MOUNT_PHOTO		400
#define PANORAMA_SETTING_VERSION_KEY		"setting_version"
#define PANORAMA_SETTING_VERSION		1
#define PANORAMA_CONSOLE_INFO_LAUNCH		231

#define PANORAMA_INIT_ERR_STITCH_CORE		1
#define PANORAMA_INIT_ERR_STITCH		2

#define RCO_MSG_PANORAMIC_CAMERA		0x05DD4218u
#define RCO_MSG_NEED_MEMORY_CARD		0x0937BB56u
#define RCO_MSG_ERROR_OCCURRED			0xC51AA4A4u

class PanoramaProcessInitJob : public common::SlotJobItem {
public:
	PanoramaProcessInitJob(PanoramaApp *app, Plugin *plugin)
		: common::SlotJobItem("ScePanoramaProcessInitJob", NULL),
		  m_app(app), m_plugin(plugin)
	{
	}

	virtual ~PanoramaProcessInitJob()
	{
	}

	virtual int Run()
	{
		m_app->Initialize(m_plugin);
		return 0;
	}

	PanoramaApp *m_app;
	Plugin *m_plugin;
};

class PanoramaProcessResumeJob : public common::SlotJobItem {
public:
	PanoramaProcessResumeJob(const string &command)
		: common::SlotJobItem("ScePanoramaProcessResumeJob", NULL),
		  m_command(command)
	{
	}

	virtual ~PanoramaProcessResumeJob()
	{
	}

	virtual int Run()
	{
		return 0;
	}

	string m_command;
};

PanoramaApp::PanoramaApp(Plugin *plugin)
	: PluginApp(plugin),
	  m_pageMap(),
	  m_bgPage(plugin),
	  m_controller(plugin),
	  m_settings(plugin),
	  m_command(""),
	  m_state(APP_STATE_NONE),
	  m_dbCheckResult(0)
{
	ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();

	if (env != NULL && env->m_focus_enabled) {
		ui::EntryRange range = { 155, 170 };

		ScePafWidget_094DF388(env, &range);
	}
	m_jobSlots.Grow(JOB_SLOT_COUNT);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
}

PanoramaApp::~PanoramaApp()
{
}

int PanoramaApp::Init(Plugin *plugin)
{
	int timeZone = 0;

	if (sceRegMgrGetKeyInt("/CONFIG/DATE", "time_zone", &timeZone) < 0)
		timeZone = 0;

	int summerTime = 0;

	if (sceRegMgrGetKeyInt("/CONFIG/DATE", "summer_time", &summerTime) >= 0) {
		if (summerTime != 0 && summerTime != 1)
			summerTime = 0;
	} else {
		summerTime = 0;
	}

	PanoramaJobQueueInit();
	CreateMotionListener();
	CreateScreenOrientation();
	CreateInputListener();
	XuiShellUtilInitialize();
	return 0;
}

void PanoramaApp::StartInternal(Plugin *plugin)
{
	StartMotionListener();
	StartScreenOrientation();
	StartInputListener();

	common::SharedPtr<job::JobItem> item(new PanoramaProcessInitJob(this, plugin));

	m_jobSlots.Enqueue(JOB_SLOT_INIT, PanoramaJobQueueGetDefault(), item);
}

int PanoramaApp::Start(Plugin *plugin)
{
	StartInternal(plugin);
	return 0;
}

int PanoramaApp::Stop(Plugin *plugin)
{
	StopInputListener();
	StopMotionListener();
	StopScreenOrientation();
	m_controller.Close(plugin);
	return 0;
}

int PanoramaApp::Exit(Plugin *plugin)
{
	m_messageDialog.RemoveListener(this);
	m_controller.RemoveListener(this);
	m_controller.Terminate(plugin);
	XuiShellUtilTerminate();
	sceAppUtilPhotoUmount();
	sceAppUtilShutdown();
	PanoramaDbManager::Finalize();
	DestroyInputListener();
	DestroyMotionListener();
	DestroyScreenOrientation();
	PanoramaJobQueueTerm();
	dbutil::DCNClient::Finalize(false);
	return 0;
}

int32_t PanoramaApp::Relaunch(const string &command)
{
	m_command = command;
	return 0;
}

void PanoramaApp::Resume()
{
	if (m_state == APP_STATE_READY) {
		m_controller.ResetCamera();
		Launch(string(PANORAMA_URI_PREFIX));
	}
}

void PanoramaApp::Suspend()
{
}

static __attribute__((noinline)) int RegisterAppMgrPath(const char *path, void *arg)
{
	int registerOut[3];

	return _vshAppMgrRegisterPath(path, arg, registerOut);
}

void PanoramaApp::SetupTempDirs()
{
	const char *dirs[3] = {
		PANORAMA_TEMP_ROOT,
		PANORAMA_TEMP_DIR,
		PANORAMA_TEMP_CAMERA_DIR
	};

	Dir::RemoveRecursive(PANORAMA_TEMP_DIR);
	RegisterAppMgrPath(PANORAMA_TEMP_DIR, NULL);
	for (uint32_t i = 0; i < 3; ++i) {
		if (!LocalFile::Exists(dirs[i]))
			Dir::Create(dirs[i], 6);
	}
}

void PanoramaApp::ShowInitError(int errorCode)
{
	GuiDialogParam param("");

	param.plugin = m_plugin;
	param.textId = IDParam(RCO_MSG_ERROR_OCCURRED);
	param.type = errorCode;
	param.option.flags = 1;
	if (m_messageDialog.Open(param) == 0)
		LockInputListener();
}

void PanoramaApp::LoadModules()
{
	int status = 0;
	const SceSysmoduleInternalModuleId modules[7] = {
		SCE_SYSMODULE_INTERNAL_BXCE,
		SCE_SYSMODULE_INTERNAL_SQLITE_VSH,
		SCE_SYSMODULE_INTERNAL_DBUTIL,
		SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR,
		SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG,
		SCE_SYSMODULE_INTERNAL_JPEG_ENC_ARM,
		SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY
	};

	for (uint32_t i = 0; i < 7; ++i)
		status = sceSysmoduleLoadModuleInternal(modules[i]);

	status = sceSysmoduleLoadModule(SCE_SYSMODULE_PHOTO_EXPORT);
	sceKernelLoadStartModule(PANORAMA_CONTENT_OPERATION_MODULE, 0, NULL, 0, NULL, &status);
	sceKernelLoadStartModule(PANORAMA_APP_SETTINGS_MODULE, 0, NULL, 0, NULL, &status);
	status = sceSysmoduleLoadModule(SCE_SYSMODULE_LOCATION_EXTENSION);
	status = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_LOCATION_INTERNAL);
	status = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_ULT);
	if (sceKernelLoadStartModule(PANORAMA_STITCH_CORE_MODULE, 1, NULL, 0, NULL, &status) < 0)
		ShowInitError(PANORAMA_INIT_ERR_STITCH_CORE);
	if (sceKernelLoadStartModule(PANORAMA_STITCH_MODULE, 1, NULL, 0, NULL, &status) < 0)
		ShowInitError(PANORAMA_INIT_ERR_STITCH);
}

void PanoramaApp::Initialize(Plugin *plugin)
{
	LoadModules();
	dbutil::DCNClient::Initialize(NULL);

	char mountPoint[16];

	sceAppMgrMmsMount(PANORAMA_MMS_MOUNT_PHOTO, mountPoint);

	DbCheckParam dbParam;
	DbCheckResult dbResult;

	sce_paf_memset(&dbParam, 0, sizeof(dbParam));
	dbParam.id = 2;
	dbParam.copyFlags = 6;
	dbParam.dirMode = 0x106;

	int dbErr = DbCheckOpen(&dbParam, &dbResult);

	if (dbErr != 0) {
		int action = 0;

		dbSetupHandleRecoveryError(dbErr, PANORAMA_PHOTO_DB_PATH, &action);
		m_dbCheckResult = dbErr;
	}

	SceAppUtilInitParam initParam;
	SceAppUtilBootParam bootParam;

	sceClibMemset(&initParam, 0, sizeof(initParam));
	sceClibMemset(&bootParam, 0, sizeof(bootParam));
	sceAppUtilInit(&initParam, &bootParam);
	sceAppUtilPhotoMount();

	SetupTempDirs();

	if (LocalFile::Exists("ux0:")) {
		PanoramaDbManagerParam param;

		param.dbPath = PANORAMA_PHOTO_DB_PATH;
		param.recoveryName = PANORAMA_PHOTO_DB_PATH;
		param.busyTimeout = PANORAMA_DB_BUSY_TIMEOUT_MS;
		PanoramaDbManager::Initialize(param);
	}

	if (m_settings.Initialize() != 0 ||
	    m_settings.GetInt(PANORAMA_SETTING_VERSION_KEY, 0) != PANORAMA_SETTING_VERSION) {
		m_settings.LoadDefaults();
		m_controller.ResetSettings(&m_settings);
		m_settings.SetInt(PANORAMA_SETTING_VERSION_KEY, PANORAMA_SETTING_VERSION);
		m_settings.Sync();
	}

	m_controller.Initialize(plugin, &m_settings);
	m_controller.AddListener(this);
	m_messageDialog.AddListener(this);
	consoleInfoAddIntAsync(PANORAMA_CONSOLE_INFO_LAUNCH, 1);
}

int32_t PanoramaApp::Launch(const string &command)
{
	if (!LocalFile::Exists("ux0:")) {
		if (!m_imageDialog.IsOpen()) {
			GuiDialogParam param(IDParam("", RCO_MSG_NEED_MEMORY_CARD));

			param.plugin = m_plugin;
			param.headingId = IDParam("", RCO_MSG_PANORAMIC_CAMERA);
			param.standalone = false;
			m_imageDialog.Open(param);
			m_controller.Close(m_plugin);
			m_state = APP_STATE_NO_MEMORY_CARD;
		}
		return 0;
	}

	if (m_state == APP_STATE_NO_MEMORY_CARD)
		m_imageDialog.Close();

	if (command.length() != 0) {
		if (m_jobSlots.Contains(JOB_SLOT_INIT))
			m_jobSlots.Cancel(JOB_SLOT_INIT);
		if (m_jobSlots.Contains(JOB_SLOT_RESUME))
			m_jobSlots.Cancel(JOB_SLOT_RESUME);
		if (command.substr(0, PANORAMA_URI_PREFIX_LEN) == PANORAMA_URI_PREFIX) {
			m_controller.SetCommand(command);
			m_state = APP_STATE_READY;
		}
		common::SharedPtr<job::JobItem> item(new PanoramaProcessResumeJob(command));

		m_jobSlots.Enqueue(JOB_SLOT_RESUME, PanoramaJobQueueGetDefault(), item);
	}
	return 0;
}

void PanoramaApp::OnControllerEvent(int32_t event)
{
	if (event == 0)
		Launch(string("photo:"));
}

void PanoramaApp::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	(void)arg;
	if (sender == &m_controller) {
		OnControllerEvent(event);
	} else if (sender == &m_messageDialog) {
		if (event == GUI_DIALOG_EVENT_CLOSED || event == 0) {
			UnlockInputListener();
			Notify(1);
		}
	}
}

void PanoramaApp::JobRemovedCB(uint32_t slot, common::SharedPtr<job::JobItem> item, void *userdata)
{
	PanoramaApp *app = (PanoramaApp *)userdata;

	app->OnJobRemoved(slot, item);
}

void PanoramaApp::OnJobRemoved(uint32_t slot, common::SharedPtr<job::JobItem> item)
{
	switch (slot) {
	case JOB_SLOT_INIT:
		if (item.get() != NULL) {
			if (m_command.length() == 0)
				m_command = PANORAMA_URI_PREFIX;
			Launch(m_command);
			m_bgPage.Hide(1000.0f);
		}
		break;
	case JOB_SLOT_RESUME:
		if (item.get() != NULL) {
			PanoramaProcessResumeJob *job = (PanoramaProcessResumeJob *)item.get();
			string cmd = job->m_command;

			if (cmd.substr(0, PANORAMA_URI_PREFIX_LEN) == PANORAMA_URI_PREFIX)
				m_controller.Open(cmd);
			m_bgPage.Hide(1000.0f);
		}
		break;
	default:
		break;
	}
}
