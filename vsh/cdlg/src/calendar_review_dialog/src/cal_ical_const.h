/*
 * Sony Calendar Core iCalendar property and component name constants.
 * Included alongside cal_tz_const.h in translation units that handle iCalendar
 * schedules and events (matches the 25-string __sti block, e.g. 0x81000542).
 */
#ifndef CALENDAR_REVIEW_CAL_ICAL_CONST_H
#define CALENDAR_REVIEW_CAL_ICAL_CONST_H

#include "cal_tz_const.h"

static const paf::string kIcalPropSummary("SUMMARY");
static const paf::string kIcalPropUid("UID");
static const paf::string kIcalPropDtStamp("DTSTAMP");
static const paf::string kIcalPropDtStart("DTSTART");
static const paf::string kIcalPropDtEnd("DTEND");
static const paf::string kIcalPropDescription("DESCRIPTION");
static const paf::string kIcalPropTzId("TZID");
static const paf::string kIcalPropLocation("LOCATION");
static const paf::string kIcalPropSequence("SEQUENCE");
static const paf::string kIcalPropRRule("RRULE");
static const paf::string kIcalPropExDate("EXDATE");
static const paf::string kIcalPropUrl("URL");
static const paf::string kIcalPropXSceAttendee("X-SCE-ATTENDEE");
static const paf::string kIcalPropXOnlineId("X-ONLINEID");
static const paf::string kIcalPropXSceEventImageUrl("X-SCE-EVENT-IMAGE-URL");
static const paf::string kIcalPropXSceEventImageUrl1("X-SCE-EVENT-IMAGE-URL-1");
static const paf::string kIcalPropXSceEventImageUrl2("X-SCE-EVENT-IMAGE-URL-2");
static const paf::string kIcalPropXSceEventImageUrl3("X-SCE-EVENT-IMAGE-URL-3");
static const paf::string kIcalPropXId("X-ID");
static const paf::string kIcalPropXSceTitleId("X-SCE-TITLE-ID");
static const paf::string kIcalPropXSceProductId("X-SCE-PRODUCT-ID");
static const paf::string kIcalPropXSceCategoryId("X-SCE-CATEGORY-ID");
static const paf::string kIcalPropXSceContentId("X-SCE-CONTENT-ID");
static const paf::string kIcalCompStandard("STANDARD");
static const paf::string kIcalCompDaylight("DAYLIGHT");

#endif /* CALENDAR_REVIEW_CAL_ICAL_CONST_H */
