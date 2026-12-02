/*
 * SceComboPlay "SceDownload" IPMI client (0x81002CFC..0x8100316F):
 * singleton connection lifecycle and synchronous RPC wrappers for
 * GetProgress (0x12340009) and RequestDownload (0x12340012).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <ipmi/client.h>
#include "comboplay.h"

namespace {

enum {
	BGDL_ERR_INTERNAL           = (int)0x80103B00,
	BGDL_ERR_ALREADY_CONNECTED  = (int)0x80103B02,
	BGDL_ERR_NOT_CONNECTED      = (int)0x80103B04,
	BGDL_ERR_BAD_PARAM          = (int)0x80103B06,
	BGDL_ERR_OUT_OF_MEMORY      = (int)0x80103B07,
	BGDL_ERR_NOT_INITIALIZED    = (int)0x80103B08,
	BGDL_ERR_CONNECT_REJECTED   = (int)0x80103B21,
	BGDL_ERR_ALLOC_FAILED       = (int)0x80103B30,

	BGDL_IPMI_ERR_BUSY          = (int)0x8002050A,
	BGDL_IPMI_ERR_SERVER_RESULT = (int)0x80020581,
	BGDL_IPMI_ERR_REFUSED       = (int)0x80020583,

	BGDL_METHOD_GET_PROGRESS    = 0x12340009U,
	BGDL_METHOD_REQUEST_DL      = 0x12340012U
};

class BgdlIpmiSession {
public:
	BgdlIpmiSession() : m_ipmiClient(NULL), m_clientBuffer(NULL), m_scratchBuffer(NULL) {}

	__attribute__((noinline)) int Connect(const ComboPlayBgdlConnectParam *param);
	__attribute__((noinline)) int Disconnect();
	__attribute__((noinline)) int GetProgress(SceInt32 taskId, ComboPlayBgdlProgress *outProgress);
	__attribute__((noinline)) int RequestDownload(const ComboPlayBgdlRequest *req,
						      ComboPlayBgdlContentInfo *outInfo,
						      SceInt32 *outTaskId);

private:
	__attribute__((noinline)) static int InvokeGetProgress(IPMI::Client *client,
							       SceInt32 taskId,
							       ComboPlayBgdlProgress *outProgress);
	__attribute__((noinline)) static int InvokeRequestDownload(IPMI::Client *client,
								   const ComboPlayBgdlRequest *req,
								   ComboPlayBgdlContentInfo *outInfo,
								   SceInt32 *outTaskId);

	int m_slots[3];
	IPMI::Client *m_ipmiClient;
	SceUInt8 *m_clientBuffer;
	SceUInt8 *m_scratchBuffer;
};

BgdlIpmiSession *s_bgdlSession = NULL;
volatile SceUInt32 s_bgdlRefCount = 0;

/* 0x810030B4 */
int BgdlIpmiSession::InvokeGetProgress(IPMI::Client *client, SceInt32 taskId,
				       ComboPlayBgdlProgress *outProgress)
{
	int serverResult = 0;
	SceInt32 id = taskId;
	IPMI::DataInfo inInfo;
	inInfo.pData = &id;
	inInfo.dataSize = sizeof(id);

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outProgress;
	outInfo.bufferSize = sizeof(*outProgress);

	int ret = client->invokeSyncMethod(BGDL_METHOD_GET_PROGRESS, &inInfo, 1,
					   &serverResult, &outInfo, 1);
	return (ret == 0) ? serverResult : ret;
}

/* 0x8100310E */
int BgdlIpmiSession::InvokeRequestDownload(IPMI::Client *client, const ComboPlayBgdlRequest *req,
					   ComboPlayBgdlContentInfo *outInfo, SceInt32 *outTaskId)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = req;
	inInfo.dataSize = sizeof(*req);

	IPMI::BufferInfo outList[2];
	outList[0].pBuffer = outInfo;
	outList[0].bufferSize = sizeof(*outInfo);
	outList[1].pBuffer = outTaskId;
	outList[1].bufferSize = sizeof(*outTaskId);

	int ret = client->invokeSyncMethod(BGDL_METHOD_REQUEST_DL, &inInfo, 1,
					   &serverResult, outList, 2);
	return (ret == 0) ? serverResult : ret;
}

/* 0x81002EB0 */
int BgdlIpmiSession::Connect(const ComboPlayBgdlConnectParam *param)
{
	if (m_ipmiClient != NULL)
		return BGDL_ERR_ALREADY_CONNECTED;

	IPMI::Client::Config cfg;
	int mode = param->budgetMode;
	if (mode == 0)
		cfg.budget = 0;
	else if (mode == 1)
		cfg.budget = 1;
	else if (mode == 3)
		cfg.budget = 3;
	else
		cfg.budget = 2;

	sce_paf_strncpy(cfg.serviceName, "SceDownload", sizeof(cfg.serviceName));
	cfg.maxSyncCallInSize = 7680;
	cfg.maxSyncCallOutSize = 7680;

	SceSize bufSize = IPMI::Client::getBufferSize(&cfg);
	m_clientBuffer = new SceUInt8[bufSize];
	if (m_clientBuffer == NULL)
		return BGDL_ERR_ALLOC_FAILED;

	m_scratchBuffer = new SceUInt8[4096];
	if (m_scratchBuffer == NULL) {
		delete[] m_clientBuffer;
		return BGDL_ERR_ALLOC_FAILED;
	}

	int ret = IPMI::Client::create(&m_ipmiClient, &cfg, this, m_clientBuffer);
	if (ret != 0) {
		delete[] m_clientBuffer;
		delete[] m_scratchBuffer;
		return ret;
	}

	int serverResult = 0;
	ret = m_ipmiClient->connect(param, sizeof(*param), &serverResult);
	if (ret != 0) {
		int mapped = BGDL_ERR_INTERNAL;
		if (ret == BGDL_IPMI_ERR_REFUSED)
			mapped = BGDL_ERR_CONNECT_REJECTED;
		else if (ret == BGDL_IPMI_ERR_SERVER_RESULT)
			mapped = serverResult;

		m_ipmiClient->destroy();
		delete[] m_clientBuffer;
		delete[] m_scratchBuffer;
		return mapped;
	}

	m_slots[0] = -1;
	m_slots[1] = -1;
	m_slots[2] = -1;
	return 0;
}

/* 0x8100304E */
int BgdlIpmiSession::Disconnect()
{
	if (m_ipmiClient == NULL)
		return BGDL_ERR_NOT_CONNECTED;
	if (m_ipmiClient->disconnect() == BGDL_IPMI_ERR_BUSY)
		return BGDL_ERR_ALREADY_CONNECTED;

	m_ipmiClient->destroy();
	m_ipmiClient = NULL;
	delete[] m_clientBuffer;
	m_clientBuffer = NULL;
	delete[] m_scratchBuffer;
	m_scratchBuffer = NULL;
	return 0;
}

/* 0x8100309C */
int BgdlIpmiSession::GetProgress(SceInt32 taskId, ComboPlayBgdlProgress *outProgress)
{
	return InvokeGetProgress(m_ipmiClient, taskId, outProgress);
}

/* 0x810030A6 */
int BgdlIpmiSession::RequestDownload(const ComboPlayBgdlRequest *req,
				     ComboPlayBgdlContentInfo *outInfo, SceInt32 *outTaskId)
{
	return InvokeRequestDownload(m_ipmiClient, req, outInfo, outTaskId);
}

} /* namespace */

/* 0x81002CFC */
int ComboPlayBgdlInit(const ComboPlayBgdlConnectParam *param)
{
	if (param == NULL)
		return BGDL_ERR_BAD_PARAM;

	SceUInt32 prev = __sync_fetch_and_add(const_cast<SceUInt32 *>(&s_bgdlRefCount), 1U);
	if (prev != 0) {
		if (s_bgdlSession != NULL)
			return 0;
		__sync_lock_test_and_set(const_cast<SceUInt32 *>(&s_bgdlRefCount), 0U);
		return BGDL_ERR_INTERNAL;
	}

	s_bgdlSession = new BgdlIpmiSession();
	if (s_bgdlSession == NULL) {
		__sync_lock_test_and_set(const_cast<SceUInt32 *>(&s_bgdlRefCount), 0U);
		return BGDL_ERR_OUT_OF_MEMORY;
	}

	int ret = s_bgdlSession->Connect(param);
	if (ret != 0) {
		delete s_bgdlSession;
		s_bgdlSession = NULL;
		__sync_lock_test_and_set(const_cast<SceUInt32 *>(&s_bgdlRefCount), 0U);
	}
	return ret;
}

/* 0x81002DF4 */
int ComboPlayBgdlTerm()
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;

	__sync_fetch_and_sub(const_cast<SceUInt32 *>(&s_bgdlRefCount), 1U);
	if (s_bgdlRefCount != 0)
		return 0;

	int ret = s_bgdlSession->Disconnect();
	if (ret == 0) {
		delete s_bgdlSession;
		s_bgdlSession = NULL;
	}
	return ret;
}

/* 0x81002E5A */
int ComboPlayBgdlGetProgress(SceInt32 taskId, ComboPlayBgdlProgress *outProgress)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	return s_bgdlSession->GetProgress(taskId, outProgress);
}

/* 0x81002E7C */
int ComboPlayBgdlRequestDownload(const ComboPlayBgdlRequest *req,
				 ComboPlayBgdlContentInfo *outInfo, SceInt32 *outTaskId)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL || outInfo == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->RequestDownload(req, outInfo, outTaskId);
}
