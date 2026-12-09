/*
 * nc_managers.cpp: NetCheckJobQueueMgr, NetCheckNetCtlMgr, and NetCheckNpMgr
 * (0x810036FC..0x81003D3B).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libhttp.h>
#include <libssl.h>
#include <job/job.h>
#include "nc_common.h"

#define NC_HTTP_MIN_FREE_BYTES 0x9000U
#define NC_SSL_MIN_FREE_BYTES  0x18000U

namespace nc_dlg {

/* =========================================================================
 * NetCheckJobQueueMgr (dword_81056048, 0x810036FC..0x81003879)
 * ========================================================================= */

static NetCheckJobQueueMgr *s_jobQueueMgr = NULL;
static const char *s_jobQueueNames[2] = {
	"SceNetCheckRootJobQueue",
	"SceNetCheckGetGameCacheInfoJobQueue"
};

NetCheckJobQueueMgr::~NetCheckJobQueueMgr()
{
	for (int i = 0; i < 2; ++i) {
		if (m_queues[i] != NULL) {
			m_queues[i]->CancelAllItems();
			m_queues[i]->WaitEmpty();
			delete m_queues[i];
			m_queues[i] = NULL;
		}
	}
}

void NetCheckJobQueueMgr::Create()
{
	if (s_jobQueueMgr == NULL)
		s_jobQueueMgr = new NetCheckJobQueueMgr();
}

void NetCheckJobQueueMgr::Destroy()
{
	if (s_jobQueueMgr != NULL) {
		delete s_jobQueueMgr;
		s_jobQueueMgr = NULL;
	}
}

NetCheckJobQueueMgr *NetCheckJobQueueMgr::Instance()
{
	return s_jobQueueMgr;
}

paf::job::JobQueue *NetCheckJobQueueMgr::GetQueue(int index)
{
	return m_queues[index];
}

void NetCheckJobQueueMgr::Init()
{
	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_queues[0] = new paf::job::JobQueue(s_jobQueueNames[0], &opt);
	m_queues[1] = new paf::job::JobQueue(s_jobQueueNames[1], &opt);
}

/* =========================================================================
 * NetCheckNetCtlMgr (dword_81056054, 0x8100387A..0x81003C0D)
 * ========================================================================= */

NetCheckNetCtlMgr *NetCheckNetCtlMgr::s_instance = NULL;

NetCheckNetCtlMgr::~NetCheckNetCtlMgr()
{
}

int NetCheckNetCtlMgr::Create()
{
	s_instance = new NetCheckNetCtlMgr();
	return (s_instance != NULL) ? 0 : -1;
}

int NetCheckNetCtlMgr::UnregisterInetCallback()
{
	if (m_inetCid < 0)
		return -1;
	int ret = NetCtlTermWrapper(m_inetCid);
	if (m_inetCb != NULL) {
		delete m_inetCb;
		m_inetCb = NULL;
		m_inetCid = -1;
	}
	return ret;
}

int NetCheckNetCtlMgr::UnregisterAdhocCallback()
{
	if (m_adhocCid < 0)
		return -1;
	int ret = NetCtlUnregisterCallbackWrapper(m_adhocCid);
	if (m_adhocCb != NULL) {
		delete m_adhocCb;
		m_adhocCb = NULL;
	}
	return ret;
}

void NetCheckNetCtlMgr::Destroy()
{
	if (s_instance == NULL)
		return;
	if (s_instance->m_adhocCb != NULL) {
		s_instance->UnregisterAdhocCallback();
		if (s_instance->m_adhocCb != NULL) {
			delete s_instance->m_adhocCb;
			s_instance->m_adhocCb = NULL;
		}
	}
	if (s_instance->m_inetCb != NULL) {
		s_instance->UnregisterInetCallback();
		if (s_instance->m_inetCb != NULL) {
			delete s_instance->m_inetCb;
			s_instance->m_inetCb = NULL;
		}
	}
	if (s_instance->m_extraCb != NULL) {
		delete s_instance->m_extraCb;
		s_instance->m_extraCb = NULL;
	}
	delete s_instance;
	s_instance = NULL;
}

void NetCheckNetCtlMgr::OnAdhocEvent(int eventType, void *arg)
{
	if (s_instance != NULL && s_instance->m_adhocCb != NULL)
		s_instance->m_adhocCb->OnEvent(eventType, arg);
}

void NetCheckNetCtlMgr::OnInetEvent(int eventType, void *arg)
{
	if (s_instance != NULL && s_instance->m_inetCb != NULL)
		s_instance->m_inetCb->OnEvent(eventType, arg);
}

int NetCheckNetCtlMgr::RegisterInetCallback(NetCheckNetCtlCallback *cb)
{
	if (cb == NULL)
		return -1;
	m_inetCb = cb;
	int ret = NetCtlInitWrapper((void *)OnInetEvent, this, &m_inetCid);
	if (ret != 0) {
		if (m_inetCb != NULL)
			delete m_inetCb;
		m_inetCb = NULL;
		m_inetCid = -1;
	}
	return ret;
}

int NetCheckNetCtlMgr::RegisterAdhocCallback(NetCheckNetCtlCallback *cb)
{
	if (cb == NULL)
		return -1;
	m_adhocCb = cb;
	int ret = NetCtlRegisterCallbackWrapper((void *)OnAdhocEvent, this, &m_adhocCid);
	if (ret != 0) {
		if (m_adhocCb != NULL)
			delete m_adhocCb;
		m_adhocCb = NULL;
		m_adhocCid = -1;
	}
	return ret;
}

int NetCheckNetCtlMgr::ConnectDefaultAdhoc()
{
	return NetCtlConnectDefaultAdhoc();
}

int NetCheckNetCtlMgr::ConnectAdhocSsid(const void *ssid)
{
	return NetCtlConnectAdhocSsid(ssid);
}

int NetCheckNetCtlMgr::DisconnectAdhoc()
{
	return NetCtlAdhocDisconnectWrapper();
}

int NetCheckNetCtlMgr::GetAdhocEventResult(int eventType, int *outCode)
{
	return NetCtlDisconnectInet(eventType, outCode);
}

int NetCheckNetCtlMgr::GetAdhocInAddr(void *inAddr)
{
	return NetCtlAdhocGetInAddrWrapper(inAddr);
}

int NetCheckNetCtlMgr::ConnectPspAdhocMode(int mode, void *ssid, SceUInt32 timeout)
{
	NetCtlAcquireMode(1);
	NetCtlAcquireMode(2);
	NetCtlAcquireMode(3);
	switch (mode) {
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN:
		return NetCtlGetIfType(ssid);
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE:
		return NetCtlGetLinkState(ssid);
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN:
		return NetCtlGetInetState(ssid, timeout);
	default:
		return 0;
	}
}

int NetCheckNetCtlMgr::DisconnectPspAdhoc()
{
	return NetCtlPspAdhocDisconnectWrapper();
}

int NetCheckNetCtlMgr::ConnectPs3Profile(const void *profile)
{
	return NetCtlBindProcess(profile);
}

int NetCheckNetCtlMgr::ScanPs3AccessPoint(const void *ssidList, int count)
{
	return NetCtlConnectPspAdhoc(ssidList, count);
}

int NetCheckNetCtlMgr::GetPs3ScanResult(void *outInfo)
{
	return NetCtlJoinPspAdhoc(outInfo);
}

int NetCheckNetCtlMgr::DisconnectInet()
{
	return NetCtlGetAdhocState();
}

int NetCheckNetCtlMgr::GetInetEventResult(int eventType, int *outCode)
{
	return NetCtlConnectInet(eventType, outCode);
}

int NetCheckNetCtlMgr::SetWifiEnable(int flag)
{
	return NetCtlGetPs3State(flag);
}

int NetCheckNetCtlMgr::GetWifiEnable(int *outVal)
{
	return NetCtlGetAdhocSsid(outVal);
}

int NetCheckNetCtlMgr::GetConnectionState()
{
	int state = 0;
	int ret = NetCtlConnectPs3(&state);
	if (ret == 0)
		ret = state;
	return ret;
}

int NetCheckNetCtlMgr::ReleaseMode(int mode)
{
	return NetCtlReleaseMode(mode);
}

int NetCheckNetCtlMgr::AcquireMode(int mode)
{
	return NetCtlAcquireMode(mode);
}

int NetCheckNetCtlMgr::BuildPspAdhocSsid(const void *groupName, void *dst)
{
	return PspnetAdhocBuildSsid(groupName, dst, 33);
}

int NetCheckNetCtlMgr::BuildAdhocSsid(const void *commId, void *dst)
{
	return NetCtlBuildAdhocSsid(commId, dst, 33);
}

int NetCheckNetCtlMgr::GetWifiPowerSave()
{
	return NetCtlGetWifiPowerSave();
}

/* =========================================================================
 * NetCheckNpMgr (dword_81056058, 0x81003C0E..0x81003D3B)
 * ========================================================================= */

NetCheckNpMgr *NetCheckNpMgr::s_instance = NULL;

NetCheckNpMgr::~NetCheckNpMgr()
{
}

int NetCheckNpMgr::Create()
{
	s_instance = new NetCheckNpMgr();
	return (s_instance != NULL) ? 0 : -1;
}

void NetCheckNpMgr::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

int NetCheckNpMgr::GetAccountReady(int *outReady)
{
	return GetNpAccountReady(outReady);
}

int NetCheckNpMgr::InitImps()
{
	return ImpsInitForNetCheck();
}

int NetCheckNpMgr::TermImps()
{
	return ImpsTermWrapper();
}

int NetCheckNpMgr::EnterOnlineAsync(void (*cb)(void *), void *arg)
{
	return ImpsEnterOnlineAsyncWrapper(cb, arg);
}

int NetCheckNpMgr::GetEnterOnlineResult(int *outResult)
{
	return ImpsGetEnterOnlineResultWrapper(outResult);
}

int NetCheckNpMgr::CancelEnterOnline()
{
	return ImpsCancelEnterOnlineWrapper();
}

int NetCheckNpMgr::CheckImpsStatus(SceUInt8 *outStatus)
{
	return ImpsCheckStatusWrapper(outStatus);
}

int NetCheckNpMgr::EnterOnlineSync()
{
	return ImpsEnterOnlineSyncWrapper();
}

int NetCheckNpMgr::CheckHttpSslMemoryPools()
{
	SceHttpMemoryPoolStats httpStats;
	SceSslMemoryPoolStats sslStats;
	int ret = GetHttpMemPoolStats(&httpStats);
	if (ret >= 0 && httpStats.poolSize - httpStats.currentInuseSize < NC_HTTP_MIN_FREE_BYTES)
		ret = NC_ERR_HTTP_MEM_SHORTAGE;
	if (ret == 0) {
		ret = GetSslMemPoolStats(&sslStats);
		if (ret >= 0 && sslStats.poolSize - sslStats.currentInuseSize < NC_SSL_MIN_FREE_BYTES)
			ret = NC_ERR_SSL_MEM_SHORTAGE;
	}
	return ret;
}

} /* namespace nc_dlg */
