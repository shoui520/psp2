/*
 * AddressListPage (Page 6, 0xE3FABBCA): recipient list editor for
 * SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_SEND. Supports adding recipients via
 * Friends / Contacts / Online ID / Party popup menu and removing recipients.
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
#include "psm_proxy_common.h"

namespace psm_proxy {

AddressListPage::AddressListPage()
	: m_isFixedRecipients(false),
	  m_maxRecipients(16),
	  m_listView(NULL),
	  m_okBtn(NULL)
{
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

void AddressListPage::AddRecipient(const msg_api::IntrusivePtr<UserItem> &user)
{
	if (!user)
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
			paf::ui::Widget *addItem =
				m_listView->FindChild(paf::IDParam(0xC88EA3E3u), 0);
			if (addItem != NULL && !addItem->IsInherit(paf::ui::ListItem::TypeName()))
				addItem = NULL;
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
		paf::ui::Widget *w = param.m_parent->FindChild(paf::IDParam(0xC88EA3E3u), 0);
		paf::ui::ListItem *item = NULL;
		if (w != NULL && w->IsInherit(paf::ui::ListItem::TypeName()))
			item = static_cast<paf::ui::ListItem *>(w);

		if (item != NULL) {
			paf::ui::Widget *btn = item->FindChild(paf::IDParam(0x68E4917Cu), 0);
			if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName())) {
				btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this,
						      true);
				btn->SetColor(kDefaultGrayColor, NULL, 0x10001, 0, 0.0f, NULL,
					      NULL);
				const wchar_t *str = plugin->GetString(paf::IDParam(0xF92C8D5Du));
				static_cast<paf::ui::Button *>(btn)->SetString(
					paf::wstring(str != NULL ? str : L""));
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

		msg_api::IntrusivePtr<UserItem> user = m_recipients[param.m_cell];

		paf::ui::Widget *cb = item->FindChild(paf::IDParam(0x98A50F4Au), 0);
		if (cb != NULL && cb->IsInherit(paf::ui::CheckBox::TypeName()))
			cb->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Widget *nameText = item->FindChild(paf::IDParam(0xAC3D3E7Fu), 0);
		if (nameText != NULL && nameText->IsInherit(paf::ui::Text::TypeName()))
			static_cast<paf::ui::Text *>(nameText)->SetString(user->GetOnlineIdWide());

		paf::ui::Widget *avatar = item->FindChild(paf::IDParam(0x1509153Eu), 0);
		if (avatar != NULL && !avatar->IsInherit(paf::ui::Plane::TypeName()))
			avatar = NULL;
		paf::ui::Widget *banner = item->FindChild(paf::IDParam(0x0A104454u), 0);
		paf::ui::Widget *rowBtn = item->FindChild(paf::IDParam(0x28EDD9ECu), 0);
		if (rowBtn != NULL && !rowBtn->IsInherit(paf::ui::Button::TypeName()))
			rowBtn = NULL;

		if (rowBtn != NULL) {
			if (m_isFixedRecipients)
				static_cast<paf::ui::Button *>(rowBtn)->Disable(false);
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
		paf::ui::Widget *btn = param.m_item->FindChild(paf::IDParam(0x68E4917Cu), 0);
		if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName()))
			btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
	} else {
		paf::ui::Widget *btn = param.m_item->FindChild(paf::IDParam(0x28EDD9ECu), 0);
		if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName()))
			btn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
	}
}

void AddressListPage::OnClose()
{
	if (m_listView != NULL)
		m_listView->Clear();
}

SceInt32 AddressListPage::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_id == EV_NET_FETCH_PROFILE_DONE && m_listView != NULL) {
		UserItem *targetUser = static_cast<UserItem *>(ev->m_obj.Get());
		paf::Plugin *plugin = GetApp()->GetPlugin();
		SceUInt32 genCount = m_listView->GetGeneratedNum();
		for (SceUInt32 i = 0; i < genCount; ++i) {
			paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			paf::ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL &&
			    static_cast<SceSize>(item->GetCellIndex()) < m_recipients.size()) {
				msg_api::IntrusivePtr<UserItem> u =
					m_recipients[item->GetCellIndex()];
				if (u.Get() == targetUser && targetUser != NULL) {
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
	NpMessageDialogApp *app = GetApp();

	if (hash == 0x78FD099Du) {
		/* Cancel: restore original recipients and return to MessageSendPage */
		msg_api::IntrusivePtr<UserItemListPayload> payload(
			new UserItemListPayload(m_origRecipients));
		app->GetEventBus().PostMain(
			EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_SEND, 0,
			msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
	} else if (hash == 0x4D5E4140u) {
		/* OK: commit edited recipients to MessageSendPage */
		msg_api::IntrusivePtr<UserItemListPayload> payload(
			new UserItemListPayload(m_recipients));
		app->GetEventBus().PostMain(
			EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_SEND, 0,
			msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
	} else if (hash == 0x68E4917Cu) {
		/* Add recipient popup menu */
		static const SceUInt32 kAddMenuResIds[4] = {
			0xEA8CF14Cu, /* Friends */
			0x3A77CD27u, /* Contacts / Players Met */
			0x40010FBFu, /* Enter Online ID */
			0x17A5DCF2u  /* Party Members */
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
	} else if (hash == 0x28EDD9ECu) {
		/* Tap on recipient row -> Delete popup */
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
	}
	return 0;
}

void AddressListPage::OnPopupResult(paf::ui::Widget *anchor, SceInt32 closeResult,
				    SceInt32 selectedValue)
{
	(void)closeResult;
	NpMessageDialogApp *app = GetApp();

	switch (static_cast<SceUInt32>(selectedValue)) {
	case 0xF1811D32u:
		if (anchor != NULL && anchor->IsInherit(paf::ui::ListItem::TypeName())) {
			SceInt32 idx = static_cast<paf::ui::ListItem *>(anchor)->GetCellIndex();
			if (idx >= 0 && static_cast<SceSize>(idx) < m_recipients.size()) {
				m_recipients.erase(m_recipients.begin() + idx);
				m_listView->DeleteCell(0, idx, 1);
				paf::ui::Widget *addItem =
					m_listView->FindChild(paf::IDParam(0xC88EA3E3u), 0);
				UpdateAddRowVisibility(true, addItem);
			}
		}
		break;

	case 0xEA8CF14Cu:
		app->SetAddedRecipients(m_recipients);
		app->GetEventBus().PostMain(EV_APP_FINISH, 2);
		break;

	case 0x3A77CD27u:
		app->SetAddedRecipients(m_recipients);
		app->GetEventBus().PostMain(EV_APP_FINISH, 3);
		break;

	case 0x40010FBFu:
		app->GetEventBus().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ONLINE_ID);
		break;

	case 0x17A5DCF2u:
		app->SetAddedRecipients(m_recipients);
		app->GetEventBus().PostMain(EV_APP_FINISH, 4);
		break;

	default:
		break;
	}
}

SceInt32 AddressListPage::OnActivate(SceInt32 fromPageId,
				     msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	if (m_pageWidget == NULL) {
		const SceNpMessageDialogMessageSendParam *sp = app->GetParam().sendParam;
		if (sp != NULL) {
			if (sp->npIdsCount != 0)
				m_isFixedRecipients = true;
			m_maxRecipients = (sp->userSelectableNpIdsCount != 0) ?
				sp->userSelectableNpIdsCount : 16;
		}

		paf::Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = -1;
		openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
		paf::ui::Widget *scene = plugin->PageOpen(GetPageResId(), openParam);

		paf::Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(scene, paf::IDParam(0x17F9D2CCu), tplParam);

		paf::ui::Widget *root = scene->FindChild(paf::IDParam(0x30937126u), 0);
		if (root != NULL && root->IsInherit(paf::ui::Plane::TypeName()))
			m_pageWidget = root;
		if (m_pageWidget == NULL)
			return;

		paf::ui::Widget *emptyText =
			m_pageWidget->FindChild(paf::IDParam(0xEAC9DD84u), 0);
		if (emptyText != NULL && emptyText->IsInherit(paf::ui::Text::TypeName()))
			emptyText->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Widget *lv = m_pageWidget->FindChild(paf::IDParam(0xBAE2D3D8u), 0);
		if (lv != NULL && lv->IsInherit(paf::ui::ListView::TypeName()))
			m_listView = static_cast<paf::ui::ListView *>(lv);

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
			m_listView->SetSegmentLayoutType(1, paf::ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
			m_listView->InsertCell(1, 0, 1);
		}

		plugin->TemplateOpen(m_pageWidget, paf::IDParam(0x51057E17u), tplParam);
		paf::ui::Widget *hdr = m_pageWidget->FindChild(paf::IDParam(0xF801F00Eu), 0);
		if (hdr != NULL && hdr->IsInherit(paf::ui::Plane::TypeName())) {
			paf::ui::Widget *back = hdr->FindChild(paf::IDParam(0x0505EB40u), 0);
			if (back != NULL && back->IsInherit(paf::ui::PlaneButton::TypeName()))
				back->Hide(0xff, NULL, NULL, 0.0f);

			paf::ui::Widget *title = hdr->FindChild(paf::IDParam(0xE9FAA7B3u), 0);
			if (title != NULL && title->IsInherit(paf::ui::Text::TypeName())) {
				const wchar_t *str = plugin->GetString(paf::IDParam(0xC81DD9FDu));
				static_cast<paf::ui::Text *>(title)->SetString(
					paf::wstring(str != NULL ? str : L""));
			}
		}

		plugin->TemplateOpen(m_pageWidget, paf::IDParam(0xE5A84BC9u), tplParam);
		paf::ui::Widget *footer = m_pageWidget->FindChild(paf::IDParam(0xD8AFBB9Cu), 0);
		if (footer != NULL && footer->IsInherit(paf::ui::Plane::TypeName())) {
			paf::ui::Widget *cancelBtn =
				footer->FindChild(paf::IDParam(0x78FD099Du), 0);
			if (cancelBtn != NULL && cancelBtn->IsInherit(paf::ui::Button::TypeName())) {
				if (m_isFixedRecipients)
					cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
				else
					cancelBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			}

			paf::ui::Widget *ok = footer->FindChild(paf::IDParam(0x4D5E4140u), 0);
			if (ok != NULL && ok->IsInherit(paf::ui::Button::TypeName()))
				m_okBtn = static_cast<paf::ui::Button *>(ok);
			if (m_okBtn != NULL) {
				m_okBtn->Disable(true);
				m_okBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this,
							  true);
			}
		}
	}

	if (fromPageId == PAGE_ID_ONLINE_ID) {
		if (param) {
			msg_api::IntrusivePtr<UserItem> added(
				static_cast<UserItem *>(param.Get()));
			AddRecipient(added);
		}
	} else if (fromPageId == PAGE_ID_NONE || fromPageId == PAGE_ID_MESSAGE_SEND) {
		SceInt32 existing = m_listView->GetCellNum(0);
		if (existing > 0) {
			m_listView->DeleteCell(0, 0, existing);
			m_recipients.clear();
			paf::ui::Widget *addItem =
				m_listView->FindChild(paf::IDParam(0xC88EA3E3u), 0);
			UpdateAddRowVisibility(true, addItem);
		}

		m_origRecipients = app->GetSendState().m_recipients;
		const paf::vector<msg_api::IntrusivePtr<UserItem> > &added =
			app->GetSendState().m_addedRecipients;
		for (SceSize i = 0; i < added.size(); ++i)
			AddRecipient(added[i]);
	}
	return 1;
}

SceInt32 AddressListPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace psm_proxy */
