/*
 * SceIduUpdate (vs0:vsh/shell/idu_update_plugin.suprx):
 * Module entry points, IduUpdate controller, progress dialog handlers,
 * and shutdown job.
 */
#include "idu_update_jobs.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/stdio.h>
#include <std/string>
#include <std/string.h>
#include <common/encoded_string.h>
#include <common/job_slots.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <module/module.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/w_progress_bar.h>
#include <kernel/processmgr.h>
#include <kernel/regmgr.h>
#include <vshbridge.h>
#include <updater_core/updater_core.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <system_update/system_update_download_updatelist.h>
#include <system_update_wordprocessor.h>

extern "C" {
#include <src/std/stdc++/atexit.h>
int SceShellUtil_636544FB(int mode);
int vshSblQafMgrIsAllowControlIduAutoUpdate(void);
}

extern paf::wstring shellFormatText(const wchar_t *fmt, const wchar_t *,
				    const wchar_t *, const wchar_t *,
				    const wchar_t *, const wchar_t *,
				    const wchar_t *, const wchar_t *,
				    const wchar_t *, const wchar_t *,
				    const wchar_t *, const wchar_t *);

using namespace paf;

#define IDU_STR_SYSTEM_UPDATE		0x7F8F9DBCu
#define IDU_STR_COPYING_UPDATEFILE	0x837105F3u
#define IDU_STR_DOWNLOADING_UPDATEFILE	0xBDB92A3Bu
#define IDU_STR_MINUTES_LEFT		0x1F2827C8u
#define IDU_STR_SECONDS_LEFT		0x95954687u

#define IDU_UPDATE_TIMEOUT_USEC		30000000ULL

struct IduUpdateModuleCallbacks {
	void (*setParam)(Plugin::InitParam2 *param);
	void (*init)(Plugin *plugin);
	void (*start)(Plugin *plugin);
	void (*stop)(Plugin *plugin);
	void (*exit)(Plugin *plugin);
};

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

const char paf::s_empty_name[] = "";

class IduUpdate;

static IduUpdate *s_iduUpdateInstance = NULL;
static bool s_shuttingDown = false;

bool iduUpdateIsShuttingDown(void)
{
	return s_shuttingDown;
}

static void *iduUpdaterAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void iduUpdaterFree(void *ptr)
{
	sce_paf_free(ptr);
}

static void *iduUpdaterMemalign(SceSize align, SceSize size)
{
	return sce_paf_memalign(align, size);
}

static __attribute__((noinline)) SystemUpdateResult iduUpdateSetModeAndReboot(SceUInt8 mode)
{
	SystemUpdateResult res = { 0, 0 };

	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	int ret = sceUpdaterSetUpdateMode(mode);
	if (ret != 0) {
		res.error = SYSTEM_UPDATE_ERROR_SET_MODE;
		res.detail = ret;
	}
	if (res.error == 0) {
		res = SystemUpdatePupDownloadJob::RemovePupInfoFile();
		if (res.error == 0)
			SceShellUtil_636544FB(0);
	}
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	return res;
}

static void iduUpdateShutdownJob(void *arg)
{
	(void)arg;
	iduUpdateSetModeAndReboot(0x10);
}

class IduUpdate : public SystemUpdateDownloadObserver,
		  public SystemUpdateExtractObserver {
public:
	IduUpdate();
	virtual ~IduUpdate();

	/* SystemUpdateDownloadObserver */
	virtual void OnDownloadStarted(SceInt64 totalSize) { (void)totalSize; }
	virtual void OnChunkWritten(SceInt64 writtenBytes) { (void)writtenBytes; }
	virtual void OnTransferSpeed(float bytesPerSec) { (void)bytesPerSec; }
	virtual void OnProgress(int percent, SceInt64 remainingSec);
	virtual SceInt64 GetSavedOffset(void) { return 0; }
	virtual SystemUpdateResult OnSegmentReady(SceUInt64 segmentId)
	{
		(void)segmentId;
		SystemUpdateResult res = { 0, 0 };
		return res;
	}
	virtual bool ShouldRemoveOnCancel(void) { return false; }

	/* SystemUpdateExtractObserver / WordProcessorListener */
	virtual void onWordParsed(int kind, wstring text) { (void)kind; (void)text; }
	virtual SystemUpdateResult OnExtractStart(void)
	{
		SystemUpdateResult res = { 0, 0 };
		return res;
	}
	virtual SystemUpdateResult OnExtractComplete(void)
	{
		SystemUpdateResult res = { 0, 0 };
		return res;
	}
	virtual SystemUpdateResult OnExtractError(void)
	{
		SystemUpdateResult res = { 0, 0 };
		return res;
	}
	virtual void OnExtractProgress(int percent, int remainingSec)
	{
		(void)percent;
		(void)remainingSec;
	}

	__attribute__((noinline)) int Init(Plugin *plugin);
	int Exit(void);
	void CancelAll(void);
	int EnqueueJob(common::JobSlots *slots, unsigned int slot, job::JobItem *item);
	int StartCheckJob(int sourceType);
	int Start(void);
	__attribute__((noinline)) int Stop(void);
	int StartDownloadJob(int sourceType);
	void OpenProgressDialog(void);

	static void OnJobRemoved(unsigned int slot, common::SharedPtr<job::JobItem> item, void *arg);
	static void OnMainThreadTick(void *arg);

	common::JobSlots m_jobSlots;
	string m_version;
	string m_url;
	SystemUpdateList m_updateList;
	int m_sourceType;
	int m_dialogId;
	int m_progressDialogId;
	Plugin *m_plugin;
	int m_progress;
	int m_remainingSec;
	int m_tickCount;
	bool m_stopping;
	bool m_cancelled;
	int m_downloadStarted;
	SystemUpdateJob *m_checkJob;
	SystemUpdatePupDownloadJob *m_downloadJob;
	SystemUpdateExtractJob *m_extractJob;
	SceUInt64 m_netCheckStartTick;
	bool m_waitingNetCheck;
};

static IduUpdate s_iduUpdate;

class IduUpdateDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~IduUpdateDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button);
};

class IduUpdateProgressHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	explicit IduUpdateProgressHandler(IduUpdate *owner) : m_owner(owner) {}
	virtual ~IduUpdateProgressHandler() {}
	virtual void operator()(SceInt32 dialogId);

	IduUpdate *m_owner;
};

/* 0x81000AB0 */
void IduUpdate::OnProgress(int percent, SceInt64 remainingSec)
{
	m_progress = percent;
	m_remainingSec = (int)remainingSec;
}

/* 0x81000AB6 */
void IduUpdateDialogHandler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (button == 3 && s_iduUpdateInstance != NULL) {
		if (!s_iduUpdateInstance->m_stopping) {
			s_iduUpdateInstance->m_stopping = true;
			s_iduUpdateInstance->CancelAll();
			Plugin::UnloadAsync(s_iduUpdateInstance->m_plugin, NULL, 0);
		}
	}
}

/* 0x81020660 */
void IduUpdateProgressHandler::operator()(SceInt32 dialogId)
{
	ui::Widget *bar = SceCommonGuiDialog_8947FC23(dialogId, 18);
	if (bar == NULL || m_owner == NULL)
		return;

	static_cast<ui::ProgressBar *>(bar)->SetValue((int32_t)m_owner->m_progress, true,
						      ui::ProgressBar::BAR_FORE);
	m_owner->m_tickCount++;
	if (m_owner->m_tickCount < 5)
		return;

	m_owner->m_tickCount = 0;
	wstring labelText;
	int rem = m_owner->m_remainingSec;
	if (rem >= 120) {
		char numBuf[64];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)(rem / 60));
		common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, string(numBuf).c_str(),
				    common::EncodedString::Encoding_Utf8);
		const wchar_t *fmt = m_owner->m_plugin->GetString(IDParam(IDU_STR_MINUTES_LEFT));
		labelText = shellFormatText(fmt, ScePafMisc_53948F03(&enc),
					    L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
		ScePafMisc_B45A7521(&enc);
	} else {
		char numBuf[64];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)rem);
		common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, string(numBuf).c_str(),
				    common::EncodedString::Encoding_Utf8);
		const wchar_t *fmt = m_owner->m_plugin->GetString(IDParam(IDU_STR_SECONDS_LEFT));
		labelText = shellFormatText(fmt, ScePafMisc_53948F03(&enc),
					    L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
		ScePafMisc_B45A7521(&enc);
	}

	ui::Widget *label = SceCommonGuiDialog_8947FC23(m_owner->m_progressDialogId, 19);
	label->SetString(labelText);
}

/* 0x8100009C */
IduUpdate::IduUpdate()
	: m_jobSlots(),
	  m_version(),
	  m_url(),
	  m_updateList()
{
	m_analyzer = NULL;
}

/* 0x810000DE / 0x81000172 */
IduUpdate::~IduUpdate()
{
}

/* 0x81000182 */
int IduUpdate::Init(Plugin *plugin)
{
	m_waitingNetCheck = false;
	m_cancelled = false;
	m_stopping = false;
	m_sourceType = 0;
	m_progress = 0;
	m_remainingSec = 0;
	m_tickCount = 0;
	m_dialogId = -1;
	m_progressDialogId = -1;
	m_plugin = plugin;
	m_downloadStarted = 0;
	m_checkJob = NULL;
	m_downloadJob = NULL;
	m_extractJob = NULL;
	m_netCheckStartTick = 0;

	sceUpdaterCleanUp();
	s_iduUpdateInstance = this;
	Bgdl_81132986(false);
	Bgdl_81132992();
	Bgdl_811329A2(NULL);
	return 0;
}

/* 0x810001DC */
int IduUpdate::Exit(void)
{
	m_stopping = true;
	if (m_checkJob != NULL) {
		delete m_checkJob;
		m_checkJob = NULL;
	}
	if (m_downloadJob != NULL) {
		delete m_downloadJob;
		m_downloadJob = NULL;
	}
	if (m_extractJob != NULL) {
		delete m_extractJob;
		m_extractJob = NULL;
	}
	if (m_downloadStarted != 0)
		SystemUpdatePupDownloadJob::RemoveAllPupFiles();
	Bgdl_81130ECC(systemUpdateGetSwuPath());
	sceUpdaterFinalize(2);
	return 0;
}

/* 0x81000260 */
void IduUpdate::CancelAll(void)
{
	if (m_cancelled)
		return;
	m_cancelled = true;
	if (m_checkJob != NULL)
		m_checkJob->Cancel();
	if (m_downloadJob != NULL)
		m_downloadJob->Cancel();
	if (m_extractJob != NULL)
		m_extractJob->Cancel();
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	if (m_progressDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_progressDialogId);
		m_progressDialogId = -1;
	}
	common::MainThreadCallList::Unregister(OnMainThreadTick, this);
}

/* 0x810002C4 */
int IduUpdate::EnqueueJob(common::JobSlots *slots, unsigned int slot, job::JobItem *item)
{
	if (item == NULL)
		return SYSTEM_UPDATE_ERROR;
	if (slots == NULL)
		return 0;

	common::SharedPtr<job::JobItem> jobPtr(item);
	return slots->Enqueue(slot, job::JobQueue::default_queue, jobPtr);
}

/* 0x810003F2 */
int IduUpdate::StartCheckJob(int sourceType)
{
	m_sourceType = sourceType;
	if (sourceType == 0) {
		m_checkJob = new SystemUpdateLocalCheckJob(
			NULL, "ux0:/data/PSP2/UPDATE/PSP2UPDAT.PUP", &m_version, &m_url);
	} else if (sourceType == 1) {
		m_checkJob = new SystemUpdateListDownloadJob(
			NULL, &m_version, &m_url, &m_updateList, 0);
	}

	if (m_checkJob == NULL)
		return SYSTEM_UPDATE_ERROR_NO_MEMORY;
	return EnqueueJob(&m_jobSlots, 1, m_checkJob);
}

/* 0x81000474 */
int IduUpdate::Start(void)
{
	SceUpdaterMemoryInfo memInfo;
	memInfo.updaterCoreAlloc = iduUpdaterAlloc;
	memInfo.updaterCoreFree = iduUpdaterFree;
	memInfo.updaterCoreMemalign = iduUpdaterMemalign;

	bool allowAutoStart = false;
	int ret = 0;
	if (vshSblQafMgrIsAllowControlIduAutoUpdate() != 0) {
		int autoStart = 0;
		ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM/UPDATE", "idu_auto_start", &autoStart);
		if (ret == 0)
			allowAutoStart = (autoStart == 1);
	} else {
		allowAutoStart = true;
	}

	if (ret >= 0 && allowAutoStart) {
		m_jobSlots.Grow(4);
		m_jobSlots.SetRemovedFunction(OnJobRemoved, this);
		if (m_jobSlots.Size() == 4) {
			ret = sceUpdaterInitialize(&memInfo);
			if (ret >= 0) {
				ret = StartCheckJob(0);
				if (ret >= 0) {
					common::MainThreadCallList::Register(OnMainThreadTick, this);
					return ret;
				}
			}
		} else {
			ret = SYSTEM_UPDATE_ERROR;
		}
	}

	if (!m_stopping) {
		m_stopping = true;
		CancelAll();
		Plugin::UnloadAsync(m_plugin, NULL, 0);
	}
	return ret;
}

/* 0x8100056E */
int IduUpdate::Stop(void)
{
	if (!m_stopping) {
		m_stopping = true;
		CancelAll();
	}
	return 0;
}

/* 0x81000586 */
int IduUpdate::StartDownloadJob(int sourceType)
{
	SystemUpdateDownloadOption option = { 0, 0, 0 };
	m_sourceType = sourceType;
	if (sourceType == 0) {
		m_downloadJob = new SystemUpdateLocalPupDownloadJob(
			this, systemUpdateGetPupPath(), option);
	} else if (sourceType == 1) {
		m_downloadJob = new SystemUpdateHttpPupDownloadJob(
			this, systemUpdateGetPupPath(), option);
	}

	if (m_downloadJob == NULL)
		return SYSTEM_UPDATE_ERROR_NO_MEMORY;

	m_downloadJob->SetSource(m_version.c_str(), m_url.c_str());
	return EnqueueJob(&m_jobSlots, 2, m_downloadJob);
}

/* 0x81000610 */
void IduUpdate::OpenProgressDialog(void)
{
	CommonGuiLayoutDialogParam param;

	const wchar_t *title = m_plugin->GetString(IDParam(IDU_STR_SYSTEM_UPDATE));
	param.heading.assign(title, (title != NULL) ? sce_paf_wcslen(title) : 0);

	const wchar_t *body = m_plugin->GetString(IDParam(IDU_STR_COPYING_UPDATEFILE));
	param.text.assign(body, (body != NULL) ? sce_paf_wcslen(body) : 0);

	if (m_sourceType == 1) {
		const wchar_t *dlBody = m_plugin->GetString(IDParam(IDU_STR_DOWNLOADING_UPDATEFILE));
		param.text.assign(dlBody, (dlBody != NULL) ? sce_paf_wcslen(dlBody) : 0);
	}

	param.layout = SceCommonGuiDialog_446F8B49;
	param.handler = new IduUpdateDialogHandler();
	param.priority = 24;

	m_progressDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	SceCommonGuiDialog_17091699(m_progressDialogId, new IduUpdateProgressHandler(this), 200.0f);
}

/* 0x810008AC */
void IduUpdate::OnJobRemoved(unsigned int slot, common::SharedPtr<job::JobItem> item, void *arg)
{
	IduUpdate *self = static_cast<IduUpdate *>(arg);
	if (self == NULL)
		return;

	bool pluginUnloading = false;
	if (self->m_plugin != NULL)
		pluginUnloading = self->m_plugin->m_unloading;

	switch (slot) {
	case 1: {
		self->m_checkJob = NULL;
		if (self->m_stopping || pluginUnloading)
			return;

		if (self->m_sourceType == 0) {
			SystemUpdateResult res =
				static_cast<SystemUpdateJob *>(item.get())->GetResult();
			if (res.error != 0) {
				SceUInt64 tick = 0;
				if (rtc::GetCurrentTick(&tick) == 0) {
					self->m_netCheckStartTick = tick;
					self->m_waitingNetCheck = true;
					if (self->StartCheckJob(1) >= 0)
						return;
				}
				break;
			}
		} else if (self->m_sourceType == 1) {
			self->m_waitingNetCheck = false;
			SystemUpdateResult res =
				static_cast<SystemUpdateJob *>(item.get())->GetResult();
			if (res.error != 0)
				break;
		}

		bool batteryOk = false;
		SystemUpdateResult batRes = safemode::checkBatteryPower(0, &batteryOk);
		if (batRes.error == 0 && batteryOk) {
			self->m_downloadStarted = 1;
			SystemUpdateResult rmRes = SystemUpdatePupDownloadJob::RemoveAllPupFiles();
			if (rmRes.error == 0) {
				if (self->m_dialogId >= 0) {
					SceCommonGuiDialog_BC311DC0(self->m_dialogId);
					self->m_dialogId = -1;
				}
				if (self->m_progressDialogId >= 0) {
					SceCommonGuiDialog_BC311DC0(self->m_progressDialogId);
					self->m_progressDialogId = -1;
				}
				self->OpenProgressDialog();
				if (self->StartDownloadJob(self->m_sourceType) >= 0)
					return;
			}
		}
		break;
	}
	case 2: {
		self->m_downloadJob = NULL;
		if (self->m_stopping || pluginUnloading)
			return;

		if (self->m_sourceType == 0) {
			SystemUpdateResult res =
				static_cast<SystemUpdateJob *>(item.get())->GetResult();
			if (res.error != 0)
				break;
		} else if (self->m_sourceType == 1) {
			SystemUpdateResult res =
				static_cast<SystemUpdateJob *>(item.get())->GetResult();
			if (res.error != 0)
				break;
		}

		self->m_extractJob = new SystemUpdateExtractJob(self, systemUpdateGetPupPath());
		if (self->m_extractJob == NULL)
			break;
		self->m_extractJob->SetSegmentId(SCE_UPDATER_SEGMENT_ID_UPDATER);
		if (self->EnqueueJob(&self->m_jobSlots, 3, self->m_extractJob) >= 0)
			return;
		break;
	}
	case 3: {
		self->m_extractJob = NULL;
		if (self->m_stopping || pluginUnloading)
			return;

		bool batteryOk = false;
		SystemUpdateResult batRes = safemode::checkBatteryPower(1, &batteryOk);
		if (batRes.error == 0 && batteryOk) {
			thread::CallQueue::main_thread_callqueue.Enqueue("SceIduUpdateShutdownJob",
									 iduUpdateShutdownJob, NULL);
			return;
		}
		break;
	}
	default:
		return;
	}

	if (!self->m_stopping) {
		self->m_stopping = true;
		self->CancelAll();
		Plugin::UnloadAsync(self->m_plugin, NULL, 0);
	}
}

/* 0x81000AE8 */
void IduUpdate::OnMainThreadTick(void *arg)
{
	IduUpdate *self = static_cast<IduUpdate *>(arg);

	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (self == NULL || !self->m_waitingNetCheck)
		return;

	SceUInt64 nowTick = 0;
	if (rtc::GetCurrentTick(&nowTick) == 0 &&
	    nowTick - self->m_netCheckStartTick > IDU_UPDATE_TIMEOUT_USEC) {
		self->m_waitingNetCheck = false;
		if (!self->m_stopping) {
			self->m_stopping = true;
			self->CancelAll();
			Plugin::UnloadAsync(self->m_plugin, NULL, 0);
		}
	}
}

static void iduUpdateSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

static void iduUpdateInit(Plugin *plugin)
{
	s_iduUpdate.Init(plugin);
}

static void iduUpdateStart(Plugin *plugin)
{
	(void)plugin;
	s_iduUpdate.Start();
}

static void iduUpdateStop(Plugin *plugin)
{
	(void)plugin;
	s_iduUpdate.Stop();
}

static void iduUpdateExit(Plugin *plugin)
{
	(void)plugin;
	s_iduUpdate.Exit();
}

static IduUpdateModuleCallbacks s_moduleCallbacks = {
	iduUpdateSetParam,
	iduUpdateInit,
	iduUpdateStart,
	iduUpdateStop,
	iduUpdateExit
};

static __attribute__((noinline)) void iduUpdateRegisterModule(Module *module)
{
	module->SetInterface(1, &s_moduleCallbacks);
}

static __attribute__((noinline)) void iduUpdateRunInitArray(SceSize arglen)
{
	void (**init)(void);

	(void)arglen;
	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

static __attribute__((noinline)) void iduUpdateRunFini(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	iduUpdateRunInitArray(arglen);
	iduUpdateRegisterModule(*static_cast<Module *const *>(argp));
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	iduUpdateRunFini(arglen, argp);
	return 0;
}
