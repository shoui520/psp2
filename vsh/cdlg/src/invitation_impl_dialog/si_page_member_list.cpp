/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * MemberListPage (Page 9, 0x66E41E43): displays session members with online ID,
 * platform badge (PS4 / PS Vita), avatar, and panel color.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_text.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include "si_common.h"

namespace si_dlg {

MemberListPage::MemberListPage()
	: m_listView(NULL)
{
}

MemberListPage::~MemberListPage()
{
}

void MemberListPage::SyncListView()
{
	if (m_listView == NULL)
		return;

	m_listView->BlockSync();

	paf::vector<IntrusivePtr<UserItem> > nextMembers =
		GetApp()->GetDataMgr()->GetSessionMembersSnapshot();
	paf::vector<IntrusivePtr<UserItem> > merged;

	SceSize oldCount = m_members.size();
	SceSize newCount = nextMembers.size();
	SceSize newIdx = 0;
	SceSize oldIdx = 0;

	while (newIdx < newCount && oldIdx < oldCount) {
		IntrusivePtr<UserItem> newUser = nextMembers[newIdx];
		IntrusivePtr<UserItem> oldUser = m_members[oldIdx];

		if (sce_paf_strcmp(newUser->m_onlineId.c_str(), oldUser->m_onlineId.c_str()) == 0) {
			if (oldUser->GetMemberRole() != newUser->GetMemberRole()) {
				m_listView->DeleteCell(0, static_cast<SceInt32>(newIdx), 1);
				m_listView->InsertCell(0, static_cast<SceInt32>(newIdx), 1);
			}
			merged.push_back(newUser);
			++newIdx;
			++oldIdx;
		} else {
			bool stillPresent = false;
			for (SceSize k = 0; k < newCount; ++k) {
				if (sce_paf_strcmp(nextMembers[k]->m_onlineId.c_str(),
						   oldUser->m_onlineId.c_str()) == 0) {
					stillPresent = true;
					break;
				}
			}
			if (stillPresent) {
				merged.push_back(newUser);
				m_listView->InsertCell(0, static_cast<SceInt32>(newIdx), 1);
				++newIdx;
			} else {
				m_listView->DeleteCell(0, static_cast<SceInt32>(newIdx), 1);
				++oldIdx;
			}
		}
	}

	while (newIdx < newCount) {
		merged.push_back(nextMembers[newIdx]);
		m_listView->InsertCell(0, static_cast<SceInt32>(newIdx), 1);
		++newIdx;
	}

	while (oldIdx < oldCount) {
		m_listView->DeleteCell(0, static_cast<SceInt32>(newIdx), 1);
		++oldIdx;
	}

	m_members = merged;
	m_listView->UnblockSync();
}

SceInt32 MemberListPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	if (!IsActive())
		return 0;

	if (ev->m_id == EV_NET_FETCH_PROFILE_DONE) {
		IntrusivePtr<UserItem> targetUser(static_cast<UserItem *>(ev->m_obj.Get()));
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (m_listView != NULL) {
			SceUInt32 genCount = m_listView->GetGeneratedNum();
			for (SceUInt32 i = 0; i < genCount; ++i) {
				paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
				paf::ui::ListItem *item =
					m_listView->GetListItem(pos.m_segment, pos.m_cell);
				if (item != NULL &&
				    static_cast<SceSize>(item->GetCellIndex()) < m_members.size()) {
					IntrusivePtr<UserItem> u = m_members[item->GetCellIndex()];
					if (u.Get() == targetUser.Get() && targetUser.Get() != NULL) {
						paf::ui::Plane *avatar = SI_FIND_CHILD_CAST(
							item, 0xC194A5D5u, paf::ui::Plane);
						paf::ui::Widget *banner =
							item->FindChild(paf::IDParam(0x9A9AF90Du), 0);
						paf::ui::ListItem *colorItem = SI_FIND_CHILD_CAST(
							item, 0x58B39DAEu, paf::ui::ListItem);
						targetUser->ApplyToWidgets(
							plugin, avatar, NULL, banner, colorItem);
					}
				}
			}
		}
	} else if (ev->m_id == EV_TASK_DETAIL_DONE) {
		SyncListView();
	}
	return 0;
}

int32_t MemberListPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
		if (widget != NULL && widget->m_name.m_idhash == 0x0505EB40u) {
			if (m_entry.Get() != NULL) {
				GetApp()->GetEventMgr().PostMain(
					EV_PAGE_ACTIVATE, PAGE_ID_INV_DETAIL, 0,
					IntrusivePtr<RefObj>(m_entry.Get()));
			}
		}
	}
	return 0;
}

void MemberListPage::OnClose()
{
	if (m_listView != NULL)
		m_listView->Clear();
}

paf::ui::ListItem *MemberListPage::CreateListItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(param.m_parent, paf::IDParam(0x0A7A04C4u), tplParam);

	paf::ui::Widget *w = param.m_parent->FindChild(paf::IDParam(0xF18A9EC4u), 0);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(w);
	if (item != NULL) {
		char itemName[16];
		sce_paf_memset(itemName, 0, sizeof(itemName));
		sce_paf_snprintf(itemName, sizeof(itemName), "item%p", item);
		paf::string nameStr(itemName);
		item->m_name.SetID(nameStr);

		IntrusivePtr<UserItem> user = m_members[param.m_cell];

		paf::ui::Text *nameText =
			SI_FIND_CHILD_CAST(item, 0xCBE73C7Au, paf::ui::Text);
		if (nameText != NULL)
			nameText->SetString(user->GetOnlineIdWide());

		paf::ui::Plane *ps4Icon =
			SI_FIND_CHILD_CAST(item, 0xC35130ECu, paf::ui::Plane);
		if ((user->GetMemberRole() & 2u) == 0 && ps4Icon != NULL)
			ps4Icon->DestroyWidget();

		paf::ui::Plane *vitaIcon =
			SI_FIND_CHILD_CAST(item, 0x8056142Du, paf::ui::Plane);
		if ((user->GetMemberRole() & 1u) == 0 && vitaIcon != NULL)
			vitaIcon->DestroyWidget();

		paf::ui::Plane *avatar =
			SI_FIND_CHILD_CAST(item, 0xC194A5D5u, paf::ui::Plane);
		paf::ui::Widget *banner = item->FindChild(paf::IDParam(0x9A9AF90Du), 0);
		paf::ui::ListItem *colorItem =
			SI_FIND_CHILD_CAST(item, 0x58B39DAEu, paf::ui::ListItem);
		user->ApplyToWidgets(plugin, avatar, NULL, banner, colorItem);
	}
	return item;
}

void MemberListPage::DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param)
{
	(void)param;
}

SceInt32 MemberListPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	(void)fromPageId;

	m_entry = IntrusivePtr<SiInvitationEntry>(
		static_cast<SiInvitationEntry *>(param.Get()));

	if (m_pageWidget == NULL) {
		paf::Plugin *plugin = GetApp()->GetPlugin();
		paf::ui::Widget *scene = OpenPageDefault(GetPageResId());
		paf::Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(scene, paf::IDParam(0x0F046499u), tplParam);

		m_pageWidget = SI_FIND_CHILD_CAST(scene, 0x310FEAC1u, paf::ui::Plane);
		if (m_pageWidget == NULL)
			return 0;

		m_listView = SI_FIND_CHILD_CAST(m_pageWidget, 0x0718B0BAu, paf::ui::ListView);
		if (m_listView != NULL) {
			paf::math::v4 clearColor(0.0f, 0.0f, 0.0f, 0.0f);
			m_listView->SetColor(clearColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
			m_listView->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
			m_listView->SetItemFactory(new ListFactory(this));
			m_listView->ScePafWidget_40347A42(true);
			m_listView->InsertSegment(0, 2);
			m_listView->SetCellSizeDefault(0, paf::math::v4(0.0f, 80.0f, 0.0f, 0.0f));
			m_listView->SetGenerateMargin(paf::math::v2(100.0f, 100.0f));
			m_listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST);
		}

		plugin->TemplateOpen(m_pageWidget, paf::IDParam(0x51057E17u), tplParam);
		paf::ui::Plane *hdr =
			SI_FIND_CHILD_CAST(m_pageWidget, 0xF801F00Eu, paf::ui::Plane);
		if (hdr != NULL) {
			paf::ui::PlaneButton *back =
				SI_FIND_CHILD_CAST(hdr, 0x0505EB40u, paf::ui::PlaneButton);
			if (back != NULL)
				back->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this,
						       true);

			paf::ui::Text *title =
				SI_FIND_CHILD_CAST(hdr, 0xE9FAA7B3u, paf::ui::Text);
			if (title != NULL) {
				const wchar_t *str = plugin->GetString(paf::IDParam(0x06FA09E9u));
				title->SetString(paf::wstring(str != NULL ? str : L""));
				title->SetStyleAttribute(
					static_cast<paf::graph::TextStyleAttribute>(14), 0, 0,
					false);
			}
		}
	}

	SyncListView();
	return 1;
}

SceInt32 MemberListPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	m_members.clear();
	return 1;
}

} /* namespace si_dlg */
