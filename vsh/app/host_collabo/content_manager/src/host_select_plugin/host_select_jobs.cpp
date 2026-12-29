/*
 * host_select_jobs.cpp: Asynchronous MTP job classes for host_select_plugin.
 * 3.650.011-TOOL: 0x8102cc68..0x8102e030
 */
#include "host_select_jobs.h"

#include <framework.h>
#include <driver/udcd_user.h>
#include <thread/thread.h>
#include <std/string.h>
#include <sysupchk.h>
#include "shell_svc/shell_util.h"

extern "C" {
int SceMtpClient_D3DE318D(MtpClient *self, int mode);
int SceMtpClient_2090F18E(MtpClient *self);
int SceMtpClient_EFC0794A(MtpClient *self, int *out4);
int SceMtpClient_9AF1B427(MtpClient *self, int mode);
int SceMtpClient_6409CD0F(MtpClient *self, int *outState);
int SceMtpClient_B69C2081(MtpClient *self);
int SceMtpClient_FD3F7F71(MtpClient *self);
int SceMtpClient_60CC8042(MtpClient *self, int *out4);
int SceMtpClient_B4097DE2(MtpClient *self, int *out4);
int SceMtpClient_F1E562CB(MtpClient *self, int idx, void *out200);
int SceMtpClient_FCEBB14C(MtpClient *self, const void *in200,
			  MtpClientEventListener *listener);
int SceMtpClient_A93340CA(MtpClient *self, const void *in8);
int SceMtpClient_656178D1(MtpClient *self);
int SceMtpClient_C6798CBE(MtpClient *self, const void *in200);
int SceMtpClient_4EFD945B(MtpClient *self, const void *in200, int *out4);
int SceMtpClient_2580EB16(MtpClient *self, const void *in200);
int SceMtpClient_6ADD7B54(MtpClient *self);
int SceMtpClient_58CFD938(MtpClient *self, int *out4);
int imposeIsDolce(void);
int sceKernelPowerTick(int type);
}

static HostSelectJobListener *s_hsActiveJob = NULL;

/* 0x8102ddcc */
void HostSelectJobListener::Complete(int result)
{
	HostSelectJobListener *prev = s_hsActiveJob;
	s_hsActiveJob = NULL;
	OnComplete(result);
	if (prev != NULL)
		delete prev;
}

/* 0x8102ddf0 */
void HostSelectJobListener::OnComplete(int result)
{
	if (m_callback != NULL) {
		HostSelectCallback *cb = m_callback;
		m_callback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

/* 0x8102df12 */
void HostSelectMtpJob::Start()
{
	paf::common::SharedPtr<paf::job::JobItem> item(this);
	m_queue->Enqueue(item);
}

/* 0x8102dfd0 */
void HostSelectMtpJob::Abort()
{
	Cancel();
}

/* 0x8102dfdc */
void HostSelectMtpJob::Complete(int result)
{
	s_hsActiveJob = NULL;
	OnComplete(result);
}

/* 0x8102dff2 */
void HostSelectMtpJob::Finish(int result)
{
	if (IsCanceled())
		result = -1;
	Complete(result);
}

static int hsGetShellUtilResult()
{
	return SceShellUtil_4A234ABB();
}

/* 0x8102cce4 */
int HsPrepareConnectionJob::Run()
{
	int connected = 0;
	int mode = 0;
	int ret = SceMtpClient_EFC0794A(g_hsMtpClient, &connected);
	if (ret >= 0)
		ret = g_hsMtpClient->Bgdl_81138498(&mode);
	if (ret >= 0 && hsGetShellUtilResult() == 1) {
		UdcdUserDeviceState state;
		sce_paf_memset(&state, 0, sizeof(state));
		ret = sceUdcdGetDeviceState(&state);
		if (ret >= 0 && state.connection == 0x200 && (state.charging & 0x20) != 0) {
			if (mode == 2 && connected) {
				ret = SceMtpClient_2090F18E(g_hsMtpClient);
				if (ret >= 0)
					connected = 0;
			}
			mode = 1;
		}
	}
	if (ret >= 0) {
		if (mode == 0) {
			ret = HS_ERROR_NO_DEVICE;
		} else if (mode == 2) {
			int assigned = 0;
			ret = SceMtpClient_58CFD938(g_hsMtpClient, &assigned);
			if (ret >= 0 && !assigned)
				ret = HS_ERROR_NO_DEVICE;
		}
	}
	if (ret < 0) {
		if (connected)
			SceMtpClient_2090F18E(g_hsMtpClient);
	} else if (!connected) {
		ret = SceMtpClient_D3DE318D(g_hsMtpClient, mode);
	}
	return ret;
}

/* 0x8102cdf0 */
int HsDisconnectJob::Run()
{
	int connected = 0;
	int ret = SceMtpClient_EFC0794A(g_hsMtpClient, &connected);
	if (ret >= 0 && connected)
		ret = SceMtpClient_2090F18E(g_hsMtpClient);
	return ret;
}

/* 0x8102ce38 */
int HsConnectHostJob::Run()
{
	int connected = 0;
	int ret = SceMtpClient_EFC0794A(g_hsMtpClient, &connected);
	if (ret < 0)
		return ret;
	if (connected)
		SceMtpClient_2090F18E(g_hsMtpClient);
	if (m_connType == 2) {
		HostDeviceEntry *entry =
			g_hsRegisteredList->m_list.GetEntry(
				g_hsRegisteredList->m_list.m_selectedIndex);
		ret = SceMtpClient_2580EB16(g_hsMtpClient, &entry->raw);
		if (ret < 0)
			return ret;
	}
	return SceMtpClient_D3DE318D(g_hsMtpClient, m_connType);
}

/* 0x8102cec4 */
int HsPollConnectionJob::Run()
{
	int hostType = g_hsContext->m_hostType;
	int mode = 0;
	int ret = g_hsMtpClient->Bgdl_81138498(&mode);
	if (ret < 0)
		return ret;
	if (hostType == HS_HOST_NONE && mode == 2) {
		union {
			MtpClientNetHost netHost;
			HostSelectRawHost raw;
		} host;
		ret = g_hsMtpClient->GetNetHost(&host.netHost);
		if (ret < 0)
			return ret;
		hostType = hsClassifyRawHostType(&host.raw);
	}
	int maxRetries = (hostType == HS_HOST_NASNE) ? 178 : ((mode == 2) ? 58 : 18);
	hsCheckConnection(hostType);
	paf::thread::Sleep(1000);
	int retries = 0;
	while (!IsCanceled()) {
		ret = hsCheckConnection(hostType);
		if (ret != HS_ERROR_NOT_CONNECTED &&
		    ret != HS_ERROR_APP_RUNNING &&
		    ret != HS_ERROR_NET_UNAVAILABLE)
			return ret;
		if (retries++ >= maxRetries)
			return ret;
		paf::thread::Sleep(500);
	}
	return -1;
}

/* 0x8102d580 */
int HsRetryConnectionJob::Run()
{
	int hostType = g_hsContext->m_hostType;
	int mode = 0;
	int ret = g_hsMtpClient->Bgdl_81138498(&mode);
	if (ret < 0)
		return ret;
	if (hostType == HS_HOST_NONE && mode == 2) {
		union {
			MtpClientNetHost netHost;
			HostSelectRawHost raw;
		} host;
		ret = g_hsMtpClient->GetNetHost(&host.netHost);
		if (ret < 0)
			return ret;
		hostType = hsClassifyRawHostType(&host.raw);
	}
	int maxRetries = 178;
	if (hostType != HS_HOST_NASNE) {
		maxRetries = 18;
		if (mode == 2)
			maxRetries = 58;
	}
	int retries = 0;
	while (!IsCanceled()) {
		ret = hsCheckConnection(hostType);
		if (ret == HS_ERROR_NOT_CONNECTED ||
		    ret == HS_ERROR_APP_RUNNING ||
		    ret == HS_ERROR_NET_UNAVAILABLE) {
			if (retries++ >= maxRetries)
				return ret;
			paf::thread::Sleep(500);
		} else if (ret == HS_ERROR_CONNECT_USB) {
			paf::thread::Sleep(500);
		} else {
			return ret;
		}
	}
	return -1;
}

/* 0x8102d07a */
int HsAssignAndConnectJob::Run()
{
	HostConnectionInfo *info = g_hsConnInfo;
	int connected;
	int ret = SceMtpClient_EFC0794A(g_hsMtpClient, &connected);
	if (ret < 0)
		return ret;
	int mode;
	ret = g_hsMtpClient->Bgdl_81138498(&mode);
	if (ret < 0)
		return ret;
	int connType = info->m_state;
	if (connected) {
		if (mode == connType) {
			if (connType == 1)
				return HS_ERROR_ALREADY_ASSIGNED;
			if (connType == 2) {
				MtpClientNetHost netHost;
				ret = g_hsMtpClient->GetNetHost(&netHost);
				if (ret < 0)
					return ret;
				if (sameDeviceId(info->m_netHost, &netHost))
					return HS_ERROR_ALREADY_ASSIGNED;
			}
		}
		SceMtpClient_2090F18E(g_hsMtpClient);
	}
	if (connType == 0)
		return HS_ERROR_ALREADY_ASSIGNED;
	if (connType == 2) {
		int online = 0;
		ret = SceMtpClient_4EFD945B(g_hsMtpClient, info->m_netHost, &online);
		if (ret < 0)
			return ret;
		if (!online) {
			SceMtpClient_6ADD7B54(g_hsMtpClient);
			return HS_ERROR_ALREADY_ASSIGNED;
		}
		ret = SceMtpClient_2580EB16(g_hsMtpClient, info->m_netHost);
		if (ret < 0)
			return ret;
	}
	return SceMtpClient_D3DE318D(g_hsMtpClient, connType);
}

/* 0x8102d17a */
int HsStopDiscoveryJob::Run()
{
	int connected = 0;
	int ret = SceMtpClient_EFC0794A(g_hsMtpClient, &connected);
	if (ret < 0)
		return ret;
	if (connected)
		SceMtpClient_2090F18E(g_hsMtpClient);
	return SceMtpClient_B69C2081(g_hsMtpClient);
}

/* 0x8102d1d0 */
int HsScanHostsJob::Run()
{
	return SceMtpClient_FD3F7F71(g_hsMtpClient);
}

/* 0x8102d1e2 */
int HsRefreshOnlineHostsJob::Run()
{
	int status = 0;
	int ret = SceMtpClient_60CC8042(g_hsMtpClient, &status);
	if (ret < 0)
		return ret;
	if (status == 2)
		return HS_ERROR_HOST_BUSY;
	ret = SceMtpClient_FD3F7F71(g_hsMtpClient);
	if (ret >= 0) {
		HostListBase *list = &g_hsRegisteredList->m_list;
		int n = list->GetCount();
		for (int i = 0; i < n; ++i)
			list->GetEntry(i)->isOnline = false;
		SceUInt32 num = 0;
		ret = SceMtpClient_B4097DE2(g_hsMtpClient, reinterpret_cast<int *>(&num));
		if (ret >= 0) {
			for (SceUInt32 i = 0; i < num; ++i) {
				HostSelectRawHost raw;
				ret = SceMtpClient_F1E562CB(g_hsMtpClient, i, &raw);
				if (ret < 0)
					break;
				int online = 0;
				ret = SceMtpClient_4EFD945B(g_hsMtpClient, &raw, &online);
				if (ret < 0)
					break;
				if (online) {
					HostDeviceEntry *e = list->FindByDeviceId(&raw);
					if (e != NULL) {
						e->isOnline = true;
						e->Assign(&raw);
					}
				}
			}
		}
	}
	SceMtpClient_B69C2081(g_hsMtpClient);
	return ret;
}

/* 0x8102d2d0 */
int HsScanUnregisteredHostsJob::Run()
{
	int targetType = g_hsContext->m_hostType;
	HostListBase *outList = &g_hsUnregisteredList->m_list;
	int status = 0;
	int ret = SceMtpClient_60CC8042(g_hsMtpClient, &status);
	if (ret < 0)
		return ret;
	if (status == 2)
		return HS_ERROR_HOST_BUSY;
	ret = SceMtpClient_FD3F7F71(g_hsMtpClient);
	if (ret >= 0) {
		SceUInt32 num = 0;
		ret = SceMtpClient_B4097DE2(g_hsMtpClient, reinterpret_cast<int *>(&num));
		if (ret >= 0) {
			HostListBase temp;
			for (SceUInt32 i = 0; i < num; ++i) {
				HostSelectRawHost raw;
				ret = SceMtpClient_F1E562CB(g_hsMtpClient, i, &raw);
				if (ret < 0)
					break;
				if (hsClassifyRawHostType(&raw) == targetType) {
					int online = 0;
					ret = SceMtpClient_4EFD945B(g_hsMtpClient, &raw, &online);
					if (ret < 0)
						break;
					if (!online)
						temp.Add(&raw);
				}
			}
			if (ret >= 0) {
				temp.SortByName();
				outList->Merge(&temp);
			}
		}
	}
	SceMtpClient_B69C2081(g_hsMtpClient);
	return ret;
}

/* 0x8102d46c */
int HsRegisterHostJob::Run()
{
	return SceMtpClient_FCEBB14C(g_hsMtpClient, &m_entry->raw, NULL);
}

/* 0x8102dbd8..0x8102dc9e */
class HsShellUtilLock {
public:
	HsShellUtilLock()
		: m_mutex("SceHostSelectPS", 0),
		  m_cond(m_mutex, "SceHostSelectPS", 0),
		  m_result(0)
	{
		sceShellUtilRegisterEventHandler(EventHandler, this);
	}

	~HsShellUtilLock()
	{
		sceShellUtilRegisterEventHandler(NULL, NULL);
	}

#if FW_TYPE_CEX
	int Lock()
	{
		int ret = m_mutex.TryLock();
		if (ret > 0)
			return HS_ERROR_BUSY;
		if (ret < 0)
			return ret;
		m_result = 0;
		ret = sceShellUtilLock(0x11);
		if (ret >= 0) {
			ret = m_cond.Wait(0);
			if (ret >= 0)
				ret = m_result;
		}
		m_mutex.Unlock();
		return ret;
	}

#endif
	int WaitUnlock()
	{
		int ret = m_mutex.TryLock();
		if (ret > 0)
			return HS_ERROR_BUSY;
		if (ret < 0)
			return ret;
		m_result = 0;
		ret = sceShellUtilUnlock(0x11);
		if (ret >= 0) {
			ret = m_cond.Wait(0);
			if (ret >= 0)
				ret = m_result;
		}
		m_mutex.Unlock();
		return ret;
	}

private:
	static void EventHandler(int result, int mode, int type, void *userData)
	{
		(void)mode;
		(void)type;
		HsShellUtilLock *self = static_cast<HsShellUtilLock *>(userData);
		if (result == static_cast<int>(0x80101807u)) {
			result = sceShellUtilLock(0x11);
			if (result >= 0)
				return;
		}
		self->m_result = result;
		self->m_cond.Notify();
	}

	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	int m_result;
};

/* 0x8102d488 */
int HsSubmitPinJob::Run()
{
	paf::string utf8;
	g_hsSelectedDevice->m_pin.ToUtf8(&utf8);
	char pinBuf[8];
	sce_paf_memset(pinBuf, 0, sizeof(pinBuf));
	sce_paf_memcpy(pinBuf, utf8.c_str(), utf8.length());
	return SceMtpClient_A93340CA(g_hsMtpClient, pinBuf);
}

/* 0x8102d51c */
int HsStopRegisterJob::Run()
{
	return SceMtpClient_656178D1(g_hsMtpClient);
}

/* 0x8102d52e */
int HsRegisterPs3Job::Run()
{
	int ret = SceMtpClient_FCEBB14C(g_hsMtpClient, &m_entry->raw, NULL);
	if (ret < 0)
		return ret;
	char defaultPin[8];
	sce_paf_memcpy(defaultPin, "12345678", sizeof(defaultPin));
	ret = SceMtpClient_A93340CA(g_hsMtpClient, defaultPin);
	int stopRet = SceMtpClient_656178D1(g_hsMtpClient);
	if (stopRet < 0 && ret >= 0)
		ret = stopRet;
	return ret;
}

/* 0x8102d5a6 */
int HsUnregisterMarkedJob::Run()
{
	HostListBase *list = &g_hsDeleteList->m_list;
	int ret = 0;
	for (int i = 0; i < list->GetCount(); ++i) {
		HostDeviceEntry *entry = list->GetEntry(i);
		if (entry->isMarkedForDelete) {
			ret = SceMtpClient_C6798CBE(g_hsMtpClient, &entry->raw);
			if (ret < 0)
				break;
		}
	}
	g_hsDeleteList->Refresh();
	return ret;
}

/* 0x8102d60a */
int HsCancelNetSessionJob::Run()
{
	int active = 0;
	int ret = SceMtpClient_6409CD0F(g_hsMtpClient, &active);
	if (ret >= 0 && active) {
		ret = SceMtpClient_9AF1B427(g_hsMtpClient, 0);
		if (ret >= 0) {
			paf::thread::Sleep(1000);
			SceMtpClient_2090F18E(g_hsMtpClient);
			HsShellUtilLock lock;
			lock.WaitUnlock();
		}
	}
	return ret;
}

/* 0x8102dca8 */
static const int s_hsCommonSeTable[6] = { 1, 2, 3, 4, 12, 13 };

void hsPlayCommonSE(int seId, float vol)
{
	if (seId >= 0 && seId < 6)
		paf::Framework::Instance()->PlayCommonSE(s_hsCommonSeTable[seId], vol, false);
}

/* 0x8102dcdc */
bool hsHasActiveJob()
{
	return s_hsActiveJob != NULL;
}

/* 0x8102dcee */
void hsCancelActiveJob()
{
	if (s_hsActiveJob != NULL)
		s_hsActiveJob->Abort();
}

/* 0x8102dd04 */
void hsLaunchJob(HostSelectJobListener *job)
{
	if (job != NULL) {
		if (s_hsActiveJob != NULL) {
			job->OnComplete(HS_ERROR_BUSY);
			delete job;
		} else {
			s_hsActiveJob = job;
			s_hsActiveJob->Start();
		}
	}
}

/* 0x8102d9b6 / 0x8102e0d2 */
void HsSysupchkSetupCallback::Invoke(paf::Plugin::InitParam *outParam)
{
	ShellSysupchkParam param;
	param.caller.assign("host_select_plugin");
	param.checkMode = 1;
	param.dialogMode = 4;
	param.launchMode = 1;
	param.acceptedFlag = 1;
	param.npCacheOpt = 1;
	ShellSysupchkInitParam initParam;
	if (initParam.SetParam(param) >= 0)
		*outParam = initParam.m_initParam;
}

/* 0x8102db3c..0x8102dbcc */
void hsPowerTickCallback(void *userData)
{
	(void)userData;
	sceKernelPowerTick(1); /* SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND */
}

HsPowerTickGuard::HsPowerTickGuard() : m_active(false)
{
}

HsPowerTickGuard::~HsPowerTickGuard()
{
	if (m_active) {
		paf::common::MainThreadCallList::Unregister(hsPowerTickCallback, this);
		m_active = false;
	}
}

void HsPowerTickGuard::Enable()
{
	if (!m_active) {
		m_active = true;
		paf::common::MainThreadCallList::Register(hsPowerTickCallback, this);
	}
}

/* 0x8102de94 / 0x8102d788 */
class HsPluginLoadTask : public HostSelectJobListener {
public:
	HsPluginLoadTask(HostSelectCallback *onComplete,
			 HsCallback1<paf::Plugin::InitParam> *onSetup,
			 HsCallback1<int> *onNotify)
		: HostSelectJobListener(onComplete),
		  m_onSetup(onSetup),
		  m_onNotify(onNotify),
		  m_pluginName(),
		  m_notifyResult(0x7FFFFFFF)
	{
	}

	virtual ~HsPluginLoadTask()
	{
		delete m_onSetup;
		delete m_onNotify;
	}

	virtual void Start()
	{
		paf::Plugin::InitParam param;
		if (m_onSetup != NULL)
			m_onSetup->Invoke(&param);
		param.notify_callback = OnPluginNotify;
		param.unload_callback = OnPluginUnload;
		param.param = this;
		m_pluginName = param.name;
		paf::Plugin::LoadAsync(param, OnLoadFinished, 0);
	}

	virtual void Abort()
	{
		m_notifyResult = -1;
		paf::Plugin *plugin = paf::Plugin::Find(m_pluginName.c_str());
		if (plugin != NULL)
			paf::Plugin::UnloadAsync(plugin, NULL, 0);
	}

private:
	static void OnLoadFinished(paf::Plugin *plugin)
	{
		HsPluginLoadTask *task = static_cast<HsPluginLoadTask *>(plugin->m_param);
		if (task->m_notifyResult == -1) {
			paf::Plugin *found = paf::Plugin::Find(task->m_pluginName.c_str());
			if (found != NULL)
				paf::Plugin::UnloadAsync(found, NULL, 0);
		}
	}

	static void OnPluginNotify(int32_t event, void *userdata)
	{
		HsPluginLoadTask *task = static_cast<HsPluginLoadTask *>(userdata);
		int32_t result = event;
		if (task->m_notifyResult != -1) {
			if (task->m_onNotify != NULL)
				task->m_onNotify->Invoke(&result);
			task->m_notifyResult = result;
			paf::Plugin *found = paf::Plugin::Find(task->m_pluginName.c_str());
			if (found != NULL)
				paf::Plugin::UnloadAsync(found, NULL, 0);
		}
	}

	static void OnPluginUnload(void *userdata)
	{
		HsPluginLoadTask *task = static_cast<HsPluginLoadTask *>(userdata);
		task->Complete(task->m_notifyResult);
	}

	HsCallback1<paf::Plugin::InitParam> *m_onSetup;
	HsCallback1<int> *m_onNotify;
	paf::string m_pluginName;
	int32_t m_notifyResult;
};

/* 0x8102dea4 / 0x8102d788 */
void hsLoadPluginAsync(HostSelectCallback *onComplete,
		       HsCallback1<paf::Plugin::InitParam> *onSetup,
		       HsCallback1<int> *onNotify)
{
	HsPluginLoadTask *task = new HsPluginLoadTask(onComplete, onSetup, onNotify);
	hsLaunchJob(task);
}

#if FW_TYPE_CEX
int HsPcDownloadJob::Run()
{
	HsShellUtilLock lock;
	int ret = lock.Lock();
	if (ret < 0)
		return ret;

	int active;
	ret = SceMtpClient_EFC0794A(g_hsMtpClient, &active);
	if (ret >= 0 && active) {
		int mode;
		ret = g_hsMtpClient->Bgdl_81138498(&mode);
		if (ret >= 0 && mode != 1) {
			ret = SceMtpClient_2090F18E(g_hsMtpClient);
			active = 0;
		}
	}
	if (ret >= 0 && !active)
		ret = SceMtpClient_D3DE318D(g_hsMtpClient, 1);
	if (ret >= 0)
		ret = SceMtpClient_9AF1B427(g_hsMtpClient, 1);
	if (ret >= 0) {
		paf::thread::Sleep(1000);
		for (int retry = 0; ; ++retry) {
			if (IsCanceled()) {
				ret = -1;
				break;
			}
			int state;
			ret = SceMtpClient_6409CD0F(g_hsMtpClient, &state);
			if (ret < 0 || state == 3)
				break;
			if (state != 2 || retry >= 18) {
				ret = HS_ERROR_CONNECT_USB;
				break;
			}
			paf::thread::Sleep(500);
		}
	}
	if (ret < 0) {
		SceMtpClient_9AF1B427(g_hsMtpClient, 0);
		paf::thread::Sleep(1000);
		SceMtpClient_2090F18E(g_hsMtpClient);
		lock.WaitUnlock();
	}
	return ret;
}
#endif
