/*
 * LiveSpace DB NewEvent client over SceShellSvc IPMI (methods 0x70000 / 0x70001).
 */
#include "lsdb_new_event.h"

#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include "../../../../lowlayer/src/shell_svc/shell_svc_client.h"

#define SHELL_SVC_METHOD_LSDB_ADD_ASYNC	0x00070000u
#define SHELL_SVC_METHOD_LSDB_ADD_RES	0x00070001u
#define LSDB_NEW_EVENT_SUB_STRING_COUNT	9

struct LsdbAddAsyncHeader {
	SceUInt64 eventId;
	SceInt32 eventType;
	SceInt32 subType;
	SceInt32 priority;
	SceUInt8 flagA;
	SceUInt8 flagB;
	SceUInt16 pad0;
	SceSize auxSize;
	SceUInt32 subStringCount;
	SceUInt32 subStringCount2;
	SceUInt32 launchFlags;
	SceInt32 metaWordA;
	float metaFloat;
	SceUInt32 outFlags;
	SceUInt8 notify;
	SceUInt8 pad1[3];
};

static size_t cstrLenPlusOne(const char *s)
{
	size_t n = 0;
	while (s[n] != '\0')
		++n;
	return n + 1;
}

__attribute__((noinline))
int lsdbGetNewEventSubStringCount(void)
{
	return LSDB_NEW_EVENT_SUB_STRING_COUNT;
}

static __attribute__((noinline))
int lsdbInvokeAddAsync(IPMI::Client *client, int *outReqId,
		       const IPMI::EventFlagInfo *evFlag,
		       const char *appId, const char *eventKey,
		       SceUInt64 eventId, SceInt32 eventType, SceInt32 subType,
		       SceInt32 priority, bool flagA, bool flagB,
		       const char *iconPath, const void *auxData, SceSize auxSize,
		       const char *const *subStrings, SceUInt32 subStringCount,
		       const char *title, const char *summary, SceUInt32 launchFlags,
		       const char *launchAppId, const char *launchParam,
		       const char *dateTime, SceInt32 metaWordA, float metaFloat,
		       SceUInt32 outFlags, bool notify)
{
	LsdbAddAsyncHeader hdr;
	hdr.eventId = eventId;
	hdr.eventType = eventType;
	hdr.subType = subType;
	hdr.priority = priority;
	hdr.flagA = flagA ? 1 : 0;
	hdr.flagB = flagB ? 1 : 0;
	hdr.pad0 = 0;
	hdr.auxSize = auxSize;
	hdr.subStringCount = subStringCount;
	hdr.subStringCount2 = subStringCount;
	hdr.launchFlags = launchFlags;
	hdr.metaWordA = metaWordA;
	hdr.metaFloat = metaFloat;
	hdr.outFlags = outFlags;
	hdr.notify = notify ? 1 : 0;

	IPMI::DataInfo inList[10 + LSDB_NEW_EVENT_SUB_STRING_COUNT];
	inList[0].pData = &hdr;
	inList[0].dataSize = sizeof(hdr);
	inList[1].pData = appId;
	inList[1].dataSize = cstrLenPlusOne(appId);
	inList[2].pData = eventKey;
	inList[2].dataSize = cstrLenPlusOne(eventKey);
	inList[3].pData = iconPath;
	inList[3].dataSize = cstrLenPlusOne(iconPath);
	inList[4].pData = auxData;
	inList[4].dataSize = auxSize;

	SceUInt32 idx = 5;
	for (SceUInt32 i = 0; i < subStringCount; ++i) {
		inList[idx].pData = subStrings[i];
		inList[idx].dataSize = cstrLenPlusOne(subStrings[i]);
		++idx;
	}
	inList[idx].pData = title;
	inList[idx].dataSize = cstrLenPlusOne(title);
	++idx;
	inList[idx].pData = summary;
	inList[idx].dataSize = cstrLenPlusOne(summary);
	++idx;
	inList[idx].pData = launchAppId;
	inList[idx].dataSize = cstrLenPlusOne(launchAppId);
	++idx;
	inList[idx].pData = launchParam;
	inList[idx].dataSize = cstrLenPlusOne(launchParam);
	++idx;
	inList[idx].pData = dateTime;
	inList[idx].dataSize = cstrLenPlusOne(dateTime);
	++idx;

	int ret = client->invokeAsyncMethod(SHELL_SVC_METHOD_LSDB_ADD_ASYNC,
					    inList, idx, outReqId, evFlag);
	return ret;
}

static __attribute__((noinline))
int lsdbGetAddResult(IPMI::Client *client, int reqId,
		     SceUInt64 *outId, SceUInt32 *outStatus, SceUInt32 *outFlags)
{
	int rpcResult = 0;
	IPMI::BufferInfo outList[3];
	outList[0].pBuffer = outId;
	outList[0].bufferSize = sizeof(*outId);
	outList[0].outSize = 0;
	outList[1].pBuffer = outStatus;
	outList[1].bufferSize = sizeof(*outStatus);
	outList[1].outSize = 0;
	outList[2].pBuffer = outFlags;
	outList[2].bufferSize = sizeof(*outFlags);
	outList[2].outSize = 0;

	int ret = client->tryGetResult(SHELL_SVC_METHOD_LSDB_ADD_RES, reqId,
				       &rpcResult, outList, 3);
	if (ret == 0)
		ret = rpcResult;
	return ret;
}

static __attribute__((noinline))
int lsdbSendNewEventImpl(LsdbNewEventData *data, bool notify)
{
	int reqId = -1;
	const char *subStrings[LSDB_NEW_EVENT_SUB_STRING_COUNT];
	for (int i = 0; i < 3; ++i) {
		subStrings[3 * i + 0] = data->subItems[i].key.c_str();
		subStrings[3 * i + 1] = data->subItems[i].value.c_str();
		subStrings[3 * i + 2] = data->subItems[i].attr.c_str();
	}

	IPMI::Client *client = SceShellSvc_B31E7F1C();
	IPMI::EventFlagInfo evFlag;
	SceShellSvc_A0B067AC(&evFlag, 1);

	SceUInt32 subCount = (SceUInt32)lsdbGetNewEventSubStringCount();
	int ret = lsdbInvokeAddAsync(client, &reqId, &evFlag,
				     data->appId.c_str(), data->eventKey.c_str(),
				     data->eventId, data->eventType, data->subType,
				     data->priority, data->flagA, data->flagB,
				     data->iconPath.c_str(), data->auxData, data->auxSize,
				     subStrings, subCount,
				     data->title.c_str(), data->summary.c_str(),
				     data->launchFlags, data->launchAppId.c_str(),
				     data->launchParam.c_str(), data->dateTime.c_str(),
				     data->metaWordA, data->metaFloat, data->outFlags,
				     notify);
	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(1, NULL);
		if (ret == 0) {
			IPMI::Client *resClient = SceShellSvc_B31E7F1C();
			ret = lsdbGetAddResult(resClient, reqId, &data->eventId,
					       &data->outStatus, &data->outFlags);
		}
	}
	return ret;
}

int lsdbSendNewEvent(LsdbNewEventData *data, bool notify)
{
	if ((data->appId.size() == 0 || data->eventKey.size() == 0) &&
	    data->eventId == 0)
		return LSDB_NEW_EVENT_ERR_MISSING_KEY;

	if (data->dateTime.size() != 0) {
		if (data->dateTime.size() < 19)
			return LSDB_NEW_EVENT_ERR_INVALID_PARAM;
		const char *dt = data->dateTime.c_str();
		if (dt[4] != '-' || dt[7] != '-' || dt[10] != ' ' ||
		    dt[13] != ':' || dt[16] != ':')
			return LSDB_NEW_EVENT_ERR_INVALID_PARAM;
	}

	if (data->auxSize != 0 && data->auxData == NULL)
		return LSDB_NEW_EVENT_ERR_INVALID_PARAM;

	return lsdbSendNewEventImpl(data, notify);
}
