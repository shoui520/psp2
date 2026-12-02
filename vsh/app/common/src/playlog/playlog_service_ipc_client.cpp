/*
 * Playlog service ShellSvc IPMI client (methods 0x120000 and 0x120001).
 */

#include "playlog_service_ipc_client.h"

#include <vsh/lowlayer/src/shell_svc/shellsvc.h>

enum {
	PLAYLOG_METHOD_GET_RECENT_APPS	= 0x00120000U,
	PLAYLOG_METHOD_GET_PLAY_STATS	= 0x00120001U,
};

struct PlaylogRecentAppsRequest {
	SceUInt32 maxCount;
	int sortType;
};

__attribute__((noinline))
int playlogIpcGetRecentApps(IPMI::Client *client, SceUInt32 maxCount, int sortType,
			    SceUInt32 *outCount, PlaylogTitleId *outTitleIds)
{
	int ipcResult = 0;
	PlaylogRecentAppsRequest req;
	req.maxCount = maxCount;
	req.sortType = sortType;

	IPMI::DataInfo inData[1];
	inData[0].pData = &req;
	inData[0].dataSize = sizeof(req);

	IPMI::BufferInfo outBuf[2];
	outBuf[0].pBuffer = outCount;
	outBuf[0].bufferSize = sizeof(SceUInt32);
	outBuf[1].pBuffer = outTitleIds;
	outBuf[1].bufferSize = PLAYLOG_TITLE_ID_SIZE * maxCount;

	int ret = client->invokeSyncMethod(PLAYLOG_METHOD_GET_RECENT_APPS, inData, 1,
					   &ipcResult, outBuf, 2);
	if (ret == 0)
		ret = ipcResult;
	return ret;
}

__attribute__((noinline))
int playlogIpcGetPlayStats(IPMI::Client *client, const char *titleId,
			   SceUInt32 windowDays, PlaylogStats *outStats)
{
	int ipcResult = 0;
	SceUInt32 days = windowDays;

	IPMI::DataInfo inData[2];
	inData[0].pData = &days;
	inData[0].dataSize = sizeof(days);
	inData[1].pData = titleId;
	inData[1].dataSize = PLAYLOG_TITLE_ID_SIZE;

	IPMI::BufferInfo outBuf[1];
	outBuf[0].pBuffer = outStats;
	outBuf[0].bufferSize = sizeof(PlaylogStats);

	int ret = client->invokeSyncMethod(PLAYLOG_METHOD_GET_PLAY_STATS, inData, 2,
					   &ipcResult, outBuf, 1);
	if (ret == 0)
		ret = ipcResult;
	return ret;
}

int playlogGetRecentApps(SceUInt32 *count, int sortType, PlaylogTitleId *outTitleIds)
{
	if (count == NULL)
		return PLAYLOG_ERROR_INVALID_ARG;
	SceUInt32 reqCount = *count;
	if (reqCount > PLAYLOG_MAX_RECENT_APPS)
		return PLAYLOG_ERROR_INVALID_ARG;
	if (outTitleIds == NULL)
		return PLAYLOG_ERROR_INVALID_ARG;

	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return playlogIpcGetRecentApps(client, reqCount, sortType, count, outTitleIds);
}

int playlogGetPlayStats(const char *titleId, SceUInt32 windowDays, PlaylogStats *outStats)
{
	if (windowDays > PLAYLOG_MAX_WINDOW_DAYS)
		return PLAYLOG_ERROR_INVALID_ARG;
	if (titleId == NULL)
		return PLAYLOG_ERROR_INVALID_ARG;
	if (outStats == NULL)
		return PLAYLOG_ERROR_INVALID_ARG;

	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return playlogIpcGetPlayStats(client, titleId, windowDays, outStats);
}
