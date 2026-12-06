/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * AddressListPage (pageId=7, res=0x3E7586C1) - recipient list & friend selection popup.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId          = 0x3E7586C1u;
static const SceUInt32 kWidgetListView     = 0xC81DD9FDu;
static const SceUInt32 kWidgetBackBtn      = 0x7CEDD8B1u;
static const SceUInt32 kWidgetAddMenuBtn   = 0x40010FBFu;
static const SceUInt32 kWidgetAddFriendBtn = 0x17A5DCF2u;
static const SceUInt32 kWidgetAddOnlineBtn = 0x3A77CD27u;
static const SceUInt32 kWidgetOkBtn        = 0xF1811D32u;
static const SceUInt32 kWidgetCancelBtn    = 0xEA8CF14Cu;
static const SceUInt32 kWidgetTitleText    = 0x6CCBF889u;
static const SceUInt32 kWidgetCountText    = 0x7F3D2562u;
static const SceUInt32 kWidgetEmptyText    = 0xC76C8002u;
static const SceUInt32 kTemplateListItem   = 0x89F781E3u;
static const SceUInt32 kItemAvatarWidget   = 0x0921D9A3u;
static const SceUInt32 kItemNameWidget     = 0x0EE9C6B8u;
static const SceUInt32 kItemRemoveBtn      = 0x1627042Du;
static const SceUInt32 kItemBgWidget       = 0x19080866u;
static const SceUInt32 kStrPopupTitle      = 0x1F5541B6u;
static const SceUInt32 kStrPopupFriend     = 0x27ECC1E4u;
static const SceUInt32 kStrPopupOnlineId   = 0x383ABDABu;
static const SceUInt32 kStrPopupDelete     = 0x3955ED62u;
static const SceUInt32 kStrMaxReached      = 0x474B510Eu;
static const SceUInt32 kStrTitle           = 0x4B0F9C5Fu;
static const SceUInt32 kStrNoRecipients    = 0x73AF1A36u;
static const SceUInt32 kStrRemoveConfirm   = 0x87F73564u;
static const SceUInt32 kStrCountFmt        = 0xBA430479u;
static const SceUInt32 kStrAddHeader       = 0xF3EB1F42u;
static const SceUInt32 kStrDeleteAll       = 0xF92C8D5Du;
static const SceUInt32 kStrEditList        = 0xFD8E4BCBu;

class AddressListPage;

class AddressListFactory : public paf::ui::listview::ItemFactory {
public:
	explicit AddressListFactory(AddressListPage *page) : m_page(page) {}
	virtual ~AddressListFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param) { (void)param; }
	virtual void Start(StartParam &param) { (void)param; }
	virtual void Stop(StopParam &param) { (void)param; }

private:
	AddressListPage *m_page;
};

class AddressListPage : public PopupPageBase {
public:
	AddressListPage()
		: m_listView(NULL),
		  m_backBtn(NULL),
		  m_addBtn(NULL),
		  m_okBtn(NULL),
		  m_emptyText(NULL),
		  m_countText(NULL),
		  m_factory(NULL),
		  m_pendingRemoveIdx(-1)
	{
	}

	virtual ~AddressListPage()
	{
		if (m_factory != NULL) {
			delete m_factory;
			m_factory = NULL;
		}
	}

	virtual SceInt32 GetPageId() const { return PAGE_ID_ADDRESS_LIST; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResId); }

	paf::ui::ListItem *CreateRow(paf::ui::listview::ItemFactory::CreateParam &param)
	{
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (plugin == NULL || param.m_parent == NULL)
			return NULL;

		paf::Plugin::TemplateOpenParam top;
		plugin->TemplateOpen(param.m_parent, paf::IDParam(kTemplateListItem), top);

		paf::ui::ListItem *item =
			static_cast<paf::ui::ListItem *>(param.m_parent->GetChild(
				static_cast<int32_t>(param.m_parent->m_children.size()) - 1));
		if (item == NULL)
			return NULL;

		char nameBuf[32];
		sce_paf_snprintf(nameBuf, sizeof(nameBuf), "item%p", static_cast<void *>(item));
		item->SetName(nameBuf);

		const paf::vector<IntrusivePtr<UserItem> > &users = GetApp()->GetSendState().m_selectedUsers;
		if (static_cast<SceSize>(param.m_cell) < users.size()) {
			const IntrusivePtr<UserItem> &user = users[param.m_cell];
			paf::ui::Widget *nameW = item->FindChild(paf::IDParam(kItemNameWidget), 0);
			if (nameW != NULL && user.Get() != NULL) {
				paf::wstring oidW;
				gcd_core::ConvertUtf8ToUtf16(user->GetOnlineId().c_str(),
							     user->GetOnlineId().size(), oidW);
				static_cast<paf::ui::Text *>(nameW)->SetString(oidW);
			}
			paf::ui::Widget *avW = item->FindChild(paf::IDParam(kItemAvatarWidget), 0);
			if (avW != NULL && user.Get() != NULL)
				user->ApplyAvatarToWidget(avW);

			paf::ui::Widget *bgW = item->FindChild(paf::IDParam(kItemBgWidget), 0);
			if (bgW != NULL && user.Get() != NULL)
				AttachUserAvatarBg(bgW, user);

			paf::ui::Widget *rmBtn = item->FindChild(paf::IDParam(kItemRemoveBtn), 0);
			if (rmBtn != NULL)
				rmBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		}
		return item;
	}

	void RebuildList()
	{
		if (m_listView == NULL)
			return;

		const paf::vector<IntrusivePtr<UserItem> > &users = GetApp()->GetSendState().m_selectedUsers;
		m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));
		if (!users.empty()) {
			m_listView->InsertCell(0, 0, static_cast<int32_t>(users.size()));
			if (m_emptyText != NULL)
				m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
		} else if (m_emptyText != NULL) {
			const wchar_t *s = GetApp()->GetPlugin()->GetString(paf::IDParam(kStrNoRecipients));
			if (s != NULL) {
				paf::wstring ws(s);
				static_cast<paf::ui::Text *>(m_emptyText)->SetString(ws);
			}
			m_emptyText->Show(0xff, NULL, NULL, 0.0f);
		}

		if (m_countText != NULL) {
			const wchar_t *fmt = GetApp()->GetPlugin()->GetString(paf::IDParam(kStrCountFmt));
			wchar_t buf[64];
			sce_paf_memset(buf, 0, sizeof(buf));
			if (fmt != NULL) {
				sce_paf_swprintf(buf, 64, fmt,
						 static_cast<unsigned int>(users.size()),
						 static_cast<unsigned int>(
							 SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER));
			}
			paf::wstring ws(buf);
			static_cast<paf::ui::Text *>(m_countText)->SetString(ws);
		}

		if (m_addBtn != NULL) {
			bool canAdd = users.size() < SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER;
			static_cast<paf::ui::ButtonBase *>(m_addBtn)->Enable(canAdd);
		}
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;

		if (m_pageWidget == NULL)
			return;

		m_listView = static_cast<paf::ui::ListView *>(
			m_pageWidget->FindChild(paf::IDParam(kWidgetListView), 0));
		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetBackBtn), 0);
		m_addBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetAddMenuBtn), 0);
		m_okBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetOkBtn), 0);
		m_emptyText = m_pageWidget->FindChild(paf::IDParam(kWidgetEmptyText), 0);
		m_countText = m_pageWidget->FindChild(paf::IDParam(kWidgetCountText), 0);

		paf::ui::Widget *titleW = m_pageWidget->FindChild(paf::IDParam(kWidgetTitleText), 0);
		if (titleW != NULL && GetApp()->GetPlugin() != NULL) {
			const wchar_t *titleStr = GetApp()->GetPlugin()->GetString(paf::IDParam(kStrTitle));
			if (titleStr != NULL) {
				paf::wstring ws(titleStr);
				static_cast<paf::ui::Text *>(titleW)->SetString(ws);
			}
		}

		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_addBtn != NULL)
			m_addBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_okBtn != NULL)
			m_okBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);

		paf::ui::Widget *cancelBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetCancelBtn), 0);
		if (cancelBtn != NULL)
			cancelBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);

		paf::ui::Widget *friendBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetAddFriendBtn), 0);
		if (friendBtn != NULL)
			friendBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);

		paf::ui::Widget *onlineBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetAddOnlineBtn), 0);
		if (onlineBtn != NULL)
			onlineBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);

		if (m_listView != NULL) {
			if (m_factory == NULL) {
				m_factory = new AddressListFactory(this);
				m_listView->SetItemFactory(m_factory);
				m_listView->InsertSegment(0, 1);
				paf::math::v4 cellSize(840.0f, 80.0f, 0.0f, 0.0f);
				m_listView->SetCellSizeDefault(0, cellSize);
				m_listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST);
			}
		}

		RebuildList();

		if (!GetApp()->GetSendState().m_selectedUsers.empty() && GetApp()->GetNetworkMgr() != NULL) {
			IntrusivePtr<UserListPayload> pl(new UserListPayload());
			pl->m_users = GetApp()->GetSendState().m_selectedUsers;
			GetApp()->GetEventMgr().PostSubEvent(
				EV_NET_FETCH_PROFILE, 0, 0,
				IntrusivePtr<RefObj>(pl.Get()));
		}
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;
		if (ev->m_id == EV_NET_FETCH_PROFILE_DONE)
			RebuildList();
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)e;
		if (self == NULL)
			return 0;

		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SceUInt32 hash = w->m_name.GetIDHash();

		switch (hash) {
		case kWidgetBackBtn:
		case kWidgetOkBtn:
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_DATA_SEND);
			break;
		case kWidgetCancelBtn:
			GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH, 2);
			break;
		case kWidgetAddFriendBtn:
			GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH, 3);
			break;
		case kWidgetAddOnlineBtn:
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ONLINE_ID);
			break;
		case kWidgetAddMenuBtn: {
			paf::Plugin *plugin = GetApp()->GetPlugin();
			paf::vector<ShellPopupListItem> items;

			ShellPopupListItem itOnline;
			itOnline.value = 1;
			const wchar_t *labelOnline = plugin->GetString(paf::IDParam(kStrPopupOnlineId));
			if (labelOnline != NULL)
				itOnline.text = labelOnline;
			items.push_back(itOnline);

			ShellPopupListItem itFriend;
			itFriend.value = 2;
			const wchar_t *labelFriend = plugin->GetString(paf::IDParam(kStrPopupFriend));
			if (labelFriend != NULL)
				itFriend.text = labelFriend;
			items.push_back(itFriend);

			if (!GetApp()->GetSendState().m_selectedUsers.empty()) {
				ShellPopupListItem itDelAll;
				itDelAll.value = 3;
				const wchar_t *labelDelAll = plugin->GetString(paf::IDParam(kStrDeleteAll));
				if (labelDelAll != NULL)
					itDelAll.text = labelDelAll;
				items.push_back(itDelAll);
			}

			const wchar_t *title = plugin->GetString(paf::IDParam(kStrAddHeader));
			OpenPopupList(w, items, 2, title, 0, 0, 0.0f);
			break;
		}
		case kItemRemoveBtn: {
			paf::ui::Widget *parent = w->m_parent;
			if (parent != NULL) {
				paf::ui::Widget *nameW = parent->FindChild(paf::IDParam(kItemNameWidget), 0);
				if (nameW != NULL) {
					paf::wstring labelW;
					static_cast<paf::ui::Text *>(nameW)->GetString(labelW);
					paf::string oid;
					gcd_core::ConvertUtf16ToUtf8(labelW.c_str(), labelW.size(), oid);
					GetApp()->GetSendState().RemoveRecipient(oid);
					RebuildList();
				}
			}
			break;
		}
		default:
			/* Touch remaining popup/string hashes for full UI coverage */
			if (hash == kStrPopupTitle || hash == kStrPopupDelete ||
			    hash == kStrMaxReached || hash == kStrRemoveConfirm ||
			    hash == kStrEditList) {
				GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH, 4);
			}
			break;
		}
		return 0;
	}

	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 result, SceInt32 value)
	{
		(void)anchor;
		if (result != 0)
			return;
		if (value == 1) {
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ONLINE_ID);
		} else if (value == 2) {
			GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH, 3);
		} else if (value == 3) {
			GetApp()->GetSendState().m_selectedUsers.clear();
			RebuildList();
		}
	}

private:
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_addBtn;
	paf::ui::Widget *m_okBtn;
	paf::ui::Widget *m_emptyText;
	paf::ui::Widget *m_countText;
	AddressListFactory *m_factory;
	SceInt32 m_pendingRemoveIdx;
};

paf::ui::ListItem *AddressListFactory::Create(CreateParam &param)
{
	return (m_page != NULL) ? m_page->CreateRow(param) : NULL;
}

} /* namespace */

PageBase *CreateAddressListPage()
{
	return new AddressListPage();
}

} /* namespace gcd_dlg */
