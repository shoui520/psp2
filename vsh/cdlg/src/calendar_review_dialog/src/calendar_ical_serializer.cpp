/*
 * iCalendar serialization, line-based VEVENT patcher, DST RRULE expansion,
 * and IcsParsedEvent -> CalendarSchedule conversion (0x8102310c..0x8102c48c).
 */
#include "calendar_core_types.h"
#include "cal_ical_const.h"
#include "cal_ical_limits.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <libical/icalset.h>

namespace paf {
template<>
inline __attribute__((noinline))
vector<rtc::Tick, allocator<rtc::Tick> >::vector()
{
	ptr = NULL;
	count = 0;
	limit = 0;
}
}

extern "C" int sceRtcGetCurrentClockLocalTime(SceDateTime *time);

namespace {

static const paf::datetime::DateTime kEpochDateTime(1, 1, 1, 0, 0, 0, 0);
static const paf::string kDefaultStartCompact("20000101000000");

static const paf::string kIcsExt(".ics");
static const paf::string kCrlf("\r\n");
static const paf::string kColon(":");
static const paf::string kParamValue("VALUE");
static const paf::string kParamDate("DATE");

/* Recurrence expansion accumulator populated by ExpandRecurrenceCallback (0x8116E99C) */
static paf::vector<paf::rtc::Tick> s_recurrenceTicks;

static __attribute__((always_inline)) inline void AssignCStr(paf::string &dst, const char *src)
{
	size_t len = 0;
	if (src != NULL)
		len = sce_paf_strlen(src);
	dst.assign(src, len);
}

/* 0x8102af6c */
static void ExpandRecurrenceCallback(icalcomponent *comp, struct icaltime_span *span, void *data)
{
	(void)comp;
	(void)data;
	if (span != NULL) {
		paf::rtc::Tick tick = 1000000LL * static_cast<int64_t>(span->start);
		s_recurrenceTicks.push_back(tick);
		paf::rtc::DateTime dt;
		paf::rtc::ConvertTickToDateTime(&tick, &dt, 0);
	}
}

/* 0x81027cf6 */
static paf::vector<paf::rtc::Tick> CalExpandRRuleTicks(const paf::string &rruleStr,
						       const struct icaltimetype &startTime,
						       const struct icaltimetype &endTime)
{
	paf::vector<paf::rtc::Tick> result;
	s_recurrenceTicks.clear();

	CalendarSchedule tempSched(NULL);
	tempSched.SetStartDateTime(kDefaultStartCompact, -1, -1, 0);
	tempSched.SetEndDateTime(kDefaultStartCompact, -1, -1, 0);
	tempSched.m_rrule.Set(rruleStr.c_str());

	paf::string icsText;
	CalSerializeVCalendar(tempSched, icsText, false);

	{
		SceIcalMutexLock lock;
		icalset *set = icalset_new(ICAL_STRING_SET, icsText.c_str(), NULL);
		if (set != NULL) {
			for (icalcomponent *comp = icalset_get_first_component(set);
			     comp != NULL;
			     comp = icalset_get_next_component(set)) {
				icalcomponent_foreach_recurrence(
					comp, startTime, endTime,
					&ExpandRecurrenceCallback, NULL, 10, 0);
				result = s_recurrenceTicks;
			}
		}
	}

	return result;
}

/* 0x81028014 */
static bool CalIsDateInVTimezoneDst(const paf::string &compactDateStr, const IcsTimezone &tz)
{
	paf::rtc::DateTime dt;
	CalParseCompactDateTime(compactDateStr, dt);

	paf::rtc::Tick targetTick;
	paf::rtc::ConvertDateTimeToTick(&dt, &targetTick);

	paf::rtc::Tick winStartTick = targetTick - 32140800000000LL; /* -372 days */
	paf::rtc::DateTime winStartDt;
	paf::rtc::ConvertTickToDateTime(&winStartTick, &winStartDt, 0);

	struct icaltimetype icalStart;
	sce_paf_memset(&icalStart, 0, sizeof(icalStart));
	icalStart.year = winStartDt.year;
	icalStart.month = winStartDt.month;
	icalStart.day = winStartDt.day;
	icalStart.hour = winStartDt.hour;
	icalStart.minute = winStartDt.minute;
	icalStart.second = winStartDt.second;
	icalStart.is_utc = 1;

	paf::vector<paf::rtc::Tick> dstTicks;
	IcsTimezoneRule dstRule;
	if (tz.FindRuleByType(1, dstRule)) {
		struct icaltimetype icalTarget;
		sce_paf_memset(&icalTarget, 0, sizeof(icalTarget));
		icalTarget.year = dt.year;
		icalTarget.month = dt.month;
		icalTarget.day = dt.day;
		icalTarget.hour = dt.hour;
		icalTarget.minute = dt.minute;
		icalTarget.second = dt.second;
		icalTarget.is_utc = 1;

		dstTicks = CalExpandRRuleTicks(dstRule.rrule, icalStart, icalTarget);
	}

	paf::vector<paf::rtc::Tick> stdTicks;
	IcsTimezoneRule stdRule;
	if (tz.FindRuleByType(0, stdRule)) {
		paf::rtc::Tick winEndTick = targetTick + 31536000000000LL; /* +365 days */
		paf::rtc::DateTime winEndDt;
		paf::rtc::ConvertTickToDateTime(&winEndTick, &winEndDt, 0);

		struct icaltimetype icalEnd;
		sce_paf_memset(&icalEnd, 0, sizeof(icalEnd));
		icalEnd.year = winEndDt.year;
		icalEnd.month = winEndDt.month;
		icalEnd.day = winEndDt.day;
		icalEnd.hour = winEndDt.hour;
		icalEnd.minute = winEndDt.minute;
		icalEnd.second = winEndDt.second;
		icalEnd.is_utc = 1;

		stdTicks = CalExpandRRuleTicks(stdRule.rrule, icalStart, icalEnd);
	}

	for (unsigned int i = 0; i < dstTicks.size(); ++i) {
		uint64_t dstStart = dstTicks[i];
		for (unsigned int j = 0; j < stdTicks.size(); ++j) {
			if (dstStart < stdTicks[j]) {
				if (dstStart <= targetTick && targetTick < stdTicks[j])
					return true;
				break;
			}
		}
	}

	return false;
}

/* 0x81028372 */
static __attribute__((noinline)) void CalResolveVTimezoneDstOffsets(const IcsTimezone &tz,
					  const paf::string &startStr,
					  const paf::string &endStr,
					  int32_t *outStartDstOff,
					  int32_t *outEndDstOff)
{
	IcsTimezoneRule rule;
	if (tz.FindRuleByType(1, rule) && CalIsDateInVTimezoneDst(startStr, tz))
		*outStartDstOff = rule.tzOffsetTo;

	IcsTimezoneRule rule2;
	if (tz.FindRuleByType(1, rule2) && CalIsDateInVTimezoneDst(endStr, tz))
		*outEndDstOff = rule2.tzOffsetTo;
}

/* 0x81028456 */
static __attribute__((noinline)) void CalResolveVTimezoneStdOffsets(const IcsTimezone &tz,
					  const paf::string &startStr,
					  const paf::string &endStr,
					  int32_t *outStartStdOff,
					  int32_t *outEndStdOff)
{
	IcsTimezoneRule rule;
	if (tz.FindRuleByType(0, rule) && !CalIsDateInVTimezoneDst(startStr, tz))
		*outStartStdOff = rule.tzOffsetTo;

	IcsTimezoneRule rule2;
	if (tz.FindRuleByType(0, rule2) && !CalIsDateInVTimezoneDst(endStr, tz))
		*outEndStdOff = rule2.tzOffsetTo;
}

/* 0x8102853e */
static bool CalMatchVTimezoneToSystemTz(const IcsTimezone &tz, int16_t *outTzIndex)
{
	IcsTimezoneRule stdRule;
	if (!tz.FindRuleByType(0, stdRule))
		return false;

	paf::string dstRRule("");
	paf::string stdRRule("");

	IcsTimezoneRule dstRule;
	if (tz.FindRuleByType(1, dstRule)) {
		dstRRule = dstRule.rrule;
		stdRRule = stdRule.rrule;
	}

	int16_t matchedTz = -1;
	if (!CalFindSystemTzByOffsetAndRules(stdRule.tzOffsetTo, &matchedTz, dstRRule, stdRRule))
		return false;

	*outTzIndex = matchedTz;
	return true;
}

/* 0x81028b78 */
static paf::string CalFormatPropertyLine(const paf::string &propName,
					 const paf::string &propValue,
					 const IcsParamPair *param)
{
	paf::string line("");
	line = propName;
	if (param != NULL)
		line.append(paf::string(";") + param->key + "=" + param->value);
	line.append(kColon);
	line.append(propValue);
	line.append(kCrlf);
	return line;
}

/* 0x81028fb4 */
static void CalInsertPropertyAt(paf::string &icsText, const size_t *insertPos,
				const paf::string &propName,
				const paf::string &propValue,
				const IcsParamPair *param)
{
	paf::string text("");
	paf::string beginValarm("BEGIN:VALARM");

	if (sce_paf_strcmp(propName.c_str(), beginValarm.c_str()) == 0 ||
	    sce_paf_strcmp(propName.c_str(), kIcalPropXSceAttendee.c_str()) == 0) {
		text = propValue;
	} else {
		text = CalFormatPropertyLine(propName, propValue, param);
	}

	icsText.insert(*insertPos, text.c_str(), text.size());
}

/* 0x810290d6 */
static void CalRemovePropertyLine(paf::string &icsText, const paf::string &propName,
				  int32_t *outPos)
{
	paf::string needle = kCrlf + propName;
	size_t pos = icsText.find(needle.c_str(), 0);
	*outPos = (pos != paf::string::npos) ? static_cast<int32_t>(pos) : -1;

	if (*outPos == -1)
		return;

	*outPos += static_cast<int32_t>(kCrlf.size());
	paf::string beginValarm("BEGIN:VALARM");

	if (sce_paf_strcmp(propName.c_str(), beginValarm.c_str()) == 0) {
		paf::string endValarm("END:VALARM");
		for (;;) {
			size_t endPos = icsText.find(endValarm, 0);
			if (endPos == paf::string::npos)
				break;
			size_t removeEnd = endPos + endValarm.size() + kCrlf.size();
			if (static_cast<int32_t>(removeEnd) < *outPos)
				break;
			icsText.erase(static_cast<size_t>(*outPos),
				      removeEnd - static_cast<size_t>(*outPos));
		}
	} else {
		size_t eol = icsText.find(kCrlf.c_str(), static_cast<size_t>(*outPos));
		size_t removeEnd = (eol != paf::string::npos)
			? (eol + kCrlf.size())
			: (kCrlf.size() - 1);
		icsText.erase(static_cast<size_t>(*outPos),
			      removeEnd - static_cast<size_t>(*outPos));
	}
}

/* 0x8102946a */
static void CalReplaceOrInsertProperty(paf::string &icsText, const paf::string &propName,
				       const paf::string &propValue,
				       const IcsParamPair *param)
{
	int32_t pos = -1;
	CalRemovePropertyLine(icsText, propName, &pos);

	if (pos == -1) {
		paf::string beginVEvent("BEGIN:VEVENT\r\n");
		size_t found = icsText.find(beginVEvent, 0);
		pos = static_cast<int32_t>(found + beginVEvent.size());
	}

	paf::string rruleName("RRULE");
	bool skipEmptyRRule = false;
	if (sce_paf_strcmp(propName.c_str(), rruleName.c_str()) == 0)
		skipEmptyRRule = propValue.empty();

	if (!skipEmptyRRule) {
		size_t insPos = static_cast<size_t>(pos);
		CalInsertPropertyAt(icsText, &insPos, propName, propValue, param);
	}
}

/* 0x810295c8 */
static __attribute__((noinline)) void CalReplaceExDateProperties(paf::string &icsText,
				       const CalendarStringList &exdates,
				       const IcsParamPair *param)
{
	paf::string exDateName("EXDATE");
	int32_t pos = 0;
	while (pos != -1)
		CalRemovePropertyLine(icsText, exDateName, &pos);

	paf::string beginVEvent("BEGIN:VEVENT\r\n");
	size_t found = icsText.find(beginVEvent, 0);
	size_t insertPos = found + beginVEvent.size();

	if (exdates.GetCount() != 0) {
		for (unsigned int i = 0; i < exdates.m_list.size(); ++i)
			CalInsertPropertyAt(icsText, &insertPos, exDateName,
					    exdates.m_list[i], param);
	} else {
		paf::string emptyVal("");
		CalInsertPropertyAt(icsText, &insertPos, exDateName, emptyVal, NULL);
	}
}

/* 0x81029788 */
static __attribute__((noinline)) void CalReplaceMultiPropertyBlock(paf::string &icsText,
					 const paf::string &propName,
					 const paf::string &propBlock)
{
	int32_t lastPos = -1;
	int32_t curPos = -1;
	/* Matches Sony's loop (0x81029788): removes occurrences if any; falls back to BEGIN:VEVENT */
	while (curPos != -1) {
		lastPos = curPos;
		CalRemovePropertyLine(icsText, propName, &curPos);
	}

	if (lastPos == -1) {
		paf::string beginVEvent("BEGIN:VEVENT\r\n");
		size_t found = icsText.find(beginVEvent, 0);
		lastPos = static_cast<int32_t>(found + beginVEvent.size());
	}

	size_t insPos = static_cast<size_t>(lastPos);
	CalInsertPropertyAt(icsText, &insPos, propName, propBlock, NULL);
}

/* 0x81029894 */
static paf::string CalPatchSingleVEvent(const CalendarSchedule &sched,
					const IcsParamPair *tzParam,
					int16_t tzIndex,
					const paf::string &origBlock)
{
	paf::string patched = origBlock;
	CalendarSchedule workSched(sched);

	CalendarTzOffsetEntry tzEntry;
	CalGetTzOffsetEntry(tzIndex, tzEntry);

	bool appendZ = false;
	if (tzEntry.tzId == -1) {
		workSched.NormalizeTimeZone(-1);
		appendZ = true;
	} else {
		workSched.NormalizeTimeZone(tzIndex);
		appendZ = false;
	}

	paf::string dtStampVal = CalFormatScheduleDateTime(workSched.m_dtStamp, true);
	CalReplaceOrInsertProperty(patched, kIcalPropDtStamp, dtStampVal, NULL);

	paf::string dtStartVal = CalFormatScheduleDateTime(workSched.m_dtStart.m_str, appendZ);
	CalReplaceOrInsertProperty(patched, kIcalPropDtStart, dtStartVal, tzParam);

	paf::string dtEndVal = CalFormatScheduleDateTime(workSched.m_dtEnd.m_str, appendZ);
	CalReplaceOrInsertProperty(patched, kIcalPropDtEnd, dtEndVal, tzParam);

	paf::string summaryStr;
	AssignCStr(summaryStr, workSched.m_summary.Get());
	CalReplaceOrInsertProperty(patched, kIcalPropSummary, summaryStr, NULL);

	paf::string locationStr;
	AssignCStr(locationStr, workSched.m_location.Get());
	CalReplaceOrInsertProperty(patched, kIcalPropLocation, locationStr, NULL);

	char seqBuf[64];
	sce_paf_snprintf(seqBuf, sizeof(seqBuf), "%lld",
			 static_cast<int64_t>(workSched.m_sequence));
	paf::string seqStr(seqBuf);
	CalReplaceOrInsertProperty(patched, kIcalPropSequence, seqStr, NULL);

	paf::string descRaw;
	AssignCStr(descRaw, workSched.m_description.Get());
	paf::string descEsc = CalEscapeNewlines(descRaw);
	CalReplaceOrInsertProperty(patched, kIcalPropDescription, descEsc, NULL);

	paf::string rruleStr;
	AssignCStr(rruleStr, workSched.m_rrule.Get());
	CalReplaceOrInsertProperty(patched, kIcalPropRRule, rruleStr, NULL);

	paf::string friendsBlock("");
	CalSerializeFriends(sched, friendsBlock);
	CalReplaceMultiPropertyBlock(patched, kIcalPropXSceAttendee, friendsBlock);

	CalendarStringList exdates(workSched.m_exdates);
	CalReplaceExDateProperties(patched, exdates, tzParam);

	paf::string alarmsBlock("");
	CalSerializeAlarms(sched, alarmsBlock);
	paf::string beginValarm("BEGIN:VALARM");
	CalReplaceOrInsertProperty(patched, beginValarm, alarmsBlock, NULL);

	return patched;
}

/* 0x81029e9a */
static __attribute__((noinline)) bool CalBlockHasRecurrenceId(const paf::string &veventBlock)
{
	return veventBlock.find("RECURRENCE-ID", 0) != paf::string::npos;
}

/* 0x81029f0a */
static bool CalVEventMatchesSchedule(const paf::string &veventBlock,
				     const IcsParamPair *tzParam,
				     const CalendarSchedule &sched)
{
	paf::string matchLine("");

	if (sched.HasRecurrenceId()) {
		paf::string key("");
		paf::string val("");
		if (tzParam != NULL) {
			key = tzParam->key;
			val = tzParam->value;
		}

		IcsParamPair *paramCopy = new IcsParamPair();
		if (paramCopy != NULL) {
			paramCopy->key = key;
			paramCopy->value = val;
		}

		paf::string recIdName("RECURRENCE-ID");
		bool appendZ = false;
		const CalendarDateTime *recDt =
			const_cast<CalendarSchedule &>(sched).GetRecurrenceId();

		if (recDt->m_str.size() > 8u) {
			if (tzParam == NULL) {
				appendZ = true;
				delete paramCopy;
				paramCopy = NULL;
			}
		} else if (paramCopy != NULL) {
			paramCopy->key = kParamValue;
			paramCopy->value = kParamDate;
		}

		paf::string recVal = CalFormatScheduleDateTime(recDt->m_str, appendZ);
		matchLine = CalFormatPropertyLine(recIdName, recVal, paramCopy);
		delete paramCopy;

		return veventBlock.find(matchLine, 0) != paf::string::npos;
	}

	if (!CalBlockHasRecurrenceId(veventBlock)) {
		paf::string uidName("UID");
		paf::string uidVal;
		AssignCStr(uidVal, sched.m_uid.Get());
		matchLine = CalFormatPropertyLine(uidName, uidVal, NULL);
		return veventBlock.find(matchLine, 0) != paf::string::npos;
	}

	return false;
}

/* 0x8102a2f4 */
static void CalFindPropertyValueSpan(const paf::string &icsText,
				     const paf::string &propName,
				     const size_t *startPos,
				     int32_t *outValPos,
				     size_t *outValLen)
{
	paf::string needle = kCrlf + propName;
	size_t searchPos = *startPos;

	paf::string dtStartName("DTSTART");
	if (sce_paf_strcmp(propName.c_str(), dtStartName.c_str()) == 0) {
		size_t veventPos = icsText.find("BEGIN:VEVENT", searchPos);
		searchPos = veventPos;
	}

	size_t found = icsText.find(needle.c_str(), searchPos);
	if (found == paf::string::npos) {
		*outValPos = -1;
		return;
	}

	size_t colonPos = icsText.find(kColon, found);
	size_t valStart = (colonPos != paf::string::npos)
		? (colonPos + kColon.size())
		: (kColon.size() - 1);

	size_t eolPos = icsText.find(kCrlf.c_str(), valStart);
	if (valStart <= eolPos)
		*outValLen = eolPos - valStart;
	*outValPos = static_cast<int32_t>(valStart);
}

/* 0x8102a640 */
static __attribute__((noinline)) void CalSplitIcsHeaderFooter(const paf::string &icsText,
				    paf::string &outHeader,
				    paf::string &outFooter)
{
	if (icsText.empty())
		return;

	int32_t beginValPos = 0;
	size_t beginValLen = 0;
	paf::string beginVEvent("BEGIN:VEVENT\r\n");
	size_t start0 = 0;
	CalFindPropertyValueSpan(icsText, beginVEvent, &start0, &beginValPos, &beginValLen);

	if (beginValPos != -1) {
		paf::string beginPrefix("BEGIN:");
		size_t headerLen = static_cast<size_t>(beginValPos) - beginPrefix.size();
		if (icsText.size() >= headerLen)
			outHeader = icsText.substr(0, headerLen);
	}

	int32_t nextEndPos = 0;
	int32_t lastEndPos = 0;
	size_t lastEndLen = 0;
	do {
		lastEndPos = nextEndPos;
		paf::string endVEvent("END:VEVENT\r\n");
		size_t curStart = static_cast<size_t>(lastEndPos);
		CalFindPropertyValueSpan(icsText, endVEvent, &curStart, &nextEndPos, &lastEndLen);
	} while (nextEndPos != -1);

	if (lastEndPos != -1) {
		size_t footerPos = static_cast<size_t>(lastEndPos) + lastEndLen + kCrlf.size();
		outFooter = icsText.substr(footerPos, icsText.size() - footerPos);
	}
}

/* 0x8102a7c2 */
static __attribute__((noinline)) IcsParamPair *CalExtractTzIdParam(const paf::string &icsText)
{
	int32_t valPos = -1;
	size_t valLen = 0;
	size_t start0 = 0;
	CalFindPropertyValueSpan(icsText, kIcalPropTzId, &start0, &valPos, &valLen);

	if (valPos != -1 && icsText.size() >= static_cast<size_t>(valPos) + valLen) {
		paf::string tzVal = icsText.substr(static_cast<size_t>(valPos), valLen);
		IcsParamPair *pair = new IcsParamPair();
		if (pair != NULL) {
			pair->key = kIcalPropTzId;
			pair->value = tzVal;
		}
		return pair;
	}

	return NULL;
}

/* 0x8102a86e */
static __attribute__((noinline)) void CalReplaceAllSubstr(const paf::string &src,
				const paf::string &from,
				const paf::string &to,
				paf::string &out)
{
	out = src;
	size_t pos = out.find(from, 0);
	while (pos != paf::string::npos) {
		out.replace(pos, from.size(), to);
		pos = out.find(from, pos + to.size());
	}
}

} /* anonymous namespace */

/* 0x8102310c */
bool IcsTimezone::FindRuleByType(int32_t type, IcsTimezoneRule &outRule) const
{
	paf::vector<IcsTimezoneRule> copy(rules);
	bool found = false;
	for (unsigned int i = 0; i < copy.size(); ++i) {
		if (copy[i].type == type) {
			outRule = copy[i];
			found = true;
		}
	}
	return found;
}

/* 0x810231f0 */
bool IcsTimezone::GetRuleAt(unsigned int index, IcsTimezoneRule &outRule) const
{
	if (index < rules.size()) {
		outRule = rules[index];
		return true;
	}
	return false;
}

/* 0x81023230 */
bool IcsParsedEvent::HasDtStart() const
{
	return !dtStart.empty();
}

/* 0x8102323a */
bool IcsParsedEvent::OverlapsTickRange(const paf::rtc::Tick &rangeStart,
				       const paf::rtc::Tick &rangeEnd) const
{
	paf::rtc::DateTime startDt, endDt;
	paf::string startCompact = CalStripTAndZ(dtStart);
	CalParseCompactDateTime(startCompact, startDt);
	paf::rtc::Tick startTick;
	paf::rtc::ConvertDateTimeToTick(&startDt, &startTick);

	paf::string endCompact = CalStripTAndZ(dtEnd);
	CalParseCompactDateTime(endCompact, endDt);
	paf::rtc::Tick endTick;
	paf::rtc::ConvertDateTimeToTick(&endDt, &endTick);

	if ((startTick <= rangeStart && endTick > rangeStart) ||
	    (startTick >= rangeStart && startTick < rangeEnd) ||
	    (endTick > rangeStart && endTick <= rangeEnd)) {
		return true;
	}

	return false;
}

/* 0x81023334 */
paf::string CalFormatDefaultEndDate(const IcsParsedEvent &event, const paf::string &startStr)
{
	(void)event;
	paf::string result("");

	if (startStr.size() > 8u) {
		result = startStr;
	} else {
		paf::rtc::DateTime rtcDt;
		sce_paf_memset(&rtcDt, 0, sizeof(rtcDt));

		int y = CalDateStrGetYear(startStr);
		int m = CalDateStrGetMonth(startStr);
		int d = CalDateStrGetDay(startStr);

		paf::datetime::DateTime baseDt(static_cast<uint16_t>(y),
					       static_cast<uint16_t>(m),
					       static_cast<uint16_t>(d),
					       0, 0, 0, 0);
		paf::datetime::DateTime oneDay(0, 0, 1, 0, 0, 0, 0);
		paf::datetime::DateTime nextDt = baseDt + oneDay;

		rtcDt.year = nextDt.m_year;
		rtcDt.month = nextDt.m_month;
		rtcDt.day = nextDt.m_day;
		result = CalFormatRtcDateTime(rtcDt, true);
	}

	return result;
}

/* 0x81023478 */
__attribute__((noinline)) bool CalFormatIcalLine(const paf::string &name, const paf::string &value, paf::string &outLine)
{
	outLine.clear();
	if (name.empty() || value.empty())
		return false;

	outLine.append(name);
	outLine.append(":");
	outLine.append(value);
	outLine.append("\r\n");
	return true;
}

/* 0x8102364c */
paf::string CalFormatTzComponent(const paf::string &compName, const paf::string &dtStart,
				 const paf::string &offsetFrom, const paf::string &offsetTo,
				 const paf::string &rrule)
{
	paf::string result("");
	paf::string line("");

	if (CalFormatIcalLine(paf::string("BEGIN"), compName, line))
		result.append(line);
	if (CalFormatIcalLine(paf::string("DTSTART"), dtStart, line))
		result.append(line);
	if (CalFormatIcalLine(paf::string("TZOFFSETFROM"), offsetFrom, line))
		result.append(line);
	if (CalFormatIcalLine(paf::string("TZOFFSETTO"), offsetTo, line))
		result.append(line);
	if (CalFormatIcalLine(paf::string("RRULE"), rrule, line))
		result.append(line);
	if (CalFormatIcalLine(paf::string("END"), compName, line))
		result.append(line);

	return result;
}

/* 0x81023afc */
paf::string CalBuildDstRRule(const CalRtcDstTransitionSpec &spec)
{
	struct icalrecurrencetype recur;
	icalrecurrencetype_clear(&recur);

	recur.freq = ICAL_YEARLY_RECURRENCE;
	recur.by_month[0] = static_cast<short>(spec.month);
	recur.by_month[1] = ICAL_RECURRENCE_ARRAY_MAX;

	if (spec.day != 0) {
		recur.by_month_day[0] = static_cast<short>(spec.day);
		recur.by_month_day[1] = ICAL_RECURRENCE_ARRAY_MAX;
	} else {
		int base = static_cast<int>(spec.dayOfWeek) + 9;
		short encoded = static_cast<short>(-base);
		if (spec.weekIndex != 0)
			encoded = static_cast<short>(base + 8 * (static_cast<int>(spec.weekIndex) - 1));
		recur.by_day[0] = encoded;
		recur.by_day[1] = ICAL_RECURRENCE_ARRAY_MAX;
	}

	const char *str = icalrecurrencetype_as_string(&recur);
	paf::string result;
	AssignCStr(result, str);
	return result;
}

/* 0x81023b9e */
paf::string CalGetTzDstRRule(int16_t tzIndex, int isDaylight)
{
	paf::string result("");
	CalRtcDstTransitionSpec startSpec, endSpec;

	if (CalGetTzDstTransitions(tzIndex, startSpec, endSpec)) {
		if (isDaylight == 0)
			result = CalBuildDstRRule(endSpec);
		else if (isDaylight == 1)
			result = CalBuildDstRRule(startSpec);
	}

	return result;
}

/* 0x81023c56 */
paf::string CalFormatUtcOffset(uint16_t hours, uint16_t minutes, bool isNegative)
{
	paf::string result("");
	paf::string hStr = CalFormatTwoDigits(hours);
	paf::string mStr = CalFormatTwoDigits(minutes);

	if (isNegative)
		result = paf::string("-") + hStr + mStr;
	else
		result = paf::string("+") + hStr + mStr;

	return result;
}

/* 0x81023fe2 */
int CalSerializeVTimezone(const CalendarSchedule &sched, paf::string &outVtz)
{
	outVtz.clear();
	int16_t tzIndex = sched.m_dtStart.m_tzIndex;

	CalendarTzOffsetEntry tzEntry;
	int ret = CalGetTzOffsetEntry(tzIndex, tzEntry);
	if (ret != 0)
		return ret;

	char idBuf[64];
	sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", tzEntry.tzId);
	outVtz.append(paf::string("BEGIN:VTIMEZONE\r\n") + kIcalPropTzId + ":" + idBuf + "\r\n");

	int baseOffSec = CalGetTzBaseOffsetSec(tzIndex);
	paf::string stdOffsetStr("");
	bool isStdNeg = false;
	int absStdSec = baseOffSec;
	if (baseOffSec < 0) {
		isStdNeg = true;
		absStdSec = -baseOffSec;
	}

	paf::rtc::Tick stdTick = 1000000LL * static_cast<int64_t>(absStdSec);
	paf::rtc::DateTime stdDt;
	if (paf::rtc::ConvertTickToDateTime(&stdTick, &stdDt, 0) == 0)
		stdOffsetStr = CalFormatUtcOffset(stdDt.hour, stdDt.minute, isStdNeg);

	int32_t dstOffSec = sched.GetStartTzOffset();
	if (dstOffSec == -1) {
		paf::string emptyRRule("");
		outVtz.append(CalFormatTzComponent(kIcalCompStandard, tzEntry.dtStart,
						   stdOffsetStr, stdOffsetStr, emptyRRule));
	} else {
		paf::string dstOffsetStr("");
		bool isDstNeg = false;
		int absDstSec = dstOffSec;
		if (dstOffSec < 0) {
			isDstNeg = true;
			absDstSec = -dstOffSec;
		}

		paf::rtc::Tick dstTick = 1000000LL * static_cast<int64_t>(absDstSec);
		paf::rtc::DateTime dstDt;
		if (paf::rtc::ConvertTickToDateTime(&dstTick, &dstDt, 0) == 0)
			dstOffsetStr = CalFormatUtcOffset(dstDt.hour, dstDt.minute, isDstNeg);

		paf::string stdRRule = CalGetTzDstRRule(tzIndex, 0);
		outVtz.append(CalFormatTzComponent(kIcalCompStandard, tzEntry.dtStart,
						   dstOffsetStr, stdOffsetStr, stdRRule));

		paf::string dstRRule = CalGetTzDstRRule(tzIndex, 1);
		outVtz.append(CalFormatTzComponent(kIcalCompDaylight, tzEntry.dtStart,
						   stdOffsetStr, dstOffsetStr, dstRRule));
	}

	outVtz.append("END:VTIMEZONE\r\n");
	return 0;
}

/* 0x8102482e */
void CalSerializeSceExtensions(const CalendarSchedule &sched, paf::string &outStr)
{
	paf::string line("");
	paf::string val;

	AssignCStr(val, sched.m_titleId.Get());
	if (CalFormatIcalLine(kIcalPropXSceTitleId, val, line))
		outStr.append(line);

	AssignCStr(val, sched.m_productId.Get());
	if (CalFormatIcalLine(kIcalPropXSceProductId, val, line))
		outStr.append(line);

	AssignCStr(val, sched.m_categoryId.Get());
	if (CalFormatIcalLine(kIcalPropXSceCategoryId, val, line))
		outStr.append(line);

	AssignCStr(val, sched.m_contentId.Get());
	if (CalFormatIcalLine(kIcalPropXSceContentId, val, line))
		outStr.append(line);
}

/* 0x81024b5e */
paf::string CalEscapeNewlines(const paf::string &src)
{
	paf::string lf("\n");
	paf::string escaped("\\n");
	paf::string result(src);

	size_t pos = result.find(lf, 0);
	while (pos != paf::string::npos) {
		result.replace(pos, lf.size(), escaped);
		pos = result.find(lf, pos + escaped.size());
	}

	return result;
}

/* 0x81024ce6 */
void CalSerializeAlarms(const CalendarSchedule &sched, paf::string &outStr)
{
	for (int i = 0; i < sched.GetAlarmCount(); ++i) {
		CalendarAlarm alarm;
		if (sched.GetAlarm(i, alarm)) {
			paf::string actionStr = alarm.GetActionString();
			paf::string escDesc = CalEscapeNewlines(alarm.m_description);
			outStr.append(paf::string("BEGIN:VALARM\r\nACTION:") + actionStr +
				      "\r\nDESCRIPTION:" + escDesc + "\r\n");

			if (!alarm.m_summary.empty())
				outStr.append(paf::string("SUMMARY:") + alarm.m_summary + "\r\n");

			if (!alarm.m_attendee.empty())
				outStr.append(paf::string("ATTENDEE:") + alarm.m_attendee + "\r\n");

			const char *durStr = icaldurationtype_as_ical_string(alarm.m_trigger.duration);
			paf::string trigVal;
			AssignCStr(trigVal, durStr);
			outStr.append(paf::string("TRIGGER:") + trigVal + "\r\nEND:VALARM\r\n");
		}
	}
}

/* 0x8102570c */
__attribute__((noinline)) paf::string CalConcatThree(const paf::string &a, const paf::string &b, const paf::string &c)
{
	paf::string result("");
	result.append(a);
	result.append(b);
	result.append(c);
	return result;
}

/* 0x81025878 */
void CalSerializeFriends(const CalendarSchedule &sched, paf::string &outStr)
{
	paf::vector<CalendarFriend> friends(sched.m_friends);
	for (unsigned int i = 0; i < friends.size(); ++i) {
		paf::string line(kIcalPropXSceAttendee);
		if (!friends[i].m_onlineId.empty()) {
			line.append(";");
			line.append(CalConcatThree(kIcalPropXOnlineId, paf::string("="),
						   friends[i].m_onlineId));
			line.append(":");
			line.append(friends[i].m_onlineId.substr(0, 1));
			line.append("\r\n");
			outStr.append(line);
		}
	}
}

/* 0x81025c14 */
paf::string CalFormatScheduleDateTime(const paf::string &compactStr, bool appendZ)
{
	paf::string result("");

	if (compactStr.size() == 8u) {
		result = compactStr.substr(0, 8);
	} else if (compactStr.size() >= 14u) {
		result = compactStr.substr(0, 8) + "T" + compactStr.substr(8, 6);
		if (appendZ)
			result.append("Z");
	}

	return result;
}

/* 0x81025ee0 */
void CalSerializeVEvent(const CalendarSchedule &sched, paf::string &outStr)
{
	SceDateTime now;
	sceRtcGetCurrentClockLocalTime(&now);
	paf::string dtStamp = CalFormatRtcToIcalUtc(reinterpret_cast<const paf::rtc::DateTime &>(now));

	CalendarTzOffsetEntry tzEntry;
	int tzRet = CalGetTzOffsetEntry(sched.m_dtStart.m_tzIndex, tzEntry);

	paf::string tzSuffix;
	bool appendZ = true;
	if (tzRet == 0) {
		char tzBuf[64];
		sce_paf_snprintf(tzBuf, sizeof(tzBuf), "%lld", tzEntry.tzId);
		tzSuffix = paf::string(";") + kIcalPropTzId + "=" + tzBuf;
		appendZ = false;
	}

	paf::string uidStr, summaryStr, locStr, descRaw, urlStr;
	AssignCStr(uidStr, sched.m_uid.Get());
	AssignCStr(summaryStr, sched.m_summary.Get());
	AssignCStr(locStr, sched.m_location.Get());
	AssignCStr(descRaw, sched.m_description.Get());
	AssignCStr(urlStr, sched.m_url.Get());

	char seqBuf[64];
	sce_paf_snprintf(seqBuf, sizeof(seqBuf), "%lld",
			 static_cast<int64_t>(sched.m_sequence));

	paf::string dtStartVal = CalFormatScheduleDateTime(sched.m_dtStart.m_str, appendZ);
	paf::string dtEndVal = CalFormatScheduleDateTime(sched.m_dtEnd.m_str, appendZ);
	paf::string descEsc = CalEscapeNewlines(descRaw);

	outStr = paf::string("BEGIN:VEVENT\r\n") + kIcalPropUid + ":" + uidStr + "\r\n" +
		 kIcalPropDtStamp + ":" + dtStamp + "\r\n" +
		 kIcalPropDtStart + tzSuffix + ":" + dtStartVal + "\r\n" +
		 kIcalPropDtEnd + tzSuffix + ":" + dtEndVal + "\r\n" +
		 kIcalPropSummary + ":" + summaryStr + "\r\n" +
		 kIcalPropLocation + ":" + locStr + "\r\n" +
		 kIcalPropSequence + ":" + paf::string(seqBuf) + "\r\n" +
		 kIcalPropDescription + ":" + descEsc + "\r\n" +
		 kIcalPropUrl + ":" + urlStr + "\r\n";

	if (sched.HasRecurrence()) {
		paf::string rruleStr;
		AssignCStr(rruleStr, sched.m_rrule.Get());
		outStr.append(kIcalPropRRule + ":" + rruleStr + "\r\n");

		CalendarStringList exdates(sched.m_exdates);
		for (unsigned int i = 0; i < exdates.m_list.size(); ++i)
			outStr.append(kIcalPropExDate + tzSuffix + ":" + exdates.m_list[i] + "\r\n");
	}

	paf::string friendsStr("");
	CalSerializeFriends(sched, friendsStr);
	outStr.append(friendsStr);

	paf::string alarmsStr("");
	CalSerializeAlarms(sched, alarmsStr);
	outStr.append(alarmsStr);

	paf::string extStr("");
	CalSerializeSceExtensions(sched, extStr);
	outStr.append(extStr);

	outStr.append("END:VEVENT\r\n");
}

/* 0x810277e4 */
void CalSerializeVCalendar(CalendarSchedule &sched, paf::string &outStr, bool wrapCalendar)
{
	SceDateTime now;
	sceRtcGetCurrentClockLocalTime(&now);

	paf::string uidStr;
	AssignCStr(uidStr, sched.m_uid.Get());
	if (uidStr.empty()) {
		paf::string newUid = CalFormatRtcToIcal(
			reinterpret_cast<const paf::rtc::DateTime &>(now), false);
		sched.m_uid.Set(newUid.c_str());
	}

	int16_t tzIndex = sched.m_dtStart.m_tzIndex;
	paf::string offsetStr;
	CalendarTzOffsetEntry tzEntry;
	int tzRet = CalGetTzOffsetEntry(tzIndex, tzEntry);
	if (tzRet == 0)
		offsetStr = CalFormatUtcOffset(tzEntry.hours, tzEntry.minutes, tzEntry.isNegative);

	if (tzRet != 0)
		return;

	paf::string veventStr;
	sched.NormalizeTimeZone(tzIndex);
	CalSerializeVEvent(sched, veventStr);

	paf::string swVer("");
	CalendarSystemInfo *sys = CalendarSystemInfo::Instance();
	if (sys != NULL)
		swVer = sys->GetSystemSwVersion();

	if (wrapCalendar) {
		outStr = paf::string("BEGIN:VCALENDAR\r\nPRODID:-//SCE Inc//PSVitaCalendar ") +
			 swVer + "//EN\r\nVERSION:2.0\r\n";
	} else {
		outStr = "";
	}

	paf::string vtzStr("");
	if (CalSerializeVTimezone(sched, vtzStr) == 0)
		outStr.append(vtzStr);

	outStr.append(veventStr);

	if (wrapCalendar)
		outStr.append("END:VCALENDAR\r\n");
}

/* 0x81028666 */
int CalConvertIcsEventToSchedule(const IcsParsedEvent &event, CalendarSchedule &outSchedule,
				 const uint16_t *calendarId, int16_t targetTz)
{
	paf::string rawStart(event.dtStart);
	paf::string rawEnd(event.dtEnd);

	bool isUtc = (rawStart.find("Z", 0) != paf::string::npos);

	paf::string startCompact = CalStripTAndZ(rawStart);
	paf::string endCompact = CalStripTAndZ(rawEnd);

	int32_t startStdOff = 0;
	int32_t endStdOff = 0;
	int32_t startDstOff = -1;
	int32_t endDstOff = -1;
	int16_t tzIndex = 124;

	if (isUtc) {
		tzIndex = -1;
	} else {
		paf::string tzid(event.timezone.tzid);
		if (!tzid.empty()) {
			int16_t resolvedTz = -1;
			if (CalLookupSpecialTzName(tzid, &resolvedTz)) {
				tzIndex = resolvedTz;
				int32_t dstOff = -1;
				paf::rtc::DateTime dtStart, dtEnd;
				CalParseCompactDateTime(startCompact, dtStart);
				if (CalGetTzOffsetForDate(tzIndex, dtStart, &dstOff))
					startDstOff = dstOff;
				CalParseCompactDateTime(endCompact, dtEnd);
				if (CalGetTzOffsetForDate(tzIndex, dtEnd, &dstOff))
					endDstOff = dstOff;
			} else if (CalMatchVTimezoneToSystemTz(event.timezone, &resolvedTz)) {
				tzIndex = resolvedTz;
				int32_t dstOff = -1;
				paf::rtc::DateTime dtStart, dtEnd;
				CalParseCompactDateTime(startCompact, dtStart);
				if (CalGetTzOffsetForDate(tzIndex, dtStart, &dstOff))
					startDstOff = dstOff;
				CalParseCompactDateTime(endCompact, dtEnd);
				if (CalGetTzOffsetForDate(tzIndex, dtEnd, &dstOff))
					endDstOff = dstOff;
			} else {
				CalResolveVTimezoneStdOffsets(event.timezone, startCompact, endCompact,
							      &startStdOff, &endStdOff);
				CalResolveVTimezoneDstOffsets(event.timezone, startCompact, endCompact,
							      &startDstOff, &endDstOff);
			}
		} else {
			tzIndex = -1;
		}
	}

	outSchedule.SetStartDateTime(startCompact, tzIndex, startDstOff, startStdOff);

	paf::string finalEnd("");
	if (!endCompact.empty())
		finalEnd = endCompact;
	else
		finalEnd = CalFormatDefaultEndDate(event, startCompact);

	outSchedule.SetEndDateTime(finalEnd, tzIndex, endDstOff, endStdOff);

	outSchedule.m_summary.Set(event.summary.c_str());
	outSchedule.m_description.Set(event.description.c_str());
	outSchedule.m_calendarId = *calendarId;
	outSchedule.m_location.Set(event.location.c_str());
	outSchedule.m_resourceName.Set(event.resourceName.c_str());
	outSchedule.m_etag.Set(event.etag.c_str());
	outSchedule.m_uid.Set(event.uid.c_str());
	outSchedule.m_sequence = static_cast<uint16_t>(sce_paf_atoi(event.sequence.c_str()));
	outSchedule.m_dtStamp = CalStripTAndZ(event.lastModified);
	outSchedule.m_url.Set(event.url.c_str());

	outSchedule.m_alarms.m_list = event.alarms.m_list;
	outSchedule.m_friends = event.friends;
	outSchedule.m_images = event.images;

	outSchedule.m_productId.Set(event.productId.c_str());
	outSchedule.m_categoryId.Set(event.categoryId.c_str());
	outSchedule.m_contentId.Set(event.contentId.c_str());
	outSchedule.m_titleId.Set(event.titleId.c_str());
	outSchedule.m_rrule.Set(event.rrule.c_str());

	paf::string recIdCompact = CalStripTAndZ(event.recurrenceId);
	outSchedule.SetRecurrenceId(recIdCompact, tzIndex, -1, 0);

	outSchedule.m_exdates.m_list = event.exdates.m_list;
	outSchedule.NormalizeTimeZone(targetTz);

	return 0;
}

/* 0x8102a96e */
void CalPatchIcsWithSchedules(
	const paf::string &origIcs,
	const paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > &schedules,
	paf::string &outIcs)
{
	CalReplaceAllSubstr(origIcs, paf::string("\n"), paf::string("\r\n"), outIcs);

	IcsParamPair *tzParam = CalExtractTzIdParam(outIcs);

	CalendarIcsParser tzParser(NULL);
	paf::vector<IcsTimezone> timezones;
	tzParser.ExtractVTimezones(outIcs.c_str(), timezones);

	int16_t matchedTz = -1;
	for (unsigned int i = 0; i < timezones.size(); ++i) {
		if (tzParam != NULL &&
		    sce_paf_strcmp(timezones[i].tzid.c_str(), tzParam->value.c_str()) == 0) {
			CalMatchVTimezoneToSystemTz(timezones[i], &matchedTz);
		}
	}

	paf::string header, footer;
	CalSplitIcsHeaderFooter(outIcs, header, footer);

	CalendarIcsParser evParser(NULL);
	paf::vector<paf::string, CalHeapAllocator<paf::string> > veventBlocks =
		evParser.ExtractVEventBlocks(outIcs.c_str());

	outIcs.clear();
	outIcs.append(header);

	for (unsigned int i = 0; i < veventBlocks.size(); ++i) {
		paf::string patchedBlock("");
		for (unsigned int j = 0; j < schedules.size(); ++j) {
			if (CalVEventMatchesSchedule(veventBlocks[i], tzParam, schedules[j])) {
				patchedBlock = CalPatchSingleVEvent(
					schedules[j], tzParam, matchedTz, veventBlocks[i]);
				break;
			}
		}
		outIcs.append(patchedBlock);
	}

	delete tzParam;
	outIcs.append(footer);
}

/* 0x8102adb4 */
paf::string CalMakeIcsFilename(const paf::string &uid)
{
	paf::string result("");
	if (!uid.empty() && sce_paf_strcmp(uid.c_str(), "") != 0)
		result = uid + kIcsExt;
	return result;
}

/* 0x8102aed2 */
paf::string CalMakeScheduleIcsFilename(const CalendarSchedule &sched)
{
	paf::string uid;
	AssignCStr(uid, sched.m_uid.Get());
	return CalMakeIcsFilename(uid);
}

/* 0x8102af3e */
paf::string CalMakeEventIcsFilename(const IcsParsedEvent &event)
{
	return CalMakeIcsFilename(event.uid);
}

/* 0x8102af4a */
unsigned int CalRRuleGetWeekIndex(const struct icalrecurrencetype &rrule, int16_t *outWeek)
{
	unsigned int week = (static_cast<unsigned int>(rrule.by_day[0] + 9) >> 3) - 1u;
	*outWeek = static_cast<int16_t>(week);
	return week;
}

/* 0x8102af58 */
int CalRRuleGetDayOfWeek(const struct icalrecurrencetype &rrule, int16_t *outDow)
{
	int d = rrule.by_day[0];
	if (d < 0)
		d = -d;
	int dow = (d - 9) & 7;
	*outDow = static_cast<int16_t>(dow);
	return dow;
}
