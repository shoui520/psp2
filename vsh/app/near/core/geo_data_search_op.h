/*
 * GeoDataSearchOpHandler: executes read-only queries against Near's SQLite DB
 * tables and returns packed 64-bit (tableId << 48 | rowid) entries.
 * Verified from NPXS10025 3.650.011-CEX (vtable 0x8107A154, 11 slots).
 */
#ifndef VSH_APP_NEAR_CORE_GEO_DATA_SEARCH_OP_H
#define VSH_APP_NEAR_CORE_GEO_DATA_SEARCH_OP_H

#include "near_core_internal.h"
#include "../auto_location/location_recorder.h"

#include <std/list>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>

namespace dbutil {
class Connection;
class RowidResult;
struct Value;
}

struct NearLocationRecord;
struct NearNeighborInfo;

class GeoDataSearchOpHandler : public NearQueryOpBase {
public:
	GeoDataSearchOpHandler();
	virtual ~GeoDataSearchOpHandler();

	virtual int Execute(void *query);
	virtual int StartQuery(void *query);
	virtual int Init(near_common::NearDbManager *dbMgr, void *serverApi);

	int execSql(int tableId, const char *sql, dbutil::RowidResult *res);
	inline int execSqlParams(int tableId, const paf::string &sql,
				 const paf::vector<dbutil::Value> &params,
				 dbutil::RowidResult *res);
	int updatePrivacyFlags(paf::vector<NearLocationRecord> *records, int *outPublicCount);
	int readLocationRecord(NearLocationRecord *outRec, near_common::NearDbManager *dbMgr,
			       SceUInt64 entryKey);
	int insertTitleProfile(const char *titleId, SceInt64 *outRowid);
	int deleteTitleProfile(int flag);
	int loadUserIds(int mode, paf::list<paf::string> *outUsers);
	int rebuildTitleProfile(NearPlaylogQuery *q, const paf::list<paf::string> *users);
	int executeTitleProfileQuery(NearPlaylogQuery *q);
	int searchLocations(NearPlaylogQuery *q);
	int updateRadarItems(const paf::list<NearNeighborInfo> *neighbors,
			     paf::vector<SceUInt64> *outEntries,
			     SceInt64 spotId);
	int refreshRadarUser(NearPlaylogQuery *q);
	int isTitleInTopN(const paf::string &titleId, int maxRank,
			  const paf::list<paf::string> *titles, int *outExcluded);
	int deleteRankItemsByType(dbutil::Connection *conn, int type);
	int loadRankedTitleIds(dbutil::Connection *conn, int type,
			       paf::list<paf::string> *outTitles);

	int queryPrivacyArea(NearPlaylogQuery *q);
	int querySpot(NearPlaylogQuery *q);
	int getLastCheckinTime(char *outBuf);
	int queryLocation(NearPlaylogQuery *q);
	int queryTypeToRankType(int queryType);
	int deleteRankByType(NearPlaylogQuery *q);
	int queryRank(NearPlaylogQuery *q);
	int querySpotRank(NearPlaylogQuery *q);
	int queryWeeklyRank(NearPlaylogQuery *q);
	int rebuildWeeklyRankItems(int rankType, const paf::string *startTime,
				   const paf::string *endTime);
	int queryRankItem(int type, SceInt64 spotId);
	int queryRankByRowid(NearPlaylogQuery *q);
	int queryPlayLogFriends(NearPlaylogQuery *q);
	int insertRadarItems(const paf::list<NearNeighborInfo> *neighbors,
			     paf::vector<SceUInt64> *outEntries);
	int searchNeighborsAndInsert(NearPlaylogQuery *q);
	int deleteRadarItems(NearPlaylogQuery *q);
	int queryRadarItem(NearPlaylogQuery *q);
	int syncTitleMine(NearPlaylogQuery *q);
	int queryTitleMineFiltered(NearPlaylogQuery *q);
	int queryTitle(NearPlaylogQuery *q);
	int queryStatus(NearPlaylogQuery *q);
	int queryGiftList(NearPlaylogQuery *q);

	/* +0x50: 4B unused slot before m_dbMgr (+0x54) in Sony's layout */
	int m_unused;
	near_common::NearDbManager *m_dbMgr;
	void *m_serverApi;
	NearXmlHttpRequest *m_activeHttp;
	int m_reserved;
	NearLocationRecorder m_locRecorder __attribute__((aligned(8)));
	int m_queryType;
	paf::thread::Mutex m_mutex __attribute__((aligned(8)));
};

#endif /* VSH_APP_NEAR_CORE_GEO_DATA_SEARCH_OP_H */
