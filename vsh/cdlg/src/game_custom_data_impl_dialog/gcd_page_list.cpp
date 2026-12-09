/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DataListPage (0x81009290..0x8100c658, pageId=3, res=0x05029453) - received
 * Game Custom Data items list view.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <timer/timer.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_button.h>
#include <widget/w_plane_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId          = 0x05029453u;
static const SceUInt32 kRootPlaneId        = 0x5915AABBu;
static const SceUInt32 kListBodyTemplateId = 0xF2157D33u;
static const SceUInt32 kListViewId         = 0xE68633CEu;
static const SceUInt32 kFooterTemplateId   = 0x6CCBF889u;
static const SceUInt32 kFooterPlaneId      = 0xC76C8002u;
static const SceUInt32 kFooterPartsTmplId  = 0x2CF91E93u;
static const SceUInt32 kBackBtnId          = 0x7CEDD8B1u;
static const SceUInt32 kBusyShowTextId     = 0x7F3D2562u;
static const SceUInt32 kRefreshBtnId       = 0xC3494A0Du;
static const SceUInt32 kSpinnerPlaneId     = 0xB2FEE7F2u;
static const SceUInt32 kUpdatedTimeTextId  = 0x5B86E01Au;
static const SceUInt32 kBusyHideTextId     = 0xAD24A0DDu;
static const SceUInt32 kStrListLoadError   = 0x5514BA2Du;

static const SceUInt32 kItemTemplateId     = 0x3209A5D8u;
static const SceUInt32 kItemRootId         = 0xE3A93F91u;
static const SceUInt32 kItemButtonId       = 0x73F5917Au;
static const SceUInt32 kItemSenderTextId   = 0x6A651ADDu;
static const SceUInt32 kItemDateTextId     = 0x8845B4B2u;
static const SceUInt32 kItemAvatarPlaneId  = 0x5A6A405Cu;
static const SceUInt32 kItemBalloonPlaneId = 0xC0A711E0u;
static const SceUInt32 kItemBadgePlaneId   = 0xBE483F79u;
static const SceUInt32 kItemPs4BadgeId     = 0xC35130ECu;
static const SceUInt32 kItemVitaBadgeId    = 0x8056142Du;

static const SceUInt32 kTexBalloonSelf     = 0x91661F69u;
static const SceUInt32 kTexBalloonOther    = 0x580EB100u;
static const SceUInt32 kTexBadgeActive     = 0x1080888Fu;
static const SceUInt32 kTexBadgeDisabled   = 0x6539FFC4u;

} /* anonymous namespace */

DataListPage::DataListPage()
	: m_listView(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_updatedTimeText(NULL)
{
	m_stateFlags |= 2u;
}

DataListPage::~DataListPage()
{
}

void DataListPage::RefreshItemBadges()
{
	if (m_listView == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	int32_t genNum = m_listView->GetGeneratedNum();
	for (int32_t i = 0; i < genNum; ++i) {
		paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
		if (pos.m_segment != 1)
			continue;
		paf::ui::ListItem *listItem = m_listView->GetListItem(pos.m_segment, pos.m_cell);
		if (listItem == NULL)
			continue;

		SceSize cellIdx = static_cast<SceSize>(listItem->GetCellIndex());
		if (cellIdx >= m_items.size())
			continue;

		IntrusivePtr<GcdItemEntry> entry = m_items[cellIdx];
		if (entry.Get() == NULL)
			continue;

		paf::ui::Plane *badge =
			GCD_FIND_CHILD_CAST(listItem, kItemBadgePlaneId, paf::ui::Plane);
		if (badge != NULL && (entry->IsExpired() || !entry->HasVitaPlatform())) {
			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(kTexBadgeDisabled));
			badge->SetTexture(tex);
		}
	}
}

void DataListPage::SyncListView()
{
	if (m_listView == NULL)
		return;

	bool hasStale = false;
	paf::vector<IntrusivePtr<GcdItemEntry> > snapshot =
		GetApp()->GetDataMgr()->GetListSnapshot(&hasStale);
	if (hasStale)
		return;

	m_listView->BlockSync();

	bool changed = false;
	paf::vector<IntrusivePtr<GcdItemEntry> > merged;

	SceSize oldIdx = 0;
	SceSize newIdx = 0;
	SceSize outIdx = 0;

	while (newIdx < snapshot.size() || oldIdx < m_items.size()) {
		if (newIdx >= snapshot.size()) {
			m_listView->DeleteCell(1, static_cast<int32_t>(outIdx), 1);
			changed = true;
			++oldIdx;
			continue;
		}
		if (oldIdx >= m_items.size()) {
			merged.push_back(snapshot[newIdx]);
			m_listView->InsertCell(1, static_cast<int32_t>(outIdx), 1);
			changed = true;
			++newIdx;
			++outIdx;
			continue;
		}

		gcd_core::GcdItem *newItem = snapshot[newIdx]->GetItem();
		gcd_core::GcdItem *oldItem = m_items[oldIdx]->GetItem();
		if (newItem != NULL && oldItem != NULL &&
		    newItem->GetItemId() == oldItem->GetItemId()) {
			merged.push_back(snapshot[newIdx]);
			++newIdx;
			++oldIdx;
			++outIdx;
		} else {
			/* Check if old item appears later in snapshot */
			bool foundLater = false;
			for (SceSize k = newIdx + 1; k < snapshot.size(); ++k) {
				if (snapshot[k]->GetItem() != NULL && oldItem != NULL &&
				    snapshot[k]->GetItem()->GetItemId() == oldItem->GetItemId()) {
					foundLater = true;
					break;
				}
			}
			if (foundLater) {
				merged.push_back(snapshot[newIdx]);
				m_listView->InsertCell(1, static_cast<int32_t>(outIdx), 1);
				changed = true;
				++newIdx;
				++outIdx;
			} else {
				m_listView->DeleteCell(1, static_cast<int32_t>(outIdx), 1);
				changed = true;
				++oldIdx;
			}
		}
	}

	m_items.swap(merged);
	m_listView->UnblockSync();

	if (changed && !m_items.empty()) {
		m_listView->SetFocus(1, static_cast<int32_t>(m_items.size()) - 1,
				     paf::ui::ListView::FOCUS_ALIGN_TYPE_NEAR, NULL);
	}

	if (m_listView->m_show_alpha < 0.02f) {
		paf::Timer *timer = new paf::Timer();
		if (timer != NULL)
			timer->InitTimer(0.0f, 0, 0, -1, NULL);
		m_listView->Show(0xff, timer, NULL, 0.0f);
	}

	RefreshItemBadges();
}

void DataListPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
{
	if (m_listView == NULL || ev.Get() == NULL)
		return;

	IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->GetObject().Get()));
	if (user.Get() == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	int32_t genNum = m_listView->GetGeneratedNum();
	for (int32_t i = 0; i < genNum; ++i) {
		paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
		if (pos.m_segment != 1)
			continue;
		paf::ui::ListItem *listItem = m_listView->GetListItem(pos.m_segment, pos.m_cell);
		if (listItem == NULL)
			continue;

		SceSize cellIdx = static_cast<SceSize>(listItem->GetCellIndex());
		if (cellIdx >= m_items.size())
			continue;

		IntrusivePtr<GcdItemEntry> entry = m_items[cellIdx];
		if (entry.Get() == NULL || entry->GetSender().Get() != user.Get())
			continue;

		paf::ui::Plane *avatar =
			GCD_FIND_CHILD_CAST(listItem, kItemAvatarPlaneId, paf::ui::Plane);
		paf::ui::Plane *balloon =
			GCD_FIND_CHILD_CAST(listItem, kItemBalloonPlaneId, paf::ui::Plane);
		user->ApplyToWidgets(plugin, avatar, balloon, NULL, NULL);
	}
}

void DataListPage::HighlightItem(paf::ui::ListItem *item, bool brighten)
{
	if (item == NULL)
		return;

	paf::ui::Widget *balloon = item->FindChild(paf::IDParam(kItemBalloonPlaneId), 0);
	if (balloon == NULL)
		return;

	SceInt32 cellIdx = item->GetCellIndex();
	if (cellIdx < 0 || static_cast<SceSize>(cellIdx) >= m_items.size())
		return;

	IntrusivePtr<GcdItemEntry> entry = m_items[static_cast<SceSize>(cellIdx)];
	if (entry.Get() == NULL)
		return;

	IntrusivePtr<UserItem> sender = entry->GetSender();
	sender->ApplyPanelColor(balloon, brighten);
}

SceInt32 DataListPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_TASK_INIT_DONE:
		HandleInitOrErrorEvent(ev, m_backBtn);
		break;

	case EV_TASK_LIST_DONE:
		StopPowerTickTimer();
		if (ev->m_valueA != 0) {
			StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		} else {
			SyncListView();
			FinishBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		}
		return 1;

	case EV_NET_FETCH_PROFILE_DONE:
		OnProfileDone(ev);
		break;

	default:
		break;
	}
	return 0;
}

void DataListPage::OnItemClick(paf::ui::Widget *w)
{
	paf::ui::Widget *cur = w;
	while (cur != NULL && !cur->IsInherit(paf::ui::ListItem::TypeName()))
		cur = cur->m_parent;

	if (cur == NULL)
		return;

	paf::ui::ListItem *listItem = static_cast<paf::ui::ListItem *>(cur);
	SceSize cellIdx = static_cast<SceSize>(listItem->GetCellIndex());
	if (cellIdx >= m_items.size())
		return;

	IntrusivePtr<GcdItemEntry> entry = m_items[cellIdx];
	if (entry.Get() == NULL || entry->GetItem() == NULL)
		return;

	SceInt32 postType = entry->GetItem()->GetPostType();
	if (postType == 0) {
		GetApp()->GetEventMgr().PostMain(
			EV_PAGE_ACTIVATE, PAGE_ID_DATA_GET, 0,
			IntrusivePtr<RefObj>(entry.Get()));
	} else if (postType == 1) {
		GetApp()->GetEventMgr().PostMain(
			EV_PAGE_ACTIVATE, PAGE_ID_DATA_DETAIL, 0,
			IntrusivePtr<RefObj>(entry.Get()));
	}
}

int32_t DataListPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (self == NULL)
		return 0;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = w->m_name.GetIDHash();

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		switch (hash) {
		case kRefreshBtnId:
			StartBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
			if (EnqueueFetchListTask() != 0)
				StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
			else
				StartPowerTickTimer();
			break;

		case kBackBtnId:
			FinishDialogWithError(0);
			break;

		case kItemButtonId:
			OnItemClick(w);
			break;

		default:
			break;
		}
	} else if (hash == kItemButtonId) {
		if (type == paf::ui::ButtonBase::CB_BTN_PRESS) {
			paf::ui::Widget *cur = w;
			while (cur != NULL && !cur->IsInherit(paf::ui::ListItem::TypeName()))
				cur = cur->m_parent;
			if (cur != NULL)
				HighlightItem(static_cast<paf::ui::ListItem *>(cur), true);
		} else if (type == paf::ui::ButtonBase::CB_BTN_NORMAL ||
			   type == paf::ui::ButtonBase::CB_BTN_PRESS_OUT) {
			paf::ui::Widget *cur = w;
			while (cur != NULL && !cur->IsInherit(paf::ui::ListItem::TypeName()))
				cur = cur->m_parent;
			if (cur != NULL)
				HighlightItem(static_cast<paf::ui::ListItem *>(cur), false);
		}
	}

	return 0;
}

void DataListPage::OnClose()
{
	if (m_listView != NULL)
		m_listView->Clear();
}

paf::ui::ListItem *DataListPage::CreateListItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(param.m_parent, paf::IDParam(kItemTemplateId), openParam);

	paf::ui::ListItem *item =
		GCD_FIND_CHILD_CAST(param.m_parent, kItemRootId, paf::ui::ListItem);
	if (item == NULL)
		return NULL;

	char nameBuf[32];
	sce_paf_snprintf(nameBuf, sizeof(nameBuf), "Item%p", static_cast<void *>(item));
	item->SetName(paf::IDParam(nameBuf));

	if (param.m_segment != 1)
		return item;

	SceSize cellIdx = static_cast<SceSize>(param.m_cell);
	if (cellIdx >= m_items.size())
		return item;

	IntrusivePtr<GcdItemEntry> entry = m_items[cellIdx];
	if (entry.Get() == NULL || entry->GetItem() == NULL)
		return item;

	gcd_core::GcdItem *gi = entry->GetItem();
	IntrusivePtr<UserItem> sender = entry->GetSender();

	paf::ui::Button *btn = GCD_FIND_CHILD_CAST(item, kItemButtonId, paf::ui::Button);
	if (btn != NULL) {
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_PRESS, this, true);
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_PRESS_OUT, this, true);
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_NORMAL, this, true);
	}

	paf::ui::Text *senderText = GCD_FIND_CHILD_CAST(item, kItemSenderTextId, paf::ui::Text);
	if (senderText != NULL) {
		paf::string oid(gi->GetFromOnlineId() != NULL ? gi->GetFromOnlineId() : "");
		senderText->SetString(gcd_core::Utf8ToUtf16(oid));
	}

	paf::ui::Text *dateText = GCD_FIND_CHILD_CAST(item, kItemDateTextId, paf::ui::Text);
	if (dateText != NULL)
		dateText->SetString(FormatUtcDateTime(gi->GetReceivedDateTick(), L"%x %X"));

	paf::ui::Plane *avatar = GCD_FIND_CHILD_CAST(item, kItemAvatarPlaneId, paf::ui::Plane);
	paf::ui::Plane *balloon = GCD_FIND_CHILD_CAST(item, kItemBalloonPlaneId, paf::ui::Plane);
	if (avatar != NULL && balloon != NULL) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 avatarPos = avatar->GetPos(0, NULL, zero);
		paf::math::v4 balloonPos = balloon->GetPos(0, NULL, zero);

		AttachUserAvatarBg(balloon, sender);

		if (sender.Get() != NULL && (sender->m_flags & 1u) != 0) {
			paf::math::v4 balloonSize = *balloon->GetSize(0);
			balloonPos.set_x(0.0f);
			avatarPos.set_x(balloonSize.extract_x() + 14.0f);
			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(kTexBalloonSelf));
			balloon->SetTexture(tex);
		} else {
			paf::math::v4 avatarSize = *avatar->GetSize(0);
			avatarPos.set_x(0.0f);
			balloonPos.set_x(avatarSize.extract_x() + 14.0f);
			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(kTexBalloonOther));
			balloon->SetTexture(tex);
		}

		avatar->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		balloon->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		if (sender.Get() != NULL)
			sender->ApplyToWidgets(plugin, avatar, balloon, NULL, NULL);
	}

	paf::ui::Plane *badge = GCD_FIND_CHILD_CAST(item, kItemBadgePlaneId, paf::ui::Plane);
	if (badge != NULL) {
		SceUInt32 badgeTexId =
			(entry->IsExpired() || !entry->HasVitaPlatform()) ? kTexBadgeDisabled
									  : kTexBadgeActive;
		paf::intrusive_ptr<paf::graph::Surface> tex =
			plugin->GetTexture(paf::IDParam(badgeTexId));
		badge->SetTexture(tex);
	}

	if (!entry->HasPs4Platform()) {
		paf::ui::Widget *ps4Badge = item->FindChild(paf::IDParam(kItemPs4BadgeId), 0);
		if (ps4Badge != NULL)
			ps4Badge->DestroyWidget();
	}

	if (!entry->HasVitaPlatform()) {
		paf::ui::Widget *vitaBadge = item->FindChild(paf::IDParam(kItemVitaBadgeId), 0);
		if (vitaBadge != NULL)
			vitaBadge->DestroyWidget();
	}

	return item;
}

void DataListPage::DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param)
{
	if (param.m_item == NULL)
		return;

	paf::ui::Button *btn =
		GCD_FIND_CHILD_CAST(param.m_item, kItemButtonId, paf::ui::Button);
	if (btn != NULL) {
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_PRESS, this);
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_PRESS_OUT, this);
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_NORMAL, this);
	}
}

bool DataListPage::InitWidgets()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	m_pageWidget = OpenPageDefault(GetPageResId());
	if (m_pageWidget == NULL)
		return false;

	paf::ui::Plane *root = GCD_FIND_CHILD_CAST(m_pageWidget, kRootPlaneId, paf::ui::Plane);
	if (root == NULL)
		return false;

	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(root, paf::IDParam(kListBodyTemplateId), openParam);

	m_listView = GCD_FIND_CHILD_CAST(root, kListViewId, paf::ui::ListView);
	if (m_listView != NULL) {
		paf::math::v4 clearColor(0.0f, 0.0f, 0.0f, 0.0f);
		m_listView->SetColor(clearColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		m_listView->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
		m_listView->SetItemFactory(new ListFactory(this));
		m_listView->ScePafWidget_40347A42(true);
		m_listView->InsertSegment(0, 2);
		m_listView->SetCellSizeDefault(1, paf::math::v4(0.0f, 144.0f, 0.0f, 0.0f));
		m_listView->SetSegmentLayoutType(1, paf::ui::ListView::LAYOUT_TYPE_LIST);
		m_listView->ScePafWidget_7E9DC5B1(0, paf::math::v2(0.0f, 20.0f));
		m_listView->Hide(0xff, NULL, NULL, 0.0f);
	}

	paf::Plugin::TemplateOpenParam footerParam;
	plugin->TemplateOpen(root, paf::IDParam(kFooterTemplateId), footerParam);

	paf::ui::Plane *footer = GCD_FIND_CHILD_CAST(root, kFooterPlaneId, paf::ui::Plane);
	if (footer != NULL) {
		m_backBtn = GCD_FIND_CHILD_CAST(footer, kBackBtnId, paf::ui::PlaneButton);
		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

		paf::Plugin::TemplateOpenParam partsParam;
		plugin->TemplateOpen(footer, paf::IDParam(kFooterPartsTmplId), partsParam);

		m_busyShowWidget = GCD_FIND_CHILD_CAST(footer, kBusyShowTextId, paf::ui::Text);

		m_refreshBtn = GCD_FIND_CHILD_CAST(footer, kRefreshBtnId, paf::ui::Button);
		if (m_refreshBtn != NULL) {
			m_refreshBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
		}

		m_spinnerPlane = GCD_FIND_CHILD_CAST(footer, kSpinnerPlaneId, paf::ui::Plane);
		if (m_spinnerPlane != NULL) {
			m_spinnerPlane->SetOrigin(2, 2, 0, NULL);
			paf::Timer *timer = new paf::Timer();
			if (timer != NULL)
				timer->InitTimer(0.0f, 0, 0, -1, NULL);
			paf::math::v4 rot(0.0f, 0.0f, -6.2831855f, 0.0f);
			m_spinnerPlane->SetRot(rot, 0, timer, 0x10010006, 0, 0.0f, NULL, NULL);
		}

		m_updatedTimeText = GCD_FIND_CHILD_CAST(footer, kUpdatedTimeTextId, paf::ui::Text);
		if (m_updatedTimeText != NULL)
			m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Text *errText = GCD_FIND_CHILD_CAST(footer, kBusyHideTextId, paf::ui::Text);
		m_busyHideWidget = errText;
		if (errText != NULL) {
			const wchar_t *str = plugin->GetString(paf::IDParam(kStrListLoadError));
			errText->SetString(paf::wstring(str != NULL ? str : L""));
			errText->Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	return true;
}

SceInt32 DataListPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	(void)fromPageId;
	(void)param;

	if (m_pageWidget != NULL) {
		GetApp()->GetDataMgr()->FinalizeListRefresh(false);
		SyncListView();
		return 1;
	}

	if (!InitWidgets())
		return 0;

	StartBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	if (EnqueueFetchListTask() != 0)
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	else
		StartPowerTickTimer();

	return 1;
}

SceInt32 DataListPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace gcd_dlg */
