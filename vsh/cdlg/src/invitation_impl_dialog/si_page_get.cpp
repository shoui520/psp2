/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationGetPage (0x8100dd20..0x81011f1c, pageId=3, res=0x28F5B7A3) -
 * INVITATION_MESSAGE detail view, index/title icon loading, and launch URI.
 */
#include <stddef.h>
#include <scetypes.h>
#include <appmgr.h>
#include <std/string.h>
#include <http/http.h>
#include <timer/timer.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_corner_button.h>
#include <widget/w_plane_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_appicon_simple.h>
#include <msg_dialog_util.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kRootPlaneId          = 0x6599A7CFu;
static const SceUInt32 kBodyTemplateId       = 0x7D9350A4u;
static const SceUInt32 kScrollViewId         = 0xC8E58A1Fu;
static const SceUInt32 kScrollBoxId          = 0xC8FF2005u;
static const SceUInt32 kBalloonWidgetId      = 0x9E83A8D7u;
static const SceUInt32 kAvatarPlaneId        = 0xFDAEEBF5u;
static const SceUInt32 kSenderTextId         = 0x8D79DBE4u;
static const SceUInt32 kMsgTextId            = 0xF6B59A54u;
static const SceUInt32 kDateTextId           = 0xA2882C1Au;

static const SceUInt32 kCardHostBoxId        = 0xA8AF1737u;
static const SceUInt32 kCardTemplateId       = 0xF3362047u;
static const SceUInt32 kCardBgPlaneId        = 0x6BC1215Eu;
static const SceUInt32 kCardResizeBoxId      = 0x64F08133u;
static const SceUInt32 kCardInnerBoxId       = 0x2D8AF5B1u;
static const SceUInt32 kIndexIconPlaneId     = 0x0326F5D8u;
static const SceUInt32 kAppIconHolderId      = 0xA359C587u;
static const SceUInt32 kTitleNameTextId      = 0x0EC240C5u;
static const SceUInt32 kExpireTextId         = 0x440D46EEu;
static const SceUInt32 kPlatformHintTextId   = 0xB3A62F6Du;
static const SceUInt32 kPs4BadgeId           = 0xC35130ECu;
static const SceUInt32 kVitaBadgeId          = 0x8056142Du;
static const SceUInt32 kLaunchBtnId          = 0x1B2E71E6u;

static const SceUInt32 kFooterTemplateId     = 0x51057E17u;
static const SceUInt32 kFooterPlaneId        = 0xF801F00Eu;
static const SceUInt32 kFooterPartsTmplId    = 0x37DD78B9u;
static const SceUInt32 kBackBtnId            = 0x0505EB40u;
static const SceUInt32 kCornerBackTemplateId = 0x834C912Bu;
static const SceUInt32 kCornerBackBtnId      = 0x8A2D16CDu;
static const SceUInt32 kBusyShowTextId       = 0xE9FAA7B3u;
static const SceUInt32 kRefreshBtnId         = 0x5A25B92Bu;
static const SceUInt32 kSpinnerPlaneId       = 0x4DF4C6B3u;
static const SceUInt32 kUpdatedTimeTextId    = 0x5F63DDFEu;
static const SceUInt32 kBusyHideTextId       = 0x5EB2A082u;

static const SceUInt32 kTexBalloonSelf       = 0x91661F69u;
static const SceUInt32 kTexBalloonOther      = 0x580EB100u;
static const SceUInt32 kTexDefaultIndexIcon  = 0xB8B2468Du;

static const SceUInt32 kStrLoadError         = 0x5514BA2Du;
static const SceUInt32 kStrExpiredLabel      = 0x7B505BD4u;
static const SceUInt32 kStrExpireFormat      = 0xE2C01FF5u;
static const SceUInt32 kStrExpiredDialog     = 0xD248462Cu;

static const SceUInt32 kFlagLoadingDetail    = 0x10000u;
static const SceUInt32 kFlagLoadingIndexIcon = 0x40000u;
static const SceUInt32 kFlagLoadingTitleIcon = 0x80000u;

} /* anonymous namespace */

InvitationGetPage::InvitationGetPage()
	: m_balloon(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_launchBtn(NULL),
	  m_indexIconPlane(NULL),
	  m_appIconHolder(NULL),
	  m_appIcon(NULL),
	  m_avatar(NULL),
	  m_scrollView(NULL),
	  m_senderText(NULL),
	  m_msgText(NULL),
	  m_platformHint(NULL),
	  m_updatedTimeText(NULL),
	  m_dateText(NULL),
	  m_titleNameText(NULL),
	  m_cardBox(NULL),
	  m_expireText(NULL)
{
}

InvitationGetPage::~InvitationGetPage()
{
}

void InvitationGetPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
{
	if (m_entry.Get() == NULL)
		return;

	IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->GetObject().Get()));
	if (user.Get() != NULL && m_entry->GetSender().Get() == user.Get()) {
		user->ApplyToWidgets(GetApp()->GetPlugin(), m_avatar, m_balloon, NULL, NULL);
	}
}

void InvitationGetPage::OnTitleIconDone(IntrusivePtr<DialogEvent> ev)
{
	m_stateFlags &= ~kFlagLoadingTitleIcon;
	HideBusyIfIdle(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);

	if (ev->m_valueA != 0 || m_appIcon == NULL)
		return;

	IntrusivePtr<IconEntry> icon(static_cast<IconEntry *>(ev->GetObject().Get()));
	if (icon.Get() == NULL || icon->m_surface.get() == NULL)
		return;

	m_appIcon->SetTexture(icon->m_surface, 0, 0);
	m_appIcon->Show(0xff, NULL, NULL, 0.0f);
}

void InvitationGetPage::OnIndexIconDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->GetObject().Get() != m_indexIconTask.Get())
		return;

	m_stateFlags &= ~kFlagLoadingIndexIcon;
	HideBusyIfIdle(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);

	if (ev->m_valueA != 0)
		return;

	IntrusivePtr<IconEntry> icon = GetApp()->GetDataMgr()->GetIndexIcon();
	if (icon.Get() != NULL && icon->m_surface.get() != NULL && m_indexIconPlane != NULL) {
		m_indexIconEntry = icon;
		m_indexIconPlane->SetTexture(icon->m_surface);
	}
}

void InvitationGetPage::UpdateUi()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();

	if (m_entry.Get() == NULL || m_entry->GetInvitation() == NULL) {
		if (m_balloon != NULL)
			m_balloon->Hide(0xff, NULL, NULL, 0.0f);
		if (m_avatar != NULL)
			m_avatar->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}

	si_core::SiInvitation *inv = m_entry->GetInvitation();
	IntrusivePtr<UserItem> sender = m_entry->GetSender();

	if (m_senderText != NULL) {
		paf::wstring name = (sender.Get() != NULL) ? sender->GetOnlineIdWide()
							   : paf::wstring(L"");
		m_senderText->SetString(name);
	}

	if (m_titleNameText != NULL) {
		IntrusivePtr<SiTitleInfo> ti = m_entry->GetTitleInfo();
		if (ti.Get() != NULL && !ti->m_npTitleName.empty()) {
			paf::wstring titleW = si_core::Utf8ToUtf16(ti->m_npTitleName);
			m_titleNameText->SetString(titleW);
		}
	}

	if (m_dateText != NULL)
		m_dateText->SetString(FormatUtcDateTime(inv->GetReceivedDateTick(), L"%x %X"));

	if (m_msgText != NULL) {
		const wchar_t *msgW = inv->GetMessage();
		m_msgText->SetString(paf::wstring(msgW != NULL ? msgW : L""));
	}

	if (m_expireText != NULL) {
		m_expireText->SetString(paf::wstring(L""));
		if (m_entry->IsExpired()) {
			const wchar_t *str = plugin->GetString(paf::IDParam(kStrExpiredLabel));
			m_expireText->SetString(paf::wstring(str != NULL ? str : L""));
		} else {
			SceUInt64 expTick = inv->GetExpiredDateTick();
			if (expTick != 0) {
				const wchar_t *fmtStr =
					plugin->GetString(paf::IDParam(kStrExpireFormat));
				paf::wstring dateStr = FormatUtcDateTime(expTick, L"%x %X");
				paf::wstring formatted =
					MsgDialogFormat(fmtStr != NULL ? fmtStr : L"",
							dateStr.c_str());
				m_expireText->SetString(formatted);
			}
		}
	}

	if (m_entry->IsExpired()) {
		DisableLaunchButton(m_launchBtn);
		if (m_platformHint != NULL)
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

SceInt32 InvitationGetPage::LoadDetailEntry()
{
	IntrusivePtr<SiInvitationEntry> detail = GetApp()->GetDataMgr()->GetDetailItem();
	if (detail.Get() == NULL)
		return -1;

	m_entry = detail;
	return 0;
}

void InvitationGetPage::OnDetailDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->GetObject().Get() != m_detailTask.Get())
		return;

	StopPowerTickTimer();
	m_stateFlags &= ~kFlagLoadingDetail;

	if (ev->m_valueA != 0) {
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		return;
	}

	if (LoadDetailEntry() != 0) {
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		return;
	}

	m_stateFlags |= kFlagLoadingTitleIcon;
	GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_TITLE_ICON);

	EnqueueUpdateFlagTask(m_entry, 1);

	if (m_indexIconEntry.Get() == NULL) {
		m_stateFlags |= kFlagLoadingIndexIcon;
		m_indexIconTask = EnqueueFetchIndexIconTask(m_entry);
		if (m_indexIconTask.Get() == NULL)
			m_stateFlags &= ~kFlagLoadingIndexIcon;
	}

	FinishBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	UpdateUi();
}

SceInt32 InvitationGetPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	if (!IsActive())
		return 0;

	switch (ev->m_id) {
	case EV_TASK_INIT_DONE:
		HandleInitOrErrorEvent(ev, m_backBtn);
		break;

	case EV_TASK_DETAIL_DONE:
		OnDetailDone(ev);
		break;

	case EV_TASK_INDEX_ICON_DONE:
		OnIndexIconDone(ev);
		break;

	case EV_NET_FETCH_TITLE_ICON_DONE:
		OnTitleIconDone(ev);
		break;

	case EV_NET_FETCH_PROFILE_DONE:
		OnProfileDone(ev);
		break;

	default:
		break;
	}
	return 0;
}

void InvitationGetPage::SyncCardSize()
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

void InvitationGetPage::OnLaunchDecide()
{
	if (m_entry.Get() == NULL || m_entry->GetInvitation() == NULL)
		return;

	if (m_entry->IsExpired()) {
		const wchar_t *msg =
			GetApp()->GetPlugin()->GetString(paf::IDParam(kStrExpiredDialog));
		paf::wstring body(msg != NULL ? msg : L"");
		IntrusivePtr<DialogCtrlBase> ctrl(new ErrorDialogCtrl(0, body, 0, 0));
		GetApp()->GetDialogMgr()->OpenDialog(ctrl, IntrusivePtr<PageBase>(this));
		UpdateUi();
		return;
	}

	const char *commIdStr = GetApp()->GetCommIdStr().c_str();
	const char *titleIdStr = GetApp()->GetTitleIdStr().c_str();
	const char *invId = (m_entry->GetInvitation()->GetInvitationId() != NULL)
				    ? m_entry->GetInvitation()->GetInvitationId()
				    : "";
	paf::string uri;
	si_core::FormatStringV(uri, "psgm:play?&npcommid=%s&titleid=%s&type=%s&uid=%s",
			       commIdStr, titleIdStr, "INVITATION_MESSAGE", invId);

	IntrusivePtr<SiTitleInfo> ti = m_entry->GetTitleInfo();
	if (ti.Get() != NULL) {
		if (!ti->m_npTitleName.empty()) {
			uri.append("&titlename=");
			uri.append(paf::http::url::Encode(ti->m_npTitleName.c_str()));
		}
		if (!ti->m_contentId.empty()) {
			uri.append("&content=");
			uri.append(ti->m_contentId);
		}
	}

	sceAppMgrLaunchAppByUri(0x00120000, uri.c_str());
	GetApp()->SetResult(m_entry, IntrusivePtr<SiSessionEntry>(), 0, 0, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
}

void InvitationGetPage::OnCornerBack()
{
	GetApp()->GetTaskMgr()->CancelByMask(
		TASK_BIT_DETAIL | TASK_BIT_INDEX_ICON | TASK_BIT_UPDATE_FLAG);
	GetApp()->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_INV_LIST);
}

void InvitationGetPage::StartFetchDetail()
{
	StartBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);

	if (GetApp()->GetParam().mode == SCE_INVITATION_DIALOG_MODE_RECV) {
		m_detailTask = EnqueueFetchDetailTask(m_entry);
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

int32_t InvitationGetPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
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
		if (hash == kScrollBoxId)
			AdjustScrollContentHeight(w, 0.0f);
		else if (hash == kCardResizeBoxId)
			SyncCardSize();
	}

	return 0;
}

void InvitationGetPage::OnClose()
{
	if (m_pageWidget == NULL)
		return;

	paf::ui::Box *cardBox = SI_FIND_CHILD_CAST(m_pageWidget, kCardResizeBoxId, paf::ui::Box);
	if (cardBox != NULL)
		cardBox->DeleteEventListener(0x00100004, this);

	paf::ui::Box *scrollBox = SI_FIND_CHILD_CAST(m_pageWidget, kScrollBoxId, paf::ui::Box);
	if (scrollBox != NULL)
		scrollBox->DeleteEventListener(0x00100004, this);
}

bool InvitationGetPage::InitWidgets()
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
	m_stateFlags &= ~2u;

	m_scrollView = SI_FIND_CHILD_CAST(root, kScrollViewId, paf::ui::ScrollView);
	if (m_scrollView != NULL) {
		paf::math::v4 pad = m_scrollView->m_padding;
		pad = paf::math::v4(pad.extract_x(), 15.0f, pad.extract_z(), pad.extract_w());
		m_scrollView->SetViewPadding(pad);
	}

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
	m_cornerBtn = SI_FIND_CHILD_CAST(root, kCornerBackBtnId, paf::ui::CornerButton);
	if (m_cornerBtn != NULL) {
		m_cornerBtn->Show(0xff, NULL, NULL, 0.0f);
		m_cornerBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
	}

	paf::ui::Box *cardHost = SI_FIND_CHILD_CAST(root, kCardHostBoxId, paf::ui::Box);
	if (cardHost != NULL) {
		paf::Plugin::TemplateOpenParam cardParam;
		plugin->TemplateOpen(cardHost, paf::IDParam(kCardTemplateId), cardParam);

		paf::ui::Plane *cardBg = SI_FIND_CHILD_CAST(cardHost, kCardBgPlaneId, paf::ui::Plane);
		if (cardBg != NULL) {
			m_launchBtn = SI_FIND_CHILD_CAST(cardBg, kLaunchBtnId, paf::ui::Button);
			if (m_launchBtn != NULL)
				m_launchBtn->AddEventListener(
					paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

			m_cardBox = SI_FIND_CHILD_CAST(cardHost, kCardInnerBoxId, paf::ui::Box);
			m_titleNameText =
				SI_FIND_CHILD_CAST(cardHost, kTitleNameTextId, paf::ui::Text);

			m_indexIconPlane =
				SI_FIND_CHILD_CAST(cardBg, kIndexIconPlaneId, paf::ui::Plane);
			if (m_indexIconPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(kTexDefaultIndexIcon));
				m_indexIconPlane->SetTexture(tex);
			}

			m_appIconHolder =
				SI_FIND_CHILD_CAST(cardBg, kAppIconHolderId, paf::ui::Plane);
			if (m_appIconHolder != NULL) {
				m_appIcon = new paf::ui::AppIconSimple(m_appIconHolder, NULL);
				if (m_appIcon != NULL) {
					m_appIcon->Hide(0xff, NULL, NULL, 0.0f);
					paf::math::v4 sz = *m_appIconHolder->GetSize(0);
					m_appIcon->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE,
							   0, 0.0f, NULL, NULL);
				}
			}

			m_platformHint =
				SI_FIND_CHILD_CAST(cardBg, kPlatformHintTextId, paf::ui::Text);

			if (m_entry.Get() != NULL) {
				if (!m_entry->HasPs4Platform()) {
					paf::ui::Widget *ps4 =
						cardBg->FindChild(paf::IDParam(kPs4BadgeId), 0);
					if (ps4 != NULL)
						ps4->DestroyWidget();
				}
				if (!m_entry->HasVitaPlatform()) {
					paf::ui::Widget *vita =
						cardBg->FindChild(paf::IDParam(kVitaBadgeId), 0);
					if (vita != NULL)
						vita->DestroyWidget();
				}
			}

			m_expireText = SI_FIND_CHILD_CAST(cardBg, kExpireTextId, paf::ui::Text);

			paf::ui::Box *resizeBox =
				SI_FIND_CHILD_CAST(cardBg, kCardResizeBoxId, paf::ui::Box);
			if (resizeBox != NULL)
				resizeBox->AddEventListener(0x00100004, this, true);
		}
	}

	return true;
}

SceInt32 InvitationGetPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	(void)fromPageId;

	m_entry.Reset(NULL);
	if (param.Get() != NULL)
		m_entry.Reset(static_cast<SiInvitationEntry *>(param.Get()));
	if (m_entry.Get() == NULL)
		return 0;

	if (m_pageWidget == NULL && !InitWidgets())
		return 0;

	StartFetchDetail();
	UpdateUi();
	return 1;
}

SceInt32 InvitationGetPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;

	m_indexIconEntry.Reset(NULL);
	m_detailTask.Reset(NULL);
	m_indexIconTask.Reset(NULL);
	m_stateFlags &= ~(kFlagLoadingDetail | kFlagLoadingIndexIcon | kFlagLoadingTitleIcon);
	return 1;
}

} /* namespace si_dlg */
