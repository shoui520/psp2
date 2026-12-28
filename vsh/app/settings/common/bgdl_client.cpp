/*
 * SceSettings "SceDownload" (BGDL) IPMI client (0x8116f6fc..0x8117002c CEX).
 */
#include "bgdl_client.h"
#include <stddef.h>
#include <std/string.h>
#include <ipmi/client.h>
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
#include <sce_atomic.h>
#endif

namespace {

enum {
	BGDL_ERR_INTERNAL          = (int)0x80103B00,
	BGDL_ERR_ALREADY_CONNECTED = (int)0x80103B02,
	BGDL_ERR_NOT_CONNECTED     = (int)0x80103B04,
	BGDL_ERR_BAD_PARAM         = (int)0x80103B06,
	BGDL_ERR_OUT_OF_MEMORY     = (int)0x80103B07,
	BGDL_ERR_NOT_INITIALIZED   = (int)0x80103B08,
	BGDL_ERR_CONNECT_REJECTED  = (int)0x80103B21,
	BGDL_ERR_ALLOC_FAILED      = (int)0x80103B30,

	BGDL_IPMI_ERR_BUSY          = (int)0x8002050A,
	BGDL_IPMI_ERR_SERVER_RESULT = (int)0x80020581,
	BGDL_IPMI_ERR_REFUSED       = (int)0x80020583,

	BGDL_METHOD_REGISTER_TASK    = 0x12340001U,
	BGDL_METHOD_DELETE_TASK      = 0x12340002U,
	BGDL_METHOD_COMMIT_BATCH     = 0x12340007U,
	BGDL_METHOD_ROLLBACK_BATCH   = 0x12340008U,
	BGDL_METHOD_LIST_BY_STATE    = 0x1234000AU,
	BGDL_METHOD_LIST_BY_CATEGORY = 0x1234000BU,
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
	BGDL_METHOD_GET_TASK_DETAIL  = 0x1234000CU,
	BGDL_METHOD_ALLOC_PARAM_PATH = 0x1234000EU,
	BGDL_METHOD_REGISTER_PATCH   = 0x1234000FU,
	BGDL_METHOD_CHECK_FREE_SLOTS = 0x1234001FU,
	BGDL_METHOD_CHECK_PSM_TITLE  = 0x12340020U,
	BGDL_METHOD_CHECK_TITLE_EX   = 0x1234002CU,
#endif
	BGDL_METHOD_RESOLVE_URL      = 0x1234000DU,
	BGDL_METHOD_REQUEST_DL       = 0x12340012U,
	BGDL_METHOD_GET_SPACE_INFO   = 0x12340013U,
	BGDL_METHOD_CHECK_TITLE      = 0x1234002BU
};

class BgdlIpmiSession {
public:
	BgdlIpmiSession() : m_ipmiClient(NULL), m_clientBuffer(NULL), m_scratchBuffer(NULL) {}

	__attribute__((noinline)) int Connect(const BgdlConnectParam *param);
	__attribute__((noinline)) int Disconnect();
	__attribute__((noinline)) int RegisterTask(SceUInt32 type, const BgdlDownloadReq *req,
						   SceInt32 *outTaskId);
	__attribute__((noinline)) int DeleteTask(SceInt32 taskId);
	__attribute__((noinline)) int CommitBatch();
	__attribute__((noinline)) int RollbackBatch();
	__attribute__((noinline)) int ListTasksByState(SceUInt32 maxCount, SceInt32 state,
						       SceUInt32 *outCount,
						       BgdlTaskListItem *outItems);
	__attribute__((noinline)) int ListTasksByCategory(SceUInt32 category, SceUInt32 maxCount,
							  SceUInt32 *outCount,
							  BgdlTaskListItem *outItems);
	__attribute__((noinline)) int ResolveUrl(const BgdlUrlResolveReq *req,
						 const BgdlUrlResolveExtra *extra,
						 BgdlContentInfo *outInfo);
	__attribute__((noinline)) int RequestDownload(const BgdlDownloadReq *req,
						      BgdlContentInfo *outInfo,
						      SceInt32 *outTaskId);
	__attribute__((noinline)) int GetSpaceInfo(SceUInt32 type, void *outInfo);
	__attribute__((noinline)) int CheckTitle(const void *req, void *outInfo);
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
	__attribute__((noinline)) int GetTaskDetail(SceUInt32 type, SceInt32 taskId,
						    BgdlDownloadReq *outReq);
	__attribute__((noinline)) int AllocParamPath(const SceUInt32 *flagBits, char *outPath);
	__attribute__((noinline)) int RegisterPatchTask(const void *req, void *outResp);
	__attribute__((noinline)) int CheckFreeSlots(SceUInt32 *outVal);
	__attribute__((noinline)) int CheckPsmTitle(const void *req);
	__attribute__((noinline)) int CheckTitleEx(const void *req);
#endif

private:
	__attribute__((noinline)) static int InvokeRegisterTask(IPMI::Client *client,
								SceUInt32 type,
								const BgdlDownloadReq *req,
								SceInt32 *outTaskId);
	__attribute__((noinline)) static int InvokeDeleteTask(IPMI::Client *client,
							      SceInt32 taskId);
	__attribute__((noinline)) static int InvokeCommitBatch(IPMI::Client *client);
	__attribute__((noinline)) static int InvokeRollbackBatch(IPMI::Client *client);
	__attribute__((noinline)) static int InvokeListByState(IPMI::Client *client,
							       SceUInt32 maxCount,
							       SceInt32 state,
							       SceUInt32 *outCount,
							       BgdlTaskListItem *outItems);
	__attribute__((noinline)) static int InvokeListByCategory(IPMI::Client *client,
								  SceUInt32 category,
								  SceUInt32 maxCount,
								  SceUInt32 *outCount,
								  BgdlTaskListItem *outItems);
	__attribute__((noinline)) static int InvokeResolveUrl(IPMI::Client *client,
							      const BgdlUrlResolveReq *req,
							      const BgdlUrlResolveExtra *extra,
							      BgdlContentInfo *outInfo);
	__attribute__((noinline)) static int InvokeRequestDownload(IPMI::Client *client,
								   const BgdlDownloadReq *req,
								   BgdlContentInfo *outInfo,
								   SceInt32 *outTaskId);
	__attribute__((noinline)) static int InvokeGetSpaceInfo(IPMI::Client *client,
								SceUInt32 type, void *outInfo);
	__attribute__((noinline)) static int InvokeCheckTitle(IPMI::Client *client,
							      const void *req, void *outInfo);
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
	__attribute__((noinline)) static int InvokeGetTaskDetail(IPMI::Client *client,
								 SceUInt32 type, SceInt32 taskId,
								 BgdlDownloadReq *outReq);
	__attribute__((noinline)) static int InvokeAllocParamPath(IPMI::Client *client,
								  const SceUInt32 *flagBits,
								  char *outPath);
	__attribute__((noinline)) static int InvokeRegisterPatchTask(IPMI::Client *client,
								     const void *req,
								     void *outResp);
	__attribute__((noinline)) static int InvokeCheckFreeSlots(IPMI::Client *client,
								  SceUInt32 *outVal);
	__attribute__((noinline)) static int InvokeCheckPsmTitle(IPMI::Client *client,
								 const void *req);
	__attribute__((noinline)) static int InvokeCheckTitleEx(IPMI::Client *client,
								const void *req);
#endif

	int m_slots[3];
	IPMI::Client *m_ipmiClient;
	SceUInt8 *m_clientBuffer;
	SceUInt8 *m_scratchBuffer;
};

BgdlIpmiSession *s_bgdlSession = NULL;
volatile SceUInt32 s_bgdlRefCount = 0;

int BgdlIpmiSession::Connect(const BgdlConnectParam *param)
{
	if (m_ipmiClient != NULL)
		return BGDL_ERR_ALREADY_CONNECTED;

	IPMI::Client::Config cfg;
	switch (param->budgetMode) {
	case 0:
		cfg.budget = 0;
		break;
	case 1:
		cfg.budget = 1;
		break;
	case 3:
		cfg.budget = 3;
		break;
	default:
		cfg.budget = 2;
		break;
	}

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

	int serverErr = 0;
	ret = m_ipmiClient->connect(param, sizeof(*param), &serverErr);
	if (ret != 0) {
		int mapped = BGDL_ERR_INTERNAL;
		switch (ret) {
		case BGDL_IPMI_ERR_SERVER_RESULT:
			mapped = serverErr;
			break;
		case BGDL_IPMI_ERR_REFUSED:
			mapped = BGDL_ERR_CONNECT_REJECTED;
			break;
		default:
			break;
		}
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

int BgdlIpmiSession::RegisterTask(SceUInt32 type, const BgdlDownloadReq *req, SceInt32 *outTaskId)
{
	return InvokeRegisterTask(m_ipmiClient, type, req, outTaskId);
}

int BgdlIpmiSession::DeleteTask(SceInt32 taskId)
{
	return InvokeDeleteTask(m_ipmiClient, taskId);
}

int BgdlIpmiSession::CommitBatch()
{
	return InvokeCommitBatch(m_ipmiClient);
}

int BgdlIpmiSession::RollbackBatch()
{
	return InvokeRollbackBatch(m_ipmiClient);
}

int BgdlIpmiSession::ListTasksByState(SceUInt32 maxCount, SceInt32 state, SceUInt32 *outCount,
				      BgdlTaskListItem *outItems)
{
	return InvokeListByState(m_ipmiClient, maxCount, state, outCount, outItems);
}

int BgdlIpmiSession::ListTasksByCategory(SceUInt32 category, SceUInt32 maxCount,
					 SceUInt32 *outCount, BgdlTaskListItem *outItems)
{
	return InvokeListByCategory(m_ipmiClient, category, maxCount, outCount, outItems);
}

int BgdlIpmiSession::ResolveUrl(const BgdlUrlResolveReq *req, const BgdlUrlResolveExtra *extra,
				BgdlContentInfo *outInfo)
{
	return InvokeResolveUrl(m_ipmiClient, req, extra, outInfo);
}

int BgdlIpmiSession::RequestDownload(const BgdlDownloadReq *req, BgdlContentInfo *outInfo,
				     SceInt32 *outTaskId)
{
	return InvokeRequestDownload(m_ipmiClient, req, outInfo, outTaskId);
}

int BgdlIpmiSession::GetSpaceInfo(SceUInt32 type, void *outInfo)
{
	return InvokeGetSpaceInfo(m_ipmiClient, type, outInfo);
}

int BgdlIpmiSession::CheckTitle(const void *req, void *outInfo)
{
	return InvokeCheckTitle(m_ipmiClient, req, outInfo);
}

#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
int BgdlIpmiSession::GetTaskDetail(SceUInt32 type, SceInt32 taskId, BgdlDownloadReq *outReq)
{
	return InvokeGetTaskDetail(m_ipmiClient, type, taskId, outReq);
}

int BgdlIpmiSession::InvokeGetTaskDetail(IPMI::Client *client, SceUInt32 type, SceInt32 taskId,
					 BgdlDownloadReq *outReq)
{
	int serverResult = 0;
	SceUInt32 args[2];
	args[0] = type;
	args[1] = static_cast<SceUInt32>(taskId);

	IPMI::DataInfo inInfo;
	inInfo.pData = args;
	inInfo.dataSize = sizeof(args);

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outReq;
	outInfo.bufferSize = sizeof(*outReq);

	int ret = client->invokeSyncMethod(BGDL_METHOD_GET_TASK_DETAIL, &inInfo, 1, &serverResult,
					   &outInfo, 1);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::AllocParamPath(const SceUInt32 *flagBits, char *outPath)
{
	return InvokeAllocParamPath(m_ipmiClient, flagBits, outPath);
}

int BgdlIpmiSession::InvokeAllocParamPath(IPMI::Client *client, const SceUInt32 *flagBits,
					  char *outPath)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = flagBits;
	inInfo.dataSize = sizeof(*flagBits);

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outPath;
	outInfo.bufferSize = 256;

	int ret = client->invokeSyncMethod(BGDL_METHOD_ALLOC_PARAM_PATH, &inInfo, 1,
					   &serverResult, &outInfo, 1);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::RegisterPatchTask(const void *req, void *outResp)
{
	return InvokeRegisterPatchTask(m_ipmiClient, req, outResp);
}

int BgdlIpmiSession::InvokeRegisterPatchTask(IPMI::Client *client, const void *req, void *outResp)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = req;
	inInfo.dataSize = 0x380;

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outResp;
	outInfo.bufferSize = 0x10;

	int ret = client->invokeSyncMethod(BGDL_METHOD_REGISTER_PATCH, &inInfo, 1,
					   &serverResult, &outInfo, 1);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::CheckFreeSlots(SceUInt32 *outVal)
{
	return InvokeCheckFreeSlots(m_ipmiClient, outVal);
}

int BgdlIpmiSession::InvokeCheckFreeSlots(IPMI::Client *client, SceUInt32 *outVal)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = outVal;
	inInfo.dataSize = sizeof(*outVal);

	int ret = client->invokeSyncMethod(BGDL_METHOD_CHECK_FREE_SLOTS, &inInfo, 1, &serverResult,
					   NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::CheckPsmTitle(const void *req)
{
	return InvokeCheckPsmTitle(m_ipmiClient, req);
}

int BgdlIpmiSession::InvokeCheckPsmTitle(IPMI::Client *client, const void *req)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = req;
	inInfo.dataSize = 0x38;

	int ret = client->invokeSyncMethod(BGDL_METHOD_CHECK_PSM_TITLE, &inInfo, 1, &serverResult,
					   NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::CheckTitleEx(const void *req)
{
	return InvokeCheckTitleEx(m_ipmiClient, req);
}

int BgdlIpmiSession::InvokeCheckTitleEx(IPMI::Client *client, const void *req)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = req;
	inInfo.dataSize = 0x250;

	int ret = client->invokeSyncMethod(BGDL_METHOD_CHECK_TITLE_EX, &inInfo, 1, &serverResult,
					   NULL, 0);
	return (ret == 0) ? serverResult : ret;
}
#endif

int BgdlIpmiSession::InvokeRegisterTask(IPMI::Client *client, SceUInt32 type,
					const BgdlDownloadReq *req, SceInt32 *outTaskId)
{
	int serverResult = 0;
	SceUInt32 typeVal = type;
	IPMI::DataInfo inList[2];
	inList[0].pData = &typeVal;
	inList[0].dataSize = sizeof(typeVal);
	inList[1].pData = req;
	inList[1].dataSize = sizeof(*req);

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outTaskId;
	outInfo.bufferSize = sizeof(*outTaskId);

	int ret = client->invokeSyncMethod(BGDL_METHOD_REGISTER_TASK, inList, 2,
					   &serverResult, &outInfo, 1);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeDeleteTask(IPMI::Client *client, SceInt32 taskId)
{
	int serverResult = 0;
	SceInt32 id = taskId;
	IPMI::DataInfo inInfo;
	inInfo.pData = &id;
	inInfo.dataSize = sizeof(id);

	int ret = client->invokeSyncMethod(BGDL_METHOD_DELETE_TASK, &inInfo, 1,
					   &serverResult, NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeCommitBatch(IPMI::Client *client)
{
	int serverResult = 0;
	int ret = client->invokeSyncMethod(BGDL_METHOD_COMMIT_BATCH, NULL, 0,
					   &serverResult, NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeRollbackBatch(IPMI::Client *client)
{
	int serverResult = 0;
	int ret = client->invokeSyncMethod(BGDL_METHOD_ROLLBACK_BATCH, NULL, 0,
					   &serverResult, NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeListByState(IPMI::Client *client, SceUInt32 maxCount, SceInt32 state,
				       SceUInt32 *outCount, BgdlTaskListItem *outItems)
{
	int serverResult = 0;
	SceUInt32 args[2];
	args[0] = maxCount;
	args[1] = (SceUInt32)state;

	IPMI::DataInfo inInfo;
	inInfo.pData = args;
	inInfo.dataSize = sizeof(args);

	IPMI::BufferInfo outList[2];
	outList[0].pBuffer = outCount;
	outList[0].bufferSize = sizeof(*outCount);
	outList[1].pBuffer = outItems;
	outList[1].bufferSize = maxCount * sizeof(*outItems);

	int ret = client->invokeSyncMethod(BGDL_METHOD_LIST_BY_STATE, &inInfo, 1,
					   &serverResult, outList, 2);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeListByCategory(IPMI::Client *client, SceUInt32 category,
					  SceUInt32 maxCount, SceUInt32 *outCount,
					  BgdlTaskListItem *outItems)
{
	int serverResult = 0;
	SceUInt32 args[2];
	args[0] = category;
	args[1] = maxCount;

	IPMI::DataInfo inInfo;
	inInfo.pData = args;
	inInfo.dataSize = sizeof(args);

	IPMI::BufferInfo outList[2];
	outList[0].pBuffer = outCount;
	outList[0].bufferSize = sizeof(*outCount);
	outList[1].pBuffer = outItems;
	outList[1].bufferSize = maxCount * sizeof(*outItems);

	int ret = client->invokeSyncMethod(BGDL_METHOD_LIST_BY_CATEGORY, &inInfo, 1,
					   &serverResult, outList, 2);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeResolveUrl(IPMI::Client *client, const BgdlUrlResolveReq *req,
				      const BgdlUrlResolveExtra *extra, BgdlContentInfo *outInfo)
{
	int serverResult = 0;
	IPMI::DataInfo inList[2];
	inList[0].pData = req;
	inList[0].dataSize = sizeof(*req);
	inList[1].pData = extra;
	inList[1].dataSize = sizeof(*extra);

	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outInfo;
	outBuf.bufferSize = sizeof(*outInfo);

	int ret = client->invokeSyncMethod(BGDL_METHOD_RESOLVE_URL, inList, 2,
					   &serverResult, &outBuf, 1);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeRequestDownload(IPMI::Client *client, const BgdlDownloadReq *req,
					   BgdlContentInfo *outInfo, SceInt32 *outTaskId)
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

int BgdlIpmiSession::InvokeGetSpaceInfo(IPMI::Client *client, SceUInt32 type, void *outInfo)
{
	int serverResult = 0;
	SceUInt32 typeVal = type;
	IPMI::DataInfo inInfo;
	inInfo.pData = &typeVal;
	inInfo.dataSize = sizeof(typeVal);

	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outInfo;
	outBuf.bufferSize = 0x120;

	int ret = client->invokeSyncMethod(BGDL_METHOD_GET_SPACE_INFO, &inInfo, 1,
					   &serverResult, &outBuf, 1);
	return (ret == 0) ? serverResult : ret;
}

int BgdlIpmiSession::InvokeCheckTitle(IPMI::Client *client, const void *req, void *outInfo)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = req;
	inInfo.dataSize = 0x40;

	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outInfo;
	outBuf.bufferSize = 0x28;

	int ret = client->invokeSyncMethod(BGDL_METHOD_CHECK_TITLE, &inInfo, 1,
					   &serverResult, &outBuf, 1);
	return (ret == 0) ? serverResult : ret;
}

} /* namespace */

int bgdlClientInit(const BgdlConnectParam *param)
{
	if (param == NULL)
		return BGDL_ERR_BAD_PARAM;

#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
	SceUInt32 prev = static_cast<SceUInt32>(
		sceAtomicIncrement32AcqRel(reinterpret_cast<volatile int32_t *>(
			const_cast<SceUInt32 *>(&s_bgdlRefCount))));
#else
	SceUInt32 prev = __sync_fetch_and_add(const_cast<SceUInt32 *>(&s_bgdlRefCount), 1U);
#endif
	if (prev != 0) {
		if (s_bgdlSession != NULL)
			return 0;
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
		sceAtomicExchange32AcqRel(reinterpret_cast<volatile int32_t *>(
			const_cast<SceUInt32 *>(&s_bgdlRefCount)), 0);
#else
		__sync_lock_test_and_set(const_cast<SceUInt32 *>(&s_bgdlRefCount), 0U);
#endif
		return BGDL_ERR_INTERNAL;
	}

	s_bgdlSession = new BgdlIpmiSession();
	if (s_bgdlSession == NULL) {
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
		sceAtomicExchange32AcqRel(reinterpret_cast<volatile int32_t *>(
			const_cast<SceUInt32 *>(&s_bgdlRefCount)), 0);
#else
		__sync_lock_test_and_set(const_cast<SceUInt32 *>(&s_bgdlRefCount), 0U);
#endif
		return BGDL_ERR_OUT_OF_MEMORY;
	}

	int ret = s_bgdlSession->Connect(param);
	if (ret != 0) {
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
		if (s_bgdlSession != NULL)
			delete s_bgdlSession;
#else
		delete s_bgdlSession;
#endif
		s_bgdlSession = NULL;
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
		sceAtomicExchange32AcqRel(reinterpret_cast<volatile int32_t *>(
			const_cast<SceUInt32 *>(&s_bgdlRefCount)), 0);
#else
		__sync_lock_test_and_set(const_cast<SceUInt32 *>(&s_bgdlRefCount), 0U);
#endif
	}
	return ret;
}

int bgdlClientTerm(void)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;

#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
	sceAtomicDecrement32AcqRel(reinterpret_cast<volatile int32_t *>(
		const_cast<SceUInt32 *>(&s_bgdlRefCount)));
#else
	__sync_fetch_and_sub(const_cast<SceUInt32 *>(&s_bgdlRefCount), 1U);
#endif
	if (s_bgdlRefCount != 0)
		return 0;

	int ret = s_bgdlSession->Disconnect();
	if (ret == 0) {
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
		if (s_bgdlSession != NULL)
			delete s_bgdlSession;
#else
		delete s_bgdlSession;
#endif
		s_bgdlSession = NULL;
	}
	return ret;
}

int bgdlClientRegisterTask(SceUInt32 type, const BgdlDownloadReq *req, SceInt32 *outTaskId)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->RegisterTask(type, req, outTaskId);
}

int bgdlClientDeleteTask(SceInt32 taskId)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	return s_bgdlSession->DeleteTask(taskId);
}

int bgdlClientCommitBatch(void)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	return s_bgdlSession->CommitBatch();
}

int bgdlClientRollbackBatch(void)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	return s_bgdlSession->RollbackBatch();
}

int bgdlClientListTasksByState(SceUInt32 maxCount, SceInt32 state, SceUInt32 *outCount,
			       BgdlTaskListItem *outItems)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (outCount == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->ListTasksByState(maxCount, state, outCount, outItems);
}

int bgdlClientListTasksByCategory(SceUInt32 category, SceUInt32 maxCount, SceUInt32 *outCount,
				  BgdlTaskListItem *outItems)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (outCount == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->ListTasksByCategory(category, maxCount, outCount, outItems);
}

int bgdlClientResolveUrl(const BgdlUrlResolveReq *req, const BgdlUrlResolveExtra *extra,
			 BgdlContentInfo *outInfo)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL || outInfo == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->ResolveUrl(req, extra, outInfo);
}

int bgdlClientRequestDownload(const BgdlDownloadReq *req, BgdlContentInfo *outInfo,
			      SceInt32 *outTaskId)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL || outInfo == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->RequestDownload(req, outInfo, outTaskId);
}

int bgdlClientGetSpaceInfo(SceUInt32 type, void *outInfo)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (outInfo == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->GetSpaceInfo(type, outInfo);
}

int bgdlClientCheckTitle(const void *req, void *outInfo)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL || outInfo == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->CheckTitle(req, outInfo);
}

#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
int bgdlClientGetTaskDetail(SceUInt32 type, SceInt32 taskId, BgdlDownloadReq *outReq)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (outReq == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->GetTaskDetail(type, taskId, outReq);
}

int bgdlClientAllocParamPath(const SceUInt32 *flagBits, char *outPath)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (flagBits == NULL || outPath == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->AllocParamPath(flagBits, outPath);
}

int bgdlClientRegisterPatchTask(const void *req, void *outResp)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL || outResp == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->RegisterPatchTask(req, outResp);
}

int bgdlClientCheckFreeSlots(SceUInt32 *outVal)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	return s_bgdlSession->CheckFreeSlots(outVal);
}

int bgdlClientCheckPsmTitle(const void *req)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->CheckPsmTitle(req);
}

int bgdlClientCheckTitleEx(const void *req)
{
	if (s_bgdlSession == NULL)
		return BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL)
		return BGDL_ERR_BAD_PARAM;
	return s_bgdlSession->CheckTitleEx(req);
}
#endif
