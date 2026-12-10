/*
 * ScheduleListVisualizer & ScheduleListVisualizerFactory
 * (0x81017c70..0x81018a66): FileList cell visualizer for calendar schedules.
 */
#include "calendar_review_dialog_plugin.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include <common/string_util.h>

namespace {

static const char kScheduleListVisualizerTypeName[] = "schedule_list_visualizer";
static const char kEmptyName[] = "";

static const uint32_t kHashTemplateScheduleItem = 0x863E7753u;
static const uint32_t kHashListItemSchedule     = 0xDAE61865u;
static const uint32_t kHashPlaneButton          = 0xD02A895Au;
static const uint32_t kHashButtonInnerPlane     = 0x028EB15Bu;
static const uint32_t kHashTextTitle            = 0x3CEF1DEFu;
static const uint32_t kHashTextTime             = 0x8BE8450Bu;
static const uint32_t kHashIconRepeat           = 0x8B0E0605u;
static const uint32_t kHashIconAlarm            = 0xAA0DFDC8u;
static const uint32_t kHashMsgAllDay            = 0x5E377477u;

static const paf::math::v4 kScheduleListItemSize(0.0f, 70.0f, 0.0f, 0.0f);
static const paf::wstring kTimeSeparator(L"   ");
static bool s_marginAdjusted = false;

template <typename T>
static inline T *FindTypedChild(paf::ui::Widget *parent, uint32_t hash, int32_t option)
{
	paf::ui::Widget *w = parent->FindChild(paf::IDParam(kEmptyName, hash), option);
	if (w != NULL && w->IsInherit(T::TypeName()))
		return static_cast<T *>(w);
	return NULL;
}

} /* anonymous namespace */

const char *ScheduleListVisualizer::TypeName()
{
	return kScheduleListVisualizerTypeName;
}

/* 0x81017c70 */
bool ScheduleListVisualizer::IsInherit(const char *type) const
{
	if (type == kScheduleListVisualizerTypeName)
		return true;
	return filelist::BasicVisualizer::IsInherit(type);
}

/* 0x81017c88 */
const char *ScheduleListVisualizer::GetTypeName() const
{
	return kScheduleListVisualizerTypeName;
}

/* 0x810dde5a (local cached list-item helper on BasicVisualizer) */
__attribute__((noinline)) void ScheduleListVisualizer::InitCachedListItem(uint32_t cacheKey, paf::ui::Widget *parent,
						const paf::IDParam &templateId,
						const paf::IDParam &itemId)
{
	paf::ui::ListItem *item = paf::ui::filelist::Manager::PopCacheItem(cacheKey, parent);
	if (item == NULL)
		item = CreateListItemWidget(parent, templateId, itemId);
	AttachListItemEvents(item);
}

/* 0x810dde8a (local cached list-item release helper) */
__attribute__((noinline)) void ScheduleListVisualizer::CacheListItem(uint32_t cacheKey)
{
	paf::ui::Widget *item = DetachListItem();
	if (item != NULL)
		paf::ui::filelist::Manager::PushCacheItem(
			cacheKey, static_cast<paf::ui::ListItem *>(item));
}

/* 0x810dd828 (local child event helper) */
void ScheduleListVisualizer::AddChildEventListener(const paf::IDParam &id, int32_t eventId,
						   paf::ui::HandlerCB cb, void *userdata)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *child = m_listItem->FindChild(id, 0);
	if (child != NULL)
		child->AddEventListener(eventId, new paf::ui::EventCBListener(cb, userdata), true);
}

/* 0x81017c94 */
ScheduleListVisualizer::ScheduleListVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
					       const paf::IDParam &templateId,
					       const paf::IDParam &itemId)
	: filelist::BasicVisualizer(parent, plugin, paf::IDParam(""), paf::IDParam("")),
	  m_bindCb(NULL),
	  m_bindArg(NULL),
	  m_segmentIndex(0),
	  m_cellIndex(0),
	  m_button(NULL)
{
	InitCachedListItem(reinterpret_cast<uint32_t>(kScheduleListVisualizerTypeName),
			   parent, templateId, itemId);

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		m_button = FindTypedChild<paf::ui::PlaneButton>(item, kHashPlaneButton, 2);
		if (m_button != NULL) {
			paf::ui::Widget *inner =
				m_button->FindChild(paf::IDParam(kEmptyName, kHashButtonInnerPlane), 2);
			if (inner != NULL)
				inner->m_hit_find_mode = 2;
		}
	}
}

ScheduleListVisualizer::~ScheduleListVisualizer()
{
}

/* 0x81017f86 */
void ScheduleListVisualizer::OnUpdate()
{
	if (m_bindCb != NULL)
		m_bindCb(this, m_bindArg);
}

void ScheduleListVisualizer::SetBindCallback(BindCallback cb, void *userdata)
{
	m_bindCb = cb;
	m_bindArg = userdata;
}

void ScheduleListVisualizer::SetPosition(int32_t segment, int32_t cell)
{
	m_segmentIndex = segment;
	m_cellIndex = cell;
}

/* 0x81017f96 */
ScheduleVisualizerPos ScheduleListVisualizer::GetPosition() const
{
	ScheduleVisualizerPos pos;
	pos.segment = m_segmentIndex;
	pos.cell = m_cellIndex;
	return pos;
}

/* 0x81017fa0 */
void ScheduleListVisualizer::AdjustTextMargin(paf::ui::Text *text, int lineKind)
{
	bool hasAttr = false;
	text->GetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(14), 0, hasAttr);
	if (!hasAttr)
		return;

	float fontSize = 1.0f;
	text->GetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(1), 0, fontSize);
	float lineHeight = 1.0f;
	text->GetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(16), 0, lineHeight);

	paf::ui::AdjustParam *param = text->GetHitRegion();
	if (lineKind == 0)
		param->m_bottom_margin -= (lineHeight - fontSize);
	else if (lineKind == 1)
		param->m_top_margin -= (lineHeight - fontSize);

	ScePafWidget_55D83675(text, param);
}

/* 0x8101804e */
paf::wstring ScheduleListVisualizer::FormatScheduleTime(const CalendarSchedule *schedule)
{
	paf::wstring result(L"");

	if (schedule->m_daySpan <= 1u) {
		if (schedule->m_allDay) {
			result = CalendarFormatDateStr(schedule->m_dtStart.m_str);
			result.append(kTimeSeparator);
			const wchar_t *allDay =
				m_plugin->GetString(paf::IDParam(kEmptyName, kHashMsgAllDay));
			if (allDay != NULL)
				result.append(allDay);
		} else {
			result = CalendarFormatDateStr(schedule->m_dtStart.m_str);
			result.append(kTimeSeparator);
			result.append(CalendarFormatTimeRange(m_plugin, schedule->m_dtStart.m_str,
							      schedule->m_dtEnd.m_str));
		}
	} else if (schedule->m_allDay) {
		paf::rtc::DateTime endDt;
		paf::rtc::DateTime adjDt;
		schedule->GetEndDateTime(endDt);
		CalendarAddDays(endDt, -1, adjDt);
		paf::string adjStr = CalFormatRtcDateTime(adjDt, false);

		result = CalendarFormatDateRange(m_plugin, schedule->m_dtStart.m_str, adjStr);
		result.append(kTimeSeparator);
		const wchar_t *allDay =
			m_plugin->GetString(paf::IDParam(kEmptyName, kHashMsgAllDay));
		if (allDay != NULL)
			result.append(allDay);
	} else {
		result = CalendarFormatDateTimeRange(m_plugin, schedule->m_dtStart.m_str,
						     schedule->m_dtEnd.m_str);
	}

	return result;
}

/* 0x810182fe */
void ScheduleListVisualizer::BindSchedule(const CalendarSchedule *schedule)
{
	(void)GetListItem();
	if (m_button == NULL)
		return;

	paf::ui::Text *titleText = FindTypedChild<paf::ui::Text>(m_button, kHashTextTitle, 2);
	if (titleText != NULL) {
		paf::string summaryUtf8(schedule->m_summary.Get());
		paf::wstring summaryUtf16;
		paf::common::Utf8ToUtf16(summaryUtf8, &summaryUtf16, 0);
		titleText->SetString(summaryUtf16);
	}

	paf::ui::Text *timeText = FindTypedChild<paf::ui::Text>(m_button, kHashTextTime, 2);
	if (timeText != NULL) {
		paf::wstring timeStr = FormatScheduleTime(schedule);
		timeText->SetString(timeStr);
	}

	paf::ui::Widget *repeatIcon =
		m_button->FindChild(paf::IDParam(kEmptyName, kHashIconRepeat), 2);
	if (repeatIcon != NULL) {
		if (schedule->GetRecurrenceFreq() == 7)
			repeatIcon->Hide(0.0f, 0.0f);
		else
			repeatIcon->Show(0xFF, NULL, NULL, 0.0f);
	}

	paf::ui::Widget *alarmIcon =
		m_button->FindChild(paf::IDParam(kEmptyName, kHashIconAlarm), 2);
	if (alarmIcon != NULL) {
		if (schedule->GetAlarmCount() != 0)
			alarmIcon->Show(0xFF, NULL, NULL, 0.0f);
		else
			alarmIcon->Hide(0.0f, 0.0f);
	}

	if (!s_marginAdjusted) {
		if (titleText != NULL)
			AdjustTextMargin(titleText, 0);
		if (timeText != NULL)
			AdjustTextMargin(timeText, 1);
		s_marginAdjusted = true;
	}
}

/* 0x810188be */
void ScheduleListVisualizer::Start()
{
	paf::ui::filelist::Visualizer::Start();
}

/* 0x810188c6 */
void ScheduleListVisualizer::Stop()
{
	CacheListItem(reinterpret_cast<uint32_t>(kScheduleListVisualizerTypeName));
	filelist::BasicVisualizer::Stop();
}

/* 0x810188de */
ScheduleListVisualizerFactory::ScheduleListVisualizerFactory(
	paf::Plugin *plugin, int32_t segmentIndex,
	ScheduleListVisualizer::BindCallback bindCb, void *bindArg)
	: m_plugin(plugin),
	  m_segmentIndex(segmentIndex),
	  m_bindCb(bindCb),
	  m_bindArg(bindArg)
{
}

ScheduleListVisualizerFactory::~ScheduleListVisualizerFactory()
{
}

/* 0x810188fa */
paf::intrusive_ptr<paf::ui::filelist::Visualizer>
ScheduleListVisualizerFactory::CreateVisualizer(paf::ui::Widget *parent, int index)
{
	paf::intrusive_ptr<ScheduleListVisualizer> vis(new ScheduleListVisualizer(
		parent, m_plugin,
		paf::IDParam(kEmptyName, kHashTemplateScheduleItem),
		paf::IDParam(kEmptyName, kHashListItemSchedule)));

	if (vis.get() == NULL)
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();

	if (vis->IsInherit(ScheduleListVisualizer::TypeName())) {
		vis->SetBindCallback(m_bindCb, m_bindArg);
		vis->SetPosition(m_segmentIndex, index);
		vis->OnUpdate();
	}

	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

/* 0x81018a54 */
paf::math::v4 ScheduleListVisualizerFactory::GetItemSize()
{
	return kScheduleListItemSize;
}
