#ifndef PLAYLOG_SERVICE_IPC_CLIENT_H
#define PLAYLOG_SERVICE_IPC_CLIENT_H

#include <scetypes.h>

#define PLAYLOG_ERROR_INVALID_ARG	((int)0x80102E01)

#define PLAYLOG_MAX_RECENT_APPS		100U
#define PLAYLOG_MAX_WINDOW_DAYS		10U
#define PLAYLOG_TITLE_ID_SIZE		17U

struct PlaylogTitleId {
	char id[PLAYLOG_TITLE_ID_SIZE];
};

struct PlaylogStats {
	SceUInt64 lastPlayedTick;
	SceUInt64 lastProcessTime;
	float launchesPerDay;
	SceUInt32 avgPlaySecPerDay;
	SceUInt32 totalPlaySec;
	float playShareRatio;
};

int playlogGetRecentApps(SceUInt32 *count, int sortType, PlaylogTitleId *outTitleIds);
int playlogGetPlayStats(const char *titleId, SceUInt32 windowDays, PlaylogStats *outStats);

#endif
