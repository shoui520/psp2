/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * AddressListPage (Page 7, 0xFB43BBEF): recipient list editor supporting adding
 * via Friends / Contacts / Online ID / Party popup menu and removing rows.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_text.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include "si_common.h"

namespace si_dlg {

AddressListPage::AddressListPage()
	: m_isFixedRecipients(false),
	  m_maxRecipients(0),
	  m_listView(NULL),
	  m_okBtn(NULL)
{
	m_stateFlags |= 2u;
}

AddressListPage::~AddressListPage()
{
}

void AddressListPage::UpdateAddRowVisibility(bool show, paf::ui::Widget *addItem)
{
	if (m_listView == NULL)
		return;

	paf::math::v4 cellSize = m_listView->GetCellSize(1, 0);
	if (show) {
		cellSize.set_y(80.0f);
		m_listView->SetCellSize(1, 0, cellSize);
		if (addItem != NULL)
			addItem->Show(0xff, NULL, NULL, 0.0f);
	} else {
		cellSize.set_y(0.0f);
		if (addItem != NULL)
			addItem->Hide(0xff, NULL, NULL, 0.0f);
		m_listView->SetCellSize(1, 0, cellSize);
	}
}

void AddressListPage::AddRecipient(const IntrusivePtr<UserItem> &user)
{
	if (user.Get() == NULL)
		return;

	bool found = false;
	for (SceSize i = 0; i < m_recipients.size(); ++i) {
		if (m_recipients[i].Get() == user.Get()) {
			found = true;
			break;
		}
	}

	if (!found) {
		m_recipients.push_back(user);
		SceInt32 cellCount = m_listView->GetCellNum(0);
		m_listView->InsertCell(0, cellCount, 1);

		if (static_cast<SceUInt32>(m_listView->GetCellNum(0)) >= m_maxRecipients) {
			paf::ui::ListItem *addItem =
				SI_FIND_CHILD_CAST(m_listView, 0xC88EA3E3u, paf::ui::ListItem);
			UpdateAddRowVisibility(false, addItem);
		}
	}

	if (!m_recipients.empty() && m_okBtn != NULL)
		m_okBtn->Enable(false);
}

paf::ui::ListItem *AddressListPage::CreateListItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::Plugin::TemplateOpenParam tplParam;

	if (param.m_segment == 1) {
		plugin->TemplateOpen(param.m_parent, paf::IDParam(0x3202E41Du), tplParam);
		paf::ui::ListItem *item =
			SI_FIND_CHILD_CAST(param.m_parent, 0xC88EA3E3u, paf::ui::ListItem);
		if (item != NULL) {
			paf::ui::Button *btn =
				SI_FIND_CHILD_CAST(item, 0x68E4917Cu, paf::ui::Button);
			if (btn != NULL) {
				btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this,
						      true);
				btn->SetColor(kDefaultGrayColor, NULL, 0x10001, 0, 0.0f, NULL,
					      NULL);
				const wchar_t *str = plugin->GetString(paf::IDParam(0xF92C8D5Du));
				btn->SetString(paf::wstring(str != NULL ? str : L""));
			}
			bool canAdd = !m_isFixedRecipients &&
				      static_cast<SceUInt32>(m_listView->GetCellNum(0)) <
					      m_maxRecipients;
			UpdateAddRowVisibility(canAdd, item);
		}
		return item;
	}

	plugin->TemplateOpen(param.m_parent, paf::IDParam(0x7A76831Du), tplParam);
	paf::ui::Widget *w = param.m_parent->FindChild(paf::IDParam(0x23BB7D6Fu), 0);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(w);
	if (item != NULL) {
		char itemName[16];
		sce_paf_memset(itemName, 0, sizeof(itemName));
		sce_paf_snprintf(itemName, sizeof(itemName), "item%p", item);
		paf::string nameStr(itemName);
		item->m_name.SetID(nameStr);

		IntrusivePtr<UserItem> user = m_recipients[param.m_cell];

		paf::ui::CheckBox *checkBox =
			SI_FIND_CHILD_CAST(item, 0x98A50F4Au, paf::ui::CheckBox);
		if (checkBox != NULL)
			checkBox->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Text *nameText =
			SI_FIND_CHILD_CAST(item, 0xAC3D3E7Fu, paf::ui::Text);
		if (nameText != NULL)
			nameText->SetString(user->GetOnlineIdWide());

		paf::ui::Plane *avatar =
			SI_FIND_CHILD_CAST(item, 0x1509153Eu, paf::ui::Plane);
		paf::ui::Widget *banner = item->FindChild(paf::IDParam(0x0A104454u), 0);
		paf::ui::Button *rowBtn =
			SI_FIND_CHILD_CAST(item, 0x28EDD9ECu, paf::ui::Button);

		if (rowBtn != NULL) {
			if (m_isFixedRecipients)
				rowBtn->Disable(false);
			else
				rowBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this,
							 true);
		}
		user->ApplyToWidgets(plugin, avatar, NULL, banner, rowBtn);
	}
	return item;
}

void AddressListPage::DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param)
{
	if (param.m_item == NULL)
		return;

	if (param.m_segment == 1) {
		paf::ui::Button *btn =
			SI_FIND_CHILD_CAST(param.m_item, 0x68E4917Cu, paf::ui::Button);
		if (btn != NULL)
			btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
	} else {
		paf::ui::Button *btn =
			SI_FIND_CHILD_CAST(param.m_item, 0x28EDD9ECu, paf::ui::Button);
		if (btn != NULL)
			btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
	}
}

void AddressListPage::OnClose()
{
	if (m_listView != NULL)
		m_listView->Clear();
}

SceInt32 AddressListPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_id == EV_NET_FETCH_PROFILE_DONE && m_listView != NULL) {
		IntrusivePtr<UserItem> targetUser(static_cast<UserItem *>(ev->m_obj.Get()));
		paf::Plugin *plugin = GetApp()->GetPlugin();
		SceUInt32 genCount = m_listView->GetGeneratedNum();
		for (SceUInt32 i = 0; i < genCount; ++i) {
			paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			paf::ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL &&
			    static_cast<SceSize>(item->GetCellIndex()) < m_recipients.size()) {
				IntrusivePtr<UserItem> u = m_recipients[item->GetCellIndex()];
				if (u.Get() == targetUser.Get() && targetUser.Get() != NULL) {
					paf::ui::Widget *avatar =
						item->FindChild(paf::IDParam(0x1509153Eu), 0);
					paf::ui::Widget *banner =
						item->FindChild(paf::IDParam(0x0A104454u), 0);
					paf::ui::Widget *rowBtn =
						item->FindChild(paf::IDParam(0x28EDD9ECu), 0);
					targetUser->ApplyToWidgets(plugin, avatar, NULL, banner,
								   rowBtn);
				}
			}
		}
	}
	return 0;
}

int32_t AddressListPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;

	if (type != paf::ui::ButtonBase::CB_BTN_DECIDE)
		return 0;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	if (widget == NULL)
		return 0;

	SceUInt32 hash = widget->m_name.m_idhash;
	SiDialogApp *app = GetApp();

	if (hash == 0x78FD099Du) {
		IntrusivePtr<UserItemListPayload> payload(
			new UserItemListPayload(m_origRecipients));
		app->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_INV_SEND, 0,
					    IntrusivePtr<RefObj>(payload.Get()));
	} else if (hash == 0x68E4917Cu) {
		static const SceUInt32 kAddMenuResIds[4] = {
			0xEA8CF14Cu,
			0x3A77CD27u,
			0x40010FBFu,
			0x17A5DCF2u
		};
		paf::Plugin *plugin = app->GetPlugin();
		paf::vector<ShellPopupListItem> items;
		for (SceInt32 i = 0; i < 4; ++i) {
			ShellPopupListItem entry;
			const wchar_t *str = plugin->GetString(paf::IDParam(kAddMenuResIds[i]));
			entry.text = (str != NULL) ? str : L"";
			entry.value = static_cast<SceInt32>(kAddMenuResIds[i]);
			items.push_back(entry);
		}
		const wchar_t *title = plugin->GetString(paf::IDParam(0xF92C8D5Du));
		OpenPopupList(widget, items, 0, title, -1, 0, 50.0f);
	} else if (hash == 0x4D5E4140u) {
		IntrusivePtr<UserItemListPayload> payload(
			new UserItemListPayload(m_recipients));
		app->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_INV_SEND, 0,
					    IntrusivePtr<RefObj>(payload.Get()));
	} else if (hash == 0x28EDD9ECu) {
		paf::ui::Widget *parent = widget->m_parent;
		if (parent != NULL && parent->IsInherit(paf::ui::ListItem::TypeName())) {
			paf::Plugin *plugin = app->GetPlugin();
			paf::vector<ShellPopupListItem> items;
			ShellPopupListItem entry;
			const wchar_t *str = plugin->GetString(paf::IDParam(0xF1811D32u));
			entry.text = (str != NULL) ? str : L"";
			entry.value = static_cast<SceInt32>(0xF1811D32u);
			items.push_back(entry);
			OpenPopupList(parent, items, 3, NULL, -1, 288, 20.0f);
		}
	}
	return 0;
}

void AddressListPage::OnPopupResult(paf::ui::Widget *anchor, SceInt32 closeResult,
				    SceInt32 selectedValue)
{
	(void)closeResult;
	SiDialogApp *app = GetApp();

	switch (static_cast<SceUInt32>(selectedValue)) {
	case 0xF1811D32u:
		if (anchor != NULL && anchor->IsInherit(paf::ui::ListItem::TypeName())) {
			SceInt32 idx = static_cast<paf::ui::ListItem *>(anchor)->GetCellIndex();
			if (idx >= 0 && static_cast<SceSize>(idx) < m_recipients.size()) {
				m_recipients.erase(m_recipients.begin() + idx);
				m_listView->DeleteCell(0, idx, 1);
				paf::ui::Widget *addItem =
					m_listView->FindChild(paf::IDParam(0xC88EA3E3u), 0);
				if (addItem != NULL &&
				    !addItem->IsInherit(paf::ui::Widget::TypeName()))
					addItem = NULL;
				UpdateAddRowVisibility(true, addItem);
			}
		}
		break;

	case 0xEA8CF14Cu:
		app->SetAddedRecipients(m_recipients);
		app->GetEventMgr().PostMain(EV_APP_FINISH, 2);
		break;

	case 0x3A77CD27u:
		app->SetAddedRecipients(m_recipients);
		app->GetEventMgr().PostMain(EV_APP_FINISH, 3);
		break;

	case 0x40010FBFu:
		app->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ONLINE_ID);
		break;

	case 0x17A5DCF2u:
		app->SetAddedRecipients(m_recipients);
		app->GetEventMgr().PostMain(EV_APP_FINISH, 4);
		break;

	default:
		break;
	}
}

SceInt32 AddressListPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	SiDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	if (m_pageWidget == NULL) {
		const SceInvitationDialogParam &dp = app->GetParam();
		if (dp.mode == SCE_INVITATION_DIALOG_MODE_SEND && dp.dataParam != NULL) {
			const SceInvitationDialogAddressParam &ap =
				dp.dataParam->SendInfo.addressParam;
			if (ap.addressType == SCE_INVITATION_DIALOG_ADDRESS_TYPE_USERDISABLE)
				m_isFixedRecipients = true;
			SceUInt32 maxCount =
				ap.addressInfo.UserSelectEnableAddress.onlineIdsMaxCount;
			m_maxRecipients = (maxCount != 0) ? maxCount : 16;
		}

		paf::ui::Widget *scene = OpenPageDefault(GetPageResId());
		paf::Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(scene, paf::IDParam(0x17F9D2CCu), tplParam);

		m_pageWidget = SI_FIND_CHILD_CAST(scene, 0x30937126u, paf::ui::Plane);
		if (m_pageWidget == NULL)
			return 0;

		m_listView = SI_FIND_CHILD_CAST(m_pageWidget, 0xBAE2D3D8u, paf::ui::ListView);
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
			m_listView->SetSegmentLayoutType(
				1, paf::ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
			m_listView->InsertCell(1, 0, 1);
		}

		plugin->TemplateOpen(m_pageWidget, paf::IDParam(0x51057E17u), tplParam);
		paf::ui::Plane *hdr =
			SI_FIND_CHILD_CAST(m_pageWidget, 0xF801F00Eu, paf::ui::Plane);
		if (hdr != NULL) {
			paf::ui::PlaneButton *back =
				SI_FIND_CHILD_CAST(hdr, 0x0505EB40u, paf::ui::PlaneButton);
			if (back != NULL)
				back->Hide(0xff, NULL, NULL, 0.0f);

			paf::ui::Text *title =
				SI_FIND_CHILD_CAST(hdr, 0xE9FAA7B3u, paf::ui::Text);
			if (title != NULL) {
				const wchar_t *str = plugin->GetString(paf::IDParam(0xC81DD9FDu));
				title->SetString(paf::wstring(str != NULL ? str : L""));
			}
		}

		plugin->TemplateOpen(m_pageWidget, paf::IDParam(0xE5A84BC9u), tplParam);
		paf::ui::Plane *footer =
			SI_FIND_CHILD_CAST(m_pageWidget, 0xD8AFBB9Cu, paf::ui::Plane);
		if (footer != NULL) {
			paf::ui::Button *cancelBtn =
				SI_FIND_CHILD_CAST(footer, 0x78FD099Du, paf::ui::Button);
			if (cancelBtn != NULL) {
				if (m_isFixedRecipients)
					cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
				else
					cancelBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			}

			m_okBtn = SI_FIND_CHILD_CAST(footer, 0x4D5E4140u, paf::ui::Button);
			if (m_okBtn != NULL) {
				m_okBtn->Disable(true);
				m_okBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this,
							  true);
			}
		}
	}

	if (fromPageId == PAGE_ID_ONLINE_ID) {
		if (param.Get() != NULL) {
			IntrusivePtr<UserItem> user(static_cast<UserItem *>(param.Get()));
			AddRecipient(user);
		}
	} else if (fromPageId == PAGE_ID_NONE || fromPageId == PAGE_ID_INV_SEND) {
		SceInt32 existingCount = m_listView->GetCellNum(0);
		if (existingCount > 0) {
			m_listView->DeleteCell(0, 0, existingCount);
			m_recipients.clear();
			paf::ui::Widget *addItem =
				m_listView->FindChild(paf::IDParam(0xC88EA3E3u), 0);
			if (addItem != NULL && !addItem->IsInherit(paf::ui::Widget::TypeName()))
				addItem = NULL;
			UpdateAddRowVisibility(true, addItem);
		}

		SendState &ss = app->GetSendState();
		m_origRecipients = ss.m_recipients;
		for (SceSize i = 0; i < ss.m_addedRecipients.size(); ++i)
			AddRecipient(ss.m_addedRecipients[i]);
	}

	return 1;
}

SceInt32 AddressListPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace si_dlg */
