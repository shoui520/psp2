/*
 * Sony Calendar Core iCalendar property UTF-16 length limit table (30 entries,
 * 0x8113eff0 / 0x81140610). Included by iCalendar serializer and ICS parser TUs.
 */
#ifndef CALENDAR_REVIEW_CAL_ICAL_LIMITS_H
#define CALENDAR_REVIEW_CAL_ICAL_LIMITS_H

#include <stdint.h>
#include <std/string>

struct IcalPropLengthLimit {
	paf::string name;
	uint32_t maxLen;
};

static const IcalPropLengthLimit kIcalPropLengthLimits[30] = {
	{ "SUMMARY",               1024 },
	{ "UID",                   1024 },
	{ "DTSTART",               1024 },
	{ "DTEND",                 1024 },
	{ "DESCRIPTION",           8194 },
	{ "LOCATION",              1024 },
	{ "SEQUENCE",              1024 },
	{ "LAST-MODIFIED",         1024 },
	{ "RESOURCES",             1024 },
	{ "RRULE",                 1024 },
	{ "EXDATE",                1024 },
	{ "RECURRENCE-ID",         1024 },
	{ "URL",                   1024 },
	{ "DTSTAMP",                 64 },
	{ "X-SCE-ATTENDEE",          64 },
	{ "X-SCE-EVENT-IMAGE-URL", 1024 },
	{ "X-SCE-TITLE-ID",          64 },
	{ "X-SCE-PRODUCT-ID",        64 },
	{ "X-SCE-CATEGORY-ID",       64 },
	{ "X-SCE-CONTENT-ID",        64 },
	{ "ATENDEE",               1024 },
	{ "ORGANIZER",              128 },
	{ "CREATED",                128 },
	{ "STATUS",                 128 },
	{ "TRANSP",                 128 },
	{ "BEGIN:VALARM",           128 },
	{ "TRIGGER",                 64 },
	{ "ACTION",                  64 },
	{ "REPEAT",                  64 },
	{ "END:VALARM",             128 }
};

#endif /* CALENDAR_REVIEW_CAL_ICAL_LIMITS_H */
