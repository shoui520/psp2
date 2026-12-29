/*
 * NearGiftDownloader: manages gift server sessions, multi-gift discovery,
 * icon/data downloads, and tbl_gift / tbl_send_gift / tbl_status DB updates.
 * Reimplemented from NPXS10025 W32-W34 (0x8103df78..0x81045f72).
 */
#include "near_core_internal.h"
#include "near_gift_server_api.h"

#include <file/localfile.h>
#include <image/image.h>
#include <kernel/appmgr.h>
#include <kernel/iofilemgr.h>
#include <np/np_manager.h>
#include <rtc.h>
#include <common/string_util.h>
#include <std/list>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/vector>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"
#include "../near_common/near_gift_path.h"
#include "near_lists_mgr.h"

using namespace near_common;

extern "C" {
int sceAppMgrGetStatusByName(const char *name, SceAppMgrAppStatus *status);
int sceRtcTickAddDays(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceInt32 lAdd);
int sceRtcParseRFC3339(SceRtcTick *pUtc, const char *pszDateTime);
int sceRtcCompareTick(const SceRtcTick *pTick1, const SceRtcTick *pTick2);
int sceRtcFormatRFC3339(char *pszDateTime, const SceRtcTick *pUtc, int iTimeZoneMinutes);
}

#define NEAR_GIFT_ERR_OVERFLOW		((int)0x80104515)
#define NEAR_GIFT_ERR_DL_BUSY		((int)0x8010451A)
#define NEAR_GIFT_ERR_CHAT_RESTRICTED	((int)0x8010451D)
#define NEAR_GIFT_ERR_EXPIRED		((int)0x8010451F)
#define SCE_APPMGR_ERR_APP_NOT_FOUND	((int)0x80802012)

static const SceUInt32 kGiftChatRestrictSdkVer = 0x02100000u;
static const double kGiftSpotCoordEps = 0.0005;

/* 0x8103df78 */
NearGiftDownloader::NearGiftDownloader(NearGiftServerApi *api, NearDbManager *dbMgr)
	: m_api(api), m_dbMgr(dbMgr)
{
}

/* 0x8103df8c / 0x8103dfaa */
NearGiftDownloader::~NearGiftDownloader()
{
	if (m_api != NULL)
		m_api->Initialize();
}

int NearGiftDownloader::OpenSession(NearGiftSession *session, bool isBg)
{
	(void)isBg;
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return m_api->Connect(&session->http, false);
}

int NearGiftDownloader::CloseSession(NearGiftSession *session)
{
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return m_api->Disconnect(&session->http);
}

static inline int setGiftStatus(NearDbManager *dbMgr, const paf::string &owner,
				const paf::string &npCommId, int giftId, int status)
{
	dbutil::Connection *conn = (dbMgr != NULL) ? dbMgr->GetConnection(14) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::vector<dbutil::Value> chkParams;
	appendIntParam(chkParams, giftId);
	appendStringParam(chkParams, npCommId);
	appendStringParam(chkParams, owner);
	dbutil::RowidResult res;
	paf::string chkSql("SELECT rowid FROM tbl_gift WHERE gift_id=? AND np_comm_id=? AND owner=?;");
	ret = conn->Execute(chkSql, chkParams.size(), &chkParams[0], &res, NULL, NULL);
	if (ret == 0 && res.m_rowids.size() > 0) {
		paf::vector<dbutil::Value> updParams;
		appendIntParam(updParams, status);
		appendIntParam(updParams, giftId);
		appendStringParam(updParams, npCommId);
		appendStringParam(updParams, owner);
		paf::string updSql(
			"UPDATE tbl_gift SET status=? "
			"WHERE gift_id=? AND np_comm_id=? AND owner=?;");
		ret = conn->Execute(updSql, updParams.size(), &updParams[0], NULL, NULL, NULL);
	}
	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x81041634 */
int nearStartGiftDownload(void *downloader, void *sessionPtr, const NearGiftDownloadParam &param)
{
	if (downloader == NULL || sessionPtr == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	NearGiftDownloader *self = static_cast<NearGiftDownloader *>(downloader);
	NearGiftSession *session = static_cast<NearGiftSession *>(sessionPtr);
	NearGiftServerApi *m_api = self->m_api;
	NearDbManager *m_dbMgr = self->m_dbMgr;
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (param.ownerJid.size() == 0 || param.npCommId.size() == 0)
		return NEAR_CORE_ERR_INVALID_ARG;

	if (self->AcquireDlProcLock() != 0)
		return NEAR_GIFT_ERR_DL_BUSY;
	self->PruneOverflowGifts(0, 1);
	self->UpdateSendGiftPostTime(param.npCommId, param.ownerJid, (int)param.giftId);
	self->ClearDlProcName();

		dbutil::Connection *conn = m_dbMgr->GetConnection(14);
		if (conn == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		int ret = beginDbTransaction(conn, 1);
		if (ret != 0)
			return ret;

		NearGiftTransferLog log;
		sce_paf_memset(&log, 0, sizeof(log));
		paf::string getTime;
		paf::string storedSignature;
		paf::vector<dbutil::Value> chkParams;
		appendIntParam(chkParams, (int)param.giftId);
		appendStringParam(chkParams, param.npCommId);
		appendStringParam(chkParams, param.ownerJid);
		dbutil::RowidResult res;
		paf::string chkSql(
			"SELECT rowid FROM tbl_gift "
			"WHERE gift_id=? AND np_comm_id=? AND owner=?;");
		ret = conn->Execute(chkSql, chkParams.size(), &chkParams[0], &res, NULL, NULL);
		if (ret == 0) {
			if (res.m_rowids.size() != 0) {
				dbutil::RefPtr<dbutil::Record> rec;
				paf::string cols(
					"get_reason, get_latitude, get_longitude, get_time, "
					"distance_from_owner, time_difference_from_owner, "
					"reserved_text_01");
				ret = res.OpenRecord(0, cols, &rec);
				if (ret == 0) {
					float distanceFromOwner = 0.0f;
					ret = getRecordUInt8(rec, "get_reason", &log.type);
					if (ret == 0)
						ret = getRecordFloat(rec, "get_latitude", &log.lat);
					if (ret == 0)
						ret = getRecordFloat(rec, "get_longitude", &log.lon);
					if (ret == 0)
						ret = getRecordString(rec, "get_time", &getTime);
					if (ret == 0)
						ret = getRecordFloat(rec, "distance_from_owner", &distanceFromOwner);
					if (ret == 0)
						ret = getRecordInt64(rec, "time_difference_from_owner", &log.elapsedSec);
					if (ret == 0)
						ret = getRecordString(rec, "reserved_text_01", &storedSignature);
					if (ret == 0) {
						log.date = getTime.c_str();
						log.accuracy = distanceFromOwner;
					}
				}
			} else {
				ret = NEAR_CORE_ERR_NOT_READY;
			}
		}
		int txRet = endDbTransaction(conn, ret);
		if (txRet != 0)
			return txRet;
		if (ret != 0)
			return ret;

		NearTakenGift taken;
		ret = m_api->Connect(&session->http, true);
		if (ret == 0) {
			paf::string selfJid;
			ret = session->auth.getSelfJid(&selfJid);
			if (ret == 0) {
				ret = m_api->TakeGift(&session->http, "", selfJid.c_str(),
						      param.ownerJid.c_str(), param.slot ? 1 : 0,
						      param.npCommId.c_str(), (int)param.giftId,
						      &log, &taken);
			}
			if (ret == 0) {
				paf::vector<SceUInt8> digest;
				paf::vector<SceUInt8> emptyPart;
				ret = m_api->ComputeSignature(emptyPart, taken.payloadData, &digest);
				if (ret == 0 && digest.size() != 0) {
					paf::string expectedSig = paf::common::string_util::ToString(
						&digest[0], digest.size());
					paf::vector<SceUInt8> actualSigVec;
					for (SceSize i = 0; i < storedSignature.size(); ++i)
						actualSigVec.push_back(static_cast<SceUInt8>(storedSignature[i]));
					paf::vector<SceUInt8> expectedSigVec;
					for (SceSize i = 0; i < expectedSig.size(); ++i)
						expectedSigVec.push_back(static_cast<SceUInt8>(expectedSig[i]));
					if (!m_api->VerifySignature(expectedSigVec, actualSigVec)) {
						ret = self->FetchGiftInfoText(
							session, param.ownerJid.c_str(),
							param.slot ? 1 : 0, param.npCommId.c_str(),
							(int)param.giftId, &storedSignature);
						if (ret == 0) {
							actualSigVec.clear();
							for (SceSize i = 0; i < storedSignature.size(); ++i)
								actualSigVec.push_back(static_cast<SceUInt8>(storedSignature[i]));
							if (!m_api->VerifySignature(expectedSigVec, actualSigVec))
								ret = NEAR_CORE_ERR_VERIFY_FAILED;
						}
					}
				}
			}
			int disRet = m_api->Disconnect(&session->http);
			if (ret == 0)
				ret = disRet;
		}
		if (ret != 0)
			return ret;

		char mountPoint[16];
		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
		ret = TitleAppDataMount::GetInstance()->Mount(param.npCommId.c_str(), mountPoint);
		if (ret == 0) {
			paf::string dataPath;
			ret = getReceivedGiftDataPath(param.ownerJid.c_str(), param.giftId, &dataPath);
			if (ret == 0) {
				int openErr = 0;
				paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(
					dataPath.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC,
					0666, &openErr);
				if (file.get() != NULL) {
					powerLock();
					int written = file->Write(
						taken.payloadData.size() != 0 ? &taken.payloadData[0] : NULL,
						taken.payloadData.size());
					powerUnlock();
					if (written < 0)
						ret = written;
					else
						ret = file->Close();
				} else {
					ret = openErr;
				}
			}
			if (ret != 0)
				TitleAppDataMount::GetInstance()->Umount();
		}
		if (ret == 0)
			ret = setGiftStatus(m_dbMgr, param.ownerJid, param.npCommId, (int)param.giftId, 2);
		self->ClearDlProcName();
		return ret;
	}

/* 0x8103e018 */
int NearGiftDownloader::UpdateSendGiftPostTime(const paf::string &npCommId,
					       const paf::string &titleId, int giftId)
{
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(14) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string now;
	ret = getCurrentNetworkTimeString(&now, 0, 0);
	if (ret == 0) {
		paf::vector<dbutil::Value> params;
		appendStringParam(params, now);
		appendStringParam(params, titleId);
		appendStringParam(params, npCommId);
		appendIntParam(params, giftId);
		paf::string sql(
			"UPDATE tbl_send_gift SET post_time=? "
			"WHERE title_id=? AND np_comm_id=? AND gift_id=?;");
		ret = conn->Execute(sql, params.size(), &params[0], NULL, NULL, NULL);
	}
	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x81043c92 */
int NearGiftDownloader::PruneExpiredGifts()
{
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(14) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	paf::string now;
	int ret = getCurrentNetworkTimeString(&now, 0, 0);
	if (ret != 0)
		return ret;

	paf::vector<dbutil::Value> params;
	appendStringParam(params, now);
	dbutil::RowidResult res;
	paf::string sql(
		"SELECT rowid, owner, np_comm_id, gift_id, status FROM tbl_gift "
		"WHERE expire_time <=? AND holded_flag=0 AND get_flag <> 0;");
	ret = conn->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
	if (ret != 0)
		return ret;

	for (SceSize i = 0; i < res.m_rowids.size(); ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord((int)i, paf::string("owner, np_comm_id, gift_id, status "), &rec) != 0)
			continue;
		paf::string owner;
		paf::string npCommId;
		int giftId = 0;
		int status = 0;
		getRecordString(rec, "owner", &owner);
		getRecordString(rec, "np_comm_id", &npCommId);
		getRecordInt(rec, "gift_id", &giftId);
		getRecordInt(rec, "status", &status);
		DeleteReceivedGift(owner.c_str(), npCommId.c_str(), giftId, status);
	}
	return 0;
}

/* 0x81043fa8 */
int NearGiftDownloader::PruneOverflowGifts(int pendingCount, int getFlag)
{
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(14) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	paf::vector<dbutil::Value> params;
	dbutil::RowidResult res;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string sql("SELECT rowid FROM tbl_gift WHERE get_flag=? ;");
	appendIntParam(params, getFlag);
	ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);

	int delCount = 0;
	if (ret == 0) {
		delCount = res.m_rowCount + pendingCount - 100;
		if (delCount > 0) {
			sql = "SELECT rowid, owner, np_comm_id, gift_id,status FROM tbl_gift "
			      "WHERE holded_flag=0 AND get_flag=? ORDER BY reserved_text_02 ASC LIMIT ?;";
			params.clear();
			appendIntParam(params, getFlag);
			appendIntParam(params, delCount);
			ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
		}
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		return endRet;
	if (ret != 0 || delCount <= 0)
		return ret;
	if (res.m_rowCount < delCount)
		return NEAR_GIFT_ERR_OVERFLOW;

	for (int i = 0; i < res.m_rowCount; ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		paf::string cols("owner, np_comm_id, gift_id, status ");
		ret = res.OpenRecord(i, cols, &rec);
		if (ret != 0)
			break;
		paf::string owner;
		paf::string npCommId;
		int giftId = 0;
		int status = 0;
		ret = getRecordString(rec, "owner", &owner);
		if (ret != 0)
			break;
		ret = getRecordString(rec, "np_comm_id", &npCommId);
		if (ret != 0)
			break;
		ret = getRecordInt(rec, "gift_id", &giftId);
		if (ret != 0)
			break;
		ret = getRecordInt(rec, "status", &status);
		if (ret != 0)
			break;
		ret = DeleteReceivedGift(owner.c_str(), npCommId.c_str(), giftId, status);
		if (ret != 0)
			break;
	}
	return ret;
}

/* 0x81043926 */
int NearGiftDownloader::DeleteReceivedGift(const char *ownerJid, const char *npCommId,
					   int giftId, int status)
{
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(14) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = TitleAppDataMount::GetInstance()->Mount(npCommId, NULL);
	if (ret == 0) {
		if (ownerJid != NULL) {
			paf::string imgPath;
			if (getReceivedGiftImagePath(ownerJid, (SceUInt32)giftId, &imgPath) == 0) {
				int rmRet = removeFileWithPowerLock(imgPath.c_str());
				if ((rmRet == 0 || rmRet == (int)0x80AF5022u) && status >= 2) {
					paf::string dataPath;
					if (getReceivedGiftDataPath(ownerJid, (SceUInt32)giftId, &dataPath) == 0)
						removeFileWithPowerLock(dataPath.c_str());
				}
			}
		}
		ret = TitleAppDataMount::GetInstance()->Umount();
	}
	if (ret != 0) {
		TitleAppDataMount::GetInstance()->Umount();
		return ret;
	}

	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::vector<dbutil::Value> delParams;
	appendStringParam(delParams, ownerJid);
	appendStringParam(delParams, npCommId);
	appendIntParam(delParams, giftId);
	paf::string delSql("DELETE FROM tbl_gift WHERE owner=? AND np_comm_id=? AND gift_id=? ;");
	logSqlWithParams(delSql, delParams);
	conn->Execute(delSql, delParams.size(), &delParams[0], NULL, NULL, NULL);

	paf::vector<dbutil::Value> chkParams;
	appendStringParam(chkParams, npCommId);
	dbutil::RowidResult res;
	paf::string chkSql("SELECT rowid FROM tbl_gift WHERE np_comm_id=? ;");
	logSqlWithParams(chkSql, chkParams);
	ret = conn->Execute(chkSql, chkParams.size(), &chkParams[0], &res, NULL, NULL);
	if (ret == 0 && res.m_rowCount == 0)
		ret = removeReceivedGiftDir(npCommId);

	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x81040ef6 */
int NearGiftDownloader::ClearDlProcName()
{
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(15) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string emptyName("");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, emptyName);
	paf::string sql("UPDATE tbl_status SET item_dl_proc_name=?;");
	ret = conn->Execute(sql, params.size(), &params[0], NULL, NULL, NULL);
	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x810412a4 */
int NearGiftDownloader::AcquireDlProcLock()
{
	paf::string curProc;
	dbutil::Connection *conn = (m_dbMgr != NULL) ? m_dbMgr->GetConnection(15) : NULL;
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	SceAppMgrAppStatus selfStatus;
	int ret = sceAppMgrGetStatusByAppId(-2, &selfStatus);
	if (ret != 0)
		return ret;

	int waitedMs = 0;
	for (;;) {
		ret = beginDbTransaction(conn, 1);
		if (ret != 0)
			return ret;

		dbutil::RowidResult res;
		paf::string sql("SELECT rowid FROM tbl_status;");
		ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
		if (ret == 0) {
			if (res.m_rowCount == 1) {
				dbutil::RefPtr<dbutil::Record> rec;
				paf::string col("item_dl_proc_name");
				ret = res.OpenRecord(0, col, &rec);
				if (ret == 0)
					ret = getRecordString(rec, "item_dl_proc_name", &curProc);
			} else {
				ret = NEAR_CORE_ERR_NOT_READY;
			}
		}

		int endRet = endDbTransaction(conn, ret);
		if (endRet != 0)
			return endRet;
		if (ret != 0)
			return ret;

		bool lockedByOther = false;
		if (curProc.size() != 0) {
			paf::string selfName(selfStatus.appName);
			lockedByOther = (sce_paf_strcmp(curProc.c_str(), selfName.c_str()) != 0);
		}
		if (!lockedByOther)
			break;

		SceAppMgrAppStatus otherStatus;
		int stRet = sceAppMgrGetStatusByName(curProc.c_str(), &otherStatus);
		if (stRet == SCE_APPMGR_ERR_APP_NOT_FOUND)
			break;
		if (stRet != 0)
			return stRet;
		if (sce_paf_strcmp(selfStatus.appName, "NPXS10000") != 0)
			return NEAR_GIFT_ERR_DL_BUSY;
		paf::thread::Sleep(500);
		waitedMs += 500;
		if (waitedMs >= 3000)
			return NEAR_GIFT_ERR_DL_BUSY;
	}

	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string updSql("UPDATE tbl_status SET item_dl_proc_name=?;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, selfStatus.appName);
	ret = conn->Execute(updSql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x8103e1aa */
int NearGiftDownloader::LoadSendingGiftForUpload(NearGiftSession *session,
						 const NearGiftSummary *summary,
						 NearSendingGiftUpload *outUpload)
{
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (outUpload == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = m_dbMgr->GetConnection(14);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	int units = 0;
	SceUInt32 sdkVersion = 0;
	SceUInt16 radius = 0;
	SceUInt16 duration = 0;
	SceUInt8 probability = 0;
	SceUInt8 receiverRelation = 0;
	paf::string name;
	paf::string desc;
	paf::string updateTime;
	paf::string toTime;
	SceUInt8 shareMode = 0;
	bool multiLangFlag = false;
	SceInt8 langIds[6];
	paf::string multiNames[6];
	paf::string multiDescs[6];
	sce_paf_memset(langIds, -1, sizeof(langIds));

	paf::vector<dbutil::Value> params;
	appendStringParam(params, summary->titleId);
	appendStringParam(params, summary->npCommId);
	appendIntParam(params, summary->giftId);
	dbutil::RowidResult res;
	paf::string sql(
		"SELECT rowid FROM tbl_send_gift "
		"WHERE title_id=? AND np_comm_id=? AND gift_id=?;");
	ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
	if (ret == 0) {
		if (res.m_rowCount == 1) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols(
				"units, version, radius, duration, probability, receiver_relation, "
				"name, description, update_time, to_time, "
				"multi_lang_01, multi_lang_02, multi_lang_03, "
				"multi_lang_04, multi_lang_05, multi_lang_06, "
				"multi_name_01, multi_name_02, multi_name_03, "
				"multi_name_04, multi_name_05, multi_name_06, "
				"multi_description_01, multi_description_02, multi_description_03, "
				"multi_description_04, multi_description_05, multi_description_06, "
				"multi_lang_flag, reserved_int_01");
			ret = res.OpenRecord(0, cols, &rec);
			if (ret == 0)
				ret = getRecordInt(rec, "units", &units);
			if (ret == 0)
				ret = getRecordUInt32(rec, "version", &sdkVersion);
			if (ret == 0)
				ret = getRecordUInt16(rec, "radius", &radius);
			if (ret == 0)
				ret = getRecordUInt16(rec, "duration", &duration);
			if (ret == 0)
				ret = getRecordUInt8(rec, "probability", &probability);
			if (ret == 0)
				ret = getRecordUInt8(rec, "receiver_relation", &receiverRelation);
			if (ret == 0)
				ret = getRecordString(rec, "name", &name);
			if (ret == 0)
				ret = getRecordString(rec, "description", &desc);
			if (ret == 0)
				ret = getRecordString(rec, "update_time", &updateTime);
			if (ret == 0)
				ret = getRecordString(rec, "to_time", &toTime);
			if (ret == 0)
				ret = getRecordUInt8(rec, "reserved_int_01", &shareMode);
			if (ret == 0) {
				for (int i = 0; i < 6; ++i) {
					paf::string col = formatString("multi_lang_%02d", i + 1);
					ret = getRecordInt8(rec, col.c_str(), &langIds[i]);
					if (ret != 0)
						break;
					col = formatString("multi_name_%02d", i + 1);
					ret = getRecordString(rec, col.c_str(), &multiNames[i]);
					if (ret != 0)
						break;
					col = formatString("multi_description_%02d", i + 1);
					ret = getRecordString(rec, col.c_str(), &multiDescs[i]);
					if (ret != 0)
						break;
				}
			}
			if (ret == 0)
				ret = getRecordBool(rec, "multi_lang_flag", &multiLangFlag);
		} else {
			ret = NEAR_CORE_ERR_NOT_READY;
		}
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		return endRet;
	if (ret != 0)
		return ret;

	if (sdkVersion >= kGiftChatRestrictSdkVer && (summary->giftId & 0x20000000) != 0) {
		int restricted = 0;
		if (sceNpManagerGetChatRestrictionFlag(&restricted) < 0 || restricted != 0)
			return NEAR_GIFT_ERR_CHAT_RESTRICTED;
	}

	SceRtcTick nowTick;
	SceRtcTick maxExpireTick;
	SceRtcTick expireTick;
	char expireBuf[128];
	sce_paf_memset(expireBuf, 0, sizeof(expireBuf));
	ret = getCurrentNetworkTick(&nowTick);
	if (ret != 0)
		return ret;
	ret = sceRtcTickAddDays(&maxExpireTick, &nowTick, 90);
	if (ret != 0)
		return ret;

	if (toTime.size() != 0) {
		ret = sceRtcParseRFC3339(&expireTick, toTime.c_str());
		if (ret != 0)
			return ret;
		if (sceRtcCompareTick(&expireTick, &maxExpireTick) > 0)
			expireTick = maxExpireTick;
		else if (sceRtcCompareTick(&expireTick, &nowTick) < 0)
			return NEAR_GIFT_ERR_EXPIRED;
	} else {
		expireTick = maxExpireTick;
	}
	ret = sceRtcFormatRFC3339(expireBuf, &expireTick, 0);
	if (ret != 0)
		return ret;

	outUpload->slot = summary->slot;
	outUpload->npCommId = summary->npCommId;
	outUpload->giftId = summary->giftId;
	outUpload->titleId = summary->titleId;
	outUpload->limited = (units != -1);
	outUpload->qty = units;
	outUpload->expire = expireBuf;

	paf::string iconPath;
	ret = getSendingGiftImagePath(summary->npCommId.c_str(), (SceUInt32)summary->giftId, &iconPath);
	if (ret != 0)
		return ret;
	int openErr = 0;
	paf::common::SharedPtr<paf::File> iconFile =
		paf::LocalFile::Open(iconPath.c_str(), SCE_O_RDONLY, 0, &openErr);
	if (openErr != 0 || iconFile.get() == NULL)
		return openErr;
	SceInt64 iconSize = iconFile->GetFileSize();
	if (iconSize <= 0)
		return (int)iconSize;
	outUpload->iconData.resize((SceSize)iconSize, 0);
	int readBytes = iconFile->Read(&outUpload->iconData[0], outUpload->iconData.size());
	if (readBytes <= 0)
		return readBytes;

	paf::string dataPath;
	ret = getSendingGiftDataPath(summary->npCommId.c_str(), (SceUInt32)summary->giftId, &dataPath);
	if (ret != 0)
		return ret;
	paf::common::SharedPtr<paf::File> dataFile =
		paf::LocalFile::Open(dataPath.c_str(), SCE_O_RDONLY, 0, &openErr);
	if (openErr != 0 || dataFile.get() == NULL)
		return openErr;
	SceInt64 dataSize = dataFile->GetFileSize();
	if (dataSize <= 0)
		return (int)dataSize;
	outUpload->payloadData.resize((SceSize)dataSize, 0);
	readBytes = dataFile->Read(&outUpload->payloadData[0], outUpload->payloadData.size());
	if (readBytes <= 0)
		return readBytes;

	paf::string condTime;
	ret = getCurrentNetworkTimeString(&condTime, 0, 0);
	if (ret != 0)
		return ret;
	SceSize dotPos = condTime.find(".");
	SceSize zPos = condTime.find("Z");
	if (dotPos != paf::string::npos && zPos != paf::string::npos && zPos > dotPos)
		condTime.erase(dotPos, zPos - dotPos);

	NearGiftCondition cond;
	cond.playerRelation = receiverRelation;
	cond.toTime = condTime;
	cond.radius = radius;
	cond.duration = duration;
	cond.probability = probability;
	cond.shareMode = shareMode;
	ret = nearEncodeGiftCondition(&cond, sdkVersion, &outUpload->condition);
	if (ret != 0)
		return ret;

	NearGiftInfo info;
	info.title = name;
	info.desc = desc;
	ret = m_api->ComputeSignature(outUpload->payloadData, outUpload->iconData, &info.extra);
	if (ret != 0)
		return ret;
	info.hasLangs = multiLangFlag;
	for (int i = 0; i < 6; ++i) {
		info.langIds[i] = langIds[i];
		info.titles[i] = multiNames[i];
		info.descs[i] = multiDescs[i];
	}
	return nearEncodeGiftInfo(&info, &outUpload->info);
}

/* 0x8103f68c */
int NearGiftDownloader::DiffSendingGiftsWithServer(NearGiftSession *session,
						   paf::list<paf::string> *titleIds,
						   paf::list<NearGiftSummary> *outToUpload,
						   paf::list<NearGiftSummary> *outToDelete)
{
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (outToUpload == NULL || outToDelete == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::list<NearUserGiftList> serverLists;
	int ret = m_api->Connect(&session->http, false);
	if (ret == 0) {
		paf::string selfJid;
		ret = session->auth.getSelfJid(&selfJid);
		if (ret == 0) {
			paf::list<paf::string> selfList;
			selfList.push_back(selfJid);
			ret = m_api->GetMultiGiftList(&session->http, &selfList, false, &serverLists);
		}
		int disRet = m_api->Disconnect(&session->http);
		if (ret == 0)
			ret = disRet;
	}
	if (ret != 0) {
		m_api->Disconnect(&session->http);
		return ret;
	}

	dbutil::Connection *conn = m_dbMgr->GetConnection(14);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::list<SceUInt8> usedSlots;
	paf::list<NearGiftSummary> localGifts;
	paf::vector<dbutil::Value> params;
	dbutil::RowidResult res;
	paf::string sql;

	for (paf::list<paf::string>::iterator it = titleIds->begin(); it != titleIds->end(); ++it) {
		sql = "SELECT rowid, np_comm_id, gift_id FROM tbl_send_gift WHERE title_id =? ;";
		params.clear();
		appendStringParam(params, *it);
		ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			break;
		if (res.m_rowCount > 1) {
			ret = NEAR_CORE_ERR_NOT_READY;
			break;
		}
		if (res.m_rowCount == 1) {
			NearGiftSummary entry;
			dbutil::RefPtr<dbutil::Record> rec;
			ret = res.OpenRecord(0, paf::string("np_comm_id, gift_id"), &rec);
			if (ret == 0)
				ret = getRecordString(rec, "np_comm_id", &entry.npCommId);
			if (ret == 0)
				ret = getRecordInt(rec, "gift_id", &entry.giftId);
			if (ret != 0)
				break;
			entry.titleId = *it;
			localGifts.push_back(entry);
		}
	}

	if (ret == 0) {
		for (paf::list<NearUserGiftList>::iterator uIt = serverLists.begin();
		     uIt != serverLists.end(); ++uIt) {
			for (paf::list<NearGiftSummary>::iterator sIt = uIt->gifts.begin();
			     sIt != uIt->gifts.end(); ++sIt) {
				NearGiftSummary serverItem;
				serverItem.slot = sIt->slot;
				serverItem.npCommId = sIt->npCommId;
				serverItem.giftId = sIt->giftId;
				serverItem.titleId = sIt->titleId;

				sql = "SELECT rowid, units, post_time FROM tbl_send_gift "
				      "WHERE np_comm_id =? AND gift_id =? AND title_id =? ;";
				params.clear();
				appendStringParam(params, sIt->npCommId);
				appendIntParam(params, sIt->giftId);
				appendStringParam(params, sIt->titleId);
				ret = conn->Execute(sql, (int)params.size(), &params[0],
						    &res, NULL, NULL);
				if (ret != 0)
					break;
				if (res.m_rowCount > 1) {
					ret = NEAR_CORE_ERR_NOT_READY;
					break;
				}
				if (res.m_rowCount == 1) {
					dbutil::RefPtr<dbutil::Record> rec;
					int units = 0;
					paf::string postTime;
					ret = res.OpenRecord(0, paf::string("units, post_time "), &rec);
					if (ret == 0)
						ret = getRecordInt(rec, "units", &units);
					if (ret == 0) {
						dbutil::Value val;
						ret = rec->GetValue(paf::string("post_time"), &val);
						if (ret == 0 && val.type == SQLITE_TEXT)
							postTime.assign(val.data.text,
									(SceSize)val.size);
					}
					if (ret != 0)
						break;
					if (units != -1 && postTime.size() != 0) {
						sql = "UPDATE tbl_send_gift SET units = ? "
						      "WHERE np_comm_id =? AND gift_id =? AND title_id =? ;";
						params.clear();
						appendIntParam(params, sIt->qty);
						appendStringParam(params, sIt->npCommId);
						appendIntParam(params, sIt->giftId);
						appendStringParam(params, sIt->titleId);
						ret = conn->Execute(sql, (int)params.size(), &params[0],
								    NULL, NULL, NULL);
						if (ret != 0)
							break;
					}
					bool foundLocal = false;
					for (paf::list<NearGiftSummary>::iterator lIt = localGifts.begin();
					     lIt != localGifts.end(); ++lIt) {
						if (sce_paf_strcmp(lIt->titleId.c_str(), sIt->titleId.c_str()) == 0 &&
						    sce_paf_strcmp(lIt->npCommId.c_str(), sIt->npCommId.c_str()) == 0 &&
						    lIt->giftId == sIt->giftId) {
							if (postTime.size() != 0)
								localGifts.erase(lIt);
							else
								lIt->slot = sIt->slot;
							usedSlots.push_back(sIt->slot);
							foundLocal = true;
							break;
						}
					}
					if (!foundLocal)
						outToDelete->push_back(serverItem);
				} else {
					outToDelete->push_back(serverItem);
				}
			}
			if (ret != 0)
				break;
		}
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		return endRet;
	if (ret != 0)
		return ret;

	paf::list<NearGiftSummary>::iterator delIt = outToDelete->begin();
	SceUInt8 nextSlot = 1;
	for (paf::list<NearGiftSummary>::iterator uIt = outToUpload->begin();
	     uIt != outToUpload->end(); ++uIt) {
		if (uIt->slot != 0)
			continue;
		if (delIt != outToDelete->end()) {
			uIt->slot = delIt->slot;
			usedSlots.push_back(delIt->slot);
			delIt = outToDelete->erase(delIt);
		} else {
			for (;;) {
				bool taken = false;
				for (paf::list<SceUInt8>::iterator sIt = usedSlots.begin();
				     sIt != usedSlots.end(); ++sIt) {
					if (*sIt == nextSlot) {
						taken = true;
						break;
					}
				}
				if (!taken)
					break;
				++nextSlot;
			}
			if (nextSlot > 5)
				return NEAR_CORE_ERR_NOT_READY;
			uIt->slot = nextSlot;
			usedSlots.push_back(nextSlot);
		}
	}
	return 0;
}

/* 0x8104068a */
int NearGiftDownloader::SyncSendingGifts(NearGiftSession *session,
					 paf::list<paf::string> *titleIds,
					 const char **restrictedTitleId)
{
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	paf::list<NearGiftSummary> toUpload;
	paf::list<NearGiftSummary> toDelete;
	int ret = DiffSendingGiftsWithServer(session, titleIds, &toUpload, &toDelete);
	if (ret != 0)
		return ret;

	ret = m_api->Connect(&session->http, true);
	if (ret != 0) {
		m_api->Disconnect(&session->http);
		return ret;
	}

	bool sawRestricted = false;
	paf::string ticket;
	paf::string selfJid;
	ret = session->auth.getTicket(&ticket);
	if (ret == 0)
		ret = session->auth.getSelfJid(&selfJid);

	if (ret == 0) {
		for (paf::list<NearGiftSummary>::iterator it = toUpload.begin();
		     it != toUpload.end(); ++it) {
			NearSendingGiftUpload upload;
			int loadRet = LoadSendingGiftForUpload(session, &(*it), &upload);
			if (loadRet == NEAR_GIFT_ERR_CHAT_RESTRICTED) {
				if (restrictedTitleId != NULL && *restrictedTitleId != NULL &&
				    sce_paf_strcmp(it->titleId.c_str(), *restrictedTitleId) == 0)
					sawRestricted = true;
				continue;
			}
			if (loadRet == NEAR_GIFT_ERR_EXPIRED) {
				ret = UpdateSendGiftPostTime(it->npCommId, it->titleId, it->giftId);
				if (ret != 0)
					break;
				continue;
			}
			if (loadRet != 0) {
				ret = loadRet;
				break;
			}
			if (upload.qty == 0)
				continue;
			ret = m_api->PutGift(
				&session->http, ticket.c_str(), selfJid.c_str(),
				upload.slot, upload.npCommId.c_str(), upload.giftId,
				upload.titleId.c_str(), upload.limited, upload.qty,
				upload.expire.c_str(), upload.condition.c_str(),
				upload.info.c_str(),
				upload.iconData.size() != 0 ? &upload.iconData[0] : NULL,
				upload.iconData.size(),
				upload.payloadData.size() != 0 ? &upload.payloadData[0] : NULL,
				upload.payloadData.size());
			if (ret != 0)
				break;
			ret = UpdateSendGiftPostTime(it->npCommId, it->titleId, it->giftId);
			if (ret != 0)
				break;
		}
	}

	if (ret == 0) {
		for (paf::list<NearGiftSummary>::iterator it = toDelete.begin();
		     it != toDelete.end(); ++it) {
			ret = m_api->DeleteGift(
				&session->http, ticket.c_str(), selfJid.c_str(),
				it->slot, it->npCommId.c_str(), it->giftId);
			if (ret != 0)
				break;
		}
		if (ret == 0)
			ret = m_api->Disconnect(&session->http);
	}

	if (ret != 0) {
		m_api->Disconnect(&session->http);
		return ret;
	}
	if (sawRestricted)
		return NEAR_GIFT_ERR_CHAT_RESTRICTED;
	return 0;
}

/* 0x81042542 */
int NearGiftDownloader::RegisterAndDownloadGift(NearGiftSession *session,
						const char *ownerJid,
						SceUInt8 slot,
						const char *npCommId,
						int giftId,
						const char *getTime,
						const char *getAddress,
						bool getFlag,
						int getReason,
						float lat,
						float lon,
						float distanceKm,
						SceInt64 timeDiffSec)
{
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (ownerJid == NULL || npCommId == NULL || getTime == NULL || getAddress == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearGiftDetail detail;
	NearGiftCondition cond;
	NearGiftInfo info;
	int ret = 0;

	if (getFlag) {
		ret = m_api->Connect(&session->http, false);
		if (ret == 0)
			ret = m_api->GetGiftInfo(&session->http, ownerJid, slot, npCommId, giftId, &detail);
		if (ret == 0)
			ret = m_api->Disconnect(&session->http);
		if (ret == 0)
			ret = nearDecodeGiftCondition(&cond, detail.condition);
		if (ret == 0)
			ret = nearDecodeGiftInfo(&info, detail.info);
		if (ret != 0) {
			m_api->Disconnect(&session->http);
			return ret;
		}
	}

	dbutil::Connection *conn = m_dbMgr->GetConnection(14);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string expireTime;
	paf::string nowTime;
	int durationHours = (cond.duration != 0) ? (int)cond.duration : 336;
	if (durationHours > 336)
		durationHours = 336;
	ret = getCurrentNetworkTimeString(&expireTime, 2, durationHours);
	if (ret == 0)
		ret = getCurrentNetworkTimeString(&nowTime, 0, 0);

	if (ret == 0) {
		paf::string sigText = paf::common::string_util::ToString(
			info.extra.size() != 0 ? &info.extra[0] : NULL, info.extra.size());
		paf::string sql(
			"INSERT INTO tbl_gift(gift_id, np_comm_id, slot, version, name, description, "
			"reserved_text_01, reserved_text_02, get_time, get_address, get_latitude, "
			"get_longitude, get_flag, owner, expire_time, title_id, new_flag, status, "
			"get_reason, distance_from_owner, time_difference_from_owner, multi_lang_flag, "
			"multi_lang_01, multi_lang_02, multi_lang_03, multi_lang_04, multi_lang_05, "
			"multi_lang_06, multi_name_01, multi_name_02, multi_name_03, multi_name_04, "
			"multi_name_05, multi_name_06, multi_description_01, multi_description_02, "
			"multi_description_03, multi_description_04, multi_description_05, "
			"multi_description_06, reserved_int_02) "
			"VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
			"?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
		paf::vector<dbutil::Value> params;
		appendIntParam(params, giftId);
		appendStringParam(params, npCommId);
		appendUInt8Param(params, slot);
		appendUIntParam(params, cond.isV2 ? 0x02100000u : 0x01000000u);
		appendStringParam(params, info.title);
		appendStringParam(params, info.desc);
		appendStringParam(params, sigText);
		appendStringParam(params, nowTime);
		appendStringParam(params, getTime);
		appendStringParam(params, getAddress);
		appendDoubleParam(params, (double)lat);
		appendDoubleParam(params, (double)lon);
		appendUInt8Param(params, getFlag ? 1 : 0);
		appendStringParam(params, ownerJid);
		appendStringParam(params, expireTime);
		appendStringParam(params, detail.titleId);
		appendIntParam(params, 1);
		appendIntParam(params, 1);
		appendIntParam(params, getReason);
		appendDoubleParam(params, (double)distanceKm);
		appendInt64Param(params, timeDiffSec);
		appendBoolParam(params, info.hasLangs);
		for (int i = 0; i < 6; ++i)
			appendInt8Param(params, info.langIds[i]);
		for (int i = 0; i < 6; ++i)
			appendStringParam(params, info.titles[i]);
		for (int i = 0; i < 6; ++i)
			appendStringParam(params, info.descs[i]);
		appendBoolParam(params, cond.shareMode != 0);
		ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
		if (ret == 0) {
			sql = "SELECT rowid FROM tbl_title_mine WHERE id=? AND reserved_int_01=?;";
			params.clear();
			appendStringParam(params, detail.titleId);
			appendIntParam(params, 1);
			dbutil::RowidResult res;
			ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
			if (ret == 0 && res.m_rowCount > 0) {
				sql = "UPDATE tbl_gift SET reserved_int_01=1 "
				      "WHERE gift_id=? AND np_comm_id=? AND slot=?;";
				params.clear();
				appendIntParam(params, giftId);
				appendStringParam(params, npCommId);
				appendUInt8Param(params, slot);
				ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
				if (ret == 0) {
					NearGiftSession dlSession;
					ret = OpenSession(&dlSession, false);
					if (ret == 0) {
						NearGiftDownloadParam dlParam;
						dlParam.ownerJid = ownerJid;
						dlParam.slot = slot != 0;
						dlParam.npCommId = npCommId;
						dlParam.giftId = (SceUInt32)giftId;
						ret = nearStartGiftDownload(this, &dlSession, dlParam);
					}
					if (ret == 0) {
						sql = "UPDATE tbl_gift SET reserved_int_01=0 "
						      "WHERE gift_id=? AND np_comm_id=? AND slot=?;";
						params.clear();
						appendIntParam(params, giftId);
						appendStringParam(params, npCommId);
						appendUInt8Param(params, slot);
						ret = conn->Execute(sql, (int)params.size(), &params[0],
								    NULL, NULL, NULL);
					}
				}
			}
		}
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		return endRet;

	if (ret == 0 && getFlag && detail.iconData.size() != 0) {
		paf::image::ImageFormat fmt = paf::image::Image::DetectFormat(
			&detail.iconData[0], detail.iconData.size());
		if (fmt == paf::image::ImageFormat_Png) {
			paf::common::SharedPtr<paf::image::Image> img = paf::image::Image::Open(
				&detail.iconData[0], detail.iconData.size(), NULL, paf::image::ImageFormat_None);
			if (img.get() != NULL) {
				paf::image::ImageExtent ext = img->GetExtent();
				if (ext.w == 128 && ext.h == 128 &&
				    img->GetMode() == ImageMode_index8) {
					ret = TitleAppDataMount::GetInstance()->Mount(npCommId, NULL);
					if (ret == 0) {
						paf::string iconPath;
						ret = getReceivedGiftImagePath(
							ownerJid, (SceUInt32)giftId, &iconPath);
						if (ret == 0) {
							int openErr = 0;
							paf::common::SharedPtr<paf::File> file =
								paf::LocalFile::Open(
									iconPath.c_str(),
									SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC,
									0666, &openErr);
							if (file.get() != NULL) {
								int written = writeFileWithPowerLock(
									file, &detail.iconData[0],
									detail.iconData.size());
								if (written < 0)
									ret = written;
								else
									ret = file->Close();
							}
						}
						if (ret == 0)
							ret = TitleAppDataMount::GetInstance()->Umount();
					}
				}
			}
		}
	}
	if (ret != 0)
		TitleAppDataMount::GetInstance()->Umount();
	return ret;
}

/* 0x81044da2 */
int NearGiftDownloader::DiscoverAndQueueGifts(NearGiftSession *session,
					      int maxCount,
					      bool isFriend,
					      int *outAddedCount,
					      paf::list<NearGiftSpotEntry> *spots)
{
	paf::list<NearGiftUserInfo> users;
	paf::list<NearGiftSpotEntry> localSpots;
	paf::list<paf::string> userIds;
	paf::string firstSpotTime;
	*outAddedCount = 0;

	PruneExpiredGifts();
	dbutil::Connection *conn = m_dbMgr->GetConnection(14);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	if (isFriend) {
		NearGiftSpotEntry friendGroupSpot;
		localSpots.push_back(friendGroupSpot);
		paf::string sql("SELECT rowid, user_id, update_time FROM tbl_friend LIMIT 100 ;");
		dbutil::RowidResult res;
		ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
		if (ret == 0) {
			if (res.m_rowCount > 100) {
				ret = NEAR_CORE_ERR_NOT_READY;
			} else {
				for (int i = 0; i < res.m_rowCount; ++i) {
					dbutil::RefPtr<dbutil::Record> rec;
					NearGiftUserInfo u;
					ret = res.OpenRecord(i, paf::string("user_id, update_time "), &rec);
					if (ret == 0)
						ret = getRecordString(rec, "user_id", &u.jid);
					if (ret == 0)
						ret = getRecordString(rec, "update_time", &u.date);
					if (ret != 0)
						break;
					users.push_back(u);
					userIds.push_back(u.jid);
				}
			}
		}
	} else if (spots != NULL) {
		for (paf::list<NearGiftSpotEntry>::iterator sIt = spots->begin();
		     sIt != spots->end(); ++sIt) {
			localSpots.push_back(*sIt);
			paf::string sql(
				"SELECT rowid, user_id, encounter_distance,reserved_int_01 "
				"FROM tbl_user WHERE gift_owner_flag = 1 "
				"AND encounter_latitude >=? AND encounter_latitude <=? "
				"AND encounter_longitude >=? AND encounter_longitude <=? "
				"AND update_time=? AND encounter_time=? ;");
			paf::vector<dbutil::Value> params;
			appendDoubleParam(params, (double)sIt->latitude - kGiftSpotCoordEps);
			appendDoubleParam(params, (double)sIt->latitude + kGiftSpotCoordEps);
			appendDoubleParam(params, (double)sIt->longitude - kGiftSpotCoordEps);
			appendDoubleParam(params, (double)sIt->longitude + kGiftSpotCoordEps);
			appendStringParam(params, sIt->checkinTime);
			appendStringParam(params, sIt->recordTime);
			dbutil::RowidResult res;
			ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
			if (ret != 0)
				break;
			if (res.m_rowCount > 10) {
				ret = NEAR_CORE_ERR_NOT_READY;
				break;
			}
			for (int i = 0; i < res.m_rowCount; ++i) {
				dbutil::RefPtr<dbutil::Record> rec;
				NearGiftUserInfo u;
				double dist = 0.0;
				ret = res.OpenRecord(
					i, paf::string("user_id, encounter_distance,reserved_int_01 "), &rec);
				if (ret == 0)
					ret = getRecordString(rec, "user_id", &u.jid);
				if (ret == 0)
					ret = getRecordDouble(rec, "encounter_distance", &dist);
				if (ret == 0) {
					u.accuracy = (float)dist;
					ret = getRecordInt64(rec, "reserved_int_01", &u.elapsedSec);
				}
				if (ret != 0)
					break;
				u.date = sIt->recordTime;
				if (!NearCoreNpListManager::GetInstance()->IsBlocked(u.jid.c_str())) {
					users.push_back(u);
					userIds.push_back(u.jid);
				}
			}
			if (ret != 0)
				break;
		}
	} else {
		ret = NEAR_CORE_ERR_INVALID_ARG;
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		return endRet;
	if (ret != 0)
		return ret;
	if (users.size() == 0)
		return 0;

	paf::list<NearUserGiftList> serverLists;
	ret = m_api->Connect(&session->http, false);
	if (ret == 0)
		ret = m_api->GetMultiGiftList(&session->http, &userIds, true, &serverLists);
	m_api->Disconnect(&session->http);
	if (ret != 0)
		return ret;

	paf::string nowStr;
	ret = getCurrentNetworkTimeString(&nowStr, 0, 0);
	if (ret != 0)
		return ret;

	paf::list<paf::string> friends;
	if (!isFriend) {
		ret = NearCoreNpListManager::GetInstance()->GetFriendList(&friends);
		if (ret != 0)
			return ret;
	}

	for (paf::list<NearGiftUserInfo>::iterator uIt = users.begin();
	     uIt != users.end() && *outAddedCount < maxCount; ++uIt) {
		paf::list<NearUserGiftList>::iterator gIt = serverLists.begin();
		while (gIt != serverLists.end()) {
			if (sce_paf_strcmp(uIt->jid.c_str(), gIt->jid.c_str()) == 0)
				break;
			++gIt;
		}
		if (gIt == serverLists.end())
			continue;

		bool userIsFriend = isFriend;
		if (!userIsFriend) {
			for (paf::list<paf::string>::iterator fIt = friends.begin();
			     fIt != friends.end(); ++fIt) {
				if (sce_paf_strcmp(uIt->jid.c_str(), fIt->c_str()) == 0) {
					userIsFriend = true;
					break;
				}
			}
		}

		NearSelectedGift selected;
		ret = SelectGiftFromUser(&(*uIt), &(*gIt), isFriend, userIsFriend,
					 0.0f, nowStr, &selected);
		if (ret != 0)
			return ret;
		if (selected.slot == 0)
			continue;

		ret = PruneOverflowGifts(1, selected.eligible ? 1 : 0);
		if (ret != 0 && ret != NEAR_GIFT_ERR_OVERFLOW)
			return ret;

		ret = RegisterAndDownloadGift(
			session, uIt->jid.c_str(), selected.slot,
			selected.npCommId.c_str(), selected.giftId,
			selected.ownerJid.c_str(), selected.date.c_str(),
			selected.eligible, selected.playerRelation,
			selected.lat, selected.lon, selected.accuracy,
			selected.elapsedSec);
		if (ret == NEAR_GIFT_ERR_BAD_COND) {
			ret = 0;
			continue;
		}
		if (ret != 0)
			return ret;
		if (selected.eligible) {
			++(*outAddedCount);
			if (!isFriend && localSpots.size() != 0) {
				if (localSpots.front().encounterCount == 0)
					firstSpotTime = uIt->jid;
				++localSpots.front().encounterCount;
			}
		}
	}

	if (!isFriend) {
		ret = beginDbTransaction(conn, 1);
		if (ret != 0)
			return ret;
		for (paf::list<NearGiftSpotEntry>::iterator sIt = localSpots.begin();
		     sIt != localSpots.end(); ++sIt) {
			paf::string sql;
			paf::vector<dbutil::Value> params;
			if (sIt->encounterCount > 0) {
				sql = formatString(
					"UPDATE tbl_spot SET find_event_flag=? , reserved_int_01=? , "
					"reserved_int_03=0 , reserved_text_03=? "
					"WHERE ROWID=? AND record_time=?;");
				appendIntParam(params, 1);
				appendIntParam(params, sIt->encounterCount);
				appendStringParam(params, firstSpotTime);
				appendInt64Param(params, sIt->rowid);
				appendStringParam(params, sIt->recordTime);
			} else {
				sql = formatString("UPDATE tbl_spot SET reserved_int_03=0 WHERE ROWID=?;");
				appendInt64Param(params, sIt->rowid);
			}
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;
		}
		int txRet = endDbTransaction(conn, ret);
		if (txRet != 0)
			return txRet;
	}
	return ret;
}
int NearGiftDownloader::FetchGiftInfoText(NearGiftSession *session, const char *ownerJid,
					  SceUInt8 slot, const char *npCommId, int giftId,
					  paf::string *outText)
{
	if (m_api == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (ownerJid == NULL || npCommId == NULL || outText == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearGiftDetail detail;
	NearGiftCondition cond;
	NearGiftInfo info;

	int ret = m_api->Connect(&session->http, false);
	if (ret == 0)
		ret = m_api->GetGiftInfo(&session->http, ownerJid, slot, npCommId, giftId, &detail);
	if (ret == 0)
		ret = m_api->Disconnect(&session->http);
	if (ret == 0)
		ret = nearDecodeGiftInfo(&info, detail.info);

	if (ret != 0) {
		m_api->Disconnect(&session->http);
		return ret;
	}

	paf::string decoded = paf::common::string_util::ToString(
		&info.extra[0], info.extra.size());
	*outText = decoded;
	return 0;
}

/* 0x8104434a */
int NearGiftDownloader::CanReceiveGift(const paf::string &ownerJid, const NearGiftSummary *gift,
				       bool isFriend, bool isAuto, const paf::string &nowStr,
				       float distanceKm, bool *inOutCheckProb,
				       bool *outAlreadyHave, bool *outEligible)
{
	dbutil::Connection *conn = m_dbMgr->GetConnection(14);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	NearGiftCondition cond;
	int ret = nearDecodeGiftCondition(&cond, gift->condition);
	if (ret != 0)
		return ret;

	*outEligible = false;
	*outAlreadyHave = false;
	if (gift->limited && gift->qty == 0)
		return 0;
	if (sce_paf_strcmp(nowStr.c_str(), gift->expire.c_str()) >= 0)
		return 0;
	if (cond.playerRelation != 0 &&
	    ((cond.playerRelation & 1) == 0 || !isAuto) &&
	    ((cond.playerRelation & 2) == 0 || !isFriend))
		return 0;
	float maxDist = (float)cond.duration;
	if (maxDist != 0.0f && distanceKm > maxDist)
		return 0;

	NearTitleFilter *filter = NearTitleFilter::GetInstance();
	if (filter == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (!filter->IsTitleAllowed(gift->titleId.c_str()) ||
	    filter->IsTitlePrivate(gift->titleId.c_str()))
		return 0;

	paf::string sql;
	paf::vector<dbutil::Value> params;
	dbutil::RowidResult res;

	if (gift->giftId >= 0) {
		sql = "SELECT rowid FROM tbl_np_comm_id WHERE np_comm_id =? ;";
		appendStringParam(params, gift->npCommId);
		ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;
		if (res.m_rowCount == 0)
			return 0;
	}

	sql.clear();
	params.clear();
	if ((gift->giftId & 0x40000000) != 0) {
		sql = "SELECT rowid FROM tbl_gift WHERE owner =? AND np_comm_id =? AND gift_id =? ;";
		appendStringParam(params, ownerJid);
		appendStringParam(params, gift->npCommId);
		appendIntParam(params, gift->giftId);
		ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;
		if (res.m_rowCount > 0) {
			*outAlreadyHave = true;
			return 0;
		}
	} else {
		sql = "SELECT rowid FROM tbl_gift WHERE np_comm_id =? AND gift_id =? ;";
		appendStringParam(params, gift->npCommId);
		appendIntParam(params, gift->giftId);
		ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;
		if (res.m_rowCount > 0)
			return 0;
	}

	if (cond.shareMode != 0 && (gift->giftId & 0x20000000) != 0) {
		int restricted = 0;
		if (sceNpManagerGetChatRestrictionFlag(&restricted) < 0 || restricted != 0)
			return 0;
	}

	if (*inOutCheckProb) {
		unsigned int roll = (unsigned int)sce_paf_rand() % 100u;
		if (cond.probability != 0 && (unsigned int)cond.probability <= roll) {
			*inOutCheckProb = false;
			return 0;
		}
	} else {
		*inOutCheckProb = true;
	}
	*outEligible = true;
	return 0;
}

/* 0x81044874 */
int NearGiftDownloader::SelectGiftFromUser(const NearGiftUserInfo *userInfo,
					   const NearUserGiftList *giftList,
					   bool isFriend, bool isAuto, float distanceKm,
					   const paf::string &nowStr,
					   NearSelectedGift *outSelected)
{
	outSelected->slot = 0;
	dbutil::Connection *conn = m_dbMgr->GetConnection(14);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	paf::list<paf::string> sortKeys;
	paf::list<const NearGiftSummary *> sortedGifts;

	NearUserGiftList *mutableList = const_cast<NearUserGiftList *>(giftList);
	for (paf::list<NearGiftSummary>::iterator it = mutableList->gifts.begin();
	     it != mutableList->gifts.end(); ++it) {
		NearGiftCondition cond;
		if (nearDecodeGiftCondition(&cond, it->condition) == 0) {
			paf::list<paf::string>::iterator kit = sortKeys.begin();
			paf::list<const NearGiftSummary *>::iterator git = sortedGifts.begin();
			while (kit != sortKeys.end()) {
				if (sce_paf_strcmp(kit->c_str(), cond.toTime.c_str()) < 0)
					break;
				++kit;
				++git;
			}
			sortKeys.insert(kit, cond.toTime);
			sortedGifts.insert(git, &(*it));
		}
	}

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	SceSize count = sortedGifts.size();
	paf::vector<SceUInt8> order;
	order.resize(count, (SceUInt8)0xFF);
	for (SceSize i = 0; i < count; ++i)
		order[i] = (SceUInt8)i;

	SceRtcTick tick;
	sceRtcGetCurrentTick(&tick);
	sce_paf_srand((unsigned int)tick.tick);
	for (SceUInt8 i = 0; i < (SceUInt8)count; ++i) {
		SceUInt8 pick = (SceUInt8)((unsigned int)sce_paf_rand() % (count - i));
		SceUInt8 tmp = order[pick];
		SceUInt8 last = (SceUInt8)(count - (i + 1));
		order[pick] = order[last];
		order[last] = tmp;
	}

	for (SceUInt8 i = 0; i < (SceUInt8)count; ++i) {
		paf::list<const NearGiftSummary *>::iterator git = sortedGifts.begin();
		for (SceUInt8 step = 0; step < order[i] && git != sortedGifts.end(); ++step)
			++git;
		if (git == sortedGifts.end())
			continue;

		const NearGiftSummary *gift = *git;
		bool checkProb = true;
		bool alreadyHave = false;
		bool eligible = false;
		ret = CanReceiveGift(userInfo->jid, gift, isFriend, isAuto, nowStr,
				     distanceKm, &checkProb, &alreadyHave, &eligible);
		if (ret != 0) {
			if (ret != NEAR_GIFT_ERR_BAD_COND)
				break;
			ret = 0;
			continue;
		}
		if (eligible) {
			outSelected->slot = gift->slot;
			outSelected->npCommId = gift->npCommId;
			outSelected->giftId = gift->giftId;
			outSelected->ownerJid = userInfo->jid;
			outSelected->date = userInfo->date;
			outSelected->lat = userInfo->lat;
			outSelected->eligible = true;
			outSelected->playerRelation = isFriend ? 2 : 1;
			outSelected->accuracy = userInfo->accuracy;
			outSelected->elapsedSec = userInfo->elapsedSec;
			break;
		}
		if (!checkProb) {
			outSelected->slot = gift->slot;
			outSelected->npCommId = gift->npCommId;
			outSelected->giftId = gift->giftId;
			outSelected->ownerJid = userInfo->jid;
			outSelected->date = userInfo->date;
			outSelected->lat = userInfo->lat;
			outSelected->eligible = false;
			outSelected->playerRelation = isFriend ? 2 : 1;
			outSelected->accuracy = 0;
			outSelected->elapsedSec = 0;
			break;
		}
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* --- C/internal factory wrappers for NearCore --- */

/* 0x8103df78 */
void *nearCreateGiftDownloader(void *locProvider, NearDbManager *dbMgr)
{
	return new NearGiftDownloader(static_cast<NearGiftServerApi *>(locProvider), dbMgr);
}

/* 0x8104252e */
void *nearCreateGiftSessionObj()
{
	return new NearGiftSession();
}

/* 0x8103dfce */
int nearOpenGiftSession(void *downloader, void *session, bool isBg)
{
	(void)isBg;
	NearGiftDownloader *self = static_cast<NearGiftDownloader *>(downloader);
	NearGiftSession *sess = static_cast<NearGiftSession *>(session);
	if (self->m_api == NULL || self->m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (sess == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return self->m_api->Connect(&sess->http, false);
}

/* 0x8103dffa */
int nearCloseGiftSession(void *downloader, void *session)
{
	NearGiftDownloader *self = static_cast<NearGiftDownloader *>(downloader);
	NearGiftSession *sess = static_cast<NearGiftSession *>(session);
	if (self->m_api == NULL || self->m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	return self->m_api->Disconnect(&sess->http);
}

/* 0x81043876 */
int nearGetGiftProgress(void *downloader, void *session, NearGiftDownloadProgress *outProgress)
{
	NearGiftDownloader *self = static_cast<NearGiftDownloader *>(downloader);
	NearGiftSession *sess = static_cast<NearGiftSession *>(session);
	if (self->m_api == NULL || self->m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	if (outProgress == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	NearGiftProgress progress;
	progress.bytes = 0;
	progress.total = 0;
	int ret = self->m_api->GetProgress(&sess->http, &progress);
	if (ret == 0) {
		outProgress->downloaded = progress.bytes;
		outProgress->total = progress.total;
	}
	return ret;
}

/* 0x810438e6 */
int nearCancelGiftSession(void *downloader, void *session)
{
	NearGiftDownloader *self = static_cast<NearGiftDownloader *>(downloader);
	NearGiftSession *sess = static_cast<NearGiftSession *>(session);
	if (self->m_api == NULL || self->m_dbMgr == NULL)
		return NEAR_CORE_ERR_NOT_READY;
	int authRet = sess->auth.cancel();
	int apiRet = self->m_api->Abort(&sess->http);
	if (authRet != 0)
		return authRet;
	return apiRet;
}
