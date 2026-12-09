/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * AddressListPage (Page 7, 0x3E7586C1): recipient list editor supporting adding
 * via Friends / Contacts / Online ID / Party popup menu and removing rows.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include "gcd_common.h"

namespace gcd_dlg {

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
				GCD_FIND_CHILD_CAST(m_listView, 0x474B510Eu, paf::ui::ListItem);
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
		plugin->TemplateOpen(param.m_parent, paf::IDParam(0x27ECC1E4u), tplParam);
		paf::ui::ListItem *item =
			GCD_FIND_CHILD_CAST(param.m_parent, 0x474B510Eu, paf::ui::ListItem);
		if (item != NULL) {
			paf::ui::Button *btn =
				GCD_FIND_CHILD_CAST(item, 0x87F73564u, paf::ui::Button);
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

	plugin->TemplateOpen(param.m_parent, paf::IDParam(0x383ABDABu), tplParam);
	paf::ui::Widget *w = param.m_parent->FindChild(paf::IDParam(0x0EE9C6B8u), 0);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(w);
	if (item != NULL) {
		char itemName[16];
		sce_paf_memset(itemName, 0, sizeof(itemName));
		sce_paf_snprintf(itemName, sizeof(itemName), "item%p", item);
		paf::string nameStr(itemName);
		item->m_name.SetID(nameStr);

		IntrusivePtr<UserItem> user = m_recipients[param.m_cell];

		paf::ui::Text *nameText =
			GCD_FIND_CHILD_CAST(item, 0xBA430479u, paf::ui::Text);
		if (nameText != NULL)
			nameText->SetString(user->GetOnlineIdWide());

		paf::ui::Plane *avatar =
			GCD_FIND_CHILD_CAST(item, 0xF3EB1F42u, paf::ui::Plane);
		paf::ui::Widget *banner = item->FindChild(paf::IDParam(0xFD8E4BCBu), 0);
		paf::ui::Button *rowBtn =
			GCD_FIND_CHILD_CAST(item, 0x73AF1A36u, paf::ui::Button);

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
			GCD_FIND_CHILD_CAST(param.m_item, 0x87F73564u, paf::ui::Button);
		if (btn != NULL)
			btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
	} else {
		paf::ui::Button *btn =
			GCD_FIND_CHILD_CAST(param.m_item, 0x73AF1A36u, paf::ui::Button);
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
						item->FindChild(paf::IDParam(0xF3EB1F42u), 0);
					paf::ui::Widget *banner =
						item->FindChild(paf::IDParam(0xFD8E4BCBu), 0);
					paf::ui::Widget *rowBtn =
						item->FindChild(paf::IDParam(0x73AF1A36u), 0);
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
	GcdDialogApp *app = GetApp();

	if (hash == 0x89F781E3u) {
		IntrusivePtr<UserItemListPayload> payload(
			new UserItemListPayload(m_recipients));
		app->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_DATA_SEND, 0,
					    IntrusivePtr<RefObj>(payload.Get()));
	} else if (hash == 0x87F73564u) {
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
		OpenPopupList(widget, items, 0, title, -1, 0, 0.0f);
	} else if (hash == 0x73AF1A36u) {
		paf::ui::Widget *parent = widget->m_parent;
		if (parent != NULL && parent->IsInherit(paf::ui::ListItem::TypeName())) {
			paf::Plugin *plugin = app->GetPlugin();
			paf::vector<ShellPopupListItem> items;
			ShellPopupListItem entry;
			const wchar_t *str = plugin->GetString(paf::IDParam(0xF1811D32u));
			entry.text = (str != NULL) ? str : L"";
			entry.value = static_cast<SceInt32>(0xF1811D32u);
			items.push_back(entry);
			OpenPopupList(parent, items, 3, NULL, -1, 288, 0.0f);
		}
	} else if (hash == 0x19080866u) {
		IntrusivePtr<UserItemListPayload> payload(
			new UserItemListPayload(m_origRecipients));
		app->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_DATA_SEND, 0,
					    IntrusivePtr<RefObj>(payload.Get()));
	}
	return 0;
}

void AddressListPage::OnPopupResult(paf::ui::Widget *anchor, SceInt32 closeResult,
				    SceInt32 selectedValue)
{
	(void)closeResult;
	GcdDialogApp *app = GetApp();

	switch (static_cast<SceUInt32>(selectedValue)) {
	case 0xF1811D32u:
		if (anchor != NULL && anchor->IsInherit(paf::ui::ListItem::TypeName())) {
			SceInt32 idx = static_cast<paf::ui::ListItem *>(anchor)->GetCellIndex();
			if (idx >= 0 && static_cast<SceSize>(idx) < m_recipients.size()) {
				m_recipients.erase(m_recipients.begin() + idx);
				m_listView->DeleteCell(0, idx, 1);
				paf::ui::Widget *addItem =
					m_listView->FindChild(paf::IDParam(0x474B510Eu), 0);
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
	GcdDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	if (m_pageWidget == NULL) {
		m_pageWidget = OpenPageDefault(GetPageResId());

		const SceGameCustomDataDialogParam &dp = app->GetParam();
		if (dp.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND ||
		    dp.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL) {
			if (dp.dataParam != NULL) {
				const SceGameCustomDataDialogAddressParam &ap =
					(dp.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL)
						? dp.dataParam->SendUrlInfo.addressParam
						: dp.dataParam->SendInfo.addressParam;
				if (ap.addressType ==
				    SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_TYPE_USERDISABLE)
					m_isFixedRecipients = true;
				SceUInt32 maxCount =
					ap.addressInfo.UserSelectEnableAddress.onlineIdsMaxCount;
				m_maxRecipients = (maxCount != 0) ? maxCount : 16;
			}
		}

		paf::ui::Plane *root =
			GCD_FIND_CHILD_CAST(m_pageWidget, 0x4B0F9C5Fu, paf::ui::Plane);
		if (root == NULL)
			return 0;

		paf::Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(root, paf::IDParam(0x0921D9A3u), tplParam);

		m_listView = GCD_FIND_CHILD_CAST(root, 0x1627042Du, paf::ui::ListView);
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

		plugin->TemplateOpen(root, paf::IDParam(0x6CCBF889u), tplParam);
		paf::ui::Plane *hdr =
			GCD_FIND_CHILD_CAST(root, 0xC76C8002u, paf::ui::Plane);
		if (hdr != NULL) {
			paf::ui::PlaneButton *back =
				GCD_FIND_CHILD_CAST(hdr, 0x7CEDD8B1u, paf::ui::PlaneButton);
			if (back != NULL)
				back->Hide(0xff, NULL, NULL, 0.0f);

			paf::ui::Text *title =
				GCD_FIND_CHILD_CAST(hdr, 0x7F3D2562u, paf::ui::Text);
			if (title != NULL) {
				const wchar_t *str = plugin->GetString(paf::IDParam(0xC81DD9FDu));
				title->SetString(paf::wstring(str != NULL ? str : L""));
			}
		}

		plugin->TemplateOpen(root, paf::IDParam(0x3955ED62u), tplParam);
		paf::ui::Plane *footer =
			GCD_FIND_CHILD_CAST(root, 0x1F5541B6u, paf::ui::Plane);
		if (footer != NULL) {
			paf::ui::Button *cancelBtn =
				GCD_FIND_CHILD_CAST(footer, 0x19080866u, paf::ui::Button);
			if (cancelBtn != NULL) {
				if (m_isFixedRecipients)
					cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
				else
					cancelBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			}

			m_okBtn = GCD_FIND_CHILD_CAST(footer, 0x89F781E3u, paf::ui::Button);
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
	} else if (fromPageId <= PAGE_ID_DATA_SEND && fromPageId != PAGE_ID_ERROR_ONLY) {
		SceInt32 existingCount = m_listView->GetCellNum(0);
		if (existingCount > 0) {
			m_listView->DeleteCell(0, 0, existingCount);
			m_recipients.clear();
			paf::ui::Widget *addItem =
				m_listView->FindChild(paf::IDParam(0x474B510Eu), 0);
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

} /* namespace gcd_dlg */
