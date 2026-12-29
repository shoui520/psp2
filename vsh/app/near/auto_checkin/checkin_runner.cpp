/*
 * Check-in, discovery, manual post, and SDK item download runner
 * (NPXS10025 0x810003d8..0x81003290).
 */
#include "auto_checkin.h"
#include "../core/near_core.h"

#include <scetypes.h>
#include <libhttp.h>
#include <net.h>
#include <np.h>
#include <np/np_basic.h>
#include <np/np_manager.h>
#include <rtc.h>
#include <std/string.h>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/result.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include <vsh/app/common/src/dbutil/value.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"

extern "C" {
int sceSysmoduleLoadModule(SceUInt16 id);
int sceSysmoduleUnloadModule(SceUInt16 id);
int sceSysmoduleLoadModuleInternal(SceUInt32 id);
int sceSysmoduleUnloadModuleInternal(SceUInt32 id);
int sceNetCtlInit(void);
void sceNetCtlTerm(void);
int sceNpBasicInit(const void *opt);
int sceNpBasicTerm(void);
int sceSslInit(SceSize poolSize);
int sceSslTerm(void);
int sceLocationTerm(void);
int sceLocationGetDeviceStatus(SceUInt32 *status);
int SceLibLocationInternal_3500A98C(int mode, SceSize size);
int ScebXCe_EB4E6C8D(void *workBuf, int flags);
int _ZN3paf3rtc12ParseRFC3339EPyPKc(SceUInt64 *outTick, const char *str);
}

/* Defined in near_core (sub_8102dab2) */
void nearRecordCheckinFailure(bool isAuto);

using namespace near_common;

static char s_netPool[0x4000];
static char s_bxceWork[0x200]; /* sized conservatively until 0x81080920 size verified */
static bool s_postStatusUpdated = false;

/* 0x810003d8 */
int nearInitModules()
{
	int ret = sceSysmoduleLoadModule(0x01); /* SCE_SYSMODULE_NET */
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 395);
		return ret;
	}
	ret = sceSysmoduleLoadModule(0x04); /* SCE_SYSMODULE_HTTPS */
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 399);
		return ret;
	}
	ret = sceSysmoduleLoadModule(0x15); /* SCE_SYSMODULE_NP */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 403);
		return ret;
	}
	ret = sceSysmoduleLoadModule(0x12); /* SCE_SYSMODULE_NP_BASIC */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 407);
		return ret;
	}
	ret = sceSysmoduleLoadModule(0x19); /* SCE_SYSMODULE_NP_UTILITY */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 411);
		return ret;
	}
	ret = sceSysmoduleLoadModule(0x4B); /* SCE_SYSMODULE_LOCATION_EXTENSION */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 415);
		return ret;
	}
	ret = sceSysmoduleLoadModuleInternal(0x80000028); /* LOCATION_INTERNAL */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 419);
		return ret;
	}
	ret = SceLibLocationInternal_3500A98C(1, 0x10000);
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 423);
		return ret;
	}
	ret = sceSysmoduleLoadModuleInternal(0x20);
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 427);
		return ret;
	}
	ret = sceSysmoduleLoadModuleInternal(0x80000005); /* BXCE */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 431);
		return ret;
	}
	ret = ScebXCe_EB4E6C8D(s_bxceWork, 0);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 435);
		return ret;
	}
	ret = sceSysmoduleLoadModuleInternal(0x80000009); /* SQLITE_VSH */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 439);
		return ret;
	}
	ret = sceSysmoduleLoadModuleInternal(0x8000000A); /* DBUTIL */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 443);
		return ret;
	}
	ret = sceSysmoduleLoadModule(0x23); /* SCE_SYSMODULE_LIVEAREA */
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 447);
		return ret;
	}

	SceNetInitParam netParam;
	netParam.memory = s_netPool;
	netParam.size = sizeof(s_netPool);
	netParam.flags = 0;
	ret = sceNetInit(&netParam);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 456);
		return ret;
	}
	ret = sceNetCtlInit();
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 460);
		return ret;
	}
	ret = sceSslInit(0x4B000);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 464);
		return ret;
	}
	ret = sceHttpInit(0xA000);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 468);
		return ret;
	}
	ret = sceNpInit(NULL, NULL);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 472);
		return ret;
	}
	ret = sceNpBasicInit(0);
	if (ret < 0)
		NEAR_RECORD_ERR_AT(ret, "LoadModule", 476);
	return ret;
}

/* 0x810004f2 */
int nearTermModules()
{
	int err = 0;
	int ret;

	ret = sceNpBasicTerm();
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 489);
		err = ret;
	}
	ret = sceNpTerm();
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 493);
		err = ret;
	}
	ret = sceHttpTerm();
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 497);
		err = ret;
	}
	ret = sceSslTerm();
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 501);
		err = ret;
	}
	sceNetCtlTerm();
	ret = sceNetTerm();
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 508);
		err = ret;
	}
	ret = sceSysmoduleUnloadModule(0x23);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 512);
		err = ret;
	}
	ret = sceSysmoduleUnloadModuleInternal(0x8000000A);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 516);
		err = ret;
	}
	ret = sceSysmoduleUnloadModuleInternal(0x80000009);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 520);
		err = ret;
	}
	ret = sceSysmoduleUnloadModuleInternal(0x80000005);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 524);
		err = ret;
	}
	ret = sceSysmoduleUnloadModuleInternal(0x20);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 528);
		err = ret;
	}
	ret = sceLocationTerm();
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 532);
		err = ret;
	}
	ret = sceSysmoduleUnloadModuleInternal(0x80000028);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 536);
		err = ret;
	}
	ret = sceSysmoduleUnloadModule(0x4B);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 540);
		err = ret;
	}
	ret = sceSysmoduleUnloadModule(0x19);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 544);
		err = ret;
	}
	ret = sceSysmoduleUnloadModule(0x12);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 548);
		err = ret;
	}
	ret = sceSysmoduleUnloadModule(0x15);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 552);
		err = ret;
	}
	ret = sceSysmoduleUnloadModule(0x04);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 556);
		err = ret;
	}
	ret = sceSysmoduleUnloadModule(0x01);
	if (ret < 0) {
		NEAR_RECORD_ERR_AT(ret, "UnloadModule", 560);
		err = ret;
	}
	return err;
}

/* 0x8100069e */
int nearCheckEulaVersion(bool *outValid)
{
	*outValid = false;
	int ret = 0;
	int latestVer = 0;
	int agreedVer = 0;
	int mode = nearGetMode();

	EulaVersionChecker *checker = new EulaVersionChecker();
	if (checker == NULL) {
		ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
		NEAR_RECORD_ERR(ret, "IsEulaVersionCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 1, ret);
		return ret;
	}

	nearSetActiveEulaChecker(checker);
	ret = checker->FetchVersion(&latestVer);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "IsEulaVersionCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 4, ret);
	} else {
		ret = readEulaVersion(&agreedVer);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "IsEulaVersionCheck");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(0, 1, ret);
		} else if (agreedVer >= latestVer) {
			*outValid = true;
		} else {
			NEAR_RECORD_ERR(ret, "IsEulaVersionCheck");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(0, 6, 0);
		}
	}

	nearSetActiveEulaChecker(NULL);
	delete checker;
	return ret;
}

/* 0x810007cc */
int nearIsTitlePrivate(const paf::string &titleId, bool *outPrivate)
{
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING, "IsPrivacyContent");
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	dbutil::Connection *conn = dbMgr->GetConnection(13);
	if (conn == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "IsPrivacyContent");
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "IsPrivacyContent");
		return ret;
	}

	{
		paf::string sql("SELECT rowid FROM tbl_title_mine WHERE id=? AND private_flag=?;");
		paf::vector<dbutil::Value> params;
		dbutil::RowidResult res;
		appendStringParam(params, titleId);
		appendIntParam(params, 1);
		logSqlWithParams(sql, params);

		ret = conn->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret == 0)
			*outPrivate = (res.m_rowids.size() > 0);
		else
			NEAR_RECORD_ERR(ret, "IsPrivacyContent");
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		NEAR_RECORD_ERR(endRet, "IsPrivacyContent");
	return (endRet != 0) ? endRet : ret;
}

/* 0x8100090e */
int nearCheckSdkCheckinPermissions(const paf::string &titleId)
{
	int mode = nearGetMode();
	bool askAgain = false;
	int ret = readDiscloseOnlineIdAskAgain(&askAgain);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SdkPublicSettingCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 1, ret);
		return ret;
	}
	if (!askAgain) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "SdkPublicSettingCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 9, NEAR_AUTO_CHECKIN_ERR_NOT_READY);
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}

	bool disclose = false;
	ret = readDiscloseOnlineId(&disclose);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SdkPublicSettingCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 1, ret);
		return ret;
	}
	if (!disclose) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "SdkPublicSettingCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 10, NEAR_AUTO_CHECKIN_ERR_NOT_READY);
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}

	bool isPrivate = false;
	ret = nearIsTitlePrivate(titleId, &isPrivate);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SdkPublicSettingCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 1, ret);
		return ret;
	}
	if (isPrivate) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "SdkPublicSettingCheck");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 11, NEAR_AUTO_CHECKIN_ERR_NOT_READY);
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}
	return 0;
}

/* 0x81000a5e */
int nearUpdatePostStatus(SceInt64 spotId, const float coords[2], int result)
{
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING, "SetCheckInResultDB");
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	dbutil::Connection *conn = dbMgr->GetConnection(15);
	if (conn == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "SetCheckInResultDB");
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SetCheckInResultDB");
		return ret;
	}

	{
		paf::string sql("UPDATE tbl_status SET reserved_int_04=?, reserved_int_05=?, reserved_float_01=?, reserved_float_02=?;");
		paf::vector<dbutil::Value> params;
		appendInt64Param(params, spotId);
		appendIntParam(params, result);
		appendDoubleParam(params, (double)coords[0]);
		appendDoubleParam(params, (double)coords[1]);
		logSqlWithParams(sql, params);

		ret = conn->Execute(sql, params.size(), &params[0], NULL, NULL, NULL);
		if (ret != 0)
			NEAR_RECORD_ERR(ret, "SetCheckInResultDB");
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0) {
		NEAR_RECORD_ERR(endRet, "SetCheckInResultDB");
		return endRet;
	}
	if (ret == 0)
		s_postStatusUpdated = true;
	return ret;
}

/* 0x81000bae */
int nearUpdateStatusColumn(const paf::string &table, const paf::string &column)
{
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING, "SetCurrentTimeDB");
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	dbutil::Connection *conn = dbMgr->GetConnection(15);
	if (conn == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "SetCurrentTimeDB");
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}

	paf::string nowStr;
	int ret = getCurrentNetworkTimeString(&nowStr, 0, 0);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SetCurrentTimeDB");
		return ret;
	}

	ret = beginDbTransaction(conn, 1);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SetCurrentTimeDB");
		return ret;
	}

	{
		paf::string sql = formatString("UPDATE %s SET %s=?;", table.c_str(), column.c_str());
		paf::vector<dbutil::Value> params;
		appendStringParam(params, nowStr);
		logSqlWithParams(sql, params);

		ret = conn->Execute(sql, params.size(), &params[0], NULL, NULL, NULL);
		if (ret != 0)
			NEAR_RECORD_ERR(ret, "SetCurrentTimeDB");
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		NEAR_RECORD_ERR(endRet, "SetCurrentTimeDB");
	return (endRet != 0) ? endRet : ret;
}

/* 0x81000d1e */
int nearUpdateDiscoverStatusTimestamp()
{
	paf::string table("tbl_status");
	paf::string column("reserved_text_01");
	int ret = nearUpdateStatusColumn(table, column);
	if (ret != 0)
		NEAR_RECORD_ERR_AT(ret, "SetGetTimeDB", 880);
	return ret;
}

/* 0x81000df4 */
int nearUpdateDownloadStatusTimestamp()
{
	paf::string table("tbl_status");
	paf::string column("reserved_text_02");
	int ret = nearUpdateStatusColumn(table, column);
	if (ret != 0)
		NEAR_RECORD_ERR_AT(ret, "SetFriendUpdateTimeDB", 898);
	return ret;
}

/* 0x81000ecc */
int nearReadStatusCounts(int *outItems, int *outTitles, int *outUsers, int *outDistance)
{
	if (outItems == NULL || outTitles == NULL || outUsers == NULL || outDistance == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "GetCollectionData");
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}

	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING, "GetCollectionData");
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	dbutil::Connection *conn = dbMgr->GetConnection(15);
	if (conn == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "GetCollectionData");
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "GetCollectionData");
		return ret;
	}

	{
		paf::string sql("SELECT ROWID FROM tbl_status;");
		dbutil::RowidResult res;
		ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
		if (ret == 0) {
			dbutil::RefPtr<dbutil::Record> rec;
			ret = res.OpenRecord(0, paf::string("*"), &rec);
			if (ret == 0) {
				ret = getRecordInt(rec, "number_of_items", outItems);
				if (ret == 0)
					ret = getRecordInt(rec, "number_of_titles", outTitles);
				if (ret == 0)
					ret = getRecordInt(rec, "number_of_users", outUsers);
				if (ret == 0) {
					float dist = 0.0f;
					ret = getRecordFloat(rec, "travel_distance", &dist);
					if (ret == 0)
						*outDistance = (int)dist;
					else
						NEAR_RECORD_ERR(ret, "GetCollectionData");
				} else {
					NEAR_RECORD_ERR(ret, "GetCollectionData");
				}
			} else {
				NEAR_RECORD_ERR(ret, "GetCollectionData");
			}
		} else {
			NEAR_RECORD_ERR(ret, "GetCollectionData");
		}
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		NEAR_RECORD_ERR(endRet, "GetCollectionData");
	return (endRet != 0) ? endRet : ret;
}

/* 0x81001194 */
int nearUpdateLiveAreaStatus()
{
	int numItems = 0;
	int numTitles = 0;
	int numUsers = 0;
	int distMeters = 0;

	int ret = nearReadStatusCounts(&numItems, &numTitles, &numUsers, &distMeters);
	if (ret != 0)
		return 0;

	int distType = 0;
	ret = readDistanceType(&distType);
	if (ret != 0) {
		NEAR_RECORD_ERR_AT(ret, "UpdateLiveArea", 1010);
		return ret;
	}

	NearLiveAreaUpdateParam param;
	param.numItems = numItems;
	param.numTitles = numTitles;
	param.numUsers = numUsers;
	param.distanceMeters = distMeters;
	switch (distType) {
	case 1: param.useMiles = 1; break;
	case 0:
	default: param.useMiles = 0; break;
	}
	param.async = true;
	ret = nearUpdateLiveArea(&param);
	if (ret != 0)
		NEAR_RECORD_ERR_AT(ret, "UpdateLiveArea", 1035);
	return ret;
}

/* 0x81001212 */
int nearReportSdkLocation(int spotId, const float coords[2])
{
	int mode = nearGetMode();
	if (mode != NEAR_MODE_SDK_CHECKIN && mode != NEAR_MODE_SDK_CHECKIN_RETRY)
		return 0;

	int distType = 0;
	int ret = readDistanceType(&distType);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SdkSetPostInfo");
		return ret;
	}

	int useMiles = (distType != 0) ? 1 : 0;
	paf::string country;
	ret = getNpCountry(&country);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "SdkSetPostInfo");
		return ret;
	}

	if (!nearBgSdkUpdateSetLocation(spotId, useMiles, country.c_str(), coords[0], coords[1])) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "SdkSetPostInfo");
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}
	return 0;
}

/* 0x810012f2 */
static int runCheckinAndLocation(NearCore *core, bool isAuto, bool isSdk, bool isRetry, const paf::string &titleId)
{
	int mode = nearGetMode();
	if (core == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 1, NEAR_AUTO_CHECKIN_ERR_INVALID_ARG);
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}
	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 15, NEAR_AUTO_CHECKIN_ERR_CANCELED);
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	int locRet = 0;
	void *locSession = NULL;
	int ret = core->OpenLocationSession(&locSession);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 1, ret);
	} else {
		nearSetActiveLocationSession(&locSession);
		NearLocationQuery query;
		query.useBackground = isAuto;
		query.mode = 0;
		query.timeoutSec = isAuto ? 30 : (isRetry ? 600 : 20);
		locRet = core->AcquireLocation(&locSession, &query);
		nearSetActiveLocationSession(NULL);
		if (locSession != NULL) {
			ret = core->CloseLocationSession(&locSession);
			if (ret != 0) {
				NEAR_RECORD_ERR(ret, "PublicPost");
				if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
					nearBgSdkUpdateSetStepState(1, 1, ret);
			}
		}
	}

	if (ret != 0) {
		nearSetActiveLocationSession(NULL);
		if (locSession != NULL)
			core->CloseLocationSession(&locSession);
		return ret;
	}
	if (locRet == (int)0x80101203) {
		NEAR_RECORD_ERR(locRet, "PublicPost");
		nearSetActiveLocationSession(NULL);
		if (locSession != NULL)
			core->CloseLocationSession(&locSession);
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 12, locRet);
		return locRet;
	}
	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 16, NEAR_AUTO_CHECKIN_ERR_CANCELED);
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	paf::vector<NearPlaylogTitleEntry> recentTitles;
	void *playlogSession = NULL;
	int spotCount = 0;
	ret = core->OpenPlaylogSession(&playlogSession);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 1, ret);
		return ret;
	}
	nearSetActivePlaylogSession(&playlogSession);

	NearPlaylogQuery pq;
	sce_paf_memset(&pq, 0, sizeof(pq));
	pq.queryType = 5;
	pq.filterMode = 0;
	ret = core->ExecutePlaylogQuery(playlogSession, &pq);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		int step = (ret == NEAR_AUTO_CHECKIN_ERR_CANCELED) ? 16 : 1;
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, step, ret);
		nearSetActivePlaylogSession(NULL);
		core->ClosePlaylogSession(&playlogSession);
		return ret;
	}

	spotCount = pq.resultCount;
	for (int i = 0; i < spotCount; ++i) {
		NearPlaylogTitleEntry entry;
		sce_paf_memset(&entry, 0, sizeof(entry));
		ret = core->GetPlaylogResult(playlogSession, i, &entry);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "PublicPost");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(1, 1, ret);
			break;
		}
		recentTitles.push_back(entry);
	}
	nearSetActivePlaylogSession(NULL);
	if (ret == 0 && playlogSession != NULL) {
		ret = core->ClosePlaylogSession(&playlogSession);
		if (ret != 0)
			NEAR_RECORD_ERR(ret, "PublicPost");
	} else if (playlogSession != NULL) {
		core->ClosePlaylogSession(&playlogSession);
	}
	if (ret != 0)
		return ret;

	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 16, NEAR_AUTO_CHECKIN_ERR_CANCELED);
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	paf::vector<NearPlaylogTitleEntry> extraTitles;
	ret = core->OpenPlaylogSession(&playlogSession);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, 1, ret);
		return ret;
	}
	nearSetActivePlaylogSession(&playlogSession);

	NearPlaylogQuery pq2;
	sce_paf_memset(&pq2, 0, sizeof(pq2));
	pq2.queryType = 16;
	pq2.filterMode = 0;
	ret = core->ExecutePlaylogQuery(playlogSession, &pq2);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		int step = (ret == NEAR_AUTO_CHECKIN_ERR_CANCELED) ? 16 : 1;
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(1, step, ret);
		nearSetActivePlaylogSession(NULL);
		core->ClosePlaylogSession(&playlogSession);
		return ret;
	}

	for (int i = 0; i < pq2.resultCount; ++i) {
		NearPlaylogTitleEntry entry;
		sce_paf_memset(&entry, 0, sizeof(entry));
		ret = core->GetPlaylogResult(playlogSession, i, &entry);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "PublicPost");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(1, 1, ret);
			break;
		}
		extraTitles.push_back(entry);
	}
	nearSetActivePlaylogSession(NULL);
	if (ret == 0 && playlogSession != NULL) {
		ret = core->ClosePlaylogSession(&playlogSession);
		if (ret != 0)
			NEAR_RECORD_ERR(ret, "PublicPost");
	} else if (playlogSession != NULL) {
		core->ClosePlaylogSession(&playlogSession);
	}
	if (ret != 0)
		return ret;

	if (recentTitles.empty()) {
		ret = NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (isSdk) {
			if (locRet == (int)0x80101205) {
				if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
					nearBgSdkUpdateSetStepState(1, 14, locRet);
			} else {
				SceUInt32 devStatus = 0;
				int stRet = sceLocationGetDeviceStatus(&devStatus);
				if (stRet != 0) {
					ret = stRet;
					NEAR_RECORD_ERR(stRet, "PublicPost");
					if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
						nearBgSdkUpdateSetStepState(1, 1, stRet);
				} else {
					nearBgSdkUpdateSetDeviceStatus((devStatus & 4) ? 1 : 2);
					if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
						nearBgSdkUpdateSetStepState(1, 13, NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING);
				}
			}
		}
		return ret;
	}

	if (isSdk)
		nearBgSdkUpdateSetLocationDone(locRet == 0);
	if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
		nearBgSdkUpdateSetStepState(1, 0, 0);

	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(2, 17, NEAR_AUTO_CHECKIN_ERR_CANCELED);
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	void *checkinSession = NULL;
	ret = core->OpenCheckinSession(&checkinSession);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(2, 1, ret);
		return ret;
	}
	nearSetActiveCheckinSession(&checkinSession);

	bool disclose = false;
	ret = readDiscloseOnlineId(&disclose);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(2, 1, ret);
		nearSetActiveCheckinSession(NULL);
		core->CloseCheckinSession(&checkinSession);
		return ret;
	}

	int activeNpCount = 0;
	ret = core->GetActiveNpTitleCount(90, &activeNpCount);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(2, 1, ret);
		nearSetActiveCheckinSession(NULL);
		core->CloseCheckinSession(&checkinSession);
		return ret;
	}

	if (activeNpCount != 0 && disclose && extraTitles.empty()) {
		ret = NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(2, 1, ret);
		nearSetActiveCheckinSession(NULL);
		core->CloseCheckinSession(&checkinSession);
		return ret;
	}

	NearCheckinRequest req;
	req.recentTitles = recentTitles;
	req.extraTitles = extraTitles;
	req.discloseOnlineId = disclose;
	req.hasNpTitles = (activeNpCount != 0);
	req.isAuto = isAuto;
	req.spotState = 0;
	req.errorCode = 0;
	req.titleId = titleId;

	int partialErr = 0;
	ret = core->ExecuteCheckin(&checkinSession, &req);
	if (ret != 0) {
		if (ret == NEAR_AUTO_CHECKIN_ERR_PARTIAL_CHECKIN) {
			partialErr = ret;
			ret = 0;
		} else {
			NEAR_RECORD_ERR(ret, "PublicPost");
			int step = (ret == NEAR_AUTO_CHECKIN_ERR_CANCELED) ? 17 : 1;
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(2, step, ret);
			nearSetActiveCheckinSession(NULL);
			core->CloseCheckinSession(&checkinSession);
			return ret;
		}
	}

	float coords[2] = { 0.0f, 0.0f };
	ret = nearReportSdkLocation(spotCount, coords);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "PublicPost");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(2, 1, ret);
		nearSetActiveCheckinSession(NULL);
		core->CloseCheckinSession(&checkinSession);
		return ret;
	}

	nearSetActiveCheckinSession(NULL);
	if (checkinSession != NULL) {
		ret = core->CloseCheckinSession(&checkinSession);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "PublicPost");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(2, 1, ret);
		}
	}
	if (ret == 0 && partialErr != 0)
		ret = partialErr;
	return ret;
}

/* 0x81001fd4 */
int runManualPost(NearCore *core, const paf::string &param)
{
	if (core == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "Post");
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}
	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "Post");
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	void *checkinSession = NULL;
	int ret = core->OpenCheckinSession(&checkinSession);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "Post");
		return ret;
	}
	nearSetActiveCheckinSession(&checkinSession);

	NearManualPostParam postParam;
	ret = auto_checkin_param::parseModeData(param, &postParam);
	if (ret == 0) {
		NearCheckinRequest req;
		req.discloseOnlineId = true;
		req.hasNpTitles = true;
		req.isAuto = false;
		req.spotState = 0;
		req.errorCode = 0;
		int postRet = core->ExecuteCheckin(&checkinSession, &req);
		if (postRet != 0)
			NEAR_RECORD_ERR(postRet, "Post");
		float coords[2] = { 0.0f, 0.0f };
		int stRet = nearUpdatePostStatus(postParam.id, coords, postRet);
		if (stRet != 0)
			NEAR_RECORD_ERR(stRet, "Post");
		ret = (stRet != 0) ? stRet : postRet;
	} else {
		NEAR_RECORD_ERR(ret, "Post");
	}

	nearSetActiveCheckinSession(NULL);
	if (checkinSession != NULL) {
		int closeRet = core->CloseCheckinSession(&checkinSession);
		if (closeRet != 0)
			NEAR_RECORD_ERR(closeRet, "Post");
		if (ret == 0)
			ret = closeRet;
	}
	return ret;
}

/* 0x81002224 */
int runDiscoverOnly(NearCore *core, bool flag)
{
	if (core == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "GetPublic");
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}
	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "GetPublic");
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	void *session = NULL;
	int ret = core->OpenDiscoverSession(&session);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "GetPublic");
		return ret;
	}
	nearSetActiveDiscoverSession(&session);

	NearDiscoverRequest req;
	sce_paf_memset(&req, 0, sizeof(req));
	req.isAuto = flag ? 1 : 0;
	req.includeExtra = 1;
	req.mode = 17;
	req.targetId = (SceUInt32)-1;
	req.header[0] = 0;
	req.header[1] = 1;

	ret = core->ExecuteDiscover(&session, &req);
	if (ret != 0)
		NEAR_RECORD_ERR(ret, "GetPublic");
	nearSetActiveDiscoverSession(NULL);
	if (session != NULL) {
		int closeRet = core->CloseDiscoverSession(&session);
		if (closeRet != 0)
			NEAR_RECORD_ERR(closeRet, "GetPublic");
		if (ret == 0)
			ret = closeRet;
	}
	return ret;
}

/* 0x81002374 */
static int runDiscoverAndUpdateStatus(NearCore *core, bool flag)
{
	int mode = nearGetMode();
	if (core == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "GetPublicAndFriend");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, 1, NEAR_AUTO_CHECKIN_ERR_INVALID_ARG);
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}
	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "GetPublicAndFriend");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, 1, NEAR_AUTO_CHECKIN_ERR_CANCELED);
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	int remainingSlots = 50;
	NearPlaylogTitleEntry entries[35];
	sce_paf_memset(entries, 0, sizeof(entries));

	void *discSession = NULL;
	int ret = core->OpenDiscoverSession(&discSession);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, 1, ret);
		return ret;
	}
	nearSetActiveDiscoverSession(&discSession);

	NearDiscoverRequest discReq;
	sce_paf_memset(&discReq, 0, sizeof(discReq));
	discReq.header[0] = 0;
	discReq.header[1] = 0;
	discReq.mode = 17;
	discReq.targetId = (SceUInt32)-1;
	discReq.isAuto = flag ? 1 : 0;
	discReq.includeExtra = 1;

	ret = core->ExecuteDiscover(&discSession, &discReq);
	nearSetActiveDiscoverSession(NULL);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
		int step = (ret == NEAR_AUTO_CHECKIN_ERR_CANCELED) ? 19 : 1;
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, step, ret);
		if (discSession != NULL)
			core->CloseDiscoverSession(&discSession);
		return ret;
	}
	if (discSession != NULL) {
		ret = core->CloseDiscoverSession(&discSession);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(3, 1, ret);
			return ret;
		}
	}

	if (getCancelFlag()) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_CANCELED, "GetPublicAndFriend");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, 19, NEAR_AUTO_CHECKIN_ERR_CANCELED);
		return NEAR_AUTO_CHECKIN_ERR_CANCELED;
	}

	void *statusSession = NULL;
	ret = core->OpenStatusSession(&statusSession);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, 1, ret);
		return ret;
	}
	nearSetActiveStatusSession(&statusSession);

	bool disclose = false;
	ret = readDiscloseOnlineId(&disclose);
	if (ret == 0) {
		int distType = 0;
		ret = readDistanceType(&distType);
		if (ret == 0) {
			NearUpdateStatusRequest stReq;
			sce_paf_memset(&stReq, 0, sizeof(stReq));
			stReq.version = 1;
			stReq.discloseOnlineId = disclose;
			stReq.enabled = true;
			stReq.remainingSlots = remainingSlots;
			stReq.updateItems = true;
			sce_paf_memcpy(stReq.entries, entries, sizeof(entries));
			stReq.useMiles = (distType != 0);

			ret = core->ExecuteStatusUpdate(statusSession, &stReq);
			if (ret != 0) {
				NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
				int step = (ret == NEAR_AUTO_CHECKIN_ERR_CANCELED) ? 19 : 1;
				if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
					nearBgSdkUpdateSetStepState(3, step, ret);
			}
		} else {
			NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(3, 1, ret);
		}
	} else {
		NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
		if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, 1, ret);
	}

	nearSetActiveStatusSession(NULL);
	if (statusSession != NULL) {
		int closeRet = core->CloseStatusSession(&statusSession);
		if (ret == 0 && closeRet != 0) {
			ret = closeRet;
			NEAR_RECORD_ERR(ret, "GetPublicAndFriend");
			if (mode == NEAR_MODE_SDK_CHECKIN || mode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(3, 1, ret);
		}
	}
	return ret;
}

/* 0x81002792 */
static int runSdkItemDownload(NearCore *core, const paf::string &param)
{
	if (core == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "ItemDownload");
		nearBgGiftDownloadSetError(NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING);
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}

	NearGiftDiscoveringId id;
	int ret = auto_checkin_param::parseModeData(param, &id);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "ItemDownload");
		nearBgGiftDownloadSetError(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG);
		return ret;
	}

	bool slot = false;
	SceUInt64 expireTick = 0;
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING, "GetSlotAndExpireTime");
		nearBgGiftDownloadSetError(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG);
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	dbutil::Connection *conn = dbMgr->GetConnection(14);
	if (conn == NULL) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_NOT_READY, "GetSlotAndExpireTime");
		nearBgGiftDownloadSetError(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG);
		return NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	}

	ret = beginDbTransaction(conn, 1);
	if (ret == 0) {
		paf::string sql("SELECT rowid FROM tbl_gift WHERE gift_id=? AND np_comm_id=? AND owner=?;");
		paf::vector<dbutil::Value> params;
		dbutil::RowidResult res;
		appendIntParam(params, (int)id.number);
		appendStringParam(params, id.code);
		appendStringParam(params, id.name);
		logSqlWithParams(sql, params);

		ret = conn->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret == 0) {
			if (res.m_rowids.size() == 0) {
				ret = NEAR_AUTO_CHECKIN_ERR_NOT_READY;
				NEAR_RECORD_ERR(ret, "GetSlotAndExpireTime");
			} else {
				dbutil::RefPtr<dbutil::Record> rec;
				ret = res.OpenRecord(0, paf::string("*"), &rec);
				if (ret == 0) {
					ret = getRecordUInt8(rec, "slot", (SceUInt8 *)&slot);
					if (ret == 0) {
						paf::string expireStr;
						ret = getRecordString(rec, "expire_time", &expireStr);
						if (ret == 0) {
							ret = _ZN3paf3rtc12ParseRFC3339EPyPKc(&expireTick, expireStr.c_str());
							if (ret != 0)
								NEAR_RECORD_ERR(ret, "GetSlotAndExpireTime");
						} else {
							NEAR_RECORD_ERR(ret, "GetSlotAndExpireTime");
						}
					} else {
						NEAR_RECORD_ERR(ret, "GetSlotAndExpireTime");
					}
				} else {
					NEAR_RECORD_ERR(ret, "GetSlotAndExpireTime");
				}
			}
		} else {
			NEAR_RECORD_ERR(ret, "GetSlotAndExpireTime");
		}
		int endRet = endDbTransaction(conn, ret);
		if (endRet != 0) {
			NEAR_RECORD_ERR(endRet, "GetSlotAndExpireTime");
			ret = endRet;
		}
	} else {
		NEAR_RECORD_ERR(ret, "GetSlotAndExpireTime");
	}

	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "ItemDownload");
		nearBgGiftDownloadSetError(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG);
		return ret;
	}

	NearGiftDownloadParam dlParam;
	dlParam.ownerJid = id.name;
	dlParam.slot = slot;
	dlParam.npCommId = id.code;
	dlParam.giftId = id.number;

	ret = nearBgGiftDownloadRun(dlParam);
	if (ret != 0) {
		NEAR_RECORD_ERR(ret, "ItemDownload");
		nearBgGiftDownloadSetError(ret);
		return ret;
	}

	SceRtcTick nowTick;
	nowTick.tick = 0;
	if (getCurrentNetworkTick(&nowTick) != 0 || expireTick <= nowTick.tick) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_EXPIRED, "ItemDownload");
		nearBgGiftDownloadSetError(NEAR_AUTO_CHECKIN_ERR_EXPIRED);
		return NEAR_AUTO_CHECKIN_ERR_EXPIRED;
	}

	nearBgGiftDownloadSetError(0);
	return 0;
}

/* 0x81002ddc */
int nearRunMode(void *corePtr, int mode, const paf::string &param)
{
	NearCore *core = (NearCore *)corePtr;
	int curMode = nearGetMode();
	if (core == NULL || mode == NEAR_MODE_NONE) {
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_INVALID_ARG, "Update");
		if (curMode == NEAR_MODE_SDK_CHECKIN || curMode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(2, 1, NEAR_AUTO_CHECKIN_ERR_INVALID_ARG);
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}

	bool updateDiscover = false;
	bool updateDownload = false;
	int ret = 0;

	switch (mode) {
	case NEAR_MODE_AUTO_CHECKIN:
		ret = runCheckinAndLocation(core, true, false, false, paf::string(""));
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			nearRecordCheckinFailure(true);
			return ret;
		}
		runDiscoverAndUpdateStatus(core, true);
		updateDiscover = true;
		updateDownload = true;
		break;

	case NEAR_MODE_MANUAL_CHECKIN_LIVEAREA:
		ret = runCheckinAndLocation(core, false, false, false, paf::string(""));
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			nearRecordCheckinFailure(false);
			return ret;
		}
		ret = runDiscoverAndUpdateStatus(core, false);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
		updateDiscover = true;
		updateDownload = true;
		break;

	case NEAR_MODE_MANUAL_CHECKIN_TOPMENU:
		ret = runDiscoverAndUpdateStatus(core, false);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
		updateDiscover = true;
		updateDownload = true;
		break;

	case NEAR_MODE_MANUAL_CHECKIN_PUBLIC:
		ret = runDiscoverOnly(core, false);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
		updateDiscover = true;
		break;

	case NEAR_MODE_MANUAL_CHECKIN_FRIEND:
		NEAR_RECORD_ERR(NEAR_AUTO_CHECKIN_ERR_UNSUPPORTED, "Update");
		return NEAR_AUTO_CHECKIN_ERR_UNSUPPORTED;

	case NEAR_MODE_MANUAL_POST:
		ret = runManualPost(core, param);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			nearRecordCheckinFailure(false);
			return ret;
		}
		break;

	case NEAR_MODE_SDK_CHECKIN:
	case NEAR_MODE_SDK_CHECKIN_RETRY: {
		paf::string titleId;
		ret = auto_checkin_param::parseModeData(param, &titleId);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			if (curMode == NEAR_MODE_SDK_CHECKIN || curMode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(0, 1, ret);
			return ret;
		}
		ret = nearCheckSdkCheckinPermissions(titleId);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
		if (curMode == NEAR_MODE_SDK_CHECKIN || curMode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(0, 0, 0);

		ret = runCheckinAndLocation(core, false, true, mode == NEAR_MODE_SDK_CHECKIN_RETRY, titleId);
		if (ret != 0) {
			if (ret != NEAR_AUTO_CHECKIN_ERR_PARTIAL_CHECKIN) {
				NEAR_RECORD_ERR(ret, "Update");
				nearRecordCheckinFailure(false);
				return ret;
			}
			if (curMode == NEAR_MODE_SDK_CHECKIN || curMode == NEAR_MODE_SDK_CHECKIN_RETRY)
				nearBgSdkUpdateSetStepState(2, 18, ret);
		} else if (curMode == NEAR_MODE_SDK_CHECKIN || curMode == NEAR_MODE_SDK_CHECKIN_RETRY) {
			nearBgSdkUpdateSetStepState(2, 0, 0);
		}

		ret = runDiscoverAndUpdateStatus(core, false);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
		if (curMode == NEAR_MODE_SDK_CHECKIN || curMode == NEAR_MODE_SDK_CHECKIN_RETRY)
			nearBgSdkUpdateSetStepState(3, 0, 0);
		updateDiscover = true;
		updateDownload = true;
		break;
	}

	case NEAR_MODE_SDK_ITEM_DL:
		ret = runSdkItemDownload(core, param);
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
		break;

	default:
		break;
	}

	if (updateDiscover || updateDownload) {
		ret = nearUpdateLiveAreaStatus();
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
	}
	if (updateDiscover) {
		ret = nearUpdateDiscoverStatusTimestamp();
		if (ret != 0) {
			NEAR_RECORD_ERR(ret, "Update");
			return ret;
		}
	}
	if (updateDownload) {
		ret = nearUpdateDownloadStatusTimestamp();
		if (ret != 0)
			NEAR_RECORD_ERR(ret, "Update");
	}
	return ret;
}
