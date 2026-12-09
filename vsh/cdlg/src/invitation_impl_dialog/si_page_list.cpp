/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationListPage (Page 5, 0xA8B0C645): received session invitations list view.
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
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kBodyTemplateId     = 0xF5103F60u;
static const SceUInt32 kRootPlaneId        = 0xB797BF44u;
static const SceUInt32 kListViewId         = 0x0F6497C9u;
static const SceUInt32 kHeaderTemplateId   = 0x51057E17u;
static const SceUInt32 kHeaderPlaneId      = 0xF801F00Eu;
static const SceUInt32 kHeaderPartsTmplId  = 0x37DD78B9u;
static const SceUInt32 kBackBtnId          = 0x0505EB40u;
static const SceUInt32 kBusyShowTextId     = 0xE9FAA7B3u;
static const SceUInt32 kRefreshBtnId       = 0x5A25B92Bu;
static const SceUInt32 kSpinnerPlaneId     = 0x4DF4C6B3u;
static const SceUInt32 kUpdatedTimeTextId  = 0x5F63DDFEu;
static const SceUInt32 kBusyHideTextId     = 0x5EB2A082u;
static const SceUInt32 kStrListLoadError   = 0x5514BA2Du;

static const SceUInt32 kItemTemplateId     = 0x27AD384Au;
static const SceUInt32 kItemRootId         = 0x63678FEEu;
static const SceUInt32 kItemButtonId       = 0x380EB6DEu;
static const SceUInt32 kItemSenderTextId   = 0x069D5500u;
static const SceUInt32 kItemDateTextId     = 0x4CFD4F06u;
static const SceUInt32 kItemAvatarPlaneId  = 0x8D8581E3u;
static const SceUInt32 kItemBalloonPlaneId = 0x5F93325Du;
static const SceUInt32 kItemBadgePlaneId   = 0x1E0A1BCEu;
static const SceUInt32 kItemPs4BadgeId     = 0xC35130ECu;
static const SceUInt32 kItemVitaBadgeId    = 0x8056142Du;

static const SceUInt32 kTexBalloonSelf     = 0x91661F69u;
static const SceUInt32 kTexBalloonOther    = 0x580EB100u;
static const SceUInt32 kTexBadgeActive     = 0x1080888Fu;
static const SceUInt32 kTexBadgeDisabled   = 0x6539FFC4u;

} /* anonymous namespace */

InvitationListPage::InvitationListPage()
	: m_listView(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_updatedTimeText(NULL)
{
	m_stateFlags |= 2u;
}

InvitationListPage::~InvitationListPage()
{
}

void InvitationListPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
{
	if (m_listView == NULL || ev.Get() == NULL)
		return;

	IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->m_obj.Get()));
	if (user.Get() == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	SceUInt32 genNum = m_listView->GetGeneratedNum();
	for (SceUInt32 i = 0; i < genNum; ++i) {
		paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
		paf::ui::ListItem *listItem = m_listView->GetListItem(pos.m_segment, pos.m_cell);
		if (listItem == NULL)
			continue;

		SceSize cellIdx = static_cast<SceSize>(listItem->GetCellIndex());
		if (cellIdx >= m_items.size())
			continue;

		IntrusivePtr<SiInvitationEntry> entry = m_items[cellIdx];
		if (entry.Get() == NULL || entry->GetSender().Get() != user.Get())
			continue;

		paf::ui::Widget *avatar =
			listItem->FindChild(paf::IDParam(kItemAvatarPlaneId), 0);
		paf::ui::Widget *balloon =
			listItem->FindChild(paf::IDParam(kItemBalloonPlaneId), 0);
		user->ApplyToWidgets(plugin, avatar, balloon, NULL, NULL);
	}
}

void InvitationListPage::RefreshItemBadges()
{
	if (m_listView == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	SceUInt32 genNum = m_listView->GetGeneratedNum();
	for (SceUInt32 i = 0; i < genNum; ++i) {
		paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
		paf::ui::ListItem *listItem = m_listView->GetListItem(pos.m_segment, pos.m_cell);
		if (listItem == NULL)
			continue;

		SceSize cellIdx = static_cast<SceSize>(listItem->GetCellIndex());
		if (cellIdx >= m_items.size())
			continue;

		IntrusivePtr<SiInvitationEntry> entry = m_items[cellIdx];
		if (entry.Get() == NULL)
			continue;

		if (entry->IsExpired() || !entry->IsVitaSupported()) {
			paf::ui::Plane *badge =
				SI_FIND_CHILD_CAST(listItem, kItemBadgePlaneId, paf::ui::Plane);
			if (badge != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(kTexBadgeDisabled));
				badge->SetTexture(tex);
			}
		}
	}
}

void InvitationListPage::SyncListView()
{
	if (m_listView == NULL)
		return;

	bool hasStale = false;
	paf::vector<IntrusivePtr<SiInvitationEntry> > snapshot =
		GetApp()->GetDataMgr()->GetListSnapshot(&hasStale);
	if (hasStale)
		return;

	paf::vector<IntrusivePtr<SiInvitationEntry> > merged;
	m_listView->BlockSync();

	SceSize oldCount = m_items.size();
	SceSize newCount = snapshot.size();
	SceSize newIdx = 0;
	SceSize oldIdx = 0;
	bool inserted = false;

	while (newIdx < newCount && oldIdx < oldCount) {
		IntrusivePtr<SiInvitationEntry> newItem = snapshot[newIdx];
		IntrusivePtr<SiInvitationEntry> oldItem = m_items[oldIdx];
		if (newItem.Get() == oldItem.Get()) {
			merged.push_back(newItem);
			++oldIdx;
		} else {
			m_listView->InsertCell(1, static_cast<SceInt32>(newIdx), 1);
			merged.push_back(newItem);
			inserted = true;
		}
		++newIdx;
	}

	while (newIdx < newCount) {
		IntrusivePtr<SiInvitationEntry> newItem = snapshot[newIdx];
		m_listView->InsertCell(1, static_cast<SceInt32>(newIdx), 1);
		merged.push_back(newItem);
		inserted = true;
		++newIdx;
	}

	while (oldIdx < oldCount) {
		m_listView->DeleteCell(1, static_cast<SceInt32>(newIdx), 1);
		++oldIdx;
	}

	m_items = merged;
	m_listView->UnblockSync();

	if (inserted && !m_items.empty()) {
		m_listView->SetFocus(1, static_cast<SceInt32>(m_items.size()) - 1,
				     paf::ui::ListView::FOCUS_ALIGN_TYPE_TAIL, NULL);
	}

	if (m_listView->m_show_alpha < 0.02f) {
		paf::Timer *timer = new paf::Timer();
		if (timer != NULL)
			timer->InitTimer(300.0f, 0, 0, -1, NULL);
		m_listView->Show(0xff, timer, NULL, 0.0f);
	}

	RefreshItemBadges();
}

SceInt32 InvitationListPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_TASK_INIT_DONE:
		HandleInitOrErrorEvent(ev, m_backBtn);
		break;

	case EV_TASK_LIST_DONE:
		StopPowerTickTimer();
		if (ev->m_valueA != 0 || m_listView == NULL) {
			StopBusySpinner(NULL, m_spinnerPlane, m_refreshBtn);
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

void InvitationListPage::HighlightItem(paf::ui::ListItem *item, bool brighten)
{
	if (item == NULL)
		return;

	paf::ui::Widget *balloon = item->FindChild(paf::IDParam(kItemBalloonPlaneId), 0);
	if (balloon == NULL)
		return;

	SceInt32 cellIdx = item->GetCellIndex();
	if (cellIdx < 0 || static_cast<SceSize>(cellIdx) >= m_items.size())
		return;

	IntrusivePtr<SiInvitationEntry> entry = m_items[cellIdx];
	if (entry.Get() != NULL && entry->GetSender().Get() != NULL)
		entry->GetSender()->ApplyPanelColor(balloon, brighten);
}

void InvitationListPage::OnItemClick(paf::ui::Widget *w)
{
	if (w == NULL)
		return;

	paf::ui::Widget *cur = w->m_parent;
	while (cur != NULL && !cur->IsInherit(paf::ui::ListItem::TypeName()))
		cur = cur->m_parent;

	if (cur == NULL || !cur->IsInherit(paf::ui::ListItem::TypeName()))
		return;

	SceInt32 cellIdx = static_cast<paf::ui::ListItem *>(cur)->GetCellIndex();
	if (cellIdx < 0 || static_cast<SceSize>(cellIdx) >= m_items.size())
		return;

	IntrusivePtr<SiInvitationEntry> entry = m_items[cellIdx];
	if (entry.Get() == NULL || entry->GetInvitation() == NULL)
		return;

	SceInt32 postType = entry->GetInvitation()->GetPostType();
	if (postType == 0) {
		GetApp()->GetEventMgr().PostMain(
			EV_PAGE_ACTIVATE, PAGE_ID_INV_GET, 0,
			IntrusivePtr<RefObj>(entry.Get()));
	} else if (postType == 1) {
		GetApp()->GetEventMgr().PostMain(
			EV_PAGE_ACTIVATE, PAGE_ID_INV_DETAIL, 0,
			IntrusivePtr<RefObj>(entry.Get()));
	}
}

int32_t InvitationListPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (self == NULL)
		return 0;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = w->m_name.m_idhash;

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		switch (hash) {
		case kRefreshBtnId:
			StartBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
			if (EnqueueFetchListTask() != 0)
				StopBusySpinner(NULL, m_spinnerPlane, m_refreshBtn);
			else
				StartPowerTickTimer();
			break;

		case kItemButtonId:
			OnItemClick(w);
			break;

		case kBackBtnId:
			FinishDialogWithError(0);
			break;

		default:
			break;
		}
	}

	if (hash == kItemButtonId) {
		if (type == paf::ui::ButtonBase::CB_BTN_PRESS) {
			paf::ui::Widget *cur = w->m_parent;
			while (cur != NULL && !cur->IsInherit(paf::ui::ListItem::TypeName()))
				cur = cur->m_parent;
			HighlightItem(static_cast<paf::ui::ListItem *>(cur), true);
		} else if (type == paf::ui::ButtonBase::CB_BTN_NORMAL ||
			   type == paf::ui::ButtonBase::CB_BTN_PRESS_OUT) {
			paf::ui::Widget *cur = w->m_parent;
			while (cur != NULL && !cur->IsInherit(paf::ui::ListItem::TypeName()))
				cur = cur->m_parent;
			HighlightItem(static_cast<paf::ui::ListItem *>(cur), false);
		}
	}

	return 0;
}

void InvitationListPage::OnClose()
{
	if (m_listView != NULL)
		m_listView->Clear();
}

paf::ui::ListItem *InvitationListPage::CreateListItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(param.m_parent, paf::IDParam(kItemTemplateId), openParam);

	paf::ui::Widget *w = param.m_parent->FindChild(paf::IDParam(kItemRootId), 0);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(w);
	if (item == NULL)
		return NULL;

	SceSize cellIdx = static_cast<SceSize>(param.m_cell);
	if (cellIdx >= m_items.size())
		return item;

	IntrusivePtr<SiInvitationEntry> entry = m_items[cellIdx];
	if (entry.Get() == NULL || entry->GetInvitation() == NULL)
		return item;

	char nameBuf[16];
	sce_paf_memset(nameBuf, 0, sizeof(nameBuf));
	sce_paf_snprintf(nameBuf, sizeof(nameBuf), "Item%p", static_cast<void *>(item));
	paf::string nameStr(nameBuf);
	item->m_name.SetID(nameStr);

	si_core::SiInvitation *inv = entry->GetInvitation();
	IntrusivePtr<UserItem> sender = entry->GetSender();

	paf::ui::Widget *balloon = item->FindChild(paf::IDParam(kItemBalloonPlaneId), 0);

	paf::ui::Button *btn = SI_FIND_CHILD_CAST(item, kItemButtonId, paf::ui::Button);
	if (btn != NULL) {
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_PRESS, this, true);
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_PRESS_OUT, this, true);
		btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_NORMAL, this, true);
	}

	paf::ui::Text *senderText = SI_FIND_CHILD_CAST(item, kItemSenderTextId, paf::ui::Text);
	if (senderText != NULL) {
		const char *oidStr = inv->GetFromOnlineId();
		paf::string oid(oidStr != NULL ? oidStr : "");
		senderText->SetString(si_core::Utf8ToUtf16(oid));
	}

	paf::ui::Text *dateText = SI_FIND_CHILD_CAST(item, kItemDateTextId, paf::ui::Text);
	if (dateText != NULL)
		dateText->SetString(FormatUtcDateTime(inv->GetReceivedDateTick(), L"%x %X"));

	paf::ui::Plane *avatar = SI_FIND_CHILD_CAST(item, kItemAvatarPlaneId, paf::ui::Plane);
	if (avatar != NULL) {
		if (balloon != NULL) {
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

			avatar->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
				       NULL, NULL);
			balloon->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
					NULL, NULL);
		}
		if (sender.Get() != NULL)
			sender->ApplyToWidgets(plugin, avatar, balloon, NULL, NULL);
	}

	paf::ui::Plane *badge = SI_FIND_CHILD_CAST(item, kItemBadgePlaneId, paf::ui::Plane);
	if (badge != NULL) {
		SceUInt32 badgeTexId =
			(entry->IsExpired() || !entry->IsVitaSupported()) ? kTexBadgeDisabled
									  : kTexBadgeActive;
		paf::intrusive_ptr<paf::graph::Surface> tex =
			plugin->GetTexture(paf::IDParam(badgeTexId));
		badge->SetTexture(tex);
	}

	paf::ui::Plane *ps4Badge = SI_FIND_CHILD_CAST(item, kItemPs4BadgeId, paf::ui::Plane);
	if (ps4Badge != NULL && !entry->HasPs4Platform())
		ps4Badge->DestroyWidget();

	paf::ui::Plane *vitaBadge = SI_FIND_CHILD_CAST(item, kItemVitaBadgeId, paf::ui::Plane);
	if (vitaBadge != NULL && !entry->HasVitaPlatform())
		vitaBadge->DestroyWidget();

	return item;
}

void InvitationListPage::DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param)
{
	if (param.m_item == NULL)
		return;

	paf::ui::Button *btn =
		SI_FIND_CHILD_CAST(param.m_item, kItemButtonId, paf::ui::Button);
	if (btn != NULL) {
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_PRESS, this);
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_PRESS_OUT, this);
		btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_NORMAL, this);
	}
}

bool InvitationListPage::InitWidgets()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::ui::Widget *scene = OpenPageDefault(GetPageResId());
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(scene, paf::IDParam(kBodyTemplateId), openParam);

	m_pageWidget = SI_FIND_CHILD_CAST(scene, kRootPlaneId, paf::ui::Plane);
	if (m_pageWidget != NULL) {
		m_listView = SI_FIND_CHILD_CAST(m_pageWidget, kListViewId, paf::ui::ListView);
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
	}

	plugin->TemplateOpen(m_pageWidget, paf::IDParam(kHeaderTemplateId), openParam);
	paf::ui::Plane *hdr = SI_FIND_CHILD_CAST(m_pageWidget, kHeaderPlaneId, paf::ui::Plane);
	if (hdr != NULL) {
		paf::Plugin::TemplateOpenParam partsParam;
		plugin->TemplateOpen(hdr, paf::IDParam(kHeaderPartsTmplId), partsParam);

		m_backBtn = SI_FIND_CHILD_CAST(hdr, kBackBtnId, paf::ui::PlaneButton);
		if (m_backBtn != NULL) {
			if (!GetApp()->GetServiceClient()->IsInitialized())
				m_backBtn->Disable(true);
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		}

		m_busyShowWidget = SI_FIND_CHILD_CAST(hdr, kBusyShowTextId, paf::ui::Text);

		m_refreshBtn = SI_FIND_CHILD_CAST(hdr, kRefreshBtnId, paf::ui::Button);
		if (m_refreshBtn != NULL) {
			m_refreshBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
		}

		m_spinnerPlane = SI_FIND_CHILD_CAST(hdr, kSpinnerPlaneId, paf::ui::Plane);
		if (m_spinnerPlane != NULL) {
			m_spinnerPlane->SetOrigin(2, 2, 0, NULL);
			paf::Timer *timer = new paf::Timer();
			if (timer != NULL)
				timer->InitTimer(1000.0f, 0, 0, -1, NULL);
			paf::math::v4 rot(0.0f, 0.0f, -6.2831855f, 0.0f);
			m_spinnerPlane->SetRot(rot, 0, timer, 0x10010006, 0, 0.0f, NULL, NULL);
		}

		m_updatedTimeText = SI_FIND_CHILD_CAST(hdr, kUpdatedTimeTextId, paf::ui::Text);
		if (m_updatedTimeText != NULL)
			m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Text *errText = SI_FIND_CHILD_CAST(hdr, kBusyHideTextId, paf::ui::Text);
		m_busyHideWidget = errText;
		if (errText != NULL) {
			const wchar_t *str = plugin->GetString(paf::IDParam(kStrListLoadError));
			errText->SetString(paf::wstring(str != NULL ? str : L""));
			errText->Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	return true;
}

SceInt32 InvitationListPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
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
		StopBusySpinner(NULL, m_spinnerPlane, m_refreshBtn);
	else
		StartPowerTickTimer();

	return 1;
}

SceInt32 InvitationListPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace si_dlg */
