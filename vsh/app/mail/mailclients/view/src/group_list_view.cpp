/*
 * GroupListView (0x810012B0..0x81005B10).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <common/char_encoding.h>
#include <std/stdio.h>
#include <widget/w_check_box.h>
#include <widget/w_plane.h>
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "controller/include/mail_tasks.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "view/include/group_list_view.h"
#include "view/include/header_footer_view.h"
#include "view/include/root_view.h"

using namespace paf;
using namespace paf::common;

namespace mail {

/* an item's title and check box, the button for a new message and the one that checks all */
static const uint32_t ID_ITEM_TITLE = 0x6D3C6C71u;
static const uint32_t ID_ITEM_CHECK_BOX = 0x2098DDCDu;
static const uint32_t ID_NEW_MESSAGE_BUTTON = 0x83847657u;
static const uint32_t ID_SELECT_ALL_BUTTON = 0x2FFB9B42u;
static const uint32_t ID_ITEM_MEMBER_NUM = 0xC87304EDu;

GroupListView::GroupListView()
	: m_header(NULL)
	, m_selectHeader(NULL)
	, m_footer(NULL)
	, m_list(NULL)
	, m_isUpdating(false)
	, m_mode(MODE_NORMAL)
	, m_newMessageGroup()
	, m_items()
	, m_progressDialogId("SceGroupList_ProgressDialog")
	, m_deleteMenuItem(NULL)
{
	m_viewFlags |= 2;
	m_newMessageGroup = new GroupInfo(0);
}

GroupListView::~GroupListView()
{
}

/* A new message can be begun while nothing is being sent and no group is being deleted */
void GroupListView::UpdateNewMessageItem(ui::Widget *item)
{
	if (item == NULL)
		return;

	ui::Button *button = FindWidget<ui::Button>(item, IDParam(ID_NEW_MESSAGE_BUTTON));
	ui::Text *text = FindWidget<ui::Text>(item, IDParam(0x03452009u));
	ui::Plane *icon = FindWidget<ui::Plane>(item, IDParam(0xEAC7198Fu));

	if (button != NULL && text != NULL && icon != NULL) {
		if (m_mode == MODE_NORMAL &&
		    PsnMailPlugin::GetInstance()->GetAccount()->m_sendState == 0) {
			button->EnableEvent(0x440);
			button->SetMetaAlpha(1.0f, new Timer(200.0f));
			text->SetMetaAlpha(1.0f, new Timer(200.0f));
			icon->SetMetaAlpha(1.0f, new Timer(200.0f));
		} else {
			button->DisableEvent(0x440);
			button->SetMetaAlpha(0.33f, new Timer(200.0f));
			text->SetMetaAlpha(0.33f, new Timer(200.0f));
			icon->SetMetaAlpha(0.33f, new Timer(200.0f));
		}
	}
}

void GroupListView::UpdateGroupItem(ui::Widget *item, intrusive_ptr<GroupInfo> group)
{
	if (item == NULL || group.get() == NULL)
		return;

	if (group->IsLocalSpecialGroup() || group->IsSystemGroup() ||
	    group->GetMemberIdCount() < 3) {
		HideWidget(item, IDParam(ID_ITEM_MEMBER_NUM), true);
	} else {
		ShowWidget(item, IDParam(ID_ITEM_MEMBER_NUM), true);
		group->GetMemberIdCount();

		IDParam id(ID_ITEM_MEMBER_NUM);
		char number[0x40];
		sce_paf_snprintf(number, sizeof(number), "%lld",
				 static_cast<int64_t>(group->GetMemberIdCount()));
		SetWidgetTextPoint(item, id, Utf8ToWString(number), graph::TextStyleAttribute_Point, 0, 0, 10.0f);
	}

	{
		intrusive_ptr<GroupInfo> shown = group;
		SetHeaderMembers(item, shown, GetViewId());
	}

	if (m_mode == MODE_SELECT) {
		if (group->IsNormalOrGroup() && group->m_title.size() != 0) {
			ui::Widget *title = item->FindChild(IDParam(ID_ITEM_TITLE), 0);
			if (title != NULL) {
				math::v4 size = *title->GetSize(0);
				size.set_x(503.0f);
				title->SetSize(size);
			}
		} else if (group->IsNamedLocalSpecialGroup() || group->IsSystemGroup()) {
			ui::Widget *name = item->FindChild(IDParam(rco::text_member_onlin_id), 0);
			if (name != NULL) {
				math::v4 size = *name->GetSize(0);
				size.set_x(455.0f);
				name->SetSize(size);
			}
		}
	}
	SetWidgetText(item, IDParam(ID_ITEM_TITLE), group->m_title);

	ui::Text *time = FindWidget<ui::Text>(item, IDParam(rco::group_list_time));
	if (time != NULL) {
		time->SetString(FormatRelativeDateTime(group->m_lastUpdateTick, false));

		ui::Plane *newMark = FindWidget<ui::Plane>(item, IDParam(rco::group_list_item_Email_New));
		if (newMark != NULL) {
			if (group->m_unreadCount != 0)
				ScePafWidget_44B22ACA(newMark, transition::Type_Reset, 0.0f, NULL,
						      NULL);
			else
				newMark->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}
}

/* Bring the list's cells in line with the account's groups, moving those already made */
void GroupListView::UpdateGroupList()
{
	if (m_list == NULL)
		return;

	intrusive_ptr<Account> account = PsnMailPlugin::GetInstance()->GetAccount();
	if (account.get() == NULL)
		return;

	vector<intrusive_ptr<GroupInfo> > groups;
	account->GetSortedGroups(groups);

	vector<uint32_t> kept;
	m_list->BlockSync();

	size_t groupNum = groups.size();
	size_t itemNum = groupNum + 1;
	for (size_t i = 1; i < itemNum; ++i) {
		intrusive_ptr<GroupInfo> group = groups[i - 1];
		size_t found = i;

		for (; found < m_items.size(); ++found) {
			if (m_items[found].group.get() == group.get())
				break;
		}
		if (found < m_items.size()) {
			if (i != found) {
				uint32_t flags = m_items[found].flags;
				Item item;
				item.group = group;
				m_items.erase(m_items.begin() + found, m_items.begin() + found + 1);
				m_items.insert(m_items.begin() + i, item);
				if ((flags & Item::FLAG_CHECKED) != 0)
					m_items[i].flags |= Item::FLAG_CHECKED;
				else
					m_items[i].flags &= ~Item::FLAG_CHECKED;
				m_list->MoveCell(1, found, i);
			}
			if (group->IsNormalOrGroup()) {
				ui::ListItem *item = m_list->GetListItem(1, i);
				if (item != NULL) {
					ui::Text *title =
						FindWidget<ui::Text>(item, IDParam(ID_ITEM_TITLE));
					/* an item with a title and one without are made of
					   different templates */
					if ((title != NULL && group->m_title.size() == 0) ||
					    (title == NULL && group->m_title.size() != 0)) {
						m_list->DeleteCell(1, i, 1);
						m_list->InsertCell(1, i, 1);
						continue;
					}
				}
			}
			kept.push_back(i);
		} else {
			Item item;
			item.group = group;
			m_items.insert(m_items.begin() + i, item);
			m_items[i].flags &= ~Item::FLAG_CHECKED;
			m_list->InsertCell(1, i, 1);
		}
	}

	m_list->DeleteCell(1, itemNum, m_list->GetCellNum(1) - groupNum - 1);
	for (vector<Item>::iterator it = m_items.begin() + groupNum + 1; it != m_items.end();)
		it = m_items.erase(it, it + 1);
	m_list->UnblockSync();

	for (size_t i = 0; i < kept.size(); ++i) {
		uint32_t index = kept[i];
		UpdateGroupItem(m_list->GetListItem(1, index), m_items[index].group);
	}
	UpdateNewMessageItem(m_list->GetListItem(1, 0));
}

void GroupListView::UpdateButtons()
{
	if (!PsnMailPlugin::GetInstance()->m_viewStack->m_isReady)
		return;

	if (m_deleteMenuItem != NULL && (m_viewFlags & 1) != 0) {
		bool disabled = PsnMailPlugin::GetInstance()->GetAccount()->m_sendState != 0 ||
				m_list->GetCellNum(1) <= 1;
		if (disabled)
			m_deleteMenuItem->Disable(false);
		else
			m_deleteMenuItem->Enable(false);
	}

	if (m_mode != MODE_SELECT)
		return;

	bool isAnyChecked = false;
	bool isAllChecked = true;
	for (size_t i = 1; i < m_items.size(); ++i) {
		if (m_items[i].group->IsNormalOrGroup()) {
			if ((m_items[i].flags & Item::FLAG_CHECKED) != 0)
				isAnyChecked = true;
			else
				isAllChecked = false;
		}
	}
	EnableButton(m_footer, IDParam(rco::button_footer_right), isAnyChecked);

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	ui::Button *selectAll = FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
	EnableButton(m_footer, IDParam(ID_SELECT_ALL_BUTTON),
		     PsnMailPlugin::GetInstance()->GetAccount()->m_groups.size() != 0);

	wstring shown;
	selectAll->GetString(shown);
	if (plugin != NULL && selectAll != NULL) {
		uint32_t textId = rco::msg_select_all;
		if (isAllChecked)
			textId = rco::msg_clear_all;
		if (!(shown == wstring(plugin->GetString(IDParam(textId)))))
			selectAll->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		selectAll->SetString(plugin->GetString(IDParam(textId)));
	}
}

/* Fit the title or the members' names into the width the mode leaves them */
void GroupListView::LayoutGroupItem(ui::ListItem *item)
{
	if (item == NULL)
		return;

	intrusive_ptr<GroupInfo> group = m_items[item->GetCellIndex()].group;
	float width = 637.0f;
	if (m_mode == MODE_SELECT)
		width = 530.0f;

	if (group->m_title.size() != 0 && group->IsNormalOrGroup()) {
		SetTextWidth(FindWidget<ui::Text>(item, IDParam(ID_ITEM_TITLE)), width - 27.0f);
	} else {
		ui::Plane *plane = FindWidget<ui::Plane>(item, IDParam(rco::plane_member));
		if (plane == NULL)
			return;

		math::v4 size = *plane->GetSize(0);
		size.set_x(width);
		plane->SetSize(size);
		if (group->IsNamedLocalSpecialGroup() || group->IsSystemGroup())
			SetTitleWidth(plane, width - 27.0f - 9.0f - 48.0f - 18.0f);
		else
			LayoutMemberNames(plane, group->GetMemberIdCount() - 1,
					  plane->m_children.size(), 5);
	}
}

void GroupListView::SetItemsCheckable(bool checkable)
{
	if (checkable) {
		uint32_t cellNum = m_list->GetCellNum(1);
		for (uint32_t i = 1; i < cellNum; ++i) {
			intrusive_ptr<GroupInfo> group = m_items[i].group;
			ui::ListItem *item = m_list->GetListItem(1, i);

			if (item != NULL) {
				ui::Button *button = FindWidget<ui::Button>(
					item, IDParam(rco::group_list_item_button));
				button->m_not_hit_target = true;
				if (group->IsNormalOrGroup()) {
					SetWidgetVisible(item, IDParam(ID_ITEM_CHECK_BOX), true,
							 100.0f);
					SetCheckBoxState(item, IDParam(ID_ITEM_CHECK_BOX), false,
							 -0.1f, false);
				} else {
					EnableButton(item, IDParam(rco::group_list_item_button),
						     false);
					item->SetMetaAlpha(0.33f, new Timer(200.0f));
					SetWidgetVisible(item, IDParam(ID_ITEM_CHECK_BOX), false,
							 100.0f);
					SetCheckBoxState(item, IDParam(ID_ITEM_CHECK_BOX), false,
							 -0.1f, false);
				}
				LayoutGroupItem(item);
			}
		}

		intrusive_ptr<HeaderFooterView> view =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		ui::Widget *footer = view->OpenFooter();
		FindWidget<ui::Button>(footer, IDParam(rco::button_footer_left))->SetFocus(NULL);
	} else {
		uint32_t cellNum = m_list->GetCellNum(1);
		for (uint32_t i = 1; i < cellNum; ++i) {
			ui::ListItem *item = m_list->GetListItem(1, i);

			if (item != NULL) {
				EnableButton(item, IDParam(rco::group_list_item_button), true);
				item->SetMetaAlpha(1.0f, new Timer(200.0f));

				ui::Button *button = FindWidget<ui::Button>(
					item, IDParam(rco::group_list_item_button));
				button->m_not_hit_target = false;
				SetWidgetVisible(item, IDParam(ID_ITEM_CHECK_BOX), false, 100.0f);
				LayoutGroupItem(item);
			}
		}
	}
}

void GroupListView::SetButtonHeld(ui::Widget *button, bool held)
{
	button->m_not_hit_target = held;

	ui::FocusShape shape;
	shape.m_shape = 3;
	shape.m_offset = math::v3(-12.0f, 0.0f, 0.0f);
	shape.m_size = math::v2(held ? 800.0f : 920.0f, 70.0f);
	ScePafWidget_13B246E0(button, &shape);
}

void GroupListView::SetItemButtonsHeld(bool held)
{
	uint32_t cellNum = m_list->GetCellNum(1);

	for (uint32_t i = 1; i < cellNum; ++i) {
		ui::ListItem *item = m_list->GetListItem(1, i);

		if (item != NULL)
			SetButtonHeld(FindWidget<ui::Button>(item, IDParam(rco::group_list_item_button)),
				      held);
	}
}

/* The list moves aside for the check boxes and makes room for the footer */
void GroupListView::SetMode(int32_t mode)
{
	if (m_mode == mode)
		return;
	m_mode = mode;
	m_viewFlags ^= 0x100;

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	if (m_footer == NULL)
		return;

	switch (mode) {
	case MODE_NORMAL: {
		math::v2 focus = m_list->GetViewFocus();
		math::v4 pos = m_list->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		m_list->BlockSync();
		m_header->Show(transition::Type_Reset, NULL, NULL, 0.0f);
		m_selectHeader->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		float time = ScePafWidget_F1176ACC(m_footer, transition::Type_SlideFromBottom3,
						   0.0f, NULL, NULL);
		m_footer->Hide(transition::Type_Reset, new Timer(time), NULL, 0.0f);

		math::v4 size = *m_list->GetSize(0);
		size.set_y(size.extract_y() + 64.0f);
		m_list->SetSize(size);
		SetScrollBarMargin(m_list, m_list->m_vertical_bar_margin.extract_x(),
				   GetScrollBarBottomMargin(2), 12.0f);
		UpdateNewMessageItem(m_list->GetListItem(1, 0));
		SetItemsCheckable(false);
		SetItemButtonsHeld(false);
		view->SetCornerButtonVisible(0, false);
		view->SetCornerButtonVisible(1, true);

		size = *m_list->GetSize(0);
		size.set_x(1008.0f);
		m_list->SetSize(size, new Timer(300.0f));
		pos.set_x(-48.0f);
		focus.set_y(focus.extract_y() - 32.0f);
		m_list->SetViewFocus(focus, NULL, true, true);
		SetWidgetPos(m_page, IDParam(rco::group_list), pos, new Timer(300.0f));
		m_list->UnblockSync();
		break;
	}
	case MODE_SELECT: {
		for (size_t i = 0; i < m_items.size(); ++i)
			m_items[i].flags &= ~Item::FLAG_CHECKED;

		math::v2 focus = m_list->GetViewFocus();
		math::v4 pos = m_list->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		m_list->BlockSync();
		m_header->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		m_selectHeader->Show(transition::Type_Reset, NULL, NULL, 0.0f);

		math::v4 footerPos = m_footer->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		footerPos.set_y(0.0f);
		SetWidgetPos(m_footer, footerPos);
		ScePafWidget_44B22ACA(m_footer, transition::Type_SlideFromBottom3, 0.0f, NULL,
				      NULL);

		math::v4 size = *m_list->GetSize(0);
		size.set_y(size.extract_y() - 64.0f);
		m_list->SetSize(size);
		SetScrollBarMargin(m_list, m_list->m_vertical_bar_margin.extract_x(),
				   GetScrollBarBottomMargin(3), 12.0f);
		UpdateNewMessageItem(m_list->GetListItem(1, 0));
		SetItemButtonsHeld(true);
		SetItemsCheckable(true);
		view->SetCornerButtonsVisible(false);

		ui::Button *selectAll =
			FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
		if (selectAll != NULL)
			selectAll->SetString(plugin->GetString(IDParam(rco::msg_select_all)));

		size = *m_list->GetSize(0);
		size.set_x(888.0f);
		m_list->SetSize(size, new Timer(300.0f));
		pos.set_x(71.0f);
		focus.set_y(focus.extract_y() + 32.0f);
		m_list->SetViewFocus(focus, NULL, true, true);
		SetWidgetPos(m_page, IDParam(rco::group_list), pos, new Timer(300.0f));
		m_list->UnblockSync();
		break;
	}
	}
	UpdateButtons();
}

int32_t GroupListView::DeleteCheckedGroups()
{
	vector<intrusive_ptr<GroupInfo> > groups;

	for (size_t i = 0; i < m_items.size(); ++i) {
		if ((m_items[i].flags & Item::FLAG_CHECKED) != 0)
			groups.push_back(m_items[i].group);
	}

	intrusive_ptr<RootView> view =
		static_pointer_cast<RootView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(RootView::VIEW_ID));
	int32_t ret = ProgressDialog::Show(SceCommonGuiDialog_446F8B49, rco::msg_wait, 0, 0, 38, 0,
					   true, view->GetProgressDialogId().GetIDHash(),
					   groups.size(), 1);
	if (ret == MAIL_ERROR_GENERIC)
		return ret;
	if (LeaveGroupsTask::Submit(groups) != 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

void GroupListView::UpdateMemberAvatars(intrusive_ptr<Address> member)
{
	int32_t generatedNum = m_list->GetGeneratedNum();

	for (int32_t i = 0; i < generatedNum; ++i) {
		ui::ListView *list = m_list;
		ui::listview::ListPos pos = list->GetGeneratedPos(i);
		ui::ListItem *item = list->GetListItem(pos.m_segment, pos.m_cell);

		if (item != NULL) {
			intrusive_ptr<GroupInfo> group = m_items[item->GetCellIndex()].group;
			UpdateHeaderAvatar(item, member, group);
		}
	}
}

int32_t GroupListView::OnEvent(intrusive_ptr<MailEvent> event)
{
	switch (event->m_eventId) {
	case 4: {
		intrusive_ptr<MailTask> task = static_pointer_cast<MailTask>(event->m_obj);

		if (task.get() == NULL)
			break;
		switch (task->GetTaskType()) {
		case 1:
		case 2:
			if ((m_viewFlags & 1) != 0) {
				UpdateGroupList();
				UpdateButtons();
			}
			break;
		case 7:
			if (static_cast<int32_t>(event->m_valueA) != 0)
				UpdateButtons();
			break;
		case 8:
			if ((m_viewFlags & 1) != 0) {
				CloseAllPopupsOrDispatch();
				MailDialogBase::CloseDialogById(0x201);

				int32_t error = static_cast<int32_t>(event->m_valueA);
				if (error == MAIL_ERROR_DELETE_SOME)
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, error, 0, intrusive_ptr<RefObj>(NULL));
				if (m_mode != MODE_NORMAL) {
					SetMode(MODE_NORMAL);
					UpdateGroupList();
				}
			}
			SyncServerTask::Submit(true, false, 31);
			break;
		}
		break;
	}
	case 19:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(20, 0, 0,
								     intrusive_ptr<RefObj>(NULL));
		break;
	case 20:
		DeleteCheckedGroups();
		break;
	case 24:
		UpdateGroupList();
		UpdateButtons();
		break;
	case 38:
		if (m_mode != MODE_NORMAL) {
			SetMode(MODE_NORMAL);
			UpdateGroupList();
		}
		break;
	case 53:
		if (m_list != NULL) {
			intrusive_ptr<Address> member = static_cast<Address *>(event->m_obj.get());
			UpdateMemberAvatars(member);
		}
		break;
	}
	return 0;
}

void GroupListView::ToggleItem(ui::ListItem *listItem)
{
	Item &item = m_items[listItem->GetCellIndex()];

	item.flags ^= Item::FLAG_CHECKED;
	SetCheckBoxState(listItem, IDParam(ID_ITEM_CHECK_BOX),
			 (item.flags & Item::FLAG_CHECKED) != 0, -0.1f, true);
}

int32_t GroupListView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	switch (type) {
	case ui::ButtonBase::CB_BTN_DECIDE:
		switch (widget->m_name.GetIDHash()) {
		case rco::button_footer_right:
			ProgressDialog::Show(SceCommonGuiDialog_92752DE2,
					     rco::msg_delete_message_conf, 0, 19, 0, 0, false, 0,
					     100, 0);
			break;
		case rco::group_list_item_button:
		case ID_ITEM_CHECK_BOX: {
			ui::ListItem *item = FindParentListItem(widget);
			if (item == NULL)
				break;
			if (m_mode != MODE_NORMAL) {
				ToggleItem(item);
				UpdateButtons();
			} else {
				PlayCommonSE();
				intrusive_ptr<GroupInfo> group =
					m_items[item->GetCellIndex()].group;
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					11, 7, 0, group);
			}
			break;
		}
		case rco::button_Email_Option: {
			bool canDelete = false;
			for (size_t i = 1; i < m_items.size(); ++i) {
				intrusive_ptr<GroupInfo> group = m_items[i].group;
				if (group->IsNormalOrGroup()) {
					canDelete = true;
					break;
				}
			}

			uint32_t textIds[2] = { rco::msg_delete, rco::msg_settings };
			vector<PopupListItemData> items;
			for (size_t i = 0; i < 2; ++i) {
				PopupListItemData data;

				data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(textIds[i]));
				if (textIds[i] == rco::msg_delete) {
					if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState !=
						    0 ||
					    !canDelete)
						data.disabled = true;
				}
				data.userValue = textIds[i];
				items.push_back(data);
			}
			OpenPopupMenu(this, widget, items, 3,
				      wstring(static_cast<const wchar_t *>(NULL), 0), -1, 50.0f, 0);
			break;
		}
		case ID_NEW_MESSAGE_BUTTON:
			if (PsnMailPlugin::GetInstance()->m_isChatRestricted)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_CHAT_RESTRICTED, 0,
					intrusive_ptr<RefObj>(NULL));
			else
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					11, 4, 0, intrusive_ptr<RefObj>(NULL));
			break;
		case rco::button_footer_left:
			SetMode(MODE_NORMAL);
			break;
		case rco::button_update_indicator_base:
			SyncServerTask::Submit(true, true, 31);
			break;
		case ID_SELECT_ALL_BUTTON: {
			ui::Button *selectAll =
				FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
			if (selectAll == NULL)
				break;

			wstring shown;
			selectAll->GetString(shown);
			Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
			selectAll->Hide(transition::Type_Reset, NULL, NULL, 0.0f);

			bool checked;
			if (shown == plugin->GetString(IDParam(rco::msg_select_all))) {
				selectAll->SetString(plugin->GetString(IDParam(rco::msg_clear_all)));
				checked = true;
			} else {
				selectAll->SetString(plugin->GetString(IDParam(rco::msg_select_all)));
				checked = false;
			}

			uint32_t cellNum = m_list->GetCellNum(1);
			for (uint32_t i = 1; i < cellNum; ++i) {
				intrusive_ptr<GroupInfo> group = m_items[i].group;

				if (!group->IsNormalOrGroup())
					continue;
				ui::ListItem *item = m_list->GetListItem(1, i);
				if (item != NULL)
					SetCheckBoxState(item, IDParam(ID_ITEM_CHECK_BOX), checked,
							 -0.1f, false);
				if (checked)
					m_items[i].flags |= Item::FLAG_CHECKED;
				else
					m_items[i].flags &= ~Item::FLAG_CHECKED;
			}
			UpdateButtons();
			break;
		}
		}
		break;
	case EVENT_MEMBER_LAYOUT:
		if (widget->m_name.GetIDHash() == rco::plane_member) {
			ui::ListItem *item = FindParentListItem(widget);
			if (item != NULL)
				LayoutGroupItem(item);
		}
		break;
	case EVENT_TEXT_LAYOUT:
		switch (widget->m_name.GetIDHash()) {
		case ID_SELECT_ALL_BUTTON:
			if (widget != NULL)
				widget->Show(transition::Type_Reset, NULL, NULL, 0.0f);
			break;
		case ID_ITEM_TITLE: {
			ui::ListItem *item = FindParentListItem(widget);
			if (item != NULL)
				LayoutGroupItem(item);
			break;
		}
		}
		break;
	}
	return 0;
}

/* Where the focus goes as the list comes back: to the item the previous view was opened from */
void GroupListView::RestoreFocus()
{
	if (m_list == NULL)
		return;

	intrusive_ptr<MailView> prev = PsnMailPlugin::GetInstance()->m_viewStack->m_prevView;
	uint32_t prevId = prev->GetViewId();
	prev = intrusive_ptr<MailView>(NULL);

	switch (prevId) {
	case 4: {
		ui::ListItem *item = m_list->GetListItem(1, 0);
		if (item != NULL) {
			ui::Button *button =
				FindWidget<ui::Button>(item, IDParam(ID_NEW_MESSAGE_BUTTON));
			if (button != NULL)
				button->SetFocus(NULL);
		}
		break;
	}
	case 7: {
		intrusive_ptr<GroupInfo> group = GetCurrentGroup();
		if (group.get() == NULL)
			break;

		int32_t shownNum = m_list->ScePafWidget_9D5DB5D6();
		for (int32_t i = 0; i < shownNum; ++i) {
			ui::ListItem *item = m_list->ScePafWidget_E744731A(i);
			if (item != NULL) {
				intrusive_ptr<GroupInfo> shown =
					m_items[item->GetCellIndex()].group;
				if (group.get() == shown.get())
					return;
			}
		}
		for (size_t i = 0; i < m_items.size(); ++i) {
			if (group.get() == m_items[i].group.get()) {
				m_list->SetFocus(1, i, ui::ListView::FOCUS_ALIGN_TYPE_NEAR, NULL);
				break;
			}
		}
		break;
	}
	}
}

int32_t GroupListView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));

	if (m_page == NULL) {
		ui::Scene *base =
			PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));
		if (OpenTemplate(base, IDParam(rco::root_group_list_template)) != 0)
			return 0;
		m_page = FindWidget<ui::Plane>(base, IDParam(rco::root_group_list));
		if (m_page == NULL)
			return 0;
		m_list = FindWidget<ui::ListView>(m_page, IDParam(rco::group_list));
		if (m_list == NULL)
			return 0;

		ItemFactory *factory = new ItemFactory(this);
		if (factory == NULL)
			return 0;
		SetupListView(m_list, factory, math::v2(100.0f, 100.0f),
			      math::v4(0.0f, 70.0f, 0.0f, 0.0f), GetViewId());
		SetScrollBarMargin(m_list, 9.0f, GetScrollBarBottomMargin(2), 12.0f);

		m_items.clear();
		Item item;
		item.group = m_newMessageGroup;
		m_items.push_back(item);
		m_list->InsertCell(1, 0, 1);
	}

	if (m_header == NULL) {
		m_header = view->OpenFloatingHeader(IDParam(rco::template_mail_floating_header),
						    IDParam(rco::mail_floating_header),
						    "GmPageGroupListHeader");
		if (m_header == NULL)
			return 0;
		if (OpenHeaderTitle(m_header, IDParam(rco::msg_messages), true) != 0)
			return 0;
		view->RegisterHeader(GetViewId(), m_header,
				     m_header->FindChild(IDParam(rco::header_title), 0), false);
		if (PsnMailPlugin::GetInstance()->m_receiveTaskMgr->HasBlockingTask())
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				56, 0, 0, intrusive_ptr<RefObj>(NULL));
	}

	if (m_selectHeader == NULL) {
		if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
			return 0;
		m_selectHeader = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
		if (m_selectHeader == NULL)
			return 0;
		if (OpenHeaderTitle(m_selectHeader, IDParam(rco::msg_delete), true) != 0)
			return 0;
		SetWidgetVisible(m_page, IDParam(rco::mail_floating_header), false);
	}

	m_footer = view->OpenFooter();
	m_footer->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	AddButtonListener(m_header, this, ui::ButtonBase::CB_BTN_DECIDE);
	AddButtonListener(m_footer, this, ui::ButtonBase::CB_BTN_DECIDE);

	ui::Button *selectAll = FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
	if (selectAll != NULL)
		selectAll->AddEventListener(EVENT_TEXT_LAYOUT, this, true);

	SetMode(MODE_NORMAL);
	view->SetCornerButtonVisible(0, false);
	view->OpenCornerButton(1, IDParam(rco::template_Email_Option), IDParam(rco::button_Email_Option),
			       this);
	view->LinkUpdateButtonFocus(GetViewId());
	UpdateGroupList();
	UpdateButtons();
	RestoreFocus();
	return 1;
}

void GroupListView::OnOpenDone()
{
}

int32_t GroupListView::OnClose(uint32_t)
{
	if (m_footer != NULL)
		m_footer->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	SetMode(MODE_NORMAL);
	return 1;
}

intrusive_ptr<ViewTransition> GroupListView::CreateTransition(uint32_t fromId, uint32_t toId)
{
	if (toId == GetViewId()) {
		switch (fromId) {
		case 0:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 1:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 4:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 4, true));
		case 5:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 4, true));
		case 6:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 4, true));
		case 7:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 0, false));
		case 8:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 0, false));
		case 10:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 4, true));
		case 11:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 4, true));
		case 12:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 4, true));
		default:
			return intrusive_ptr<ViewTransition>(new PageSlideInTransition(2));
		}
	}
	switch (toId) {
	case 0:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 1:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 4:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 7:
		return intrusive_ptr<ViewTransition>(new FlipInTransition(3, 2, false));
	case 8:
		return intrusive_ptr<ViewTransition>(new FlipInTransition(3, 2, false));
	case 10:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	default:
		return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(2));
	}
}

void GroupListView::OnMenuItemBind(ui::Widget *, ui::Widget *item, int32_t,
				   const PopupListItemData *data)
{
	if (item != NULL) {
		Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;

		if (data->label == plugin->GetString(IDParam(rco::msg_delete)))
			m_deleteMenuItem = static_cast<ui::ButtonBase *>(item);
	}
}

void GroupListView::OnMenuClose(ui::Widget *, int32_t, int32_t value)
{
	m_deleteMenuItem = NULL;
	switch (static_cast<uint32_t>(value)) {
	case rco::msg_delete:
		SetMode(MODE_SELECT);
		break;
	case rco::msg_settings:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 10, 0,
								       intrusive_ptr<RefObj>(NULL));
		break;
	}
}

void GroupListView::LinkOptionButtonFocus(ui::Widget *item, const IDParam &buttonId)
{
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	ui::Button *button = FindWidget<ui::Button>(item, buttonId);

	button->SetFocusDirectionWidget(
		3, view->GetSidebar()->FindChild(IDParam(rco::button_Email_Option), 0));
}

ui::ListItem *GroupListView::ItemFactory::Create(CreateParam &param)
{
	ui::Widget *item = NULL;

	if (param.m_segment == 1) {
		Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;

		if (param.m_cell == 0) {
			OpenTemplate(param.m_parent, IDParam(0x1329C072u));
			item = param.m_parent->FindChild(IDParam(0xFBDA5E08u), 0);

			ui::Button *button =
				FindWidget<ui::Button>(item, IDParam(ID_NEW_MESSAGE_BUTTON));
			button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, m_view, false);
			m_view->SetButtonHeld(button, false);
			LinkOptionButtonFocus(item, IDParam(ID_NEW_MESSAGE_BUTTON));
			m_view->UpdateNewMessageItem(item);
		} else {
			intrusive_ptr<GroupInfo> group = m_view->m_items[param.m_cell].group;

			if (group->IsNormalOrGroup() && group->m_title.size() != 0)
				OpenTemplate(param.m_parent, IDParam(0x0813B7F7u));
			else
				OpenTemplate(param.m_parent, IDParam(rco::template_group_list_item));
			item = param.m_parent->FindChild(IDParam(rco::group_list_item), 0);

			char name[0x10];
			sce_paf_snprintf(name, sizeof(name), "Item%p", item);
			item->SetName(name);

			ui::Button *button =
				FindWidget<ui::Button>(item, IDParam(rco::group_list_item_button));
			button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, m_view, false);
			m_view->SetButtonHeld(button, m_view->m_mode != MODE_NORMAL);
			LinkOptionButtonFocus(item, IDParam(rco::group_list_item_button));

			ui::Plane *icon =
				FindWidget<ui::Plane>(item, IDParam(rco::group_list_item_Icon));
			if (group->IsSystemGroup()) {
				icon->SetTexture(plugin->GetTexture(IDParam(0x3E8755D1u)));
				icon->SetSize(math::v4(55.0f, 26.0f, 0.0f, 0.0f));
			} else if (group->IsLocalSpecialGroup()) {
				icon->SetTexture(plugin->GetTexture(IDParam(rco::Icon_Megahorn)));
				icon->SetSize(math::v4(58.0f, 34.0f, 0.0f, 0.0f));
			} else if (group->IsInvitationGroup()) {
				icon->SetTexture(plugin->GetTexture(IDParam(0xA69EF617u)));
				icon->SetSize(math::v4(54.0f, 36.0f, 0.0f, 0.0f));
			} else if (group->IsGameDataGroup()) {
				icon->SetTexture(plugin->GetTexture(IDParam(0x94225A10u)));
				icon->SetSize(math::v4(58.0f, 42.0f, 0.0f, 0.0f));
			} else {
				icon->SetTexture(plugin->GetTexture(IDParam(rco::Icon_Group)));
				icon->SetSize(math::v4(57.0f, 43.0f, 0.0f, 0.0f));
				PsnMailPlugin::GetInstance()->m_networkMgr.RequestFetchGroupAvatars(
					group, false, 5);
			}

			ui::Plane *plane = FindWidget<ui::Plane>(item, IDParam(rco::plane_member));
			if (plane != NULL)
				plane->AddEventListener(EVENT_MEMBER_LAYOUT, m_view, true);

			ui::Text *title = FindWidget<ui::Text>(item, IDParam(ID_ITEM_TITLE));
			if (title != NULL) {
				title->SetMetaAlpha(0.0f);
				title->AddEventListener(EVENT_TEXT_LAYOUT, m_view, true);
			}

			bool checked = false;
			if (static_cast<uint32_t>(param.m_cell) < m_view->m_items.size())
				checked = (m_view->m_items[param.m_cell].flags &
					   Item::FLAG_CHECKED) != 0;
			SetCheckBoxState(item, IDParam(ID_ITEM_CHECK_BOX), checked, -0.1f, false);
			HideWidget(item, IDParam(ID_ITEM_CHECK_BOX),
				   (m_view->m_viewFlags & 0x100) == 0);
			if ((m_view->m_viewFlags & 0x100) != 0 && !group->IsNormalOrGroup()) {
				EnableButton(item, IDParam(rco::group_list_item_button), false);
				item->SetMetaAlpha(0.33f, new Timer(200.0f));
				HideWidget(item, IDParam(ID_ITEM_CHECK_BOX), true);
			}
			AddWidgetEventListener(item, IDParam(ID_ITEM_CHECK_BOX),
					       ui::ButtonBase::CB_BTN_DECIDE, m_view);
			m_view->UpdateGroupItem(item, group);
		}
	}
	return static_cast<ui::ListItem *>(item);
}

} /* namespace mail */
