/*
 * Shared Near DB / language / JID / RTC helpers used by util_service,
 * auto_checkin, and near (kept separate from near_common_util.cpp and
 * near_common_ext.cpp so existing modules stay unchanged).
 */
#ifndef NEAR_DB_HELPERS_H
#define NEAR_DB_HELPERS_H

#include <scetypes.h>
#include <rtc.h>
#include <np/np_common.h>
#include <std/string>
#include <std/vector>
#include "near_common.h"

namespace near_common {

int createDirWithPowerLock(const char *path);
int createDirRecursiveWithPowerLock(const char *path);
int removeDirRecursiveWithPowerLock(const char *path);
int removeFileWithPowerLock(const char *path);

int getCurrentNetworkTick(SceRtcTick *outTick);

paf::vector<dbutil::Value> &appendUIntParam(paf::vector<dbutil::Value> &params, SceUInt32 value);

int getRecordBool(dbutil::RefPtr<dbutil::Record> &record, const char *column, bool *outVal);
int getRecordInt64(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceInt64 *outVal);
int getRecordUInt8(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt8 *outVal);
int getRecordInt8(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceInt8 *outVal);
int getRecordUInt16(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt16 *outVal);
int getRecordUInt32(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt32 *outVal);

int selectBestLanguage(const paf::vector<SceInt8> &langs, SceInt8 *outLang);
int jidStringToNpId(const paf::string &jidStr, SceNpId *outNpId);

} /* namespace near_common */

#endif /* NEAR_DB_HELPERS_H */
