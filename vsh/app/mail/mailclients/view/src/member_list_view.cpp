/*
 * MemberListView (0x810095A8..0x8100ACA4).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <common/char_encoding.h>
#include <std/stdio.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "controller/include/mail_tasks.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "view/include/header_footer_view.h"
#include "view/include/member_list_view.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

/* the box the marks of a player's platforms are in */
static const uint32_t ID_ITEM_ICON_BOX = 0x92D7F4EFu;

MemberListView::MemberListView() : m_list(NULL), m_returnData(), m_members()
{
}

MemberListView::~MemberListView()
{
}

/* A member's avatar has come */
void MemberListView::UpdateMemberItem(intrusive_ptr<Address> member)
{
	for (size_t i = 0; i < m_members.size(); ++i) {
		if (m_members[i]->m_onlineId == member->m_onlineId) {
			ui::ListItem *item = m_list->GetListItem(1, i);
			if (item != NULL) {
				SetAddressItem(item, member, IDParam(rco::button_item));
				if (m_mode == MODE_GROUP)
					break;
			}
		}
	}
}

/* Bring the list's cells in line with the members, keeping those already made */
void MemberListView::UpdateMemberList()
{
	m_list->BlockSync();

	vector<intrusive_ptr<Address> > members;
	if (m_mode == MODE_GROUP) {
		intrusive_ptr<GroupInfo> group = GetCurrentGroup();
		if (group.get() != NULL)
			members = vector<intrusive_ptr<Address> >(group->GetMembers());
	} else {
		intrusive_ptr<SessionInviteDetail> detail =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSessionDetail();
		if (detail.get() != NULL)
			members = vector<intrusive_ptr<Address> >(detail->GetMembers());
	}

	vector<intrusive_ptr<Address> > shown;
	vector<intrusive_ptr<Address> >::iterator it = members.begin();
	size_t memberNum = members.size();
	size_t shownNum = m_members.size();
	size_t cell = 0;
	size_t index = 0;

	while (cell < memberNum && index < shownNum) {
		intrusive_ptr<Address> member = *it;
		intrusive_ptr<Address> old = m_members[index];

		if (member->m_onlineId == old->m_onlineId) {
			if (m_mode == MODE_SESSION) {
				ui::ListItem *item = m_list->GetListItem(1, cell);
				if (item != NULL) {
					ui::Plane *ps4Icon = FindWidget<ui::Plane>(
						item, IDParam(ID_PS4_ICON));
					ui::Plane *vitaIcon = FindWidget<ui::Plane>(
						item, IDParam(ID_VITA_ICON));

					/* the item was made without the marks it does not have */
					if (((member->m_platforms & Address::PLATFORM_PS4) != 0) != (ps4Icon != NULL) ||
					    ((member->m_platforms & Address::PLATFORM_VITA) != 0) != (vitaIcon != NULL)) {
						m_list->DeleteCell(1, cell, 1);
						m_list->InsertCell(1, cell, 1);
					}
				}
			}
			++it;
			++index;
			++cell;
			shown.push_back(member);
		} else {
			vector<intrusive_ptr<Address> >::iterator found = members.begin();
			for (; found != members.end(); ++found) {
				if (old->m_onlineId == (*found)->m_onlineId)
					break;
			}
			if (found == members.end()) {
				m_list->DeleteCell(1, cell, 1);
				++index;
			} else {
				shown.push_back(member);
				m_list->InsertCell(1, cell, 1);
				++it;
				++cell;
			}
		}
	}
	for (; cell < memberNum; ++cell) {
		shown.push_back(members[cell]);
		m_list->InsertCell(1, cell, 1);
	}
	for (; index < shownNum; ++index)
		m_list->DeleteCell(1, cell, 1);

	m_members = vector<intrusive_ptr<Address> >(shown);
	m_list->UnblockSync();
}

int32_t MemberListView::OnEvent(intrusive_ptr<MailEvent> event)
{
	switch (event->m_eventId) {
	case 4: {
		intrusive_ptr<MailTask> task = static_pointer_cast<MailTask>(event->GetObj());

		if (task.get() == NULL)
			break;
		switch (task->GetTaskType()) {
		case 2:
		case 17:
			if ((m_viewFlags & 1) != 0 && m_list != NULL) {
				intrusive_ptr<GroupInfo> group =
					PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(
						GetCurrentGroup()->m_groupId);

				if (group.get() != NULL)
					UpdateMemberList();
				else
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						11, 7, 0, intrusive_ptr<RefObj>(NULL));
			}
			break;
		}
		break;
	}
	case 41:
		for (vector<intrusive_ptr<Address> >::iterator it = m_members.begin();
		     it != m_members.end(); ++it)
			UpdateMemberItem(*it);
		break;
	case 45:
	case 46:
		if (PsnMailPlugin::GetInstance()->m_networkMgr.IsSignedIn())
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				41, 0, 0, intrusive_ptr<RefObj>(NULL));
		break;
	case 53:
		if ((m_viewFlags & 1) != 0 && m_list != NULL) {
			intrusive_ptr<Address> member = static_pointer_cast<Address>(event->m_obj);
			UpdateMemberItem(member);
		}
		break;
	}
	return 0;
}

intrusive_ptr<Address> MemberListView::GetMember(uint32_t index)
{
	intrusive_ptr<GroupInfo> group = GetCurrentGroup();

	if (index >= m_members.size())
		return intrusive_ptr<Address>(NULL);
	return m_members[index];
}

int32_t MemberListView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	if (type == ui::ButtonBase::CB_BTN_DECIDE) {
		switch (widget->m_name.GetIDHash()) {
		case rco::button_header_close:
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11,
				PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId(),
				0, m_returnData);
			break;
		case rco::button_item: {
			ui::ListItem *item = FindParentListItem(widget);
			if (item != NULL) {
				intrusive_ptr<Address> member = GetMember(item->GetCellIndex());
				ProfileDialog::OpenForAddress(member,
							      WidgetCast<ui::Button>(widget));
			}
			break;
		}
		}
	}
	return 0;
}

ui::ListItem *MemberListView::CreateItem(ui::listview::ItemFactory::CreateParam &param)
{
	OpenTemplate(param.m_parent, IDParam(rco::template_item_recipient));
	ui::ListItem *item = static_cast<ui::ListItem *>(
		param.m_parent->FindChild(IDParam(rco::item_recipient), 0));

	char name[0x10];
	sce_paf_snprintf(name, sizeof(name), "Item%p", item);
	item->SetName(string(name));

	ui::Plane *bg = FindWidget<ui::Plane>(item, IDParam(rco::plane_item_bg));
	ui::Button *button = FindWidget<ui::Button>(item, IDParam(rco::button_item));
	ui::Plane *avatar = FindWidget<ui::Plane>(item, IDParam(rco::plane_avatar_icon));
	ui::Text *text = FindWidget<ui::Text>(item, IDParam(rco::text_online_id));
	ui::Plane *panel = FindWidget<ui::Plane>(item, IDParam(rco::plane_item_panel));
	ui::Box *iconBox = FindWidget<ui::Box>(item, IDParam(ID_ITEM_ICON_BOX));

	intrusive_ptr<Address> member = GetMember(param.m_cell);
	if (member.get() != NULL) {
		text->SetString(Utf8ToWString(member->m_onlineId));
		member->SetAvatarWidget(avatar, GetCurrentGroup());
		bg->SetColor(GetColorVector(member->m_color));
		member->LoadAvatarImage(panel);

		switch (m_mode) {
		case MODE_GROUP:
			for (int32_t i = 0; i < static_cast<int32_t>(iconBox->m_children.size());
			     ++i) {
				if (iconBox->GetChild(i) != NULL)
					iconBox->GetChild(i)->DestroyWidget();
			}
			text->SetAlign(text->m_align_x, 4, text->m_align_z, NULL);
			text->SetAnchor(text->m_anchor_x, 0, text->m_anchor_z, NULL);
			text->SetPos(math::v4(242.0f, 0.0f, 0.0f, 0.0f));
			break;
		case MODE_SESSION: {
			ui::Plane *ps4Icon = FindWidget<ui::Plane>(item, IDParam(ID_PS4_ICON));
			if ((member->m_platforms & Address::PLATFORM_PS4) == 0 && ps4Icon != NULL)
				ps4Icon->DestroyWidget();

			ui::Plane *vitaIcon = FindWidget<ui::Plane>(item, IDParam(ID_VITA_ICON));
			if ((member->m_platforms & Address::PLATFORM_VITA) == 0 && vitaIcon != NULL)
				vitaIcon->DestroyWidget();
			break;
		}
		}
		button->EnableEvent(0x440);
	}
	button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, this, true);
	return item;
}

int32_t MemberListView::OnOpen(uint32_t, int64_t param, intrusive_ptr<RefObj> data)
{
	m_mode = static_cast<int32_t>(param);
	m_returnData = data;

	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));
	if (base == NULL)
		return 0;
	if (OpenTemplate(base, IDParam(rco::root_group_recipient_template)) != 0)
		return 0;

	m_page = FindWidget<ui::Plane>(base, IDParam(rco::root_group_recipient));
	if (m_page == NULL)
		return 0;
	if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
		return 0;

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header == NULL)
		return 0;

	bool enlarge = true;
	uint32_t titleId = rco::msg_to;
	if (m_mode != MODE_GROUP) {
		titleId = 0x06FA09E9u;
		enlarge = false;
	}
	if (OpenHeaderTitle(header, IDParam(titleId), enlarge) != 0)
		return 0;
	if (OpenTemplate(header, IDParam(rco::template_header_close)) != 0)
		return 0;

	m_list = FindWidget<ui::ListView>(m_page, IDParam(rco::list_recipient));
	if (m_list == NULL)
		return 0;

	ItemFactory *factory = new ItemFactory(this);
	if (factory == NULL)
		return 0;
	SetupListView(m_list, factory, math::v2(100.0f, 100.0f), math::v4(0.0f, 80.0f, 0.0f, 0.0f),
		      GetViewId());
	SetScrollBarMargin(m_list, 9.0f, GetScrollBarBottomMargin(0), 12.0f);
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	UpdateMemberList();
	static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID))->SetCornerButtonsVisible(
		false);
	return 1;
}

int32_t MemberListView::OnClose(uint32_t)
{
	m_members.clear();
	return 1;
}

intrusive_ptr<ViewTransition> MemberListView::CreateTransition(uint32_t, uint32_t toId)
{
	if (toId == GetViewId())
		return intrusive_ptr<ViewTransition>(new PageSlideInTransition(3));

	/* the message view still shows the session */
	if (toId != 8) {
		PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(17);
		PsnMailPlugin::GetInstance()->GetAccount()->SetSessionDetail(
			intrusive_ptr<SessionInviteDetail>(NULL));
	}
	return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(3));
}

} /* namespace mail */
