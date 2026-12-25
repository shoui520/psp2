/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin): LiveArea frame XML builders
 * and SceLiveAreaUtil update wrappers (0x81005808..0x81008067).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <common/char_encoding.h>

#include "calendar_bg_internal.h"
#include "cal_tz_const.h"
#include "cal_core_const.h"

namespace {

static const uint32_t kHashRecNew = 0xDE64C427u;
static const uint32_t kHashRecNormal = 0xE25F7403u;
static const uint32_t kHashAllDay = 0x5E377477u;

} /* namespace */

/* 0x81005808 */
int CalBgUpdateRecommendedLiveArea(const paf::string &xml)
{
	return SceLiveAreaUtil_009CD8E2(
		"01.00", xml.c_str(), xml.size(),
		"vs0:/app/NPXS10091/sce_sys/livearea/contents",
		NULL, "NPXS10091");
}

/* 0x8100583C */
int CalBgUpdateScheduleLiveArea(const char **xmlList)
{
	return SceLiveAreaUtil_31A5E6AB(
		"01.00", xmlList, 6,
		"vs0:/app/NPXS10091/sce_sys/livearea/contents",
		NULL, "NPXS10091");
}

/* 0x8100586A */
paf::string CalBgBuildRecommendedFrameXml(bool isNew)
{
	paf::string xml("");
	xml += "<frame id='frame7' multi='o' autoflip='0' >";
	xml += "<liveitem>";
	xml += "<target>scecalendar:type=rhq_calendar_list </target>";
	xml += "<background align='center' valign='center' width='300' height='134' y='13'>";
	if (isNew)
		xml += "cal_livearea_recommend_new.gim";
	else
		xml += "cal_livearea_recommend.gim";
	xml += " </background>";

	paf::string labelUtf8;
	{
		paf::wstring labelW;
		CalBgGetResourceString(isNew ? kHashRecNew : kHashRecNormal, labelW, 0);
		paf::string tmp;
		paf::common::Utf16ToUtf8(labelW, &tmp);
		labelUtf8 = tmp;
	}

	if (isNew) {
		if (labelUtf8.size() < 34) {
			xml += "<text text-align='center' text-valign='top' line-align='center' "
			       "line-space='25' width='300' height='134' margin-top='18' "
			       "margin-bottom='0' margin-left='20' margin-right='20' "
			       "word-wrap='on' ";
		} else {
			xml += "<text text-align='center' text-valign='top' line-align='center' "
			       "line-space='8' width='300' height='134' margin-top='18' "
			       "margin-bottom='0' margin-left='20' margin-right='20' "
			       "word-wrap='on' ";
		}
	} else {
		xml += "<text text-align='center' text-valign='center' line-align='center' "
		       "line-space='8' width='300' height='134' margin-top='0' "
		       "margin-bottom='0' margin-left='20' margin-right='20' "
		       "word-wrap='on' y='-1' ";
	}

	xml += ">";
	xml += "<str color='#FFFFFF' ";
	xml += "size='21' bold='on' shadow='on'>";
	xml.append(labelUtf8);
	xml += "</str></text>";
	xml += "</liveitem>";
	xml += "</frame>";
	return xml;
}

/* 0x81005FF4 */
paf::string CalBgBuildScheduleFrameXml(int frameIndex, CalendarSchedulePtr schedule)
{
	paf::string xml("");
	switch (frameIndex) {
	case 0:
		xml += "<frame id='frame1' multi='o' autoflip='0' >";
		break;
	case 1:
		xml += "<frame id='frame2' multi='o' autoflip='0' >";
		break;
	case 2:
		xml += "<frame id='frame3' multi='o' autoflip='0' >";
		break;
	case 3:
		xml += "<frame id='frame4' multi='o' autoflip='0' >";
		break;
	case 4:
		xml += "<frame id='frame5' multi='o' autoflip='0' >";
		break;
	case 5:
		xml += "<frame id='frame6' multi='o' autoflip='0' >";
		break;
	default:
		break;
	}

	xml += "<liveitem>";
	xml += "<target>scecalendar:type=schedule_detail&amp;uid=";
	xml.append(paf::string(schedule->m_uid.Get()));
	xml += "&amp;date=";
	xml.append(schedule->m_dtStart.m_str);
	xml += "</target>";
	xml += "<background align='center' valign='center' >";
	xml += "cal_livearea_list_bg.gim";
	xml += "</background>";
	xml += "<text text-align='left' line-space='0' x='0' y='0' width='480' height='68' "
	       "margin-top='4' margin-bottom='4' margin-left='12' margin-right='12' "
	       "word-wrap='off' ellipsis='on' >";
	xml += "<str color='#4d4d4d' ";
	xml += "size='16.0' bold='off'>";

	{
		paf::wstring dateLineW;
		if (schedule->m_daySpan > 1) {
			if (schedule->m_allDay) {
				paf::rtc::DateTime endDt;
				schedule->GetEndDateTime(endDt);
				paf::rtc::DateTime prevDay;
				CalDateTimeAddDays(endDt, -1, prevDay);
				paf::string prevDayStr = CalFormatRtcDateTime(prevDay, false);
				dateLineW = CalBgFormatDateRange(schedule->m_dtStart.m_str, prevDayStr);
				dateLineW.append(L"   ");
				paf::wstring allDayW(L"");
				CalBgGetResourceString(kHashAllDay, allDayW, 0);
				dateLineW.append(allDayW);
			} else {
				dateLineW = CalBgFormatDateTimeRange(
					schedule->m_dtStart.m_str, schedule->m_dtEnd.m_str);
			}
		} else {
			if (schedule->m_allDay) {
				dateLineW = CalBgFormatDate(schedule->m_dtStart.m_str);
				dateLineW.append(L"   ");
				paf::wstring allDayW(L"");
				CalBgGetResourceString(kHashAllDay, allDayW, 0);
				dateLineW.append(allDayW);
			} else {
				dateLineW = CalBgFormatDate(schedule->m_dtStart.m_str);
				dateLineW.append(L"   ");
				dateLineW.append(CalBgFormatTimeRange(
					schedule->m_dtStart.m_str, schedule->m_dtEnd.m_str));
			}
		}

		paf::string dateLineUtf8;
		paf::common::Utf16ToUtf8(dateLineW, &dateLineUtf8);
		xml.append(dateLineUtf8);
		xml += "&#xA;";
		xml += "</str>";
	}

	xml += "<str color='#4d4d4d' ";
	xml += "size='22.0' bold='on'>";

	{
		paf::string summaryRaw(schedule->m_summary.Get());
		paf::wstring summaryW;
		paf::common::Utf8ToUtf16(summaryRaw, &summaryW, 0);
		if (summaryW.size() > 100)
			summaryW = summaryW.substr(0, 100);

		paf::string summaryUtf8;
		paf::common::Utf16ToUtf8(summaryW, &summaryUtf8);
		xml.append(summaryUtf8);
		xml += "</str>";
	}

	xml += "</text>";
	xml += "</liveitem></frame>";
	return xml;
}

/* 0x81006E54 */
paf::string CalBgBuildEmptyFrameXml(int frameIndex)
{
	paf::string xml("");
	switch (frameIndex) {
	case 0:
		xml += "<frame id='frame1' multi='o' autoflip='0' >";
		break;
	case 1:
		xml += "<frame id='frame2' multi='o' autoflip='0' >";
		break;
	case 2:
		xml += "<frame id='frame3' multi='o' autoflip='0' >";
		break;
	case 3:
		xml += "<frame id='frame4' multi='o' autoflip='0' >";
		break;
	case 4:
		xml += "<frame id='frame5' multi='o' autoflip='0' >";
		break;
	case 5:
		xml += "<frame id='frame6' multi='o' autoflip='0' >";
		break;
	case 6:
		xml += "<frame id='frame7' multi='o' autoflip='0' >";
		break;
	default:
		break;
	}
	xml += "<liveitem></liveitem></frame>";
	return xml;
}
