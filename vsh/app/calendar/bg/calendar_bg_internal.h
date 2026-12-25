/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin) internal declarations.
 */
#ifndef CALENDAR_BG_INTERNAL_H
#define CALENDAR_BG_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <rtc/rtc.h>

#include "calendar_storage_types.h"

/* SceIncomingDialog parameter block (SDK 3.00+, 0x61C bytes) */
struct SceIncomingDialogParam {
	SceInt32 sdkVersion;		/* +0x000 (4B) */
	char titleId[16];		/* +0x004 (16B) */
	char audioPath[128];		/* +0x014 (128B) */
	SceUInt32 timeout;		/* +0x094 (4B) */
	uint8_t launchFlag;		/* +0x098 (1B) */
	uint8_t reserved[65];		/* +0x099 (65B) */
	wchar_t acceptText[32];		/* +0x0DA (64B) */
	wchar_t rejectText[32];		/* +0x11A (64B) */
	wchar_t dialogText[64];		/* +0x15A (128B) */
	wchar_t noticeText[64];		/* +0x1DA (128B) */
	char launchArg[962];		/* +0x25A (962B -> 0x61C) */
};
typedef char SceIncomingDialogParamSizeCheck[
	sizeof(SceIncomingDialogParam) == 0x61C ? 1 : -1];

extern "C" {
int sceIncomingDialogInitialize(int initType);
int sceIncomingDialogOpen(const SceIncomingDialogParam *param);

int SceLiveAreaUtil_009CD8E2(const char *formatVer, const char *frameXmlStr,
			     SceSize frameXmlSize, const char *resDirPath,
			     void *opt, const char *titleId);
int SceLiveAreaUtil_31A5E6AB(const char *formatVer, const char **frameXmlStrList,
			     SceSize frameCount, const char *resDirPath,
			     void *opt, const char *titleId);

int sceTriggerUtilGetPolicy(uint8_t *outStatus, int flags, int reserved);
int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);
int sceAppMgrGetAppParam(char *param);
}

class CalendarBgSync {
public:
	CalendarBgSync();
	~CalendarBgSync();

	int InitNet();
	int TermNet();
	int UpdateLiveAreaSchedules();
	int UpdateLiveAreaRecommended();
	int SyncAndUpdateLiveArea();
};

class CalendarBgNotification {
public:
	CalendarBgNotification();
	~CalendarBgNotification();

	int Initialize();
	int Terminate();
	paf::string BuildLaunchUri(const paf::vector<CalendarNotificationSummary> &summaries);
	paf::wstring BuildNoticeText(const paf::vector<CalendarNotificationSummary> &summaries);
	paf::wstring BuildDialogText(const paf::vector<CalendarNotificationSummary> &summaries);
	int OpenIncomingDialog(const paf::vector<CalendarNotificationSummary> &summaries);
	int HandleTimeOfDayTimer(uint8_t eventId);
	int UpdateTimers();
};

int CalBgGetDateFormat();
int CalBgGetTimeFormat();

int CalBgGetResourceString(uint32_t hash, paf::wstring &outStr, int numArg);
paf::wstring CalBgFormatTime(const paf::rtc::DateTime &dt);
paf::wstring CalBgFormatDateTime(const paf::rtc::DateTime &dt, bool dateOnly);
paf::wstring CalBgFormatDateTime(const paf::string &dateStr, bool dateOnly);
paf::wstring CalBgFormatDate(const paf::rtc::DateTime &dt);
paf::wstring CalBgFormatDate(const paf::string &dateStr);
paf::wstring CalBgFormatTimeRange(const paf::string &startStr, const paf::string &endStr);
paf::wstring CalBgFormatDateRange(const paf::string &startStr, const paf::string &endStr);
paf::wstring CalBgFormatDateTimeRange(const paf::string &startStr, const paf::string &endStr);

int CalBgUpdateRecommendedLiveArea(const paf::string &xml);
int CalBgUpdateScheduleLiveArea(const char **xmlList);
paf::string CalBgBuildRecommendedFrameXml(bool isNew);
paf::string CalBgBuildScheduleFrameXml(int frameIndex, CalendarSchedulePtr schedule);
paf::string CalBgBuildEmptyFrameXml(int frameIndex);

#endif /* CALENDAR_BG_INTERNAL_H */
