/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationGetPage (pageId=3, res=0x28F5B7A3) - receive/accept single invitation
 * with play-launch URI builder (`psgm:play?&npcommid=%s&titleid=%s&type=%s&uid=%s`).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <http/http.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kIdBtnClose       = 0x6599A7CFu;
static const SceUInt32 kIdBtnAccept      = 0x64F08133u;
static const SceUInt32 kIdBtnDecline     = 0x64F08132u;
static const SceUInt32 kIdBtnMembers     = 0x1B2E71E6u;
static const SceUInt32 kIdBusySpinner    = 0xC8FF2005u;
static const SceUInt32 kIdContentScroll  = 0x8A2D16CDu;
static const SceUInt32 kIdTitleText      = 0x6BC1215Eu;
static const SceUInt32 kIdSenderAvatar   = 0x5514BA2Du;
static const SceUInt32 kIdSenderName     = 0x5915AABBu;
static const SceUInt32 kIdDateText       = 0x0F6497C9u;
static const SceUInt32 kIdSessionName    = 0x7D9350A4u;
static const SceUInt32 kIdMessageText    = 0x9E83A8D7u;
static const SceUInt32 kIdGameIcon       = 0xA359C587u;
static const SceUInt32 kIdGameTitle      = 0xB3A62F6Du;
static const SceUInt32 kIdExpiredText    = 0xC8E58A1Fu;
static const SceUInt32 kIdSessionImage   = 0xF3362047u;
static const SceUInt32 kIdStatusText     = 0xFDAEEBF5u;
static const SceUInt32 kStrExpiredMsg    = 0xD248462Cu;
static const SceUInt32 kStrLockedMsg     = 0xE2C01FF5u;
static const SceUInt32 kStrPlayPrompt    = 0x7B505BD4u;

/* Build LiveArea / game launch URI for an accepted session invitation */
static paf::string BuildInvitationLaunchUri(const si_core::SiInvitation *inv)
{
	if (inv == NULL)
		return paf::string();

	const si_core::SiNpTitleDetail &td = inv->GetNpTitleDetail();
	const char *commId = td.GetNpCommunicationId().c_str();
	const char *titleId = td.GetNpTitleId().c_str();
	const char *invId = inv->GetInvitationId().c_str();

	char uriBuf[512];
	sce_paf_snprintf(uriBuf, sizeof(uriBuf),
			 "psgm:play?&npcommid=%s&titleid=%s&type=%s&uid=%s",
			 commId, titleId, "INVITATION_MESSAGE", invId);

	paf::string uri(uriBuf);
	if (!td.GetNpTitleName().empty()) {
		uri.append("&titlename=");
		uri.append(paf::http::url::Encode(td.GetNpTitleName().c_str()));
	}
	if (!td.GetContentId().empty()) {
		uri.append("&content=");
		uri.append(paf::http::url::Encode(td.GetContentId().c_str()));
	}
	return uri;
}

class InvitationGetPage : public PageBase {
public:
	InvitationGetPage()
		: m_closeBtn(NULL),
		  m_acceptBtn(NULL),
		  m_declineBtn(NULL),
		  m_membersBtn(NULL),
		  m_spinner(NULL),
		  m_scrollBox(NULL),
		  m_senderAvatar(NULL),
		  m_senderName(NULL),
		  m_dateText(NULL),
		  m_sessionName(NULL),
		  m_messageText(NULL),
		  m_gameIcon(NULL),
		  m_gameTitle(NULL),
		  m_expiredText(NULL),
		  m_sessionImage(NULL),
		  m_statusText(NULL),
		  m_coreReady(false),
		  m_loading(false),
		  m_markedSeen(false) {}

	virtual ~InvitationGetPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_GET; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResGet); }

	void PopulateInvitation()
	{
		if (GetApp()->GetDataMgr() == NULL)
			return;
		IntrusivePtr<SiInvitationEntry> entry =
			GetApp()->GetDataMgr()->GetDetailItem();
		if (entry.Get() == NULL || entry->GetInvitation() == NULL)
			return;

		si_core::SiInvitation *inv = entry->GetInvitation();
		if (m_senderName != NULL) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(inv->GetFromOnlineId(), &ws, 0);
			static_cast<paf::ui::Text *>(m_senderName)->SetString(ws);
		}
		if (m_dateText != NULL && inv->GetReceivedDateTick() > 0) {
			paf::wstring ws = FormatDateTick(inv->GetReceivedDateTick());
			static_cast<paf::ui::Text *>(m_dateText)->SetString(ws);
		}
		if (m_sessionName != NULL) {
			const paf::string &name =
				(inv->GetSession().Get() != NULL &&
				 !inv->GetSession()->GetSessionName().empty())
					? inv->GetSession()->GetSessionName()
					: inv->GetSubject();
			paf::wstring ws;
			paf::common::Utf8ToUtf16(name, &ws, 0);
			static_cast<paf::ui::Text *>(m_sessionName)->SetString(ws);
		}
		if (m_messageText != NULL) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(inv->GetMessage(), &ws, 0);
			static_cast<paf::ui::Text *>(m_messageText)->SetString(ws);
		}
		if (m_gameTitle != NULL) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(inv->GetNpTitleDetail().GetNpTitleName(), &ws, 0);
			static_cast<paf::ui::Text *>(m_gameTitle)->SetString(ws);
		}
		if (m_senderAvatar != NULL && entry->GetSender().Get() != NULL) {
			entry->GetSender()->ApplyAvatarToWidget(m_senderAvatar);
			AttachUserAvatarBg(m_senderAvatar, entry->GetSender());
		}
		IntrusivePtr<IconEntry> idxIcon = GetApp()->GetDataMgr()->GetIndexIcon();
		if (m_gameIcon != NULL && idxIcon.Get() != NULL && idxIcon->m_surface.get() != NULL)
			m_gameIcon->SetTexture(idxIcon->m_surface);
		IntrusivePtr<IconEntry> sessImg = GetApp()->GetDataMgr()->GetSessionImage();
		if (m_sessionImage != NULL && sessImg.Get() != NULL && sessImg->m_surface.get() != NULL)
			m_sessionImage->SetTexture(sessImg->m_surface);

		bool unusable = inv->IsExpired() || inv->IsSessionLocked();
		if (m_expiredText != NULL) {
			if (unusable) {
				SceUInt32 strId = inv->IsExpired() ? kStrExpiredMsg : kStrLockedMsg;
				const wchar_t *s = GetApp()->GetPlugin()->GetString(paf::IDParam(strId));
				if (s != NULL) {
					paf::wstring ws(s);
					static_cast<paf::ui::Text *>(m_expiredText)->SetString(ws);
				}
				m_expiredText->Show(0xff, NULL, NULL, 0.0f);
			} else {
				m_expiredText->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
		if (m_acceptBtn != NULL)
			static_cast<paf::ui::ButtonBase *>(m_acceptBtn)->Enable(!unusable);
		if (m_statusText != NULL && inv->GetSession().Get() != NULL) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(inv->GetSession()->GetSessionStatus(), &ws, 0);
			static_cast<paf::ui::Text *>(m_statusText)->SetString(ws);
		}
		if (m_scrollBox != NULL)
			AdjustScrollContentHeight(m_scrollBox, 24.0f);

		if (entry->GetSender().Get() != NULL) {
			IntrusivePtr<UserListPayload> pl(new UserListPayload());
			pl->m_users.push_back(entry->GetSender());
			GetApp()->GetEventMgr().PostSubEvent(
				EV_NET_FETCH_PROFILE, 0, 0,
				IntrusivePtr<RefObj>(pl.Get()));
		}

		if (!inv->IsSeen() && !m_markedSeen) {
			m_markedSeen = true;
			GetApp()->GetTaskMgr()->Enqueue(
				CreateUpdateFlagTask(m_invitationId, 0x1u));
		}
	}

	void RequestFetchDetail()
	{
		if (m_loading || m_invitationId.empty())
			return;
		m_loading = true;
		StartBusySpinner(m_spinner, m_scrollBox, m_acceptBtn);
		GetApp()->GetTaskMgr()->Enqueue(CreateDetailTask(m_invitationId, true));
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		if (m_pageWidget == NULL)
			return;

		if (param.Get() != NULL) {
			StringPayload *sp = static_cast<StringPayload *>(param.Get());
			m_invitationId = sp->m_str;
		}
		if (m_invitationId.empty() && GetApp()->GetDataMgr() != NULL) {
			IntrusivePtr<SiInvitationEntry> cur =
				GetApp()->GetDataMgr()->GetDetailItem();
			if (cur.Get() != NULL && cur->GetInvitation() != NULL)
				m_invitationId = cur->GetInvitation()->GetInvitationId();
		}

		m_closeBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnClose), 0);
		m_acceptBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnAccept), 0);
		m_declineBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnDecline), 0);
		m_membersBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnMembers), 0);
		m_spinner = m_pageWidget->FindChild(paf::IDParam(kIdBusySpinner), 0);
		m_scrollBox = m_pageWidget->FindChild(paf::IDParam(kIdContentScroll), 0);
		m_senderAvatar = m_pageWidget->FindChild(paf::IDParam(kIdSenderAvatar), 0);
		m_senderName = m_pageWidget->FindChild(paf::IDParam(kIdSenderName), 0);
		m_dateText = m_pageWidget->FindChild(paf::IDParam(kIdDateText), 0);
		m_sessionName = m_pageWidget->FindChild(paf::IDParam(kIdSessionName), 0);
		m_messageText = m_pageWidget->FindChild(paf::IDParam(kIdMessageText), 0);
		m_gameIcon = m_pageWidget->FindChild(paf::IDParam(kIdGameIcon), 0);
		m_gameTitle = m_pageWidget->FindChild(paf::IDParam(kIdGameTitle), 0);
		m_expiredText = m_pageWidget->FindChild(paf::IDParam(kIdExpiredText), 0);
		m_sessionImage = m_pageWidget->FindChild(paf::IDParam(kIdSessionImage), 0);
		m_statusText = m_pageWidget->FindChild(paf::IDParam(kIdStatusText), 0);

		if (m_closeBtn != NULL)
			m_closeBtn->AddEventListener(0x10000008, this);
		if (m_acceptBtn != NULL)
			m_acceptBtn->AddEventListener(0x10000008, this);
		if (m_declineBtn != NULL)
			m_declineBtn->AddEventListener(0x10000008, this);
		if (m_membersBtn != NULL)
			m_membersBtn->AddEventListener(0x10000008, this);

		m_markedSeen = false;
		if (m_coreReady)
			RequestFetchDetail();
		else
			StartBusySpinner(m_spinner, m_scrollBox, m_acceptBtn);
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;

		switch (ev->m_id) {
		case EV_SI_INIT_DONE: {
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				m_loading = false;
				HideRefreshSpinner(m_spinner, m_scrollBox, m_acceptBtn);
				ShowErrorAndFinish(ret);
			} else {
				m_coreReady = true;
				RequestFetchDetail();
			}
			break;
		}
		case EV_SI_DETAIL_DONE: {
			m_loading = false;
			HideRefreshSpinner(m_spinner, m_scrollBox, m_acceptBtn);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0)
				ShowErrorAndFinish(ret);
			else
				PopulateInvitation();
			break;
		}
		case EV_SI_INDEX_ICON_DONE:
		case EV_SI_SESSION_IMAGE_DONE:
		case EV_NET_FETCH_PROFILE_DONE:
			PopulateInvitation();
			break;
		case EV_SI_UPDATE_FLAG_DONE: {
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0 && ret != kErrAlreadySent)
				ShowErrorDialog(ret);
			break;
		}
		case EV_SI_DELETE_DONE: {
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				ShowErrorDialog(ret);
			} else {
				if (GetApp()->GetDataMgr() != NULL)
					GetApp()->GetDataMgr()->RemoveListItemById(m_invitationId);
				GetApp()->RequestFinish(SCE_COMMON_DIALOG_RESULT_OK, SCE_OK);
			}
			break;
		}
		default:
			PageBase::OnEvent(ev);
			break;
		}
	}

	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
	{
		(void)ev;
		if (type == 0x10000008) {
			if (self == m_closeBtn) {
				GetApp()->RequestFinish(SCE_COMMON_DIALOG_RESULT_USER_CANCELED, SCE_OK);
				return SCE_OK;
			}
			if (self == m_acceptBtn) {
				IntrusivePtr<SiInvitationEntry> entry =
					GetApp()->GetDataMgr()->GetDetailItem();
				paf::string uri;
				if (entry.Get() != NULL && entry->GetInvitation() != NULL)
					uri = BuildInvitationLaunchUri(entry->GetInvitation());
				GetApp()->GetTaskMgr()->Enqueue(
					CreateUpdateFlagTask(m_invitationId, 0x3u));
				if (!uri.empty() && GetApp()->GetDialogMode() == SCE_INVITATION_DIALOG_MODE_RECV)
					sceAppMgrLaunchAppByUri(0x20000, uri.c_str());
				GetApp()->RequestFinish(SCE_COMMON_DIALOG_RESULT_OK, SCE_OK, uri);
				return SCE_OK;
			}
			if (self == m_declineBtn) {
				GetApp()->GetTaskMgr()->Enqueue(CreateDeleteTask(m_invitationId));
				return SCE_OK;
			}
			if (self == m_membersBtn) {
				IntrusivePtr<SiInvitationEntry> entry =
					GetApp()->GetDataMgr()->GetDetailItem();
				if (entry.Get() != NULL && entry->GetInvitation() != NULL) {
					IntrusivePtr<StringPayload> sp(
						new StringPayload(entry->GetInvitation()->GetSessionId()));
					GetApp()->GetPageMgr()->SwitchToPage(
						PAGE_ID_MEMBER_LIST, IntrusivePtr<RefObj>(sp.Get()));
				}
				return SCE_OK;
			}
		}
		return PageBase::Do(type, self, ev);
	}

private:
	paf::ui::Widget *m_closeBtn;
	paf::ui::Widget *m_acceptBtn;
	paf::ui::Widget *m_declineBtn;
	paf::ui::Widget *m_membersBtn;
	paf::ui::Widget *m_spinner;
	paf::ui::Widget *m_scrollBox;
	paf::ui::Widget *m_senderAvatar;
	paf::ui::Widget *m_senderName;
	paf::ui::Widget *m_dateText;
	paf::ui::Widget *m_sessionName;
	paf::ui::Widget *m_messageText;
	paf::ui::Widget *m_gameIcon;
	paf::ui::Widget *m_gameTitle;
	paf::ui::Widget *m_expiredText;
	paf::ui::Widget *m_sessionImage;
	paf::ui::Widget *m_statusText;
	paf::string m_invitationId;
	bool m_coreReady;
	bool m_loading;
	bool m_markedSeen;
};

} /* namespace */

PageBase *CreateInvitationGetPage()
{
	return new InvitationGetPage();
}

} /* namespace si_dlg */
