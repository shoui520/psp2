/*
 * Implementation of msg_api::IpmiClient.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel/error.h>
#include <ipmi/ipmi_error.h>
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
			if (m_rsClient->disconnect() != IPMI_ERROR_BUSY)
				break;
			DelayThread(16000);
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
		return MSG_API_ERROR_OUT_OF_MEMORY;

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
			return MSG_API_ERROR_OUT_OF_MEMORY;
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
		return MSG_API_ERROR_OUT_OF_MEMORY;

	if (IPMI::Client::create(&m_rsClient, &rsCfg, NULL, rsMem) != 0) {
		m_rsClient = NULL;
		sce_paf_free(rsMem);
		return MSG_API_ERROR_IPMI;
	}

	SceUInt32 connectParam[4] = { 0, m_core->m_clientVersion, 0, 0 };
	int connectResult = 0;
	if (m_rsClient->connect(connectParam, sizeof(connectParam), &connectResult) != 0)
		return MSG_API_ERROR_IPMI;

	paf::thread::Thread::Start();
	return 0;
}

SceInt32 IpmiClient::HandleIpmiError(SceUInt32 methodId, IPMI::Client *client, SceInt32 err)
{
	if (client == m_mwClient && (err == IPMI_ERROR_TERMINATED || err == IPMI_ERROR_CANCELED)) {
		m_disconnected = true;
		DelayThread(16000);
		switch ((SceInt32)methodId) {
		case 14:
		case 15:
			return MSG_API_ERROR_SERVER_DISCONNECTED;
		default:
			return MSG_API_ERROR_IPMI;
		}
	}
	switch (err) {
	case IPMI_ERROR_NOT_CONNECTED:
		break;
	default:
		break;
	}
	return MSG_API_ERROR_IPMI;
}

SceInt32 IpmiClient::NotifyDbCorrupt()
{
	IntrusivePtr<MasterWorker> master = m_core->m_masterWorker;
	if (master) {
		IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_MASTER_DB_CORRUPT, 0, 0, 0));
		if (task)
			master->Enqueue(task);
	}
	return 0;
}

SceInt32 IpmiClient::SubmitAsync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
				 SceInt32 *outReqId)
{
	switch ((SceInt32)methodId) {
	case 25:
		return MSG_API_ERROR_INVALID_ARGUMENT;
	default:
		break;
	}

	IPMI::Client *client = ((SceInt32)methodId < 0x2000) ? m_mwClient : m_rsClient;
	if (client == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (client == m_mwClient && m_disconnected)
		return IPMI_ERROR_TERMINATED;

	IPMI::EventFlagInfo evf;
	sce_paf_memset(&evf, 0, sizeof(evf));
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
	switch ((SceInt32)methodId) {
	case 25:
		return MSG_API_ERROR_INVALID_ARGUMENT;
	default:
		break;
	}

	IPMI::Client *client = ((SceInt32)methodId < 0x2000) ? m_mwClient : m_rsClient;
	if (client == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (client == m_mwClient && m_disconnected)
		return MSG_API_ERROR_IPMI;

	SceUInt32 pattern = eventFlagMaskForMethod(methodId);
	SceUInt32 outPattern = 0;
	SceInt32 waitErr = client->waitEventFlag(0, pattern, 5, &outPattern, timeout);
	if (waitErr == SCE_KERNEL_ERROR_WAIT_TIMEOUT || waitErr == IPMI_ERROR_TIMEOUT)
		return MSG_API_ERROR_IPMI_WAIT_TIMEOUT;
	if (waitErr != 0)
		return MSG_API_ERROR_IPMI;

	SceInt32 methodResult = 0;
	SceSize actualOutSize = 0;
	SceInt32 tryErr = 0;
	for (unsigned int retry = 0; retry < 5; ++retry) {
		if (client == m_mwClient && m_disconnected)
			return HandleIpmiError(methodId, client, IPMI_ERROR_TERMINATED);

		tryErr = client->tryGetResult(*reqId, &methodResult, outBuf, &actualOutSize, outSize);
		if (tryErr != IPMI_ERROR_WOULD_BLOCK)
			break;
		DelayThread(16000);
	}
	if (tryErr != 0)
		return HandleIpmiError(methodId, client, tryErr);

	if (methodResult == MSG_API_ERROR_DB_CORRUPT)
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
		return MSG_API_ERROR_IPMI;
	m_wakeupSema.Signal();

	if (m_disconnected)
		return MSG_API_ERROR_IPMI;

	SceUInt32 callTimeout = 60000000;
	ScopedLock callLock(&m_callSema);
	SceInt32 reqId;
	SceInt32 ret = SubmitAsync(methodId, inBuf, inSize, &reqId);
	if (ret == 0) {
		for (;;) {
			ret = WaitAsyncResult(methodId, outBuf, outSize, &reqId, &callTimeout);
			if (ret != MSG_API_ERROR_IPMI_WAIT_TIMEOUT)
				break;
			callTimeout = 60000000;
		}
	}
	if (ret == MSG_API_ERROR_IPMI)
		ret = MSG_API_ERROR_IPMI_REQUEST_FAILED;
	return ret;
}

SceInt32 IpmiClient::InvokeAsync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
				 SceInt32 *outReqId)
{
	SceUInt wakeupTimeout = 5000000;
	if (m_wakeupSema.Wait(&wakeupTimeout) != 0)
		return MSG_API_ERROR_IPMI;
	m_wakeupSema.Signal();

	return SubmitAsync(methodId, inBuf, inSize, outReqId);
}

SceInt32 IpmiClient::FetchInitialPaths()
{
	if (m_disconnected)
		return MSG_API_ERROR_IPMI;

	SceInt32 ret;
	{
		SceUInt32 timeout = 60000000;
		ScopedLock lock(&m_callSema);
		SceInt32 reqId;
		ret = SubmitAsync(0, NULL, 0, &reqId);
		if (ret == 0) {
			for (;;) {
				ret = WaitAsyncResult(0, NULL, 0, &reqId, &timeout);
				if (ret != MSG_API_ERROR_IPMI_WAIT_TIMEOUT)
					break;
				timeout = 60000000;
			}
		}
		if (ret == MSG_API_ERROR_IPMI)
			ret = MSG_API_ERROR_IPMI_REQUEST_FAILED;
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
		return MSG_API_ERROR_IPMI;

	{
		SceUInt32 timeout = 60000000;
		ScopedLock lock(&m_callSema);
		SceInt32 reqId;
		ret = SubmitAsync(1, NULL, 0, &reqId);
		if (ret == 0) {
			for (;;) {
				ret = WaitAsyncResult(1, &reply, sizeof(reply), &reqId, &timeout);
				if (ret != MSG_API_ERROR_IPMI_WAIT_TIMEOUT)
					break;
				timeout = 60000000;
			}
		}
		if (ret == MSG_API_ERROR_IPMI)
			ret = MSG_API_ERROR_IPMI_REQUEST_FAILED;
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
		return MSG_API_ERROR_IPMI;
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
			cbData.eventType = TASK_NOTIFY_RESIDENT;
			cbData.result = 0;
			cbData.data = &payload;
			cbData.dataSize = sizeof(payload);
			m_core->InvokeCallback(&cbData);
		}
	}
}

void IpmiClient::EntryFunction()
{
	char msgBuf[256] = "";
	SceSize msgSize = 0;
	SceUInt32 timeout = 16000;
	bool lockedWakeup = true;

	while (!IsCanceled()) {
		msgSize = 0;
		timeout = 16000;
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
		param.flags = m_core->m_clientVersion;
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
