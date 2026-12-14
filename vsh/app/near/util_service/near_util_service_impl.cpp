/*
 * SceNearUtilService RPC handlers and database/gift-file operations.
 */
#include "near_util_service.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include <vshbridge.h>
#include <file/localfile.h>
#include <image/image.h>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"
#include "../near_common/near_gift_path.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"

using namespace near_common;

extern "C" {
int sceRtcFormatRFC3339(char *pszDateTime, const SceRtcTick *pUtc, int iTimeZoneMinutes);
int sceRtcParseRFC3339(SceRtcTick *pUtc, const char *pszDateTime);
int SceNpManager_9554802B(const char *category, const char *msg, int flags);
}

static paf::list<NearUtilSession *> s_sessions;
static dbutil::Connection *s_dbConn = NULL;

static const signed char s_busyDelayTable[12] = {
	1, 2, 5, 10, 15, 20, 25, 25, 25, 50, 50, 100
};

static int nearUtilDbBusyHandler(void *arg, int count)
{
	(void)arg;
	int delayMs = (count >= 12) ? s_busyDelayTable[11] : s_busyDelayTable[count];
	sceKernelDelayThread(delayMs * 1000);
	return 1;
}

__attribute__((noinline))
static int nearUtilMapDbError(int err)
{
	switch (err) {
	case (int)0x80103205:
	case (int)0x8010320B:
	case (int)0x80103210:
	case (int)0x80103218:
	case (int)0x8010321A:
	case (int)0x80103D01:
	case (int)0x80103D02:
	case (int)0x80103D03:
	case (int)0x80103D04:
	case (int)0x80103D05:
	case (int)0x80103D06:
	case (int)0x80103D07:
	case (int)0x80103D08:
	case (int)0x80103D09:
	case (int)0x80103D0A:
	case (int)0x80103D0B:
	case (int)0x80103D0C:
	case (int)0x80103D0D:
	case (int)0x80103D0E:
	case (int)0x80103D0F:
	case (int)0x80103D10:
	case (int)0x80103D11:
	case (int)0x80103D12:
		return err;
	case NEAR_COMMON_ERROR_TYPE_MISMATCH:
		return NEAR_UTIL_ERR_DB_TYPE_MISMATCH;
	default:
		return err;
	}
}

__attribute__((noinline))
static int nearUtilEnsureDbOpen()
{
	if (s_dbConn != NULL)
		return 0;

	if (AppDataMount::GetInstance()->Mount(NULL) != 0)
		return NEAR_UTIL_ERR_APPDATA_MOUNT;

	paf::string dbPath;
	NearDbManager *mgr = NearDbManager::GetInstance();
	if (mgr == NULL)
		return NEAR_UTIL_ERR_DB_MANAGER;

	NearDbInitParam initParam;
	initParam.timeoutMs = -1;
	int ret = mgr->Initialize(&initParam);
	if (ret != 0) {
		delete mgr;
		return ret;
	}

	dbPath = mgr->GetDbPath();
	mgr->Finalize();
	delete mgr;

	s_dbConn = new dbutil::Connection();
	ret = s_dbConn->Open(dbPath, 0x10000002);
	if (ret != 0) {
		if (s_dbConn != NULL) {
			delete s_dbConn;
			s_dbConn = NULL;
		}
		return nearUtilMapDbError(ret);
	}

	ret = s_dbConn->SetBusyHandler(nearUtilDbBusyHandler, NULL);
	if (ret != 0) {
		if (s_dbConn != NULL) {
			s_dbConn->Close();
			delete s_dbConn;
			s_dbConn = NULL;
		}
		return nearUtilMapDbError(ret);
	}

	return 0;
}

__attribute__((noinline))
static int nearUtilRemoveSendingGiftFiles(const char *npCommId, SceNearGiftId giftId)
{
	paf::string path;
	int err = 0;

	path.clear();
	if (getSendingGiftImagePath(npCommId, giftId, &path) != 0) {
		err = NEAR_UTIL_ERR_REMOVE_IMG_PATH;
	} else {
		if (paf::LocalFile::Exists(path.c_str())) {
			int rmErr = removeFileWithPowerLock(path.c_str());
			if (rmErr != 0 && rmErr != (int)0x80AF5022)
				err = rmErr;
		}
		if (err == 0) {
			path.clear();
			if (getSendingGiftDataPath(npCommId, giftId, &path) != 0) {
				err = NEAR_UTIL_ERR_REMOVE_DAT_PATH;
			} else {
				if (paf::LocalFile::Exists(path.c_str())) {
					int rmErr = removeFileWithPowerLock(path.c_str());
					if (rmErr != 0 && rmErr != (int)0x80AF5022)
						err = rmErr;
				}
			}
		}
	}

	removeSendingGiftDir(npCommId);
	return err;
}

__attribute__((noinline))
static int nearUtilUpdateStatusTimestamp(int slot)
{
	paf::string sql;
	paf::vector<dbutil::Value> params;
	SceRtcTick tick;
	char dateTime[128];

	if (getCurrentNetworkTick(&tick) != 0)
		return 0;
	if (sceRtcFormatRFC3339(dateTime, &tick, 0) != 0)
		return 0;

	appendStringParam(params, dateTime);
	const char *col = (slot == 1) ? "reserved_text_04" : "reserved_text_03";
	sql = formatString("UPDATE tbl_status SET %s=?;", col);
	s_dbConn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	return 0;
}

__attribute__((noinline))
static int nearUtilReadMultiLangInfo(dbutil::RefPtr<dbutil::Record> record,
				     SceNearGiftInfo *outInfo)
{
	paf::vector<SceInt8> langs;
	paf::string valueStr;
	paf::string colName;
	SceInt8 lang = 0;
	int ret;

	static const char *const kLangCols[6] = {
		"multi_lang_01", "multi_lang_02", "multi_lang_03",
		"multi_lang_04", "multi_lang_05", "multi_lang_06",
	};

	for (int i = 0; i < 6; ++i) {
		ret = getRecordInt8(record, kLangCols[i], &lang);
		if (ret != 0)
			return ret;
		langs.push_back(lang);
	}

	ret = selectBestLanguage(langs, &lang);
	if (ret != 0)
		return ret;

	int langIdx = -1;
	for (SceSize i = 0; i < langs.size(); ++i) {
		if (langs[i] == lang) {
			langIdx = (int)i + 1;
			break;
		}
	}
	if (langIdx < 0)
		return NEAR_ERROR_INVALID_LANG;

	valueStr.clear();
	colName.clear();
	colName = formatString("multi_name_%02d", langIdx);
	ret = getRecordString(record, colName.c_str(), &valueStr);
	if (ret != 0)
		return ret;
	outInfo->giftNameLength = valueStr.size();
	sce_paf_snprintf(outInfo->giftName, SCE_NEAR_GIFT_NAME_MAX_LENGTH, valueStr.c_str());

	valueStr.clear();
	colName.clear();
	colName = formatString("multi_description_%02d", langIdx);
	ret = getRecordString(record, colName.c_str(), &valueStr);
	if (ret != 0)
		return ret;
	outInfo->giftDescriptionLength = valueStr.size();
	sce_paf_snprintf(outInfo->giftDescription, SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH,
			 valueStr.c_str());
	return 0;
}

__attribute__((noinline))
static int nearUtilRemoveReceivedGiftFiles(const char *npCommId, const char *ownerJid,
					   SceNearGiftId giftId)
{
	char mountPoint[16];
	if (TitleAppDataMount::GetInstance()->Mount(npCommId, mountPoint) != 0)
		return NEAR_UTIL_ERR_TITLE_MOUNT;

	paf::string path;
	int err = 0;

	path.clear();
	if (getReceivedGiftImagePath(ownerJid, giftId, &path) != 0) {
		err = NEAR_UTIL_ERR_REMOVE_IMG_PATH;
	} else {
		if (paf::LocalFile::Exists(path.c_str())) {
			int rmErr = removeFileWithPowerLock(path.c_str());
			if (rmErr != 0 && rmErr != (int)0x80AF5022)
				err = rmErr;
		}
		if (err == 0) {
			path.clear();
			if (getReceivedGiftDataPath(ownerJid, giftId, &path) != 0) {
				err = NEAR_UTIL_ERR_REMOVE_DAT_PATH;
			} else {
				if (paf::LocalFile::Exists(path.c_str())) {
					int rmErr = removeFileWithPowerLock(path.c_str());
					if (rmErr != 0 && rmErr != (int)0x80AF5022)
						err = rmErr;
				}
			}
		}
	}

	TitleAppDataMount::GetInstance()->Umount();
	return err;
}

__attribute__((noinline))
static int nearUtilPruneIgnoredGifts()
{
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;

	paf::string sql("SELECT rowid FROM tbl_gift WHERE get_flag = 0 ORDER BY get_time ASC;");
	int ret = s_dbConn->Execute(sql, 0, NULL, &result, NULL, NULL);
	if (ret != 0)
		return ret;

	if (result.m_rowids.size() < NEAR_UTIL_MAX_IGNORED_GIFTS + 1u)
		return 0;

	int deleteCount = (int)(result.m_rowids.size() - NEAR_UTIL_MAX_IGNORED_GIFTS);
	for (int i = 0; i < deleteCount; ++i) {
		ret = result.OpenRecord((int)i, paf::string("*"), &record);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		paf::string commIdStr;
		ret = getRecordString(record, "np_comm_id", &commIdStr);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		SceNpCommunicationId commId;
		ret = SceNpCommon_5BC54899(&commId, commIdStr.c_str());
		if (ret != 0)
			return ret;

		paf::string ownerJid;
		ret = getRecordString(record, "owner", &ownerJid);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		NpJid jid;
		SceSize needed = 0;
		SceNpId npId;
		ret = SceNpCommon_D2B9BCA8(&jid, ownerJid.c_str(), NULL, 0, &needed);
		if (ret < 0)
			return ret;
		if (needed == 0)
			return NEAR_UTIL_ERR_JID_CONVERT;

		char *buf = new char[needed];
		if (buf == NULL)
			return NEAR_UTIL_ERR_JID_CONVERT;

		ret = SceNpCommon_D2B9BCA8(&jid, ownerJid.c_str(), buf, needed, NULL);
		if (ret < 0) {
			delete[] buf;
			return ret;
		}
		ret = SceNpCommon_9B7CAA67(&npId, &jid);
		delete[] buf;
		if (ret < 0)
			return ret;

		SceNearGiftId giftId = 0;
		ret = getRecordUInt32(record, "gift_id", &giftId);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		ret = nearUtilDeleteDiscoveredGift(NULL, &commId, &npId, giftId);
		if (ret != 0)
			return ret;
	}

	return 0;
}

__attribute__((noinline))
static int nearUtilSetGiftImpl(SceUInt32 sdkVersion, const SceNpCommunicationId *commId,
			       const SceAppMgrAppStatus *appStatus,
			       const NearGiftRecord *record,
			       const SceNearGiftInfo2 *localizedInfos,
			       SceSize imageSize, const void *image,
			       SceSize dataSize, const void *data)
{
	dbutil::RefPtr<dbutil::Record> dbRecord;
	dbutil::RowidResult result;
	paf::string oldCommId;
	SceInt64 deleteRowId = 0;
	SceNearGiftId oldGiftId = 0;
	bool needDeleteOld = false;
	char commIdStr[16];
	char nowTimeStr[128];
	char toTimeStr[128];
	char sqlBuf[1024];

	if (paf::image::Image::DetectFormat((void *)image, imageSize) != paf::image::ImageFormat_Png)
		return SCE_NEAR_ERROR_INVALID_IMAGE;

	{
		paf::common::SharedPtr<paf::image::Image> img =
			paf::image::Image::Open((void *)image, imageSize, NULL,
						paf::image::ImageFormat_None);
		if (img.get() == NULL)
			return SCE_NEAR_ERROR_INVALID_IMAGE;

		paf::image::ImageExtent ext = img->GetExtent();
		if (ext.w != 128 || ext.h != 128)
			return SCE_NEAR_ERROR_INVALID_IMAGE;
		if (img->GetMode() != ImageMode_index8)
			return SCE_NEAR_ERROR_INVALID_IMAGE;
	}

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	ret = SceNpCommon_E426FEE8(commId, commIdStr, 13);
	if (ret != 0)
		return ret;

	SceRtcTick nowTick;
	if (getCurrentNetworkTick(&nowTick) != 0 ||
	    sceRtcFormatRFC3339(nowTimeStr, &nowTick, 0) != 0)
		return SCE_NEAR_ERROR_NETWORK_TIME_NOT_INITIALIZED;

	sce_paf_memset(toTimeStr, 0, sizeof(toTimeStr));
	bool hasToTime = false;
	const unsigned char *toTimeBytes =
		reinterpret_cast<const unsigned char *>(&record->condition.toTime);
	for (unsigned int i = 0; i < sizeof(SceDateTime); ++i) {
		if (toTimeBytes[i] != 0) {
			hasToTime = true;
			break;
		}
	}
	if (hasToTime) {
		SceRtcTick toTick;
		ret = sceRtcGetTick(&record->condition.toTime, &toTick);
		if (ret != 0)
			return ret;
		ret = sceRtcFormatRFC3339(toTimeStr, &toTick, 0);
		if (ret != 0)
			return ret;
	}

	{
		paf::vector<dbutil::Value> params;
		appendStringParam(params, appStatus->appName);
		appendStringParam(params, commIdStr);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
				 "SELECT rowid FROM tbl_send_gift WHERE title_id = ?OR np_comm_id = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0)
			return nearUtilMapDbError(ret);
	}

	if (result.m_rowids.size() != 0) {
		ret = result.OpenRecord(0, paf::string("rowid,np_comm_id,gift_id"), &dbRecord);
		if (ret != 0)
			return nearUtilMapDbError(ret);
		ret = getRecordInt64(dbRecord, "rowid", &deleteRowId);
		if (ret != 0)
			return nearUtilMapDbError(ret);
		ret = getRecordString(dbRecord, "np_comm_id", &oldCommId);
		if (ret != 0)
			return nearUtilMapDbError(ret);
		ret = getRecordUInt32(dbRecord, "gift_id", &oldGiftId);
		if (ret != 0)
			return nearUtilMapDbError(ret);
		needDeleteOld = true;
	} else {
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf), "SELECT rowid FROM tbl_send_gift;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), 0, NULL, &result, NULL, NULL);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		if ((int)result.m_rowids.size() >= NEAR_UTIL_MAX_SEND_GIFTS) {
			sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
					 "SELECT rowid FROM tbl_send_gift ORDER BY update_time ASC LIMIT 1;");
			ret = s_dbConn->Execute(paf::string(sqlBuf), 0, NULL, &result, NULL, NULL);
			if (ret != 0)
				return nearUtilMapDbError(ret);

			ret = result.OpenRecord(0, paf::string("rowid,np_comm_id,gift_id"), &dbRecord);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			ret = getRecordInt64(dbRecord, "rowid", &deleteRowId);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			ret = getRecordString(dbRecord, "np_comm_id", &oldCommId);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			ret = getRecordUInt32(dbRecord, "gift_id", &oldGiftId);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			needDeleteOld = true;
		}
	}

	ret = s_dbConn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return nearUtilMapDbError(ret);

	if (needDeleteOld) {
		ret = nearUtilRemoveSendingGiftFiles(oldCommId.c_str(), oldGiftId);
		if (ret != 0) {
			s_dbConn->Rollback();
			return ret;
		}
		paf::vector<dbutil::Value> delParams;
		appendInt64Param(delParams, deleteRowId);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf), "DELETE FROM tbl_send_gift WHERE rowid = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)delParams.size(), &delParams[0],
					NULL, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	{
		paf::vector<dbutil::Value> insParams;
		if (localizedInfos != NULL) {
			appendStringParam(insParams, nowTimeStr);
			appendIntParam(insParams, (int)record->version);
			appendStringParam(insParams, commIdStr);
			appendStringParam(insParams, appStatus->appName);
			appendIntParam(insParams, (int)record->giftId);
			appendStringParam(insParams, record->giftInfo.giftName);
			appendStringParam(insParams, record->giftInfo.giftDescription);
			appendIntParam(insParams, (int)imageSize);
			appendIntParam(insParams, (int)dataSize);
			appendIntParam(insParams, (int)record->units);
			appendIntParam(insParams, (int)record->condition.radius);
			appendIntParam(insParams, (int)record->condition.duration);
			appendIntParam(insParams, (int)record->condition.probability);
			appendIntParam(insParams, (int)record->condition.receiverAttrs.playerRelation);
			appendIntParam(insParams, 1);
			for (int i = 0; i < NEAR_LOCALIZED_GIFT_INFO_COUNT; ++i)
				appendIntParam(insParams, (int)localizedInfos[i].lang);
			for (int i = 0; i < NEAR_LOCALIZED_GIFT_INFO_COUNT; ++i)
				appendStringParam(insParams, localizedInfos[i].giftName);
			for (int i = 0; i < NEAR_LOCALIZED_GIFT_INFO_COUNT; ++i)
				appendStringParam(insParams, localizedInfos[i].giftDescription);
			appendUIntParam(insParams, sdkVersion);
			appendStringParam(insParams, toTimeStr);
			sce_paf_snprintf(
				sqlBuf, sizeof(sqlBuf),
				"INSERT INTO tbl_send_gift ( post_time, update_time, version, "
				"np_comm_id, title_id, gift_id, name, description, thumbnail_size, "
				"data_size, units, radius, duration, probability, "
				"receiver_relation, multi_lang_flag, multi_lang_01, multi_lang_02, "
				"multi_lang_03, multi_lang_04, multi_lang_05, multi_lang_06, "
				"multi_name_01, multi_name_02, multi_name_03, multi_name_04, "
				"multi_name_05, multi_name_06, multi_description_01, "
				"multi_description_02, multi_description_03, multi_description_04, "
				"multi_description_05, multi_description_06, reserved_int_01, "
				"to_time, from_time ) VALUES ( null, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
				"?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
				"?, ?, ?, ?, ?, '');");
		} else {
			appendStringParam(insParams, nowTimeStr);
			appendIntParam(insParams, (int)record->version);
			appendStringParam(insParams, commIdStr);
			appendStringParam(insParams, appStatus->appName);
			appendIntParam(insParams, (int)record->giftId);
			appendStringParam(insParams, record->giftInfo.giftName);
			appendStringParam(insParams, record->giftInfo.giftDescription);
			appendIntParam(insParams, (int)imageSize);
			appendIntParam(insParams, (int)dataSize);
			appendIntParam(insParams, (int)record->units);
			appendIntParam(insParams, (int)record->condition.radius);
			appendIntParam(insParams, (int)record->condition.duration);
			appendIntParam(insParams, (int)record->condition.probability);
			appendIntParam(insParams, (int)record->condition.receiverAttrs.playerRelation);
			appendUIntParam(insParams, sdkVersion);
			appendStringParam(insParams, toTimeStr);
			sce_paf_snprintf(
				sqlBuf, sizeof(sqlBuf),
				"INSERT INTO tbl_send_gift ( post_time, update_time, version, "
				"np_comm_id, title_id, gift_id, name, description, thumbnail_size, "
				"data_size, units, radius, duration, probability, "
				"receiver_relation, reserved_int_01, to_time, from_time ) "
				"VALUES ( null, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, '');");
		}

		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)insParams.size(), &insParams[0],
					NULL, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	nearUtilUpdateStatusTimestamp(1);

	ret = s_dbConn->Commit();
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	{
		paf::string filePath;
		if (ensureSendingGiftDir(commIdStr) != 0)
			return NEAR_UTIL_ERR_CREATE_IMG_PATH;

		filePath.clear();
		if (getSendingGiftImagePath(commIdStr, record->giftId, &filePath) != 0)
			return NEAR_UTIL_ERR_CREATE_IMG_PATH;

		ret = powerLock();
		if (ret != 0)
			return ret;

		SceUID fd = sceIoOpen(filePath.c_str(), SCE_O_WRONLY | SCE_O_CREAT, 6);
		if (fd >= 0) {
			SceSSize written = sceIoWrite(fd, image, imageSize);
			if (written >= 0)
				ret = (written != (SceSSize)imageSize) ? NEAR_UTIL_ERR_WRITE_IMG_SHORT : 0;
			else
				ret = (int)written;
			sceIoClose(fd);
			powerUnlock();
		} else {
			ret = fd;
			powerUnlock();
		}
		if (ret != 0)
			return ret;

		filePath.clear();
		if (getSendingGiftDataPath(commIdStr, record->giftId, &filePath) != 0)
			return NEAR_UTIL_ERR_CREATE_DAT_PATH;

		ret = powerLock();
		if (ret != 0)
			return ret;

		fd = sceIoOpen(filePath.c_str(), SCE_O_WRONLY | SCE_O_CREAT, 6);
		if (fd >= 0) {
			SceSSize written = sceIoWrite(fd, data, dataSize);
			if (written >= 0)
				ret = (written != (SceSSize)dataSize) ? NEAR_UTIL_ERR_WRITE_DAT_SHORT : 0;
			else
				ret = (int)written;
			sceIoClose(fd);
			powerUnlock();
		} else {
			ret = fd;
			powerUnlock();
		}
		if (ret != 0)
			return ret;
	}

	char timeLog[20];
	if (hasToTime) {
		sce_paf_snprintf(timeLog, 17, "%04d%02d%02d %02d:%02d",
				 record->condition.toTime.year,
				 record->condition.toTime.month,
				 record->condition.toTime.day,
				 record->condition.toTime.hour,
				 record->condition.toTime.minute);
	} else {
		sce_paf_snprintf(timeLog, 17, "--");
	}

	char ugcTag[8];
	sce_paf_memset(ugcTag, 0, 5);
	if (sdkVersion >= NEAR_SDK_GIFT_ID_CHECK_VERSION && (record->giftId & 0x20000000u) != 0)
		sce_paf_snprintf(ugcTag, 5, " UGC");

	char logBuf[136];
	sce_paf_snprintf(
		logBuf, 129,
		"\nCID=%s\nVer=0x%08x\nGID=0x%08x%s\nRad=%-6d\nDur=%-6d\nPrb=%-3d\nRec=0x%02x\nUnt=0x%08x\n%s",
		commIdStr, record->version, record->giftId, ugcTag,
		record->condition.radius, record->condition.duration,
		record->condition.probability, record->condition.receiverAttrs.playerRelation,
		record->units, timeLog);
	SceNpManager_9554802B("Near", logBuf, 0);
	return 0;
}

int nearUtilGetSessionCount()
{
	return (int)s_sessions.size();
}

NearUtilSession *nearUtilFindSession(IPMI::Session *session)
{
	for (paf::list<NearUtilSession *>::iterator it = s_sessions.begin();
	     it != s_sessions.end(); ++it) {
		if ((*it)->session == session)
			return *it;
	}
	return NULL;
}

int nearUtilCreateSession(NearUtilSession **outSession)
{
	if (s_sessions.size() >= NEAR_UTIL_MAX_SESSIONS)
		return -102;

	NearUtilSession *entry = new NearUtilSession;
	if (entry == NULL)
		return -7;

	entry->session = NULL;
	s_sessions.push_back(entry);
	*outSession = entry;
	return 0;
}

__attribute__((noinline))
void nearUtilDestroySession(NearUtilSession *session)
{
	for (paf::list<NearUtilSession *>::iterator it = s_sessions.begin();
	     it != s_sessions.end(); ++it) {
		if (*it == session) {
			if (session->session != NULL)
				sce_paf_free(session->session);
			delete session;
			s_sessions.erase(it);
			return;
		}
	}
}

int nearUtilInitService()
{
	return 0;
}

int nearUtilTermService()
{
	while (s_sessions.size() != 0) {
		NearUtilSession *entry = s_sessions.front();
		s_sessions.pop_front();
		nearUtilDestroySession(entry);
	}
	if (s_dbConn != NULL) {
		s_dbConn->Close();
		delete s_dbConn;
		s_dbConn = NULL;
	}
	return AppDataMount::GetInstance()->Umount();
}

int nearUtilRegisterApp(IPMI::Session *session, const SceNpCommunicationId *commId,
			const SceAppMgrAppStatus *appStatus, SceUInt32 version)
{
	(void)session;
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	SceInt64 deleteRowId = 0;
	bool needDelete = false;
	char commIdStr[16];
	char nowTimeStr[128];
	char logBuf[128];
	char sqlBuf[256];

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	ret = SceNpCommon_E426FEE8(commId, commIdStr, 13);
	if (ret != 0)
		return ret;

	SceRtcTick nowTick;
	if (getCurrentNetworkTick(&nowTick) != 0 ||
	    sceRtcFormatRFC3339(nowTimeStr, &nowTick, 0) != 0)
		return SCE_NEAR_ERROR_NETWORK_TIME_NOT_INITIALIZED;

	{
		paf::vector<dbutil::Value> params;
		appendStringParam(params, appStatus->appName);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
				 "SELECT rowid FROM tbl_np_comm_id WHERE title_id = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		if (result.m_rowids.size() != 0) {
			ret = result.OpenRecord(0, paf::string("rowid"), &record);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			ret = getRecordInt64(record, "rowid", &deleteRowId);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			needDelete = true;
		}
	}

	if (!needDelete) {
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf), "SELECT rowid FROM tbl_np_comm_id;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), 0, NULL, &result, NULL, NULL);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		if (result.m_rowids.size() >= NEAR_UTIL_MAX_COMM_IDS) {
			sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
					 "SELECT rowid FROM tbl_np_comm_id ORDER BY registration_time ASC LIMIT 1;");
			ret = s_dbConn->Execute(paf::string(sqlBuf), 0, NULL, &result, NULL, NULL);
			if (ret != 0)
				return nearUtilMapDbError(ret);

			ret = result.OpenRecord(0, paf::string("rowid"), &record);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			ret = getRecordInt64(record, "rowid", &deleteRowId);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			needDelete = true;
		}
	}

	ret = s_dbConn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return nearUtilMapDbError(ret);

	if (needDelete) {
		paf::vector<dbutil::Value> delParams;
		appendInt64Param(delParams, deleteRowId);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
				 "DELETE FROM tbl_np_comm_id WHERE rowid = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)delParams.size(), &delParams[0],
					NULL, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	{
		paf::vector<dbutil::Value> insParams;
		appendStringParam(insParams, commIdStr);
		appendStringParam(insParams, appStatus->appName);
		appendIntParam(insParams, (int)version);
		appendStringParam(insParams, nowTimeStr);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
				 "INSERT INTO tbl_np_comm_id ( np_comm_id, title_id, version, "
				 "registration_time ) VALUES ( ?, ?, ?, ?);");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)insParams.size(), &insParams[0],
					NULL, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	ret = s_dbConn->Commit();
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	sce_paf_snprintf(logBuf, sizeof(logBuf), "\n%s,\n0x%08x", commIdStr, version);
	SceNpManager_9554802B("Near", logBuf, 0);
	return 0;
}

int nearUtilSetGift(IPMI::Session *session, SceUInt32 sdkVersion,
		    const SceNpCommunicationId *commId, const SceAppMgrAppStatus *appStatus,
		    const NearGiftRecord *record, SceSize imageSize, const void *image,
		    SceSize dataSize, const void *data)
{
	(void)session;
	return nearUtilSetGiftImpl(sdkVersion, commId, appStatus, record, NULL,
				   imageSize, image, dataSize, data);
}

int nearUtilSetGift2(IPMI::Session *session, SceUInt32 sdkVersion,
		     const SceNpCommunicationId *commId, const SceAppMgrAppStatus *appStatus,
		     const NearGiftRecord *record, const SceNearGiftInfo2 *localizedInfos,
		     SceSize imageSize, const void *image, SceSize dataSize, const void *data)
{
	(void)session;
	return nearUtilSetGiftImpl(sdkVersion, commId, appStatus, record, localizedInfos,
				   imageSize, image, dataSize, data);
}

int nearUtilDeleteGift(IPMI::Session *session, const SceNpCommunicationId *commId,
		       const SceAppMgrAppStatus *appStatus, SceNearGiftId giftId)
{
	(void)session;
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	char commIdStr[16];
	char sqlBuf[256];

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	ret = SceNpCommon_E426FEE8(commId, commIdStr, 13);
	if (ret != 0)
		return ret;

	ret = nearUtilRemoveSendingGiftFiles(commIdStr, giftId);
	if (ret != 0)
		return ret;

	ret = s_dbConn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return nearUtilMapDbError(ret);

	{
		paf::vector<dbutil::Value> params;
		appendStringParam(params, commIdStr);
		appendStringParam(params, appStatus->appName);
		appendIntParam(params, (int)giftId);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
				 "SELECT rowid FROM tbl_send_gift WHERE np_comm_id = ? AND title_id = ? AND gift_id = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	if (result.m_rowids.size() == 0) {
		s_dbConn->Rollback();
		return 0;
	}

	ret = result.OpenRecord(0, paf::string("rowid"), &record);
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	SceInt64 rowId = 0;
	ret = getRecordInt64(record, "rowid", &rowId);
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	{
		paf::vector<dbutil::Value> delParams;
		appendInt64Param(delParams, rowId);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf), "DELETE FROM tbl_send_gift WHERE rowid = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)delParams.size(), &delParams[0],
					NULL, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	nearUtilUpdateStatusTimestamp(1);

	ret = s_dbConn->Commit();
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}
	return 0;
}

int nearUtilGetGift(IPMI::Session *session, const SceNpCommunicationId *commId,
		    const SceAppMgrAppStatus *appStatus, SceUInt32 version,
		    NearGiftRecord *outRecord, NearGiftPayload *outPayload)
{
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	paf::string textVal;
	int multiLangFlag = 0;
	char commIdStr[16];
	char sqlBuf[512];

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	ret = SceNpCommon_E426FEE8(commId, commIdStr, 13);
	if (ret != 0)
		return ret;

	{
		paf::vector<dbutil::Value> params;
		appendStringParam(params, commIdStr);
		appendStringParam(params, appStatus->appName);
		appendIntParam(params, (int)version);
		sce_paf_snprintf(
			sqlBuf, sizeof(sqlBuf),
			"SELECT rowid FROM tbl_send_gift WHERE np_comm_id = ? AND title_id = ? AND version <= ? ORDER BY update_time DESC LIMIT 1;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0)
			return nearUtilMapDbError(ret);
	}

	if (result.m_rowids.size() == 0)
		return 0;

	int err = 0;
	do {
		ret = result.OpenRecord(0, paf::string("*"), &record);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}

		ret = getRecordUInt32(record, "version", &outRecord->version);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		ret = getRecordUInt32(record, "gift_id", &outRecord->giftId);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		ret = getRecordInt(record, "multi_lang_flag", &multiLangFlag);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}

		if (multiLangFlag != 0) {
			ret = nearUtilReadMultiLangInfo(record, &outRecord->giftInfo);
			if (ret != 0) {
				err = nearUtilMapDbError(ret);
				break;
			}
		} else {
			textVal.clear();
			ret = getRecordString(record, "name", &textVal);
			if (ret != 0) {
				err = nearUtilMapDbError(ret);
				break;
			}
			outRecord->giftInfo.giftNameLength = textVal.size();
			sce_paf_snprintf(outRecord->giftInfo.giftName, SCE_NEAR_GIFT_NAME_MAX_LENGTH,
					 textVal.c_str());

			textVal.clear();
			ret = getRecordString(record, "description", &textVal);
			if (ret != 0) {
				err = nearUtilMapDbError(ret);
				break;
			}
			outRecord->giftInfo.giftDescriptionLength = textVal.size();
			sce_paf_snprintf(outRecord->giftInfo.giftDescription,
					 SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH, textVal.c_str());
		}

		ret = getRecordUInt16(record, "duration", &outRecord->condition.duration);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		ret = getRecordUInt8(record, "probability", &outRecord->condition.probability);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		ret = getRecordUInt32(record, "receiver_relation",
			&outRecord->condition.receiverAttrs.playerRelation);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		ret = getRecordUInt16(record, "radius", &outRecord->condition.radius);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}

		textVal.clear();
		ret = getRecordString(record, "to_time", &textVal);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		if (textVal.empty()) {
			sce_paf_memset(&outRecord->condition.toTime, 0, 4);
		} else {
			SceRtcTick tick;
			err = sceRtcParseRFC3339(&tick, textVal.c_str());
			if (err != 0)
				break;
			err = sceRtcSetTick(&outRecord->condition.toTime, &tick);
			if (err != 0)
				break;
		}

		ret = getRecordUInt32(record, "units", &outRecord->units);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}

		textVal.clear();
		ret = getRecordString(record, "post_time", &textVal);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		outRecord->giftStatus = textVal.empty()
			? SCE_NEAR_GIFT_STATUS_REGISTERED : SCE_NEAR_GIFT_STATUS_POSTED;

		sce_paf_memset(outRecord->imagePath, 0, sizeof(outRecord->imagePath));
		sce_paf_memset(outRecord->dataPath, 0, sizeof(outRecord->dataPath));

		{
			SceUInt32 giftId = outRecord->giftId;
			paf::string path;
			path.clear();
			if (getSendingGiftImagePath(commIdStr, giftId, &path) != 0) {
				err = NEAR_UTIL_ERR_PATH_TOO_LONG;
				break;
			}
			if (path.size() >= sizeof(outRecord->imagePath)) {
				err = NEAR_UTIL_ERR_PATH_TOO_LONG;
				break;
			}
			sce_paf_snprintf(outRecord->imagePath, sizeof(outRecord->imagePath), path.c_str());

			path.clear();
			if (getSendingGiftDataPath(commIdStr, giftId, &path) != 0) {
				err = NEAR_UTIL_ERR_PATH_TOO_LONG;
				break;
			}
			if (path.size() >= sizeof(outRecord->dataPath)) {
				err = NEAR_UTIL_ERR_PATH_TOO_LONG;
				break;
			}
			sce_paf_snprintf(outRecord->dataPath, sizeof(outRecord->dataPath), path.c_str());
		}

		ret = getRecordUInt32(record, "thumbnail_size", &outPayload->imageSize);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		if (outPayload->imageSize > SCE_NEAR_GIFT_IMAGE_MAX_SIZE)
			outPayload->imageSize = SCE_NEAR_GIFT_IMAGE_MAX_SIZE;

		ret = getRecordUInt32(record, "data_size", &outPayload->dataSize);
		if (ret != 0) {
			err = nearUtilMapDbError(ret);
			break;
		}
		if (outPayload->dataSize > SCE_NEAR_GIFT_DATA_MAX_SIZE)
			outPayload->dataSize = SCE_NEAR_GIFT_DATA_MAX_SIZE;

		{
			SceUID fd = sceIoOpen(outRecord->imagePath, SCE_O_RDONLY, 0);
			int readBytes = fd;
			if (fd >= 0) {
				readBytes = sceIoPread(fd, outPayload->image, outPayload->imageSize, 0);
				sceIoClose(fd);
			}
			if (readBytes < 0) {
				err = NEAR_UTIL_ERR_FILE_MISSING;
				break;
			}
			if ((SceUInt32)readBytes != outPayload->imageSize)
				outPayload->imageSize = (SceUInt32)readBytes;

			fd = sceIoOpen(outRecord->dataPath, SCE_O_RDONLY, 0);
			readBytes = fd;
			if (fd >= 0) {
				readBytes = sceIoPread(fd, outPayload->data, outPayload->dataSize, 0);
				sceIoClose(fd);
			}
			if (readBytes < 0) {
				err = NEAR_UTIL_ERR_FILE_MISSING;
				break;
			}
			if ((SceUInt32)readBytes != outPayload->dataSize)
				outPayload->dataSize = (SceUInt32)readBytes;
		}

	} while (0);

	if (err != 0) {
		if (err == NEAR_UTIL_ERR_FILE_MISSING) {
			nearUtilDeleteGift(session, commId, appStatus, outRecord->giftId);
			err = 0;
		}
		return err;
	}
	return 1;
}

int nearUtilGetDiscoveredGifts(IPMI::Session *session, const SceNpCommunicationId *commId,
			       SceUInt32 version, SceUInt32 maxCount, SceUInt32 *outCount,
			       NearGiftRecord *outRecords)
{
	(void)session;
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	char commIdStr[16];
	char sqlBuf[512];

	if (vshSblAimgrIsDolce() != 0) {
		*outCount = 0;
		return 0;
	}

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	ret = SceNpCommon_E426FEE8(commId, commIdStr, 13);
	if (ret != 0)
		return ret;

	{
		paf::vector<dbutil::Value> params;
		appendStringParam(params, commIdStr);
		appendIntParam(params, (int)version);
		sce_paf_snprintf(
			sqlBuf, sizeof(sqlBuf),
			"SELECT rowid FROM tbl_gift WHERE np_comm_id = ? AND version <= ? AND get_flag <> 0 ORDER BY get_time DESC;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0)
			return nearUtilMapDbError(ret);
	}

	SceUInt32 totalCount = result.m_rowids.size();
	*outCount = 0;
	if (totalCount == 0)
		return 0;

	SceRtcTick nowTick;
	if (getCurrentNetworkTick(&nowTick) != 0)
		return SCE_NEAR_ERROR_NETWORK_TIME_NOT_INITIALIZED;

	paf::string ownerJid;
	paf::string textVal;

	for (SceUInt32 i = 0; i < totalCount; ++i) {
		NearGiftRecord *dst = &outRecords[*outCount];

		ret = result.OpenRecord((int)i, paf::string("*"), &record);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		ownerJid.clear();
		ret = getRecordString(record, "owner", &ownerJid);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		NpJid jid;
		SceSize needed = 0;
		ret = SceNpCommon_D2B9BCA8(&jid, ownerJid.c_str(), NULL, 0, &needed);
		if (ret < 0)
			return ret;
		if (needed == 0)
			return NEAR_UTIL_ERR_JID_CONVERT;

		char *buf = new char[needed];
		if (buf == NULL)
			return NEAR_UTIL_ERR_JID_CONVERT;

		ret = SceNpCommon_D2B9BCA8(&jid, ownerJid.c_str(), buf, needed, NULL);
		if (ret < 0) {
			delete[] buf;
			return ret;
		}
		ret = SceNpCommon_9B7CAA67(&dst->senderNpId, &jid);
		delete[] buf;
		if (ret < 0)
			return ret;

		int multiLangFlag = 0;
		if ((ret = getRecordUInt32(record, "version", &dst->version)) != 0 ||
		    (ret = getRecordUInt32(record, "gift_id", &dst->giftId)) != 0 ||
		    (ret = getRecordInt(record, "multi_lang_flag", &multiLangFlag)) != 0)
			return nearUtilMapDbError(ret);

		if (multiLangFlag != 0) {
			ret = nearUtilReadMultiLangInfo(record, &dst->giftInfo);
			if (ret != 0)
				return nearUtilMapDbError(ret);
		} else {
			textVal.clear();
			ret = getRecordString(record, "name", &textVal);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			dst->giftInfo.giftNameLength = textVal.size();
			sce_paf_snprintf(dst->giftInfo.giftName, SCE_NEAR_GIFT_NAME_MAX_LENGTH,
					 textVal.c_str());

			textVal.clear();
			ret = getRecordString(record, "description", &textVal);
			if (ret != 0)
				return nearUtilMapDbError(ret);
			dst->giftInfo.giftDescriptionLength = textVal.size();
			sce_paf_snprintf(dst->giftInfo.giftDescription,
					 SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH, textVal.c_str());
		}

		int dbStatus = 0;
		ret = getRecordInt(record, "status", &dbStatus);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		if (dbStatus == 1)
			dst->discoveredStatus = SCE_NEAR_GIFT_STATUS_DISCOVERED;
		else if (dbStatus == 2)
			dst->discoveredStatus = SCE_NEAR_GIFT_STATUS_RECEIVED;
		else
			continue;

		textVal.clear();
		ret = getRecordString(record, "expire_time", &textVal);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		SceRtcTick expireTick;
		ret = sceRtcParseRFC3339(&expireTick, textVal.c_str());
		if (ret != 0)
			return ret;

		if (sceRtcCompareTick(&nowTick, &expireTick) > 0)
			dst->discoveredStatus = SCE_NEAR_GIFT_STATUS_EXPIRED;

		paf::string relPath;
		relPath.clear();
		if (buildReceivedGiftRelPath(ownerJid.c_str(), dst->giftId, &relPath) != 0)
			return NEAR_UTIL_ERR_PATH_TOO_LONG;
		relPath += ".png";
		if (relPath.size() >= sizeof(dst->imagePath))
			return NEAR_UTIL_ERR_PATH_TOO_LONG;
		sce_paf_snprintf(dst->imagePath, sizeof(dst->imagePath), relPath.c_str());

		relPath.clear();
		if (buildReceivedGiftRelPath(ownerJid.c_str(), dst->giftId, &relPath) != 0)
			return NEAR_UTIL_ERR_PATH_TOO_LONG;
		relPath += ".gft";
		if (relPath.size() >= sizeof(dst->dataPath))
			return NEAR_UTIL_ERR_PATH_TOO_LONG;
		sce_paf_snprintf(dst->dataPath, sizeof(dst->dataPath), relPath.c_str());

		dst->discoveringId = i + 1;
		(*outCount)++;
		if (*outCount == maxCount)
			break;
	}

	return 0;
}

int nearUtilDeleteDiscoveredGift(IPMI::Session *session, const SceNpCommunicationId *commId,
				 const SceNpId *senderNpId, SceNearGiftId giftId)
{
	(void)session;
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	char commIdStr[16];
	char ownerJid[1024];
	char sqlBuf[264];

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	ret = SceNpCommon_E426FEE8(commId, commIdStr, 13);
	if (ret != 0)
		return ret;

	sce_paf_memset(ownerJid, 0, sizeof(ownerJid));
	SceSize needed = 0;
	ret = SceNpCommon_40CC4D15(NULL, senderNpId, NULL, 0, &needed);
	if (ret < 0)
		return ret;
	if (needed == 0)
		return NEAR_UTIL_ERR_JID_CONVERT;

	char *buf = new char[needed];
	if (buf == NULL)
		return NEAR_UTIL_ERR_JID_CONVERT;

	NpJid jid;
	ret = SceNpCommon_40CC4D15(&jid, senderNpId, buf, needed, NULL);
	if (ret < 0) {
		delete[] buf;
		return ret;
	}
	jid.resource = NULL;
	ret = SceNpCommon_85699AE2(&jid, NULL, 0, &needed);
	if (ret < 0) {
		delete[] buf;
		return ret;
	}
	if (needed > sizeof(ownerJid)) {
		delete[] buf;
		return NEAR_UTIL_ERR_JID_CONVERT;
	}
	ret = SceNpCommon_85699AE2(&jid, ownerJid, needed, NULL);
	delete[] buf;
	if (ret < 0)
		return ret;

	ret = nearUtilRemoveReceivedGiftFiles(commIdStr, ownerJid, giftId);
	if (ret != 0)
		return ret;

	ret = s_dbConn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return nearUtilMapDbError(ret);

	{
		paf::vector<dbutil::Value> params;
		appendStringParam(params, commIdStr);
		appendStringParam(params, ownerJid);
		appendIntParam(params, (int)giftId);
		sce_paf_snprintf(sqlBuf, 256,
				 "SELECT rowid FROM tbl_gift WHERE np_comm_id = ? AND owner = ? AND gift_id = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	if (result.m_rowids.size() == 0) {
		s_dbConn->Rollback();
		return 0;
	}

	ret = result.OpenRecord(0, paf::string("rowid"), &record);
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	SceInt64 rowId = 0;
	ret = getRecordInt64(record, "rowid", &rowId);
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	{
		paf::vector<dbutil::Value> delParams;
		appendInt64Param(delParams, rowId);
		sce_paf_snprintf(sqlBuf, 256, "DELETE FROM tbl_gift WHERE rowid = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)delParams.size(), &delParams[0],
					NULL, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	nearUtilUpdateStatusTimestamp(2);

	ret = s_dbConn->Commit();
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}
	return 0;
}

int nearUtilIgnoreDiscoveredGift(IPMI::Session *session, const SceNpCommunicationId *commId,
				 const SceNpId *senderNpId, SceNearGiftId giftId)
{
	(void)session;
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	char commIdStr[16];
	char ownerJid[1024];
	char sqlBuf[264];

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	ret = nearUtilPruneIgnoredGifts();
	if (ret != 0)
		return ret;

	ret = SceNpCommon_E426FEE8(commId, commIdStr, 13);
	if (ret != 0)
		return ret;

	sce_paf_memset(ownerJid, 0, sizeof(ownerJid));
	SceSize needed = 0;
	ret = SceNpCommon_40CC4D15(NULL, senderNpId, NULL, 0, &needed);
	if (ret < 0)
		return ret;
	if (needed == 0)
		return NEAR_UTIL_ERR_JID_CONVERT;

	char *buf = new char[needed];
	if (buf == NULL)
		return NEAR_UTIL_ERR_JID_CONVERT;

	NpJid jid;
	ret = SceNpCommon_40CC4D15(&jid, senderNpId, buf, needed, NULL);
	if (ret < 0) {
		delete[] buf;
		return ret;
	}
	jid.resource = NULL;
	ret = SceNpCommon_85699AE2(&jid, NULL, 0, &needed);
	if (ret < 0) {
		delete[] buf;
		return ret;
	}
	if (needed > sizeof(ownerJid)) {
		delete[] buf;
		return NEAR_UTIL_ERR_JID_CONVERT;
	}
	ret = SceNpCommon_85699AE2(&jid, ownerJid, needed, NULL);
	delete[] buf;
	if (ret < 0)
		return ret;

	ret = nearUtilRemoveReceivedGiftFiles(commIdStr, ownerJid, giftId);
	if (ret != 0)
		return ret;

	ret = s_dbConn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return nearUtilMapDbError(ret);

	{
		paf::vector<dbutil::Value> params;
		appendStringParam(params, commIdStr);
		appendStringParam(params, ownerJid);
		appendIntParam(params, (int)giftId);
		sce_paf_snprintf(sqlBuf, 256,
				 "SELECT rowid FROM tbl_gift WHERE np_comm_id = ? AND owner = ? AND gift_id = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	if (result.m_rowids.size() == 0) {
		s_dbConn->Rollback();
		return 0;
	}

	ret = result.OpenRecord(0, paf::string("rowid"), &record);
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	SceInt64 rowId = 0;
	ret = getRecordInt64(record, "rowid", &rowId);
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}

	{
		paf::vector<dbutil::Value> updParams;
		appendInt64Param(updParams, rowId);
		sce_paf_snprintf(sqlBuf, 256,
				 "UPDATE tbl_gift SET get_flag = 0, holded_flag = 0 WHERE rowid = ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)updParams.size(), &updParams[0],
					NULL, NULL, NULL);
		if (ret != 0) {
			s_dbConn->Rollback();
			return nearUtilMapDbError(ret);
		}
	}

	nearUtilUpdateStatusTimestamp(2);

	ret = s_dbConn->Commit();
	if (ret != 0) {
		s_dbConn->Rollback();
		return nearUtilMapDbError(ret);
	}
	return 0;
}

int nearUtilGetNeighbors(IPMI::Session *session, SceUInt32 maxCount, SceInt32 *outCount,
			 NearNeighborEntry *outEntries, SceRtcTick *outLastFoundTime)
{
	(void)session;
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	char sqlBuf[512];

	if (vshSblAimgrIsDolce() != 0) {
		*outCount = 0;
		return 0;
	}

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	{
		paf::vector<dbutil::Value> params;
		appendIntParam(params, NEAR_UTIL_MAX_NEIGHBORS);
		sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
				 "SELECT rowid FROM tbl_user ORDER BY update_time DESC LIMIT ?;");
		ret = s_dbConn->Execute(paf::string(sqlBuf), (int)params.size(), &params[0],
					&result, NULL, NULL);
		if (ret != 0)
			return nearUtilMapDbError(ret);
	}

	SceUInt32 totalCount = result.m_rowids.size();
	*outCount = 0;
	if (totalCount == 0)
		return 0;

	paf::string userIdStr;
	paf::string updateTimeStr;

	for (SceUInt32 i = 0; i < totalCount; ++i) {
		NearNeighborEntry *dst = &outEntries[*outCount];

		ret = result.OpenRecord((int)i, paf::string("*"), &record);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		userIdStr.clear();
		ret = getRecordString(record, "user_id", &userIdStr);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		NpJid jid;
		SceSize needed = 0;
		ret = SceNpCommon_D2B9BCA8(&jid, userIdStr.c_str(), NULL, 0, &needed);
		if (ret < 0)
			return ret;
		if (needed == 0)
			return NEAR_UTIL_ERR_JID_CONVERT;

		char *buf = new char[needed];
		if (buf == NULL)
			return NEAR_UTIL_ERR_JID_CONVERT;

		ret = SceNpCommon_D2B9BCA8(&jid, userIdStr.c_str(), buf, needed, NULL);
		if (ret < 0) {
			delete[] buf;
			return ret;
		}
		ret = SceNpCommon_9B7CAA67(&dst->npId, &jid);
		delete[] buf;
		if (ret < 0)
			return ret;

		updateTimeStr.clear();
		ret = getRecordString(record, "update_time", &updateTimeStr);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		ret = sceRtcParseRFC3339(&dst->foundTime, updateTimeStr.c_str());
		if (ret != 0)
			return ret;

		ret = getRecordUInt32(record, "number_of_encounters", &dst->encounterType);
		if (ret != 0)
			return nearUtilMapDbError(ret);

		(*outCount)++;
		if ((SceUInt32)*outCount == maxCount)
			break;
	}

	sce_paf_memcpy(outLastFoundTime, &outEntries[0].foundTime, sizeof(SceRtcTick));
	return 0;
}

int nearUtilGetMyStatus(IPMI::Session *session, SceNearMyStatus *outStatus)
{
	(void)session;
	dbutil::RefPtr<dbutil::Record> record;
	dbutil::RowidResult result;
	char sqlBuf[128];

	if (vshSblAimgrIsDolce() != 0) {
		sce_paf_memset(outStatus, 0, sizeof(*outStatus));
		return 0;
	}

	int ret = nearUtilEnsureDbOpen();
	if (ret != 0)
		return ret;

	sce_paf_snprintf(sqlBuf, sizeof(sqlBuf), "SELECT rowid FROM tbl_status LIMIT 1;");
	ret = s_dbConn->Execute(paf::string(sqlBuf), 0, NULL, &result, NULL, NULL);
	if (ret != 0)
		return nearUtilMapDbError(ret);

	if (result.m_rowids.size() == 0)
		return NEAR_ERROR_NOT_ALLOCATED;

	ret = result.OpenRecord(0, paf::string("*"), &record);
	if (ret != 0)
		return nearUtilMapDbError(ret);

	if ((ret = getRecordInt64(record, "number_of_items", &outStatus->discoveredItemNum)) != 0 ||
	    (ret = getRecordInt64(record, "number_of_titles", &outStatus->discoveredTitleNum)) != 0 ||
	    (ret = getRecordInt64(record, "number_of_users", &outStatus->encounterNum)) != 0 ||
	    (ret = getRecordDouble(record, "travel_distance", &outStatus->travelDistance)) != 0)
		return nearUtilMapDbError(ret);

	return 0;
}

int nearUtilNoop()
{
	return 0;
}
