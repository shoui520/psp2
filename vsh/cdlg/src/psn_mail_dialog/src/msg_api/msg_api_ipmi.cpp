/*
 * Implementation of msg_api::IpmiClient.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "msg_api_ipmi.h"
#include "msg_api_core.h"
#include "msg_api_workers.h"

namespace msg_api {

static __attribute__((always_inline)) inline SceUInt32 eventFlagMaskForMethod(SceUInt32 methodId)
{
	switch (methodId) {
	case 0:
		return 128;
	case 1:
		return 256;
	case 7:
		return 32;
	case 8:
		return 2;
	case 14:
	case 18:
	case 19:
		return 4;
	case 15:
		return 16;
	case 16:
		return 8;
	case 20:
		return 64;
	default:
		return 1;
	}
}

IpmiClient::IpmiClient()
	: paf::thread::Thread(0x100000FB, 0x1000, "SceMsgApiResidentCall", NULL)
	, m_mwBuf(NULL)
	, m_rsClient(NULL)
	, m_disconnected(true)
	, m_mwClient(NULL)
	, m_core(NULL)
	, m_sessionToken(0)
{
	m_wakeupSema.Create("SceMsgApiMwClientWakeup", 0, 1);
	m_callSema.Create("SceMsgApiMwClientSema", 5, 5);
}

IpmiClient::~IpmiClient()
{
	Stop();
}

SceInt32 IpmiClient::Stop()
{
	Cancel();
	Join();
	if (m_rsClient != NULL) {
		for (int i = 0; i <= 3; ++i) {
			if (m_rsClient->disconnect() != (int)0x8002050Au)
				break;
			DelayThread(100000);
			m_rsClient->disconnect();
		}
		m_rsClient->destroy();
		sce_paf_free(m_rsClient);
		m_rsClient = NULL;
	}
	if (m_mwBuf != NULL) {
		sce_paf_free(m_mwBuf);
		m_mwBuf = NULL;
	}
	m_core = NULL;
	return 0;
}

SceInt32 IpmiClient::Start(SceInt32 budget, MsgApiCore *core)
{
	if (!m_wakeupSema.m_created || !m_callSema.m_created)
		return (SceInt32)0x8068620Fu;

	m_core = core;
	m_mwCfg.eventFlagCount = 1;
	sce_paf_memset(m_mwCfg.serviceName, 0, sizeof(m_mwCfg.serviceName));
	sce_paf_strncpy(m_mwCfg.serviceName, "SceMwIPMIServer", sizeof(m_mwCfg.serviceName));
	m_mwCfg.msgQueueCount = 1;
	m_mwCfg.msgQueueBufferSize[0] = 8;
	m_mwCfg.asyncCallCount = 5;
	m_mwCfg.maxAsyncCallInSize = 3840;
	m_mwCfg.maxAsyncCallOutSize = 3840;
	m_mwCfg.budget = budget;

	if (m_mwBuf == NULL) {
		SceSize sz = IPMI::Client::getBufferSize(&m_mwCfg);
		m_mwBuf = sce_paf_malloc(sz);
		if (m_mwBuf == NULL)
			return (SceInt32)0x8068620Fu;
	}

	IPMI::Client::Config rsCfg;
	rsCfg.msgQueueCount = 1;
	rsCfg.msgQueueBufferSize[0] = 256;
	rsCfg.asyncCallCount = 5;
	sce_paf_strncpy(rsCfg.serviceName, "ScePsnMailRs", sizeof(rsCfg.serviceName));
	rsCfg.budget = budget;

	SceSize rsSz = IPMI::Client::getBufferSize(&rsCfg);
	void *rsMem = sce_paf_malloc(rsSz);
	if (rsMem == NULL)
		return (SceInt32)0x8068620Fu;

	if (IPMI::Client::create(&m_rsClient, &rsCfg, NULL, rsMem) != 0) {
		m_rsClient = NULL;
		sce_paf_free(rsMem);
		return (SceInt32)0x80686210u;
	}

	SceUInt32 connectParam[4] = { 0, m_core->m_flags, 0, 0 };
	int connectResult = 0;
	if (m_rsClient->connect(connectParam, sizeof(connectParam), &connectResult) != 0)
		return (SceInt32)0x80686210u;

	paf::thread::Thread::Start();
	return 0;
}

SceInt32 IpmiClient::HandleIpmiError(SceUInt32 methodId, IPMI::Client *client, SceInt32 err)
{
	if (client != m_mwClient ||
	    (err != (SceInt32)0x8002058Eu && err != (SceInt32)0x8002051Bu))
		return (SceInt32)0x80686210u;

	m_disconnected = true;
	DelayThread(100000);
	if (methodId == 14 || methodId == 15)
		return (SceInt32)0x80686280u;
	return (SceInt32)0x80686210u;
}

SceInt32 IpmiClient::NotifyDbCorrupt()
{
	if (m_core == NULL || !m_core->m_masterWorker)
		return 0;

	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_MASTER_DB_CORRUPT, 0, NULL, 0));
	if (task)
		m_core->m_masterWorker->Enqueue(task);
	return 0;
}

SceInt32 IpmiClient::SubmitAsync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
				 SceInt32 *outReqId)
{
	if (methodId == 25)
		return (SceInt32)0x8068620Cu;

	IPMI::Client *client = (methodId < 0x2000) ? m_mwClient : m_rsClient;
	if (client == NULL)
		return (SceInt32)0x8068620Cu;
	if (client == m_mwClient && m_disconnected)
		return (SceInt32)0x8002058Eu;

	IPMI::EventFlagInfo evf;
	evf.index = 0;
	evf.bitPattern = eventFlagMaskForMethod(methodId);
	*outReqId = -1;

	SceInt32 err = client->invokeAsyncMethod(methodId, inBuf, inSize, outReqId, &evf);
	if (err != 0)
		return HandleIpmiError(methodId, client, err);
	return 0;
}

SceInt32 IpmiClient::WaitAsyncResult(SceUInt32 methodId, void *outBuf, SceSize outSize,
				     SceInt32 *reqId, SceUInt32 *timeout)
{
	if (methodId == 25)
		return (SceInt32)0x8068620Cu;

	IPMI::Client *client = (methodId < 0x2000) ? m_mwClient : m_rsClient;
	if (client == NULL)
		return (SceInt32)0x8068620Cu;
	if (client == m_mwClient && m_disconnected)
		return (SceInt32)0x80686210u;

	SceUInt32 pattern = eventFlagMaskForMethod(methodId);
	SceUInt32 outPattern = 0;
	SceInt32 waitErr = client->waitEventFlag(0, pattern, 0x20, &outPattern, timeout);
	if (waitErr == (SceInt32)0x80028005u || waitErr == (SceInt32)0x8002051Au)
		return MSG_API_ERROR_ALREADY_USED;
	if (waitErr != 0)
		return (SceInt32)0x80686210u;

	SceInt32 methodResult = 0;
	SceSize actualOutSize = 0;
	SceInt32 tryErr = 0;
	for (unsigned int retry = 0; retry < 5; ++retry) {
		if (client == m_mwClient && m_disconnected)
			return HandleIpmiError(methodId, client, (SceInt32)0x8002058Eu);

		tryErr = client->tryGetResult(*reqId, &methodResult, outBuf, &actualOutSize, outSize);
		if (tryErr != (SceInt32)0x80020501u)
			break;
		DelayThread(100000);
	}
	if (tryErr != 0)
		return HandleIpmiError(methodId, client, tryErr);

	if (methodResult == MSG_API_ERROR_DB_NOT_OPEN)
		NotifyDbCorrupt();
	return methodResult;
}

bool IpmiClient::WaitConnected()
{
	SceUInt timeout = 5000000;
	if (m_wakeupSema.Wait(&timeout) != 0)
		return false;
	m_wakeupSema.Signal();
	return true;
}

SceInt32 IpmiClient::InvokeSync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
				void *outBuf, SceSize outSize)
{
	SceUInt wakeupTimeout = 5000000;
	if (m_wakeupSema.Wait(&wakeupTimeout) != 0)
		return (SceInt32)0x80686210u;
	m_wakeupSema.Signal();

	if (m_disconnected)
		return (SceInt32)0x80686210u;

	SceUInt32 callTimeout = 60000000;
	ScopedLock callLock(&m_callSema);
	SceInt32 reqId = -1;
	SceInt32 ret = SubmitAsync(methodId, inBuf, inSize, &reqId);
	if (ret == 0) {
		for (;;) {
			ret = WaitAsyncResult(methodId, outBuf, outSize, &reqId, &callTimeout);
			if (ret != MSG_API_ERROR_ALREADY_USED)
				break;
			callTimeout = 60000000;
		}
	}
	if (ret == (SceInt32)0x80686210u)
		ret = (SceInt32)0x80686212u;
	return ret;
}

SceInt32 IpmiClient::InvokeAsync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
				 SceInt32 *outReqId)
{
	SceUInt wakeupTimeout = 5000000;
	if (m_wakeupSema.Wait(&wakeupTimeout) != 0)
		return (SceInt32)0x80686210u;
	m_wakeupSema.Signal();

	return SubmitAsync(methodId, inBuf, inSize, outReqId);
}

SceInt32 IpmiClient::FetchInitialPaths()
{
	if (m_disconnected)
		return (SceInt32)0x80686210u;

	SceInt32 ret;
	{
		SceUInt32 timeout = 60000000;
		ScopedLock lock(&m_callSema);
		SceInt32 reqId = -1;
		ret = SubmitAsync(0, NULL, 0, &reqId);
		if (ret == 0) {
			for (;;) {
				ret = WaitAsyncResult(0, NULL, 0, &reqId, &timeout);
				if (ret != MSG_API_ERROR_ALREADY_USED)
					break;
				timeout = 60000000;
			}
		}
		if (ret == (SceInt32)0x80686210u)
			ret = (SceInt32)0x80686212u;
	}
	if (ret != 0)
		return ret;

	struct GetPathsReply {
		char basePath[256];
		SceUInt64 token;
	};
	GetPathsReply reply;
	sce_paf_memset(&reply, 0, sizeof(reply));

	if (m_disconnected)
		return (SceInt32)0x80686210u;

	{
		SceUInt32 timeout = 60000000;
		ScopedLock lock(&m_callSema);
		SceInt32 reqId = -1;
		ret = SubmitAsync(1, NULL, 0, &reqId);
		if (ret == 0) {
			for (;;) {
				ret = WaitAsyncResult(1, &reply, sizeof(reply), &reqId, &timeout);
				if (ret != MSG_API_ERROR_ALREADY_USED)
					break;
				timeout = 60000000;
			}
		}
		if (ret == (SceInt32)0x80686210u)
			ret = (SceInt32)0x80686212u;
	}
	if (ret == 0) {
		m_sessionToken = reply.token;
		m_core->m_paths->SetBasePath(reply.basePath);
	}
	return ret;
}

SceInt32 IpmiClient::WaitAsyncResultLocked(SceUInt32 methodId, void *outBuf, SceSize outSize,
					   SceInt32 *reqId, SceUInt32 *timeout)
{
	SceUInt waitTimeout = 5000000;
	if (m_wakeupSema.Wait(&waitTimeout) != 0)
		return (SceInt32)0x80686210u;
	m_wakeupSema.Signal();
	return WaitAsyncResult(methodId, outBuf, outSize, reqId, timeout);
}

void IpmiClient::PollResidentMsg()
{
	if (m_mwClient == NULL || m_core == NULL)
		return;

	SceUInt32 msg[2];
	SceSize msgSize = 0;
	if (m_mwClient->tryGetMsg(0, msg, &msgSize, sizeof(msg)) == 0) {
		MsgApiCallbackData cbData;
		sce_paf_memset(&cbData, 0, sizeof(cbData));
		if (msg[0] == 1) {
			SceUInt32 payload = msg[1];
			cbData.taskId = TASK_NOTIFY_RESIDENT;
			cbData.result = 0;
			cbData.data = &payload;
			cbData.dataSize = sizeof(payload);
			m_core->InvokeCallback(&cbData);
		}
	}
}

void IpmiClient::EntryFunction()
{
	char msgBuf[256];
	sce_paf_memset(msgBuf, 0, sizeof(msgBuf));
	bool lockedWakeup = true;

	while (!IsCanceled()) {
		SceSize msgSize = 0;
		SceUInt32 timeout = 16000;
		if (m_rsClient->getMsg(0, msgBuf, &msgSize, sizeof(msgBuf), &timeout) != 0) {
			if (!lockedWakeup && m_disconnected) {
				lockedWakeup = true;
				m_wakeupSema.Wait(NULL);
			}
			PollResidentMsg();
			continue;
		}

		m_disconnected = true;
		if (!lockedWakeup) {
			lockedWakeup = true;
			m_wakeupSema.Wait(NULL);
		}

		if (m_mwClient != NULL) {
			if (m_mwClient->disconnect() != 0)
				m_mwClient->terminateConnection();
			m_mwClient->destroy();
			m_mwClient = NULL;
		}

		m_disconnected = true;
		if (IPMI::Client::create(&m_mwClient, &m_mwCfg, NULL, m_mwBuf) != 0) {
			m_mwClient = NULL;
			continue;
		}

		struct MwConnectParam {
			SceUInt32 version;
			SceUInt32 flags;
			SceUInt64 token;
		};
		MwConnectParam param;
		param.version = 0;
		param.flags = m_core->m_flags;
		param.token = m_sessionToken;
		int connResult = 0;
		if (m_mwClient->connect(&param, sizeof(param), &connResult) != 0) {
			m_mwClient->destroy();
			m_mwClient = NULL;
			continue;
		}

		m_disconnected = false;
		FetchInitialPaths();
		m_wakeupSema.Signal();
		lockedWakeup = false;
	}

	if (lockedWakeup)
		m_wakeupSema.Signal();

	if (m_mwClient != NULL) {
		if (m_mwClient->disconnect() != 0)
			m_mwClient->terminateConnection();
		m_mwClient->destroy();
		m_mwClient = NULL;
	}
}

} /* namespace msg_api */
