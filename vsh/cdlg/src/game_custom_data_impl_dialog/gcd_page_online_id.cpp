/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * OnlineIdInputPage (pageId=8, res=0xD9A7A1E6) - manual Online ID lookup & block check.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId          = 0xD9A7A1E6u;
static const SceUInt32 kWidgetBackBtn      = 0x7CEDD8B1u;
static const SceUInt32 kWidgetTitleText    = 0x6CCBF889u;
static const SceUInt32 kWidgetSubtitleText = 0x7F3D2562u;
static const SceUInt32 kWidgetHintText     = 0xC76C8002u;
static const SceUInt32 kWidgetTextBox      = 0x40010FBFu;
static const SceUInt32 kWidgetAddBtn       = 0x083018A4u;
static const SceUInt32 kStrWaitMsg         = 0x632B6733u;
static const SceUInt32 kStrInvalidId       = 0x61E9A49Cu;
static const SceUInt32 kStrNotFound        = 0x74D14C19u;
static const SceUInt32 kStrBlocked         = 0x780F5C22u;
static const SceUInt32 kStrAlreadyAdded    = 0x7B25FDD2u;
static const SceUInt32 kStrSelfId          = 0x85535A09u;
static const SceUInt32 kStrRuleHeader      = 0xB4953820u;
static const SceUInt32 kStrRule1           = 0xB84276B7u;
static const SceUInt32 kStrRule2           = 0xE38ABDC6u;
static const SceUInt32 kStrRule3           = 0xEC16EB41u;
static const SceUInt32 kStrBullet          = 0xEE212C01u;
static const SceUInt32 kStrInputGuide      = 0xF95C5E43u;

class OnlineIdInputPage : public PageBase {
public:
	OnlineIdInputPage()
		: m_backBtn(NULL),
		  m_addBtn(NULL),
		  m_textBox(NULL),
		  m_busy(false)
	{
	}

	virtual ~OnlineIdInputPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_ONLINE_ID; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResId); }

	void ShowInfoDialog(SceUInt32 resId, const paf::wstring *customMsg = NULL)
	{
		IntrusivePtr<DialogOpenPayload> p(new DialogOpenPayload());
		p->m_dialogType = DIALOG_TYPE_MSG;
		p->m_msgResId = resId;
		p->m_layout = SceCommonGuiDialog_2A68B4A4;
		p->m_okEventId = EV_ONLINE_ID_ERROR_OK;
		p->m_cancelEventId = EV_ONLINE_ID_ERROR_OK;
		if (customMsg != NULL)
			p->m_message = *customMsg;
		GetApp()->GetDialogMgr()->OpenDialog(p);
	}

	paf::wstring BuildRulesErrorText(SceUInt32 headerResId)
	{
		paf::Plugin *plugin = GetApp()->GetPlugin();
		const wchar_t *hdr = plugin->GetString(paf::IDParam(headerResId));
		const wchar_t *bullet = plugin->GetString(paf::IDParam(kStrBullet));
		const wchar_t *ruleOne = plugin->GetString(paf::IDParam(kStrRule1));
		const wchar_t *ruleTwo = plugin->GetString(paf::IDParam(kStrRule2));
		const wchar_t *ruleThree = plugin->GetString(paf::IDParam(kStrRule3));

		wchar_t buf[512];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_swprintf(buf, 512, L"%s\n\n%s%s\n%s%s\n%s%s",
				 hdr != NULL ? hdr : L"",
				 bullet != NULL ? bullet : L"", ruleOne != NULL ? ruleOne : L"",
				 bullet != NULL ? bullet : L"", ruleTwo != NULL ? ruleTwo : L"",
				 bullet != NULL ? bullet : L"", ruleThree != NULL ? ruleThree : L"");
		return paf::wstring(buf);
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;
		m_busy = false;
		m_pendingUser.Reset(NULL);

		if (m_pageWidget == NULL)
			return;

		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetBackBtn), 0);
		m_addBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetAddBtn), 0);
		m_textBox = static_cast<paf::ui::TextBox *>(
			m_pageWidget->FindChild(paf::IDParam(kWidgetTextBox), 0));

		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_addBtn != NULL)
			m_addBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);

		paf::ui::Widget *titleW = m_pageWidget->FindChild(paf::IDParam(kWidgetTitleText), 0);
		paf::ui::Widget *subW = m_pageWidget->FindChild(paf::IDParam(kWidgetSubtitleText), 0);
		paf::ui::Widget *hintW = m_pageWidget->FindChild(paf::IDParam(kWidgetHintText), 0);
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (plugin != NULL) {
			if (hintW != NULL) {
				const wchar_t *g = plugin->GetString(paf::IDParam(kStrInputGuide));
				const wchar_t *h = plugin->GetString(paf::IDParam(kStrRuleHeader));
				wchar_t buf[256];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_swprintf(buf, 256, L"%s\n%s",
						 g != NULL ? g : L"",
						 h != NULL ? h : L"");
				paf::wstring ws(buf);
				static_cast<paf::ui::Text *>(hintW)->SetString(ws);
			}
			(void)titleW;
			(void)subW;
		}

		if (m_textBox != NULL) {
			paf::wstring empty;
			m_textBox->SetString(empty);
			m_textBox->SetEditMode(true);
			m_textBox->BeginEdit();
			m_textBox->AddEventListener(0x10000007, this, 0);
			m_textBox->AddEventListener(0x10000008, this, 0);
			m_textBox->AddEventListener(0x1000000B, this, 0);
			m_textBox->AddEventListener(0x1000000C, this, 0);
		}
	}

	virtual void OnDeactivate(SceInt32 toPageId)
	{
		(void)toPageId;
		if (m_textBox != NULL && m_textBox->IsEditing())
			m_textBox->EndEdit();
	}

	void SubmitOnlineId()
	{
		if (m_busy || m_textBox == NULL)
			return;

		paf::wstring textW;
		m_textBox->GetString(textW);

		paf::string normalized;
		if (!NormalizeOnlineId(textW, normalized)) {
			paf::wstring msg = BuildRulesErrorText(kStrInvalidId);
			ShowInfoDialog(kStrInvalidId, &msg);
			return;
		}

		/* Reject duplicate */
		if (GetApp()->GetSendState().HasRecipient(normalized)) {
			ShowInfoDialog(kStrAlreadyAdded);
			return;
		}

		/* Reject self */
		SceNpId selfNpId;
		sce_paf_memset(&selfNpId, 0, sizeof(selfNpId));
		if (sceNpManagerGetNpId(&selfNpId) >= 0 &&
		    sce_paf_strcmp(selfNpId.handle.data, normalized.c_str()) == 0) {
			ShowInfoDialog(kStrSelfId);
			return;
		}

		m_busy = true;
		IntrusivePtr<DialogOpenPayload> waitDlg(new DialogOpenPayload());
		waitDlg->m_dialogType = DIALOG_TYPE_MSG;
		waitDlg->m_msgResId = kStrWaitMsg;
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
				GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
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

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)e;
		if (self == NULL)
			return 0;

		if (type == 0x10000007 || type == 0x10000008 ||
		    type == 0x1000000B || type == 0x1000000C) {
			if (type == 0x1000000B)
				SubmitOnlineId();
			return 0;
		}

		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SceUInt32 hash = w->m_name.GetIDHash();
		if (hash == kWidgetBackBtn) {
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
		} else if (hash == kWidgetAddBtn) {
			SubmitOnlineId();
		}
		return 0;
	}

private:
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_addBtn;
	paf::ui::TextBox *m_textBox;
	IntrusivePtr<UserItem> m_pendingUser;
	bool m_busy;
};

} /* namespace */

PageBase *CreateOnlineIdInputPage()
{
	return new OnlineIdInputPage();
}

} /* namespace gcd_dlg */
