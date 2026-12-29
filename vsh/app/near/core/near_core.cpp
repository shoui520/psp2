/*
 * NearCore public facade shared by SceNearAutoCheckin (NPXS10025) and
 * SceNear (NPXS10000).
 * Reimplemented from NPXS10025 0x8100d0ba..0x8100d1b6 and 0x81011b64..0x81012690.
 */
#include "near_core_internal.h"
#include "near_gift_server_api.h"
#include "near_lists_mgr.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/src/playlog/playlog_service_ipc_client.h>
#include "../auto_location/location_recorder.h"
#include "../near_common/near_common.h"
#include "../near_common/near_db_manager.h"
#include "../near_common/near_debug_flags.h"

using namespace near_common;

NearCore *NearCore::s_instance = NULL;

/* 0x8102dab2 */
void nearRecordCheckinFailure(bool isAuto)
{
	(void)isAuto;
}

/* 0x8100d0ba */
NearCore *NearCore::GetInstance()
{
	if (s_instance == NULL)
		s_instance = new NearCore();
	return s_instance;
}

NearCore::NearCore()
	: m_initialized(false)
	, m_opHandler(NULL)
	, m_checkinService(NULL)
	, m_dbMgr(NULL)
	, m_titleMgr(NULL)
	, m_activeSession(NULL)
	, m_giftDownloader(NULL)
	, m_busy(false)
	, m_workBuffer(NULL)
	, m_titleFilter(NULL)
{
}

/* 0x8100d106 */
NearCore::~NearCore()
{
	nearTermAuxSubsystems();

	if (m_opHandler != NULL) {
		delete static_cast<NearOpHandler *>(m_opHandler);
		m_opHandler = NULL;
	}
	if (m_checkinService != NULL) {
		delete static_cast<NearOpBase *>(m_checkinService);
		m_checkinService = NULL;
	}
	if (m_dbMgr != NULL) {
		m_dbMgr->Finalize();
		delete m_dbMgr;
		m_dbMgr = NULL;
	}
	if (m_titleMgr != NULL) {
		static_cast<NearTitleIdList *>(m_titleMgr)->Finalize();
		m_titleMgr = NULL;
	}
	m_activeSession = NULL;
	if (m_giftDownloader != NULL) {
		delete static_cast<NearOpBase *>(m_giftDownloader);
		m_giftDownloader = NULL;
	}
	if (m_workBuffer != NULL) {
		sce_paf_free(m_workBuffer);
		m_workBuffer = NULL;
	}
	if (m_titleFilter != NULL) {
		delete static_cast<NearTitleFilter *>(m_titleFilter);
		m_titleFilter = NULL;
	}
	s_instance = NULL;
}

/* 0x81011b64 */
int NearCore::Initialize(const NearCoreInitParam *param)
{
	if (m_initialized)
		return 0;
	if (param == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	m_dbMgr = NearDbManager::GetInstance();
	if (m_dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	SceUInt32 dbTimeout = 0;
	nearBuildDbInitParams(&dbTimeout);
	int ret = m_dbMgr->Initialize(reinterpret_cast<const NearDbInitParam *>(&dbTimeout));
	if (ret != 0)
		return ret;

	DebugFlags flags;
	debugFlagsCopy(DebugFlags::GetInstance(), &flags);
	if (flags.dummyDatabase) {
		ret = nearInitDummyGiftDataDb();
		if (ret != 0)
			return ret;
	}

	void *locProvider = nearGetGiftServerApi(debugFlagsGetDummyLocation());
	m_giftDownloader = nearCreateGiftDownloader(locProvider, m_dbMgr);
	if (m_giftDownloader == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	NearOpHandler *opHandler = NearOpHandler::GetInstance();
	m_opHandler = opHandler;
	if (opHandler == NULL)
		return NEAR_CORE_ERR_FAILED;

	NearOpHandlerInitParam opParam;
	sce_paf_memset(&opParam, 0, sizeof(opParam));
	opParam.dbMgr = m_dbMgr;
	opParam.giftDownloader = m_giftDownloader;
	ret = opHandler->Initialize(&opParam);
	if (ret != 0)
		return ret;

	void *serverApi = nearGetServerApi(debugFlagsGetDummyServer());
	m_checkinService = nearCreateCheckinService(serverApi, m_dbMgr, m_giftDownloader);
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_FAILED;

	m_titleMgr = nearGetTitleIdListInstance();
	if (m_titleMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	NearDbManager *titleDbParam = m_dbMgr;
	ret = static_cast<NearTitleIdList *>(m_titleMgr)->Initialize(titleDbParam);
	if (ret != 0)
		return ret;

	SceUInt8 cacheParam = 0;
	m_activeSession = NearCoreNpListManager::GetInstance();
	if (m_activeSession == NULL)
		return NEAR_CORE_ERR_FAILED;

	ret = static_cast<NearCoreNpListManager *>(m_activeSession)->Initialize(&cacheParam);
	if (ret != 0)
		return ret;

	ret = nearInitAuxSubsystems();
	if (ret != 0)
		return ret;

	m_titleFilter = NearTitleFilter::GetInstance();
	if (m_titleFilter == NULL)
		return NEAR_CORE_ERR_FAILED;

	ret = static_cast<NearTitleFilter *>(m_titleFilter)->Initialize(NULL);
	if (ret != 0)
		return ret;

	if (debugFlagsGetDebugMode())
		nearRunDebugGiftImport(this);
	if (debugFlagsGetDebugMode())
		nearRunDebugDbSeed(this);
	if (debugFlagsGetDebugMode())
		nearRunDebugStatusSeed(this);

	m_initialized = true;
	return 0;
}

/* 0x81011d54 */
int NearCore::OpenLocationSession(void **outSession)
{
	if (m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearLocationRecorder *rec = new NearLocationRecorder();
	*outSession = rec;
	if (rec == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	NearLocationRecorderInitParam param;
	param.dbPath = m_dbMgr->GetDbPath();
	param.tableName = nearGetTableName(1);
	param.mode = 1;

	int ret = rec->Initialize(&param);
	if (ret != 0) {
		delete rec;
		*outSession = NULL;
	}
	return ret;
}

/* 0x81011e80 */
int NearCore::CloseLocationSession(void **session)
{
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearLocationRecorder *rec = static_cast<NearLocationRecorder *>(*session);
	int ret = rec->Finalize();
	delete rec;
	*session = NULL;
	return ret;
}

/* 0x81011eb0 */
int NearCore::AcquireLocation(void **session, const NearLocationQuery *query)
{
	if (*session == NULL || query == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearLocationRecorder *rec = static_cast<NearLocationRecorder *>(*session);
	bool useDebug = !debugFlagsGetDebugMode();
	int maxAgeMin = query->useBackground ? 1440 : 60;
	return rec->MeasureAndRecord(query->useBackground, query->timeoutSec,
				     useDebug, 1800.0, maxAgeMin, NULL);
}

/* 0x81011f18 */
int NearCore::CancelLocation(void **session)
{
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearLocationRecorder *>(*session)->Cancel();
}

/* 0x81011f30 */
int NearCore::OpenCheckinSession(void **outSession)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearCheckinSession *session = new NearCheckinSession();
	*outSession = session;
	if (session == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	int ret = nearOpenCheckinOp(m_checkinService, session, true);
	if (ret != 0) {
		delete session;
		*outSession = NULL;
	}
	return ret;
}

/* 0x81012016 */
int NearCore::CloseCheckinSession(void **session)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int ret = nearCloseCheckinOp(m_checkinService, *session);
	delete static_cast<NearCheckinSession *>(*session);
	*session = NULL;
	return ret;
}

/* 0x810120ca */
int NearCore::ExecuteCheckin(void **session, const NearCheckinRequest *req)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL || req == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearCheckinService *>(m_checkinService)->ExecuteCheckin(
		static_cast<NearCheckinSession *>(*session), req);
}

/* 0x810120fa */
int NearCore::CancelCheckin(void **session)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return nearCancelCheckinOp(m_checkinService, *session);
}

/* 0x8101211e */
int NearCore::OpenDiscoverSession(void **outSession)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearCheckinSession *session = new NearCheckinSession();
	*outSession = session;
	if (session == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	int ret = nearOpenCheckinOp(m_checkinService, session, false);
	if (ret != 0) {
		delete session;
		*outSession = NULL;
	}
	return ret;
}

/* 0x81012204 */
int NearCore::CloseDiscoverSession(void **session)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int ret = nearCloseCheckinOp(m_checkinService, *session);
	delete static_cast<NearCheckinSession *>(*session);
	*session = NULL;
	return ret;
}

/* 0x810122b8 */
int NearCore::ExecuteDiscover(void **session, NearDiscoverRequest *req)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL || req == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearCheckinService *>(m_checkinService)->ExecuteDiscover(
		static_cast<NearCheckinSession *>(*session), req);
}

/* 0x810122e8 */
int NearCore::CancelDiscover(void **session)
{
	if (m_checkinService == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return nearCancelCheckinOp(m_checkinService, *session);
}

/* 0x8101230c */
int NearCore::OpenPlaylogSession(void **outSession)
{
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearOpHandler *>(m_opHandler)->OpenPlaylogSession(outSession);
}

/* 0x81012322 */
int NearCore::ClosePlaylogSession(void **session)
{
	void *op = *session;
	if (op == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	*session = NULL;

	int state = static_cast<NearQueryOpBase *>(op)->GetCount();
	if (state == 1)
		return static_cast<NearOpHandler *>(m_opHandler)->ClosePlaylogSession(op);
	if (state == 2)
		return 0;

	delete static_cast<NearQueryOpBase *>(op);
	return 0;
}

/* 0x81012368 */
int NearCore::ExecutePlaylogQuery(void *session, NearPlaylogQuery *query)
{
	if (session == NULL || query == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if ((unsigned int)query->queryType > 0x1Bu)
		return NEAR_CORE_ERR_UNSUPPORTED;
	return static_cast<NearOpHandler *>(m_opHandler)->ExecutePlaylogQuery(session, query);
}

/* 0x810123b0 */
int NearCore::GetPlaylogResult(void *session, int index, NearPlaylogTitleEntry *outEntry)
{
	if (session == NULL || outEntry == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (static_cast<NearQueryOpBase *>(session)->GetCount() != 1)
		return NEAR_CORE_ERR_UNSUPPORTED;
	return static_cast<NearOpHandler *>(m_opHandler)->GetPlaylogResult(session, index, outEntry);
}

/* 0x810123ee */
int NearCore::CancelPlaylog(void *session)
{
	if (session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (static_cast<NearQueryOpBase *>(session)->GetCount() != 1)
		return NEAR_CORE_ERR_UNSUPPORTED;
	return static_cast<NearOpHandler *>(m_opHandler)->CancelPlaylog(session);
}

/* 0x81012422 */
int NearCore::OpenStatusSession(void **outSession)
{
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearOpHandler *>(m_opHandler)->OpenStatusSession(outSession);
}

/* 0x81012438 */
int NearCore::CloseStatusSession(void **session)
{
	void *op = *session;
	if (op == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	*session = NULL;

	int state = static_cast<NearStatusOpBase *>(op)->m_errorCode;
	if (state == 1)
		return static_cast<NearOpHandler *>(m_opHandler)->CloseStatusSession(op);
	if (state == 2)
		return 0;

	delete static_cast<NearStatusOpBase *>(op);
	return 0;
}

/* 0x8101247c */
int NearCore::ExecuteStatusUpdate(void *session, const NearUpdateStatusRequest *req)
{
	if (session == NULL || req == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (req->version == 1)
		return static_cast<NearOpHandler *>(m_opHandler)->ExecuteStatusUpdate(session, req);
	return 0;
}

/* 0x810124a0 */
int NearCore::CancelStatusUpdate(void *session)
{
	(void)session;
	return 0;
}

/* 0x810124a6 */
int NearCore::OpenGiftDownloadSession(void **outSession)
{
	if (m_giftDownloader == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	void *session = nearCreateGiftSessionObj();
	*outSession = session;
	if (session == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	int ret = nearOpenGiftSession(m_giftDownloader, session, true);
	if (ret != 0) {
		delete static_cast<NearGiftSession *>(session);
		*outSession = NULL;
	}
	return ret;
}

/* 0x8101251c */
int NearCore::CloseGiftDownloadSession(void **session)
{
	if (m_giftDownloader == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int ret = nearCloseGiftSession(m_giftDownloader, *session);
	delete static_cast<NearGiftSession *>(*session);
	*session = NULL;
	return ret;
}

/* 0x81012562 */
int NearCore::DownloadGift(void **session, const NearGiftDownloadParam &param)
{
	if (m_giftDownloader == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return nearStartGiftDownload(m_giftDownloader, *session, param);
}

/* 0x81012598 */
int NearCore::GetGiftDownloadProgress(void **session, NearGiftDownloadProgress *outProgress)
{
	if (m_giftDownloader == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL || outProgress == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearGiftDownloadProgress progress = { 0, 0 };
	int ret = nearGetGiftProgress(m_giftDownloader, *session, &progress);
	if (ret == 0)
		*outProgress = progress;
	return ret;
}

/* 0x81012606 */
int NearCore::CancelGiftDownload(void **session)
{
	if (m_giftDownloader == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (*session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return nearCancelGiftSession(m_giftDownloader, *session);
}

/* 0x8101262a */
int NearCore::GetActiveNpTitleCount(int windowDays, int *outCount)
{
	if (outCount == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	SceUInt32 count = 5;
	PlaylogTitleId titles[count];
	int ret = near_common::getRecentApps(&count, windowDays, titles);
	if (ret == 0)
		*outCount = (int)count;
	return ret;
}
