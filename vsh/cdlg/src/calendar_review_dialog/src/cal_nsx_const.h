/*
 * Sony CalendarCore NSX event logging URL and parameter name constants
 * (matches the 9-string __sti block at 0x810390a4, 0x81039400, 0x8103971c).
 */
#ifndef CALENDAR_REVIEW_CAL_NSX_CONST_H
#define CALENDAR_REVIEW_CAL_NSX_CONST_H

#include <std/string>

static const paf::string kNsxUrlPrefix("http://psp2-e.");
static const paf::string kNsxUrlSuffix(".dl.playstation.net/nsx-e/psp2");
static const paf::string kNsxParamEvent("e");
static const paf::string kNsxParamCountry("c");
static const paf::string kNsxParamLang("l");
static const paf::string kNsxParamSid("sid");
static const paf::string kNsxParamMatId("matid");
static const paf::string kNsxParamTitleId("titleid");
static const paf::string kNsxParamUid("uid");

#endif /* CALENDAR_REVIEW_CAL_NSX_CONST_H */
