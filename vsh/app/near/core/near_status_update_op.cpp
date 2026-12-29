/*
 * NearStatusUpdateOpHandler: updates tbl_status counters, syncs friend lists,
 * and triggers gift discovery/post-location checks.
 * Reimplemented from NPXS10025 W13 (0x8101b3d0..0x8101ceb8).
 */
#include "near_core_internal.h"
#include "near_lists_mgr.h"
#include "near_server_api.h"

#include <std/list>
#include <std/string>
#include <std/vector>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"

using namespace near_common;

class NearStatusUpdateOpHandler : public NearStatusOpBase {
public:
	/* 0x8101b3d0 */
	NearStatusUpdateOpHandler()
		: m_initialized(false)
		, m_dbMgr(NULL)
		, m_serverApi(NULL)
		, m_titleSession(NULL)
		, m_giftDownloader(NULL)
	{
		m_readyState = 1;
	}

	/* 0x8101b408 */
	virtual ~NearStatusUpdateOpHandler()
	{
		m_dbMgr = NULL;
		m_serverApi = NULL;
		m_titleSession = NULL;
	}

	/* 0x8101b484 */
	int Initialize(NearDbManager *dbMgr, NearServerApi *serverApi, void *giftDownloader)
	{
		if (dbMgr == NULL || serverApi == NULL || giftDownloader == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		m_dbMgr = dbMgr;
		m_serverApi = serverApi;
		m_giftDownloader = giftDownloader;
		m_initialized = true;
		return 0;
	}

	/* 0x8101b4aa */
	int ReadStatusCounts(int *outItems, int *outTitles, int *outUsers, int *outDistance);
	/* 0x8101b772 */
	int UpdateLastUpdateTime();
	/* 0x8101b962 */
	int IncrementActivityUpdates();
	/* 0x8101bbe0 */
	int LoadFriendUserIds(paf::list<paf::string> *outIds);
	/* 0x8101be02 */
	int SyncFriends(paf::list<paf::string> *npFriends, paf::list<paf::string> *dbFriends);

	/* 0x8101bf60 */
	virtual int ExecuteStatus(const void *req)
	{
		if (req == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (!m_initialized || m_dbMgr == NULL || m_serverApi == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		const NearUpdateStatusRequest *statusReq =
			static_cast<const NearUpdateStatusRequest *>(req);
		paf::list<paf::string> npFriends;
		paf::list<paf::string> dbFriends;
		int ret = 0;

		if (statusReq->discloseOnlineId) {
			ret = NearCoreNpListManager::GetInstance()->GetFriendList(&npFriends);
			if (ret == 0)
				ret = LoadFriendUserIds(&dbFriends);
			if (ret == 0) {
				paf::list<paf::string> titleIds;
				dbutil::Connection *conn = m_dbMgr->GetConnection(15);
				if (conn != NULL && beginDbTransaction(conn, 1) == 0) {
					dbutil::RowidResult res;
					paf::string selSql("SELECT rowid FROM tbl_status;");
					int qRet = conn->Execute(selSql, 0, NULL, &res, NULL, NULL);
					if (qRet == 0) {
						for (int i = 0; i < res.m_rowCount; ++i) {
							dbutil::RefPtr<dbutil::Record> rec;
							if (res.OpenRecord(i, paf::string("id"), &rec) == 0) {
								paf::string idStr;
								if (getRecordString(rec, "id", &idStr) == 0 &&
								    idStr.size() != 0)
									titleIds.push_back(idStr);
							}
						}
					}
					endDbTransaction(conn, qRet);
				}

				if (titleIds.size() != 0) {
					ret = nearOpenGiftSession(m_giftDownloader, &m_giftSession, false);
					if (ret == 0) {
						const char *restrictedTitle = "";
						ret = static_cast<NearGiftDownloader *>(m_giftDownloader)->SyncSendingGifts(
							&m_giftSession, &titleIds, &restrictedTitle);
						int closeRet = nearCloseGiftSession(m_giftDownloader, &m_giftSession);
						if (ret == 0)
							ret = closeRet;
					}
				}

				if (ret == 0) {
					paf::string selfJid;
					if (m_giftSession.auth.getSelfJid(&selfJid) == 0 &&
					    selfJid.size() != 0) {
						paf::list<paf::string> selfList;
						selfList.push_back(selfJid);
						ret = nearOpenGiftSession(m_giftDownloader, &m_giftSession, false);
						if (ret == 0) {
							const char *restrictedTitle = "";
							ret = static_cast<NearGiftDownloader *>(m_giftDownloader)->SyncSendingGifts(
								&m_giftSession, &selfList, &restrictedTitle);
							int closeRet = nearCloseGiftSession(m_giftDownloader, &m_giftSession);
							if (ret == 0)
								ret = closeRet;
						}
					}
				}

				if (ret == 0)
					SyncFriends(&npFriends, &dbFriends);
			}
			if (ret != 0)
				nearRecordCheckinFailure(false);
		}

		ret = IncrementActivityUpdates();
		if (ret != 0)
			return ret;

		if (statusReq->discloseOnlineId && NearTitleFilter::GetInstance() != NULL) {
			if (NearTitleFilter::GetInstance()->Reload() == 0 &&
			    nearOpenGiftSession(m_giftDownloader, &m_giftSession, false) == 0) {
				int addedGifts = 0;
				ret = static_cast<NearGiftDownloader *>(m_giftDownloader)->DiscoverAndQueueGifts(
					&m_giftSession, statusReq->remainingSlots, true, &addedGifts, NULL);
				int closeRet = nearCloseGiftSession(m_giftDownloader, &m_giftSession);
				if (closeRet != 0)
					return closeRet;
				if (ret != 0)
					return ret;
				dbutil::Connection *conn = m_dbMgr->GetConnection(15);
				if (conn != NULL && beginDbTransaction(conn, 1) == 0) {
					dbutil::RowidResult res;
					paf::string selSql("SELECT rowid FROM tbl_status;");
					int itemCount = 0;
					int qRet = conn->Execute(selSql, 0, NULL, &res, NULL, NULL);
					if (qRet == 0 && res.m_rowCount == 1) {
						dbutil::RefPtr<dbutil::Record> rec;
						if (res.OpenRecord(0, paf::string("number_of_items"), &rec) == 0 &&
						    getRecordInt(rec, "number_of_items", &itemCount) == 0) {
							paf::vector<dbutil::Value> params;
							appendIntParam(params, itemCount + addedGifts);
							paf::string updSql("UPDATE tbl_status SET number_of_items=?;");
							qRet = conn->Execute(updSql, (int)params.size(), &params[0],
									     NULL, NULL, NULL);
						}
					}
					endDbTransaction(conn, qRet);
				}
			}
		}

		ret = UpdateLastUpdateTime();
		if (ret != 0)
			return ret;

		int items = 0;
		int titles = 0;
		int users = 0;
		int distance = 0;
		return ReadStatusCounts(&items, &titles, &users, &distance);
	}

	bool m_initialized;
	NearDbManager *m_dbMgr;
	NearServerApi *m_serverApi;
	void *m_titleSession;
	NearXmlHttpRequest m_http;
	void *m_giftDownloader;
	NearGiftSession m_giftSession;
};

/* 0x8101b4aa */
int NearStatusUpdateOpHandler::ReadStatusCounts(int *outItems, int *outTitles,
						int *outUsers, int *outDistance)
{
	if (outItems == NULL || outTitles == NULL || outUsers == NULL || outDistance == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (m_dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = m_dbMgr->GetConnection(15);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_status;");
	float distFloat = 0.0f;
	ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		dbutil::RefPtr<dbutil::Record> rec;
		paf::string cols("*");
		ret = res.OpenRecord(0, cols, &rec);
		if (ret == 0) {
			ret = getRecordInt(rec, "number_of_items", outItems);
			if (ret == 0)
				ret = getRecordInt(rec, "number_of_titles", outTitles);
			if (ret == 0)
				ret = getRecordInt(rec, "number_of_users", outUsers);
			if (ret == 0) {
				ret = getRecordFloat(rec, "travel_distance", &distFloat);
				if (ret == 0)
					*outDistance = (int)distFloat;
			}
		}
	}
	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x8101b772 */
int NearStatusUpdateOpHandler::UpdateLastUpdateTime()
{
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(15) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string now;
	int ret = getCurrentNetworkTimeString(&now, 0, 0);
	if (ret != 0)
		return ret;

	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::vector<dbutil::Value> params;
	appendStringParam(params, now);
	paf::string sql("UPDATE tbl_status SET reserved_text_02=?;");
	ret = conn->Execute(sql, params.size(), &params[0], NULL, NULL, NULL);
	return endDbTransaction(conn, ret);
}

/* 0x8101b962 */
int NearStatusUpdateOpHandler::IncrementActivityUpdates()
{
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(15) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	paf::string selSql("SELECT ROWID FROM tbl_status;");
	ret = conn->Execute(selSql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int updates = 0;
		if (res.m_rowids.size() > 0) {
			dbutil::RefPtr<dbutil::Record> rec;
			if (res.OpenRecord(0, paf::string("rowid, number_of_activity_updates"), &rec) == 0)
				getRecordInt(rec, "number_of_activity_updates", &updates);
		}
		paf::vector<dbutil::Value> params;
		appendIntParam(params, updates + 1);
		paf::string updSql("UPDATE tbl_status SET number_of_activity_updates=?;");
		ret = conn->Execute(updSql, params.size(), &params[0], NULL, NULL, NULL);
	}
	return endDbTransaction(conn, ret);
}

/* 0x8101bbe0 */
int NearStatusUpdateOpHandler::LoadFriendUserIds(paf::list<paf::string> *outIds)
{
	if (outIds == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(8) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_friend;");
	ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		for (SceSize i = 0; i < res.m_rowids.size(); ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			if (res.OpenRecord((int)i, paf::string("rowid, user_id"), &rec) != 0)
				continue;
			paf::string userId;
			if (getRecordString(rec, "user_id", &userId) == 0)
				outIds->push_back(userId);
		}
	}
	return endDbTransaction(conn, ret);
}

/* 0x8101be02 */
int NearStatusUpdateOpHandler::SyncFriends(paf::list<paf::string> *npFriends,
					   paf::list<paf::string> *dbFriends)
{
	(void)dbFriends;
	if (npFriends == NULL || npFriends->size() == 0)
		return 0;

	paf::list<paf::string> updatedDbFriends;
	dbutil::Connection *conn = m_dbMgr->GetConnection(8);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = LoadFriendUserIds(&updatedDbFriends);
	if (ret != 0)
		return ret;

	ret = m_serverApi->Connect(&m_http);
	if (ret != 0)
		return ret;

	NearTitleIdList *titleList = NearTitleIdList::GetInstance();
	ret = titleList->OpenSession(&m_titleSession);
	if (ret == 0) {
		ret = nearSyncFriendList(2, npFriends, &updatedDbFriends);
		if (ret == 0)
			ret = nearSyncFriendsPlayLogs(2, &m_http, 2, npFriends);
		int closeRet = titleList->CloseSession(m_titleSession);
		m_titleSession = NULL;
		if (ret == 0)
			ret = closeRet;
	}
	return ret;
}

/* 0x8101b3d0 */
NearStatusOpBase *nearCreateStatusUpdateOp()
{
	return new NearStatusUpdateOpHandler();
}

/* 0x8101b484 */
int nearInitStatusUpdateOp(NearStatusOpBase *op, NearDbManager *dbMgr,
			   void *serverApi, void *giftDownloader)
{
	if (op == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearStatusUpdateOpHandler *>(op)->Initialize(
		dbMgr, static_cast<NearServerApi *>(serverApi), giftDownloader);
}
