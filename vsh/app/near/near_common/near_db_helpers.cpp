/*
 * Shared Near filesystem power-lock wrappers, network tick query, typed
 * dbutil parameter/record helpers, language selection, and JID->NpId helper.
 */
#include "near_db_helpers.h"

#include <fw.h>
#include <std/string.h>
#include <kernel/processmgr.h>
#include <kernel/regmgr.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include <dir/dir.h>
#include <file/localfile.h>

extern "C" {
int sceRtcGetCurrentRetainedNetworkTick(SceRtcTick *pTick);
}

namespace near_common {

namespace {

static const int s_languageFallbackTable[20][6] = {
	{  0,  1,  9, 11, 10, 17 },
	{  1,  3, 17,  2,  4,  5 },
	{  2, 18,  4,  3,  5,  7 },
	{  3,  1,  7,  2,  4,  5 },
	{  4, 18,  2,  3,  5,  7 },
	{  5, 18,  2,  4,  3,  7 },
	{  6, 18,  2,  4,  3,  7 },
	{  7, 18,  3,  2,  4,  5 },
	{  8, 18,  2,  4,  3,  7 },
	{  9,  1,  0, 11, 10,  7 },
	{ 10, 11,  1,  0,  9,  7 },
	{ 11, 10,  1,  0,  9,  7 },
	{ 12, 18,  2,  4,  3,  7 },
	{ 13, 18,  2,  4,  3,  7 },
	{ 14, 18,  2,  4,  3,  7 },
	{ 15, 18,  2,  4,  3,  7 },
	{ 16, 18,  2,  4,  3,  7 },
	{ 17,  1,  3,  2,  4,  5 },
	{ 18,  2,  4,  3,  5,  7 },
	{ 19, 18,  2,  4,  3,  7 },
};

} /* namespace */

int createDirWithPowerLock(const char *path)
{
	int ret = sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret != 0)
		return ret;
	ret = paf::Dir::Create(path);
	if (ret != 0) {
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		return ret;
	}
	return sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

int createDirRecursiveWithPowerLock(const char *path)
{
	int ret = sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret != 0)
		return ret;
	ret = paf::Dir::CreateRecursive(path, 0606);
	if (ret != 0) {
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		return ret;
	}
	return sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

int removeDirRecursiveWithPowerLock(const char *path)
{
	int ret = sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret != 0)
		return ret;
	ret = paf::Dir::RemoveRecursive(path);
	if (ret != 0) {
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		return ret;
	}
	return sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

int removeFileWithPowerLock(const char *path)
{
	int ret = sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret != 0)
		return ret;
	ret = paf::LocalFile::RemoveFile(path);
	if (ret != 0) {
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		return ret;
	}
	return sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

int getCurrentNetworkTick(SceRtcTick *outTick)
{
	if (outTick == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	SceRtcTick tick;
	tick.tick = 0;
#if FW_TYPE_TOOL
	int ret = sceRtcGetCurrentDebugNetworkTick(&tick);
	if (ret != 0) {
		ret = sceRtcGetCurrentRetainedNetworkTick(&tick);
		if (ret == 0)
			outTick->tick = tick.tick;
	} else {
		outTick->tick = tick.tick;
	}
#else
	int ret = sceRtcGetCurrentRetainedNetworkTick(&tick);
	if (ret == 0)
		outTick->tick = tick.tick;
#endif
	return ret;
}

paf::vector<dbutil::Value> &appendUIntParam(paf::vector<dbutil::Value> &params, SceUInt32 value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_INTEGER;
	val.data.integer = (SceInt64)value;
	params.push_back(val);
	return params;
}

int getRecordBool(dbutil::RefPtr<dbutil::Record> &record, const char *column, bool *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0) {
		*outVal = false;
		return ret;
	}
	if (val.type == SQLITE_INTEGER) {
		*outVal = (val.data.integer != 0);
		return 0;
	}
	*outVal = false;
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

int getRecordInt64(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceInt64 *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0)
		return ret;
	if (val.type == SQLITE_INTEGER) {
		*outVal = val.data.integer;
		return 0;
	}
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

int getRecordUInt8(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt8 *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0) {
		*outVal = 0;
		return ret;
	}
	if (val.type == SQLITE_INTEGER) {
		*outVal = (SceUInt8)val.data.integer;
		return 0;
	}
	*outVal = 0;
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

int getRecordInt8(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceInt8 *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0) {
		*outVal = 0;
		return ret;
	}
	if (val.type == SQLITE_INTEGER) {
		*outVal = (SceInt8)val.data.integer;
		return 0;
	}
	*outVal = 0;
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

int getRecordUInt16(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt16 *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0) {
		*outVal = 0;
		return ret;
	}
	if (val.type == SQLITE_INTEGER) {
		*outVal = (SceUInt16)val.data.integer;
		return 0;
	}
	*outVal = 0;
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

int getRecordUInt32(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt32 *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0) {
		*outVal = 0;
		return ret;
	}
	if (val.type == SQLITE_INTEGER) {
		*outVal = (SceUInt32)val.data.integer;
		return 0;
	}
	*outVal = 0;
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

int selectBestLanguage(const paf::vector<SceInt8> &langs, SceInt8 *outLang)
{
	*outLang = -1;
	if (langs.size() == 0)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	int sysLang = 0;
	int ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &sysLang);
	if (ret != 0)
		return ret;

	if ((unsigned int)sysLang >= 20u)
		return NEAR_COMMON_ERROR_TYPE_MISMATCH;

	bool found = false;
	for (int p = 0; p < 6 && !found; ++p) {
		SceInt8 candidate = (SceInt8)s_languageFallbackTable[sysLang][p];
		for (SceSize i = 0; i < langs.size() && !found; ++i) {
			SceInt8 avail = langs[i];
			switch (candidate) {
			case 1:
			case 18:
				if (avail == 1 || avail == 18) {
					*outLang = avail;
					found = true;
				}
				break;
			case 7:
			case 17:
				if (avail == 7 || avail == 17) {
					*outLang = avail;
					found = true;
				}
				break;
			default:
				if (avail == candidate) {
					*outLang = avail;
					found = true;
				}
				break;
			}
		}
	}

	if (!found) {
		for (SceSize i = 0; i < langs.size(); ++i) {
			if (langs[i] != -1) {
				*outLang = langs[i];
				return 0;
			}
		}
		return NEAR_COMMON_ERROR_INVALID_ARG;
	}

	return 0;
}

int jidStringToNpId(const paf::string &jidStr, SceNpId *outNpId)
{
	if (outNpId == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	SceSize needed = 0;
	int ret = SceNpCommon_D2B9BCA8(NULL, jidStr.c_str(), NULL, 0, &needed);
	if (ret < 0)
		return ret;

	paf::vector<char> buf(needed);
	NpJid jid;
	ret = SceNpCommon_D2B9BCA8(&jid, jidStr.c_str(), &buf[0], buf.size(), NULL);
	if (ret < 0)
		return ret;

	return SceNpCommon_9B7CAA67(outNpId, &jid);
}

} /* namespace near_common */
