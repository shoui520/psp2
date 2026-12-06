/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * AddressListPage (pageId=7, res=0xFB43BBEF) - recipient list view & popup menu.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <popup_list.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kIdListView       = 0x73AF1A36u;
static const SceUInt32 kIdBtnBack        = 0x17A5DCF2u;
static const SceUInt32 kIdBtnOptions     = 0x3A77CD27u;
static const SceUInt32 kIdBtnDeleteRow   = 0x383ABDABu;
static const SceUInt32 kIdItemTemplate   = 0x0EE9C6B8u;
static const SceUInt32 kIdItemAvatar     = 0x27ECC1E4u;
static const SceUInt32 kIdItemOnlineId   = 0x474B510Eu;
static const SceUInt32 kIdEmptyText      = 0x87F73564u;
static const SceUInt32 kIdTitleText      = 0xF3EB1F42u;
static const SceUInt32 kIdHeaderCount    = 0xFD8E4BCBu;
static const SceUInt32 kStrAddOnlineId   = 0x0921D9A3u;
static const SceUInt32 kStrAddFriend     = 0x1627042Du;
static const SceUInt32 kStrDeleteAll     = 0x1F5541B6u;
static const SceUInt32 kStrDeleteConfirm = 0xEA8CF14Cu;

class AddressListPage;

class AddressListFactory : public paf::ui::listview::ItemFactory {
public:
	explicit AddressListFactory(AddressListPage *owner) : m_owner(owner) {}
	virtual ~AddressListFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Start(StartParam &param) { (void)param; }
	virtual void Stop(StopParam &param) { (void)param; }
	virtual void Dispose(DisposeParam &param) { (void)param; }

private:
	AddressListPage *m_owner;
};

class AddressListPage : public PopupPageBase {
public:
	AddressListPage()
		: m_listView(NULL),
		  m_backBtn(NULL),
		  m_optionsBtn(NULL),
		  m_emptyText(NULL),
		  m_countText(NULL),
		  m_factory(NULL),
		  m_segmentReady(false) {}

	virtual ~AddressListPage()
	{
		if (m_factory != NULL) {
			delete m_factory;
			m_factory = NULL;
		}
	}

	virtual SceInt32 GetPageId() const { return PAGE_ID_ADDRESS_LIST; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResAddressList); }

	paf::ui::ListItem *BuildRowItem(paf::ui::listview::ItemFactory::CreateParam &param)
	{
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (plugin == NULL || param.m_parent == NULL)
			return NULL;

		const paf::vector<IntrusivePtr<UserItem> > &users =
			GetApp()->GetSendState().m_selectedUsers;
		SceSize idx = static_cast<SceSize>(param.m_cell);
		if (idx >= users.size())
			return NULL;

		paf::Plugin::TemplateOpenParam tp;
		plugin->TemplateOpen(param.m_parent, paf::IDParam(kIdItemTemplate), tp);
		paf::ui::ListItem *row = static_cast<paf::ui::ListItem *>(
			param.m_parent->GetChild(
				static_cast<int32_t>(param.m_parent->m_children.size()) - 1));
		if (row == NULL)
			return NULL;

		char idBuf[32];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "item%p", row);

		IntrusivePtr<UserItem> user = users[idx];
		if (user.Get() != NULL) {
			paf::ui::Widget *nameW = row->FindChild(paf::IDParam(kIdItemOnlineId), 0);
			if (nameW != NULL) {
				paf::wstring ws;
				paf::common::Utf8ToUtf16(user->GetOnlineId(), &ws, 0);
				static_cast<paf::ui::Text *>(nameW)->SetString(ws);
			}

			paf::ui::Widget *avatarW = row->FindChild(paf::IDParam(kIdItemAvatar), 0);
			if (avatarW != NULL)
				user->ApplyAvatarToWidget(avatarW);

			paf::ui::Widget *delBtn = row->FindChild(paf::IDParam(kIdBtnDeleteRow), 0);
			if (delBtn != NULL) {
				if (GetApp()->IsAddressEditable()) {
					delBtn->Show(0xff, NULL, NULL, 0.0f);
					static_cast<paf::ui::ButtonBase *>(delBtn)->Enable(true);
					delBtn->AddEventListener(0x10000008, this);
				} else {
					delBtn->Hide(0xff, NULL, NULL, 0.0f);
					static_cast<paf::ui::ButtonBase *>(delBtn)->Enable(false);
				}
			}
		}

		return row;
	}

	void RebuildList()
	{
		const paf::vector<IntrusivePtr<UserItem> > &users =
			GetApp()->GetSendState().m_selectedUsers;

		if (m_countText != NULL) {
			char buf[32];
			sce_paf_snprintf(buf, sizeof(buf), "%u/%u",
					 static_cast<unsigned int>(users.size()),
					 static_cast<unsigned int>(GetApp()->GetMaxRecipients()));
			paf::string s(buf);
			paf::wstring ws;
			paf::common::Utf8ToUtf16(s, &ws, 0);
			static_cast<paf::ui::Text *>(m_countText)->SetString(ws);
		}

		if (m_listView != NULL) {
			m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));
			if (!users.empty()) {
				m_listView->InsertCell(0, 0, users.size());
				if (m_emptyText != NULL)
					m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
			} else if (m_emptyText != NULL) {
				m_emptyText->Show(0xff, NULL, NULL, 0.0f);
			}
		}
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;
		if (m_pageWidget == NULL)
			return;

		m_listView = static_cast<paf::ui::ListView *>(
			m_pageWidget->FindChild(paf::IDParam(kIdListView), 0));
		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnBack), 0);
		m_optionsBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnOptions), 0);
		m_emptyText = m_pageWidget->FindChild(paf::IDParam(kIdEmptyText), 0);
		m_countText = m_pageWidget->FindChild(paf::IDParam(kIdHeaderCount), 0);

		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(0x10000008, this);
		if (m_optionsBtn != NULL) {
			if (GetApp()->IsAddressEditable()) {
				m_optionsBtn->Show(0xff, NULL, NULL, 0.0f);
				static_cast<paf::ui::ButtonBase *>(m_optionsBtn)->Enable(true);
				m_optionsBtn->AddEventListener(0x10000008, this);
			} else {
				m_optionsBtn->Hide(0xff, NULL, NULL, 0.0f);
				static_cast<paf::ui::ButtonBase *>(m_optionsBtn)->Enable(false);
			}
		}

		if (m_listView != NULL) {
			if (m_factory == NULL)
				m_factory = new AddressListFactory(this);
			m_listView->SetItemFactory(m_factory);
			if (!m_segmentReady) {
				m_segmentReady = true;
				m_listView->InsertSegment(0, 1);
				m_listView->SetCellSizeDefault(0, paf::math::v4(960.0f, 80.0f, 0.0f, 0.0f));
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

		switch (ev->m_id) {
		case EV_NET_FETCH_PROFILE_DONE:
			RebuildList();
			break;
		case EV_ADDR_DELETE_ALL_CONFIRM:
			GetApp()->GetSendState().m_selectedUsers.clear();
			RebuildList();
			break;
		default:
			break;
		}
	}

	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
	{
		(void)ev;
		if (!IsActive() || type != 0x10000008 || self == NULL)
			return 0;

		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SceUInt32 id = w->m_name.GetIDHash();

		if (id == kIdBtnBack) {
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_OPEN, PAGE_ID_SEND);
			return 0;
		}

		if (id == kIdBtnOptions && GetApp()->IsAddressEditable()) {
			paf::Plugin *plugin = GetApp()->GetPlugin();
			paf::vector<ShellPopupListItem> items;

			ShellPopupListItem itOnline;
			sce_paf_memset(&itOnline, 0, sizeof(itOnline));
			itOnline.value = 1;
			if (plugin != NULL) {
				const wchar_t *labelOnline = plugin->GetString(paf::IDParam(kStrAddOnlineId));
				if (labelOnline != NULL)
					itOnline.text = labelOnline;
			}
			items.push_back(itOnline);

			ShellPopupListItem itFriend;
			sce_paf_memset(&itFriend, 0, sizeof(itFriend));
			itFriend.value = 2;
			if (plugin != NULL) {
				const wchar_t *labelFriend = plugin->GetString(paf::IDParam(kStrAddFriend));
				if (labelFriend != NULL)
					itFriend.text = labelFriend;
			}
			items.push_back(itFriend);

			if (!GetApp()->GetSendState().m_selectedUsers.empty()) {
				ShellPopupListItem itDelAll;
				sce_paf_memset(&itDelAll, 0, sizeof(itDelAll));
				itDelAll.value = 3;
				if (plugin != NULL) {
					const wchar_t *labelDelAll = plugin->GetString(paf::IDParam(kStrDeleteAll));
					if (labelDelAll != NULL)
						itDelAll.text = labelDelAll;
				}
				items.push_back(itDelAll);
			}

			OpenPopupList(m_optionsBtn, items);
			return 0;
		}

		if (id == kIdBtnDeleteRow && GetApp()->IsAddressEditable()) {
			paf::ui::Widget *parent = w->m_parent;
			if (parent != NULL) {
				paf::ui::Widget *nameW = parent->FindChild(paf::IDParam(kIdItemOnlineId), 0);
				if (nameW != NULL) {
					paf::wstring ws;
					static_cast<paf::ui::Text *>(nameW)->GetString(ws);
					paf::string oid;
					paf::common::Utf16ToUtf8(ws, &oid);
					if (GetApp()->GetSendState().RemoveRecipient(oid))
						RebuildList();
				}
			}
		}

		return 0;
	}

	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 result, SceInt32 value)
	{
		(void)anchor;
		if (result != 0)
			return;

		if (value == 1) {
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_OPEN, PAGE_ID_ONLINE_ID);
		} else if (value == 2) {
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_OPEN, PAGE_ID_ONLINE_ID);
		} else if (value == 3) {
			IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
			pl->m_dialogType = DIALOG_TYPE_MSG;
			pl->m_layout = SceCommonGuiDialog_6CD802FC;
			pl->m_msgResId = kStrDeleteConfirm;
			pl->m_okEventId = EV_ADDR_DELETE_ALL_CONFIRM;
			GetApp()->GetDialogMgr()->OpenDialog(pl);
		}
	}

private:
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_optionsBtn;
	paf::ui::Widget *m_emptyText;
	paf::ui::Widget *m_countText;
	AddressListFactory *m_factory;
	bool m_segmentReady;
};

paf::ui::ListItem *AddressListFactory::Create(CreateParam &param)
{
	if (m_owner == NULL)
		return NULL;
	return m_owner->BuildRowItem(param);
}

} /* namespace */

PageBase *CreateAddressListPage()
{
	return new AddressListPage();
}

} /* namespace si_dlg */
