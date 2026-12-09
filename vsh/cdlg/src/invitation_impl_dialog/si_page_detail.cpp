/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationDetailPage (0x81011f70..0x81017ce6, pageId=4, res=0xB1A2FE88) -
 * SESSION_INVITATION detail view, session info/members/elapsed time, and launch URI.
 */
#include <stddef.h>
#include <scetypes.h>
#include <appmgr.h>
#include <std/math.h>
#include <std/string.h>
#include <common/string_util.h>
#include <rtc/rtc.h>
#include <timer/timer.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_corner_button.h>
#include <widget/w_plane_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kRootPlaneId           = 0x5ED25F58u;
static const SceUInt32 kBodyTemplateId        = 0x073DCA7Au;
static const SceUInt32 kScrollBoxId           = 0xC8FF2005u;
static const SceUInt32 kBalloonWidgetId       = 0xCDC21995u;
static const SceUInt32 kAvatarPlaneId         = 0x4B4C10EBu;
static const SceUInt32 kSenderTextId          = 0x8D79DBE4u;
static const SceUInt32 kMsgTextId             = 0xF6B59A54u;
static const SceUInt32 kDateTextId            = 0xA2882C1Au;

static const SceUInt32 kCardHostBoxId         = 0xA8AF1737u;
static const SceUInt32 kCardTemplateId        = 0x2FBB3072u;
static const SceUInt32 kCardBgPlaneId         = 0xB6C4B5EBu;
static const SceUInt32 kCardResizeBoxId       = 0x42F4ACC7u;
static const SceUInt32 kCardInnerBoxId        = 0x2D8AF5B1u;
static const SceUInt32 kTitleIconPlaneId      = 0x0326F5D8u;
static const SceUInt32 kTitleNameTextId       = 0x0EC240C5u;
static const SceUInt32 kExpireTextId          = 0x440D46EEu;
static const SceUInt32 kPlatformHintTextId    = 0xF0CCE0DBu;
static const SceUInt32 kPs4BadgeId            = 0xC35130ECu;
static const SceUInt32 kVitaBadgeId           = 0x8056142Du;
static const SceUInt32 kLaunchBtnId           = 0x1B2E71E6u;

static const SceUInt32 kSessionNameTextId     = 0xFA750875u;
static const SceUInt32 kSessionBoxId          = 0x9683F0FAu;
static const SceUInt32 kSessionTemplateId     = 0xBA5E7559u;
static const SceUInt32 kElapsedTimeTextId     = 0x2841733Fu;
static const SceUInt32 kMemberCountTextId     = 0x701F5865u;
static const SceUInt32 kMemberChipHostBoxId   = 0x08427EB9u;
static const SceUInt32 kMemberBtnId           = 0x25156420u;
static const SceUInt32 kSessionImagePlaneId   = 0x13CB55D5u;

static const SceUInt32 kStatusHostBoxId       = 0x550696ACu;
static const SceUInt32 kStatusTemplateId      = 0x21835295u;
static const SceUInt32 kStatusTextId          = 0x65323380u;

static const SceUInt32 kMemberContainerTmplId = 0xABE655DBu;
static const SceUInt32 kMemberContainerId     = 0xAEEADCCCu;
static const SceUInt32 kMemberRowTmplId       = 0xE63272BAu;
static const SceUInt32 kMemberRowId           = 0xBC67DA73u;
static const SceUInt32 kMemberChipTmplId      = 0x2D5E8B1Bu;
static const SceUInt32 kMemberChipId          = 0x71A12145u;
static const SceUInt32 kMemberChipAvatarId    = 0x660421B5u;
static const SceUInt32 kMemberChipNameId      = 0xBC928D69u;

static const SceUInt32 kFooterTemplateId      = 0x51057E17u;
static const SceUInt32 kFooterPlaneId         = 0xF801F00Eu;
static const SceUInt32 kFooterPartsTmplId     = 0x37DD78B9u;
static const SceUInt32 kBackBtnId             = 0x0505EB40u;
static const SceUInt32 kCornerBackTemplateId  = 0x834C912Bu;
static const SceUInt32 kCornerBackBtnId       = 0x8A2D16CDu;
static const SceUInt32 kBusyShowTextId        = 0xE9FAA7B3u;
static const SceUInt32 kRefreshBtnId          = 0x5A25B92Bu;
static const SceUInt32 kSpinnerPlaneId        = 0x4DF4C6B3u;
static const SceUInt32 kUpdatedTimeTextId     = 0x5F63DDFEu;
static const SceUInt32 kBusyHideTextId        = 0x5EB2A082u;

static const SceUInt32 kTexBalloonSelf        = 0x91661F69u;
static const SceUInt32 kTexBalloonOther       = 0x580EB100u;
static const SceUInt32 kTexDefaultTitleIcon   = 0xB8B2468Du;
static const SceUInt32 kTexDefaultSessionImg  = 0x3C9F83C2u;

static const SceUInt32 kStrLoadError          = 0x5514BA2Du;
static const SceUInt32 kStrExpiredLabel       = 0x7B505BD4u;
static const SceUInt32 kStrDefaultHint        = 0x8B86CCB8u;
static const SceUInt32 kStrNotVitaHint        = 0xCDB7ACFAu;
static const SceUInt32 kStrWaitMsg            = 0x632B6733u;
static const SceUInt32 kStrSessionEnded       = 0xC13237B6u;
static const SceUInt32 kStrSessionLocked      = 0xE5278FA5u;

static const SceUInt32 kFlagLoadingDetail     = 0x10000u;
static const SceUInt32 kFlagLoadingTitleIcon  = 0x80000u;
static const SceUInt32 kFlagLoadingSessionImg = 0x100000u;

} /* anonymous namespace */

InvitationDetailPage::InvitationDetailPage()
	: m_memberChipsLaidOut(false),
	  m_pendingLaunch(false),
	  m_platformFlags(0),
	  m_balloon(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_titleIcon(NULL),
	  m_sessionImagePlane(NULL),
	  m_launchBtn(NULL),
	  m_memberChipHost(NULL),
	  m_avatar(NULL),
	  m_scrollView(NULL),
	  m_senderText(NULL),
	  m_headerExtra(NULL),
	  m_memberBtn(NULL),
	  m_msgText(NULL),
	  m_platformHint(NULL),
	  m_updatedTimeText(NULL),
	  m_dateText(NULL),
	  m_elapsedTimeText(NULL),
	  m_memberCountText(NULL),
	  m_titleNameText(NULL),
	  m_cardBox(NULL),
	  m_sessionNameText(NULL),
	  m_expireText(NULL),
	  m_titleIconUrl("")
{
}

InvitationDetailPage::~InvitationDetailPage()
{
}

void InvitationDetailPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
{
	IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->GetObject().Get()));
	if (user.Get() == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	if (m_entry.Get() != NULL && m_entry->GetSender().Get() == user.Get())
		user->ApplyToWidgets(plugin, m_avatar, m_balloon, NULL, NULL);

	if (m_memberChipHost == NULL)
		return;

	paf::ui::Widget *container =
		m_memberChipHost->FindChild(paf::IDParam(kMemberContainerId), 0);
	if (container == NULL)
		return;

	paf::IDParam userId(user->GetOnlineId());
	SceUInt32 targetHash = userId.GetIDHash();
	for (int32_t i = 0; i < static_cast<int32_t>(container->m_children.size()); ++i) {
		paf::ui::Widget *row = container->GetChild(i);
		if (row == NULL)
			continue;
		for (int32_t j = 0; j < static_cast<int32_t>(row->m_children.size()); ++j) {
			paf::ui::Widget *chip = row->GetChild(j);
			if (chip != NULL && chip->m_name.GetIDHash() == targetHash) {
				paf::ui::Widget *av =
					chip->FindChild(paf::IDParam(kMemberChipAvatarId), 0);
				user->ApplyToWidgets(plugin, av, NULL, NULL, NULL);
			}
		}
	}
}

void InvitationDetailPage::OnTitleIconDone(IntrusivePtr<DialogEvent> ev, bool matchUrl)
{
	IntrusivePtr<IconEntry> icon(static_cast<IconEntry *>(ev->GetObject().Get()));
	if (icon.Get() == NULL)
		return;
	if (matchUrl && icon->m_url != m_titleIconUrl)
		return;

	m_stateFlags &= ~kFlagLoadingTitleIcon;
	HideBusyIfIdle(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);

	if (ev->m_valueA == 0 && icon->m_surface.get() != NULL && m_titleIcon != NULL) {
		m_titleIconEntry = icon;
		m_titleIcon->SetTexture(icon->m_surface);
		m_titleIcon->Show(0xff, NULL, NULL, 0.0f);
	}
}

void InvitationDetailPage::OnSessionImageDone(IntrusivePtr<DialogEvent> ev)
{
	IntrusivePtr<RefObj> evObj = ev->GetObject();
	if (evObj.Get() != m_sessionImageTask.Get())
		return;

	m_stateFlags &= ~kFlagLoadingSessionImg;
	HideBusyIfIdle(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);

	IntrusivePtr<IconEntry> img = GetApp()->GetDataMgr()->GetSessionImage();
	if (img.Get() == NULL)
		return;

	paf::intrusive_ptr<paf::graph::Surface> surf = img->m_surface;
	if (surf.get() == NULL)
		return;

	if (m_sessionImagePlane != NULL)
		m_sessionImagePlane->SetTexture(img->m_surface);
}

void InvitationDetailPage::ShowErrorDialog(SceInt32 errorCode, SceUInt32 msgResId)
{
	paf::wstring body(L"");
	if (msgResId != 0) {
		const wchar_t *msg = GetApp()->GetPlugin()->GetString(paf::IDParam(msgResId));
		body = (msg != NULL) ? msg : L"";
	}

	IntrusivePtr<DialogCtrlBase> ctrl(new ErrorDialogCtrl(errorCode, body, 0, 0));
	GetApp()->GetDialogMgr()->OpenDialog(ctrl, IntrusivePtr<PageBase>(this));
}

void InvitationDetailPage::LaunchSession()
{
	if (m_sessionEntry.Get() == NULL || m_sessionEntry->GetSession() == NULL) {
		ShowErrorDialog(0, kStrSessionEnded);
		return;
	}

	if (m_sessionEntry->GetSession()->GetSessionLockFlag()) {
		ShowErrorDialog(0, kStrSessionLocked);
		return;
	}

	const char *titleIdStr = GetApp()->GetTitleIdStr().c_str();
	const char *sessionId = m_sessionEntry->GetSession()->GetSessionId();
	const char *invId = (m_entry.Get() != NULL && m_entry->GetInvitation() != NULL)
				    ? m_entry->GetInvitation()->GetInvitationId()
				    : "";
	paf::string uri;
	si_core::FormatStringV(
		uri, "psgm:play?&type=SESSION_INVITATION&titleid=%s&sessionid=%s&invitationid=%s",
		titleIdStr, sessionId != NULL ? sessionId : "", invId != NULL ? invId : "");

	sceAppMgrLaunchAppByUri(0x00120000, uri.c_str());
	GetApp()->SetResult(m_entry, m_sessionEntry, 0, 0, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
}

void InvitationDetailPage::PopulateMemberChips()
{
	if (m_memberChipHost == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::ui::Widget *oldContainer =
		m_memberChipHost->FindChild(paf::IDParam(kMemberContainerId), 0);
	if (oldContainer != NULL)
		oldContainer->DestroyWidget();

	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(m_memberChipHost, paf::IDParam(kMemberContainerTmplId), openParam);
	paf::ui::Widget *container =
		m_memberChipHost->FindChild(paf::IDParam(kMemberContainerId), 0);
	if (container == NULL)
		return;

	paf::Plugin::TemplateOpenParam rowParam;
	plugin->TemplateOpen(container, paf::IDParam(kMemberRowTmplId), rowParam);
	paf::ui::Widget *row = container->FindChild(paf::IDParam(kMemberRowId), 0);
	if (row != NULL)
		row->AddEventListener(0x00100004, this, true);

	if (m_sessionEntry.Get() != NULL) {
		paf::vector<IntrusivePtr<UserItem> > members =
			GetApp()->GetDataMgr()->GetSessionMembersSnapshot();
		SceSize count = (members.size() <= 6) ? members.size() : 6;
		for (SceSize i = 0; i < count; ++i) {
			IntrusivePtr<UserItem> user = members[i];
			if (user.Get() == NULL)
				break;

			paf::Plugin::TemplateOpenParam chipParam;
			plugin->TemplateOpen(row, paf::IDParam(kMemberChipTmplId), chipParam);
			paf::ui::Widget *chip =
				(row != NULL) ? row->FindChild(paf::IDParam(kMemberChipId), 0)
					      : NULL;
			if (chip == NULL)
				continue;

			chip->Hide(0xff, NULL, NULL, 0.0f);

			paf::ui::Plane *av =
				SI_FIND_CHILD_CAST(chip, kMemberChipAvatarId, paf::ui::Plane);
			if (av != NULL) {
				user->ApplyToWidgets(plugin, av, NULL, NULL, NULL);
				av->Hide(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Text *nameText =
				SI_FIND_CHILD_CAST(chip, kMemberChipNameId, paf::ui::Text);
			if (nameText != NULL) {
				nameText->SetString(user->GetOnlineIdWide());
				nameText->Hide(0xff, NULL, NULL, 0.0f);
			}

			chip->SetName(user->GetOnlineId());
		}

		if (m_memberBtn != NULL) {
			if (count > 0)
				m_memberBtn->Enable(false);
			else
				m_memberBtn->Disable(false);
		}
	}

	m_memberChipsLaidOut = false;
}

void InvitationDetailPage::UpdateElapsedTime()
{
	if (m_elapsedTimeText == NULL || m_sessionEntry.Get() == NULL ||
	    m_sessionEntry->GetSession() == NULL) {
		return;
	}

	paf::rtc::Tick nowTick = 0;
	paf::rtc::GetCurrentNetworkTick(&nowTick);

	SceUInt64 createTick = m_sessionEntry->GetSession()->GetSessionCreateTick();
	SceUInt64 elapsedSec = 0;
	if (nowTick > createTick)
		elapsedSec = (nowTick - createTick) / 1000000ULL;

	SceUInt32 sec = static_cast<SceUInt32>(elapsedSec % 60ULL);
	SceUInt64 totalMin = static_cast<SceUInt64>(
		sce_paf_floor(static_cast<double>(elapsedSec / 60ULL)));
	SceUInt32 min = static_cast<SceUInt32>(totalMin % 60ULL);
	SceUInt64 totalHr = static_cast<SceUInt64>(
		sce_paf_floor(static_cast<double>(elapsedSec / 3600ULL)));
	SceUInt32 hr = static_cast<SceUInt32>(totalHr % 99ULL);

	paf::string formatted = paf::common::FormatString("%02d:%02d:%02d", hr, min, sec);
	m_elapsedTimeText->SetString(si_core::Utf8ToUtf16(formatted));
}

void InvitationDetailPage::UpdateSessionUi()
{
	if (m_entry.Get() != NULL && m_entry->IsExpired()) {
		if (m_elapsedTimeText != NULL)
			m_elapsedTimeText->SetString(paf::wstring(L""));
		if (m_sessionNameText != NULL)
			m_sessionNameText->SetString(paf::wstring(L""));
		if (m_memberCountText != NULL)
			m_memberCountText->SetString(paf::wstring(L""));

		if (m_pageWidget != NULL) {
			paf::ui::Box *statusHost =
				SI_FIND_CHILD_CAST(m_pageWidget, kStatusHostBoxId, paf::ui::Box);
			if (statusHost != NULL) {
				for (int32_t i = 0; i < static_cast<int32_t>(statusHost->m_children.size()); ++i) {
					paf::ui::Widget *child = statusHost->GetChild(i);
					if (child != NULL)
						child->DestroyWidget();
				}
			}
		}

		if (m_sessionImagePlane != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> tex =
				GetApp()->GetPlugin()->GetTexture(
					paf::IDParam(kTexDefaultSessionImg));
			m_sessionImagePlane->SetTexture(tex);
		}
		if (m_memberBtn != NULL)
			m_memberBtn->Disable(false);
		PopulateMemberChips();
		return;
	}

	if (m_sessionEntry.Get() == NULL || m_sessionEntry->GetSession() == NULL)
		return;

	si_core::SiSession *sess = m_sessionEntry->GetSession();
	paf::Plugin *plugin = GetApp()->GetPlugin();

	if (m_sessionNameText != NULL) {
		const wchar_t *name = sess->GetSessionName();
		m_sessionNameText->SetString(paf::wstring(name != NULL ? name : L""));
	}

	if (m_memberCountText != NULL) {
		paf::string countStr = paf::common::FormatString(
			"%d/%d", static_cast<int>(sess->GetMemberCount()),
			static_cast<int>(sess->GetSessionMaxUser()));
		m_memberCountText->SetString(si_core::Utf8ToUtf16(countStr));
	}

	if (m_pageWidget != NULL) {
		paf::ui::Box *statusHost =
			SI_FIND_CHILD_CAST(m_pageWidget, kStatusHostBoxId, paf::ui::Box);
		const wchar_t *statusW = sess->GetSessionStatus();
		paf::wstring statusStr(statusW != NULL ? statusW : L"");
		if (statusHost != NULL) {
			if (!statusStr.empty()) {
				bool opened = true;
				if (statusHost->m_children.size() == 0) {
					paf::Plugin::TemplateOpenParam openParam;
					opened = (plugin->TemplateOpen(
							  statusHost,
							  paf::IDParam(kStatusTemplateId),
							  openParam) == 0);
				}
				if (opened) {
					paf::ui::Text *statusText = SI_FIND_CHILD_CAST(
						statusHost, kStatusTextId, paf::ui::Text);
					if (statusText != NULL)
						statusText->SetString(statusStr);
				}
			} else {
				for (int32_t i = 0; i < static_cast<int32_t>(statusHost->m_children.size()); ++i) {
					paf::ui::Widget *child = statusHost->GetChild(i);
					if (child != NULL)
						child->DestroyWidget();
				}
			}
		}
	}

	UpdateElapsedTime();
	PopulateMemberChips();
}

void InvitationDetailPage::UpdateUi()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();

	if (m_sessionEntry.Get() == NULL && m_entry.Get() == NULL) {
		if (m_balloon != NULL)
			m_balloon->Hide(0xff, NULL, NULL, 0.0f);
		if (m_avatar != NULL)
			m_avatar->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}

	IntrusivePtr<UserItem> sender;
	if (m_entry.Get() != NULL)
		sender = m_entry->GetSender();

	if (m_senderText != NULL) {
		paf::wstring name = (sender.Get() != NULL) ? sender->GetOnlineIdWide()
							   : paf::wstring(L"");
		m_senderText->SetString(name);
	}

	if (m_titleNameText != NULL && m_entry.Get() != NULL) {
		IntrusivePtr<SiTitleInfo> ti = m_entry->GetTitleInfo();
		if (ti.Get() != NULL && !ti->m_npTitleName.empty()) {
			paf::wstring titleW = si_core::Utf8ToUtf16(ti->m_npTitleName);
			for (SceSize i = 0; i < titleW.size(); ++i) {
				if (titleW[i] == L'\n')
					titleW[i] = L' ';
			}
			m_titleNameText->SetString(titleW);
		}
	}

	if (m_dateText != NULL && m_entry.Get() != NULL && m_entry->GetInvitation() != NULL) {
		m_dateText->SetString(FormatUtcDateTime(
			m_entry->GetInvitation()->GetReceivedDateTick(), L"%x %X"));
	}

	if (m_msgText != NULL && m_entry.Get() != NULL && m_entry->GetInvitation() != NULL) {
		const wchar_t *msgW = m_entry->GetInvitation()->GetMessage();
		m_msgText->SetString(paf::wstring(msgW != NULL ? msgW : L""));
	}

	if (m_entry.Get() != NULL && m_entry->IsExpired()) {
		DisableLaunchButton(m_launchBtn);
		if (m_expireText != NULL) {
			const wchar_t *str = plugin->GetString(paf::IDParam(kStrExpiredLabel));
			m_expireText->SetString(paf::wstring(str != NULL ? str : L""));
		}
		if (m_platformHint != NULL && (m_platformFlags & 1u) != 0)
			m_platformHint->SetString(paf::wstring(L""));
	}

	if (m_avatar != NULL) {
		m_avatar->Show(0xff, NULL, NULL, 0.0f);
		if (m_balloon != NULL) {
			m_balloon->Show(0xff, NULL, NULL, 0.0f);
			paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 avatarPos = m_avatar->GetPos(0, NULL, zero);
			paf::math::v4 balloonPos = m_balloon->GetPos(0, NULL, zero);

			AttachUserAvatarBg(m_balloon, sender);

			if (sender.Get() != NULL && (sender->m_flags & 1u) != 0) {
				paf::math::v4 balloonSize = *m_balloon->GetSize(0);
				balloonPos.set_x(0.0f);
				avatarPos.set_x(balloonSize.extract_x() + 14.0f);
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(kTexBalloonSelf));
				m_balloon->SetTexture(tex, 0, 0);
			} else {
				paf::math::v4 avatarSize = *m_avatar->GetSize(0);
				avatarPos.set_x(0.0f);
				balloonPos.set_x(avatarSize.extract_x() + 14.0f);
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(kTexBalloonOther));
				m_balloon->SetTexture(tex, 0, 0);
			}

			m_avatar->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
					 NULL, NULL);
			m_balloon->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
					  NULL, NULL);
		}
		if (sender.Get() != NULL)
			sender->ApplyToWidgets(plugin, m_avatar, m_balloon, NULL, NULL);
	}
}

SceInt32 InvitationDetailPage::LoadDetailEntry()
{
	IntrusivePtr<SiInvitationEntry> detail = GetApp()->GetDataMgr()->GetDetailItem();
	if (detail.Get() == NULL)
		return -1;

	m_entry = detail;
	m_sessionEntry = detail->GetSessionEntry();
	return 0;
}

void InvitationDetailPage::OnDetailDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->GetObject().Get() != m_detailTask.Get())
		return;

	StopPowerTickTimer();
	m_stateFlags &= ~kFlagLoadingDetail;

	if (ev->m_valueA != 0) {
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		if (m_pendingLaunch) {
			ShowErrorDialog(static_cast<SceInt32>(ev->m_valueA), 0);
			m_pendingLaunch = false;
		}
		return;
	}

	if (LoadDetailEntry() != 0) {
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		return;
	}

	IntrusivePtr<SiTitleInfo> ti =
		(m_entry.Get() != NULL) ? m_entry->GetTitleInfo() : IntrusivePtr<SiTitleInfo>();
	if (m_titleIconEntry.Get() == NULL && ti.Get() != NULL) {
		m_stateFlags |= kFlagLoadingTitleIcon;
		if (!ti->m_npTitleIconUrl.empty()) {
			m_titleIconUrl = ti->m_npTitleIconUrl;
			IntrusivePtr<StringPayload> payload(new StringPayload(m_titleIconUrl));
			GetApp()->GetEventMgr().PostSub(
				EV_NET_LOAD_IMAGE, 0, 0, IntrusivePtr<RefObj>(payload.Get()));
		} else {
			GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_TITLE_ICON);
		}
	}

	EnqueueUpdateFlagTask(m_entry, 1);
	UpdateUi();
	UpdateSessionUi();

	if (m_pendingLaunch) {
		LaunchSession();
		m_pendingLaunch = false;
	}

	m_stateFlags |= kFlagLoadingSessionImg;
	m_sessionImageTask = EnqueueFetchSessionImageTask(m_sessionEntry);
	if (m_sessionImageTask.Get() == NULL)
		m_stateFlags &= ~kFlagLoadingSessionImg;

	FinishBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
}

SceInt32 InvitationDetailPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	if (!IsActive())
		return 0;

	switch (ev->m_id) {
	case EV_ERROR_ONLY_OK:
		m_pendingLaunch = false;
		break;

	case EV_NET_FETCH_TITLE_ICON_DONE:
		OnTitleIconDone(ev, false);
		break;

	case EV_NET_LOAD_IMAGE_DONE:
		OnTitleIconDone(ev, true);
		break;

	case EV_NET_FETCH_PROFILE_DONE:
		OnProfileDone(ev);
		break;

	case EV_TASK_INIT_DONE:
		HandleInitOrErrorEvent(ev, m_backBtn);
		break;

	case EV_TASK_DETAIL_DONE:
		OnDetailDone(ev);
		break;

	case EV_TASK_SESSION_IMAGE_DONE:
		OnSessionImageDone(ev);
		break;

	default:
		break;
	}
	return 0;
}

void InvitationDetailPage::LayoutMemberChips()
{
	if (m_memberChipsLaidOut || m_memberChipHost == NULL)
		return;

	paf::ui::Widget *container =
		m_memberChipHost->FindChild(paf::IDParam(kMemberContainerId), 0);
	if (container == NULL)
		return;

	paf::ui::Widget *row = container->FindChild(paf::IDParam(kMemberRowId), 0);
	if (row == NULL)
		return;

	row->SetName("default");

	float totalW = 0.0f;
	int32_t count = static_cast<int32_t>(row->m_children.size());
	int32_t i = 0;
	for (; i < count; ++i) {
		paf::ui::Widget *chip = row->GetChild(i);
		if (chip == NULL)
			continue;

		float nextW = totalW + chip->GetSize(0)->extract_x();
		if (nextW > 678.0f)
			break;

		chip->SetParent(row, NULL, 0);
		chip->Show(0xff, NULL, NULL, 0.0f);

		paf::ui::Plane *av =
			SI_FIND_CHILD_CAST(chip, kMemberChipAvatarId, paf::ui::Plane);
		if (av != NULL)
			av->Show(0xff, NULL, NULL, 0.0f);

		paf::ui::Text *nameText =
			SI_FIND_CHILD_CAST(chip, kMemberChipNameId, paf::ui::Text);
		if (nameText != NULL)
			nameText->Show(0xff, NULL, NULL, 0.0f);

		m_memberChipsLaidOut = true;
		totalW = nextW + 12.0f;
	}

	for (; i < static_cast<int32_t>(row->m_children.size()); ++i) {
		paf::ui::Widget *overflow = row->GetChild(i);
		if (overflow != NULL)
			overflow->DestroyWidget();
	}
}

void InvitationDetailPage::SyncCardSize()
{
	if (m_pageWidget == NULL)
		return;

	paf::ui::Box *box = SI_FIND_CHILD_CAST(m_pageWidget, kCardResizeBoxId, paf::ui::Box);
	if (box == NULL)
		return;

	paf::ui::Plane *bg = SI_FIND_CHILD_CAST(m_pageWidget, kCardBgPlaneId, paf::ui::Plane);
	if (bg != NULL) {
		paf::math::v4 sz = *box->GetSize(0);
		bg->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

void InvitationDetailPage::OnOpenMemberList()
{
	m_stateFlags |= 2u;
	GetApp()->GetEventMgr().PostMain(
		EV_PAGE_ACTIVATE, PAGE_ID_MEMBER_LIST, 0,
		IntrusivePtr<RefObj>(m_entry.Get()));
}

void InvitationDetailPage::OnLaunchDecide()
{
	m_pendingLaunch = true;

	MsgDialogCtrl *ctrl = new MsgDialogCtrl(
		kStrWaitMsg, SceCommonGuiDialog_F8B2D7E1, 0, EV_ERROR_ONLY_OK);
	if (ctrl == NULL) {
		FinishDialogWithError(kErrLackSslPool);
		return;
	}

	GetApp()->GetDialogMgr()->OpenDialog(
		IntrusivePtr<DialogCtrlBase>(ctrl), IntrusivePtr<PageBase>(this));

	if (!GetApp()->GetTaskMgr()->HasTaskByMask(TASK_BIT_DETAIL)) {
		m_detailTask = EnqueueFetchDetailTask(m_entry, m_sessionEntry);
		if (m_detailTask.Get() == NULL)
			GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
		else
			m_stateFlags |= kFlagLoadingDetail;
	}
}

void InvitationDetailPage::OnCornerBack()
{
	GetApp()->GetTaskMgr()->CancelByMask(
		TASK_BIT_DETAIL | TASK_BIT_SESSION_IMAGE | TASK_BIT_UPDATE_FLAG);
	GetApp()->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_INV_LIST);
}

void InvitationDetailPage::StartFetchDetail()
{
	StartBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);

	if (GetApp()->GetParam().mode == SCE_INVITATION_DIALOG_MODE_RECV) {
		m_detailTask = EnqueueFetchDetailTask(m_entry, m_sessionEntry);
		if (m_detailTask.Get() == NULL) {
			StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		} else {
			m_stateFlags |= kFlagLoadingDetail;
			StartPowerTickTimer();
		}
	} else {
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	}
}

int32_t InvitationDetailPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (self == NULL)
		return 0;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = w->m_name.GetIDHash();

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		switch (hash) {
		case kCornerBackBtnId:
			OnCornerBack();
			break;
		case kRefreshBtnId:
			StartFetchDetail();
			break;
		case kMemberBtnId:
			OnOpenMemberList();
			break;
		case kLaunchBtnId:
			OnLaunchDecide();
			break;
		case kBackBtnId:
			FinishDialogWithError(0);
			break;
		default:
			break;
		}
	} else if (type == 0x00100004) {
		switch (hash) {
		case kScrollBoxId:
			AdjustScrollContentHeight(w, 0.0f);
			break;
		case kMemberRowId:
			LayoutMemberChips();
			break;
		case kCardResizeBoxId:
			SyncCardSize();
			break;
		default:
			break;
		}
	}

	return 0;
}

void InvitationDetailPage::OnClose()
{
	if (m_memberBtn != NULL)
		m_memberBtn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);

	if (m_memberChipHost != NULL) {
		paf::ui::Widget *defRow = m_memberChipHost->FindChild(paf::IDParam("default"), 0);
		if (defRow != NULL)
			defRow->DeleteEventListener(0x00100004, this);
		paf::ui::Widget *row = m_memberChipHost->FindChild(paf::IDParam(kMemberRowId), 0);
		if (row != NULL)
			row->DeleteEventListener(0x00100004, this);
	}

	if (m_pageWidget != NULL) {
		paf::ui::Box *cardBox =
			SI_FIND_CHILD_CAST(m_pageWidget, kCardResizeBoxId, paf::ui::Box);
		if (cardBox != NULL)
			cardBox->DeleteEventListener(0x00100004, this);

		paf::ui::Box *scrollBox =
			SI_FIND_CHILD_CAST(m_pageWidget, kScrollBoxId, paf::ui::Box);
		if (scrollBox != NULL)
			scrollBox->DeleteEventListener(0x00100004, this);
	}
}

bool InvitationDetailPage::InitWidgets()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::ui::Widget *page = OpenPageDefault(GetPageResId());
	if (page == NULL)
		return false;

	paf::Plugin::TemplateOpenParam bodyParam;
	plugin->TemplateOpen(page, paf::IDParam(kBodyTemplateId), bodyParam);

	paf::ui::Plane *root = SI_FIND_CHILD_CAST(page, kRootPlaneId, paf::ui::Plane);
	if (root == NULL)
		return false;

	m_pageWidget = root;
	m_senderText = SI_FIND_CHILD_CAST(root, kSenderTextId, paf::ui::Text);
	m_msgText = SI_FIND_CHILD_CAST(root, kMsgTextId, paf::ui::Text);
	if (m_msgText != NULL)
		m_msgText->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount, 512);
	m_dateText = SI_FIND_CHILD_CAST(root, kDateTextId, paf::ui::Text);
	m_balloon = root->FindChild(paf::IDParam(kBalloonWidgetId), 0);

	paf::ui::Box *scrollBox = SI_FIND_CHILD_CAST(root, kScrollBoxId, paf::ui::Box);
	if (scrollBox != NULL)
		scrollBox->AddEventListener(0x00100004, this, true);

	m_avatar = SI_FIND_CHILD_CAST(root, kAvatarPlaneId, paf::ui::Plane);

	paf::Plugin::TemplateOpenParam footerParam;
	plugin->TemplateOpen(root, paf::IDParam(kFooterTemplateId), footerParam);

	paf::ui::Plane *footer = SI_FIND_CHILD_CAST(root, kFooterPlaneId, paf::ui::Plane);
	if (footer != NULL) {
		paf::Plugin::TemplateOpenParam partsParam;
		plugin->TemplateOpen(footer, paf::IDParam(kFooterPartsTmplId), partsParam);

		m_backBtn = SI_FIND_CHILD_CAST(footer, kBackBtnId, paf::ui::PlaneButton);
		if (m_backBtn != NULL) {
			if (!GetApp()->GetServiceClient()->IsInitialized())
				m_backBtn->Disable(true);
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		}

		m_busyShowWidget = SI_FIND_CHILD_CAST(footer, kBusyShowTextId, paf::ui::Text);

		m_refreshBtn = SI_FIND_CHILD_CAST(footer, kRefreshBtnId, paf::ui::Button);
		if (m_refreshBtn != NULL) {
			m_refreshBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
		}

		m_spinnerPlane = SI_FIND_CHILD_CAST(footer, kSpinnerPlaneId, paf::ui::Plane);
		if (m_spinnerPlane != NULL) {
			m_spinnerPlane->SetOrigin(2, 2, 0, NULL);
			paf::Timer *timer = new paf::Timer();
			if (timer != NULL)
				timer->InitTimer(1000.0f, 0, 0, -1, NULL);
			paf::math::v4 rot(0.0f, 0.0f, -6.2831855f, 0.0f);
			m_spinnerPlane->SetRot(rot, 0, timer, 0x10010006, 0, 0.0f, NULL, NULL);
		}

		m_updatedTimeText = SI_FIND_CHILD_CAST(footer, kUpdatedTimeTextId, paf::ui::Text);
		if (m_updatedTimeText != NULL)
			m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Text *errText = SI_FIND_CHILD_CAST(footer, kBusyHideTextId, paf::ui::Text);
		m_busyHideWidget = errText;
		if (errText != NULL) {
			const wchar_t *str = plugin->GetString(paf::IDParam(kStrLoadError));
			errText->SetString(paf::wstring(str != NULL ? str : L""));
			errText->Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	paf::Plugin::TemplateOpenParam cornerParam;
	plugin->TemplateOpen(root, paf::IDParam(kCornerBackTemplateId), cornerParam);
	paf::ui::CornerButton *cornerBtn =
		SI_FIND_CHILD_CAST(root, kCornerBackBtnId, paf::ui::CornerButton);
	if (cornerBtn != NULL) {
		cornerBtn->Show(0xff, NULL, NULL, 0.0f);
		cornerBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
	}

	paf::ui::Box *cardHost = SI_FIND_CHILD_CAST(root, kCardHostBoxId, paf::ui::Box);
	if (cardHost == NULL)
		return false;

	paf::Plugin::TemplateOpenParam cardParam;
	plugin->TemplateOpen(cardHost, paf::IDParam(kCardTemplateId), cardParam);

	paf::ui::Plane *cardBg = SI_FIND_CHILD_CAST(cardHost, kCardBgPlaneId, paf::ui::Plane);
	if (cardBg != NULL) {
		m_launchBtn = SI_FIND_CHILD_CAST(cardBg, kLaunchBtnId, paf::ui::Button);
		if (m_launchBtn != NULL)
			m_launchBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

		m_cardBox = SI_FIND_CHILD_CAST(cardHost, kCardInnerBoxId, paf::ui::Box);
		m_titleNameText = SI_FIND_CHILD_CAST(cardHost, kTitleNameTextId, paf::ui::Text);

		m_titleIcon = SI_FIND_CHILD_CAST(cardBg, kTitleIconPlaneId, paf::ui::Plane);
		if (m_titleIcon != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(kTexDefaultTitleIcon));
			m_titleIcon->SetTexture(tex);
		}

		m_platformHint = SI_FIND_CHILD_CAST(root, kPlatformHintTextId, paf::ui::Text);
		if (m_platformHint != NULL) {
			const wchar_t *str = plugin->GetString(paf::IDParam(kStrDefaultHint));
			m_platformHint->SetString(paf::wstring(str != NULL ? str : L""));
			if ((m_platformFlags & 1u) == 0) {
				DisableLaunchButton(m_launchBtn);
				const wchar_t *notVita =
					plugin->GetString(paf::IDParam(kStrNotVitaHint));
				m_platformHint->SetString(
					paf::wstring(notVita != NULL ? notVita : L""));
			}
		}

		if ((m_platformFlags & 2u) == 0) {
			paf::ui::Widget *ps4 = cardBg->FindChild(paf::IDParam(kPs4BadgeId), 0);
			if (ps4 != NULL)
				ps4->DestroyWidget();
		}
		if ((m_platformFlags & 1u) == 0) {
			paf::ui::Widget *vita = cardBg->FindChild(paf::IDParam(kVitaBadgeId), 0);
			if (vita != NULL)
				vita->DestroyWidget();
		}

		m_expireText = SI_FIND_CHILD_CAST(cardBg, kExpireTextId, paf::ui::Text);

		paf::ui::Box *resizeBox =
			SI_FIND_CHILD_CAST(cardBg, kCardResizeBoxId, paf::ui::Box);
		if (resizeBox != NULL)
			resizeBox->AddEventListener(0x00100004, this, true);
	}

	m_sessionNameText = SI_FIND_CHILD_CAST(root, kSessionNameTextId, paf::ui::Text);

	paf::ui::Box *sessionBox = SI_FIND_CHILD_CAST(root, kSessionBoxId, paf::ui::Box);
	if (sessionBox != NULL) {
		paf::Plugin::TemplateOpenParam sessParam;
		plugin->TemplateOpen(sessionBox, paf::IDParam(kSessionTemplateId), sessParam);

		m_elapsedTimeText =
			SI_FIND_CHILD_CAST(sessionBox, kElapsedTimeTextId, paf::ui::Text);
		m_memberCountText =
			SI_FIND_CHILD_CAST(sessionBox, kMemberCountTextId, paf::ui::Text);
		m_memberChipHost =
			SI_FIND_CHILD_CAST(sessionBox, kMemberChipHostBoxId, paf::ui::Box);
		m_memberBtn = SI_FIND_CHILD_CAST(sessionBox, kMemberBtnId, paf::ui::Button);
		if (m_memberBtn != NULL) {
			m_memberBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			m_memberBtn->Disable(false);
		}
	}

	m_sessionImagePlane = SI_FIND_CHILD_CAST(root, kSessionImagePlaneId, paf::ui::Plane);
	if (m_sessionImagePlane != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex =
			plugin->GetTexture(paf::IDParam(kTexDefaultSessionImg));
		m_sessionImagePlane->SetTexture(tex);
	}

	return true;
}

void InvitationDetailPage::ApplyActivateParam(IntrusivePtr<RefObj> param)
{
	m_entry.Reset(NULL);
	m_sessionEntry.Reset(NULL);

	if (param.Get() == NULL)
		return;

	if (GetApp()->GetParam().mode == SCE_INVITATION_DIALOG_MODE_RECV) {
		m_entry.Reset(static_cast<SiInvitationEntry *>(param.Get()));
		m_sessionEntry = m_entry->GetSessionEntry();
		m_platformFlags = m_entry->m_platformMask;
	}
}

SceInt32 InvitationDetailPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	(void)fromPageId;

	m_stateFlags &= ~2u;
	ApplyActivateParam(param);

	if (m_pageWidget == NULL && !InitWidgets())
		return 0;

	StartFetchDetail();
	UpdateUi();
	return 1;
}

SceInt32 InvitationDetailPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;

	m_titleIconEntry.Reset(NULL);
	m_detailTask.Reset(NULL);
	m_sessionImageTask.Reset(NULL);
	m_stateFlags &= ~(kFlagLoadingDetail | kFlagLoadingTitleIcon | kFlagLoadingSessionImg);
	m_titleIconUrl.clear();
	return 1;
}

} /* namespace si_dlg */
