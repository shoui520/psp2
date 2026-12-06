/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationDetailPage (pageId=4, res=0xB1A2FE88) - detailed view of a received
 * invitation & its session (elapsed timer `%02d:%02d:%02d`, member ratio `%d/%d`,
 * `"default"` session image fallback, Join/Delete/Members actions).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/math.h>
#include <common/char_encoding.h>
#include <rtc/rtc.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kIdBtnBack         = 0x25156420u;
static const SceUInt32 kIdBtnJoin         = 0x42F4ACC7u;
static const SceUInt32 kIdBtnDelete       = 0xBC67DA73u;
static const SceUInt32 kIdBtnMembers      = 0x1B2E71E6u;
static const SceUInt32 kIdBusySpinner     = 0xC8FF2005u;
static const SceUInt32 kIdContentScroll   = 0x8A2D16CDu;
static const SceUInt32 kIdSenderAvatar    = 0x5514BA2Du;
static const SceUInt32 kIdSenderName      = 0x5915AABBu;
static const SceUInt32 kIdDateText        = 0x0F6497C9u;
static const SceUInt32 kIdSessionName     = 0x660421B5u;
static const SceUInt32 kIdSessionStatus   = 0xAEEADCCCu;
static const SceUInt32 kIdSessionImage    = 0xBC928D69u;
static const SceUInt32 kIdMemberCountText = 0x21835295u;
static const SceUInt32 kIdElapsedTimeText = 0x3C9F83C2u;
static const SceUInt32 kIdMessageText     = 0x2D5E8B1Bu;
static const SceUInt32 kIdGameIcon        = 0x71A12145u;
static const SceUInt32 kIdGameTitle       = 0xABE655DBu;
static const SceUInt32 kIdLockNotice      = 0xE63272BAu;
static const SceUInt32 kStrConfirmDelete  = 0xB6C4B5EBu;
static const SceUInt32 kStrWaitJoining    = 0xC13237B6u;
static const SceUInt32 kStrWaitDeleting   = 0xE5278FA5u;
static const SceUInt32 kStrSessionFull    = 0x550696ACu;

/* Format elapsed session duration (now - createTimestampTick) as "%02d:%02d:%02d"
 * using 64-bit unsigned division (i64ops) and sce_paf_floor, matching sub_810131BE. */
static paf::wstring FormatElapsedSessionTime(SceUInt64 createTickUs)
{
	paf::rtc::Tick nowTick = 0;
	paf::rtc::GetCurrentNetworkTick(&nowTick);

	SceUInt64 elapsedSec = 0;
	if (nowTick > createTickUs) {
		SceUInt64 diffUs = nowTick - createTickUs;
		elapsedSec = diffUs / 1000000ULL;
	}

	double totalSecD = sce_paf_floor(static_cast<double>(elapsedSec));
	SceUInt64 totalSec = static_cast<SceUInt64>(totalSecD);
	SceUInt32 hours = static_cast<SceUInt32>(totalSec / 3600ULL);
	if (hours > 99u)
		hours = 99u;
	SceUInt32 rem = static_cast<SceUInt32>(totalSec % 3600ULL);
	SceUInt32 mins = rem / 60u;
	SceUInt32 secs = rem % 60u;

	char buf[32];
	sce_paf_snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
			 static_cast<int>(hours),
			 static_cast<int>(mins),
			 static_cast<int>(secs));
	paf::string utf8(buf);
	paf::wstring out;
	paf::common::Utf8ToUtf16(utf8, &out, 0);
	return out;
}

class InvitationDetailPage : public PageBase {
public:
	InvitationDetailPage()
		: m_backBtn(NULL),
		  m_joinBtn(NULL),
		  m_deleteBtn(NULL),
		  m_membersBtn(NULL),
		  m_spinner(NULL),
		  m_scrollBox(NULL),
		  m_senderAvatar(NULL),
		  m_senderName(NULL),
		  m_dateText(NULL),
		  m_sessionName(NULL),
		  m_sessionStatus(NULL),
		  m_sessionImage(NULL),
		  m_memberCountText(NULL),
		  m_elapsedTimeText(NULL),
		  m_messageText(NULL),
		  m_gameIcon(NULL),
		  m_gameTitle(NULL),
		  m_lockNotice(NULL),
		  m_loading(false),
		  m_waitDialogId(-1) {}

	virtual ~InvitationDetailPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_DETAIL; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResDetail); }

	void ApplyDefaultSessionImage()
	{
		if (m_sessionImage == NULL || GetApp()->GetPlugin() == NULL)
			return;
		paf::IDParam defId("default");
		paf::intrusive_ptr<paf::graph::Surface> surf =
			GetApp()->GetPlugin()->GetTexture(defId);
		if (surf.get() != NULL)
			m_sessionImage->SetTexture(surf);
	}

	void PopulateDetail()
	{
		if (GetApp()->GetDataMgr() == NULL)
			return;

		IntrusivePtr<SiInvitationEntry> entry =
			GetApp()->GetDataMgr()->GetDetailItem();
		if (entry.Get() == NULL || entry->GetInvitation() == NULL)
			return;

		si_core::SiInvitation *inv = entry->GetInvitation();
		si_core::SiSession *sess = inv->GetSession().Get();
		if (sess == NULL)
			sess = GetApp()->GetDataMgr()->GetCurrentSession().Get();

		if (m_senderName != NULL) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(inv->GetFromOnlineId(), &ws, 0);
			static_cast<paf::ui::Text *>(m_senderName)->SetString(ws);
		}
		if (m_dateText != NULL && inv->GetReceivedDateTick() > 0) {
			paf::wstring ws = FormatDateTick(inv->GetReceivedDateTick());
			static_cast<paf::ui::Text *>(m_dateText)->SetString(ws);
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

		if (m_sessionImage != NULL) {
			IntrusivePtr<IconEntry> sessImg = GetApp()->GetDataMgr()->GetSessionImage();
			if (sessImg.Get() != NULL && sessImg->m_surface.get() != NULL)
				m_sessionImage->SetTexture(sessImg->m_surface);
			else
				ApplyDefaultSessionImage();
		}

		bool canJoin = !inv->IsExpired() && !inv->IsSessionLocked();
		if (sess != NULL) {
			if (m_sessionName != NULL) {
				paf::wstring ws;
				paf::common::Utf8ToUtf16(sess->GetSessionName(), &ws, 0);
				static_cast<paf::ui::Text *>(m_sessionName)->SetString(ws);
			}
			if (m_sessionStatus != NULL) {
				paf::wstring ws;
				paf::common::Utf8ToUtf16(sess->GetSessionStatus(), &ws, 0);
				static_cast<paf::ui::Text *>(m_sessionStatus)->SetString(ws);
			}
			if (m_memberCountText != NULL) {
				char ratioBuf[32];
				SceUInt32 cur = static_cast<SceUInt32>(sess->GetMembers().size());
				SceUInt32 maxU = sess->GetSessionMaxUser();
				sce_paf_snprintf(ratioBuf, sizeof(ratioBuf), "%d/%d",
						 static_cast<int>(cur), static_cast<int>(maxU));
				paf::string ratioStr(ratioBuf);
				paf::wstring ws;
				paf::common::Utf8ToUtf16(ratioStr, &ws, 0);
				static_cast<paf::ui::Text *>(m_memberCountText)->SetString(ws);
				if (maxU > 0 && cur >= maxU)
					canJoin = false;
			}
			if (m_elapsedTimeText != NULL && sess->GetCreateTimestampTick() > 0) {
				paf::wstring ws =
					FormatElapsedSessionTime(sess->GetCreateTimestampTick());
				static_cast<paf::ui::Text *>(m_elapsedTimeText)->SetString(ws);
			}
			if (sess->IsLocked())
				canJoin = false;
		} else if (m_sessionName != NULL) {
			paf::wstring ws;
			paf::common::Utf8ToUtf16(inv->GetSubject(), &ws, 0);
			static_cast<paf::ui::Text *>(m_sessionName)->SetString(ws);
		}

		if (m_joinBtn != NULL)
			static_cast<paf::ui::ButtonBase *>(m_joinBtn)->Enable(canJoin);
		if (m_lockNotice != NULL) {
			if (!canJoin) {
				const wchar_t *s =
					GetApp()->GetPlugin()->GetString(paf::IDParam(kStrSessionFull));
				if (s != NULL) {
					paf::wstring ws(s);
					static_cast<paf::ui::Text *>(m_lockNotice)->SetString(ws);
				}
				m_lockNotice->Show(0xff, NULL, NULL, 0.0f);
			} else {
				m_lockNotice->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
		if (m_scrollBox != NULL)
			AdjustScrollContentHeight(m_scrollBox, 24.0f);
	}

	void ShowWaitWithCancel(SceUInt32 msgResId)
	{
		if (GetApp()->GetDialogMgr() == NULL)
			return;
		IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
		pl->m_dialogType = DIALOG_TYPE_MSG;
		pl->m_msgResId = msgResId;
		pl->m_layout = SceCommonGuiDialog_F8B2D7E1;
		pl->m_cancelEventId = EV_DIALOG_CLOSE;
		GetApp()->GetDialogMgr()->OpenDialog(pl);
		m_waitDialogId = DIALOG_TYPE_MSG;
	}

	void DismissWaitDialog()
	{
		if (m_waitDialogId >= 0 && GetApp()->GetDialogMgr() != NULL) {
			GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
			m_waitDialogId = -1;
		}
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

		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnBack), 0);
		m_joinBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnJoin), 0);
		m_deleteBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnDelete), 0);
		m_membersBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnMembers), 0);
		m_spinner = m_pageWidget->FindChild(paf::IDParam(kIdBusySpinner), 0);
		m_scrollBox = m_pageWidget->FindChild(paf::IDParam(kIdContentScroll), 0);
		m_senderAvatar = m_pageWidget->FindChild(paf::IDParam(kIdSenderAvatar), 0);
		m_senderName = m_pageWidget->FindChild(paf::IDParam(kIdSenderName), 0);
		m_dateText = m_pageWidget->FindChild(paf::IDParam(kIdDateText), 0);
		m_sessionName = m_pageWidget->FindChild(paf::IDParam(kIdSessionName), 0);
		m_sessionStatus = m_pageWidget->FindChild(paf::IDParam(kIdSessionStatus), 0);
		m_sessionImage = m_pageWidget->FindChild(paf::IDParam(kIdSessionImage), 0);
		m_memberCountText = m_pageWidget->FindChild(paf::IDParam(kIdMemberCountText), 0);
		m_elapsedTimeText = m_pageWidget->FindChild(paf::IDParam(kIdElapsedTimeText), 0);
		m_messageText = m_pageWidget->FindChild(paf::IDParam(kIdMessageText), 0);
		m_gameIcon = m_pageWidget->FindChild(paf::IDParam(kIdGameIcon), 0);
		m_gameTitle = m_pageWidget->FindChild(paf::IDParam(kIdGameTitle), 0);
		m_lockNotice = m_pageWidget->FindChild(paf::IDParam(kIdLockNotice), 0);

		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(0x10000008, this);
		if (m_joinBtn != NULL)
			m_joinBtn->AddEventListener(0x10000008, this);
		if (m_deleteBtn != NULL)
			m_deleteBtn->AddEventListener(0x10000008, this);
		if (m_membersBtn != NULL)
			m_membersBtn->AddEventListener(0x10000008, this);

		PopulateDetail();
		if (!m_invitationId.empty()) {
			m_loading = true;
			StartBusySpinner(m_spinner, NULL, NULL);
			GetApp()->GetTaskMgr()->Enqueue(CreateDetailTask(m_invitationId, true));
		}
	}

	virtual void OnDeactivate(SceInt32 toPageId)
	{
		DismissWaitDialog();
		PageBase::OnDeactivate(toPageId);
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;

		switch (ev->m_id) {
		case EV_SI_DETAIL_DONE: {
			m_loading = false;
			HideRefreshSpinner(m_spinner, NULL, NULL);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				ShowErrorDialog(ret);
			} else {
				PopulateDetail();
				IntrusivePtr<SiInvitationEntry> entry =
					GetApp()->GetDataMgr()->GetDetailItem();
				if (entry.Get() != NULL && entry->GetInvitation() != NULL) {
					const paf::string &sid =
						entry->GetInvitation()->GetSessionId();
					if (!sid.empty())
						GetApp()->GetTaskMgr()->Enqueue(
							CreateSessionInfoTask(sid, true));
				}
			}
			break;
		}
		case EV_SI_SESSION_INFO_DONE:
		case EV_SI_INDEX_ICON_DONE:
		case EV_SI_SESSION_IMAGE_DONE:
		case EV_NET_FETCH_PROFILE_DONE:
			PopulateDetail();
			break;
		case EV_TIMER_TICK:
			PopulateDetail();
			break;
		case EV_DETAIL_DELETE_CONFIRM:
			if (ev->m_valueA == 1) {
				ShowWaitWithCancel(kStrWaitDeleting);
				GetApp()->GetTaskMgr()->Enqueue(CreateDeleteTask(m_invitationId));
			}
			break;
		case EV_SI_DELETE_DONE: {
			DismissWaitDialog();
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				ShowErrorDialog(ret);
			} else {
				if (GetApp()->GetDataMgr() != NULL)
					GetApp()->GetDataMgr()->RemoveListItemById(m_invitationId);
				GetApp()->GetPageMgr()->SwitchToPage(PAGE_ID_LIST);
			}
			break;
		}
		case EV_SI_JOIN_DONE: {
			DismissWaitDialog();
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				ShowErrorDialog(ret);
			} else {
				GetApp()->GetTaskMgr()->Enqueue(
					CreateUpdateFlagTask(m_invitationId, 0x3u));
				GetApp()->RequestFinish(SCE_COMMON_DIALOG_RESULT_OK, SCE_OK);
			}
			break;
		}
		case EV_DIALOG_CLOSE:
			GetApp()->GetTaskMgr()->CancelTasks();
			GetApp()->GetServiceClient().AbortAll();
			m_waitDialogId = -1;
			break;
		default:
			PageBase::OnEvent(ev);
			break;
		}
	}

	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
	{
		(void)ev;
		if (type == 0x10000008) {
			if (self == m_backBtn) {
				GetApp()->GetPageMgr()->SwitchToPage(PAGE_ID_LIST);
				return SCE_OK;
			}
			if (self == m_joinBtn) {
				IntrusivePtr<SiInvitationEntry> entry =
					GetApp()->GetDataMgr()->GetDetailItem();
				if (entry.Get() == NULL || entry->GetInvitation() == NULL) {
					ShowErrorDialog(kErrInvalidParam);
					return SCE_OK;
				}
				const paf::string &sid = entry->GetInvitation()->GetSessionId();
				if (sid.empty()) {
					ShowErrorDialog(kErrInvalidParam);
					return SCE_OK;
				}
				ShowWaitWithCancel(kStrWaitJoining);
				GetApp()->GetTaskMgr()->Enqueue(CreateJoinTask(sid));
				return SCE_OK;
			}
			if (self == m_deleteBtn) {
				IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
				pl->m_dialogType = DIALOG_TYPE_MSG;
				pl->m_msgResId = kStrConfirmDelete;
				pl->m_layout = SceCommonGuiDialog_6CD802FC;
				pl->m_okEventId = EV_DETAIL_DELETE_CONFIRM;
				GetApp()->GetDialogMgr()->OpenDialog(pl);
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
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_joinBtn;
	paf::ui::Widget *m_deleteBtn;
	paf::ui::Widget *m_membersBtn;
	paf::ui::Widget *m_spinner;
	paf::ui::Widget *m_scrollBox;
	paf::ui::Widget *m_senderAvatar;
	paf::ui::Widget *m_senderName;
	paf::ui::Widget *m_dateText;
	paf::ui::Widget *m_sessionName;
	paf::ui::Widget *m_sessionStatus;
	paf::ui::Widget *m_sessionImage;
	paf::ui::Widget *m_memberCountText;
	paf::ui::Widget *m_elapsedTimeText;
	paf::ui::Widget *m_messageText;
	paf::ui::Widget *m_gameIcon;
	paf::ui::Widget *m_gameTitle;
	paf::ui::Widget *m_lockNotice;
	paf::string m_invitationId;
	bool m_loading;
	SceInt32 m_waitDialogId;
};

} /* namespace */

PageBase *CreateInvitationDetailPage()
{
	return new InvitationDetailPage();
}

} /* namespace si_dlg */
