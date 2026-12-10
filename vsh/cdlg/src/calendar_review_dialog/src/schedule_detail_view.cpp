/*
 * ScheduleDetailView (0x8100a860..0x8101062a): scrollable event detail view
 * with 10 variable-height cells, action buttons, clickable auto-detected links,
 * and asynchronous attendee avatar loading.
 */
#include "calendar_review_dialog_plugin.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include <common/string_util.h>
#include <common/char_encoding.h>
#include <framework.h>
#include <widget/core/environment.h>
#include <widget/w_list_item.h>
#include <std/stdio.h>

namespace {

static const char kEmptyName[] = "";

static const uint32_t kHashTemplateDetailView     = 0x05385293u;
static const uint32_t kHashRootDetailView         = 0x60B44A30u;
static const uint32_t kHashTemplateListView       = 0x8B9F2623u;
static const uint32_t kHashListView               = 0xE3F67895u;
static const uint32_t kHashTemplateListItem       = 0xF5EF605Eu;
static const uint32_t kHashListItem               = 0x23289C21u;
static const uint32_t kHashTemplateDivider        = 0x656264E6u;
static const uint32_t kHashDividerPlane           = 0xD135EE78u;
static const uint32_t kHashTemplateHeader         = 0x3261DBD3u;
static const uint32_t kHashTemplateDateTime       = 0xC4E65552u;
static const uint32_t kHashTemplateShortLabel     = 0x556526CCu;
static const uint32_t kHashTemplateLongLabel      = 0xBCF03778u;
static const uint32_t kHashTemplateTwoCol         = 0x2A1F404Cu;
static const uint32_t kHashTemplateMultiline      = 0x06ECB87Au;
static const uint32_t kHashTemplateFriends        = 0xFFD7CD2Bu;
static const uint32_t kHashTemplateFriendRow      = 0x883109B7u;

static const uint32_t kHashTextTitle              = 0x3CEF1DEFu;
static const uint32_t kHashTextTime               = 0x8BE8450Bu;
static const uint32_t kHashIconRepeat             = 0x8B0E0605u;
static const uint32_t kHashIconAlarm              = 0xAA0DFDC8u;
static const uint32_t kHashTextLabel              = 0x885F970Cu;
static const uint32_t kHashTextValue              = 0x736FDC90u;
static const uint32_t kHashTextDate               = 0xED7C3EEBu;
static const uint32_t kHashTextClock              = 0x04C12399u;
static const uint32_t kHashFriendsContainer       = 0xF2D3B92Bu;
static const uint32_t kHashFriendRowRoot          = 0xF74E9B94u;
static const uint32_t kHashFriendOnlineId         = 0xDB0D1008u;
static const uint32_t kHashFriendAvatarIcon       = 0x70FFA5B4u;

static const uint32_t kHashActionContainer        = 0x1AE8F88Eu;
static const uint32_t kHashActionIcon             = 0xC50DC14Du;
static const uint32_t kHashActionButton           = 0x0DFD69FCu;
static const uint32_t kHashTexStore               = 0xFA0889E5u;
static const uint32_t kHashTexExternal            = 0xB378B38Au;

static const uint32_t kHashMsgAllDay              = 0x5E377477u;
static const uint32_t kHashMsgStart               = 0x40D2B66Cu;
static const uint32_t kHashMsgEnd                 = 0x2764544Du;
static const uint32_t kHashMsgRecurrence          = 0x1EB983BEu;
static const uint32_t kHashMsgAlarm               = 0xBA6188D7u;
static const uint32_t kHashMsgLocation            = 0xB378861Du;
static const uint32_t kHashMsgDescription         = 0xDDF56E78u;
static const uint32_t kHashMsgUrl                 = 0xA7CB4422u;
static const uint32_t kHashMsgStore               = 0x444B9D9Fu;
static const uint32_t kHashMsgFriends             = 0x44660CECu;

static const uint32_t kHashMsgNone                = 0x3D5E5125u;
static const uint32_t kHashMsgUnsupported         = 0x20F16CB2u;
static const uint32_t kHashMsgAlarm1Day           = 0x28436275u;
static const uint32_t kHashMsgAlarm1Hour          = 0xC604C908u;
static const uint32_t kHashMsgAlarmMinutesFmt     = 0xD01913CFu;
static const uint32_t kHashMsgRepeatDaily         = 0xA3BBDC11u;
static const uint32_t kHashMsgRepeatWeekly        = 0x5381B1C0u;
static const uint32_t kHashMsgRepeatMonthly       = 0x3C57293Du;
static const uint32_t kHashMsgRepeatYearly        = 0x3C76701Du;

static const int32_t kEventTextSizeChanged        = 0x00100004;
static const int32_t kAvatarJobSlotCount          = 16;
static const int64_t kAvatarMaxSizeBytes          = 10240LL;
static const float kDetailCellWidth               = 740.0f;

static bool s_headerMarginAdjusted = false;

template <typename T>
static inline T *FindTypedChild(paf::ui::Widget *parent, uint32_t hash, int32_t option)
{
	paf::ui::Widget *w = parent->FindChild(paf::IDParam(kEmptyName, hash), option);
	if (w != NULL && w->IsInherit(T::TypeName()))
		return static_cast<T *>(w);
	return NULL;
}

static inline paf::wstring GetPluginWideString(paf::Plugin *plugin, uint32_t hash)
{
	const wchar_t *s = plugin->GetString(paf::IDParam(kEmptyName, hash));
	return paf::wstring(s != NULL ? s : L"");
}

static inline float EstimateTextCellHeight(size_t byteLen)
{
	if (byteLen < 50u)
		return 70.0f;
	if (byteLen < 100u)
		return 140.0f;
	if (byteLen < 150u)
		return 210.0f;
	if (byteLen < 200u)
		return 280.0f;
	return 544.0f;
}

class DetailListItemFactory : public paf::ui::listview::ItemFactory {
public:
	explicit DetailListItemFactory(ScheduleDetailView *owner)
		: m_owner(owner)
	{
	}

	virtual ~DetailListItemFactory()
	{
	}

	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		return m_owner->CreateDetailListItem(param.m_parent, param.m_list_view,
						     param.m_cell);
	}

	virtual void Start(StartParam &param)
	{
		(void)param;
		CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
		if (model != NULL)
			model->GetSchedule(model->GetSelectedScheduleIndex());
	}

	ScheduleDetailView *m_owner;
};

} /* anonymous namespace */

/* 0x8100a860 */
ScheduleDetailView::ScheduleDetailView(paf::Plugin *plugin)
	: CalendarViewBase(plugin),
	  m_avatarJobSlots(),
	  m_cellHeights(),
	  m_avatarCache(),
	  m_fontScale(1.0f)
{
	m_avatarJobSlots.Grow(kAvatarJobSlotCount);
	m_avatarJobSlots.SetRemovedFunction(&ScheduleDetailView::AvatarJobRemovedCB, this);
}

/* 0x8100a8ec */
void ScheduleDetailView::CancelAvatarJobs()
{
	m_avatarJobSlots.CancelAll();
	CalendarReviewModelManager *mgr = CalendarReviewModelManager::Instance();
	if (mgr != NULL) {
		AvatarModel *avatarModel = mgr->GetAvatarModel();
		if (avatarModel != NULL)
			avatarModel->Abort();
	}
}

/* 0x8100a90c / 0x8100a990 */
ScheduleDetailView::~ScheduleDetailView()
{
	m_cellHeights.clear();
	m_avatarCache.clear();
	CancelAvatarJobs();
}

/* 0x8100a9a0 */
int ScheduleDetailView::Create(paf::ui::Widget *parent)
{
	return OpenTemplate(parent,
			    paf::IDParam(kEmptyName, kHashTemplateDetailView),
			    paf::IDParam(kEmptyName, kHashRootDetailView));
}

/* 0x8100aa7c */
int ScheduleDetailView::Destroy()
{
	m_cellHeights.clear();
	m_avatarCache.clear();
	CancelAvatarJobs();
	return CloseTemplate();
}

/* 0x8100aab4 */
paf::ui::ListView *ScheduleDetailView::CreateListView(paf::ui::Widget *parent)
{
	paf::ui::ListView *listView = FindTypedChild<paf::ui::ListView>(parent, kHashListView, 2);
	if (listView == NULL) {
		m_plugin->TemplateOpen(parent,
				       paf::IDParam(kEmptyName, kHashTemplateListView),
				       paf::Plugin::TemplateOpenParam());
		listView = static_cast<paf::ui::ListView *>(
			parent->FindChild(paf::IDParam(kEmptyName, kHashListView), 2));
	}

	listView->BlockSync();
	listView->BlockUpdateViewPort();
	listView->Clear();
	listView->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
	listView->SetVerticalBarMargin(paf::math::v4(12.0f, 20.0f, 9.0f, 9.0f));
	listView->m_clip_children = true;
	listView->SetItemFactory(new DetailListItemFactory(this));
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);

	paf::math::v2 axisPad(0.0f, 84.0f);
	listView->ScePafWidget_5B94F2B4(axisPad, NULL);
	listView->InsertCell(0, 0, 10);

	listView->UnblockUpdateViewPort();
	listView->UnblockSync();
	listView->EnableFocusEvent(false);
	listView->m_sync_enabled = false;
	ScePafWidget_929C3278(listView);
	listView->m_pre_dispatch = false;
	listView->EnableOverScroll(true);

	return listView;
}

/* 0x8100adf8 */
void ScheduleDetailView::CalcInitialCellHeights()
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL)
		return;

	const CalendarSchedule *sched = model->GetSelectedSchedule();
	if (sched == NULL)
		return;

	paf::string location(sched->m_location.Get());
	m_cellHeights[5] = EstimateTextCellHeight(location.size());

	paf::string description(sched->m_description.Get());
	m_cellHeights[6] = EstimateTextCellHeight(description.size());

	m_cellHeights[9] = static_cast<float>(static_cast<unsigned int>(sched->GetFriendCount())) * 48.0f;
}

/* 0x8100afc2 */
int ScheduleDetailView::Update()
{
	paf::ui::Widget *root = m_root;
	m_cellHeights.clear();
	m_avatarCache.clear();
	CancelAvatarJobs();

	if (root != NULL) {
		CalcInitialCellHeights();
		CreateListView(root);
	}
	return 0;
}

/* 0x8100b008 */
void ScheduleDetailView::ApplyCellSize(paf::ui::ListView *listView, paf::ui::Widget *item,
				       int cellIndex)
{
	float height = 0.0f;
	switch (cellIndex) {
	case 0:
		height = m_fontScale * 74.0f;
		break;
	case 1:
	case 2:
	case 3:
	case 4:
		height = m_fontScale * 40.0f;
		break;
	case 5:
	case 6:
	case 9:
		height = m_cellHeights[cellIndex];
		break;
	case 7:
	case 8:
		height = 70.0f;
		break;
	default:
		height = 0.0f;
		break;
	}

	paf::math::v4 size(kDetailCellWidth, height, 0.0f, 0.0f);
	listView->SetCellSize(0, cellIndex, size);
	item->SetSize(size, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
}

/* 0x8100b12c */
void ScheduleDetailView::AppendDivider(paf::ui::Widget *item)
{
	m_plugin->TemplateOpen(item,
			       paf::IDParam(kEmptyName, kHashTemplateDivider),
			       paf::Plugin::TemplateOpenParam());
	paf::ui::Widget *line = item->FindChild(paf::IDParam(kEmptyName, kHashDividerPlane), 2);
	if (line != NULL) {
		paf::math::v4 size(kDetailCellWidth, 3.0f, 0.0f, 0.0f);
		line->SetSize(size, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8100b25c */
void ScheduleDetailView::BuildFriendsSection(paf::ui::Widget *item, const paf::wstring &label,
					     const CalendarSchedule *schedule)
{
	m_plugin->TemplateOpen(item,
			       paf::IDParam(kEmptyName, kHashTemplateFriends),
			       paf::Plugin::TemplateOpenParam());

	paf::ui::Text *labelText = FindTypedChild<paf::ui::Text>(item, kHashTextLabel, 0);
	if (labelText != NULL)
		labelText->SetString(label);

	paf::ui::Widget *container =
		item->FindChild(paf::IDParam(kEmptyName, kHashFriendsContainer), 0);
	if (container == NULL)
		return;

	for (unsigned int i = 0; i < static_cast<unsigned int>(schedule->GetFriendCount()); ++i) {
		m_plugin->TemplateOpen(container,
				       paf::IDParam(kEmptyName, kHashTemplateFriendRow),
				       paf::Plugin::TemplateOpenParam());
		paf::ui::Widget *row =
			container->FindChild(paf::IDParam(kEmptyName, kHashFriendRowRoot), 0);
		if (row == NULL)
			continue;

		char numBuf[64];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", static_cast<long long>(i));
		paf::string rowName("friend");
		rowName += numBuf;
		row->m_name = paf::IDParam(rowName);

		CalendarFriend attendee;
		schedule->GetFriend(static_cast<int>(i), attendee);

		paf::ui::Text *nameText =
			FindTypedChild<paf::ui::Text>(row, kHashFriendOnlineId, 0);
		if (nameText != NULL) {
			paf::wstring wideId;
			paf::common::Utf8ToUtf16(attendee.m_onlineId, &wideId, 0);
			nameText->SetString(wideId);
		}

		paf::string onlineId(attendee.m_onlineId);
		paf::map<paf::string, paf::intrusive_ptr<paf::graph::Surface> >::iterator it =
			m_avatarCache.find(onlineId);
		if (it == m_avatarCache.end()) {
			paf::string emptyUrl;
			GetAvatarImageJob *job = new GetAvatarImageJob(
				m_plugin, emptyUrl, 64, 64, kAvatarMaxSizeBytes,
				paf::intrusive_ptr<paf::graph::Surface>());
			job->m_onlineId = onlineId;
			job->m_attendeeIndex = static_cast<int32_t>(i);

			paf::common::SharedPtr<paf::job::JobItem> jobPtr(job);
			for (uint32_t slot = 0; slot < static_cast<uint32_t>(kAvatarJobSlotCount);
			     ++slot) {
				if (!m_avatarJobSlots.Contains(slot)) {
					m_avatarJobSlots.Enqueue(slot,
								 paf::job::JobQueue::default_queue,
								 jobPtr);
					break;
				}
			}
		} else {
			paf::ui::Widget *avatarIcon =
				row->FindChild(paf::IDParam(kEmptyName, kHashFriendAvatarIcon), 0);
			if (avatarIcon != NULL)
				avatarIcon->SetTexture(it->second);
		}
	}
}

/* 0x8100b91c */
bool ScheduleDetailView::PopulateFriendsCell(paf::ui::ListView *listView, paf::ui::Widget *item,
					     int cellIndex, const CalendarSchedule *schedule)
{
	(void)listView;
	(void)cellIndex;
	if (schedule->GetFriendCount() == 0)
		return false;

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgFriends);
	BuildFriendsSection(item, label, schedule);
	AppendDivider(item);
	return true;
}

/* 0x8100ba1c */
void ScheduleDetailView::BuildMultilineSection(paf::ui::ListView *listView, paf::ui::Widget *item,
					       const paf::wstring &label,
					       const paf::wstring &body,
					       bool dynamicHeight, bool detectLinks)
{
	m_plugin->TemplateOpen(item,
			       paf::IDParam(kEmptyName, kHashTemplateMultiline),
			       paf::Plugin::TemplateOpenParam());

	paf::ui::Text *text = FindTypedChild<paf::ui::Text>(item, kHashTextValue, 0);
	if (text == NULL)
		return;

	paf::wstring combined = label + L"\n" + body;
	if (dynamicHeight) {
		text->AddEventListener(
			kEventTextSizeChanged,
			new paf::ui::EventCBListener(&ScheduleDetailView::TextSizeChangedCB, this),
			false);
		text->Hide(0.0f, 0.0f);

		paf::math::v4 size = *text->GetSize(0);
		size.set_y(m_cellHeights[6]);
		text->SetSize(size, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	text->SetString(combined);
	text->SetStyleAttribute(paf::graph::TextStyleAttribute_Bold,
				0, label.size(), true);
	ScePafWidget_DA5F91F8(static_cast<paf::ui::TextBox *>(text),
			      reinterpret_cast<paf::ui::ScrollView *>(listView));

	if (detectLinks) {
		text->m_auto_link_detect |= 2;
		ScePafWidget_00253246(text, 255);
		text->AddEventListener(
			paf::ui::Text::CB_TEXT_LINK,
			new paf::ui::EventCBListener(&ScheduleDetailView::TextLinkPressCB, this),
			true);
	}
}

/* 0x8100be5c */
bool ScheduleDetailView::PopulateDescriptionCell(paf::ui::ListView *listView,
						 paf::ui::Widget *item,
						 const CalendarSchedule *schedule)
{
	paf::string descCheck(schedule->m_description.Get());
	if (descCheck.size() == 0)
		return false;

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgDescription);
	paf::string descUtf8(schedule->m_description.Get());
	paf::wstring descUtf16;
	paf::common::Utf8ToUtf16(descUtf8, &descUtf16, 0);

	BuildMultilineSection(listView, item, label, descUtf16, true, true);
	AppendDivider(item);
	return true;
}

/* 0x8100c01c */
paf::ui::ListView *ScheduleDetailView::FindListView()
{
	if (m_root == NULL)
		return NULL;
	return FindTypedChild<paf::ui::ListView>(m_root, kHashListView, 2);
}

/* 0x8100c19a */
void ScheduleDetailView::SetupActionButton(paf::ui::Widget *item, int actionKind)
{
	if (item == NULL)
		return;

	paf::ui::Widget *container =
		item->FindChild(paf::IDParam(kEmptyName, kHashActionContainer), 0);
	if (container == NULL)
		return;

	paf::ui::Widget *icon =
		container->FindChild(paf::IDParam(kEmptyName, kHashActionIcon), 2);
	if (icon == NULL)
		return;

	paf::ui::Widget *button =
		icon->FindChild(paf::IDParam(kEmptyName, kHashActionButton), 2);
	if (button == NULL)
		return;

	if (actionKind == 0) {
		icon->m_name.SetID("button_store");
		button->m_name.SetID("button_store");
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(kEmptyName, kHashTexStore));
		icon->SetTexture(tex);
	} else if (actionKind == 1) {
		icon->m_name.SetID("button_browser");
		button->m_name.SetID("button_browser");
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(kEmptyName, kHashTexExternal));
		icon->SetTexture(tex);
	} else if (actionKind == 2) {
		icon->m_name.SetID("button_map");
		button->m_name.SetID("button_map");
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(kEmptyName, kHashTexExternal));
		icon->SetTexture(tex);
	}

	AttachDecideHandler(button);

	paf::ui::Environment *env = paf::Framework::Instance()->GetEnvironmentInstance();
	paf::ui::Widget *focused = (env != NULL) ? env->m_focus_widget : NULL;
	paf::ui::ListView *listView = FindListView();
	if (listView != NULL && (focused == NULL || listView->FindChild(focused, 0) == NULL))
		button->SetFocus(NULL);
}

/* 0x8100c6fa */
void ScheduleDetailView::BuildTwoColumnSection(paf::ui::Widget *item, const paf::wstring &label,
					       const paf::wstring &value, bool dynamicHeight,
					       bool singleLine)
{
	m_plugin->TemplateOpen(item,
			       paf::IDParam(kEmptyName, kHashTemplateTwoCol),
			       paf::Plugin::TemplateOpenParam());

	paf::ui::Text *labelText = FindTypedChild<paf::ui::Text>(item, kHashTextLabel, 0);
	paf::ui::Text *valueText = FindTypedChild<paf::ui::Text>(item, kHashTextValue, 0);
	if (valueText == NULL || labelText == NULL)
		return;

	if (dynamicHeight) {
		valueText->AddEventListener(
			kEventTextSizeChanged,
			new paf::ui::EventCBListener(&ScheduleDetailView::TextSizeChangedCB, this),
			false);
	}

	if (!dynamicHeight || singleLine) {
		valueText->SetLayoutAttribute(static_cast<paf::graph::TextLayoutAttribute>(13),
					      false);
		valueText->SetLayoutAttribute(static_cast<paf::graph::TextLayoutAttribute>(15),
					      true);
	}

	valueText->SetString(value);
	labelText->SetString(label);

	bool hasAttr = false;
	valueText->GetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(14), 0, hasAttr);
	if (hasAttr) {
		paf::math::v2 maxSize(400.0f, 0.0f);
		labelText->SetLayoutAttribute(static_cast<paf::graph::TextLayoutAttribute>(8),
					      maxSize);
	}
}

/* 0x8100cb14 */
bool ScheduleDetailView::PopulateStoreCell(paf::ui::Widget *item,
					   const CalendarSchedule *schedule)
{
	paf::string productId(schedule->m_productId.Get());
	bool hasStore = (productId.size() != 0);
	if (!hasStore) {
		paf::string categoryId(schedule->m_categoryId.Get());
		hasStore = (categoryId.size() != 0);
	}
	if (!hasStore)
		return false;

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgStore);
	paf::string spaceUtf8(" ");
	paf::wstring spaceUtf16;
	paf::common::Utf8ToUtf16(spaceUtf8, &spaceUtf16, 0);

	BuildTwoColumnSection(item, label, spaceUtf16, true, true);
	AppendDivider(item);
	SetupActionButton(item, 0);
	return true;
}

/* 0x8100cd32 */
bool ScheduleDetailView::PopulateUrlCell(paf::ui::Widget *item, const CalendarSchedule *schedule)
{
	paf::string urlCheck(schedule->m_url.Get());
	if (urlCheck.size() == 0)
		return false;

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgUrl);
	paf::string urlUtf8(schedule->m_url.Get());
	paf::wstring urlUtf16;
	paf::common::Utf8ToUtf16(urlUtf8, &urlUtf16, 0);

	BuildTwoColumnSection(item, label, urlUtf16, true, true);
	AppendDivider(item);
	SetupActionButton(item, 1);
	return true;
}

/* 0x8100cefa */
bool ScheduleDetailView::PopulateLocationCell(paf::ui::ListView *listView, paf::ui::Widget *item,
					      const CalendarSchedule *schedule)
{
	(void)listView;
	paf::string locCheck(schedule->m_location.Get());
	if (locCheck.size() == 0)
		return false;

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgLocation);
	paf::string locUtf8(schedule->m_location.Get());
	paf::wstring locUtf16;
	paf::common::Utf8ToUtf16(locUtf8, &locUtf16, 0);

	BuildTwoColumnSection(item, label, locUtf16, true, false);
	AppendDivider(item);
	SetupActionButton(item, 2);
	return true;
}

/* 0x8100d0c6 */
paf::wstring ScheduleDetailView::FormatAlarmText(const CalendarSchedule *schedule)
{
	CalendarAlarmList alarms;
	alarms.m_list = schedule->m_alarms.m_list;

	if (alarms.GetCount() == 0)
		return GetPluginWideString(m_plugin, kHashMsgNone);

	if (alarms.GetCount() > 1)
		return GetPluginWideString(m_plugin, kHashMsgUnsupported);

	CalendarAlarm alarm;
	alarms.GetAt(0, alarm);

	if (alarm.m_trigger.duration.weeks != 0 || alarm.m_trigger.duration.seconds != 0)
		return GetPluginWideString(m_plugin, kHashMsgUnsupported);

	if (alarm.m_trigger.duration.days > 1 || alarm.m_trigger.duration.hours > 1)
		return GetPluginWideString(m_plugin, kHashMsgUnsupported);

	if (alarm.m_trigger.duration.days == 1 && alarm.m_trigger.duration.hours == 0 &&
	    alarm.m_trigger.duration.minutes == 0)
		return GetPluginWideString(m_plugin, kHashMsgAlarm1Day);

	if (alarm.m_trigger.duration.days == 0 && alarm.m_trigger.duration.hours == 1 &&
	    alarm.m_trigger.duration.minutes == 0)
		return GetPluginWideString(m_plugin, kHashMsgAlarm1Hour);

	if (alarm.m_trigger.duration.days == 0 && alarm.m_trigger.duration.hours == 0 &&
	    alarm.m_trigger.duration.minutes == 0) {
		const wchar_t *fmt =
			m_plugin->GetString(paf::IDParam(kEmptyName, kHashMsgAlarmMinutesFmt));
		return MsgDialogFormat(fmt, L"0");
	}

	if (alarm.m_trigger.duration.days == 0 && alarm.m_trigger.duration.hours == 0) {
		const wchar_t *fmt =
			m_plugin->GetString(paf::IDParam(kEmptyName, kHashMsgAlarmMinutesFmt));
		switch (alarm.m_trigger.duration.minutes) {
		case 5:
			return MsgDialogFormat(fmt, L"5");
		case 10:
			return MsgDialogFormat(fmt, L"10");
		case 15:
			return MsgDialogFormat(fmt, L"15");
		case 30:
			return MsgDialogFormat(fmt, L"30");
		default:
			break;
		}
	}

	return GetPluginWideString(m_plugin, kHashMsgUnsupported);
}

/* 0x8100db9e */
void ScheduleDetailView::BuildSimpleLabelSection(paf::ui::ListView *listView,
						 paf::ui::Widget *item,
						 const paf::wstring &label,
						 const paf::wstring &value,
						 bool dynamicHeight, bool useShortTemplate)
{
	uint32_t tmplHash = useShortTemplate ? kHashTemplateShortLabel : kHashTemplateLongLabel;
	m_plugin->TemplateOpen(item, paf::IDParam(kEmptyName, tmplHash),
			       paf::Plugin::TemplateOpenParam());

	paf::ui::Text *labelText = FindTypedChild<paf::ui::Text>(item, kHashTextLabel, 0);
	paf::ui::Text *valueText = FindTypedChild<paf::ui::Text>(item, kHashTextValue, 0);
	if (valueText == NULL || labelText == NULL)
		return;

	if (dynamicHeight) {
		valueText->AddEventListener(
			kEventTextSizeChanged,
			new paf::ui::EventCBListener(&ScheduleDetailView::TextSizeChangedCB, this),
			false);
		valueText->Hide(0.0f, 0.0f);

		paf::math::v4 size = *valueText->GetSize(0);
		size.set_y(m_cellHeights[5]);
		valueText->SetSize(size, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	valueText->SetString(value);
	labelText->SetString(label);
	ScePafWidget_DA5F91F8(static_cast<paf::ui::TextBox *>(valueText),
			      reinterpret_cast<paf::ui::ScrollView *>(listView));
}

/* 0x8100e07e */
bool ScheduleDetailView::PopulateAlarmCell(paf::ui::ListView *listView, paf::ui::Widget *item,
					   const CalendarSchedule *schedule)
{
	if (schedule->GetAlarmCount() == 0)
		return false;

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgAlarm);
	paf::wstring value = FormatAlarmText(schedule);
	BuildSimpleLabelSection(listView, item, label, value, false, true);
	return true;
}

/* 0x8100e198 */
paf::wstring ScheduleDetailView::FormatRecurrenceText(const CalendarSchedule *schedule)
{
	if (schedule->GetRecurrenceFreq() == 7)
		return GetPluginWideString(m_plugin, kHashMsgNone);

	if (!schedule->IsSupportedRecurrence())
		return GetPluginWideString(m_plugin, kHashMsgUnsupported);

	switch (schedule->GetRecurrenceFreq()) {
	case 3:
		return GetPluginWideString(m_plugin, kHashMsgRepeatDaily);
	case 4:
		return GetPluginWideString(m_plugin, kHashMsgRepeatWeekly);
	case 5:
		return GetPluginWideString(m_plugin, kHashMsgRepeatMonthly);
	case 6:
		return GetPluginWideString(m_plugin, kHashMsgRepeatYearly);
	default:
		return GetPluginWideString(m_plugin, kHashMsgNone);
	}
}

/* 0x8100e55e */
bool ScheduleDetailView::PopulateRecurrenceCell(paf::ui::ListView *listView,
						paf::ui::Widget *item,
						const CalendarSchedule *schedule)
{
	if (schedule->GetRecurrenceFreq() == 7)
		return false;

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgRecurrence);
	paf::wstring value = FormatRecurrenceText(schedule);
	BuildSimpleLabelSection(listView, item, label, value, false, true);
	return true;
}

/* 0x8100e678 */
void ScheduleDetailView::BuildDateTimeSection(paf::ui::Widget *item, const paf::wstring &label,
					      const paf::wstring &dateText,
					      const paf::wstring &timeText)
{
	m_plugin->TemplateOpen(item,
			       paf::IDParam(kEmptyName, kHashTemplateDateTime),
			       paf::Plugin::TemplateOpenParam());

	paf::ui::Text *labelWidget = FindTypedChild<paf::ui::Text>(item, kHashTextLabel, 0);
	paf::ui::Text *dateWidget = FindTypedChild<paf::ui::Text>(item, kHashTextDate, 0);
	paf::ui::Text *timeWidget = FindTypedChild<paf::ui::Text>(item, kHashTextClock, 0);
	if (dateWidget != NULL && timeWidget != NULL && labelWidget != NULL) {
		dateWidget->SetString(dateText);
		timeWidget->SetString(timeText);
		labelWidget->SetString(label);
	}
}

/* 0x8100eb26 */
bool ScheduleDetailView::PopulateEndCell(paf::ui::Widget *item, const CalendarSchedule *schedule)
{
	paf::wstring dateStr(L"");
	paf::wstring timeStr(L"");
	paf::rtc::DateTime endDt;
	schedule->GetEndDateTime(endDt);

	if (schedule->m_allDay) {
		paf::rtc::DateTime adjDt;
		CalendarAddDays(endDt, -1, adjDt);
		dateStr.append(CalendarFormatRtcDate(adjDt));
		timeStr.clear();
	} else {
		dateStr.append(CalendarFormatRtcDate(endDt));
		timeStr = CalendarFormatRtcTime(endDt);
	}

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgEnd);
	BuildDateTimeSection(item, label, dateStr, timeStr);
	return true;
}

/* 0x8100ed24 */
bool ScheduleDetailView::PopulateStartCell(paf::ui::Widget *item,
					   const CalendarSchedule *schedule)
{
	paf::wstring dateStr(L"");
	paf::wstring timeStr(L"");
	paf::rtc::DateTime startDt;
	schedule->GetStartDateTime(startDt);

	dateStr = CalendarFormatRtcDate(startDt);
	if (schedule->m_allDay)
		timeStr = GetPluginWideString(m_plugin, kHashMsgAllDay);
	else
		timeStr = CalendarFormatRtcTime(startDt);

	paf::wstring label = GetPluginWideString(m_plugin, kHashMsgStart);
	BuildDateTimeSection(item, label, dateStr, timeStr);
	return true;
}

/* 0x8100ef5a */
void ScheduleDetailView::AdjustTitleTextMargin(paf::ui::Text *text, int lineKind)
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
		param->m_bottom_margin += (lineHeight - fontSize);
	else if (lineKind == 1)
		param->m_top_margin += (lineHeight - fontSize);

	ScePafWidget_55D83675(text, param);
}

/* 0x8100f00a */
paf::wstring ScheduleDetailView::FormatHeaderTimeText(const CalendarSchedule *schedule)
{
	if (schedule->m_allDay)
		return GetPluginWideString(m_plugin, kHashMsgAllDay);
	return CalendarFormatTimeRange(m_plugin, schedule->m_dtStart.m_str,
				       schedule->m_dtEnd.m_str);
}

/* 0x8100f108 */
bool ScheduleDetailView::PopulateHeaderCell(paf::ui::Widget *item,
					    const CalendarSchedule *schedule)
{
	m_plugin->TemplateOpen(item,
			       paf::IDParam(kEmptyName, kHashTemplateHeader),
			       paf::Plugin::TemplateOpenParam());

	paf::ui::Text *titleText = FindTypedChild<paf::ui::Text>(item, kHashTextTitle, 2);
	if (titleText != NULL) {
		paf::string summaryUtf8(schedule->m_summary.Get());
		paf::wstring summaryUtf16;
		paf::common::Utf8ToUtf16(summaryUtf8, &summaryUtf16, 0);
		titleText->SetString(summaryUtf16);
	}

	paf::ui::Text *timeText = FindTypedChild<paf::ui::Text>(item, kHashTextTime, 2);
	if (timeText != NULL) {
		paf::wstring timeStr = FormatHeaderTimeText(schedule);
		timeText->SetString(timeStr);
	}

	paf::ui::Widget *repeatIcon =
		item->FindChild(paf::IDParam(kEmptyName, kHashIconRepeat), 2);
	if (repeatIcon != NULL) {
		if (schedule->GetRecurrenceFreq() == 7)
			repeatIcon->Hide(0.0f, 0.0f);
		else
			repeatIcon->Show(0xFF, NULL, NULL, 0.0f);
	}

	paf::ui::Widget *alarmIcon =
		item->FindChild(paf::IDParam(kEmptyName, kHashIconAlarm), 2);
	if (alarmIcon != NULL) {
		if (schedule->GetAlarmCount() != 0)
			alarmIcon->Show(0xFF, NULL, NULL, 0.0f);
		else
			alarmIcon->Hide(0.0f, 0.0f);
	}

	if (titleText != NULL) {
		float scale = 1.0f;
		bool hasAttr = false;
		titleText->GetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(14),
					     0, hasAttr);
		if (hasAttr) {
			float fontSize = 1.0f;
			titleText->GetStyleAttribute(
				static_cast<paf::graph::TextStyleAttribute>(1), 0, fontSize);
			float lineHeight = 1.0f;
			titleText->GetStyleAttribute(
				static_cast<paf::graph::TextStyleAttribute>(16), 0, lineHeight);
			scale = lineHeight / fontSize;
		}
		m_fontScale = scale;
	}

	if (!s_headerMarginAdjusted) {
		if (titleText != NULL)
			AdjustTitleTextMargin(titleText, 0);
		if (timeText != NULL)
			AdjustTitleTextMargin(timeText, 1);
		s_headerMarginAdjusted = true;
	}

	return true;
}

/* 0x8100f754 */
void ScheduleDetailView::PopulateCell(paf::ui::ListView *listView, paf::ui::Widget *item,
				      int cellIndex, const CalendarSchedule *schedule)
{
	bool visible = false;
	switch (cellIndex) {
	case 0:
		visible = PopulateHeaderCell(item, schedule);
		break;
	case 1:
		visible = PopulateStartCell(item, schedule);
		break;
	case 2:
		visible = PopulateEndCell(item, schedule);
		break;
	case 3:
		visible = PopulateRecurrenceCell(listView, item, schedule);
		break;
	case 4:
		visible = PopulateAlarmCell(listView, item, schedule);
		break;
	case 5:
		visible = PopulateLocationCell(listView, item, schedule);
		break;
	case 6:
		visible = PopulateDescriptionCell(listView, item, schedule);
		break;
	case 7:
		visible = PopulateUrlCell(item, schedule);
		break;
	case 8:
		visible = PopulateStoreCell(item, schedule);
		break;
	case 9:
		visible = PopulateFriendsCell(listView, item, cellIndex, schedule);
		break;
	default:
		visible = false;
		break;
	}

	if (visible) {
		ApplyCellSize(listView, item, cellIndex);
	} else {
		paf::math::v4 collapsed(kDetailCellWidth, 0.0f, 0.0f, 0.0f);
		listView->SetCellSize(0, cellIndex, collapsed);
		item->SetSize(collapsed, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8100f870 */
paf::ui::ListItem *ScheduleDetailView::CreateDetailListItem(paf::ui::Widget *parent,
							    paf::ui::ListView *listView,
							    int cellIndex)
{
	m_plugin->TemplateOpen(parent,
			       paf::IDParam(kEmptyName, kHashTemplateListItem),
			       paf::Plugin::TemplateOpenParam());

	paf::ui::ListItem *item = FindTypedChild<paf::ui::ListItem>(parent, kHashListItem, 2);
	if (item != NULL) {
		item->m_name.SetID("");
		CalendarReviewModel *model =
			CalendarReviewModelManager::Instance()->GetReviewModel();
		if (model != NULL) {
			const CalendarSchedule *sched = model->GetSelectedSchedule();
			if (sched != NULL)
				PopulateCell(listView, item, cellIndex, sched);
		}
	} else {
		item = new paf::ui::ListItem(parent, NULL);
		item->m_name.SetID("");
	}

	return item;
}

/* 0x8100fb5a */
void ScheduleDetailView::OnTextSizeChanged(int32_t type, paf::ui::Handler *self)
{
	(void)type;
	if (self == NULL)
		return;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	if (!widget->IsInherit(paf::ui::Text::TypeName()))
		return;

	paf::ui::Text *text = static_cast<paf::ui::Text *>(widget);
	paf::wstring str;
	text->GetString(str);

	if ((text->m_auto_link_detect & 2) != 0)
		text->SetFocus(NULL);

	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(text);
	if (item == NULL)
		return;

	paf::math::v4 itemSize = *item->GetSize(0);
	if (str.size() != 0) {
		text->Show(0xff, new paf::Timer(300.0f), NULL, 0.0f);
		float textHeight = text->GetSize(0)->extract_y();
		itemSize.set_y(textHeight >= 70.0f ? textHeight : 70.0f);
	} else {
		itemSize.set_y(0.0f);
	}

	item->SetSize(itemSize, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	paf::ui::ListView *listView = item->GetListView();
	if (listView != NULL) {
		int32_t seg = item->GetSegmentIndex();
		int32_t cell = item->GetCellIndex();
		listView->SetCellSize(seg, cell, itemSize);

		if ((listView->m_event_enable & 0x400) == 0 &&
		    listView->GetMovableDirection(false) != 0) {
			listView->EnableFocusEvent(true);
			ScePafWidget_00AA6519(listView);
			listView->m_sync_enabled = false;
			listView->m_pre_dispatch = true;
		}
	}

	m_cellHeights[item->GetCellIndex()] = itemSize.extract_y();
}

/* 0x8100fdc0 */
void ScheduleDetailView::TextSizeChangedCB(int32_t type, paf::ui::Handler *self,
					   paf::ui::Event *e, void *userdata)
{
	(void)e;
	if (userdata != NULL)
		static_cast<ScheduleDetailView *>(userdata)->OnTextSizeChanged(type, self);
}

/* 0x8100fdd4 */
void ScheduleDetailView::OnAvatarJobRemoved(uint32_t slotIndex,
					    paf::common::SharedPtr<paf::job::JobItem> item)
{
	if (slotIndex >= static_cast<uint32_t>(kAvatarJobSlotCount))
		return;

	GetAvatarImageJob *job = static_cast<GetAvatarImageJob *>(item.get());
	if (job == NULL || job->m_avatarResult != 0)
		return;

	paf::ui::ListView *listView = FindListView();
	if (listView == NULL)
		return;

	paf::intrusive_ptr<paf::graph::Surface> surf = job->GetSurface();
	if (surf.get() == NULL)
		return;

	if (m_avatarCache.find(job->m_onlineId) == m_avatarCache.end())
		m_avatarCache.insert(paf::pair<paf::string, paf::intrusive_ptr<paf::graph::Surface> >(
			job->m_onlineId, surf));

	paf::ui::ListItem *friendsItem = listView->GetListItem(0, 9);
	if (friendsItem == NULL)
		return;

	char numBuf[64];
	sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld",
			 static_cast<long long>(job->m_attendeeIndex));
	paf::string rowName("friend");
	rowName += numBuf;

	paf::ui::Widget *row = friendsItem->FindChild(paf::IDParam(rowName.c_str()), 0);
	if (row == NULL)
		return;

	paf::ui::Widget *avatarIcon =
		row->FindChild(paf::IDParam(kEmptyName, kHashFriendAvatarIcon), 0);
	if (avatarIcon != NULL)
		avatarIcon->SetTexture(job->GetSurface());
}

/* 0x810100f2 */
void ScheduleDetailView::AvatarJobRemovedCB(uint32_t slotIndex,
					    paf::common::SharedPtr<paf::job::JobItem> item,
					    void *userdata)
{
	if (userdata != NULL)
		static_cast<ScheduleDetailView *>(userdata)->OnAvatarJobRemoved(slotIndex, item);
}

/* 0x81010196 */
void ScheduleDetailView::OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)type;
	(void)e;
	if (self == NULL)
		return;

	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL)
		return;

	const CalendarSchedule *sched = model->GetSelectedSchedule();
	if (sched == NULL)
		return;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	const char *name = widget->m_name.m_id.c_str();

	if (sce_paf_strcmp(name, "button_store") == 0) {
		paf::string productId(sched->m_productId.Get());
		if (productId.size() != 0) {
			paf::string arg(sched->m_productId.Get());
			Notify(CALREV_DETAIL_STORE_PRODUCT, &arg);
		} else {
			paf::string categoryId(sched->m_categoryId.Get());
			if (categoryId.size() != 0) {
				paf::string arg(sched->m_categoryId.Get());
				Notify(CALREV_DETAIL_STORE_CATEGORY, &arg);
			}
		}
	} else if (sce_paf_strcmp(name, "button_browser") == 0) {
		paf::string arg(sched->m_url.Get());
		Notify(CALREV_DETAIL_LAUNCH_URI, &arg);
	} else if (sce_paf_strcmp(name, "button_map") == 0) {
		paf::string arg(sched->m_location.Get());
		Notify(CALREV_DETAIL_LAUNCH_MAP, &arg);
	}
}

/* 0x81010492 */
void ScheduleDetailView::TextLinkPressCB(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *e, void *userdata)
{
	static_cast<ScheduleDetailView *>(userdata)->OnTextLinkPress(type, self, e);
}

/* 0x810104ac */
void ScheduleDetailView::OnTextLinkPress(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)type;
	if (self == NULL || e == NULL)
		return;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	if (!widget->IsInherit(paf::ui::Text::TypeName()))
		return;

	paf::ui::Text *text = static_cast<paf::ui::Text *>(widget);
	paf::wstring fullText;
	text->GetString(fullText);

	uint32_t index = static_cast<uint32_t>(e->m_data[0]);
	uint32_t len = static_cast<uint32_t>(e->m_data[1]);
	if (fullText.size() < index + len)
		return;

	paf::wstring linkWstr = fullText.substr(index, len);
	paf::common::String convStr(linkWstr);
	paf::string utf8 = convStr.GetString();

	int32_t linkKind = e->m_data[2];
	if (linkKind == paf::ui::Text::LINK_FOUND_URL) {
		paf::string arg(utf8.c_str());
		Notify(CALREV_DETAIL_LAUNCH_URI, &arg);
	} else if (linkKind == paf::ui::Text::LINK_FOUND_MAIL) {
		paf::string arg(utf8.c_str());
		Notify(CALREV_DETAIL_LAUNCH_MAILTO, &arg);
	}
}
