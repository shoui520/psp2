/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * OnlineIdInputPage (pageId=8, res=0xC66A325D) - manual Online ID entry & lookup.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kIdBtnCancel     = 0x74D14C19u;
static const SceUInt32 kIdBtnOk         = 0xB84276B7u;
static const SceUInt32 kIdTextBox       = 0x85535A09u;
static const SceUInt32 kIdDescText      = 0x083018A4u;
static const SceUInt32 kStrInvalidId    = 0x61E9A49Cu;
static const SceUInt32 kStrSelfId       = 0x632B6733u;
static const SceUInt32 kStrDuplicateId  = 0x780F5C22u;
static const SceUInt32 kStrNotFound     = 0xB4953820u;
static const SceUInt32 kStrBlocked      = 0xE38ABDC6u;

class OnlineIdInputPage : public PageBase {
public:
	OnlineIdInputPage()
		: m_textBox(NULL),
		  m_okBtn(NULL),
		  m_cancelBtn(NULL),
		  m_descText(NULL),
		  m_busy(false) {}

	virtual ~OnlineIdInputPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_ONLINE_ID; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResOnlineId); }

	void ShowInfoDialog(SceUInt32 msgResId)
	{
		IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
		pl->m_dialogType = DIALOG_TYPE_MSG;
		pl->m_layout = SceCommonGuiDialog_2A68B4A4;
		pl->m_msgResId = msgResId;
		pl->m_okEventId = EV_ONLINE_ID_ERROR_OK;
		GetApp()->GetDialogMgr()->OpenDialog(pl);
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;
		if (m_pageWidget == NULL)
			return;

		m_busy = false;
		m_pendingUser.Reset(NULL);

		m_textBox = static_cast<paf::ui::TextBox *>(
			m_pageWidget->FindChild(paf::IDParam(kIdTextBox), 0));
		m_okBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnOk), 0);
		m_cancelBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnCancel), 0);
		m_descText = m_pageWidget->FindChild(paf::IDParam(kIdDescText), 0);

		if (m_okBtn != NULL)
			m_okBtn->AddEventListener(0x10000008, this);
		if (m_cancelBtn != NULL)
			m_cancelBtn->AddEventListener(0x10000008, this);
		if (m_descText != NULL && GetApp()->GetPlugin() != NULL) {
			const wchar_t *hdr = GetApp()->GetPlugin()->GetString(paf::IDParam(0xB4953820u));
			const wchar_t *sub = GetApp()->GetPlugin()->GetString(paf::IDParam(0xE38ABDC6u));
			if (hdr != NULL && sub != NULL) {
				wchar_t descBuf[512];
				sce_paf_swprintf(descBuf, 512, L"%s\n%s", hdr, sub);
				paf::wstring ws(descBuf);
				static_cast<paf::ui::Text *>(m_descText)->SetString(ws);
			}
		}
		if (m_textBox != NULL) {
			paf::wstring empty;
			m_textBox->SetString(empty);
			m_textBox->AddEventListener(0x10000007, this);
			m_textBox->AddEventListener(0x1000000B, this);
			m_textBox->AddEventListener(0x1000000C, this);
		}
	}

	void ShowDetailedHelpText()
	{
		if (m_descText == NULL || GetApp()->GetPlugin() == NULL)
			return;
		paf::Plugin *plg = GetApp()->GetPlugin();
		const wchar_t *line0 = plg->GetString(paf::IDParam(0x61E9A49Cu));
		const wchar_t *line1 = plg->GetString(paf::IDParam(0x780F5C22u));
		const wchar_t *line2 = plg->GetString(paf::IDParam(0xF95C5E43u));
		if (line0 != NULL) {
			wchar_t buf[512];
			sce_paf_swprintf(buf, 512, L"%s\n\n%s%s\n%s%s\n%s%s",
					 line0,
					 line1 != NULL ? line1 : L"", L"",
					 line2 != NULL ? line2 : L"", L"",
					 L"", L"");
			paf::wstring ws(buf);
			static_cast<paf::ui::Text *>(m_descText)->SetString(ws);
		}
	}

	virtual void OnDeactivate(SceInt32 toPageId)
	{
		(void)toPageId;
		m_busy = false;
		m_pendingUser.Reset(NULL);
	}

	void SubmitOnlineId()
	{
		if (m_busy || m_textBox == NULL)
			return;

		paf::wstring input;
		m_textBox->GetString(input);

		paf::string normalized;
		if (!NormalizeOnlineId(input, normalized)) {
			ShowDetailedHelpText();
			ShowInfoDialog(kStrInvalidId);
			return;
		}

		const char *selfName = GetApp()->GetSelfNpId().handle.data;
		bool isSelf = (normalized.size() == sce_paf_strlen(selfName));
		for (SceSize i = 0; isSelf && i < normalized.size(); ++i) {
			char a = normalized[i];
			char b = selfName[i];
			if (a >= 'A' && a <= 'Z')
				a = static_cast<char>(a + ('a' - 'A'));
			if (b >= 'A' && b <= 'Z')
				b = static_cast<char>(b + ('a' - 'A'));
			if (a != b)
				isSelf = false;
		}
		if (isSelf) {
			ShowInfoDialog(kStrSelfId);
			return;
		}

		if (GetApp()->GetSendState().HasRecipient(normalized)) {
			ShowInfoDialog(kStrDuplicateId);
			return;
		}

		m_busy = true;
		IntrusivePtr<DialogOpenPayload> waitDlg(new DialogOpenPayload());
		waitDlg->m_dialogType = DIALOG_TYPE_MSG;
		waitDlg->m_layout = SceCommonGuiDialog_2A68B4A4;
		waitDlg->m_hideCancel = true;
		GetApp()->GetDialogMgr()->OpenDialog(waitDlg);

		paf::vector<paf::string> ids;
		ids.push_back(normalized);
		IntrusivePtr<StringListPayload> pl(new StringListPayload());
		pl->m_strings = ids;
		GetApp()->GetEventMgr().PostSubEvent(EV_NET_LOOKUP_NPIDS, 0, 0,
						     IntrusivePtr<RefObj>(pl.Get()));
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;

		switch (ev->m_id) {
		case EV_NET_LOOKUP_NPIDS_DONE: {
			GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			UserListPayload *users = static_cast<UserListPayload *>(ev->m_obj.Get());
			if (ret < 0) {
				m_busy = false;
				ShowErrorDialog(ret, EV_ONLINE_ID_ERROR_OK);
			} else if (users == NULL || users->m_users.empty()) {
				m_busy = false;
				ShowInfoDialog(kStrNotFound);
			} else {
				m_pendingUser = users->m_users[0];
				IntrusivePtr<UserItem> blkUser(
					new UserItem(m_pendingUser->GetNpId().handle.data,
						     &m_pendingUser->GetNpId()));
				GetApp()->GetEventMgr().PostSubEvent(
					EV_NET_CHECK_BLOCKED, 0, 0,
					IntrusivePtr<RefObj>(blkUser.Get()));
			}
			break;
		}
		case EV_NET_CHECK_BLOCKED_DONE: {
			m_busy = false;
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				ShowErrorDialog(ret, EV_ONLINE_ID_ERROR_OK);
			} else if (ev->m_valueB != 0) {
				ShowInfoDialog(kStrBlocked);
			} else if (m_pendingUser.Get() != NULL) {
				GetApp()->GetSendState().AddRecipient(m_pendingUser);
				m_pendingUser.Reset(NULL);
				GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_OPEN, PAGE_ID_ADDRESS_LIST);
			}
			break;
		}
		case EV_ONLINE_ID_ERROR_OK:
			m_busy = false;
			break;
		default:
			break;
		}
	}

	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
	{
		(void)ev;
		if (!IsActive() || self == NULL)
			return 0;

		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SceUInt32 id = w->m_name.GetIDHash();

		if (type == 0x10000008) {
			if (id == kIdBtnCancel)
				GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_OPEN, PAGE_ID_ADDRESS_LIST);
			else if (id == kIdBtnOk)
				SubmitOnlineId();
		} else if (type == 0x1000000C) {
			SubmitOnlineId();
		}
		return 0;
	}

private:
	paf::ui::TextBox *m_textBox;
	paf::ui::Widget *m_okBtn;
	paf::ui::Widget *m_cancelBtn;
	paf::ui::Widget *m_descText;
	IntrusivePtr<UserItem> m_pendingUser;
	bool m_busy;
};

} /* namespace */

PageBase *CreateOnlineIdInputPage()
{
	return new OnlineIdInputPage();
}

} /* namespace si_dlg */
