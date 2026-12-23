/*
 * system_update_plugin_controller.cpp: SystemUpdateController & helper jobs
 * Covers 0x810c37f2..0x810c6bf8 (CEX).
 */
#include "system_update_plugin_controller.h"
#include "system_update_plugin_corectrl.h"
#include "system_update_plugin_modectrl.h"
#include "system_update_plugin_viewctrl.h"
#include "system_update_plugin_downloadjob.h"
#include "system_update_plugin_search_updatelist.h"
#include "system_update_extra_jobs.h"
#include "system_update_wizard_senario.h"
#include "page/system_update_updating_view.h"
#include <std/string.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include <datetime/datetime.h>
#include <widget/w_button.h>
#include <ui_manager.h>
#include <system_update/system_update_file.h>
#include <system_update/system_update_registry.h>
#include <vsh/app/safemode/system_update_wordprocessor.h>

extern "C" {
int sceShellUtilLock(SceUInt32 type);
int sceShellUtilUnlock(SceUInt32 type);
int sceShellUtilRegisterEventHandler(int (*handler)(int, int, int, void *), void *userData);
int vshSblAimgrIsTool(void);
}

#define SCE_SHELL_UTIL_LOCK_TYPE_USB_CONNECTION	0x80u
#define SCE_SHELL_UTIL_LOCK_TYPE_UPDATE		0x703u

#define RCO_ID_PAGE_CHECKING_PUP		0x43BF9D88u
#define RCO_ID_PAGE_DETECTED			0xD1EB3E67u
#define RCO_ID_PAGE_CHECKING_SEGMENT		0xEED3A907u
#define RCO_ID_PAGE_START_UPDATE		0x06E921FAu
#define RCO_ID_PAGE_UPDATING			0x2F3A480Du

#define RCO_ID_MSG_CLOSE_APPLICATIONS_CONF	0x38728B58u
#define RCO_ID_MSG_BATTLEVEL_LOW_AC		0x64E52B14u
#define RCO_ID_MSG_BATTLEVEL_LOW_PC		0xC7E36C83u
#define RCO_ID_MSG_BATTLEVEL_LOW_REBOOT		0x341316A3u
#define RCO_ID_MSG_MOBILE_NETWORK_WARNING	0xC3906886u

#define SYSTEM_UPDATE_ERROR_COM_NO_UPDATE	((int)0x801825F7)
#define SYSTEM_UPDATE_ERROR_REGMGR_FATAL	((int)0x801825FD)
#define SYSTEM_UPDATE_ERROR_NO_MEMORY_CTRL	((int)0x801825FE)
#define SYSTEM_UPDATE_ERROR_SD_REMOVED		((int)0x80182480)
#define SYSTEM_UPDATE_ERROR_MC_REMOVED		((int)0x80182482)
#define PAF_ERROR_FILE_NOT_FOUND		((int)0x80AF5022)
#define PAF_ERROR_MEDIA_REMOVED			((int)0x80AF5024)

using namespace paf;
using namespace paf::ui;
using namespace paf::job;
using namespace paf::thread;
using namespace paf::common;

SystemUpdateController *SystemUpdateController::s_instance = NULL;
static bool s_bgdlSuspended = false;
static bool s_checkPupSizeCancelled = false;

static void cancelCheckPupSize()
{
	s_checkPupSizeCancelled = true;
}

namespace {

class ClearBgdlJob : public JobItem {
public:
	ClearBgdlJob(void (*onDone)())
		: JobItem("SceSystemUpdate_ClearBgdlJob", NULL),
		  m_onDone(onDone)
	{
	}
	virtual ~ClearBgdlJob() {}
	virtual int Run()
	{
		SystemUpdatePupDownloadJob::RemoveAllPupFiles();
		return 0;
	}
	virtual void Finish(int result)
	{
		(void)result;
		if (m_onDone != NULL)
			m_onDone();
	}

	void (*m_onDone)();
};

class ResumeBgdlJob : public JobItem {
public:
	ResumeBgdlJob(bool flag, void (*onDone)())
		: JobItem("SceSystemUpdate_ResumeBgdlJob", NULL),
		  m_flag(flag),
		  m_onDone(onDone)
	{
	}
	virtual ~ResumeBgdlJob() {}
	virtual int Run()
	{
		SystemUpdateController *ctrl = SystemUpdateController::Instance();
		if (ctrl != NULL && ctrl->m_ipmiClient != NULL)
			ctrl->m_ipmiClient->ResumeBgdl(m_flag);
		return 0;
	}
	virtual void Finish(int result)
	{
		(void)result;
		if (m_onDone != NULL)
			m_onDone();
	}

	bool m_flag;
	void (*m_onDone)();
};

class SuspendBgdlJob : public JobItem {
public:
	SuspendBgdlJob(int initialErr)
		: JobItem("SceSystemUpdate_SuspendBgdlJob", NULL),
		  m_initialErr(initialErr)
	{
	}
	virtual ~SuspendBgdlJob() {}
	virtual int Run()
	{
		SystemUpdateController *ctrl = SystemUpdateController::Instance();
		if (ctrl != NULL && ctrl->m_ipmiClient != NULL)
			ctrl->m_ipmiClient->SuspendBgdl();
		return 0;
	}
	virtual void Finish(int result)
	{
		(void)result;
		SystemUpdateController *ctrl = SystemUpdateController::Instance();
		if (ctrl != NULL && ctrl->m_scenario != NULL)
			ctrl->m_scenario->OnShellLocked(m_initialErr, 0);
	}

	int m_initialErr;
};

class CheckPupSizeJob : public JobItem {
public:
	CheckPupSizeJob() : JobItem("CheckPupSizeJob", NULL)
	{
		s_checkPupSizeCancelled = false;
	}
	virtual ~CheckPupSizeJob() {}

	virtual int Run()
	{
		LocalFileStat st;
		int ret = 0;
		for (;;) {
			for (;;) {
				Sleep(200);
				st.st_size = 0;
				ret = LocalFile::Getstat(SystemUpdateCoreCtrl::Instance()->GetPupPath(), &st);
				if (ret == 0)
					break;
				if (ret != PAF_ERROR_FILE_NOT_FOUND)
					return ret;
			}
			if (st.st_size >= 1024)
				break;
			if (s_checkPupSizeCancelled) {
				ret = 0;
				break;
			}
		}
		return ret;
	}

	virtual void Finish(int result)
	{
		if (systemUpdateIsShuttingDown())
			return;
		if (result != 0) {
			int err = Bgdl_81130840(result, NULL);
			SystemUpdateViewCtrl::Instance()->ShowError(err, result);
		} else {
			SystemUpdateController::Instance()->m_scenario->OnCheckPupSizeReady();
		}
	}
};

static void disableButtonsRecursive(Widget *w)
{
	if (w == NULL)
		return;
	if (w->IsInherit(Button::TypeName()))
		static_cast<ButtonBase *>(w)->Disable(false);
	SceInt32 num = (SceInt32)w->m_children.size();
	for (SceInt32 i = 0; i < num; i++)
		disableButtonsRecursive(w->GetChild(i));
}

} // namespace

SystemUpdateController::SystemUpdateController()
	: m_textBufs(),
	  m_debugPaths(),
	  m_versionStr(),
	  m_urlStr(),
	  m_updateList(),
	  m_pupUrl(),
	  m_pupCachePath(),
	  m_detectedVersion(),
	  m_localPupPath(),
	  m_localFile()
{
	m_analyzer = NULL;
}

bool SystemUpdateController::Create()
{
	if (s_instance != NULL)
		return false;
	s_instance = new SystemUpdateController();
	return s_instance != NULL;
}

void SystemUpdateController::Destroy()
{
	if (SystemUpdateModeCtrl::Instance() != NULL)
		SystemUpdateModeCtrl::Destroy();
	if (SystemUpdateViewCtrl::Instance() != NULL)
		SystemUpdateViewCtrl::Destroy();
	if (SystemUpdateCoreCtrl::Instance() != NULL)
		SystemUpdateCoreCtrl::Destroy();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

void SystemUpdateController::SetNeedClearBgdl()
{
	m_needClearBgdl = true;
}

void SystemUpdateController::CloseIpmiAndAllPages()
{
	SystemUpdateController *ctrl = s_instance;
	if (ctrl->m_ipmiClient != NULL) {
		Bgdl_811329A2(NULL);
		for (int i = 0; i < 5; i++) {
			if (ctrl->m_ipmiClient->Disconnect() != -2)
				break;
			Sleep(100);
		}
		delete ctrl->m_ipmiClient;
		ctrl->m_ipmiClient = NULL;
	}
	UIManager::closeAllPages();
}

void SystemUpdateController::EnqueueClearBgdlJob()
{
	SharedPtr<JobItem> job(new ClearBgdlJob(NULL));
	if (job.get() != NULL)
		s_instance->m_localQueue->Enqueue(job);
}

void SystemUpdateController::FinishCancelAndClose()
{
	if (m_closing)
		return;
	m_closing = true;

	if (s_bgdlSuspended) {
		if (!m_needClearBgdl) {
			CloseIpmiAndAllPages();
			return;
		}
		SharedPtr<JobItem> job(new ClearBgdlJob(CloseIpmiAndAllPages));
		if (job.get() == NULL || s_instance->m_localQueue->Enqueue(job) != 0)
			CloseIpmiAndAllPages();
		return;
	}

	bool resumeFlag = false;
	if (GetUpdateSource() == 0)
		resumeFlag = !m_scenario->IsComMode();
	Bgdl_81132986(false);

	SharedPtr<JobItem> job(new ResumeBgdlJob(resumeFlag, CloseIpmiAndAllPages));
	if (job.get() == NULL || s_instance->m_localQueue->Enqueue(job) != 0)
		CloseIpmiAndAllPages();
}

SystemUpdateResult SystemUpdateController::CancelJobs()
{
	if (m_checkJob != NULL) {
		m_checkJob->Cancel();
		m_checkJobState = 2;
	}
	if (m_downloadJob != NULL) {
		m_downloadJob->Cancel();
		m_downloadJobState = 2;
	}
	if (m_extractJob1 != NULL) {
		m_extractJob1->Cancel();
		m_extractJob1State = 2;
	}
	if (m_extractJob2 != NULL) {
		m_extractJob2->Cancel();
		m_extractJob2State = 2;
	}
	SystemUpdateResult res = { 0, 0 };
	return res;
}

void SystemUpdateController::CancelAll()
{
	if (m_initialized && !m_cancelling) {
		m_cancelling = true;
		if (SystemUpdateModeCtrl::Instance() != NULL)
			SystemUpdateModeCtrl::Instance()->Term();
		if (SystemUpdateViewCtrl::Instance() != NULL)
			SystemUpdateViewCtrl::Instance()->Term();
		if (SystemUpdateCoreCtrl::Instance() != NULL)
			SystemUpdateCoreCtrl::Instance()->Term();
		CancelJobs();
	}
}

void SystemUpdateController::RequestCancel()
{
	if (!m_cancelling) {
		if (UIManager::isSubMode() == 1) {
			CancelAll();
			systemUpdateSetShuttingDown(m_scenario->IsShuttingDown());
			if (m_downloadJob == NULL ||
			    !static_cast<SystemUpdatePupDownloadJob *>(m_downloadJob)->m_running)
				FinishCancelAndClose();
		} else {
			UIManager::backToPage("system_settings", false);
		}
	}
	cancelCheckPupSize();
}

void SystemUpdateController::Term()
{
	if (!m_initialized)
		return;

	if (m_parseQueue != NULL)
		m_parseQueue->WaitEmpty();
	if (m_localQueue != NULL) {
		m_localQueue->CancelAllItems();
		m_localQueue->WaitEmpty();
	}
	if (m_needClearBgdl)
		SystemUpdatePupDownloadJob::RemoveAllPupFiles();

	if (!s_bgdlSuspended) {
		bool resumeFlag = false;
		if (GetUpdateSource() == 0)
			resumeFlag = !m_scenario->IsComMode();
		Bgdl_81132986(false);
		if (m_ipmiClient != NULL)
			m_ipmiClient->ResumeBgdl(resumeFlag);
	}

	m_lockMutex = new Mutex("SceSystemUpdateLockEnd", 0);
	m_lockCond = new Cond(*m_lockMutex, "SceSystemUpdateLockEnd", 0);
	if (m_lockMutex != NULL)
		m_lockMutex->Lock();
	if (m_shellLockUsb || m_shellLockAll) {
		SceUInt32 mask = 0;
		if (m_shellLockUsb)
			mask = SCE_SHELL_UTIL_LOCK_TYPE_USB_CONNECTION;
		if (m_shellLockAll)
			mask |= SCE_SHELL_UTIL_LOCK_TYPE_UPDATE;
		if (sceShellUtilUnlock(mask) == 0)
			m_shellLockAll = false;
		if (m_lockCond != NULL)
			m_lockCond->Wait(0);
	}
	if (m_lockMutex != NULL)
		m_lockMutex->Unlock();

	delete m_lockCond;
	m_lockCond = NULL;
	delete m_lockMutex;
	m_lockMutex = NULL;
	delete m_dlCond;
	m_dlCond = NULL;
	delete m_dlMutex;
	m_dlMutex = NULL;

	if (m_ipmiClient != NULL) {
		Bgdl_811329A2(NULL);
		for (int i = 0; i < 5; i++) {
			if (m_ipmiClient->Disconnect() != -2)
				break;
			Sleep(100);
		}
		delete m_ipmiClient;
		m_ipmiClient = NULL;
	}

	if (m_localFile.get() != NULL && m_localFile->IsOpened())
		m_localFile->Close();

	sceShellUtilRegisterEventHandler(NULL, NULL);
	m_shellHandlerRegistered = false;

	if (m_checkJob != NULL) {
		if (!m_scenario->m_checkJobEnqueued)
			delete m_checkJob;
		m_checkJob = NULL;
	}
	if (m_downloadJob != NULL) {
		if (!m_scenario->m_downloadJobEnqueued)
			delete m_downloadJob;
		m_downloadJob = NULL;
	}
	if (m_extractJob1 != NULL) {
		delete m_extractJob1;
		m_extractJob1 = NULL;
	}
	if (m_extractJob2 != NULL) {
		delete m_extractJob2;
		m_extractJob2 = NULL;
	}
	delete m_parseQueue;
	m_parseQueue = NULL;
	delete m_localQueue;
	m_localQueue = NULL;
}

SystemUpdateResult SystemUpdateController::LockShellUtil(int lockMode)
{
	m_shellLockMode = lockMode;
	SceUInt32 mask = 0;
	if (lockMode == 1)
		mask = SCE_SHELL_UTIL_LOCK_TYPE_USB_CONNECTION;
	if (lockMode == 0)
		mask |= SCE_SHELL_UTIL_LOCK_TYPE_UPDATE;

	SystemUpdateResult res = { 0, 0 };
	if (sceShellUtilLock(mask) != 0) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
	} else {
		if (lockMode == 0)
			m_lockedForUpdate = true;
	}
	return res;
}

SystemUpdateResult SystemUpdateController::Init(
	Plugin *plugin, SystemUpdateWizardScenario *scenario)
{
	SystemUpdateResult res = { 0, 0 };
	m_plugin = plugin;
	m_needClearBgdl = false;
	m_closing = false;
	m_initialized = false;
	m_scenario = scenario;

	bool ok = SystemUpdateModeCtrl::Create() &&
		  SystemUpdateModeCtrl::Instance()->Init(m_plugin) &&
		  SystemUpdateViewCtrl::Create() &&
		  SystemUpdateViewCtrl::Instance()->Init(m_plugin, m_scenario) &&
		  SystemUpdateCoreCtrl::Create() &&
		  SystemUpdateCoreCtrl::Instance()->Init();

	if (ok) {
		m_localPupPath = "sd0:/PSP2/UPDATE/PSP2UPDAT.PUP";
		m_pupUrl = m_localPupPath.c_str();
		m_cancelling = false;
		m_updateSource = 0;
		m_isMcMode = 0;
		m_hasUpdateList = false;
		m_versionStr.erase(0, string::npos);
		m_urlStr.erase(0, string::npos);
		m_speedRecorded = false;
		m_hasSpeed = false;
		m_downloadPercent = 0;
		m_downloadRemainSec = 0;
		m_downloadPercentUnset = true;
		m_debugJobState = 0;
		m_parseQueue = NULL;
		m_localQueue = NULL;
		m_checkJob = NULL;
		m_downloadJob = NULL;
		m_extractJob1 = NULL;
		m_extractJob2 = NULL;
		m_checkJobState = 0;
		m_downloadJobState = 0;
		m_extractJob1State = 0;
		m_extractJob2State = 0;
		m_shellHandlerRegistered = false;
		m_shellLockAll = false;
		m_shellLockUsb = false;
		m_shellLockMode = 1;
		m_lockMutex = NULL;
		m_lockCond = NULL;
		m_ipmiClient = NULL;
		m_localFile.reset();
		m_extractDoneBeforeUpdatingPage = false;
		m_lockedForUpdate = false;

		m_dlMutex = new Mutex("SceSystemUpdateDl", 0);
		m_dlCond = new Cond(*m_dlMutex, "SceSystemUpdateDl", 0);
		if (m_dlMutex == NULL || m_dlCond == NULL)
			ok = false;
	}

	if (ok) {
		m_downloadRunning = false;
		m_analyzer = reinterpret_cast<SystemUpdateSegmentAnalyzer *>(SystemUpdateCoreCtrl::Instance());
		if (!m_shellHandlerRegistered) {
			if (sceShellUtilRegisterEventHandler(OnShellUtilEvent, this) != 0)
				ok = false;
			else
				m_shellHandlerRegistered = true;
		}
	}

	if (ok) {
		m_lockMutex = new Mutex("SceSystemUpdateLockBegin", 0);
		m_lockCond = new Cond(*m_lockMutex, "SceSystemUpdateLockBegin", 0);
		if (m_lockMutex == NULL || m_lockCond == NULL) {
			ok = false;
		} else {
			m_lockMutex->Lock();
			m_shellLockMode = 1;
			sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_USB_CONNECTION);
			m_lockCond->Wait(0);
			m_lockMutex->Unlock();
			delete m_lockCond;
			delete m_lockMutex;
			m_lockMutex = NULL;
			m_lockCond = NULL;

			JobQueue::Option localOpt;
			localOpt.priority = 0x10000100;
			m_localQueue = new JobQueue("SceSystemUpdateLocalQueue", &localOpt);
			if (m_localQueue == NULL)
				ok = false;
		}
	}

	if (ok) {
		JobQueue::Option parseOpt;
		parseOpt.priority = 0x100000FB;
		m_parseQueue = new JobQueue("SceSystemUpdateParseQueue", &parseOpt);
		if (m_parseQueue == NULL)
			ok = false;
	}

	if (ok) {
		m_regionCode = 0;
		res = Bgdl_81132B02(1, &m_regionCode, false);
		if (res.error != 0 || m_regionCode <= 0)
			ok = false;
	}

	if (ok) {
		m_ipmiClient = new SystemUpdateIpmiClient();
		m_ipmiClient->Connect("sce_update_svc_plugin");
		Bgdl_811329A2(reinterpret_cast<SystemUpdateClient *>(m_ipmiClient));
		Bgdl_81132986(true);
		Bgdl_81132992();
		m_initialized = true;
		res.error = 0;
		return res;
	}

	if (SystemUpdateModeCtrl::Instance() != NULL)
		SystemUpdateModeCtrl::Instance()->Term();
	if (SystemUpdateViewCtrl::Instance() != NULL)
		SystemUpdateViewCtrl::Instance()->Term();
	if (SystemUpdateCoreCtrl::Instance() != NULL)
		SystemUpdateCoreCtrl::Instance()->Term();
	if (SystemUpdateModeCtrl::Instance() != NULL)
		SystemUpdateModeCtrl::Destroy();
	if (SystemUpdateViewCtrl::Instance() != NULL)
		SystemUpdateViewCtrl::Destroy();
	if (SystemUpdateCoreCtrl::Instance() != NULL)
		SystemUpdateCoreCtrl::Destroy();
	delete m_lockMutex;
	delete m_lockCond;
	res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_CTRL;
	return res;
}

void SystemUpdateController::SetDetectedVersion(const string &ver)
{
	m_detectedVersion = ver.c_str();
}

const char *SystemUpdateController::GetPupPath()
{
	return SystemUpdateCoreCtrl::Instance()->GetPupPath();
}

const char *SystemUpdateController::GetPupInfoPath()
{
	return SystemUpdateCoreCtrl::Instance()->GetPupInfoPath();
}

vector<string> SystemUpdateController::BuildDebugSearchDirs()
{
	vector<string> dirs;
	dirs.push_back(string("sd0:/PSP2/UPDATE/SEARCH"));
	dirs.push_back(string("gro0:/PSP2/UPDATE/SEARCH"));
	dirs.push_back(string("grw0:/PSP2/UPDATE/SEARCH"));
	dirs.push_back(string("ux0:/data/PSP2/UPDATE/SEARCH"));

	bool hostEnabled = false;
	SystemUpdateResult res = systemUpdateGetDebugRegFlag(1, &hostEnabled);
	if (res.error == 0 && hostEnabled)
		dirs.push_back(string("host0:/PSP2/UPDATE/SEARCH"));
	return dirs;
}

bool SystemUpdateController::IsComMode()
{
	return m_scenario->IsComMode();
}

int SystemUpdateController::GetRegionCode()
{
	return m_regionCode;
}

int SystemUpdateController::GetLaunchMode()
{
	return m_scenario->GetLaunchMode();
}

SystemUpdateResult SystemUpdateController::ResolveDebugSelection()
{
	SystemUpdateResult res = { 0, 0 };
	string ver;
	int src = GetUpdateSource();
	if (src == 7) {
		res = static_cast<SystemUpdateSearchUpdateListJob *>(m_checkJob)->ReadPupVersion(
			m_pupUrl.c_str(), &ver);
		if (res.error == 0)
			m_detectedVersion = ver.c_str();
	} else if ((src == 8 || src == 9 || src == 10) && m_hasUpdateList) {
		if ((unsigned int)m_debugSelectedIndex > 20)
			m_debugSelectedIndex = 0;
		res = static_cast<SystemUpdateDebugListDownloadJob *>(m_checkJob)->SelectEntry(
			m_updateList.list[m_debugSelectedIndex].type);
		if (res.error == 0) {
			if ((unsigned int)m_debugSelectedIndex > 20)
				m_debugSelectedIndex = 0;
			m_detectedVersion = m_updateList.list[m_debugSelectedIndex].version.c_str();
		}
	}
	return res;
}

SystemUpdateResult SystemUpdateController::OnDebugItemSelected(Widget *button)
{
	string path("");
	string selPath = SystemUpdateViewCtrl::Instance()->GetDebugSelectedPath(button);
	path.append(selPath.c_str(), selPath.size());
	m_pupUrl = path.c_str();
	return ResolveDebugSelection();
}

void SystemUpdateController::DisableUpdateSettingsButtons()
{
	if (m_scenario->GetCurrentPage() != NULL)
		return;
	Widget *root = m_plugin->PageRoot(IDParam("update_settings"));
	if (root != NULL)
		disableButtonsRecursive(root);
}

SystemUpdateResult SystemUpdateController::CheckBattery(bool checkAdapter, bool *outOk)
{
	return safemode::checkBatteryPower(checkAdapter ? 1 : 0, outOk);
}

SystemUpdateResult SystemUpdateController::CheckBatteryAndConfirmCloseApps()
{
	bool ok = false;
	SystemUpdateResult res = safemode::checkBatteryPower(0, &ok);
	if (res.error != 0)
		return res;

	if (ok) {
		wstring msg(m_plugin->GetString(IDParam(RCO_ID_MSG_CLOSE_APPLICATIONS_CONF)));
		SystemUpdateViewCtrl::Instance()->ShowDialog(msg, 4, true);
	} else {
		wstring msg(m_plugin->GetString(IDParam(RCO_ID_MSG_BATTLEVEL_LOW_AC)));
		bool retryable = true;
		if (GetUpdateSource() == 1 || GetUpdateSource() == 2) {
			msg = m_plugin->GetString(IDParam(RCO_ID_MSG_BATTLEVEL_LOW_PC));
			retryable = false;
		}
		SystemUpdateViewCtrl::Instance()->ShowDialog(msg, 2, retryable);
	}
	return res;
}

SystemUpdateResult SystemUpdateController::StartUpdateReboot()
{
	m_cancelling = true;
	int mode = m_scenario->IsComMode() ? 0x40 : 0x10;
	return systemUpdateRebootWithMode(mode);
}

SystemUpdateResult SystemUpdateController::CheckBatteryAndReboot()
{
	bool ok = false;
	SystemUpdateResult res = safemode::checkBatteryPower(1, &ok);
	if (res.error != 0)
		return res;

	if (ok) {
		return StartUpdateReboot();
	}
	wstring msg(m_plugin->GetString(IDParam(RCO_ID_MSG_BATTLEVEL_LOW_REBOOT)));
	SystemUpdateViewCtrl::Instance()->ShowDialog(msg, 3, true);
	return res;
}

void SystemUpdateController::HandleStorageError(int err, int detail)
{
	(void)detail;
	if (err == SYSTEM_UPDATE_ERROR_WRITE ||
	    err == SYSTEM_UPDATE_ERROR_READ ||
	    err == SYSTEM_UPDATE_ERROR_DEST_OPEN) {
		SystemUpdateModeCtrl::Instance()->FormatUd0();
	}
}

int SystemUpdateController::OnMobileNetworkWarning(int reserved, void *arg)
{
	(void)reserved;
	SystemUpdateViewCtrl *vc = static_cast<SystemUpdateViewCtrl *>(arg);
	wstring msg(vc->m_plugin->GetString(IDParam(RCO_ID_MSG_MOBILE_NETWORK_WARNING)));
	vc->ShowDialog(msg, 7, true);
	return 0;
}

SystemUpdateResult SystemUpdateController::CreateJobs(int modeFlags)
{
	SystemUpdateResult res = { 0, 0 };

	m_extractJob1 = new SystemUpdateExtractJob(
		SystemUpdateCoreCtrl::Instance(),
		SystemUpdateCoreCtrl::Instance()->GetPupPath());
	if (m_extractJob1 == NULL) {
		res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_CTRL;
		return res;
	}
	static_cast<SystemUpdateExtractJob *>(m_extractJob1)->SetSegmentId(1);
	m_dlOption.flags = modeFlags;
	m_dlOption.mode = 3;
	m_dlOption.reserved = (int)(uintptr_t)m_extractJob1;

	m_extractJob2 = new SystemUpdateExtractJob(
		SystemUpdateCoreCtrl::Instance(),
		SystemUpdateCoreCtrl::Instance()->GetPupPath());
	if (m_extractJob2 == NULL) {
		res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_CTRL;
		return res;
	}
	static_cast<SystemUpdateExtractJob *>(m_extractJob2)->SetSegmentId(2);

	int region = 0;
	res = Bgdl_81132B02(1, &region, true);
	if (res.error != 0)
		return res;

	bool comMode = m_scenario->IsComMode();
	int src = GetUpdateSource();

	switch (src) {
	case 0:
		if (comMode) {
			m_checkJob = new SystemUpdateComListDownloadJob(
				NULL, &m_versionStr, &m_urlStr, &m_updateList, 0);
		} else {
			m_checkJob = new SystemUpdateListDownloadJob(
				NULL, &m_versionStr, &m_urlStr, &m_updateList, 0);
		}
		if (m_checkJob != NULL) {
			wstring warn(m_plugin->GetString(IDParam(RCO_ID_MSG_MOBILE_NETWORK_WARNING)));
			systemUpdateDownloadJobSet3gCallback(
				static_cast<SystemUpdateDownloadJob *>(m_checkJob),
				OnMobileNetworkWarning,
				SystemUpdateViewCtrl::Instance());
		}
		m_downloadJob = new SystemUpdateHttpPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption);
		if (comMode)
			systemUpdateHttpJobSetCtrlType(
				static_cast<SystemUpdateHttpPupDownloadJob *>(m_downloadJob), 1);
		break;
	case 1:
	case 2:
		if (comMode) {
			m_checkJob = new SystemUpdateComListDownloadJob(
				NULL, &m_versionStr, &m_urlStr, &m_updateList, src);
		} else {
			m_checkJob = new SystemUpdateMtpListDownloadJob(
				NULL, &m_versionStr, &m_urlStr, &m_updateList, src);
		}
		m_downloadJob = new SystemUpdateMtpPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption, src);
		if (comMode)
			systemUpdateHttpJobSetCtrlType(
				static_cast<SystemUpdateHttpPupDownloadJob *>(m_downloadJob), 1);
		break;
	case 3:
		m_localPupPath = "sd0:/PSP2/UPDATE/PSP2UPDAT.PUP";
		m_checkJob = new SystemUpdateLocalCheckJob(
			reinterpret_cast<SystemUpdateListener *>(this),
			m_localPupPath.c_str(), &m_versionStr, &m_urlStr);
		m_downloadJob = new SystemUpdateLocalPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption);
		break;
	case 4:
		m_localPupPath = "file:///package/UPDATE/PSP2UPDAT.PUP";
		m_checkJob = new SystemUpdateMtpLocalCheckJob(
			reinterpret_cast<SystemUpdateListener *>(this),
			m_localPupPath.c_str(), &m_versionStr, &m_urlStr);
		m_downloadJob = new SystemUpdateMtpPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption, 1);
		if (comMode)
			systemUpdateHttpJobSetCtrlType(
				static_cast<SystemUpdateHttpPupDownloadJob *>(m_downloadJob), 1);
		break;
	case 5:
		m_localPupPath = "sd0:/PSP2/UPDATE/PSP2UPDAT.PUP";
		m_checkJob = new SystemUpdateLocalCheckJob(
			reinterpret_cast<SystemUpdateListener *>(this),
			m_localPupPath.c_str(), &m_versionStr, &m_urlStr);
		m_downloadJob = new SystemUpdateNoCopyPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption);
		break;
	case 6:
		m_localPupPath = "gro0:/PSP2/UPDATE/PSP2UPDAT.PUP";
		m_checkJob = new SystemUpdateGameCardCheckJob(
			reinterpret_cast<SystemUpdateListener *>(this),
			m_localPupPath.c_str(), &m_versionStr, &m_urlStr);
		break;
	case 7:
		m_checkJob = new SystemUpdateSearchUpdateListJob(
			reinterpret_cast<SystemUpdateListener *>(this),
			BuildDebugSearchDirs(), &m_debugPaths);
		m_downloadJob = new SystemUpdateLocalPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption);
		break;
	case 8:
		m_checkJob = new SystemUpdateDebugListDownloadJob(
			reinterpret_cast<SystemUpdateListener *>(this),
			&m_updateList, &m_debugPaths, 0);
		m_downloadJob = new SystemUpdateHttpPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption);
		if (comMode)
			systemUpdateHttpJobSetCtrlType(
				static_cast<SystemUpdateHttpPupDownloadJob *>(m_downloadJob), 1);
		break;
	case 9:
	case 10:
		m_checkJob = new SystemUpdateDebugListDownloadJob(
			reinterpret_cast<SystemUpdateListener *>(this),
			&m_updateList, &m_debugPaths, src - 8);
		m_downloadJob = new SystemUpdateMtpPupDownloadJob(
			this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption, src - 8);
		if (comMode)
			systemUpdateHttpJobSetCtrlType(
				static_cast<SystemUpdateHttpPupDownloadJob *>(m_downloadJob), 1);
		break;
	default:
		break;
	}

	if (src == 6) {
		if (m_checkJob == NULL)
			res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_CTRL;
	} else if (m_checkJob == NULL || m_downloadJob == NULL) {
		res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_CTRL;
	}
	return res;
}

void SystemUpdateController::ClearJobPtr(int jobKind)
{
	switch (jobKind) {
	case 1:
	case 5:
		m_checkJob = NULL;
		break;
	case 2:
		m_downloadJob = NULL;
		break;
	case 3:
		m_extractJob1 = NULL;
		break;
	case 4:
		m_extractJob2 = NULL;
		break;
	default:
		break;
	}
}

SystemUpdateResult SystemUpdateController::OpenLocalPupFile(const char *path)
{
	SystemUpdateResult res = { 0, 0 };
	int err = 0;
	m_localFile = LocalFile::Open(path, 1, 0, &err);
	if (err != 0) {
		int mapped = SYSTEM_UPDATE_ERROR_SRC_OPEN;
		if (err == PAF_ERROR_MEDIA_REMOVED && GetUpdateSource() == 6)
			mapped = SYSTEM_UPDATE_ERROR_MEDIA_REMOVED;
		if (err == PAF_ERROR_MEDIA_REMOVED && GetUpdateSource() == 3)
			mapped = SYSTEM_UPDATE_ERROR_SD_REMOVED;
		if (err == PAF_ERROR_FILE_NOT_FOUND)
			mapped = SYSTEM_UPDATE_ERROR_NOT_FOUND;
		res.error = mapped;
		res.detail = err;
	} else if (m_localFile.get() == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
	}
	return res;
}

SystemUpdateResult SystemUpdateController::PreparePage(const IDParam &pageId)
{
	SystemUpdateResult res = { 0, 0 };
	SceUInt32 h = pageId.GetIDHash();

	if (h == RCO_ID_PAGE_CHECKING_SEGMENT) {
		m_textBufs.eula.assign((const wchar_t *)NULL, 0);
		m_textBufs.newFeature.assign((const wchar_t *)NULL, 0);
		m_transferSpeed = 0.0f;
		m_writtenBytes = 0;
		m_totalSize = 0;
		m_downloadPercent = 0;
		static_cast<SystemUpdatePupDownloadJob *>(m_downloadJob)->SetSource(
			m_detectedVersion.c_str(), m_pupUrl.c_str());
		if (GetUpdateSource() == 6) {
			if (m_localFile.get() == NULL || !m_localFile->IsOpened()) {
				res.error = (int)SYSTEM_UPDATE_ERROR;
			} else {
				unsigned char probeByte = 0;
				int rd = m_localFile->Read(&probeByte, 1);
				if (rd < 0) {
					res.detail = rd;
					res.error = SYSTEM_UPDATE_ERROR_SRC_OPEN;
					if (rd == PAF_ERROR_MEDIA_REMOVED)
						res.error = SYSTEM_UPDATE_ERROR_MEDIA_REMOVED;
					if (rd == PAF_ERROR_FILE_NOT_FOUND)
						res.error = SYSTEM_UPDATE_ERROR_NOT_FOUND;
				}
			}
			if (m_localFile.get() != NULL && m_localFile->IsOpened())
				m_localFile->Close();
		}
	} else if (h == RCO_ID_PAGE_CHECKING_PUP) {
		m_hasUpdateList = false;
		if (GetUpdateSource() == 6) {
			if (m_isMcMode != 0) {
				static_cast<SystemUpdateLocalCheckJob *>(m_checkJob)->m_pupPath =
					"ux0:/data/PSP2/UPDATE/PSP2UPDAT.PUP";
				res = OpenLocalPupFile("ux0:/data/PSP2/UPDATE/PSP2UPDAT.PUP");
			} else {
				m_localPupPath = "gro0:/PSP2/UPDATE/PSP2UPDAT.PUP";
				res = OpenLocalPupFile(m_localPupPath.c_str());
			}
		}
	} else if (h == RCO_ID_PAGE_START_UPDATE && m_scenario->IsComMode()) {
		m_textBufs.eula.assign((const wchar_t *)NULL, 0);
		m_textBufs.newFeature.assign((const wchar_t *)NULL, 0);
		m_transferSpeed = 0.0f;
		m_writtenBytes = 0;
		m_totalSize = 0;
		m_downloadPercent = 0;
		static_cast<SystemUpdatePupDownloadJob *>(m_downloadJob)->SetSource(
			m_detectedVersion.c_str(), m_pupUrl.c_str());
		SharedPtr<JobItem> checkJob(new CheckPupSizeJob());
		JobQueue::default_queue->Enqueue(checkJob);
	}
	return res;
}

SystemUpdateResult SystemUpdateController::SetJobState(int jobKind, int state)
{
	switch (jobKind) {
	case 1: m_checkJobState = state; break;
	case 2: m_downloadJobState = state; break;
	case 3: m_extractJob1State = state; break;
	case 4: m_extractJob2State = state; break;
	case 5: m_debugJobState = state; break;
	default: break;
	}
	SystemUpdateResult res = { 0, 0 };
	return res;
}

SystemUpdateResult SystemUpdateController::OnSegmentReady(SceUInt64 segmentId)
{
	(void)segmentId;
	SystemUpdateResult res = { 0, 0 };
	if (m_cancelling)
		return res;

	if (m_parseQueue == NULL)
		res.error = (int)SYSTEM_UPDATE_ERROR;
	m_extractJob1State = 1;
	int ret = SystemUpdateCoreCtrl::Instance()->StartExtractJob(
		0, 0, 0, SystemUpdateCoreCtrl::Instance()->GetPupPath(),
		m_parseQueue, &m_textBufs, NULL, 0, m_extractJob1);
	if (ret == 1)
		res.error = (int)SYSTEM_UPDATE_ERROR;
	return res;
}

bool SystemUpdateController::ShouldRemoveOnCancel(void)
{
	return m_updateSource != 0;
}

SystemUpdateResult SystemUpdateController::OnJobCompleted(int jobKind, int err, int detail)
{
	SystemUpdateResult res = { err, detail };
	if (m_cancelling) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}

	if (err != 0) {
		if (jobKind == 1 && GetUpdateSource() == 3) {
			/* Fallback chain for storage media: gro0 -> grw0 -> ux0 -> host0 */
			m_localPupPath = "gro0:/PSP2/UPDATE/PSP2UPDAT.PUP";
			SystemUpdateLocalCheckJob jobGro(
				reinterpret_cast<SystemUpdateListener *>(this),
				m_localPupPath.c_str(), &m_versionStr, &m_urlStr);
			jobGro.Run();
			res = jobGro.GetResult();
			if (res.error != 0) {
				if (res.error != SYSTEM_UPDATE_ERROR_NOT_FOUND &&
				    res.error != SYSTEM_UPDATE_ERROR_MEDIA_REMOVED)
					return res;
				SystemUpdateLocalCheckJob jobGrw(
					reinterpret_cast<SystemUpdateListener *>(this),
					"grw0:/PSP2/UPDATE/PSP2UPDAT.PUP", &m_versionStr, &m_urlStr);
				jobGrw.Run();
				res = jobGrw.GetResult();
				if (res.error != 0) {
					if (res.error != SYSTEM_UPDATE_ERROR_NOT_FOUND &&
					    res.error != SYSTEM_UPDATE_ERROR_MEDIA_REMOVED)
						return res;
					SystemUpdateLocalCheckJob jobUx(
						reinterpret_cast<SystemUpdateListener *>(this),
						"ux0:/data/PSP2/UPDATE/PSP2UPDAT.PUP", &m_versionStr, &m_urlStr);
					jobUx.Run();
					res = jobUx.GetResult();
					if (res.error != 0) {
						if (res.error != SYSTEM_UPDATE_ERROR_NOT_FOUND &&
						    res.error != SYSTEM_UPDATE_ERROR_MC_REMOVED)
							return res;
						bool hostEnabled = false;
						SystemUpdateResult regRes = systemUpdateGetDebugRegFlag(1, &hostEnabled);
						if (regRes.error != 0)
							return res;
						if (!hostEnabled) {
							res.error = SYSTEM_UPDATE_ERROR_NOT_FOUND;
							return res;
						}
						int isTool = vshSblAimgrIsTool();
						if (isTool < 0) {
							res.error = SYSTEM_UPDATE_ERROR_REGMGR_FATAL;
							res.detail = isTool;
							return res;
						}
						if (isTool != 1)
							return res;
						SystemUpdateLocalCheckJob jobHost(
							reinterpret_cast<SystemUpdateListener *>(this),
							"host0:/PSP2/UPDATE/PSP2UPDAT.PUP", &m_versionStr, &m_urlStr);
						jobHost.Run();
						res = jobHost.GetResult();
						if (res.error != 0)
							return res;
					}
				}
			}
		} else {
			if (m_scenario->IsComMode() && jobKind == 3) {
				if (m_extractJob1State == 1)
					m_extractJob1State = 0;
			}
			return res;
		}
	}

	switch (jobKind) {
	case 1:
		if (m_checkJobState == 1) {
			if (GetUpdateSource() != 4 &&
			    (m_urlStr.size() == 0 || m_versionStr.size() == 0)) {
				res.error = m_scenario->IsComMode()
					? SYSTEM_UPDATE_ERROR_COM_NO_UPDATE
					: (int)SYSTEM_UPDATE_ERROR;
				return res;
			}
			m_pupUrl = m_urlStr.c_str();
			m_detectedVersion = m_versionStr.c_str();
			if (m_updateList.list.size() != 0)
				m_hasUpdateList = true;

			if (GetUpdateSource() == 6 && m_downloadJob == NULL) {
				m_localPupPath = "gro0:/PSP2/UPDATE/PSP2UPDAT.PUP";
				bool needCopy = (m_urlStr == m_localPupPath ||
						 m_urlStr == "ux0:/data/PSP2/UPDATE/PSP2UPDAT.PUP");
				if (needCopy) {
					m_downloadJob = new SystemUpdateLocalPupDownloadJob(
						this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption);
				} else {
					m_downloadJob = new SystemUpdateNoCopyPupDownloadJob(
						this, SystemUpdateCoreCtrl::Instance()->GetPupPath(), m_dlOption);
				}
				if (m_downloadJob == NULL)
					res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY_CTRL;
			}
			m_checkJobState = 0;
		}
		break;
	case 2:
		m_downloadRunning = false;
		if (m_downloadJobState == 1)
			m_downloadJobState = 0;
		break;
	case 3:
		if (m_extractJob1State == 1)
			m_extractJob1State = 0;
		break;
	case 4:
		if (m_extractJob2State == 1) {
			WizardPage *cur = m_scenario->GetCurrentPage();
			if (cur != NULL && cur->GetID().GetIDHash() == RCO_ID_PAGE_UPDATING) {
				res = CheckBatteryAndReboot();
			} else {
				m_extractDoneBeforeUpdatingPage = true;
			}
			m_extractJob2State = 0;
		}
		break;
	case 5:
		if (m_debugJobState == 1) {
			if (m_updateList.list.size() != 0)
				m_hasUpdateList = true;
			m_debugJobState = 0;
		}
		break;
	default:
		break;
	}
	return res;
}

void SystemUpdateController::SignalDownloadFinished()
{
	if (m_dlMutex != NULL && m_dlCond != NULL) {
		m_dlMutex->Lock();
		m_downloadRunning = false;
		m_downloadJob = NULL;
		m_dlCond->Notify();
		m_dlMutex->Unlock();
	}
}

void SystemUpdateController::OnDownloadStarted(SceInt64 totalSize)
{
	m_totalSize = totalSize;
}

SceInt64 SystemUpdateController::GetSavedOffset(void)
{
	return m_writtenBytes;
}

void SystemUpdateController::OnChunkWritten(SceInt64 writtenBytes)
{
	m_writtenBytes = writtenBytes;
}

void SystemUpdateController::OnTransferSpeed(float bytesPerSec)
{
	m_transferSpeed = bytesPerSec;
	m_hasSpeed = true;
}

void SystemUpdateController::OnProgress(int percent, SceInt64 remainingSec)
{
	m_downloadPercent = percent;
	m_downloadPercentUnset = false;
	m_downloadRemainSec = (int)remainingSec;
}

int SystemUpdateController::OnDownloadPhaseCheck()
{
	if (m_hasSpeed && m_totalSize > 0)
		m_speedRecorded = true;
	return 100;
}

int SystemUpdateController::GetDownloadProgress(int *outPercent, int *outRemainingSec)
{
	*outPercent = m_downloadPercent;
	*outRemainingSec = m_downloadRemainSec;
	return 0;
}

int SystemUpdateController::HandleShellUtilEvent(void *arg)
{
	SystemUpdateController *self = static_cast<SystemUpdateController *>(arg);
	if (self->m_shellEventId != 1) {
		if ((self->m_shellEventId == 2 || self->m_shellEventId == 3) &&
		    self->m_lockMutex != NULL && self->m_lockCond != NULL) {
			self->m_lockMutex->Lock();
			self->m_lockCond->Notify();
			self->m_lockMutex->Unlock();
		}
		return 0;
	}

	int err = (self->m_shellEventResult != 0) ? (int)SYSTEM_UPDATE_ERROR : 0;
	if (self->m_shellLockMode == 1) {
		self->m_shellLockUsb = true;
		if (self->m_lockMutex != NULL && self->m_lockCond != NULL) {
			self->m_lockMutex->Lock();
			self->m_lockCond->Notify();
			self->m_lockMutex->Unlock();
		}
		return 0;
	}

	if (self->m_shellLockMode != 0)
		return 0;

	self->m_shellLockAll = true;
	SharedPtr<JobItem> job(new SuspendBgdlJob(err));
	if (job.get() == NULL || s_instance->m_localQueue->Enqueue(job) != 0) {
		if (err == 0)
			err = (int)SYSTEM_UPDATE_ERROR;
		Bgdl_81132992();
		s_bgdlSuspended = true;
		self->m_scenario->OnShellLocked(err, 0);
	}
	return 0;
}

int SystemUpdateController::OnShellUtilEvent(int result, int eventId, int eventArg, void *userData)
{
	(void)eventArg;
	SystemUpdateController *self = static_cast<SystemUpdateController *>(userData);
	if (self == NULL)
		return 0;
	self->m_shellEventResult = result;
	self->m_shellEventId = eventId;
	if (self->m_shellLockMode == 0 && eventId == 1)
		return SyncCall::main_thread_synccall.Call(HandleShellUtilEvent, self);
	return HandleShellUtilEvent(self);
}

void SystemUpdateController::FocusToolbarButton(SceUInt32 idHash)
{
	if (m_scenario != NULL)
		m_scenario->FocusToolbarButton(idHash);
}

paf::job::JobQueue *SystemUpdateController::GetLocalQueue() { return m_localQueue; }
const char *SystemUpdateController::GetDetectedVersion() { return m_detectedVersion.c_str(); }
void SystemUpdateController::SetUpdateSource(int source) { m_updateSource = source; }
void SystemUpdateController::SetIsMcMode(int isMc) { m_isMcMode = isMc; }
paf::job::JobItem *SystemUpdateController::GetCheckJob() { return m_checkJob; }
paf::job::JobItem *SystemUpdateController::GetDownloadJob() { return m_downloadJob; }
paf::job::JobItem *SystemUpdateController::GetExtractJob() { return m_extractJob2; }
void SystemUpdateController::SetDownloadRunning(bool running) { m_downloadRunning = running; }
