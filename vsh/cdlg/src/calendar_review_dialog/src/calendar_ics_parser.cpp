/*
 * CalendarIcsParser streaming VCALENDAR / VTIMEZONE / VEVENT parser
 * (0x8102c48c..0x81030c98).
 */
#include "calendar_core_types.h"
#include "cal_ical_const.h"
#include "cal_ical_limits.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <file/file.h>
#include <libical/icalset.h>

extern "C" {
int icaltriggertype_is_bad_trigger(struct icaltriggertype tr);
}

namespace paf {
template<>
inline __attribute__((noinline))
vector<string, CalHeapAllocator<string> >::vector(
	const vector<string, CalHeapAllocator<string> > &src)
	: alloc(src.alloc)
{
	count = 0;
	limit = 0;
	string *data = alloc.allocate(src.limit);
	ptr = data;
	if (data != NULL) {
		count = src.count;
		limit = src.limit;
		for (size_type i = 0; i < count; ++i)
			PAF_PLACEMENT_NEW_COPY(&ptr[i], string, src.ptr[i]);
	}
}

template<>
inline __attribute__((noinline))
vector<string, CalHeapAllocator<string> > &
vector<string, CalHeapAllocator<string> >::operator=(
	const vector<string, CalHeapAllocator<string> > &src)
{
	vector<string, CalHeapAllocator<string> >(src).swap(*this);
	return *this;
}

template vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> >::vector(
	const CalHeapAllocator<IcsParsedEvent> &);
}

namespace {

enum IcsParserBlockState {
	kIcsStateVCalendar = 1,
	kIcsStateVEvent    = 2,
	kIcsStateVTimezone = 3,
};

static const int32_t kCalErrReadLineEof = (-2146400704);	/* 0x80108640 */
static const int32_t kCalErrInvalidIcs  = (-2146400638);	/* 0x80108682 */

/* Line-clamping state across folded continuation lines (0x8116EC3C, 0x81141770, 0x81141774) */
static unsigned int s_curPropMaxChars = 0;
static unsigned int s_curPropWrittenChars = 0;
static bool s_inTrackedProp = false;

static inline void AssignCStr(paf::string &dst, const char *src)
{
	size_t len = 0;
	if (src != NULL)
		len = sce_paf_strlen(src);
	dst.assign(src, len);
}

static void AppendCStr(paf::string &dst, const char *src)
{
	paf::string tmp;
	AssignCStr(tmp, src);
	dst.append(tmp);
}

} /* anonymous namespace */

IcsParsedEvent::IcsParsedEvent()
	: summary(""),
	  uid(""),
	  description(""),
	  dtStart(""),
	  dtEnd(""),
	  location(""),
	  sequence(""),
	  lastModified(""),
	  url(""),
	  titleId(""),
	  productId(""),
	  categoryId(""),
	  contentId(""),
	  rrule(""),
	  recurrenceId(""),
	  resourceName(""),
	  etag("")
{
	timezone.tzid = "";
	alarms.Clear();
	friends.clear();
	images.clear();
	exdates.Clear();
}

IcsParsedEvent::~IcsParsedEvent()
{
}

/* 0x8102c48c */
bool CalendarIcsParser::PushUniqueState(paf::list<int32_t> &stack, int32_t state)
{
	paf::list<int32_t> copy(stack);
	while (copy.size() != 0) {
		if (copy.front() == state)
			return false;
		copy.pop_front();
	}
	stack.push_front(state);
	return true;
}

/* 0x8102c532 */
CalendarIcsParser::CalendarIcsParser(paf::memory::HeapAllocator *heap)
	: m_veventBlocks(CalHeapAllocator<paf::string>(heap)),
	  m_vtzBlocks(CalHeapAllocator<paf::string>(heap)),
	  m_curVtzBuf(),
	  m_curVeventBuf(),
	  m_curVeventOffset(0),
	  m_stateStack()
{
	m_veventBlocks.clear();
	m_vtzBlocks.clear();
	m_curVtzBuf.clear();
	m_curVeventBuf.clear();
}

/* 0x8102c674 / 0x8102c852 */
CalendarIcsParser::~CalendarIcsParser()
{
	m_veventBlocks.clear();
	m_vtzBlocks.clear();
	m_curVtzBuf.clear();
	m_curVeventBuf.clear();
	m_curVeventOffset = 0;
}

/* 0x8102c862 */
int CalendarIcsParser::AttachMatchingTimezone(IcsParsedEvent &event,
					      const paf::vector<IcsTimezone> &timezones)
{
	for (unsigned int i = 0; i < timezones.size(); ++i) {
		if (sce_paf_strcmp(event.timezone.tzid.c_str(), timezones[i].tzid.c_str()) == 0) {
			for (unsigned int j = 0; j < timezones[i].rules.size(); ++j) {
				IcsTimezoneRule rule;
				if (timezones[i].GetRuleAt(j, rule))
					event.timezone.rules.push_back(rule);
			}
			break;
		}
	}
	return 0;
}

/* 0x8102c920 */
paf::string CalendarIcsParser::FormatIcalTime(const struct icaltimetype &t)
{
	paf::string tSep("T");
	paf::string zSuffix("Z");
	paf::string result("");
	char buf[24];

	sce_paf_snprintf(buf, sizeof(buf), "%02d", t.year);
	result.append(buf);

	sce_paf_snprintf(buf, sizeof(buf), "%02d", t.month);
	result.append(buf);

	sce_paf_snprintf(buf, sizeof(buf), "%02d", t.day);
	result.append(buf);

	if (!t.is_date) {
		result.append(tSep);

		sce_paf_snprintf(buf, sizeof(buf), "%02d", t.hour);
		result.append(buf);

		sce_paf_snprintf(buf, sizeof(buf), "%02d", t.minute);
		result.append(buf);

		sce_paf_snprintf(buf, sizeof(buf), "%02d", t.second);
		result.append(buf);

		if (t.is_utc)
			result.append(zSuffix);
	}

	return result;
}

/* 0x8102ce5c */
void CalendarIcsParser::ParseIcalComponent(void *compPtr, IcsParsedEvent &outEvent)
{
	icalcomponent *comp = static_cast<icalcomponent *>(compPtr);
	icalcomponent_kind kind = icalcomponent_isa(comp);

	if (kind == ICAL_VALARM_COMPONENT) {
		CalendarAlarm alarm;
		AssignCStr(alarm.m_summary, icalcomponent_get_summary(comp));
		AssignCStr(alarm.m_description, icalcomponent_get_description(comp));

		icalproperty *trigProp = icalcomponent_get_first_property(comp, ICAL_TRIGGER_PROPERTY);
		if (trigProp != NULL) {
			struct icaltriggertype trig = icalproperty_get_trigger(trigProp);
			if (!icaltriggertype_is_null_trigger(trig))
				alarm.m_trigger = trig;
		}

		icalproperty *actProp = icalcomponent_get_first_property(comp, ICAL_ACTION_PROPERTY);
		if (actProp != NULL)
			alarm.m_action = static_cast<int32_t>(icalproperty_get_action(actProp));

		outEvent.alarms.Add(alarm);
		return;
	}

	if (kind != ICAL_VEVENT_COMPONENT)
		return;

	icalproperty *propSummary      = icalcomponent_get_first_property(comp, ICAL_SUMMARY_PROPERTY);
	icalproperty *propDtStart      = icalcomponent_get_first_property(comp, ICAL_DTSTART_PROPERTY);
	icalproperty *propDtEnd        = icalcomponent_get_first_property(comp, ICAL_DTEND_PROPERTY);
	icalproperty *propUid          = icalcomponent_get_first_property(comp, ICAL_UID_PROPERTY);
	icalproperty *propDesc         = icalcomponent_get_first_property(comp, ICAL_DESCRIPTION_PROPERTY);
	icalproperty *propLocation     = icalcomponent_get_first_property(comp, ICAL_LOCATION_PROPERTY);
	icalproperty *propSeq          = icalcomponent_get_first_property(comp, ICAL_SEQUENCE_PROPERTY);
	icalproperty *propLastMod      = icalcomponent_get_first_property(comp, ICAL_LASTMODIFIED_PROPERTY);
	icalproperty *propResources    = icalcomponent_get_first_property(comp, ICAL_RESOURCES_PROPERTY);
	icalproperty *propRRule        = icalcomponent_get_first_property(comp, ICAL_RRULE_PROPERTY);
	icalproperty *propRecurrenceId = icalcomponent_get_first_property(comp, ICAL_RECURRENCEID_PROPERTY);
	(void)icalcomponent_get_first_property(comp, ICAL_EXDATE_PROPERTY);
	icalproperty *propUrl          = icalcomponent_get_first_property(comp, ICAL_URL_PROPERTY);

	icalproperty *propImg1 = icallangbind_get_first_property(comp, kIcalPropXSceEventImageUrl1.c_str());
	icalproperty *propImg2 = icallangbind_get_first_property(comp, kIcalPropXSceEventImageUrl2.c_str());
	icalproperty *propImg3 = icallangbind_get_first_property(comp, kIcalPropXSceEventImageUrl3.c_str());
	icalproperty *propTitleId    = icallangbind_get_first_property(comp, kIcalPropXSceTitleId.c_str());
	icalproperty *propProductId  = icallangbind_get_first_property(comp, kIcalPropXSceProductId.c_str());
	icalproperty *propCategoryId = icallangbind_get_first_property(comp, kIcalPropXSceCategoryId.c_str());
	icalproperty *propContentId  = icallangbind_get_first_property(comp, kIcalPropXSceContentId.c_str());

	if (propSummary != NULL)
		AppendCStr(outEvent.summary, icalproperty_get_summary(propSummary));

	if (propDtStart != NULL) {
		AssignCStr(outEvent.timezone.tzid, icalproperty_get_parameter_as_string(propDtStart, "TZID"));
		struct icaltimetype dt = icalproperty_get_dtstart(propDtStart);
		outEvent.dtStart.append(FormatIcalTime(dt));
	}

	if (propDtEnd != NULL) {
		struct icaltimetype dt = icalproperty_get_dtend(propDtEnd);
		outEvent.dtEnd.append(FormatIcalTime(dt));
	}

	if (propUid != NULL)
		AppendCStr(outEvent.uid, icalproperty_get_uid(propUid));

	if (propDesc != NULL)
		AppendCStr(outEvent.description, icalproperty_get_description(propDesc));

	if (propLocation != NULL)
		AppendCStr(outEvent.location, icalproperty_get_location(propLocation));

	if (propSeq != NULL) {
		char seqBuf[64];
		int64_t seqVal = static_cast<int64_t>(icalproperty_get_sequence(propSeq));
		sce_paf_snprintf(seqBuf, sizeof(seqBuf), "%lld", seqVal);
		outEvent.sequence.append(seqBuf);
	}

	if (propLastMod != NULL) {
		struct icaltimetype dt = icalproperty_get_lastmodified(propLastMod);
		outEvent.lastModified.append(FormatIcalTime(dt));
	}

	if (propResources != NULL)
		AppendCStr(outEvent.etag, icalproperty_get_resources(propResources));

	if (propRRule != NULL) {
		struct icalrecurrencetype recur = icalproperty_get_rrule(propRRule);
		AppendCStr(outEvent.rrule, icalrecurrencetype_as_string(&recur));
	}

	if (propRecurrenceId != NULL) {
		struct icaltimetype dt = icalproperty_get_recurrenceid(propRecurrenceId);
		outEvent.recurrenceId.append(FormatIcalTime(dt));
	}

	for (icalproperty *exProp = icalcomponent_get_first_property(comp, ICAL_EXDATE_PROPERTY);
	     exProp != NULL;
	     exProp = icalcomponent_get_next_property(comp, ICAL_EXDATE_PROPERTY)) {
		struct icaltimetype dt = icalproperty_get_exdate(exProp);
		paf::string exStr = FormatIcalTime(dt);
		outEvent.exdates.Add(exStr);
	}

	if (propUrl != NULL)
		AppendCStr(outEvent.url, icalproperty_get_resources(propUrl));

	for (icalproperty *p = icallangbind_get_first_property(comp, kIcalPropXSceAttendee.c_str());
	     p != NULL;
	     p = icallangbind_get_next_property(comp, kIcalPropXSceAttendee.c_str())) {
		const char *val = icalproperty_get_x(p);
		const char *onlineId = icalproperty_get_parameter_as_string(
			p, kIcalPropXOnlineId.c_str());
		if (onlineId != NULL && val != NULL) {
			paf::string valStr(val);
			paf::string idStr(onlineId);
			CalendarFriend friendEntry;
			friendEntry.m_friendId = 0;
			friendEntry.m_onlineId = idStr;
			outEvent.friends.push_back(friendEntry);
		}
	}

	if (propImg1 != NULL || propImg2 != NULL || propImg3 != NULL) {
		if (propImg1 != NULL) {
			CalendarEventImage img;
			img.imageId = 1;
			img.index = 0;
			AssignCStr(img.url, icalproperty_get_x(propImg1));
			outEvent.images.push_back(img);
		}
		if (propImg2 != NULL) {
			CalendarEventImage img;
			img.imageId = 2;
			img.index = 0;
			AssignCStr(img.url, icalproperty_get_x(propImg2));
			outEvent.images.push_back(img);
		}
		if (propImg3 != NULL) {
			CalendarEventImage img;
			img.imageId = 3;
			img.index = 0;
			AssignCStr(img.url, icalproperty_get_x(propImg3));
			outEvent.images.push_back(img);
		}
	} else {
		for (icalproperty *p = icallangbind_get_first_property(comp, kIcalPropXSceEventImageUrl.c_str());
		     p != NULL;
		     p = icallangbind_get_next_property(comp, kIcalPropXSceEventImageUrl.c_str())) {
			const char *urlVal = icalproperty_get_x(p);
			const char *idParam = icalproperty_get_parameter_as_string(
				p, kIcalPropXId.c_str());
			if (idParam != NULL && urlVal != NULL) {
				CalendarEventImage img;
				img.imageId = static_cast<int64_t>(sce_paf_atoi(idParam));
				img.index = 0;
				AssignCStr(img.url, urlVal);
				outEvent.images.push_back(img);
			}
		}
	}

	if (propTitleId != NULL)
		AssignCStr(outEvent.titleId, icalproperty_get_x(propTitleId));
	if (propProductId != NULL)
		AppendCStr(outEvent.productId, icalproperty_get_x(propProductId));
	if (propCategoryId != NULL)
		AppendCStr(outEvent.categoryId, icalproperty_get_x(propCategoryId));
	if (propContentId != NULL)
		AppendCStr(outEvent.contentId, icalproperty_get_x(propContentId));
}

/* 0x8102e0f4 */
int CalendarIcsParser::ParseVTimezoneBlock(const paf::string &vtzText, IcsTimezone &outTz)
{
	SceIcalMutexLock lock;
	icalset *set = icalset_new(ICAL_STRING_SET, vtzText.c_str(), NULL);
	if (set == NULL) {
		sce_paf_printf_dummy();
		return -1;
	}

	icalcomponent *comp = icalset_get_first_component(set);
	if (comp != NULL && icalcomponent_isa(comp) == ICAL_VTIMEZONE_COMPONENT) {
		icalproperty *tzidProp = icalcomponent_get_first_property(comp, ICAL_TZID_PROPERTY);
		if (tzidProp != NULL)
			AssignCStr(outTz.tzid, icalproperty_get_tzid(tzidProp));

		for (icalcomponent *sub = icalcomponent_get_first_component(comp, ICAL_ANY_COMPONENT);
		     sub != NULL;
		     sub = icalcomponent_get_next_component(comp, ICAL_ANY_COMPONENT)) {
			IcsTimezoneRule rule;
			rule.type = 0;
			rule.tzOffsetTo = 0;

			icalcomponent_kind subKind = icalcomponent_isa(sub);
			if (subKind == ICAL_XSTANDARD_COMPONENT)
				rule.type = 0;
			else if (subKind == ICAL_XDAYLIGHT_COMPONENT)
				rule.type = 1;

			icalproperty *offProp = icalcomponent_get_first_property(sub, ICAL_TZOFFSETTO_PROPERTY);
			if (offProp != NULL)
				rule.tzOffsetTo = icalproperty_get_tzoffsetto(offProp);

			icalproperty *rruleProp = icalcomponent_get_first_property(sub, ICAL_RRULE_PROPERTY);
			if (rruleProp != NULL) {
				struct icalrecurrencetype recur = icalproperty_get_rrule(rruleProp);
				AssignCStr(rule.rrule, icalrecurrencetype_as_string(&recur));
			}

			outTz.rules.push_back(rule);
		}
	}

	icalset_free(set);
	icalmemory_free_ring();
	return 0;
}

/* 0x8102e282 */
int CalendarIcsParser::ParseAccumulatedBlocks(
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > &outEvents)
{
	int ret = 0;
	paf::vector<IcsTimezone> timezones;

	for (unsigned int i = 0; i < m_vtzBlocks.size(); ++i) {
		IcsTimezone tz;
		tz.tzid = "";
		ret = ParseVTimezoneBlock(m_vtzBlocks[i], tz);
		if (ret == 0)
			timezones.push_back(tz);
	}

	for (unsigned int i = 0; i < m_veventBlocks.size(); ++i) {
		IcsParsedEvent event;
		int blockRet = 0;

		{
			SceIcalMutexLock lock;
			icalset *set = icalset_new(ICAL_STRING_SET, m_veventBlocks[i].c_str(), NULL);
			if (set != NULL) {
				for (icalcomponent *comp = icalset_get_first_component(set);
				     comp != NULL;
				     comp = icalset_get_next_component(set)) {
					(void)icalcomponent_isa(comp);
					ParseIcalComponent(comp, event);
					for (icalcomponent *sub = icalcomponent_get_first_component(comp, ICAL_ANY_COMPONENT);
					     sub != NULL;
					     sub = icalcomponent_get_next_component(comp, ICAL_ANY_COMPONENT)) {
						ParseIcalComponent(sub, event);
					}
				}

				if (!event.HasDtStart())
					blockRet = kCalErrInvalidIcs;

				AttachMatchingTimezone(event, timezones);
				icalset_free(set);
				icalmemory_free_ring();
			} else {
				sce_paf_printf_dummy();
				blockRet = -1;
			}
		}

		ret = blockRet;
		if (blockRet == 0)
			outEvents.push_back(event);
	}

	m_veventBlocks.clear();
	return ret;
}

/* 0x8102e8e0 */
void CalendarIcsParser::AppendClampedEventLine(paf::string &dest, const paf::string &line)
{
	paf::string spaceStr(" ");
	paf::string colonStr(":");
	paf::string crlfStr("\r\n");

	if (sce_paf_strcmp(spaceStr.c_str(), line.substr(0, spaceStr.size()).c_str()) != 0) {
		for (int i = 0; i < 30; ++i) {
			paf::string prefix = line.substr(0, kIcalPropLengthLimits[i].name.size());
			if (sce_paf_strcmp(kIcalPropLengthLimits[i].name.c_str(), prefix.c_str()) == 0) {
				s_curPropMaxChars = kIcalPropLengthLimits[i].name.size() +
						    kIcalPropLengthLimits[i].maxLen +
						    colonStr.size() + crlfStr.size();
				paf::wstring wline;
				paf::common::Utf8ToUtf16(line, &wline, 0);
				s_curPropWrittenChars = wline.size();

				if (s_curPropWrittenChars < s_curPropMaxChars) {
					dest.append(line);
				} else {
					paf::wstring wfull;
					paf::common::Utf8ToUtf16(line, &wfull, 0);
					paf::wstring wclamped = wfull.substr(
						0, s_curPropMaxChars - crlfStr.size());
					paf::string clampedUtf8;
					paf::common::Utf16ToUtf8(wclamped, &clampedUtf8);
					dest.append(clampedUtf8);
					dest.append(crlfStr);
				}
				s_inTrackedProp = true;
				return;
			}
		}
	}

	if (!s_inTrackedProp) {
		s_inTrackedProp = false;
		s_curPropWrittenChars = 0;
		return;
	}

	if (sce_paf_strcmp(spaceStr.c_str(), line.substr(0, spaceStr.size()).c_str()) == 0) {
		if (s_curPropWrittenChars < s_curPropMaxChars) {
			paf::wstring wline;
			paf::common::Utf8ToUtf16(line, &wline, 0);
			if (s_curPropWrittenChars + wline.size() <= s_curPropMaxChars + 1u) {
				s_curPropMaxChars += spaceStr.size() + crlfStr.size();
				dest.append(line);
				s_curPropWrittenChars += wline.size();
			} else {
				++s_curPropMaxChars;
				unsigned int take = s_curPropMaxChars - s_curPropWrittenChars;
				paf::wstring wclamped = wline.substr(0, take);
				paf::string clampedUtf8;
				paf::common::Utf16ToUtf8(wclamped, &clampedUtf8);
				dest.append(clampedUtf8);
				dest.append(crlfStr);
				s_curPropWrittenChars += crlfStr.size() + take;
			}
		}
	} else {
		s_inTrackedProp = false;
		s_curPropWrittenChars = 0;
	}
}

/* 0x8102ee7a */
unsigned int CalendarIcsParser::ReadNextLine(const paf::string &buf, unsigned int pos,
					     paf::string &outLine, int *outErr, bool isEof)
{
	*outErr = 0;
	paf::string crlf("\r\n");
	paf::string cr("\r");
	paf::string lf("\n");

	unsigned int endPos = 0;
	size_t found = buf.find(crlf, pos);
	if (found != paf::string::npos) {
		endPos = found + crlf.size();
	} else {
		found = buf.find(cr, pos);
		if (found != paf::string::npos) {
			endPos = found + cr.size();
		} else {
			found = buf.find(lf, pos);
			if (found != paf::string::npos)
				endPos = found + lf.size();
		}
	}

	if (!isEof && endPos >= buf.size()) {
		*outErr = kCalErrReadLineEof;
		return 0;
	}

	if (endPos <= pos) {
		*outErr = kCalErrReadLineEof;
		return 0;
	}

	unsigned int len = endPos - pos;
	outLine = buf.substr(pos, len);
	return len;
}

/* 0x8102f112 */
unsigned int CalendarIcsParser::FeedBuffer(const paf::string &buf, bool isEof)
{
	unsigned int pos = 0;
	paf::string beginVCal("BEGIN:VCALENDAR");
	paf::string endVCal("END:VCALENDAR");
	paf::string beginVTz("BEGIN:VTIMEZONE");
	paf::string endVTz("END:VTIMEZONE");
	paf::string beginVEvent("BEGIN:VEVENT");
	paf::string endVEvent("END:VEVENT");

	while (pos < buf.size()) {
		paf::string line("");
		int lineErr = 0;
		pos += ReadNextLine(buf, pos, line, &lineErr, isEof);
		if (lineErr != 0)
			break;

		if (line.find(beginVEvent, 0) != paf::string::npos) {
			m_curVeventBuf.clear();
			m_curVeventBuf.append(line);
			PushUniqueState(m_stateStack, kIcsStateVEvent);
			if (pos >= line.size())
				m_curVeventOffset = static_cast<int32_t>(pos - line.size());
		} else if (line.find(endVEvent, 0) != paf::string::npos) {
			m_curVeventBuf.append(line);
			m_veventBlocks.push_back(m_curVeventBuf);
			m_curVeventBuf.clear();
			m_curVeventOffset = -1;
			if (m_stateStack.size() != 0)
				m_stateStack.pop_front();
		} else if (line.find(beginVTz, 0) != paf::string::npos) {
			m_curVtzBuf.clear();
			m_curVtzBuf.append(line);
			PushUniqueState(m_stateStack, kIcsStateVTimezone);
		} else if (line.find(endVTz, 0) != paf::string::npos) {
			m_curVtzBuf.append(line);
			m_vtzBlocks.push_back(m_curVtzBuf);
			if (m_stateStack.size() != 0)
				m_stateStack.pop_front();
		} else if (line.find(beginVCal, 0) != paf::string::npos) {
			PushUniqueState(m_stateStack, kIcsStateVCalendar);
		} else if (line.find(endVCal, 0) != paf::string::npos) {
			if (m_stateStack.size() != 0)
				m_stateStack.pop_front();
		} else if (m_stateStack.size() != 0) {
			int32_t topState = m_stateStack.front();
			if (topState == kIcsStateVEvent)
				AppendClampedEventLine(m_curVeventBuf, line);
			else if (topState == kIcsStateVTimezone)
				m_curVtzBuf.append(line);
		}
	}

	return pos;
}

/* 0x8102f870 */
int CalendarIcsParser::ParseString(
	const char *icsText,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > &outEvents)
{
	int ret = 0;
	paf::string buf;
	AssignCStr(buf, icsText);

	int consumed = static_cast<int>(FeedBuffer(buf, true));
	if (consumed >= 0)
		ret = ParseAccumulatedBlocks(outEvents);

	if (m_stateStack.size() != 0)
		ret = kCalErrInvalidIcs;

	return ret;
}

/* 0x8102f90a */
paf::vector<paf::string, CalHeapAllocator<paf::string> >
CalendarIcsParser::ExtractVEventBlocks(const char *icsText)
{
	paf::vector<paf::string, CalHeapAllocator<paf::string> > result;
	m_veventBlocks.clear();

	paf::string buf;
	AssignCStr(buf, icsText);

	int consumed = static_cast<int>(FeedBuffer(buf, true));
	if (consumed >= 0) {
		result = m_veventBlocks;
		m_veventBlocks.clear();
	}

	return result;
}

/* 0x8102fa4c */
int CalendarIcsParser::ExtractVTimezones(const char *icsText,
					 paf::vector<IcsTimezone> &outTimezones)
{
	m_veventBlocks.clear();

	paf::string buf;
	AssignCStr(buf, icsText);

	int consumed = static_cast<int>(FeedBuffer(buf, true));
	if (consumed >= 0) {
		for (unsigned int i = 0; i < m_vtzBlocks.size(); ++i) {
			IcsTimezone tz;
			tz.tzid = "";
			if (ParseVTimezoneBlock(m_vtzBlocks[i], tz) == 0)
				outTimezones.push_back(tz);
		}
	}

	return consumed;
}

/* 0x8102fbe6 */
int CalendarIcsParser::ParseFile(paf::File *file, IcsParseCallbackBase *callback)
{
	paf::string unusedBuf("");
	paf::string leftover("");

	while (true) {
		char *readBuf = new char[1024];
		sce_paf_memset(readBuf, 0, 1024);
		int bytesRead = file->Read(readBuf, 1023);

		paf::string chunk;
		AssignCStr(chunk, readBuf);
		delete[] readBuf;

		bool isEof = false;
		if (static_cast<unsigned int>(bytesRead) < 1023u) {
			isEof = true;
			chunk.append("\r\n");
		}

		int parseErr = 0;
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > events;

		chunk.insert(0, leftover.c_str(), leftover.size());
		leftover.clear();
		leftover = "";

		int consumed = static_cast<int>(FeedBuffer(chunk, isEof));
		if (consumed >= 0)
			parseErr = ParseAccumulatedBlocks(events);

		if (static_cast<unsigned int>(consumed) < chunk.size())
			leftover = chunk.substr(consumed, chunk.size() - consumed);

		if (events.size() != 0 && callback != NULL) {
			int cbRet = callback->OnParsed(parseErr, &events);
			if (cbRet != 0)
				return cbRet;
		}

		if (isEof)
			break;
	}

	if (m_stateStack.size() != 0)
		return kCalErrInvalidIcs;
	return 0;
}
