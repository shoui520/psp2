/*
 * Sony CalendarCore iCalendar property descriptor table (30 entries, 0x81137e20..0x81137fff).
 */
#ifndef CALENDAR_REVIEW_CAL_ICS_PROP_CONST_H
#define CALENDAR_REVIEW_CAL_ICS_PROP_CONST_H

#include <stdint.h>
#include <std/string>

struct CalIcsPropDef {
	paf::string name;
	uint32_t kind;
};

typedef char CalIcsPropDefSizeCheck[sizeof(CalIcsPropDef) == 16 ? 1 : -1];

static const CalIcsPropDef kCalIcsPropDefs[30] = {
	{ "SUMMARY",               0  },
	{ "UID",                   1  },
	{ "DTSTART",               2  },
	{ "DTEND",                 3  },
	{ "DESCRIPTION",           4  },
	{ "LOCATION",              5  },
	{ "SEQUENCE",              6  },
	{ "LAST-MODIFIED",         7  },
	{ "RESOURCES",             8  },
	{ "RRULE",                 9  },
	{ "EXDATE",                10 },
	{ "RECURRENCE-ID",         11 },
	{ "URL",                   12 },
	{ "DTSTAMP",               13 },
	{ "X-SCE-ATTENDEE",        14 },
	{ "X-SCE-EVENT-IMAGE-URL", 15 },
	{ "X-SCE-TITLE-ID",        16 },
	{ "X-SCE-PRODUCT-ID",      17 },
	{ "X-SCE-CATEGORY-ID",     18 },
	{ "X-SCE-CONTENT-ID",      19 },
	{ "ATENDEE",               20 },
	{ "ORGANIZER",             21 },
	{ "CREATED",               22 },
	{ "STATUS",                23 },
	{ "TRANSP",                24 },
	{ "BEGIN:VALARM",          25 },
	{ "TRIGGER",               26 },
	{ "ACTION",                27 },
	{ "REPEAT",                28 },
	{ "END:VALARM",            29 },
};

#endif /* CALENDAR_REVIEW_CAL_ICS_PROP_CONST_H */
