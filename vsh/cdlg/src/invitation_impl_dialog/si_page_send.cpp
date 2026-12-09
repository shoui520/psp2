/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationSendPage (0x81017d3c..0x8101d4e4, pageId=6, res=0xFE6FA039) -
 * compose and send session invitation, plus ValidateSendParam (0x81017d38).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/string_util.h>
#include <system/system.h>
#include <timer/timer.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_plane_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_appicon_simple.h>
#define SI_NOINLINE_REFOBJ_DTOR
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kRootPlaneId           = 0xCF739A3Bu;
static const SceUInt32 kBodyTemplateId        = 0x6E699303u;
static const SceUInt32 kScrollViewId          = 0x79E9415Au;
static const SceUInt32 kBalloonWidgetId       = 0x302500B3u;
static const SceUInt32 kAvatarPlaneId         = 0x581B75A7u;
static const SceUInt32 kScrollBoxId           = 0x0E4A8EC8u;
static const SceUInt32 kAddrBtnId             = 0xA6E49C81u;
static const SceUInt32 kAddrContainerId       = 0x5F45173Au;
static const SceUInt32 kAddrChipBoxId         = 0xBF37B2AAu;
static const SceUInt32 kAddrChipTemplateId    = 0x8D9AC876u;
static const SceUInt32 kAddrChipRootId        = 0xD7D8EAA3u;
static const SceUInt32 kAddrChipBtnId         = 0xE68FCD7Eu;
static const SceUInt32 kAddrChipAvatarId      = 0xEF0BD861u;
static const SceUInt32 kAddrChipNameId        = 0xC89E7ECAu;
static const SceUInt32 kMoreDotsId            = 0xD137ABFFu;

static const SceUInt32 kCardHostBoxId         = 0x59699070u;
static const SceUInt32 kCardTemplateId        = 0x179FD8BBu;
static const SceUInt32 kCardBgPlaneId         = 0xB0C68ED0u;
static const SceUInt32 kCardResizeBoxId       = 0x42F4ACC7u;
static const SceUInt32 kCardInnerBoxId        = 0x2D8AF5B1u;
static const SceUInt32 kDefaultIconPlaneId    = 0x0326F5D8u;
static const SceUInt32 kAppIconWidgetId       = 0xC03266BDu;
static const SceUInt32 kTitleNameTextId       = 0x0EC240C5u;
static const SceUInt32 kPlatformBoxId         = 0x92D7F4EFu;
static const SceUInt32 kVitaBadgeTemplateId   = 0xF16EED9Au;
static const SceUInt32 kPs4BadgeTemplateId    = 0x2C28F049u;
static const SceUInt32 kPreviewLaunchBtnId    = 0x1B2E71E6u;

static const SceUInt32 kSessionNameTextId     = 0x9D76979Bu;
static const SceUInt32 kMemberCountTextId     = 0x701F5865u;
static const SceUInt32 kSessionImagePlaneId   = 0x13CB55D5u;
static const SceUInt32 kStatusHostBoxId       = 0x550696ACu;
static const SceUInt32 kStatusTemplateId      = 0xB447B554u;
static const SceUInt32 kStatusTextId          = 0x65323380u;
static const SceUInt32 kMessageTextBoxId      = 0xDED6E980u;

static const SceUInt32 kFooterTemplateId      = 0x51057E17u;
static const SceUInt32 kFooterPlaneId         = 0xF801F00Eu;
static const SceUInt32 kBackBtnId             = 0x0505EB40u;
static const SceUInt32 kSendBtnTemplateId     = 0x53A40D41u;
static const SceUInt32 kSendBtnId             = 0xEA9829A6u;

static const SceUInt32 kTexBalloonSelf        = 0x91661F69u;

static const SceUInt32 kStrDiscardConfirm     = 0x08502E93u;
static const SceUInt32 kStrWaitMsg            = 0x632B6733u;
static const SceUInt32 kStrSendingProgress    = 0xB608AFF2u;
static const SceUInt32 kStrSendErrorGeneric   = 0x2C7000CBu;
static const SceUInt32 kStrSendErrorWebApi    = 0x42D4C19Bu;
static const SceUInt32 kStrSendErrorSession   = 0x1DD3CE6Eu;

static const SceInt32  kErrSendCanceled       = static_cast<SceInt32>(0x80102C05u);
static const SceInt32  kErrWebApiA            = static_cast<SceInt32>(0x80552907u);
static const SceInt32  kErrWebApiB            = static_cast<SceInt32>(0x80559C07u);
static const SceInt32  kErrSessionFull        = static_cast<SceInt32>(0x8220400Du);

} /* anonymous namespace */

SceInt32 ValidateSendParam(const SiSendParamWrapper *param)
{
	(void)param;
	return 0;
}

InvitationSendPage::InvitationSendPage()
	: m_scrollView(NULL),
	  m_balloon(NULL),
	  m_avatar(NULL),
	  m_addrContainer(NULL),
	  m_addrBtn(NULL),
	  m_addrChipBox(NULL),
	  m_moreDots(NULL),
	  m_titleNameText(NULL),
	  m_cardBox(NULL),
	  m_expireText(NULL),
	  m_defaultIconPlane(NULL),
	  m_platformBox(NULL),
	  m_sessionNameText(NULL),
	  m_memberCountText(NULL),
	  m_sessionImagePlane(NULL),
	  m_appIcon(NULL),
	  m_textBox(NULL),
	  m_backBtn(NULL),
	  m_sendBtn(NULL),
	  m_lookupSeq(0)
{
	m_stateFlags |= 2u;
	sce_paf_memset(m_addrChips, 0, sizeof(m_addrChips));
}

InvitationSendPage::~InvitationSendPage()
{
}

void InvitationSendPage::ShowSendError(SceInt32 errorCode)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	const wchar_t *msgStr = plugin->GetString(paf::IDParam(kStrSendErrorGeneric));
	paf::wstring body(msgStr != NULL ? msgStr : L"");

	if (errorCode == kErrWebApiA || errorCode == kErrWebApiB) {
		const wchar_t *webStr = plugin->GetString(paf::IDParam(kStrSendErrorWebApi));
		body = (webStr != NULL) ? webStr : L"";
	}
	if (errorCode == kErrSessionFull) {
		const wchar_t *sessStr = plugin->GetString(paf::IDParam(kStrSendErrorSession));
		body = (sessStr != NULL) ? sessStr : L"";
	}

	if ((GetApp()->GetParam().dataParam->SendInfo.options &
	     SCE_INVITATION_DIALOG_OPTION_ASSUME_SEND) != 0) {
		GetApp()->SetResult(IntrusivePtr<SiInvitationEntry>(),
				    IntrusivePtr<SiSessionEntry>(), errorCode, 0, 1);
	}

	ErrorDialogCtrl *ctrl = new ErrorDialogCtrl(errorCode, body, EV_SEND_ERROR_OK, 0);
	if (ctrl != NULL) {
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
	} else {
		GetApp()->SetResult(IntrusivePtr<SiInvitationEntry>(),
				    IntrusivePtr<SiSessionEntry>(), errorCode, 2, 1);
		GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
	}
}

SceInt32 InvitationSendPage::OpenProgressDialog()
{
	MsgDialogCtrl *ctrl = new MsgDialogCtrl(
		kStrSendingProgress, SceCommonGuiDialog_446F8B49, 0, EV_SEND_CANCEL_PROGRESS);
	if (ctrl == NULL)
		return kErrLackSslPool;

	GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
					     IntrusivePtr<PageBase>(this));
	return 0;
}

void InvitationSendPage::SaveSendState()
{
	SendState state;
	paf::wstring body;
	if (m_textBox != NULL)
		m_textBox->GetString(body);
	if (!body.empty())
		state.m_body = body;
	state.m_recipients = m_recipients;
	state.m_sessionId = m_sessionId;
	GetApp()->UpdateSendState(state);
}

void InvitationSendPage::OnLookupDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_valueB == 0 || static_cast<SceUInt32>(ev->m_valueB) != m_lookupSeq)
		return;

	if (ev->m_valueA != 0) {
		ShowSendError(static_cast<SceInt32>(ev->m_valueA));
		return;
	}

	SaveSendState();

	SceInt32 ret = OpenProgressDialog();
	if (ret != 0) {
		ShowSendError(ret);
		return;
	}

	ret = EnqueueSendInvitationTask();
	if (ret != 0) {
		ShowSendError(ret);
		return;
	}

	StartPowerTickTimer();
}

void InvitationSendPage::OnTitleIconDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_valueA != 0)
		return;

	IntrusivePtr<IconEntry> icon(static_cast<IconEntry *>(ev->GetObject().Get()));
	if (icon.Get() == NULL || m_defaultIconPlane == NULL || m_appIcon == NULL)
		return;
	if (icon->m_surface.get() == NULL)
		return;

	m_defaultIconPlane->Hide(0xff, NULL, NULL, 0.0f);
	m_appIcon->SetTexture(icon->m_surface, 0, 0);
	m_appIcon->Show(0xff, NULL, NULL, 0.0f);
}

void InvitationSendPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
{
	IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->GetObject().Get()));
	if (user.Get() == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	if ((user->m_flags & 1u) != 0)
		user->ApplyToWidgets(plugin, m_avatar, m_balloon, NULL, NULL);

	paf::wstring userOid = user->GetOnlineIdWide();
	for (SceSize i = 0; i < kMaxVisibleChips; ++i) {
		paf::ui::Box *chip = m_addrChips[i];
		if (chip == NULL || chip->m_show_alpha < 0.02f)
			continue;

		paf::ui::Text *nameText =
			SI_FIND_CHILD_CAST(chip, kAddrChipNameId, paf::ui::Text);
		if (nameText == NULL)
			continue;

		paf::wstring chipName;
		nameText->GetString(chipName);
		if (chipName == userOid) {
			paf::ui::Plane *chipAvatar =
				SI_FIND_CHILD_CAST(chip, kAddrChipAvatarId, paf::ui::Plane);
			user->ApplyToWidgets(plugin, chipAvatar, NULL, NULL, NULL);
		}
	}
}

void InvitationSendPage::UpdateSessionUi(IntrusivePtr<SiSessionEntry> session)
{
	if (session.Get() == NULL || session->GetSession() == NULL)
		return;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	si_core::SiSession *sess = session->GetSession();

	if (m_platformBox != NULL) {
		for (int32_t i = 0; i < static_cast<int32_t>(m_platformBox->m_children.size()); ++i) {
			paf::ui::Widget *child = m_platformBox->GetChild(i);
			if (child != NULL)
				child->DestroyWidget();
		}
		SceUInt32 mask = sess->GetPlatformMask();
		if ((mask & si_core::PLATFORM_PSVITA) != 0) {
			paf::Plugin::TemplateOpenParam openParam;
			if (plugin->TemplateOpen(m_platformBox, paf::IDParam(kVitaBadgeTemplateId),
						 openParam) != 0)
				return;
		}
		if ((mask & si_core::PLATFORM_PS4) != 0) {
			paf::Plugin::TemplateOpenParam openParam;
			if (plugin->TemplateOpen(m_platformBox, paf::IDParam(kPs4BadgeTemplateId),
						 openParam) != 0)
				return;
		}
	}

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
				if (statusHost->m_children.size() == 0) {
					paf::Plugin::TemplateOpenParam openParam;
					if (plugin->TemplateOpen(statusHost,
								 paf::IDParam(kStatusTemplateId),
								 openParam) != 0)
						return;
				}
				paf::ui::Text *statusText =
					SI_FIND_CHILD_CAST(statusHost, kStatusTextId, paf::ui::Text);
				if (statusText != NULL)
					statusText->SetString(statusStr);
			} else {
				for (int32_t i = 0; i < static_cast<int32_t>(statusHost->m_children.size()); ++i) {
					paf::ui::Widget *child = statusHost->GetChild(i);
					if (child != NULL)
						child->DestroyWidget();
				}
			}
		}
	}
}

void InvitationSendPage::OnSessionInfoDone(IntrusivePtr<DialogEvent> ev)
{
	StopPowerTickTimer();
	if (ev->m_valueA != 0)
		return;

	IntrusivePtr<SiSessionEntry> session = GetApp()->GetDataMgr()->GetSessionInfo();
	if (session.Get() == NULL)
		return;

	UpdateSessionUi(session);
	if (!m_sessionId.empty() && EnqueueFetchSessionImageTask(m_sessionId) == 0)
		StartPowerTickTimer();
}

void InvitationSendPage::OnSessionImageDone(IntrusivePtr<DialogEvent> ev)
{
	StopPowerTickTimer();
	if (ev->m_valueA != 0)
		return;

	IntrusivePtr<IconEntry> img = GetApp()->GetDataMgr()->GetSessionImage();
	if (img.Get() == NULL || img->m_surface.get() == NULL)
		return;

	if (m_sessionImagePlane != NULL) {
		m_sessionImageEntry = img;
		m_sessionImagePlane->SetTexture(m_sessionImageEntry->m_surface);
	}
}

void InvitationSendPage::OnSendCanceled()
{
	if ((GetApp()->GetParam().dataParam->SendInfo.options &
	     SCE_INVITATION_DIALOG_OPTION_ASSUME_SEND) != 0) {
		GetApp()->SetResult(IntrusivePtr<SiInvitationEntry>(),
				    IntrusivePtr<SiSessionEntry>(), 0, 1, 1);
		GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
	}
}

void InvitationSendPage::OnSendDone(IntrusivePtr<DialogEvent> ev)
{
	StopPowerTickTimer();

	SceInt32 err = static_cast<SceInt32>(ev->m_valueA);
	if (err == kErrSendCanceled) {
		OnSendCanceled();
	} else if (err == 0) {
		if (m_pageWidget != NULL)
			m_pageWidget->SetTimeoutEvent(0, 500.0f, OnSendCompleteTimer, NULL);
	} else {
		ShowSendError(err);
	}
}

SceInt32 InvitationSendPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_SEND_CANCEL_PROGRESS:
		GetApp()->GetTaskMgr()->CancelByMask(TASK_BIT_SEND);
		break;

	case EV_SEND_DISCARD_CONFIRM:
		FinishDialogWithError(0);
		break;

	case EV_SEND_ERROR_OK:
		if ((GetApp()->GetParam().dataParam->SendInfo.options &
		     SCE_INVITATION_DIALOG_OPTION_ASSUME_SEND) != 0) {
			GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
		}
		break;

	case EV_SEND_PROGRESS:
		GetApp()->GetEventMgr().PostMain(EV_DIALOG_PROGRESS, ev->m_valueA);
		break;

	case EV_NET_FETCH_TITLE_ICON_DONE:
		OnTitleIconDone(ev);
		break;

	case EV_NET_LOOKUP_NPIDS_DONE:
		OnLookupDone(ev);
		break;

	case EV_NET_FETCH_PROFILE_DONE:
		OnProfileDone(ev);
		break;

	case EV_TASK_INIT_DONE:
		HandleInitOrErrorEvent(ev, m_backBtn);
		break;

	case EV_TASK_SEND_DONE:
		OnSendDone(ev);
		return 1;

	case EV_TASK_SESSION_INFO_DONE:
		OnSessionInfoDone(ev);
		break;

	case EV_TASK_SESSION_IMAGE_DONE:
		OnSessionImageDone(ev);
		break;

	default:
		break;
	}
	return 0;
}

void InvitationSendPage::SyncCardSize()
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

void InvitationSendPage::BeginSend()
{
	MsgDialogCtrl *ctrl = new MsgDialogCtrl(kStrWaitMsg, SceCommonGuiDialog_2A68B4A4, 0, 0);
	if (ctrl != NULL) {
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
	}

	++m_lookupSeq;
	IntrusivePtr<UserItemListPayload> payload(new UserItemListPayload(m_recipients));
	GetApp()->GetEventMgr().PostSub(EV_NET_LOOKUP_NPIDS, m_lookupSeq, 0,
					IntrusivePtr<RefObj>(payload.Get()));
}

void InvitationSendPage::ConfirmDiscard()
{
	MsgDialogCtrl *ctrl = new MsgDialogCtrl(
		kStrDiscardConfirm, SceCommonGuiDialog_6CD802FC, EV_SEND_DISCARD_CONFIRM, 0);
	if (ctrl != NULL) {
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
	} else {
		FinishDialogWithError(kErrLackSslPool);
	}
}

inline void InvitationSendPage::LayoutRecipientChips()
{
	if (m_addrChipBox == NULL || m_addrBtn == NULL || m_moreDots == NULL)
		return;

	float addrBtnW = m_addrBtn->GetSize(0)->extract_x();
	paf::math::v4 chipBoxSize(692.0f - addrBtnW, 48.0f, 0.0f, 0.0f);
	m_addrChipBox->SetSize(chipBoxSize, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	float totalW = m_addrChipBox->GetSize(0)->extract_x();
	float dotsW = m_moreDots->GetSize(0)->extract_x();
	float maxChipX = (totalW - dotsW) - 9.0f;

	paf::math::v4 curPos(0.0f, 0.0f, 0.0f, 0.0f);
	bool fitting = true;

	for (SceSize i = 0; i < kMaxVisibleChips; ++i) {
		paf::ui::Box *chip = m_addrChips[i];
		if (chip == NULL)
			continue;

		if (fitting) {
			(void)SI_FIND_CHILD_CAST(chip, kAddrChipAvatarId, paf::ui::Plane);
			float chipW = chip->GetSize(0)->extract_x();
			float nextX = curPos.extract_x() + chipW;
			if (i != 0 && nextX >= maxChipX) {
				if (i + 1 <= m_recipients.size()) {
					m_moreDots->SetPos(curPos, NULL,
							   paf::ui::Widget::ANIM_MOVE,
							   0, 0.0f, NULL, NULL);
					m_moreDots->Show(0xff, NULL, NULL, 0.0f);
				}
				chip->Hide(0xff, NULL, NULL, 0.0f);
				fitting = false;
			} else {
				chip->SetPos(curPos, NULL, paf::ui::Widget::ANIM_MOVE,
					     0, 0.0f, NULL, NULL);
				curPos = paf::math::v4(nextX, curPos.extract_y(),
						       curPos.extract_z(), curPos.extract_w());
			}
		} else {
			chip->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

int32_t InvitationSendPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (self == NULL)
		return 0;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = w->m_name.GetIDHash();

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		switch (hash) {
		case kSendBtnId:
			if (m_textBox != NULL && m_textBox->IsEditing())
				m_textBox->EndEdit();
			BeginSend();
			break;
		case kAddrBtnId: {
			if (m_textBox != NULL && m_textBox->IsEditing())
				m_textBox->EndEdit();

			SendState state = GetApp()->GetSendState();
			state.m_addedRecipients = m_recipients;
			state.m_recipients = m_recipients;
			state.m_sessionId = m_sessionId;
			if (m_textBox != NULL)
				m_textBox->GetString(state.m_body);
			GetApp()->UpdateSendState(state);
			GetApp()->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
			break;
		}
		case kBackBtnId:
			if (m_textBox != NULL && m_textBox->IsEditing())
				m_textBox->EndEdit();
			ConfirmDiscard();
			break;
		default:
			break;
		}
	} else if (type == 0x00100008) {
		if (hash == kAddrContainerId)
			LayoutRecipientChips();
	} else if (type == 0x00100004) {
		if (hash == kScrollBoxId) {
			float extra = ((ScePafMisc_C51EF81D() & 1) != 0) ? 10.0f : 0.0f;
			AdjustScrollContentHeight(w, extra);
		} else if (hash == kCardResizeBoxId) {
			SyncCardSize();
		}
	}

	if (hash == kMessageTextBoxId) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		switch (type) {
		case paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN: {
			if (m_pageWidget != NULL) {
				paf::math::v4 pos = m_pageWidget->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() + 253.0f);
				paf::Timer *t = new paf::Timer();
				if (t != NULL)
					t->InitTimer(200.0f, 0, 0, -1, NULL);
				m_pageWidget->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);
			}
			if (m_sendBtn != NULL) {
				paf::math::v4 pos = m_sendBtn->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() + 60.0f);
				paf::Timer *t = new paf::Timer();
				if (t != NULL)
					t->InitTimer(200.0f, 0, 0, -1, NULL);
				m_sendBtn->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						  0, 0.0f, NULL, NULL);
			}
			if (m_scrollView != NULL) {
				paf::math::v4 pos = m_scrollView->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() - 188.0f);
				paf::Timer *posTimer = new paf::Timer();
				if (posTimer != NULL)
					posTimer->InitTimer(200.0f, 0, 0, -1, NULL);
				m_scrollView->SetPos(pos, posTimer, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);

				paf::math::v4 sz = *m_scrollView->GetSize(0);
				sz.set_y(188.0f);
				paf::Timer *sizeTimer = new paf::Timer();
				if (sizeTimer != NULL)
					sizeTimer->InitTimer(200.0f, 0, 0, -1, NULL);
				m_scrollView->SetSize(sz, sizeTimer, paf::ui::Widget::ANIM_SIZE,
						      0, 0.0f, NULL, NULL);
			}
			break;
		}
		case paf::ui::TextBox::CB_TEXT_BOX_EDIT_END: {
			if (m_pageWidget != NULL) {
				paf::math::v4 pos = m_pageWidget->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() - 253.0f);
				paf::Timer *t = new paf::Timer();
				if (t != NULL)
					t->InitTimer(200.0f, 0, 0, -1, NULL);
				m_pageWidget->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);
			}
			if (m_sendBtn != NULL) {
				paf::math::v4 pos = m_sendBtn->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() - 60.0f);
				paf::Timer *t = new paf::Timer();
				if (t != NULL)
					t->InitTimer(200.0f, 0, 0, -1, NULL);
				m_sendBtn->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						  0, 0.0f, NULL, NULL);
			}
			if (m_scrollView != NULL) {
				paf::math::v4 pos = m_scrollView->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() + 188.0f);
				paf::Timer *posTimer = new paf::Timer();
				if (posTimer != NULL)
					posTimer->InitTimer(200.0f, 0, 0, -1, NULL);
				m_scrollView->SetPos(pos, posTimer, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);

				paf::math::v4 sz = *m_scrollView->GetSize(0);
				sz.set_y(440.0f);
				paf::Timer *sizeTimer = new paf::Timer();
				if (sizeTimer != NULL)
					sizeTimer->InitTimer(200.0f, 0, 0, -1, NULL);
				m_scrollView->SetSize(sz, sizeTimer, paf::ui::Widget::ANIM_SIZE,
						      0, 0.0f, NULL, NULL);
			}
			break;
		}
		case paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN: {
			if (m_scrollView != NULL) {
				paf::math::v2 viewSz = m_scrollView->m_view_size;
				paf::math::v2 focus = m_scrollView->GetViewFocus();
				focus.set_y(-viewSz.extract_y());
				paf::Timer *t = new paf::Timer();
				if (t != NULL)
					t->InitTimer(500.0f, 0, 0, -1, NULL);
				m_scrollView->SetViewFocus(focus, t, false, true);
			}
			break;
		}
		case paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED:
		case paf::ui::TextBox::CB_TEXT_BOX_STRING_REPLACED:
		case paf::ui::TextBox::CB_TEXT_BOX_CARET_LEFT:
		case paf::ui::TextBox::CB_TEXT_BOX_CARET_RIGHT:
		case paf::ui::TextBox::CB_TEXT_BOX_CARET_POS_CHANGED: {
			if (m_textBox == NULL || m_scrollView == NULL)
				break;

			uint32_t caretIdx = 0;
			if (m_textBox->GetCaretIndex(caretIdx) != 0)
				break;

			paf::graph::TextLayoutCharInfo charInfo;
			if (m_textBox->GetCharInfo(caretIdx, charInfo) != 0)
				break;

			paf::graph::TextLayoutLineInfo lineInfo;
			if (m_textBox->GetLineInfo(charInfo.line, lineInfo) != 0)
				break;

			paf::math::v2 focus = m_scrollView->GetViewFocus();
			paf::math::v4 editPos = m_textBox->GetPos(0, NULL, zero);
			float lineTop = (editPos.extract_y() - lineInfo.frame.extract_y()) - 122.0f;

			if (lineTop + 8.0f > focus.extract_y()) {
				focus.set_y(lineTop + 8.0f);
			} else {
				float maxY = (lineTop + 188.0f) - 16.0f;
				if (focus.extract_y() <= maxY)
					break;
				float pad = ((ScePafMisc_C51EF81D() & 1) != 0) ? 10.0f : 0.0f;
				focus.set_y(maxY - pad);
			}

			paf::Timer *t = new paf::Timer();
			if (t != NULL)
				t->InitTimer(200.0f, 0, 0, -1, NULL);
			m_scrollView->SetViewFocus(focus, t, true, true);
			break;
		}
		default:
			break;
		}
	}

	return 0;
}

void InvitationSendPage::OnClose()
{
	if (m_addrContainer != NULL)
		m_addrContainer->DeleteEventListener(0x00100008, this);

	if (m_pageWidget != NULL) {
		paf::ui::Box *cardBox =
			SI_FIND_CHILD_CAST(m_pageWidget, kCardResizeBoxId, paf::ui::Box);
		if (cardBox != NULL)
			cardBox->DeleteEventListener(0x00100004, this);
	}

	if (m_textBox != NULL) {
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_IME_CHANGE_SIZE, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_POS_CHANGED, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_LEFT, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_RIGHT, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_REPLACED, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END, this);
	}

	if (m_pageWidget != NULL) {
		paf::ui::Box *scrollBox =
			SI_FIND_CHILD_CAST(m_pageWidget, kScrollBoxId, paf::ui::Box);
		if (scrollBox != NULL)
			scrollBox->DeleteEventListener(0x00100004, this);
	}
}

void InvitationSendPage::UpdateRecipientUi()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	IntrusivePtr<UserItem> selfUser = GetApp()->GetDataMgr()->GetSelfUser();
	if (selfUser.Get() == NULL)
		return;

	selfUser->ApplyToWidgets(plugin, m_avatar, m_balloon, NULL, NULL);

	if (m_recipients.size() > 2 && m_moreDots != NULL)
		m_moreDots->Show(0xff, NULL, NULL, 0.0f);

	if (m_sendBtn != NULL) {
		if (!m_recipients.empty())
			m_sendBtn->Enable(false);
		else
			m_sendBtn->Disable(true);
	}

	if (m_addrChipBox != NULL) {
		if (m_moreDots != NULL)
			m_moreDots->Hide(0xff, NULL, NULL, 0.0f);

		SceSize idx = 0;
		for (; idx < m_recipients.size() && idx < kMaxVisibleChips; ++idx) {
			paf::ui::Box *chip = m_addrChips[idx];
			if (chip == NULL)
				continue;

			paf::ui::Plane *chipAvatar =
				SI_FIND_CHILD_CAST(chip, kAddrChipAvatarId, paf::ui::Plane);
			if (chipAvatar != NULL) {
				m_recipients[idx]->ApplyToWidgets(plugin, chipAvatar, NULL, NULL,
								  NULL);
				chipAvatar->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Text *chipName =
				SI_FIND_CHILD_CAST(chip, kAddrChipNameId, paf::ui::Text);
			if (chipName != NULL) {
				chipName->SetString(m_recipients[idx]->GetOnlineIdWide());
				chipName->Show(0xff, NULL, NULL, 0.0f);
			}
		}

		for (; idx < kMaxVisibleChips; ++idx) {
			paf::ui::Box *chip = m_addrChips[idx];
			if (chip == NULL)
				continue;

			paf::ui::Plane *chipAvatar =
				SI_FIND_CHILD_CAST(chip, kAddrChipAvatarId, paf::ui::Plane);
			if (chipAvatar != NULL)
				chipAvatar->Hide(0xff, NULL, NULL, 0.0f);

			paf::ui::Text *chipName =
				SI_FIND_CHILD_CAST(chip, kAddrChipNameId, paf::ui::Text);
			if (chipName != NULL)
				chipName->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

void InvitationSendPage::ApplyActivateParam(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	UserItemListPayload *listPayload = static_cast<UserItemListPayload *>(param.Get());
	if (fromPageId == PAGE_ID_ADDRESS_LIST) {
		m_recipients = listPayload->m_items;
		m_sessionId = GetApp()->GetSendState().m_sessionId;
		if (m_textBox != NULL)
			m_textBox->SetString(GetApp()->GetSendState().m_body);
	} else if (fromPageId == PAGE_ID_NONE) {
		m_recipients = listPayload->m_items;
		const SceInvitationDialogParam &dp = GetApp()->GetParam();
		if (dp.mode == SCE_INVITATION_DIALOG_MODE_SEND && dp.dataParam != NULL) {
			const char *sid = (dp.dataParam->SendInfo.sessionId != NULL)
						  ? dp.dataParam->SendInfo.sessionId->data
						  : "";
			paf::string sidStr(sid != NULL ? sid : "");
			if (!sidStr.empty())
				m_sessionId = sidStr;
		}
	}
}

bool InvitationSendPage::InitWidgets()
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
	m_scrollView = SI_FIND_CHILD_CAST(root, kScrollViewId, paf::ui::ScrollView);
	m_balloon = root->FindChild(paf::IDParam(kBalloonWidgetId), 0);
	if (m_balloon != NULL)
		m_avatar = SI_FIND_CHILD_CAST(root, kAvatarPlaneId, paf::ui::Plane);

	paf::ui::Box *scrollBox = SI_FIND_CHILD_CAST(root, kScrollBoxId, paf::ui::Box);
	if (scrollBox != NULL)
		scrollBox->AddEventListener(0x00100004, this, true);

	if (m_avatar != NULL) {
		m_avatar->Show(0xff, NULL, NULL, 0.0f);
		if (m_balloon != NULL) {
			m_balloon->Show(0xff, NULL, NULL, 0.0f);
			paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 avatarPos = m_avatar->GetPos(0, NULL, zero);
			paf::math::v4 balloonPos = m_balloon->GetPos(0, NULL, zero);

			IntrusivePtr<UserItem> selfUser = GetApp()->GetDataMgr()->GetSelfUser();
			AttachUserAvatarBg(m_balloon, selfUser);

			paf::math::v4 balloonSize = *m_balloon->GetSize(0);
			balloonPos = paf::math::v4(0.0f, balloonPos.extract_y(),
						   balloonPos.extract_z(), balloonPos.extract_w());
			avatarPos = paf::math::v4(balloonSize.extract_x() + 14.0f, avatarPos.extract_y(),
						  avatarPos.extract_z(), avatarPos.extract_w());

			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(kTexBalloonSelf));
			m_balloon->SetTexture(tex, 0, 0);

			m_avatar->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
					 NULL, NULL);
			m_balloon->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
					  NULL, NULL);
		}
	}

	m_addrBtn = SI_FIND_CHILD_CAST(root, kAddrBtnId, paf::ui::Button);
	if (m_addrBtn != NULL) {
		m_addrBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		paf::ui::AdjustParam adj = (m_addrBtn->m_adjust_param != NULL)
						   ? *m_addrBtn->m_adjust_param
						   : ScePafWidget_BE1CEA2E;
		adj.m_max_size = paf::math::v4(280.0f, adj.m_max_size.extract_y(),
					       adj.m_max_size.extract_z(), adj.m_max_size.extract_w());
		ScePafWidget_B1C23134(m_addrBtn, adj);
	}

	m_addrContainer = SI_FIND_CHILD_CAST(root, kAddrContainerId, paf::ui::Box);
	if (m_addrContainer != NULL)
		m_addrContainer->AddEventListener(0x00100008, this, true);

	m_addrChipBox = SI_FIND_CHILD_CAST(root, kAddrChipBoxId, paf::ui::Box);
	if (m_addrChipBox != NULL) {
		for (SceUInt32 i = 0; i < kMaxVisibleChips; ++i) {
			paf::Plugin::TemplateOpenParam chipParam;
			plugin->TemplateOpen(m_addrChipBox, paf::IDParam(kAddrChipTemplateId),
					     chipParam);
			paf::ui::Box *chip =
				SI_FIND_CHILD_CAST(m_addrChipBox, kAddrChipRootId, paf::ui::Box);
			if (chip != NULL) {
				paf::string chipName;
				si_core::FormatStringV(chipName, "address%u", i);
				m_addrChips[i] = chip;
				chip->SetName(chipName.c_str());
				chip->Hide(0xff, NULL, NULL, 0.0f);
			}
			paf::ui::Button *chipBtn =
				SI_FIND_CHILD_CAST(m_addrChipBox, kAddrChipBtnId, paf::ui::Button);
			if (chipBtn != NULL) {
				paf::string btnName;
				si_core::FormatStringV(btnName, "button%u", i);
				chipBtn->SetName(btnName.c_str());
				chipBtn->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
	}

	m_moreDots = SI_FIND_CHILD_CAST(root, kMoreDotsId, paf::ui::Plane);
	if (m_moreDots != NULL)
		m_moreDots->Hide(0xff, NULL, NULL, 0.0f);

	paf::ui::Box *cardHost = SI_FIND_CHILD_CAST(root, kCardHostBoxId, paf::ui::Box);
	if (cardHost != NULL) {
		paf::Plugin::TemplateOpenParam cardParam;
		plugin->TemplateOpen(cardHost, paf::IDParam(kCardTemplateId), cardParam);

		paf::ui::Plane *cardBg = SI_FIND_CHILD_CAST(cardHost, kCardBgPlaneId, paf::ui::Plane);
		if (cardBg != NULL) {
			m_defaultIconPlane =
				SI_FIND_CHILD_CAST(cardBg, kDefaultIconPlaneId, paf::ui::Plane);
			m_appIcon =
				SI_FIND_CHILD_CAST(cardBg, kAppIconWidgetId, paf::ui::AppIconSimple);
			if (m_appIcon != NULL)
				m_appIcon->Hide(0xff, NULL, NULL, 0.0f);

			m_cardBox = SI_FIND_CHILD_CAST(cardBg, kCardInnerBoxId, paf::ui::Box);
			m_titleNameText =
				SI_FIND_CHILD_CAST(cardBg, kTitleNameTextId, paf::ui::Text);
			m_platformBox = SI_FIND_CHILD_CAST(cardBg, kPlatformBoxId, paf::ui::Box);

			paf::ui::Button *previewBtn =
				SI_FIND_CHILD_CAST(cardBg, kPreviewLaunchBtnId, paf::ui::Button);
			if (previewBtn != NULL)
				previewBtn->Disable(false);

			paf::ui::Box *resizeBox =
				SI_FIND_CHILD_CAST(cardBg, kCardResizeBoxId, paf::ui::Box);
			if (resizeBox != NULL)
				resizeBox->AddEventListener(0x00100004, this, true);
		}

		GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_TITLE_ICON);
	}

	m_sessionNameText = SI_FIND_CHILD_CAST(root, kSessionNameTextId, paf::ui::Text);
	m_memberCountText = SI_FIND_CHILD_CAST(root, kMemberCountTextId, paf::ui::Text);
	m_sessionImagePlane = SI_FIND_CHILD_CAST(root, kSessionImagePlaneId, paf::ui::Plane);

	m_textBox = SI_FIND_CHILD_CAST(root, kMessageTextBoxId, paf::ui::TextBox);
	if (m_textBox != NULL) {
		const char *userMsg = reinterpret_cast<const char *>(
			GetApp()->GetParam().dataParam->SendInfo.userMessage);
		paf::string utf8(userMsg != NULL ? userMsg : "");
		m_textBox->SetString(si_core::Utf8ToUtf16(utf8));

		paf::ui::TextBox::ImeParam imeParam;
		imeParam.option = 1;
		m_textBox->SetImeParam(imeParam);
		m_textBox->SetEditAutoTransitionMode(false);
		m_textBox->SetEditMode(true);
		m_textBox->SetMaxLength(512);
		m_textBox->Show(0xff, NULL, NULL, 0.0f);

		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_IME_CHANGE_SIZE, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_POS_CHANGED, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_LEFT, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_RIGHT, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_REPLACED, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END, this, true);
	}

	const paf::string &titleDisplay =
		!GetApp()->GetTitleNameStr().empty() ? GetApp()->GetTitleNameStr()
						     : GetApp()->GetTitleIdStr();
	if (m_titleNameText != NULL)
		m_titleNameText->SetString(si_core::Utf8ToUtf16(titleDisplay));

	if (m_expireText != NULL)
		m_expireText->Hide(0xff, NULL, NULL, 0.0f);

	paf::Plugin::TemplateOpenParam footerParam;
	plugin->TemplateOpen(root, paf::IDParam(kFooterTemplateId), footerParam);

	paf::ui::Plane *footer = SI_FIND_CHILD_CAST(root, kFooterPlaneId, paf::ui::Plane);
	if (footer != NULL) {
		m_backBtn = SI_FIND_CHILD_CAST(footer, kBackBtnId, paf::ui::PlaneButton);
		if (m_backBtn != NULL) {
			if (!GetApp()->GetServiceClient()->IsInitialized())
				m_backBtn->Disable(true);
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		}
	}

	paf::Plugin::TemplateOpenParam sendBtnParam;
	plugin->TemplateOpen(root, paf::IDParam(kSendBtnTemplateId), sendBtnParam);

	m_sendBtn = SI_FIND_CHILD_CAST(root, kSendBtnId, paf::ui::Button);
	if (m_sendBtn != NULL)
		m_sendBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

	return true;
}

SceInt32 InvitationSendPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	if (m_pageWidget == NULL && !InitWidgets())
		return 0;

	if (param.Get() != NULL)
		ApplyActivateParam(fromPageId, param);

	if (!m_sessionId.empty()) {
		if (GetApp()->GetParam().mode == SCE_INVITATION_DIALOG_MODE_SEND &&
		    EnqueueFetchSessionInfoTask(m_sessionId) == 0) {
			StartPowerTickTimer();
		}
	}

	UpdateRecipientUi();

	if ((GetApp()->GetParam().dataParam->SendInfo.options &
	     SCE_INVITATION_DIALOG_OPTION_ASSUME_SEND) != 0) {
		BeginSend();
	}

	return 1;
}

SceInt32 InvitationSendPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

void InvitationSendPage::OnSendCompleteTimer(SceInt32 type, paf::ui::Handler *self,
					     paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;

	GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
	GetApp()->SetResult(IntrusivePtr<SiInvitationEntry>(),
			    IntrusivePtr<SiSessionEntry>(), 0, 0, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
}

} /* namespace si_dlg */
