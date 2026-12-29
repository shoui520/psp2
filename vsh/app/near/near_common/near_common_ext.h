/*
 * Additional shared Near utilities used by auto_location, auto_checkin,
 * util_service, and near (kept separate from near_common_util.cpp so
 * near_profile's object code stays unchanged).
 */
#ifndef NEAR_COMMON_EXT_H
#define NEAR_COMMON_EXT_H

#include <scetypes.h>
#include <rtc.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include "near_common.h"

#define NEAR_COMMON_ERROR_TIMEOUT		((int)0x8010450C)
#define NEAR_COMMON_ERROR_ALREADY_RECENT	((int)0x8010450A)
#define NEAR_COMMON_ERROR_OUT_OF_MEMORY		((int)0x80104505)
#define NEAR_COMMON_ERROR_LOCATION_FAIL		((int)0x80104501)

namespace near_common {

int writeFileWithPowerLock(paf::common::SharedPtr<paf::File> &file,
			   const void *buf, SceSize size);
int existsFile(const paf::string &path, bool *outExists);
int isFormatting(bool *outFormatting);

int getCurrentTick(SceRtcTick *outTick);
bool isDebugTickEnabled();
bool isDebugLocationEnabled();
void getDebugLocation(float *outLat, float *outLon, char *outTime);
int getCurrentNetworkTimeString(paf::string *outStr, int unit, int offset);
paf::string formatString(const char *fmt, ...);

paf::vector<dbutil::Value> &appendUInt64Param(paf::vector<dbutil::Value> &params, SceUInt64 value);
paf::vector<dbutil::Value> &appendBoolParam(paf::vector<dbutil::Value> &params, bool value);
paf::vector<dbutil::Value> &appendUInt8Param(paf::vector<dbutil::Value> &params, SceUInt8 value);
paf::vector<dbutil::Value> &appendInt8Param(paf::vector<dbutil::Value> &params, SceInt8 value);
paf::vector<dbutil::Value> &appendIntParam(paf::vector<dbutil::Value> &params, int value);
paf::vector<dbutil::Value> &appendInt64Param(paf::vector<dbutil::Value> &params, SceInt64 value);
paf::vector<dbutil::Value> &appendDoubleParam(paf::vector<dbutil::Value> &params, double value);
int getRecordUInt64(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt64 *outVal);
int getRecordDouble(dbutil::RefPtr<dbutil::Record> &record, const char *column, double *outVal);

class NearTimeoutTimer {
public:
	NearTimeoutTimer(SceUInt32 timeoutSec);
	virtual ~NearTimeoutTimer();
	void Reserved();
	int CheckTimeout();

private:
	SceUInt64 m_startTime;
	SceUInt32 m_timeoutSec;
};

class NearWatchDogThread : public paf::thread::Thread {
public:
	NearWatchDogThread();
	virtual ~NearWatchDogThread();
	virtual void EntryFunction();
};

} /* namespace near_common */

#endif /* NEAR_COMMON_EXT_H */
