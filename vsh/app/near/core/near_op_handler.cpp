/*
 * NearOpHandler: singleton factory and dispatch facade for playlog query
 * and status update operations.
 * Reimplemented from NPXS10025 0x8101276a..0x81012968.
 */
#include "geo_data_search_op.h"
#include "near_server_api.h"

#include "../near_common/near_debug_flags.h"

using namespace near_common;

NearOpHandler *NearOpHandler::s_instance = NULL;

/* 0x8101276a */
NearOpHandler *NearOpHandler::GetInstance()
{
	if (s_instance == NULL)
		s_instance = new NearOpHandler();
	return s_instance;
}

NearOpHandler::NearOpHandler()
	: m_dbMgr(NULL)
	, m_serverApi(NULL)
	, m_titleMgr(NULL)
{
}

/* 0x8101279a */
NearOpHandler::~NearOpHandler()
{
	s_instance = NULL;
	if (m_serverApi != NULL)
		static_cast<NearServerApi *>(m_serverApi)->Initialize();
}

/* 0x810127ba */
int NearOpHandler::Initialize(const NearOpHandlerInitParam *param)
{
	if (param == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	m_dbMgr = param->dbMgr;
	if (m_dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	m_serverApi = nearGetServerApi(debugFlagsGetDummyServer());
	if (m_serverApi == NULL)
		return NEAR_CORE_ERR_FAILED;

	m_titleMgr = nearGetTitleIdListInstance();
	if (m_titleMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	m_giftDownloader = param->giftDownloader;
	if (m_giftDownloader == NULL)
		return NEAR_CORE_ERR_FAILED;

	return 0;
}

/* 0x8101281c */
int NearOpHandler::OpenPlaylogSession(void **outSession)
{
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	GeoDataSearchOpHandler *op = new GeoDataSearchOpHandler();
	if (op == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	int ret = op->Init(m_dbMgr, m_serverApi);
	if (ret != 0) {
		delete op;
		*outSession = NULL;
		return ret;
	}
	*outSession = op;
	return 0;
}

/* 0x81012876 */
int NearOpHandler::ClosePlaylogSession(void *session)
{
	if (session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	delete static_cast<NearQueryOpBase *>(session);
	return 0;
}

/* 0x81012890 */
int NearOpHandler::ExecutePlaylogQuery(void *session, NearPlaylogQuery *query)
{
	if (session == NULL || query == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearQueryOpBase *>(session)->Execute(query);
}

/* 0x810128ac */
int NearOpHandler::GetPlaylogResult(void *session, int index, NearPlaylogTitleEntry *outEntry)
{
	if (session == NULL || outEntry == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearQueryOpBase *>(session)->GetEntry((unsigned int)index, outEntry);
}

/* 0x810128ca */
int NearOpHandler::CancelPlaylog(void *session)
{
	return static_cast<NearQueryOpBase *>(session)->StartQuery(NULL);
}

/* 0x810128d8 */
int NearOpHandler::OpenStatusSession(void **outSession)
{
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearStatusOpBase *op = nearCreateStatusUpdateOp();
	if (op == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	int ret = nearInitStatusUpdateOp(op, m_dbMgr, m_serverApi, m_giftDownloader);
	if (ret != 0) {
		delete op;
		*outSession = NULL;
		return ret;
	}
	*outSession = op;
	return 0;
}

/* 0x81012932 */
int NearOpHandler::CloseStatusSession(void *session)
{
	if (session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	delete static_cast<NearStatusOpBase *>(session);
	return 0;
}

/* 0x8101294c */
int NearOpHandler::ExecuteStatusUpdate(void *session, const NearUpdateStatusRequest *req)
{
	if (session == NULL || req == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearStatusOpBase *>(session)->ExecuteStatus(req);
}
