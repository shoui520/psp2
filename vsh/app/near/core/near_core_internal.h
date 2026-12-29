/*
 * Internal class and helper declarations shared across vsh/app/near/core/.
 * Layouts and virtual slots verified from NPXS10025 3.650.011-CEX.
 */
#ifndef VSH_APP_NEAR_CORE_INTERNAL_H
#define VSH_APP_NEAR_CORE_INTERNAL_H

#include <common/shared_ptr.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>
#include <bXCe/bxce_internal.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "near_core.h"

#define NEAR_CORE_ERR_HTTP_STATUS	((int)0x80104508)
#define NEAR_CORE_ERR_VERIFY_FAILED	((int)0x8010450D)
#define NEAR_CORE_ERR_SRV_MAINTENANCE	((int)0x8010450F)
#define NEAR_CORE_ERR_SRV_BEFORE	((int)0x80104510)
#define NEAR_CORE_ERR_SRV_END		((int)0x80104511)
#define NEAR_CORE_ERR_SRV_HTTP_ERROR	((int)0x80104512)
#define NEAR_CORE_ERR_SRV_PARSE_ERROR	((int)0x80104513)
#define NEAR_CORE_ERR_SRV_BAD_SIGNATURE	((int)0x80104514)

struct NearServerStatusInfo {
	paf::string signature;
	paf::string status;
	paf::string nearFqdn;
	paf::string giftFqdn;
};

/* Base operation with cancel flag and lightweight mutex (0x8102dafc..0x8102db4a). */
class NearOpBase {
public:
	NearOpBase();
	virtual ~NearOpBase();

	virtual int Cancel();
	virtual bool IsCanceled() const;
	virtual int Lock();
	virtual int Unlock();

	bool m_canceled;
	SceKernelLwMutexWork m_lwMutex __attribute__((aligned(16)));
};

/* Base for rowid-backed query operations (vtable 0x8107A50C, 0x8103003e..0x81030118). */
class NearQueryOpBase : public NearOpBase {
public:
	NearQueryOpBase();
	virtual ~NearQueryOpBase();

	virtual int GetCount() const;
	virtual int Execute(void *query) = 0;
	virtual int GetEntry(unsigned int index, SceUInt64 *outEntry);
	virtual int StartQuery(void *query);

	int m_count;
	int m_tableType;
	int m_isRunning;
	dbutil::RowidResult *m_rowidResult;
	paf::vector<SceUInt64> m_entries;
};

/* Base for status/update operations (vtable 0x8107A53C, 0x81030c02..0x81030cae). */
class NearStatusOpBase : public NearOpBase {
public:
	NearStatusOpBase();
	virtual ~NearStatusOpBase();

	virtual int ExecuteStatus(const void *req) = 0;
	virtual int CheckReady();

	int m_readyState;
	int m_errorCode;
};

/* SAX XML + HTTP request helper (vtable 0x8107A57C, 0x81030d08..0x81031658). */
class NearXmlHttpRequest {
public:
	NearXmlHttpRequest();
	virtual ~NearXmlHttpRequest();

	int Initialize();
	int Finalize();
	int FinalizeUnlocked();
	int CreateConnection(const char *url);
	int DeleteConnection();
	void SetSaxHandler(bXCe::Sax::DocumentHandler *handler, void *userData);
	int AddHeader(const char *name, const char *value, unsigned int mode);
	int DisableSslVerify();
	int SendRequest(int method, const char *path, const void *body, SceSize bodySize,
			paf::vector<SceUInt8> *outBinary, paf::string *outXml, bool trackProgress);
	int GetProgress(SceUInt32 *outBytes, SceUInt32 *outTotal);
	int GetStatusCode(int *outStatus);
	int Abort();

	paf::thread::Mutex m_mutex;
	bXCe::Sax::Parser *m_parser;
	int m_templateId;
	int m_connId;
	int m_reqId;
	SceUInt32 m_recvBytes;
	SceUInt32 m_totalBytes;
	int m_httpStatus;
	bool m_aborted;
	paf::string m_url;
};

/* Resolves near.xml URL and checks server availability (0x8103054c..0x81030b66). */
int nearFetchStaticServerStatus(NearXmlHttpRequest *http, NearServerStatusInfo *outInfo);
int nearGetStaticServerUrl(paf::string *outBaseUrl, paf::string *outPath);
bool nearVerifyServerSignature(const NearServerStatusInfo *info, const paf::string &rawXml);

/* Shared SAX handler for simple <near result="XX"/> responses (0x81022c4c..0x81022f10). */
class NearResultOnlySaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearResultOnlySaxHandler();
	virtual ~NearResultOnlySaxHandler();

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);

	int m_result;
	int m_state;
};

/* Common dummy/debug giftdata.db path builder (0x8104fb96). */
int nearGetGiftDataDbPath(paf::string *outPath);
void nearRecordCheckinFailure(bool isAuto);

/* Table name & packed 64-bit rowid key helpers (0x8101d800, 0x8101d84a). */
const char *nearGetTableName(int tableId);
SceUInt64 nearMakeEntryKey(near_common::NearDbManager *dbMgr, int tableId, SceInt64 rowid);

struct NearTmdbTitleInfoRaw;
struct NearNeighborInfo;
struct NearEmotEntry;

struct NearTitleBrowseInfo {
	char titleId[0x21];
	char browseTime[0x81];
	char encounterTime[0x81];
	int status;
	bool isNew;
};

struct NearTitleMineTickEntry {
	paf::string titleId;
	SceRtcTick lastPlayTick;
};

/* Friend/title/play_log DB synchronization helpers (NPXS10025 0x8102db9c..0x8102ff7e). */
class NearTitleSyncSession {
public:
	NearTitleSyncSession(void *owner) : m_owner(owner), m_titleSession(NULL) {}

	int FetchAndCacheTitleInfo(const char *titleId, NearTmdbTitleInfoRaw *outInfo,
				   NearTitleBrowseInfo *outBrowse, int mode,
				   int unused, int *outHttpStatus);
	int InsertPlayLog(const NearNeighborInfo *neighbor, const NearEmotEntry *entry,
			  int *inOutMode);
	int ReplaceUserPlayLog(int type, const NearNeighborInfo *neighbor, int *inOutMode);
	int SyncTitleMineBatch(paf::list<NearTitleMineTickEntry> *entries);

	void *m_owner;
	void *m_titleSession;
};

int nearSyncFriendList(int type, paf::list<paf::string> *newList,
		       paf::list<paf::string> *curList);
int nearSyncFriendsPlayLogs(int type, NearXmlHttpRequest *http, int mode,
			    paf::list<paf::string> *userIds);
bool nearHasTitleId(const char *titleId, bool *refreshed);
int nearGetSelfPlayLevel(const char *titleId, float *outLevel);

/* Core operation handler facade (0x8101276a..0x81012968). */
struct NearOpHandlerInitParam {
	near_common::NearDbManager *dbMgr;
	void *giftDownloader;
};

class NearOpHandler {
public:
	static NearOpHandler *GetInstance();
	~NearOpHandler();

	int Initialize(const NearOpHandlerInitParam *param);
	int OpenPlaylogSession(void **outSession);
	int ClosePlaylogSession(void *session);
	int ExecutePlaylogQuery(void *session, NearPlaylogQuery *query);
	int GetPlaylogResult(void *session, int index, NearPlaylogTitleEntry *outEntry);
	int CancelPlaylog(void *session);
	int OpenStatusSession(void **outSession);
	int CloseStatusSession(void *session);
	int ExecuteStatusUpdate(void *session, const NearUpdateStatusRequest *req);

	near_common::NearDbManager *m_dbMgr;
	void *m_serverApi;
	void *m_titleMgr;
	void *m_giftDownloader;

private:
	NearOpHandler();
	static NearOpHandler *s_instance;
};

/* NearStatusUpdateOpHandler factory (0x8101b3d0). */
NearStatusOpBase *nearCreateStatusUpdateOp();
int nearInitStatusUpdateOp(NearStatusOpBase *op, near_common::NearDbManager *dbMgr,
			   void *serverApi, void *giftDownloader);

/* NearTitleFilter (near_title_filter.cpp, 0x8101cf74..0x8101d32c). */
class NearTitleFilter {
public:
	static NearTitleFilter *GetInstance();
	~NearTitleFilter();

	int Initialize(paf::memory::HeapAllocator *heap);
	void Finalize();
	void SetPlayedOnly(bool enabled);
	bool IsTitleAllowed(const char *titleId) const;
	bool IsTitlePrivate(const char *titleId) const;
	int LoadRecentTitles();
	int LoadPrivateTitles();
	int Reload();

private:
	NearTitleFilter();

	static NearTitleFilter *s_instance;

	paf::memory::HeapAllocator *m_heap;
	bool m_playedOnly;
	char *m_recentTitles;
	SceUInt32 m_recentCount;
	char *m_privateTitles;
	SceUInt32 m_privateCount;
};

/* NearServerApi / dummy provider (0x8101ed86..0x810248f4). */
int nearBuildDbInitParams(void *outParams);
int nearInitDummyGiftDataDb();
void *nearGetServerApi(bool useDummy);

/* Location & title providers (0x81024946..0x8102b8f2). */

/* Gift downloader / service subsystems (0x81031a50..0x8104de80). */
class NearGiftServerApi;
struct NearGiftSession;
struct NearGiftSummary;
struct NearUserGiftList;

struct NearSelectedGift {
	SceUInt8 slot;
	paf::string npCommId;
	int giftId;
	paf::string ownerJid;
	paf::string date;
	float lat;
	float lon;
	bool eligible;
	int playerRelation;
	float accuracy;
	SceInt64 elapsedSec;

	NearSelectedGift()
		: slot(0), giftId(0), lat(0.0f), lon(0.0f), eligible(false)
		, playerRelation(0), accuracy(0.0f), elapsedSec(0)
	{
	}
};

struct NearGiftUserInfo {
	paf::string jid;
	paf::string date;
	float lat;
	float lon;
	float accuracy;
	SceInt64 elapsedSec;

	NearGiftUserInfo() : lat(0.0f), lon(0.0f), accuracy(0.0f), elapsedSec(0) {}
};

struct NearGiftSpotEntry {
	SceInt64 rowid;
	paf::string recordTime;
	paf::string checkinTime;
	float latitude;
	float longitude;
	paf::string address;
	bool publicOnlineIdFlag;
	int encounterCount;

	NearGiftSpotEntry()
		: rowid(0), latitude(0.0f), longitude(0.0f)
		, publicOnlineIdFlag(false), encounterCount(0)
	{
	}
};

struct NearSendingGiftUpload {
	SceUInt8 slot;
	paf::string npCommId;
	int giftId;
	paf::string titleId;
	bool limited;
	int qty;
	paf::string expire;
	paf::string condition;
	paf::string info;
	paf::vector<SceUInt8> iconData;
	paf::vector<SceUInt8> payloadData;

	NearSendingGiftUpload() : slot(0), giftId(0), limited(true), qty(0) {}
};

class NearGiftDownloader {
public:
	NearGiftDownloader(NearGiftServerApi *api, near_common::NearDbManager *dbMgr);
	virtual ~NearGiftDownloader();

	int OpenSession(NearGiftSession *session, bool isBg);
	int CloseSession(NearGiftSession *session);
	int UpdateSendGiftPostTime(const paf::string &npCommId, const paf::string &titleId, int giftId);
	int LoadSendingGiftForUpload(NearGiftSession *session, const NearGiftSummary *summary,
				     NearSendingGiftUpload *outUpload);
	int DiffSendingGiftsWithServer(NearGiftSession *session,
				       paf::list<paf::string> *titleIds,
				       paf::list<NearGiftSummary> *outToUpload,
				       paf::list<NearGiftSummary> *outToDelete);
	int SyncSendingGifts(NearGiftSession *session,
			     paf::list<paf::string> *titleIds,
			     const char **restrictedTitleId);
	int FetchGiftInfoText(NearGiftSession *session, const char *ownerJid, SceUInt8 slot,
			      const char *npCommId, int giftId, paf::string *outText);
	int RegisterAndDownloadGift(NearGiftSession *session, const char *ownerJid,
				    SceUInt8 slot, const char *npCommId, int giftId,
				    const char *getTime, const char *getAddress,
				    bool getFlag, int getReason,
				    float lat, float lon, float distanceKm,
				    SceInt64 timeDiffSec);
	int CanReceiveGift(const paf::string &ownerJid, const NearGiftSummary *gift,
			   bool isFriend, bool isAuto, const paf::string &nowStr,
			   float distanceKm, bool *inOutCheckProb,
			   bool *outAlreadyHave, bool *outEligible);
	int SelectGiftFromUser(const NearGiftUserInfo *userInfo,
			       const NearUserGiftList *giftList,
			       bool isFriend, bool isAuto, float distanceKm,
			       const paf::string &nowStr, NearSelectedGift *outSelected);
	int DiscoverAndQueueGifts(NearGiftSession *session, int maxCount, bool isFriend,
				  int *outAddedCount, paf::list<NearGiftSpotEntry> *spots);
	int PruneExpiredGifts();
	int PruneOverflowGifts(int pendingCount, int getFlag);
	int DeleteReceivedGift(const char *ownerJid, const char *npCommId, int giftId, int status);
	int ClearDlProcName();
	int AcquireDlProcLock();
	int StartDownload(NearGiftSession *session, const NearGiftDownloadParam &param);
	int GetProgress(NearGiftSession *session, NearGiftDownloadProgress *outProgress);
	int CancelSession(NearGiftSession *session);

	NearGiftServerApi *m_api;
	near_common::NearDbManager *m_dbMgr;
};

void *nearCreateGiftDownloader(void *locProvider, near_common::NearDbManager *dbMgr);
int nearOpenGiftSession(void *downloader, void *session, bool isBg);
int nearCloseGiftSession(void *downloader, void *session);
int nearStartGiftDownload(void *downloader, void *session, const NearGiftDownloadParam &param);
int nearGetGiftProgress(void *downloader, void *session, NearGiftDownloadProgress *outProgress);
int nearCancelGiftSession(void *downloader, void *session);

/* Singleton reading tbl_status reserved_int_01/reserved_int_02 flags (0x8103019e..0x81030208). */
class NearStatusFlags {
public:
	static NearStatusFlags *GetInstance();

	int Initialize(near_common::NearDbManager *dbMgr);
	int Finalize();
	int GetFlags(bool *outHasPostedLocation, bool *outHasPostedEmot);
	int SetFlags(bool hasPostedLocation, bool hasPostedEmot);

private:
	NearStatusFlags() : m_dbMgr(NULL) {}

	near_common::NearDbManager *m_dbMgr;
};

struct NearGeoCoord {
	double latitude;
	double longitude;
	paf::string recordTime;

	NearGeoCoord() : latitude(0.0), longitude(0.0) {}
};

struct NearCheckinLocationEntry {
	SceUInt64 entryKey;
	paf::string recordTime;
	float latitude;
	float longitude;
	paf::string address;
	int recordType;
	bool isPrivate;
	int privacyFlags;
	bool isAuto;

	NearCheckinLocationEntry()
		: entryKey(0), latitude(0.0f), longitude(0.0f)
		, recordType(0), isPrivate(false), privacyFlags(0), isAuto(false)
	{
	}
};

struct NearContentsStatEntry;
struct NearEmotInfo;
struct NearSpotRecord {
	SceInt64 rowid;
	paf::string recordTime;
	paf::string checkinTime;
	float latitude;
	float longitude;
	paf::string address;
	bool publicOnlineIdFlag;

	NearSpotRecord()
		: rowid(0), latitude(0.0f), longitude(0.0f)
		, publicOnlineIdFlag(false)
	{
	}
};

struct NearRankCompareItem {
	int rowid;
	int rank;
	int users;
	float level;
	int isEligible;
	char titleId[0x21];
};

struct NearRepTitleResult {
	int reason;
	char firstTitle[0x21];
	char highLevelNewTitle[0x21];
	char risingTitle[0x21];
	char topTitle[0x21];
};

class NearServerApi;
struct NearCheckinSession;

class NearCheckinService {
public:
	NearCheckinService(NearServerApi *serverApi, near_common::NearDbManager *dbMgr,
			   void *giftDownloader);
	virtual ~NearCheckinService();

	int OpenSession(NearCheckinSession *session, bool isAuto);
	int CloseSession(NearCheckinSession *session);
	int CleanupOrphanedGiftDirs();
	float addDistanceIfToday(float addDist, float curDistToday,
				 const char *lastUpdateTime, const char *nowTime);
	float calcTotalDistance(const paf::vector<NearCheckinLocationEntry> *locs);
	bool isDuplicateSpot(int hoursAgo, bool isAutoCheckin,
			     const double latLon[2], float thresholdMeters);
	bool isInsideRecentSpotArea(int hoursAgo, const double latLon[2]);
	int prepareCheckinLocations(const paf::vector<SceUInt64> *keys, bool isAuto,
				    paf::list<NearGeoCoord> *outPublicCoords,
				    paf::list<NearGeoCoord> *outAreaCoords,
				    paf::vector<NearCheckinLocationEntry> *outLocs);
	int buildEmotAndStats(const paf::vector<SceUInt64> *titleKeys,
			      paf::list<NearContentsStatEntry> *outStats,
			      NearEmotInfo *outEmot);
	bool containsString(const paf::string &needle, const paf::list<paf::string> *haystack);
	int loadFriendIds(int mode, paf::list<paf::string> *outIds);
	int loadAllFriendIds(paf::list<paf::string> *outIds);
	int loadDiscoveredSpots(NearCheckinSession *session, paf::list<NearSpotRecord> *outSpots);
	int loadPendingSpots(NearCheckinSession *session, bool includeAll,
			     paf::list<NearSpotRecord> *outSpots);
	int loadSpotRankItems(int rankType, int spotId, NearRankCompareItem *outItems,
			      int *inOutCount, bool *refreshed);
	int compareSpotRankings(int rankType, int curSpotId, int prevSpotId,
				int *outRankChanges, int *outCount,
				NearRepTitleResult *outResult, int *outScore,
				bool *refreshed);
	int checkUserEncounters(const NearSpotRecord *spot, bool *outFound,
				paf::string *outUserId, int *outReason,
				int *outEncounters);
	int updateRepresentativeTitle(const NearSpotRecord *spot, const double bounds[4],
				      int *outScore, bool *refreshed);
	int ExecuteCheckin(NearCheckinSession *session, const NearCheckinRequest *req);
	int ExecuteDiscover(NearCheckinSession *session, NearDiscoverRequest *req);
	int CancelSession(NearCheckinSession *session);

	NearServerApi *m_serverApi;
	near_common::NearDbManager *m_dbMgr;
	void *m_giftDownloader;
	bool m_canceled;
	paf::list<paf::string> m_pendingTitles;
};

void *nearCreateCheckinService(void *serverApi, near_common::NearDbManager *dbMgr,
			       void *giftDownloader);
int nearOpenCheckinOp(void *service, void *session, bool isAuto);
int nearCloseCheckinOp(void *service, void *session);
int nearCancelCheckinOp(void *service, void *session);

void *nearGetTitleIdListInstance();
void nearReleaseTitleIdList(void *list);
int nearInitAuxSubsystems();
void nearTermAuxSubsystems();

/* Location provider handle embedded as SharedPtr in NearCheckinSession (0x81024946..0x81024a84). */
class NearLocationProvider {
public:
	NearLocationProvider() : m_canceled(false) {}
	virtual ~NearLocationProvider() {}
	virtual int GetLocation(int unused0, int unused1, paf::string *outLocation)
	{
		(void)unused0;
		(void)unused1;
		if (outLocation == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		outLocation->clear();
		m_canceled = false;
		*outLocation = "";
		return 0;
	}
	int Cancel()
	{
		m_canceled = true;
		return 0;
	}

	bool m_canceled;
};

/* Session objects (0x8104252e = 0x88B, 0x8103a192 = 0x118B). */
struct NearGiftSession {
	NearXmlHttpRequest http;
	near_common::AuthManager auth;
};

struct NearCheckinSession {
	NearXmlHttpRequest http;
	NearGiftSession giftSession;
	near_common::AuthManager auth;
	paf::common::SharedPtr<NearLocationProvider> locProvider;

	NearCheckinSession();
	~NearCheckinSession() {}
};

/* Session object factories (0x8104252e). */
void *nearCreateGiftSessionObj();

/* Debug/dummy importers called when DebugFlags::IsDebugMode() is true (0x8100f4d8..0x81011b64). */
void nearRunDebugGiftImport(NearCore *core);
void nearRunDebugDbSeed(NearCore *core);
void nearRunDebugStatusSeed(NearCore *core);

#endif /* VSH_APP_NEAR_CORE_INTERNAL_H */
