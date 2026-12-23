/*
 * LiveSpace DB NewEvent client over SceShellSvc IPMI (methods 0x70000 / 0x70001).
 * Shared across VSH background services and apps (email/bg, calendar/bg, etc.).
 */
#ifndef VSH_APP_COMMON_LSDB_NEW_EVENT_H
#define VSH_APP_COMMON_LSDB_NEW_EVENT_H

#include <scetypes.h>
#include <std/string>

#define LSDB_NEW_EVENT_ERR_INVALID_PARAM	((SceInt32)0x80101001)
#define LSDB_NEW_EVENT_ERR_MISSING_KEY		((SceInt32)0x80101008)

#define LSDB_NEW_EVENT_SUB_STRING_COUNT	9

struct LsdbNewEventSubString {
	paf::string value;
};

struct LsdbNewEventData {
	paf::string appId;
	paf::string eventKey;
	SceUInt64 eventId;
	SceUInt64 eventType;	/* sent as 32 bits */
	SceInt32 priority;
	bool flagA;
	bool flagB;
	paf::string iconPath;
	const void *auxData;
	SceSize auxSize;
	LsdbNewEventSubString subStrings[LSDB_NEW_EVENT_SUB_STRING_COUNT];
	paf::string title;
	paf::string summary;
	SceUInt32 launchFlags;
	paf::string launchAppId;
	paf::string launchParam;
	paf::string dateTime;
	SceInt32 metaWordA;
	float metaFloat;
	SceUInt32 outStatus;
	SceUInt32 outFlags;

	LsdbNewEventData()
		: appId()
		, eventKey()
		, eventId(0)
		, eventType(256)
		, priority(0)
		, flagA(false)
		, flagB(true)
		, iconPath()
		, auxData(NULL)
		, auxSize(0)
		, title()
		, summary()
		, launchFlags(0)
		, launchAppId()
		, launchParam()
		, dateTime()
		, metaWordA(0)
		, metaFloat(0.0f)
		, outStatus(0)
		, outFlags(0)
	{
	}
};

int lsdbGetNewEventSubStringCount(void);
int lsdbSendNewEvent(LsdbNewEventData *data, bool notify);

#endif /* VSH_APP_COMMON_LSDB_NEW_EVENT_H */
