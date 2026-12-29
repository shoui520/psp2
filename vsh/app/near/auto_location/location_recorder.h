/*
 * NearLocationRecorder: measures device location via SceLibLocationInternal
 * and persists records into near.db (tbl_location), pruning beyond 300 rows.
 */
#ifndef NEAR_AUTO_LOCATION_RECORDER_H
#define NEAR_AUTO_LOCATION_RECORDER_H

#include <scetypes.h>
#include <liblocation.h>
#include <std/string>
#include <vsh/app/common/src/dbutil/connection.h>

struct NearLocationRecorderInitParam {
	NearLocationRecorderInitParam();

	paf::string dbPath;
	paf::string tableName;
	int mode;
};

class NearLocationRecorder {
public:
	NearLocationRecorder();
	virtual ~NearLocationRecorder();

	int Initialize(const NearLocationRecorderInitParam *param);
	int Finalize();
	int GetLatestLocation(SceLocationLocationInfo *outInfo);
	int MeasureAndRecord(bool isAuto, SceUInt32 timeoutSec, bool checkDistance,
			     double minDistanceMeters, int minIntervalMin,
			     SceUInt32 *outRemainMin);
	int Cancel();

	static double CalcDistance(const SceLocationLocationInfo *a,
				   const SceLocationLocationInfo *b);

private:
	SceLocationHandle m_locHandle;
	dbutil::Connection m_db;
	paf::string m_tableName;
	int m_mode;
	bool m_reserved;
};

#endif /* NEAR_AUTO_LOCATION_RECORDER_H */
