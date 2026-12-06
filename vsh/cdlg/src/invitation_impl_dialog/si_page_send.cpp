/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationSendPage (pageId=6, res=0xFE6FA039) - compose & send session invitation
 * with recipient chips (`address%u`/`button%u`, `%d/%d`), message box, and progress bar.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kIdBtnClose          = 0x0E4A8EC7u;
static const SceUInt32 kIdBtnSend           = 0x0E4A8EC8u;
static const SceUInt32 kIdBtnAddRecipient   = 0x179FD8BBu;
static const SceUInt32 kIdMessageBox        = 0x5F45173Au;
static const SceUInt32 kIdRecipientCount    = 0x2C28F049u;
static const SceUInt32 kIdRecipientScroll   = 0xA6E49C81u;
static const SceUInt32 kIdRecipientChipTpl  = 0xB0C68ED0u;
static const SceUInt32 kIdChipName          = 0xDED6E980u;
static const SceUInt32 kIdChipRemoveBtn     = 0xEA9829A6u;
static const SceUInt32 kIdSessionNameText   = 0x53A40D41u;
static const SceUInt32 kIdGameIcon          = 0x581B75A7u;
static const SceUInt32 kIdGameTitleText     = 0x59699070u;
static const SceUInt32 kIdBusySpinner       = 0x6E699303u;
static const SceUInt32 kStrSending          = 0xEF0BD861u;
static const SceUInt32 kStrCancelConfirm    = 0xC89E7ECAu;
static const SceUInt32 kStrAddOnlineId      = 0x3CA3D70Au;
static const SceUInt32 kStrAddFromList      = 0x42D4C19Bu;
static const SceUInt32 kStrRecipientLimit   = 0x1DD3CE6Eu;
static const SceUInt32 kStrMsgTooLong       = 0x632B6733u;
static const SceUInt32 kStrPoolError        = 0x8220400Du;

static const SceSize kMaxInvitationMsgChars = 128;

class InvitationSendPage : public PopupPageBase {
public:
	InvitationSendPage()
		: m_closeBtn(NULL),
		  m_sendBtn(NULL),
		  m_addBtn(NULL),
		  m_msgBox(NULL),
		  m_recipientCountText(NULL),
		  m_recipientScroll(NULL),
		  m_sessionNameText(NULL),
		  m_gameTitleText(NULL),
		  m_spinner(NULL),
		  m_progressDialogId(-1),
		  m_coreReady(false),
		  m_sending(false),
		  m_cancelRequested(false) {}

	virtual ~InvitationSendPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_SEND; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResSend); }

	void RebuildRecipientChips()
	{
		m_removeBtnMap.clear();
		for (SceSize i = 0; i < m_chipWidgets.size(); ++i) {
			if (m_chipWidgets[i] != NULL)
				m_chipWidgets[i]->Hide(0xff, NULL, NULL, 0.0f);
		}
		m_chipWidgets.clear();

		SendState &st = GetApp()->GetSendState();
		SceUInt32 count = static_cast<SceUInt32>(st.m_selectedUsers.size());
		SceUInt32 maxRecip = GetApp()->GetMaxRecipients();

		if (m_recipientCountText != NULL) {
			char buf[32];
			sce_paf_snprintf(buf, sizeof(buf), "%d/%d",
					 static_cast<int>(count), static_cast<int>(maxRecip));
			paf::string countStr(buf);
			paf::wstring ws;
			paf::common::Utf8ToUtf16(countStr, &ws, 0);
			static_cast<paf::ui::Text *>(m_recipientCountText)->SetString(ws);
		}

		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (m_recipientScroll != NULL && plugin != NULL) {
			for (SceUInt32 i = 0; i < count; ++i) {
				paf::Plugin::TemplateOpenParam tp;
				plugin->TemplateOpen(m_recipientScroll, paf::IDParam(kIdRecipientChipTpl), tp);
				paf::ui::Widget *chip = m_recipientScroll->GetChild(
					static_cast<int32_t>(m_recipientScroll->m_children.size()) - 1);
				if (chip == NULL)
					continue;

				char addrName[32];
				char btnName[32];
				sce_paf_snprintf(addrName, sizeof(addrName), "address%u",
						 static_cast<unsigned int>(i));
				sce_paf_snprintf(btnName, sizeof(btnName), "button%u",
						 static_cast<unsigned int>(i));

				paf::ui::Widget *nameW =
					chip->FindChild(paf::IDParam(kIdChipName), 0);
				if (nameW != NULL && st.m_selectedUsers[i].Get() != NULL) {
					paf::wstring ws;
					paf::common::Utf8ToUtf16(
						st.m_selectedUsers[i]->GetOnlineId(), &ws, 0);
					static_cast<paf::ui::Text *>(nameW)->SetString(ws);
				}

				paf::ui::Widget *rmBtn =
					chip->FindChild(paf::IDParam(kIdChipRemoveBtn), 0);
				if (rmBtn != NULL) {
					if (GetApp()->IsAddressEditable()) {
						rmBtn->AddEventListener(0x10000008, this);
						m_removeBtnMap[rmBtn] =
							st.m_selectedUsers[i]->GetOnlineId();
					} else {
						rmBtn->Hide(0xff, NULL, NULL, 0.0f);
					}
				}
				m_chipWidgets.push_back(chip);
			}
			AdjustScrollContentHeight(m_recipientScroll, 16.0f);
		}

		if (m_addBtn != NULL) {
			bool canAdd = GetApp()->IsAddressEditable() && (count < maxRecip);
			static_cast<paf::ui::ButtonBase *>(m_addBtn)->Enable(canAdd);
		}
		if (m_sendBtn != NULL) {
			bool canSend = (count > 0 && !m_sending);
			static_cast<paf::ui::ButtonBase *>(m_sendBtn)->Enable(canSend);
		}
	}

	void SyncMessageFromWidget()
	{
		if (m_msgBox == NULL)
			return;
		paf::wstring ws;
		m_msgBox->GetString(ws);
		GetApp()->GetSendState().m_messageText = ws;
	}

	void StartSendOperation()
	{
		if (m_sending)
			return;
		SyncMessageFromWidget();

		SendState &st = GetApp()->GetSendState();
		if (st.m_selectedUsers.empty()) {
			ShowErrorDialog(kErrInvalidParam);
			return;
		}
		if (st.m_messageText.size() > kMaxInvitationMsgChars) {
			ShowErrorDialog(kErrSendMsgTooLong);
			return;
		}

		if (GetApp()->IsAssumeSend()) {
			GetApp()->RequestFinish(SCE_COMMON_DIALOG_RESULT_OK, SCE_OK);
			return;
		}

		m_sending = true;
		m_cancelRequested = false;
		if (m_sendBtn != NULL)
			static_cast<paf::ui::ButtonBase *>(m_sendBtn)->Enable(false);

		IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
		pl->m_dialogType = DIALOG_TYPE_MSG;
		pl->m_msgResId = kStrSending;
		pl->m_layout = SceCommonGuiDialog_2A68B4A4;
		pl->m_hasProgress = true;
		pl->m_cancelEventId = EV_SEND_CANCEL_PROGRESS;
		GetApp()->GetDialogMgr()->OpenDialog(pl);
		m_progressDialogId = DIALOG_TYPE_MSG;

		StartPowerTickTimer();
		GetApp()->GetTaskMgr()->Enqueue(CreateSendTask(false));
	}

	void UpdateSendProgress()
	{
		if (!m_sending || m_progressDialogId < 0)
			return;
		SceSize sent = 0;
		SceSize total = 0;
		if (GetApp()->GetServiceClient().GetSendProgress(&sent, &total) == SCE_OK &&
		    total > 0) {
			/* Use float math matching Sony's progress calculation */
			float pct = (static_cast<float>(sent) * 100.0f) /
				    static_cast<float>(total);
			SceInt32 pctInt = static_cast<SceInt32>(pct);
			if (pctInt > 100)
				pctInt = 100;
			GetApp()->GetDialogMgr()->UpdateProgress(pctInt);
		}
	}

	void FinishSendDialog(SceInt32 ret)
	{
		StopPowerTickTimer();
		m_sending = false;
		if (m_progressDialogId >= 0) {
			GetApp()->GetDialogMgr()->CloseDialog(m_progressDialogId);
			m_progressDialogId = -1;
		}

		if (ret == SCE_OK) {
			GetApp()->RequestFinish(SCE_COMMON_DIALOG_RESULT_OK, SCE_OK);
			return;
		}
		if (m_cancelRequested || ret == si_core::kErrCoreAborted) {
			RebuildRecipientChips();
			return;
		}
		if (ret == kErrHttpPool || ret == kErrSslPool) {
			const wchar_t *s =
				GetApp()->GetPlugin()->GetString(paf::IDParam(kStrPoolError));
			(void)s;
		}
		if (ret == si_core::kErrCoreStreamItem)
			ret = kErrInvalidParam;
		ShowErrorDialog(ret, EV_SEND_ERROR_OK);
		RebuildRecipientChips();
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;
		if (m_pageWidget == NULL)
			return;

		m_closeBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnClose), 0);
		m_sendBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnSend), 0);
		m_addBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnAddRecipient), 0);
		m_msgBox = static_cast<paf::ui::TextBox *>(
			m_pageWidget->FindChild(paf::IDParam(kIdMessageBox), 0));
		m_recipientCountText =
			m_pageWidget->FindChild(paf::IDParam(kIdRecipientCount), 0);
		m_recipientScroll =
			m_pageWidget->FindChild(paf::IDParam(kIdRecipientScroll), 0);
		m_sessionNameText =
			m_pageWidget->FindChild(paf::IDParam(kIdSessionNameText), 0);
		m_gameTitleText =
			m_pageWidget->FindChild(paf::IDParam(kIdGameTitleText), 0);
		m_spinner = m_pageWidget->FindChild(paf::IDParam(kIdBusySpinner), 0);

		if (m_closeBtn != NULL)
			m_closeBtn->AddEventListener(0x10000008, this);
		if (m_sendBtn != NULL)
			m_sendBtn->AddEventListener(0x10000008, this);
		if (m_addBtn != NULL)
			m_addBtn->AddEventListener(0x10000008, this);

		if (m_msgBox != NULL && !GetApp()->GetSendState().m_messageText.empty())
			m_msgBox->SetString(GetApp()->GetSendState().m_messageText);

		if (m_sessionNameText != NULL && !GetApp()->GetSessionId().empty()) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(GetApp()->GetSessionId(), &ws, 0);
			static_cast<paf::ui::Text *>(m_sessionNameText)->SetString(ws);
		}
		if (m_gameTitleText != NULL && !GetApp()->GetTitleId().empty()) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(GetApp()->GetTitleId(), &ws, 0);
			static_cast<paf::ui::Text *>(m_gameTitleText)->SetString(ws);
		}

		RebuildRecipientChips();
		if (!m_coreReady && !GetApp()->IsAssumeSend())
			StartBusySpinner(m_spinner, NULL, NULL);
	}

	virtual void OnDeactivate(SceInt32 toPageId)
	{
		SyncMessageFromWidget();
		StopPowerTickTimer();
		if (m_progressDialogId >= 0) {
			GetApp()->GetDialogMgr()->CloseDialog(m_progressDialogId);
			m_progressDialogId = -1;
		}
		PopupPageBase::OnDeactivate(toPageId);
	}

	virtual void OnPopupResult(paf::ui::Widget *anchor, SceInt32 result, SceInt32 value)
	{
		(void)anchor;
		if (result != 0)
			return;
		if (value == 1)
			GetApp()->GetPageMgr()->SwitchToPage(PAGE_ID_ADDRESS_LIST);
		else if (value == 2)
			GetApp()->GetPageMgr()->SwitchToPage(PAGE_ID_ONLINE_ID);
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;

		switch (ev->m_id) {
		case EV_SI_INIT_DONE: {
			HideRefreshSpinner(m_spinner, NULL, NULL);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0)
				ShowErrorAndFinish(ret);
			else
				m_coreReady = true;
			break;
		}
		case EV_TIMER_TICK:
			UpdateSendProgress();
			break;
		case EV_SI_SEND_DONE:
			FinishSendDialog(static_cast<SceInt32>(ev->m_valueA));
			break;
		case EV_SEND_CANCEL_PROGRESS:
			m_cancelRequested = true;
			GetApp()->GetTaskMgr()->CancelTasks();
			GetApp()->GetServiceClient().AbortAll();
			break;
		case EV_SEND_CANCEL_CONFIRM:
			if (ev->m_valueA == 1)
				GetApp()->RequestFinish(SCE_COMMON_DIALOG_RESULT_USER_CANCELED, SCE_OK);
			break;
		case EV_SEND_ERROR_OK:
			break;
		default:
			PopupPageBase::OnEvent(ev);
			break;
		}
	}

	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
	{
		(void)ev;
		if (type == 0x10000008) {
			if (self == m_closeBtn) {
				SyncMessageFromWidget();
				IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
				pl->m_dialogType = DIALOG_TYPE_MSG;
				pl->m_msgResId = kStrCancelConfirm;
				pl->m_layout = SceCommonGuiDialog_6CD802FC;
				pl->m_okEventId = EV_SEND_CANCEL_CONFIRM;
				GetApp()->GetDialogMgr()->OpenDialog(pl);
				return SCE_OK;
			}
			if (self == m_sendBtn) {
				StartSendOperation();
				return SCE_OK;
			}
			if (self == m_addBtn) {
				if (GetApp()->GetSendState().m_selectedUsers.size() >=
				    GetApp()->GetMaxRecipients()) {
					IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
					pl->m_dialogType = DIALOG_TYPE_MSG;
					pl->m_msgResId = kStrRecipientLimit;
					pl->m_layout = SceCommonGuiDialog_446F8B49;
					GetApp()->GetDialogMgr()->OpenDialog(pl);
					return SCE_OK;
				}
				paf::vector<ShellPopupListItem> items;
				ShellPopupListItem it1;
				const wchar_t *labelFromList = GetApp()->GetPlugin()->GetString(
					paf::IDParam(kStrAddFromList));
				if (labelFromList != NULL)
					it1.text = labelFromList;
				it1.value = 1;
				it1.disabled = false;
				items.push_back(it1);

				ShellPopupListItem it2;
				const wchar_t *labelOnlineId = GetApp()->GetPlugin()->GetString(
					paf::IDParam(kStrAddOnlineId));
				if (labelOnlineId != NULL)
					it2.text = labelOnlineId;
				it2.value = 2;
				it2.disabled = false;
				items.push_back(it2);

				OpenPopupList(m_addBtn, items);
				return SCE_OK;
			}
			paf::map<paf::ui::Widget *, paf::string>::iterator it =
				m_removeBtnMap.find(static_cast<paf::ui::Widget *>(self));
			if (it != m_removeBtnMap.end()) {
				GetApp()->GetSendState().RemoveRecipient(it->second);
				RebuildRecipientChips();
				return SCE_OK;
			}
		}
		return PopupPageBase::Do(type, self, ev);
	}

private:
	paf::ui::Widget *m_closeBtn;
	paf::ui::Widget *m_sendBtn;
	paf::ui::Widget *m_addBtn;
	paf::ui::TextBox *m_msgBox;
	paf::ui::Widget *m_recipientCountText;
	paf::ui::Widget *m_recipientScroll;
	paf::ui::Widget *m_sessionNameText;
	paf::ui::Widget *m_gameTitleText;
	paf::ui::Widget *m_spinner;
	paf::vector<paf::ui::Widget *> m_chipWidgets;
	paf::map<paf::ui::Widget *, paf::string> m_removeBtnMap;
	SceInt32 m_progressDialogId;
	bool m_coreReady;
	bool m_sending;
	bool m_cancelRequested;
};

} /* namespace */

PageBase *CreateInvitationSendPage()
{
	return new InvitationSendPage();
}

} /* namespace si_dlg */
