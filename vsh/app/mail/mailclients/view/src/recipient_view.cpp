/*
 * RecipientView (0x81005B10..0x810086A0).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <common/char_encoding.h>
#include <common/transition.h>
#include <std/stdio.h>
#include <widget/w_plane.h>
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "controller/include/mail_tasks.h"
#include "friend_select_interface.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "view/include/header_footer_view.h"
#include "view/include/online_id_input_view.h"
#include "view/include/recipient_view.h"

using namespace paf;
using namespace paf::common;

namespace mail {

RecipientView::RecipientView()
	: m_list(NULL)
	, m_members()
	, m_groupMembers()
	, m_newOnlineId("")
{
	m_members.clear();
}

RecipientView::~RecipientView()
{
}

/* A member's avatar has come */
void RecipientView::UpdateMemberItem(intrusive_ptr<Address> member)
{
	for (size_t i = 0; i < m_members.size(); ++i) {
		if (m_members[i].get() == member.get()) {
			ui::ListItem *item = m_list->GetListItem(1, i);
			if (item != NULL) {
				SetAddressItem(item, member, IDParam(rco::plane_avatar_icon));
				break;
			}
		}
	}
}

/* A message can not be sent to the account's own user alone */
void RecipientView::UpdateOkButton()
{
	bool enable = false;

	if (m_members.size() != 0) {
		enable = true;

		intrusive_ptr<Address> self =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		if (m_members.size() == 1 &&
		    sce_paf_strcmp(m_members[0]->m_onlineId.c_str(), self->m_onlineId.c_str()) == 0)
			enable = false;
	}
	EnableButton(m_page, IDParam(rco::button_footer_right), enable);
}

/* Where to add recipients from */
void RecipientView::OpenAddMenu()
{
	uint32_t textIds[4] = { rco::msg_friends, rco::msg_shared_play_history, rco::msg_online_id,
				rco::msg_party_party };
	vector<PopupListItemData> items;

	for (int32_t i = 0; i < 4; ++i) {
		PopupListItemData data;

		data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(IDParam(textIds[i]));
		data.userValue = textIds[i];
		items.push_back(data);
	}
	OpenPopupMenu(this, m_page, items, 0,
		      wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
			      IDParam(rco::msg_add_to))),
		      -1, 50.0f, 0);
}

void RecipientView::AddMember(const string &onlineId, intrusive_ptr<Address> address)
{
	if (onlineId.size() == 0)
		return;

	if (address.get() == NULL)
		address = CreateAddressFromString(onlineId);
	m_members.insert(m_members.end(), address);
	m_list->InsertCell(1, m_list->GetCellNum(1) - 1, 1);

	Timer *timer = new Timer(200.0f);
	if (timer != NULL) {
		m_list->SetFocus(1, m_list->GetCellNum(1) - 1, ui::ListView::FOCUS_ALIGN_TYPE_HEAD,
				 timer);
		UpdateOkButton();
	}
}

/* The plugins the recipients are chosen in go, and the page is lit up again */
inline void RecipientView::ClosePickers()
{
	Plugin *plugin = Plugin::Find("friend_select_plugin");
	if (plugin != NULL) {
		FriendSelectInterface *iface =
			static_cast<FriendSelectInterface *>(plugin->GetInterface(1));
		if (iface != NULL)
			iface->abort();
	}

	plugin = Plugin::Find("contacts_list_plugin");
	if (plugin != NULL)
		Plugin::UnloadAsync(plugin, NULL, 0);

	plugin = Plugin::Find("party_memberlist_plugin");
	if (plugin != NULL)
		Plugin::UnloadAsync(plugin, OnPartyMemberListUnloaded, 0);

	ScePafCommon_B48C9BDC(0.0f, PsnMailPlugin::GetInstance()->m_viewStack->m_dimmerPlane,
			      transition::Type_SlideFromBottom4, false, false);
	ResumeInput();
}

/* The application was launched to send a message: start over with its recipients */
void RecipientView::ProcessLaunchParam(intrusive_ptr<LaunchParam> param)
{
	if (param.get() == NULL)
		return;

	ClosePickers();

	intrusive_ptr<OnlineIdInputView> view =
		static_pointer_cast<OnlineIdInputView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(OnlineIdInputView::VIEW_ID));
	view->ClearOnlineId();
	m_list->DeleteCell(1, 0, m_list->GetCellNum(1) - 1);
	m_members.clear();
	m_groupMembers.clear();

	if (GetCurrentGroup().get() != NULL && GetCurrentGroup()->m_groupId == 0)
		GetCurrentGroup()->m_title = wstring(L"");

	vector<intrusive_ptr<Address> > recipients;
	param->m_value.GetAddresses(MailtoParser::PARAM_TO, recipients);
	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();

	size_t recipientNum = recipients.size();
	int32_t added = 0;
	for (size_t i = 0; i < recipientNum; ++i) {
		intrusive_ptr<Address> address = recipients[i];

		if (recipientNum > 1 && address->m_onlineId == self->m_onlineId)
			continue;
		AddMember(address->m_onlineId, intrusive_ptr<Address>(NULL));
		if (++added >= MAX_MEMBERS)
			break;
	}
	if (added != 0)
		CloseAllPopupsOrDispatch();
	else
		OpenAddMenu();

	m_isNewGroup = true;
	SetButtonText(FindWidget<ui::Plane>(m_page, IDParam(rco::plane_add_member_footer)),
		      IDParam(rco::button_footer_right),
		      wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
			      IDParam(rco::msg_ok))));
	UpdateOkButton();
}

/* The members but for the account's own user */
vector<intrusive_ptr<Address> > RecipientView::GetOtherMembers(
	const vector<intrusive_ptr<Address> > &members)
{
	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
	vector<intrusive_ptr<Address> > others(members);

	for (vector<intrusive_ptr<Address> >::iterator it = others.begin(); it != others.end();
	     ++it) {
		if (sce_paf_strcmp((*it)->m_onlineId.c_str(), self->m_onlineId.c_str()) == 0) {
			others.erase(it);
			break;
		}
	}
	return others;
}

bool RecipientView::CanAddMember()
{
	vector<intrusive_ptr<Address> > others = GetOtherMembers(m_members);

	if (others.size() + m_groupMembers.size() >= MAX_MEMBERS) {
		UpdateOkButton();
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, MAIL_ERROR_TOO_MANY_MEMBERS, 0, intrusive_ptr<RefObj>(NULL));
		return false;
	}
	return true;
}

/* Add one who is neither chosen yet nor in the group */
void RecipientView::AddRecipient(const string &onlineId, intrusive_ptr<Address> address)
{
	if (onlineId.size() == 0) {
		UpdateOkButton();
		return;
	}

	if (CanAddMember()) {
		for (vector<intrusive_ptr<Address> >::iterator it = m_members.begin();
		     it != m_members.end(); ++it) {
			if (sce_paf_strcasecmp((*it)->m_onlineId.c_str(), onlineId.c_str()) == 0) {
				UpdateOkButton();
				return;
			}
		}
		for (vector<intrusive_ptr<Address> >::iterator it = m_groupMembers.begin();
		     it != m_groupMembers.end(); ++it) {
			if (sce_paf_strcasecmp((*it)->m_onlineId.c_str(), onlineId.c_str()) == 0) {
				UpdateOkButton();
				return;
			}
		}
		AddMember(onlineId, address);
	}
}

void RecipientView::CheckRecipient(const string &onlineId)
{
	if (onlineId.size() != 0) {
		if (!IsValidOnlineId(onlineId.c_str())) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				10, MAIL_ERROR_INVALID_ONLINE_ID, 0, intrusive_ptr<RefObj>(NULL));
		} else {
			ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_wait, 0, 0, 0, 0,
					     false, 0, 100, 0);
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestCheckSingleRecipient(
				onlineId, true);
		}
	}
}

void RecipientView::OnRecipientChecked(intrusive_ptr<NetworkRequest> request)
{
	if (request.get() == NULL || (request->m_flags & 2) != 0)
		return;

	int32_t result = request->m_result;
	if (result == 0 || result == MAIL_ERROR_NET_DISCONNECTED) {
		intrusive_ptr<ValueBox<vector<string> > > checked(
			static_cast<ValueBox<vector<string> > *>(request->GetObjArg(0).get()));

		if (checked.get() != NULL) {
			for (vector<string>::iterator it = checked->m_value.begin();
			     it != checked->m_value.end(); ++it)
				AddRecipient(*it, intrusive_ptr<Address>(NULL));
		}
	} else if (result == SCE_NP_COMMUNITY_SERVER_ERROR_NO_SUCH_USER_NPID) {
		intrusive_ptr<ValueBox<vector<string> > > failed(
			static_cast<ValueBox<vector<string> > *>(request->GetObjArg(1).get()));

		if (failed.get() != NULL) {
			vector<string> args;
			args.push_back(failed->m_value[0]);

			ValueBox<vector<string> > *box = new ValueBox<vector<string> >(args);
			if (box != NULL)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_WRONG_ONLINE_ID, 0, box);
		}
	} else if (result == MAIL_ERROR_BLOCKED_USER) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, MAIL_ERROR_BLOCKED_USER, 0, intrusive_ptr<RefObj>(NULL));
	} else {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(10, result, 0,
								       intrusive_ptr<RefObj>(NULL));
	}
}

int32_t RecipientView::OnEvent(intrusive_ptr<MailEvent> event)
{
	switch (event->m_eventId) {
	case 3:
		if ((m_viewFlags & 1) != 0) {
			intrusive_ptr<NetworkRequest> request = static_pointer_cast<NetworkRequest>(event->GetObj());

			if (request.get() != NULL &&
			    request->m_reqType == NetworkRequest::REQ_CHECK_RECIPIENT) {
				OnRecipientChecked(request);
				MailDialogBase::CloseDialogById(0x201);
			}
		}
		break;
	case 13:
		if (event->m_valueA == GetViewId() && event->m_valueB == 2) {
			intrusive_ptr<LaunchParam> param = static_pointer_cast<LaunchParam>(event->GetObj());
			ProcessLaunchParam(param);
		}
		break;
	case 39:
		if ((m_viewFlags & 1) != 0) {
			vector<intrusive_ptr<Address> > chosen(
				intrusive_ptr<ValueBox<vector<intrusive_ptr<Address> > > >(
					static_cast<ValueBox<vector<intrusive_ptr<Address> > > *>(
						event->GetObj().get()))
					->m_value);
			int32_t chosenNum = chosen.size();

			if (event->m_valueB == 2) {
				for (int32_t i = 0; i < chosenNum; ++i)
					CheckRecipient(chosen[i]->m_onlineId);
			} else {
				for (int32_t i = 0; i < chosenNum; ++i)
					AddRecipient(chosen[i]->m_onlineId, chosen[i]);
			}
		}
		break;
	case 40:
		for (vector<intrusive_ptr<Address> >::iterator it = m_members.begin();
		     it != m_members.end(); ++it)
			UpdateMemberItem(*it);
		break;
	case 45:
	case 46:
		if (PsnMailPlugin::GetInstance()->m_networkMgr.IsSignedIn())
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				40, 0, 0, intrusive_ptr<RefObj>(NULL));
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

void RecipientView::AddMembersToGroup()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 7, 0, intrusive_ptr<RefObj>(NULL));

	vector<string> memberIds;
	for (size_t i = 0; i < m_members.size(); ++i)
		memberIds.push_back(string(m_members[i]->m_onlineId.c_str()));
	AddMemberTask::Submit(GetCurrentGroup(), memberIds);
}

/* The message view opens with a draft of a group, or one the chosen members are in already */
void RecipientView::CreateGroup()
{
	wstring title(L"");
	intrusive_ptr<GroupInfo> group = GetCurrentGroup();

	if (group.get() != NULL && group->m_groupId == 0) {
		intrusive_ptr<Address> self =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		int32_t otherNum = 0;

		for (vector<intrusive_ptr<Address> >::iterator it = m_members.begin();
		     it != m_members.end(); ++it) {
			if (self->m_onlineId != (*it)->m_onlineId)
				++otherNum;
		}
		if (otherNum > 1)
			title = group->m_title;
	}

	intrusive_ptr<GroupInfo> draft =
		PsnMailPlugin::GetInstance()->GetAccount()->CreateDraftGroup(m_members);
	if (draft.get() != NULL && draft->m_groupId == 0)
		draft->m_title = wstring(title);
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 7, 0,
							       draft);
}

int32_t RecipientView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	if (type == ui::ButtonBase::CB_BTN_DECIDE) {
		switch (widget->m_name.GetIDHash()) {
		case rco::button_footer_left:
			PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
				13, 7, 1, intrusive_ptr<RefObj>(NULL));
			if (m_isNewGroup == true) {
				intrusive_ptr<GroupInfo> group = GetCurrentGroup();

				if (group.get() != NULL && group->m_groupId == 0)
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						11, 7, 0, intrusive_ptr<RefObj>(NULL));
				else
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						11, 3, 0, intrusive_ptr<RefObj>(NULL));
			} else {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					11, 7, 0, intrusive_ptr<RefObj>(NULL));
			}
			break;
		case rco::button_footer_right:
			if (m_members.size() == 0)
				break;
			if (m_isNewGroup == true) {
				CreateGroup();
			} else {
				intrusive_ptr<GroupInfo> group = GetCurrentGroup();

				if (group.get() != NULL) {
					if (group->m_isMarked == true) {
						for (vector<intrusive_ptr<Address> >::iterator it =
							     m_members.begin();
						     it != m_members.end(); ++it) {
							group->AddMember(*it);
							group->AddMemberId((*it)->m_onlineId);
						}
						PsnMailPlugin::GetInstance()
							->m_eventMgr.PostMainEvent(
								11, 7, 0, intrusive_ptr<RefObj>(NULL));
					} else {
						AddMembersToGroup();
					}
				} else {
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						11, 3, 0, intrusive_ptr<RefObj>(NULL));
				}
			}
			break;
		case rco::button_item: {
			ui::ListItem *item = FindParentListItem(widget);
			if (item == NULL)
				break;

			ui::Widget *text = item->FindChild(IDParam(rco::text_online_id), 0);
			if (text != NULL) {
				uint32_t textIds[1] = { rco::msg_delete };
				vector<PopupListItemData> items;

				for (int32_t i = 0; i < 1; ++i) {
					PopupListItemData data;

					data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(textIds[i]));
					data.userValue = textIds[i];
					items.push_back(data);
				}
				OpenPopupMenu(this, text, items, 3, wstring(L""), -1, 40.0f, 288);
			}
			break;
		}
		case rco::button_item_add_member:
			OpenAddMenu();
			break;
		case rco::plane_avatar_icon: {
			ui::ListItem *item = FindParentListItem(widget);
			intrusive_ptr<Address> member = m_members[item->GetCellIndex()];

			ProfileDialog::OpenForAddress(
				member, FindWidget<ui::Button>(item, IDParam(rco::button_item)));
			break;
		}
		}
	}
	return 0;
}

int32_t RecipientView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj> data)
{
	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));

	if (base == NULL)
		return 0;
	if (PsnMailPlugin::GetInstance()->m_plugin == NULL)
		return 0;
	if (OpenTemplate(base, IDParam(rco::root_group_member_template)) != 0)
		return 0;

	m_page = FindWidget<ui::Plane>(base, IDParam(rco::root_group_member));
	if (m_page == NULL)
		return 0;
	ClearGroupAvatarCaches(GetCurrentGroup());
	if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
		return 0;

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header == NULL)
		return 0;
	if (OpenHeaderTitle(header, IDParam(rco::msg_to), true) != 0)
		return 0;

	m_list = FindWidget<ui::ListView>(m_page, IDParam(rco::list_member));
	if (m_list == NULL)
		return 0;

	ItemFactory *factory = new ItemFactory(this);
	if (factory == NULL)
		return 0;
	SetupListView(m_list, factory, math::v2(100.0f, 100.0f), math::v4(0.0f, 80.0f, 0.0f, 0.0f),
		      GetViewId());
	SetScrollBarMargin(m_list, 9.0f, GetScrollBarBottomMargin(1), 12.0f);

	if (OpenTemplate(m_page, IDParam(rco::template_add_member_footer)) != 0)
		return 0;
	ui::Plane *footer = FindWidget<ui::Plane>(m_page, IDParam(rco::plane_add_member_footer));
	if (footer == NULL)
		return 0;
	m_list->InsertCell(1, 0, 1);

	uint32_t prevId = PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId();
	if (prevId == OnlineIdInputView::VIEW_ID) {
		size_t memberNum = m_members.size();
		for (size_t i = 0; i < memberNum; ++i)
			m_list->InsertCell(1, m_list->GetCellNum(1) - 1, 1);
		if (m_newOnlineId.size() != 0) {
			AddRecipient(m_newOnlineId, intrusive_ptr<Address>(NULL));
			m_newOnlineId.assign(static_cast<const char *>(NULL), 0);
		}
		m_list->SetFocus(1, m_list->GetCellNum(1) - 1, ui::ListView::FOCUS_ALIGN_TYPE_HEAD,
				 NULL);
		if ((GetCurrentGroup().get() != NULL && GetCurrentGroup()->m_groupId == 0) ||
		    m_isNewGroup)
			SetButtonText(footer, IDParam(rco::button_footer_right),
				      wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					      IDParam(rco::msg_ok))));
	} else {
		m_members.clear();

		intrusive_ptr<OnlineIdInputView> view =
			static_pointer_cast<OnlineIdInputView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(OnlineIdInputView::VIEW_ID));
		view->ClearOnlineId();

		if (prevId == 7) {
			if (GetCurrentGroup().get() != NULL && GetCurrentGroup()->m_groupId == 0) {
				vector<intrusive_ptr<Address> > members(
					GetCurrentGroup()->GetMembers());
				size_t memberNum = members.size();
				intrusive_ptr<Address> self =
					PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();

				for (size_t i = 0; i < memberNum; ++i) {
					intrusive_ptr<Address> member = members[i];

					if (sce_paf_strcmp(member->m_onlineId.c_str(),
							   self->m_onlineId.c_str()) != 0)
						AddMember(member->m_onlineId,
							  intrusive_ptr<Address>(NULL));
				}
				m_list->SetFocus(1, m_list->GetCellNum(1) - 1,
						 ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
				SetButtonText(
					footer, IDParam(rco::button_footer_right),
					wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(rco::msg_ok))));
			} else {
				m_groupMembers.clear();
				m_isNewGroup = false;

				vector<intrusive_ptr<Address> > members(
					GetCurrentGroup()->GetMembers());
				size_t memberNum = members.size();
				intrusive_ptr<Address> self =
					PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();

				for (size_t i = 0; i < memberNum; ++i) {
					intrusive_ptr<Address> member = members[i];

					if (sce_paf_strcmp(member->m_onlineId.c_str(),
							   self->m_onlineId.c_str()) != 0)
						m_groupMembers.push_back(member);
				}
			}
		} else {
			if (GetCurrentGroup().get() != NULL && GetCurrentGroup()->m_groupId == 0)
				GetCurrentGroup()->m_title = wstring(L"");
			m_groupMembers.clear();
			m_isNewGroup = true;
			SetButtonText(footer, IDParam(rco::button_footer_right),
				      wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					      IDParam(rco::msg_ok))));
		}
		OpenAddMenu();
	}

	intrusive_ptr<LaunchParam> launch = static_pointer_cast<LaunchParam>(data);
	if (launch.get() != NULL)
		ProcessLaunchParam(launch);
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	UpdateOkButton();
	static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID))->SetCornerButtonsVisible(
		false);
	return 1;
}

void RecipientView::OnOpenDone()
{
}

int32_t RecipientView::OnClose(uint32_t)
{
	PsnMailPlugin::GetInstance()->m_networkMgr.CancelRequests(
		NetworkRequest::REQ_CHECK_RECIPIENT, intrusive_ptr<RefObj>(NULL));
	ClosePickers();
	return 1;
}

intrusive_ptr<ViewTransition> RecipientView::CreateTransition(uint32_t fromId, uint32_t toId)
{
	if (toId == GetViewId()) {
		if (fromId == OnlineIdInputView::VIEW_ID)
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		return intrusive_ptr<ViewTransition>(new PageSlideInTransition(3));
	}
	if (toId == OnlineIdInputView::VIEW_ID)
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(3));
}

void RecipientView::RemoveMember(int32_t index)
{
	vector<intrusive_ptr<Address> >::iterator it = m_members.begin() + index;

	if (it != m_members.end()) {
		m_members.erase(it);
		m_list->DeleteCell(1, index, 1);
		UpdateOkButton();
	}
}

void RecipientView::OnMenuClose(ui::Widget *anchor, int32_t, int32_t value)
{
	switch (static_cast<uint32_t>(value)) {
	case rco::msg_friends:
		if (CanAddMember() == true) {
			PauseInput();

			vector<intrusive_ptr<Address> > members = GetOtherMembers(m_members);
			int32_t groupMemberNum = m_groupMembers.size();
			for (int32_t i = 0; i < groupMemberNum; ++i)
				members.push_back(m_groupMembers[i]);
			FriendSelectTask::SubmitWithAddresses(1, members, false);
		}
		break;
	case rco::msg_online_id:
		if (CanAddMember() == true)
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, OnlineIdInputView::VIEW_ID, 0, intrusive_ptr<RefObj>(NULL));
		break;
	case rco::msg_shared_play_history:
		if (CanAddMember() == true) {
			PauseInput();
			FriendSelectTask::Submit(2, false, intrusive_ptr<RefObj>(NULL), 0);
		}
		break;
	case rco::msg_party_party:
		if (CanAddMember() == true) {
			PauseInput();

			vector<intrusive_ptr<Address> > members = GetOtherMembers(m_members);
			int32_t groupMemberNum = m_groupMembers.size();
			for (int32_t i = 0; i < groupMemberNum; ++i)
				members.push_back(m_groupMembers[i]);
			FriendSelectTask::SubmitWithAddresses(4, members, true);
		}
		break;
	case rco::msg_delete: {
		ui::ListItem *item = FindParentListItem(anchor);
		if (item != NULL)
			RemoveMember(item->GetCellIndex());
		break;
	}
	default:
		UpdateOkButton();
		break;
	}
}

/* The last item adds members, the others are those chosen */
ui::ListItem *RecipientView::ItemFactory::Create(CreateParam &param)
{
	ui::ListItem *item = NULL;

	if (param.m_segment == 1) {
		PsnMailPlugin::GetInstance();
		if (param.m_cell == param.m_list_view->GetCellNum(1) - 1) {
			OpenTemplate(param.m_parent, IDParam(rco::template_item_add_member));
			item = static_cast<ui::ListItem *>(
				param.m_parent->FindChild(IDParam(rco::item_add_member), 0));

			ui::Button *button =
				FindWidget<ui::Button>(item, IDParam(rco::button_item_add_member));
			button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, m_view, false);
		} else {
			OpenTemplate(param.m_parent, IDParam(rco::template_item_member));
			item = static_cast<ui::ListItem *>(
				param.m_parent->FindChild(IDParam(rco::item_member), 0));

			char name[0x10];
			sce_paf_snprintf(name, sizeof(name), "Item%p", item);
			item->SetName(string(name));

			ui::Plane *bg = FindWidget<ui::Plane>(item, IDParam(rco::plane_item_bg));
			ui::Button *button = FindWidget<ui::Button>(item, IDParam(rco::button_item));
			ui::Button *avatar =
				FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
			ui::Text *text = FindWidget<ui::Text>(item, IDParam(rco::text_online_id));
			ui::Plane *panel = FindWidget<ui::Plane>(item, IDParam(rco::plane_item_panel));

			intrusive_ptr<Address> member;
			if (static_cast<size_t>(param.m_cell) < m_view->m_members.size())
				member = m_view->m_members[param.m_cell];
			if (member.get() != NULL) {
				text->SetString(Utf8ToWString(member->m_onlineId));
				member->SetAvatarWidget(avatar, intrusive_ptr<GroupInfo>(NULL));
				bg->SetColor(GetColorVector(member->m_color));
				member->LoadAvatarImage(panel);
				if (member->m_avatarState == 2)
					avatar->EnableEvent(0x440);
				else
					avatar->DisableEvent(0x440);
			}
			button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, m_view, true);
			avatar->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, m_view, true);

			{
				ui::Button *avatarButton = FindWidget<ui::Button>(
					item, IDParam(rco::plane_avatar_icon));
				avatarButton->m_not_hit_target = true;
			}
			{
				ui::Button *itemButton =
					FindWidget<ui::Button>(item, IDParam(rco::button_item));
				itemButton->SetFocusDirectionWidget(
					2, item->FindChild(IDParam(rco::plane_avatar_icon), 0));
			}
			{
				ui::Button *avatarButton = FindWidget<ui::Button>(
					item, IDParam(rco::plane_avatar_icon));
				avatarButton->SetFocusDirectionWidget(
					3, item->FindChild(IDParam(rco::button_item), 0));
			}
		}
	}
	return item;
}

} /* namespace mail */
