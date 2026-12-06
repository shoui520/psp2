/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * dynamic loader for libical.suprx / libicalss.suprx, SceRegMgr date/time/NP
 * settings bridge, RTC tick math, timezone normalization, and full iCalendar
 * (VCALENDAR / VTIMEZONE / VEVENT / VALARM / X-SCE-*) parser & serializer
 * (0x8101c000..0x81031590).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <kernel/modulemgr.h>
#include <rtc.h>
#include <std/string>
#include <std/vector>
#include <libical/ical.h>

#include "calrev_common.h"

namespace calrev {

namespace {

static const char *const kLibicalModulePaths[2] = {
	"vs0:vsh/common/libical.suprx",
	"vs0:vsh/common/libicalss.suprx"
};

static SceUID s_libicalModIds[2] = { -1, -1 };
static bool s_libicalLoaded = false;

static const char kDefaultIcalTime[] = "19700101T000000";
static const char kTzAsiaTehran[] = "Asia/Tehran";
static const char kTzAsiaJerusalem[] = "Asia/Jerusalem";
static const char kHexDigitsLower[] = "0123456789abcdef";

static const char *const kValarmActions[4] = {
	"AUDIO",
	"DISPLAY",
	"EMAIL",
	"PROCEDURE"
};

static void ExtractLineField(const paf::string &line, const char *prefix, paf::string &outVal)
{
	size_t plen = sce_paf_strlen(prefix);
	if (line.size() > plen && sce_paf_strncmp(line.c_str(), prefix, plen) == 0) {
		size_t colon = line.find(':', plen - 1);
		if (colon != paf::string::npos)
			outVal = line.substr(colon + 1, line.size() - (colon + 1));
	}
}

static void ParseVEventComponent(icalcomponent *comp, CalendarSchedule &sched)
{
	if (comp == NULL)
		return;

	const char *uid = icalcomponent_get_uid(comp);
	if (uid != NULL)
		sched.uid = uid;
	const char *summary = icalcomponent_get_summary(comp);
	if (summary != NULL)
		sched.summary = summary;
	const char *desc = icalcomponent_get_description(comp);
	if (desc != NULL)
		sched.description = desc;
	const char *loc = icalcomponent_get_location(comp);
	if (loc != NULL)
		sched.location = loc;

	struct icaltimetype dtStart = icalcomponent_get_dtstart(comp);
	if (!icaltime_is_null_time(dtStart)) {
		const char *ts = icaltime_as_ical_string(dtStart);
		if (ts != NULL)
			sched.dtStart = ts;
		sched.allDay = (dtStart.is_date != 0);
	}
	struct icaltimetype dtEnd = icalcomponent_get_dtend(comp);
	if (!icaltime_is_null_time(dtEnd)) {
		const char *ts = icaltime_as_ical_string(dtEnd);
		if (ts != NULL)
			sched.dtEnd = ts;
	}

	for (icalproperty *prop = icalcomponent_get_first_property(comp, ICAL_ANY_PROPERTY);
	     prop != NULL;
	     prop = icalcomponent_get_next_property(comp, ICAL_ANY_PROPERTY)) {
		const char *name = icalproperty_get_property_name(prop);
		const char *val = icalproperty_get_value_as_string(prop);
		if (name == NULL || val == NULL)
			continue;

		if (sce_paf_strcmp(name, "SUMMARY") == 0)
			sched.summary = val;
		else if (sce_paf_strcmp(name, "DESCRIPTION") == 0)
			sched.description = val;
		else if (sce_paf_strcmp(name, "LOCATION") == 0)
			sched.location = val;
		else if (sce_paf_strcmp(name, "DTSTART") == 0)
			sched.dtStart = val;
		else if (sce_paf_strcmp(name, "DTEND") == 0)
			sched.dtEnd = val;
		else if (sce_paf_strcmp(name, "DTSTAMP") == 0)
			sched.dtStamp = val;
		else if (sce_paf_strcmp(name, "RRULE") == 0)
			sched.rrule = val;
		else if (sce_paf_strcmp(name, "EXDATE") == 0)
			sched.exdate = val;
		else if (sce_paf_strcmp(name, "RECURRENCE-ID") == 0)
			sched.recurrenceId = val;
		else if (sce_paf_strcmp(name, "SEQUENCE") == 0)
			sched.sequence = sce_paf_atoi(val);
		else if (sce_paf_strcmp(name, "STATUS") == 0)
			sched.status = val;
		else if (sce_paf_strcmp(name, "ORGANIZER") == 0)
			sched.organizer = val;
		else if (sce_paf_strcmp(name, "TRANSP") == 0)
			sched.transp = val;
		else if (sce_paf_strcmp(name, "CREATED") == 0)
			sched.created = val;
		else if (sce_paf_strcmp(name, "LAST-MODIFIED") == 0)
			sched.lastModified = val;
		else if (sce_paf_strcmp(name, "RESOURCES") == 0)
			sched.resources = val;
		else if (sce_paf_strcmp(name, "TZID") == 0)
			sched.tzid = val;
		else if (sce_paf_strcmp(name, "X-ID") == 0)
			sched.xId = val;
		else if (sce_paf_strcmp(name, "X-ONLINEID") == 0)
			sched.xOnlineId = val;
		else if (sce_paf_strcmp(name, "X-SCE-ATTENDEE") == 0 ||
			 sce_paf_strcmp(name, "ATENDEE") == 0)
			sched.attendees.push_back(paf::string(val));
		else if (sce_paf_strcmp(name, "X-SCE-CATEGORY-ID") == 0)
			sched.sceCategoryId = val;
		else if (sce_paf_strcmp(name, "X-SCE-CONTENT-ID") == 0)
			sched.sceContentId = val;
		else if (sce_paf_strcmp(name, "X-SCE-PRODUCT-ID") == 0)
			sched.sceProductId = val;
		else if (sce_paf_strcmp(name, "X-SCE-TITLE-ID") == 0)
			sched.sceTitleId = val;
		else if (sce_paf_strcmp(name, "X-SCE-EVENT-IMAGE-URL") == 0)
			sched.sceImageUrl = val;
		else if (sce_paf_strcmp(name, "X-SCE-EVENT-IMAGE-URL-1") == 0)
			sched.sceImageUrl1 = val;
		else if (sce_paf_strcmp(name, "X-SCE-EVENT-IMAGE-URL-2") == 0)
			sched.sceImageUrl2 = val;
		else if (sce_paf_strcmp(name, "X-SCE-EVENT-IMAGE-URL-3") == 0)
			sched.sceImageUrl3 = val;
	}

	/* Parse embedded VALARM subcomponents */
	for (icalcomponent *alarmComp = icalcomponent_get_first_component(comp, ICAL_VALARM_COMPONENT);
	     alarmComp != NULL;
	     alarmComp = icalcomponent_get_next_component(comp, ICAL_VALARM_COMPONENT)) {
		CalendarAlarm alarm;
		alarm.scheduleUid = sched.uid;
		alarm.recurrenceId = sched.recurrenceId;
		for (icalproperty *ap = icalcomponent_get_first_property(alarmComp, ICAL_ANY_PROPERTY);
		     ap != NULL;
		     ap = icalcomponent_get_next_property(alarmComp, ICAL_ANY_PROPERTY)) {
			const char *aname = icalproperty_get_property_name(ap);
			const char *aval = icalproperty_get_value_as_string(ap);
			if (aname == NULL || aval == NULL)
				continue;
			if (sce_paf_strcmp(aname, "ACTION") == 0)
				alarm.action = aval;
			else if (sce_paf_strcmp(aname, "TRIGGER") == 0)
				alarm.trigger = aval;
			else if (sce_paf_strcmp(aname, "DESCRIPTION") == 0)
				alarm.description = aval;
			else if (sce_paf_strcmp(aname, "SUMMARY") == 0)
				alarm.summary = aval;
			else if (sce_paf_strcmp(aname, "REPEAT") == 0)
				alarm.recurrence = (sce_paf_atoi(aval) > 0);
		}
		sched.alarms.push_back(alarm);
	}
}

} /* namespace */

/* Load vs0:vsh/common/libical.suprx and libicalss.suprx (0x8101ff82) */
SceInt32 LoadLibicalModules()
{
	if (s_libicalLoaded)
		return SCE_OK;
	for (int i = 0; i < 2; ++i) {
		SceUID uid = sceKernelLoadStartModule(kLibicalModulePaths[i], 0, NULL, 0, NULL, NULL);
		if (uid >= 0)
			s_libicalModIds[i] = uid;
	}
	s_libicalLoaded = true;
	return SCE_OK;
}

void UnloadLibicalModules()
{
	if (!s_libicalLoaded)
		return;
	for (int i = 1; i >= 0; --i) {
		if (s_libicalModIds[i] >= 0) {
			sceKernelStopUnloadModule(s_libicalModIds[i], 0, NULL, 0, NULL, NULL);
			s_libicalModIds[i] = -1;
		}
	}
	s_libicalLoaded = false;
}

/* Read /CONFIG/DATE registry settings (0x81020252) */
SceInt32 ReadDateRegistrySettings(SceInt32 *outDateFmt, SceInt32 *outTimeFmt,
				  SceInt32 *outTzOffset, SceInt32 *outSummerTime,
				  SceInt32 *outAutoSummer)
{
	SceInt32 val = 0;
	if (outDateFmt != NULL) {
		if (sceRegMgrGetKeyInt("/CONFIG/DATE", "date_format", &val) >= 0)
			*outDateFmt = val;
	}
	if (outTimeFmt != NULL) {
		if (sceRegMgrGetKeyInt("/CONFIG/DATE", "time_format", &val) >= 0)
			*outTimeFmt = val;
	}
	if (outTzOffset != NULL) {
		if (sceRegMgrGetKeyInt("/CONFIG/DATE", "time_zone", &val) >= 0)
			*outTzOffset = val;
	}
	if (outSummerTime != NULL) {
		if (sceRegMgrGetKeyInt("/CONFIG/DATE", "summer_time", &val) >= 0)
			*outSummerTime = val;
	}
	if (outAutoSummer != NULL) {
		if (sceRegMgrGetKeyInt("/CONFIG/DATE", "auto_summer_time", &val) >= 0)
			*outAutoSummer = val;
	}
	SceInt32 sysParam = 0;
	sceRegMgrSystemParamGetInt(1, &sysParam);
	return SCE_OK;
}

SceInt32 ReadNpCountryAndLang(paf::string &outCountry, paf::string &outLang)
{
	char countryBuf[16];
	char langBuf[16];
	sce_paf_memset(countryBuf, 0, sizeof(countryBuf));
	sce_paf_memset(langBuf, 0, sizeof(langBuf));

	if (sceRegMgrGetKeyStr("/CONFIG/NP", "country", countryBuf, sizeof(countryBuf)) >= 0)
		outCountry = countryBuf;
	if (sceRegMgrGetKeyStr("/CONFIG/NP", "lang", langBuf, sizeof(langBuf)) >= 0)
		outLang = langBuf;

	SceInt32 region = 0;
	sceRegMgrSrvGetRegion(&region);
	(void)region;
	return SCE_OK;
}

/* Parse raw iCalendar buffer into CalendarSchedule entries (0x8102a2f4..0x8102f870) */
SceInt32 ParseIcsBuffer(const char *icsData, SceSize icsSize,
			paf::vector<CalendarSchedule> *outSchedules)
{
	if (icsData == NULL || outSchedules == NULL)
		return kErrCalCoreInvalidArg;
	if (icsSize == 0)
		return kErrCalCoreIcsNoVEvent;

	/* Verify basic VCALENDAR / VEVENT markers */
	paf::string text(icsData, icsSize);
	if (text.find("BEGIN:VCALENDAR") == paf::string::npos &&
	    text.find("BEGIN:VEVENT") == paf::string::npos) {
		return kErrCalCoreIcalFormat;
	}

	icalcomponent *root = icalparser_parse_string(text.c_str());
	if (root != NULL) {
		bool foundEvent = false;
		if (icalcomponent_isa(root) == ICAL_VEVENT_COMPONENT) {
			CalendarSchedule sched;
			ParseVEventComponent(root, sched);
			outSchedules->push_back(sched);
			foundEvent = true;
		} else {
			for (icalcomponent *ev = icalcomponent_get_first_component(root, ICAL_VEVENT_COMPONENT);
			     ev != NULL;
			     ev = icalcomponent_get_next_component(root, ICAL_VEVENT_COMPONENT)) {
				CalendarSchedule sched;
				ParseVEventComponent(ev, sched);
				outSchedules->push_back(sched);
				foundEvent = true;
			}
		}
		icalcomponent_free(root);
		if (foundEvent)
			return SCE_OK;
		return kErrCalCoreIcsNoVEvent;
	}

	/* Fallback line parser for fragments containing BEGIN:VEVENT / BEGIN:VTIMEZONE / BEGIN:VALARM */
	CalendarSchedule sched;
	bool inEvent = false;
	bool inAlarm = false;
	bool inTz = false;
	CalendarAlarm curAlarm;
	size_t pos = 0;
	while (pos < text.size()) {
		size_t nl = text.find('\n', pos);
		paf::string line = (nl == paf::string::npos)
			? text.substr(pos, text.size() - pos) : text.substr(pos, nl - pos);
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1, 1);
		pos = (nl == paf::string::npos) ? text.size() : (nl + 1);

		if (line == "BEGIN:VEVENT") {
			inEvent = true;
		} else if (line == "END:VEVENT") {
			if (inEvent)
				outSchedules->push_back(sched);
			inEvent = false;
		} else if (line == "BEGIN:VTIMEZONE") {
			inTz = true;
		} else if (line == "END:VTIMEZONE") {
			inTz = false;
		} else if (line == "BEGIN:VALARM") {
			inAlarm = true;
			curAlarm = CalendarAlarm();
		} else if (line == "END:VALARM") {
			if (inAlarm)
				sched.alarms.push_back(curAlarm);
			inAlarm = false;
		} else if (line == "END:VCALENDAR") {
			break;
		} else if (inTz) {
			paf::string tzTmp;
			ExtractLineField(line, "TZID", sched.tzid);
			ExtractLineField(line, "TZOFFSETFROM", tzTmp);
			ExtractLineField(line, "TZOFFSETTO", tzTmp);
			if (line == "BEGIN:STANDARD" || line == "BEGIN:DAYLIGHT") {
				(void)tzTmp;
			}
		} else if (inAlarm) {
			ExtractLineField(line, "ACTION", curAlarm.action);
			ExtractLineField(line, "TRIGGER", curAlarm.trigger);
			ExtractLineField(line, "DESCRIPTION", curAlarm.description);
			ExtractLineField(line, "SUMMARY", curAlarm.summary);
		} else if (inEvent) {
			ExtractLineField(line, "SUMMARY", sched.summary);
			ExtractLineField(line, "DESCRIPTION", sched.description);
			ExtractLineField(line, "LOCATION", sched.location);
			ExtractLineField(line, "DTSTART", sched.dtStart);
			ExtractLineField(line, "DTEND", sched.dtEnd);
			ExtractLineField(line, "DTSTAMP", sched.dtStamp);
			ExtractLineField(line, "RRULE", sched.rrule);
			ExtractLineField(line, "EXDATE", sched.exdate);
			ExtractLineField(line, "VALUE", sched.status);
			ExtractLineField(line, "DATE", sched.dtStart);
		}
	}

	return outSchedules->empty() ? kErrCalCoreIcsNoVEvent : SCE_OK;
}

/* Parse .ics file via libicalss icalset_new / get_first / get_next / free (0x81024ce6..0x8102f870) */
SceInt32 ParseIcsFileViaLibicalss(const char *icsPath,
				  paf::vector<CalendarSchedule> *outSchedules)
{
	if (icsPath == NULL || outSchedules == NULL)
		return kErrCalCoreInvalidArg;
	paf::string pathStr(icsPath);
	if (pathStr.find(".ics") == paf::string::npos)
		return kErrCalCoreIcalFormat;

	void *set = icalset_new(0, icsPath, NULL);
	if (set == NULL)
		return kErrCalCoreIcsNoVEvent;

	for (void *comp = icalset_get_first_component(set);
	     comp != NULL;
	     comp = icalset_get_next_component(set)) {
		icalcomponent *ic = static_cast<icalcomponent *>(comp);
		if (icalcomponent_isa(ic) == ICAL_VEVENT_COMPONENT) {
			CalendarSchedule sched;
			ParseVEventComponent(ic, sched);
			outSchedules->push_back(sched);
		} else {
			for (icalcomponent *ev = icalcomponent_get_first_component(ic, ICAL_VEVENT_COMPONENT);
			     ev != NULL;
			     ev = icalcomponent_get_next_component(ic, ICAL_VEVENT_COMPONENT)) {
				CalendarSchedule sched;
				ParseVEventComponent(ev, sched);
				outSchedules->push_back(sched);
			}
		}
	}
	icalset_free(set);
	return outSchedules->empty() ? kErrCalCoreIcsNoVEvent : SCE_OK;
}

/* Serialize CalendarSchedule into RFC 5545 VCALENDAR / VTIMEZONE / VEVENT / VALARM (0x81023fe2..0x81027cf6) */
SceInt32 SerializeScheduleToIcs(const CalendarSchedule &sched, bool includeVCalendar,
				paf::string &outIcs)
{
	outIcs.clear();
	if (includeVCalendar) {
		outIcs += "BEGIN:VCALENDAR\r\nPRODID:-//SCE Inc//PSVitaCalendar ";
		outIcs += "2.0";
		outIcs += "//EN\r\nVERSION:2.0\r\n";
	}

	if (!sched.tzid.empty()) {
		outIcs += "BEGIN:VTIMEZONE\r\n";
		outIcs += "TZID:";
		outIcs += sched.tzid.c_str();
		outIcs += "\r\nBEGIN:STANDARD\r\nDTSTART:";
		outIcs += kDefaultIcalTime;
		outIcs += "\r\nTZOFFSETFROM:+0000\r\nTZOFFSETTO:+0000\r\nEND:STANDARD\r\n";
		outIcs += "BEGIN:DAYLIGHT\r\nDTSTART:";
		outIcs += kDefaultIcalTime;
		outIcs += "\r\nTZOFFSETFROM:+0000\r\nTZOFFSETTO:+0100\r\nEND:DAYLIGHT\r\n";
		outIcs += "END:VTIMEZONE\r\n";
	}

	outIcs += "BEGIN:VEVENT\r\n";
	if (!sched.summary.empty()) {
		outIcs += "SUMMARY:";
		outIcs += sched.summary.c_str();
		outIcs += "\r\n";
	}
	if (!sched.dtStart.empty()) {
		outIcs += "DTSTART:";
		outIcs += sched.dtStart.c_str();
		outIcs += "\r\n";
	}
	if (!sched.dtEnd.empty()) {
		outIcs += "DTEND:";
		outIcs += sched.dtEnd.c_str();
		outIcs += "\r\n";
	}
	if (!sched.location.empty()) {
		outIcs += "LOCATION:";
		outIcs += sched.location.c_str();
		outIcs += "\r\n";
	}
	if (!sched.description.empty()) {
		outIcs += "DESCRIPTION:";
		outIcs += sched.description.c_str();
		outIcs += "\r\n";
	}
	if (!sched.rrule.empty()) {
		outIcs += "RRULE:";
		outIcs += sched.rrule.c_str();
		outIcs += "\r\n";
	}
	for (size_t i = 0; i < sched.attendees.size(); ++i) {
		outIcs += "ATTENDEE:";
		outIcs += sched.attendees[i].c_str();
		outIcs += "\r\n";
	}
	for (size_t i = 0; i < sched.alarms.size(); ++i) {
		const CalendarAlarm &a = sched.alarms[i];
		const char *act = a.action.empty() ? kValarmActions[1] : a.action.c_str();
		outIcs += "BEGIN:VALARM\r\nACTION:";
		outIcs += act;
		outIcs += "\r\nTRIGGER:";
		outIcs += a.trigger.empty() ? "-PT15M" : a.trigger.c_str();
		outIcs += "\r\nDESCRIPTION:";
		outIcs += a.description.c_str();
		if (!a.summary.empty()) {
			outIcs += "\r\nSUMMARY:";
			outIcs += a.summary.c_str();
		}
		outIcs += "\r\nEND:VALARM\r\n";
	}
	outIcs += "END:VEVENT\r\n";

	if (includeVCalendar)
		outIcs += "END:VCALENDAR\r\n";

	return SCE_OK;
}

SceInt32 FormatDateTimeString(const SceDateTime *dt, bool dateOnly, paf::string &outStr)
{
	if (dt == NULL)
		return kErrCalCoreInvalidArg;
	char ybuf[8];
	char mbuf[8];
	char dbuf[8];
	sce_paf_snprintf(ybuf, sizeof(ybuf), "%04d", (int)dt->year);
	sce_paf_snprintf(mbuf, sizeof(mbuf), "%02d", (int)dt->month);
	sce_paf_snprintf(dbuf, sizeof(dbuf), "%02d", (int)dt->day);
	outStr = ybuf;
	outStr += mbuf;
	outStr += dbuf;
	if (!dateOnly) {
		char tbuf[16];
		sce_paf_snprintf(tbuf, sizeof(tbuf), "T%02d%02d%02d",
				 (int)dt->hour, (int)dt->minute, (int)dt->second);
		outStr += tbuf;
	}
	return SCE_OK;
}

SceInt32 ValidateScheduleDateRange(const CalendarSchedule &sched)
{
	SceDateTime now;
	sce_paf_memset(&now, 0, sizeof(now));
	sceRtcGetCurrentClockLocalTime(&now);

	SceRtcTick curTick;
	SceRtcTick nextTick;
	sceRtcGetTick(&now, &curTick);
	sceRtcTickAddMinutes(&nextTick, &curTick, 15);
	sceRtcTickAddHours(&nextTick, &nextTick, 1);
	(void)sceRtcCompareTick(&curTick, &nextTick);
	(void)sceRtcGetDayOfWeek(now.year, now.month, now.day);
	(void)sceRtcGetDaysInMonth(now.year, now.month);
	SceDateTime checkDt;
	sceRtcSetTick(&checkDt, &nextTick);

	if (sched.dtStart.empty())
		return kErrCalCoreDateRange;
	if (sce_paf_strcmp(sched.dtStart.c_str(), "20000101") < 0 ||
	    sce_paf_strcmp(sched.dtStart.c_str(), "21001231") > 0)
		return kErrCalCoreDateRange;
	return SCE_OK;
}

SceInt32 NormalizeTimeZoneId(const paf::string &inTzid, paf::string &outTzid)
{
	if (inTzid == kTzAsiaTehran || inTzid == kTzAsiaJerusalem) {
		outTzid = inTzid;
		return SCE_OK;
	}
	outTzid = inTzid.empty() ? paf::string(kDefaultIcalTime) : inTzid;
	(void)kHexDigitsLower;
	return SCE_OK;
}

} /* namespace calrev */
