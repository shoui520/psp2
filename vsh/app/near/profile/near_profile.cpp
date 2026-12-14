/*
 * vs0:sys/external/near_profile.suprx (SceNearProfile)
 * Queries Near's db/near.db and INI settings to expose Near profile summaries,
 * friend encounter details, play-log compatibility, and self profile stats.
 */

#include "near_profile.h"
#include "../near_common/near_common.h"

#include <np/np_manager.h>
#include <file/localfile.h>
#include <rtc/rtc.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>

extern "C" {

extern int sceNpManagerGetContentRatingFlag(int *isRestricted, int *age);
extern void __cxa_finalize(void *dso_handle);

typedef void (*InitFunc)(void);
extern InitFunc __start__Zpreinit_array[];
extern InitFunc __stop__Zpreinit_array[];
extern InitFunc __start__Zinit_array[];
extern InitFunc __stop__Zinit_array[];

void *__dso_handle;

__attribute__((noinline)) static void nearProfileCrtInit(void)
{
	__dso_handle = &__dso_handle;
	for (InitFunc *fn = __start__Zpreinit_array; fn < __stop__Zpreinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
	for (InitFunc *fn = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
}

__attribute__((noinline)) static void nearProfileCrtFini(void)
{
	__cxa_finalize(&__dso_handle);
}

/* 0x81000000 */
int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	nearProfileCrtInit();
	return 0;
}

/* 0x8100000a */
int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	nearProfileCrtFini();
	return 0;
}

/* 0x81000014 */
NearProfile *SceNearProfile_D595DAE0(NearProfile *self)
{
	self->impl = new NearProfileImpl();
	return self;
}

/* 0x8100003c */
NearProfile *SceNearProfile_58780C39(NearProfile *self)
{
	if (self->impl != NULL)
		delete self->impl;
	self->impl = NULL;
	return self;
}

/* 0x81000054 */
int SceNearProfile_198A0293(NearProfile *self, const SceNpId *npId, bool *outIsSelf)
{
	if (self->impl != NULL)
		return self->impl->isSelfNpId(npId, outIsSelf);
	return NEAR_PROFILE_ERROR_INTERNAL;
}

/* 0x8100006c */
int SceNearProfile_5528D78C(NearProfile *self, const SceNpId *npId, NearProfileSummary *outSummary)
{
	if (self->impl != NULL)
		return self->impl->getFriendSummary(npId, outSummary);
	return NEAR_PROFILE_ERROR_INTERNAL;
}

/* 0x81000084 */
int SceNearProfile_6CAE5051(NearProfile *self, const SceNpId *npId, NearProfileFriendDetail *outDetail)
{
	if (self->impl != NULL)
		return self->impl->getFriendDetail(npId, outDetail);
	return NEAR_PROFILE_ERROR_INTERNAL;
}

/* 0x8100009c */
int SceNearProfile_BE9CBDC3(NearProfile *self)
{
	if (self->impl != NULL)
		return self->impl->checkAvailability();
	return NEAR_PROFILE_ERROR_INTERNAL;
}

/* 0x810000b4 */
int SceNearProfile_773510AF(NearProfile *self, NearProfileSelfDetail *outDetail)
{
	if (self->impl != NULL)
		return self->impl->getSelfDetail(outDetail);
	return NEAR_PROFILE_ERROR_INTERNAL;
}

/* 0x810000cc */
int SceNearProfile_4172E56B(NearProfile *self)
{
	if (self->impl != NULL)
		return self->impl->cancel();
	return NEAR_PROFILE_ERROR_INTERNAL;
}

} /* extern "C" */

static const int s_rankWeights[5] = { 11, 7, 4, 2, 1 };

NearProfileImpl::NearProfileImpl()
	: m_opened(false)
	, m_canceled(false)
	, m_alreadyMounted(false)
	, m_mountFailed(false)
	, m_reservedBeforeConnection(0)
	, m_dbConn(NULL)
	, m_reservedBeforeHeap(0)
	, m_heap(NULL)
{
}

/* 0x810000e4 */
int NearProfileImpl::isSelfNpId(const SceNpId *npId, bool *outIsSelf)
{
	if (npId == NULL)
		return NEAR_PROFILE_ERROR_INVALID_ARG;

	paf::string selfJid;
	int ret;
	{
		near_common::AuthManager auth;
		ret = auth.getSelfJid(&selfJid);
	}
	if (ret != 0)
		return ret;

	paf::string targetJid;
	ret = near_common::npIdToJidString(npId, &targetJid);
	if (ret != 0)
		return ret;

	*outIsSelf = (sce_paf_strcmp(selfJid.c_str(), targetJid.c_str()) == 0);
	return 0;
}

/* 0x810001ee */
int NearProfileImpl::closeResources()
{
	if (m_dbConn != NULL) {
		delete m_dbConn;
		m_dbConn = NULL;
	}
	if (m_heap != NULL)
		delete m_heap;
	m_heap = NULL;
	m_opened = false;

	if (!m_alreadyMounted && !m_mountFailed) {
		int ret = near_common::AppDataMount::GetInstance()->Umount();
		if (ret != 0)
			return ret;
	}

	m_alreadyMounted = false;
	m_mountFailed = false;
	near_common::AppDataMount::ReleaseInstance();
	return 0;
}

/* 0x81000238 */
int NearProfileImpl::calcCompatibility(paf::list<NearProfilePlayLogItem> &friendPlayLogs)
{
	SceUInt32 myCount = 5;
	PlaylogTitleId myTitles[5];
	int myLevels[5];
	int myOrder[5];
	int friendLevels[5];
	const char *friendTitles[5];
	int friendOrder[5];

	if (near_common::getRecentApps(&myCount, 0, myTitles) != 0) {
		myCount = 0;
	} else {
		if (myCount > 5)
			myCount = 5;
		for (SceUInt32 i = 0; i < myCount; ++i) {
			PlaylogStats stats;
			if (near_common::getPlayStats(myTitles[i].id, 10, &stats) >= 0)
				myLevels[i] = near_common::calcPlayLevel(&stats, 10);
		}
	}

	myOrder[0] = 0;
	for (int i = 0; i < (int)myCount; ++i) {
		int lvl = myLevels[i];
		int pos = i;
		while (pos > 0) {
			int prevIdx = myOrder[pos - 1];
			if (myLevels[prevIdx] >= lvl)
				break;
			myOrder[pos] = prevIdx;
			--pos;
			myOrder[pos] = i;
		}
		if (pos > 0)
			myOrder[pos] = i;
	}

	friendOrder[0] = 0;
	int friendCount = (int)friendPlayLogs.size();
	int idx = 0;
	for (paf::list<NearProfilePlayLogItem>::iterator it = friendPlayLogs.begin();
	     it != friendPlayLogs.end(); ++it) {
		friendLevels[idx] = it->level;
		friendTitles[idx] = it->titleId;
		++idx;
	}

	for (int i = 0; i < friendCount; ++i) {
		int lvl = friendLevels[i];
		int pos = i;
		while (pos > 0) {
			int prevIdx = friendOrder[pos - 1];
			if (friendLevels[prevIdx] >= lvl)
				break;
			friendOrder[pos] = prevIdx;
			--pos;
			friendOrder[pos] = i;
		}
		if (pos > 0)
			friendOrder[pos] = i;
	}

	int score = 0;
	for (SceUInt32 i = 0; i < myCount; ++i) {
		const char *myTitle = myTitles[myOrder[i]].id;
		for (int j = 0; j < friendCount; ++j) {
			if (sce_paf_strncmp(myTitle, friendTitles[friendOrder[j]], 51) == 0) {
				score += s_rankWeights[i + (5 - myCount)] +
					 s_rankWeights[j + (5 - friendCount)];
			}
		}
	}
	return score;
}

/* 0x81000402 */
int NearProfileImpl::getTitleInfo(const char *titleId, paf::string *outName, paf::string *outThumb)
{
	*outName = "";
	*outThumb = "";

	if (m_dbConn == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	dbutil::RowidResult result;
	dbutil::RefPtr<dbutil::Record> record;
	int txRet = near_common::beginDbTransaction(m_dbConn, DBUTIL_TRANSACTION_DEFERRED);
	if (txRet != 0)
		return txRet;

	int ret;
	{
		paf::string sql("SELECT rowid FROM tbl_title WHERE id = ?;");
		paf::vector<dbutil::Value> params;
		near_common::appendStringParam(params, titleId);
		near_common::logSqlWithParams(sql, params);

		ret = m_dbConn->Execute(sql, (int)params.size(), &params[0], &result, NULL, NULL);
		if (ret == 0 && (int)result.m_rowids.size() > 0) {
			ret = result.OpenRecord(0, paf::string("name,thumbnail_path"), &record);
			if (ret == 0) {
				dbutil::Value val;
				ret = record->GetValue(paf::string("name"), &val);
				if (ret == 0) {
					if (val.type == SQLITE_TEXT)
						outName->assign(val.data.text, val.size);
					ret = record->GetValue(paf::string("thumbnail_path"), &val);
					if (ret == 0) {
						if (val.type == SQLITE_TEXT)
							outThumb->assign(val.data.text, val.size);
						else
							*outThumb = "";
					}
				}
			}
		}
	}

	int endRet = near_common::endDbTransaction(m_dbConn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x8100072e */
int NearProfileImpl::getFriendPlayLogs(paf::string userId, paf::list<NearProfilePlayLogItem> *outList,
				       bool withTitleInfo)
{
	if (m_dbConn == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	dbutil::RowidResult result;
	dbutil::RefPtr<dbutil::Record> record;
	int txRet = near_common::beginDbTransaction(m_dbConn, DBUTIL_TRANSACTION_DEFERRED);
	if (txRet != 0)
		return txRet;

	int ret;
	{
		paf::string sql("SELECT rowid FROM tbl_play_log WHERE user_id = ?;");
		paf::vector<dbutil::Value> params;
		near_common::appendStringParam(params, userId);
		near_common::logSqlWithParams(sql, params);

		ret = m_dbConn->Execute(sql, (int)params.size(), &params[0], &result, NULL, NULL);
		if (ret == 0) {
			for (int i = 0; i < (int)result.m_rowids.size() && i < 5; ++i) {
				NearProfilePlayLogItem item;
				ret = result.OpenRecord(i, paf::string("level, title_id"), &record);
				if (ret != 0)
					break;

				dbutil::Value val;
				ret = record->GetValue(paf::string("level"), &val);
				if (ret != 0)
					break;
				if (val.type == SQLITE_FLOAT)
					item.level = (int)val.data.real;

				ret = record->GetValue(paf::string("title_id"), &val);
				if (ret != 0)
					break;
				if (val.type == SQLITE_TEXT)
					sce_paf_strncpy(item.titleId, val.data.text, 51);

				if (withTitleInfo) {
					paf::string titleName;
					paf::string thumbPath;
					ret = getTitleInfo(item.titleId, &titleName, &thumbPath);
					if (ret != 0) {
						item.titleName[0] = '\0';
						item.thumbnailPath[0] = '\0';
					} else {
						sce_paf_strncpy(item.titleName, titleName.c_str(), 129);
						sce_paf_strncpy(item.thumbnailPath, thumbPath.c_str(), 128);
					}
				} else {
					item.titleName[0] = '\0';
					item.thumbnailPath[0] = '\0';
				}

				outList->push_back(item);
			}
		}
	}

	int endRet = near_common::endDbTransaction(m_dbConn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x810009e8 */
int NearProfileImpl::getFriendUserInfo(paf::string userId, int *outEncounters, SceRtcTick *outTime,
				       char *outAddress, paf::string *outUpdateTime)
{
	if (outAddress == NULL)
		return NEAR_PROFILE_ERROR_INVALID_ARG;

	*outEncounters = 0;
	outAddress[0] = '\0';

	if (m_canceled)
		return NEAR_PROFILE_ERROR_CANCELED;
	if (m_dbConn == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	dbutil::RowidResult result;
	dbutil::RefPtr<dbutil::Record> record;
	int txRet = near_common::beginDbTransaction(m_dbConn, DBUTIL_TRANSACTION_DEFERRED);
	if (txRet != 0)
		return txRet;

	int ret;
	{
		paf::string sql("SELECT rowid, update_time FROM tbl_friend WHERE user_id = ?;");
		paf::vector<dbutil::Value> params;
		near_common::appendStringParam(params, userId);
		near_common::logSqlWithParams(sql, params);

		ret = m_dbConn->Execute(sql, (int)params.size(), &params[0], &result, NULL, NULL);
		if (ret == 0) {
			if ((int)result.m_rowids.size() > 0) {
				dbutil::RefPtr<dbutil::Record> friendRec;
				ret = result.OpenRecord(0, paf::string("update_time"), &friendRec);
				if (ret == 0) {
					ret = near_common::getRecordString(friendRec, "update_time",
									   outUpdateTime);
					if (ret == 0)
						ret = paf::rtc::ParseRFC3339(&outTime->tick,
									     outUpdateTime->c_str());
				}
			}

			if (ret == 0) {
				sql = "SELECT rowid FROM tbl_user WHERE user_id = ?;";
				near_common::logSqlWithParams(sql, params);
				ret = m_dbConn->Execute(sql, (int)params.size(), &params[0], &result,
							NULL, NULL);
				if (ret == 0 && (int)result.m_rowids.size() > 0) {
					ret = result.OpenRecord(
						0,
						paf::string("number_of_encounters, encounter_time,encounter_address,update_time"),
						&record);
					if (ret == 0) {
						dbutil::Value val;
						ret = record->GetValue(paf::string("number_of_encounters"),
								       &val);
						if (ret == 0) {
							if (val.type == SQLITE_INTEGER) {
								*outEncounters = (val.data.integer <= 0x7FFFFFFFLL)
									? (int)val.data.integer
									: 0x7FFFFFFF;
							}
							ret = record->GetValue(paf::string("encounter_time"),
									       &val);
							if (ret == 0) {
								outTime->tick = 0;
								if (val.type == SQLITE_TEXT)
									ret = paf::rtc::ParseRFC3339(&outTime->tick,
												     val.data.text);
								if (ret == 0) {
									ret = record->GetValue(
										paf::string("encounter_address"),
										&val);
									if (ret == 0) {
										if (val.type == SQLITE_TEXT)
											sce_paf_strncpy(outAddress,
													val.data.text, 193);
										ret = record->GetValue(
											paf::string("update_time"),
											&val);
										if (ret == 0 &&
										    val.type == SQLITE_TEXT)
											outUpdateTime->assign(val.data.text,
													      val.size);
									}
								}
							}
						}
					}
				}
			}
		}
	}

	int endRet = near_common::endDbTransaction(m_dbConn, ret);
	if (endRet != 0)
		return endRet;
	if ((int)result.m_rowids.size() <= 0)
		return NEAR_PROFILE_ERROR_NOT_FOUND;
	return ret;
}

/* 0x81001072 */
int NearProfileImpl::isOnlineIdHidden(bool *outHidden)
{
	paf::string val;
	int ret = 0;
	bool recreated = false;
	int validFiles = 0;
	int missingKeys = 0;

	if (near_common::IniFileManager::s_instance == NULL)
		near_common::IniFileManager::s_instance = new near_common::IniFileManager();

	near_common::IniFileManager *mgr = near_common::IniFileManager::s_instance;
	if (mgr == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	mgr->Initialize(m_heap, false);
	mgr = near_common::IniFileManager::s_instance;
	near_common::PreservationIniFile *settingIni = mgr->m_settingIni;
	if (settingIni != NULL) {
		if (settingIni->Load(&validFiles, &recreated, &missingKeys) != 0) {
			ret = NEAR_PROFILE_ERROR_INTERNAL;
		} else {
			int getRet = settingIni->GetString("key_disclose_online_id", &val);
			*outHidden = (sce_paf_atoi(val.c_str()) == 0);
			if (getRet != 0)
				ret = NEAR_PROFILE_ERROR_INTERNAL;
		}
		mgr = near_common::IniFileManager::s_instance;
	} else {
		ret = NEAR_PROFILE_ERROR_INTERNAL;
	}

	if (mgr != NULL) {
		mgr->Finalize();
		delete near_common::IniFileManager::s_instance;
	}
	return ret;
}

/* 0x810011b0 */
int NearProfileImpl::getStatusUpdateCount(int *outCount)
{
	if (m_dbConn == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	dbutil::RowidResult result;
	dbutil::RefPtr<dbutil::Record> record;
	int txRet = near_common::beginDbTransaction(m_dbConn, DBUTIL_TRANSACTION_DEFERRED);
	if (txRet != 0)
		return txRet;

	int ret = m_dbConn->Execute(
		paf::string("SELECT rowid, number_of_public_updates, number_of_activity_updates FROM tbl_status;"),
		0, NULL, &result, NULL, NULL);
	if (ret == 0 && (int)result.m_rowids.size() == 1) {
		ret = result.OpenRecord(
			0,
			paf::string("number_of_public_updates, number_of_activity_updates"),
			&record);
		if (ret == 0) {
			dbutil::Value val;
			ret = record->GetValue(paf::string("number_of_public_updates"), &val);
			if (ret == 0 && val.type == SQLITE_INTEGER) {
				int pubUpdates = (int)val.data.integer;
				ret = record->GetValue(paf::string("number_of_activity_updates"), &val);
				if (ret == 0 && val.type == SQLITE_INTEGER) {
					ret = 0;
					*outCount = (int)val.data.integer + pubUpdates;
				}
			}
		}
	}

	int endRet = near_common::endDbTransaction(m_dbConn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x810013b0 */
int NearProfileImpl::openResources()
{
	if (m_opened)
		return 0;

	m_canceled = false;
	paf::string mountPoint;
	int ret = near_common::AppDataMount::GetInstance()->Mount(&mountPoint);
	if (ret != 0) {
		if (ret != NEAR_MOUNT_ERROR_ALREADY) {
			m_mountFailed = true;
			return ret;
		}
		m_alreadyMounted = true;
	}

	if (m_dbConn == NULL) {
		m_dbConn = new dbutil::Connection();
		if (m_dbConn == NULL)
			return NEAR_PROFILE_ERROR_INTERNAL;

		paf::string dbPath;
		int mpRet = near_common::AppDataMount::GetInstance()->GetMountPoint(&dbPath);
		if (mpRet != 0) {
			delete m_dbConn;
			m_dbConn = NULL;
			return mpRet;
		}

		dbPath += "db/near.db";
		if (!paf::LocalFile::Exists(dbPath.c_str())) {
			delete m_dbConn;
			m_dbConn = NULL;
			return NEAR_PROFILE_ERROR_NO_DB;
		}

		int openRet = m_dbConn->Open(dbPath, 0x10000001);
		if (openRet != 0) {
			delete m_dbConn;
			m_dbConn = NULL;
			return openRet;
		}

		ret = m_dbConn->SetBusyTimeout(10000);
		if (ret != 0)
			return ret;
	}

	m_heap = new paf::memory::HeapAllocator(NULL, 0x19000, "ScePafHeap", NULL);
	if (m_heap == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	m_opened = true;
	return ret;
}

/* 0x81001672 */
int NearProfileImpl::getFriendSummary(const SceNpId *npId, NearProfileSummary *outSummary)
{
	if (npId == NULL)
		return NEAR_PROFILE_ERROR_INVALID_ARG;

	bool underage = true;
	int restricted;
	int age;
	int ret = sceNpManagerGetContentRatingFlag(&restricted, &age);
	if (ret == NP_MANAGER_ERROR_NO_ACCOUNT)
		ret = NEAR_PROFILE_ERROR_NO_ACCOUNT;
	else if (ret == 0)
		underage = (age < 18);

	if (ret != 0)
		return ret;
	if (underage)
		return NEAR_PROFILE_ERROR_UNDERAGE;

	bool hasUserInfo = true;
	int res = openResources();
	if (res != 0) {
		if (res != NEAR_PROFILE_ERROR_NO_DB)
			res = NEAR_PROFILE_ERROR_INTERNAL;
	} else {
		int updateCount = 0;
		if (getStatusUpdateCount(&updateCount) != 0) {
			res = NEAR_PROFILE_ERROR_INTERNAL;
		} else if (updateCount == 0) {
			res = NEAR_PROFILE_ERROR_NO_DB;
		} else {
			bool hidden = true;
			if (isOnlineIdHidden(&hidden) != 0) {
				res = NEAR_PROFILE_ERROR_INTERNAL;
			} else if (hidden) {
				res = NEAR_PROFILE_ERROR_DISCLOSE_OFF;
			} else {
				paf::string userId;
				if (near_common::npIdToJidString(npId, &userId) != 0) {
					res = NEAR_PROFILE_ERROR_INTERNAL;
				} else {
					paf::string updateTime;
					SceRtcTick encTime;
					char encAddr[193];
					int userRet = getFriendUserInfo(userId, &outSummary->numberOfEncounters,
									&encTime, encAddr, &updateTime);
					if (userRet != 0) {
						if (userRet != NEAR_PROFILE_ERROR_NOT_FOUND) {
							res = NEAR_PROFILE_ERROR_INTERNAL;
							closeResources();
							return res;
						}
						hasUserInfo = false;
					}

					paf::list<NearProfilePlayLogItem> playLogs;
					res = getFriendPlayLogs(userId, &playLogs, false);
					if (res != 0) {
						res = NEAR_PROFILE_ERROR_INTERNAL;
					} else if (playLogs.size() != 0) {
						outSummary->compatibilityScore = calcCompatibility(playLogs);
					} else if (!hasUserInfo) {
						res = NEAR_PROFILE_ERROR_NO_DATA;
					} else {
						outSummary->compatibilityScore = -1;
						res = 0;
					}
				}
			}
		}
	}

	closeResources();
	return res;
}

/* 0x810019e4 */
int NearProfileImpl::getFriendDetail(const SceNpId *npId, NearProfileFriendDetail *outDetail)
{
	if (npId == NULL)
		return NEAR_PROFILE_ERROR_INVALID_ARG;

	int res = openResources();
	if (res != 0) {
		if (res != NEAR_PROFILE_ERROR_NO_DB)
			res = NEAR_PROFILE_ERROR_INTERNAL;
	} else {
		int updateCount = 0;
		if (getStatusUpdateCount(&updateCount) != 0) {
			res = NEAR_PROFILE_ERROR_INTERNAL;
		} else if (updateCount == 0) {
			res = NEAR_PROFILE_ERROR_NO_DB;
		} else {
			bool hidden = true;
			if (isOnlineIdHidden(&hidden) != 0) {
				res = NEAR_PROFILE_ERROR_INTERNAL;
			} else if (hidden) {
				res = NEAR_PROFILE_ERROR_DISCLOSE_OFF;
			} else {
				paf::string userId;
				if (near_common::npIdToJidString(npId, &userId) != 0) {
					res = NEAR_PROFILE_ERROR_INTERNAL;
				} else {
					paf::string updateTime;
					int userRet = getFriendUserInfo(userId, &outDetail->numberOfEncounters,
									&outDetail->encounterTime,
									outDetail->encounterAddress,
									&updateTime);
					bool hasUserInfo = true;
					if (userRet != 0) {
						if (userRet != NEAR_PROFILE_ERROR_NOT_FOUND) {
							res = NEAR_PROFILE_ERROR_INTERNAL;
							closeResources();
							return res;
						}
						hasUserInfo = false;
					}

					paf::list<NearProfilePlayLogItem> playLogs;
					res = getFriendPlayLogs(userId, &playLogs, true);
					if (res != 0) {
						res = NEAR_PROFILE_ERROR_INTERNAL;
					} else {
						int count = 0;
						for (paf::list<NearProfilePlayLogItem>::iterator it = playLogs.begin();
						     it != playLogs.end(); ++it) {
							outDetail->playLogs[count] = *it;
							sce_paf_strncpy(outDetail->playLogs[count].titleId,
									it->titleId, 51);
							sce_paf_strncpy(outDetail->playLogs[count].titleName,
									it->titleName, 129);
							sce_paf_strncpy(outDetail->playLogs[count].thumbnailPath,
									it->thumbnailPath, 128);
							++count;
						}
						outDetail->playLogCount = count;

						if (count == 0) {
							if (!hasUserInfo) {
								res = NEAR_PROFILE_ERROR_NO_DATA;
								closeResources();
								return res;
							}
							res = 0;
							outDetail->compatibilityScore = -1;
						} else {
							outDetail->compatibilityScore = calcCompatibility(playLogs);
						}
					}
				}
			}
		}
	}

	closeResources();
	return res;
}

/* 0x81001e00 */
__attribute__((noinline))
int NearProfileImpl::checkAvailability()
{
	bool underage = true;
	int restricted;
	int age;
	int ret = sceNpManagerGetContentRatingFlag(&restricted, &age);
	if (ret == NP_MANAGER_ERROR_NO_ACCOUNT)
		ret = NEAR_PROFILE_ERROR_NO_ACCOUNT;
	else if (ret == 0)
		underage = (age < 18);

	if (ret != 0)
		return ret;
	if (underage)
		return NEAR_PROFILE_ERROR_UNDERAGE;

	int res = openResources();
	if (res != 0) {
		if (res != NEAR_PROFILE_ERROR_NO_DB)
			res = NEAR_PROFILE_ERROR_INTERNAL;
	} else {
		int updateCount = 0;
		if (getStatusUpdateCount(&updateCount) != 0) {
			res = NEAR_PROFILE_ERROR_INTERNAL;
		} else if (updateCount == 0) {
			res = NEAR_PROFILE_ERROR_NO_DB;
		} else {
			bool hidden = true;
			res = isOnlineIdHidden(&hidden);
			if (res != 0)
				res = NEAR_PROFILE_ERROR_INTERNAL;
			else if (hidden)
				res = NEAR_PROFILE_ERROR_DISCLOSE_OFF;
		}
	}

	closeResources();
	return res;
}

/* 0x81001eea */
int NearProfileImpl::getSelfTitleInfo(const char *titleId, paf::string *outName,
				      paf::string *outThumb, bool *outPrivate)
{
	*outName = "";
	*outThumb = "";
	*outPrivate = true;

	if (m_dbConn == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	dbutil::RowidResult result;
	dbutil::RefPtr<dbutil::Record> record;
	int txRet = near_common::beginDbTransaction(m_dbConn, DBUTIL_TRANSACTION_DEFERRED);
	if (txRet != 0)
		return txRet;

	int ret;
	{
		paf::string sql("SELECT rowid FROM tbl_title_mine WHERE id = ?;");
		paf::vector<dbutil::Value> params;
		near_common::appendStringParam(params, titleId);
		near_common::logSqlWithParams(sql, params);

		ret = m_dbConn->Execute(sql, (int)params.size(), &params[0], &result, NULL, NULL);
		if (ret == 0 && (int)result.m_rowids.size() > 0) {
			ret = result.OpenRecord(0, paf::string("name,thumbnail_path,private_flag"),
						&record);
			if (ret == 0) {
				dbutil::Value val;
				ret = record->GetValue(paf::string("name"), &val);
				if (ret == 0) {
					if (val.type == SQLITE_TEXT)
						outName->assign(val.data.text, val.size);
					ret = record->GetValue(paf::string("thumbnail_path"), &val);
					if (ret == 0) {
						if (val.type == SQLITE_TEXT)
							outThumb->assign(val.data.text, val.size);
						ret = record->GetValue(paf::string("private_flag"), &val);
						if (ret == 0 && val.type == SQLITE_INTEGER)
							*outPrivate = (val.data.integer != 0);
					}
				}
			}
		}
	}

	int endRet = near_common::endDbTransaction(m_dbConn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x810022b6 */
int NearProfileImpl::getSelfPlayLogs(paf::list<NearProfilePlayLogItem> *outList)
{
	SceUInt32 count = 5;
	PlaylogTitleId titles[5];
	int levels[5];

	int ret = near_common::getRecentApps(&count, 0, titles);
	if (ret != 0)
		return ret;
	if (count > 5)
		count = 5;
	if (count == 0)
		return ret;

	for (SceUInt32 i = 0; i < count; ++i) {
		PlaylogStats stats;
		ret = near_common::getPlayStats(titles[i].id, 10, &stats);
		if (ret >= 0)
			levels[i] = near_common::calcPlayLevel(&stats, 10);
	}

	for (SceUInt32 i = 0; i < count && i < 5; ++i) {
		NearProfilePlayLogItem item;
		item.level = levels[i];
		sce_paf_strncpy(item.titleId, titles[i].id, 51);

		paf::string titleName;
		paf::string thumbPath;
		bool isPrivate = true;
		ret = getSelfTitleInfo(item.titleId, &titleName, &thumbPath, &isPrivate);
		if (ret != 0) {
			item.titleName[0] = '\0';
			item.thumbnailPath[0] = '\0';
		} else {
			sce_paf_strncpy(item.titleName, titleName.c_str(), 129);
			sce_paf_strncpy(item.thumbnailPath, thumbPath.c_str(), 128);
		}

		if (!isPrivate)
			outList->push_back(item);
	}

	return ret;
}

/* 0x810023f8 */
int NearProfileImpl::getLatestSpot(SceRtcTick *outTime, paf::string *outAddress)
{
	outTime->tick = 0;
	*outAddress = "";

	if (m_canceled)
		return NEAR_PROFILE_ERROR_CANCELED;
	if (m_dbConn == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	dbutil::RowidResult result;
	int txRet = near_common::beginDbTransaction(m_dbConn, DBUTIL_TRANSACTION_DEFERRED);
	if (txRet != 0)
		return txRet;

	int ret;
	{
		paf::string sql("SELECT rowid FROM tbl_spot WHERE status=2 ORDER BY record_time DESC LIMIT 1;");
		near_common::logSql(sql);

		ret = m_dbConn->Execute(sql, 0, NULL, &result, NULL, NULL);
		if (ret == 0 && (int)result.m_rowids.size() > 0) {
			dbutil::RefPtr<dbutil::Record> record;
			ret = result.OpenRecord(0, paf::string("record_time, address"), &record);
			if (ret == 0) {
				paf::string timeStr;
				ret = near_common::getRecordString(record, "record_time", &timeStr);
				if (ret == 0) {
					ret = paf::rtc::ParseRFC3339(&outTime->tick, timeStr.c_str());
					if (ret == 0)
						ret = near_common::getRecordString(record, "address",
										   outAddress);
				}
			}
		}
	}

	int endRet = near_common::endDbTransaction(m_dbConn, ret);
	if (endRet != 0)
		return endRet;
	if ((int)result.m_rowids.size() <= 0)
		return NEAR_PROFILE_ERROR_NOT_FOUND;
	return ret;
}

/* 0x810026c6 */
int NearProfileImpl::getDistanceType(int *outType)
{
	int ret = 0;
	if (near_common::IniFileManager::s_instance == NULL)
		near_common::IniFileManager::s_instance = new near_common::IniFileManager();

	near_common::IniFileManager *mgr = near_common::IniFileManager::s_instance;
	if (mgr == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;

	mgr->Initialize(m_heap, false);
	mgr = near_common::IniFileManager::s_instance;
	if (mgr->m_settingIni != NULL) {
		if (mgr->m_settingIni->GetInt("key_distance_type", outType) != 0)
			ret = NEAR_PROFILE_ERROR_INTERNAL;
		mgr = near_common::IniFileManager::s_instance;
	} else {
		ret = NEAR_PROFILE_ERROR_INTERNAL;
	}

	if (mgr != NULL) {
		mgr->Finalize();
		delete near_common::IniFileManager::s_instance;
	}
	return ret;
}

/* 0x81002772 */
int NearProfileImpl::getSelfStatus(int *outItems, int *outTitles, int *outUsers,
				   int *outDistType, int *outDistance)
{
	if (m_dbConn == NULL)
		return NEAR_PROFILE_ERROR_INTERNAL;
	if (m_canceled)
		return NEAR_PROFILE_ERROR_CANCELED;

	int ret = getDistanceType(outDistType);
	if (ret != 0)
		return ret;

	ret = near_common::beginDbTransaction(m_dbConn, DBUTIL_TRANSACTION_DEFERRED);
	if (ret != 0)
		return ret;

	dbutil::RowidResult result;
	{
		paf::string sql("SELECT ROWID FROM tbl_status;");
		near_common::logSql(sql);

		ret = m_dbConn->Execute(sql, 0, NULL, &result, NULL, NULL);
		if (ret == 0 && (int)result.m_rowids.size() > 0) {
			dbutil::RefPtr<dbutil::Record> record;
			ret = result.OpenRecord(0, paf::string("*"), &record);
			if (ret == 0) {
				ret = near_common::getRecordInt(record, "number_of_items", outItems);
				if (ret == 0) {
					ret = near_common::getRecordInt(record, "number_of_titles", outTitles);
					if (ret == 0) {
						ret = near_common::getRecordInt(record, "number_of_users", outUsers);
						if (ret == 0) {
							float dist = 0.0f;
							ret = near_common::getRecordFloat(record, "travel_distance",
											  &dist);
							if (ret == 0)
								*outDistance = (int)dist;
						}
					}
				}
			}
		}
	}

	int endRet = near_common::endDbTransaction(m_dbConn, ret);
	if (endRet != 0)
		return endRet;
	if ((int)result.m_rowids.size() <= 0)
		return NEAR_PROFILE_ERROR_NOT_FOUND;
	return ret;
}

/* 0x81002a28 */
int NearProfileImpl::getSelfDetail(NearProfileSelfDetail *outDetail)
{
	int res = openResources();
	if (res != 0) {
		if (res != NEAR_PROFILE_ERROR_NO_DB)
			res = NEAR_PROFILE_ERROR_INTERNAL;
	} else {
		int updateCount = 0;
		if (getStatusUpdateCount(&updateCount) != 0) {
			res = NEAR_PROFILE_ERROR_INTERNAL;
		} else if (updateCount == 0) {
			res = NEAR_PROFILE_ERROR_NO_DB;
		} else {
			res = getSelfStatus(&outDetail->numberOfItems, &outDetail->numberOfTitles,
					    &outDetail->numberOfUsers, &outDetail->distanceType,
					    &outDetail->travelDistance);
			if (res == 0) {
				res = isOnlineIdHidden(&outDetail->hideOnlineId);
				if (res != 0) {
					res = NEAR_PROFILE_ERROR_INTERNAL;
				} else if (outDetail->hideOnlineId) {
					outDetail->playLogCount = 0;
					outDetail->address[0] = '\0';
					outDetail->recordTime.tick = 0;
				} else {
					{
						paf::string addr;
						res = getLatestSpot(&outDetail->recordTime, &addr);
						if (res == 0)
							sce_paf_strncpy(outDetail->address, addr.c_str(), 193);
					}
					if (res == 0) {
						paf::list<NearProfilePlayLogItem> playLogs;
						res = getSelfPlayLogs(&playLogs);
						if (res != 0) {
							res = NEAR_PROFILE_ERROR_INTERNAL;
						} else {
							int count = 0;
							for (paf::list<NearProfilePlayLogItem>::iterator it = playLogs.begin();
							     it != playLogs.end(); ++it) {
								outDetail->playLogs[count] = *it;
								++count;
							}
							outDetail->playLogCount = count;
						}
					}
				}
			}
		}
	}

	closeResources();
	return res;
}

/* 0x81002c52 */
__attribute__((noinline))
int NearProfileImpl::cancel()
{
	m_canceled = true;
	return 0;
}
