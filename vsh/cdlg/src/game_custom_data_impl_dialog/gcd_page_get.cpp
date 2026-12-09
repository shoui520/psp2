/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DataGetPage (0x8101b070..0x8101ec9c, pageId=4, res=0xBD282EEB) - APP_DATA_MESSAGE
 * item view, index/title icon loading, and launch URI construction.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <timer/timer.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_corner_button.h>
#include <widget/w_plane_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_appicon_simple.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId            = 0xBD282EEBu;
static const SceUInt32 kRootPlaneId          = 0x1CAA6FA0u;
static const SceUInt32 kBodyTemplateId       = 0xFD42225Du;
static const SceUInt32 kScrollViewId         = 0xC8E58A1Fu;
static const SceUInt32 kScrollBoxId          = 0xC8FF2005u;
static const SceUInt32 kBalloonPlaneId       = 0x9E83A8D7u;
static const SceUInt32 kAvatarPlaneId        = 0xFDAEEBF5u;
static const SceUInt32 kSenderTextId         = 0x8D79DBE4u;
static const SceUInt32 kMsgTextId            = 0xF6B59A54u;
static const SceUInt32 kDateTextId           = 0xA2882C1Au;

static const SceUInt32 kCardHostBoxId        = 0xA8AF1737u;
static const SceUInt32 kCardTemplateId       = 0x1967DA45u;
static const SceUInt32 kCardBgPlaneId        = 0x9BA9157Du;
static const SceUInt32 kCardResizeBoxId      = 0x64F08133u;
static const SceUInt32 kCardInnerBoxId       = 0x2D8AF5B1u;
static const SceUInt32 kIndexIconPlaneId     = 0x0326F5D8u;
static const SceUInt32 kAppIconHolderId      = 0xA359C587u;
static const SceUInt32 kTitleNameTextId      = 0x0EC240C5u;
static const SceUInt32 kExpireTextId         = 0x440D46EEu;
static const SceUInt32 kPlatformHintTextId   = 0x159596D0u;
static const SceUInt32 kPs4BadgeId           = 0xC35130ECu;
static const SceUInt32 kVitaBadgeId          = 0x8056142Du;
static const SceUInt32 kLaunchBtnId          = 0x1B2E71E6u;

static const SceUInt32 kFooterTemplateId     = 0x6CCBF889u;
static const SceUInt32 kFooterPlaneId        = 0xC76C8002u;
static const SceUInt32 kFooterPartsTmplId    = 0x2CF91E93u;
static const SceUInt32 kBackBtnId            = 0x7CEDD8B1u;
static const SceUInt32 kCornerBackTemplateId = 0x5E30A3B2u;
static const SceUInt32 kCornerBackBtnId      = 0x4A5BFF6Fu;
static const SceUInt32 kBusyShowTextId       = 0x7F3D2562u;
static const SceUInt32 kRefreshBtnId         = 0xC3494A0Du;
static const SceUInt32 kSpinnerPlaneId       = 0xB2FEE7F2u;
static const SceUInt32 kUpdatedTimeTextId    = 0x5B86E01Au;
static const SceUInt32 kBusyHideTextId       = 0xAD24A0DDu;

static const SceUInt32 kTexBalloonSelf       = 0x91661F69u;
static const SceUInt32 kTexBalloonOther      = 0x580EB100u;
static const SceUInt32 kTexDefaultIndexIcon  = 0xB8B2468Du;

static const SceUInt32 kStrLoadError         = 0x5514BA2Du;
static const SceUInt32 kStrExpiredDialog     = 0xD248462Cu;
static const SceUInt32 kStrDefaultHint       = 0xF61D18D6u;

static const SceUInt32 kFlagLoadingDetail    = 0x10000u;
static const SceUInt32 kFlagLoadingIndexIcon = 0x20000u;
static const SceUInt32 kFlagLoadingTitleIcon = 0x40000u;

} /* anonymous namespace */

DataGetPage::DataGetPage()
	: m_balloon(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_launchBtn(NULL),
	  m_indexIconPlane(NULL),
	  m_appIcon(NULL),
	  m_avatar(NULL),
	  m_senderText(NULL),
	  m_msgText(NULL),
	  m_dateText(NULL),
	  m_titleNameText(NULL),
	  m_platformHint(NULL),
	  m_updatedTimeText(NULL),
	  m_cardBox(NULL),
	  m_expireText(NULL)
{
}

DataGetPage::~DataGetPage()
{
}

void DataGetPage::UpdateUi()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();

	if (m_entry.Get() == NULL || m_entry->GetItem() == NULL) {
		if (m_balloon != NULL)
			m_balloon->Hide(0xff, NULL, NULL, 0.0f);
		if (m_avatar != NULL)
			m_avatar->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}

	gcd_core::GcdItem *gi = m_entry->GetItem();
	IntrusivePtr<UserItem> sender = m_entry->GetSender();

	if (m_senderText != NULL) {
		paf::string oid(gi->GetFromOnlineId() != NULL ? gi->GetFromOnlineId() : "");
		m_senderText->SetString(gcd_core::Utf8ToUtf16(oid));
	}

	if (m_msgText != NULL) {
		const wchar_t *msgW = gi->GetMessage();
		m_msgText->SetString(paf::wstring(msgW != NULL ? msgW : L""));
	}

	if (m_dateText != NULL)
		m_dateText->SetString(FormatUtcDateTime(gi->GetReceivedDateTick(), L"%x %X"));

	if (m_titleNameText != NULL) {
		const gcd_core::GcdNpTitleDetail *td = gi->GetNpTitleDetail();
		const char *titleName = (td != NULL && td->GetNpTitleName() != NULL &&
					 td->GetNpTitleName()[0] != '\0')
						? td->GetNpTitleName()
						: GetApp()->GetTitleNameStr().c_str();
		paf::wstring titleW = gcd_core::Utf8ToUtf16(paf::string(titleName));
		m_titleNameText->SetString(titleW);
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
				m_balloon->SetTexture(tex);
			} else {
				paf::math::v4 avatarSize = *m_avatar->GetSize(0);
				avatarPos.set_x(0.0f);
				balloonPos.set_x(avatarSize.extract_x() + 14.0f);
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(kTexBalloonOther));
				m_balloon->SetTexture(tex);
			}

			m_avatar->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
					 NULL, NULL);
			m_balloon->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f,
					  NULL, NULL);
		}
		if (sender.Get() != NULL)
			sender->ApplyToWidgets(plugin, m_avatar, m_balloon, NULL, NULL);
	}

	SetExpiredDateText(m_expireText, m_entry);

	if (m_entry->IsExpired() && m_platformHint != NULL)
		m_platformHint->SetString(paf::wstring(L""));

	bool canLaunch = m_entry->HasVitaPlatform() && !m_entry->IsExpired();
	SetLaunchButtonEnabled(m_launchBtn, canLaunch);
}

void DataGetPage::OnDetailDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->GetObject().Get() != m_detailTask.Get())
		return;

	StopPowerTickTimer();
	m_stateFlags &= ~kFlagLoadingDetail;

	if (ev->m_valueA != 0) {
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
		return;
	}

	IntrusivePtr<GcdItemEntry> detail = GetApp()->GetDataMgr()->GetDetailItem();
	if (detail.Get() != NULL)
		m_entry = detail;

	m_stateFlags |= kFlagLoadingTitleIcon;
	GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_TITLE_ICON);

	EnqueueUpdateFlagTask(m_entry, 0);

	if (m_indexIconEntry.Get() == NULL) {
		m_stateFlags |= kFlagLoadingIndexIcon;
		m_indexIconTask = EnqueueFetchIndexIconTask(m_entry);
		if (m_indexIconTask.Get() == NULL)
			m_stateFlags &= ~kFlagLoadingIndexIcon;
	}

	FinishBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	UpdateUi();
}

void DataGetPage::OnIndexIconDone(IntrusivePtr<DialogEvent> ev)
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

void DataGetPage::OnTitleIconDone(IntrusivePtr<DialogEvent> ev)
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

void DataGetPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
{
	if (m_entry.Get() == NULL)
		return;

	IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->GetObject().Get()));
	if (user.Get() != NULL && m_entry->GetSender().Get() == user.Get()) {
		user->ApplyToWidgets(GetApp()->GetPlugin(), m_avatar, m_balloon, NULL, NULL);
	}
}

SceInt32 DataGetPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	if (!IsActive())
		return 0;

	switch (ev->m_id) {
	case EV_TASK_INIT_DONE:
		HandleInitOrErrorEvent(ev, m_backBtn);
		break;

	case EV_TASK_DETAIL_DONE:
		OnDetailDone(ev);
		return 1;

	case EV_TASK_INDEX_ICON_DONE:
		OnIndexIconDone(ev);
		return 1;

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

void DataGetPage::SyncCardSize()
{
	if (m_pageWidget == NULL)
		return;

	paf::ui::Box *box = GCD_FIND_CHILD_CAST(m_pageWidget, kCardResizeBoxId, paf::ui::Box);
	if (box == NULL)
		return;

	paf::ui::Plane *bg = GCD_FIND_CHILD_CAST(m_pageWidget, kCardBgPlaneId, paf::ui::Plane);
	if (bg != NULL) {
		paf::math::v4 sz = *box->GetSize(0);
		bg->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

void DataGetPage::OnLaunchDecide()
{
	if (m_entry.Get() == NULL || m_entry->GetItem() == NULL)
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
	const char *itemId = (m_entry->GetItem()->GetItemId() != NULL)
				     ? m_entry->GetItem()->GetItemId()
				     : "";
	paf::string uri = gcd_core::FormatString(
		"psgm:play?&npcommid=%s&titleid=%s&type=APP_DATA_MESSAGE&uid=%s",
		commIdStr, titleIdStr, itemId);
	GetApp()->SetLaunchUri(uri.c_str());

	GetApp()->SetResult(m_entry, 0, 0, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
}

void DataGetPage::OnCornerBack()
{
	if (GetApp()->GetParam().mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_RECV) {
		GetApp()->GetTaskMgr()->CancelByMask(
			TASK_BIT_DETAIL | TASK_BIT_INDEX_ICON | TASK_BIT_UPDATE_FLAG);
		GetApp()->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_DATA_LIST);
	}
}

void DataGetPage::StartFetchDetail()
{
	StartBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	m_detailTask = EnqueueFetchDetailTask(m_entry);
	if (m_detailTask.Get() == NULL) {
		StopBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	} else {
		m_stateFlags |= kFlagLoadingDetail;
		StartPowerTickTimer();
	}
}

int32_t DataGetPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (self == NULL)
		return 0;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = w->m_name.GetIDHash();

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		switch (hash) {
		case kRefreshBtnId:
			StartFetchDetail();
			break;
		case kBackBtnId:
			FinishDialogWithError(0);
			break;
		case kCornerBackBtnId:
			OnCornerBack();
			break;
		case kLaunchBtnId:
			OnLaunchDecide();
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

void DataGetPage::OnClose()
{
	if (m_pageWidget == NULL)
		return;

	paf::ui::Box *cardBox = GCD_FIND_CHILD_CAST(m_pageWidget, kCardResizeBoxId, paf::ui::Box);
	if (cardBox != NULL)
		cardBox->DeleteEventListener(0x00100004, this);

	paf::ui::Box *scrollBox = GCD_FIND_CHILD_CAST(m_pageWidget, kScrollBoxId, paf::ui::Box);
	if (scrollBox != NULL)
		scrollBox->DeleteEventListener(0x00100004, this);
}

bool DataGetPage::InitWidgets()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	m_pageWidget = OpenPageDefault(GetPageResId());
	if (m_pageWidget == NULL)
		return false;

	paf::ui::Plane *root = GCD_FIND_CHILD_CAST(m_pageWidget, kRootPlaneId, paf::ui::Plane);
	if (root == NULL)
		return false;

	paf::Plugin::TemplateOpenParam bodyParam;
	plugin->TemplateOpen(root, paf::IDParam(kBodyTemplateId), bodyParam);

	paf::ui::ScrollView *sv = GCD_FIND_CHILD_CAST(root, kScrollViewId, paf::ui::ScrollView);
	if (sv != NULL) {
		paf::math::v4 pad = sv->m_padding;
		pad = paf::math::v4(pad.extract_x(), 15.0f, pad.extract_z(), pad.extract_w());
		sv->SetViewPadding(pad);
	}

	m_senderText = GCD_FIND_CHILD_CAST(root, kSenderTextId, paf::ui::Text);
	m_msgText = GCD_FIND_CHILD_CAST(root, kMsgTextId, paf::ui::Text);
	m_dateText = GCD_FIND_CHILD_CAST(root, kDateTextId, paf::ui::Text);
	m_balloon = GCD_FIND_CHILD_CAST(root, kBalloonPlaneId, paf::ui::Plane);
	m_avatar = GCD_FIND_CHILD_CAST(root, kAvatarPlaneId, paf::ui::Plane);

	paf::ui::Box *scrollBox = GCD_FIND_CHILD_CAST(root, kScrollBoxId, paf::ui::Box);
	if (scrollBox != NULL)
		scrollBox->AddEventListener(0x00100004, this, true);

	paf::ui::Box *cardHost = GCD_FIND_CHILD_CAST(root, kCardHostBoxId, paf::ui::Box);
	if (cardHost != NULL) {
		paf::Plugin::TemplateOpenParam cardParam;
		plugin->TemplateOpen(cardHost, paf::IDParam(kCardTemplateId), cardParam);

		paf::ui::Plane *cardBg = GCD_FIND_CHILD_CAST(cardHost, kCardBgPlaneId, paf::ui::Plane);
		if (cardBg != NULL) {
			m_launchBtn = GCD_FIND_CHILD_CAST(cardBg, kLaunchBtnId, paf::ui::Button);
			if (m_launchBtn != NULL)
				m_launchBtn->AddEventListener(
					paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

			m_cardBox = GCD_FIND_CHILD_CAST(cardBg, kCardInnerBoxId, paf::ui::Box);
			m_titleNameText = GCD_FIND_CHILD_CAST(cardBg, kTitleNameTextId, paf::ui::Text);

			m_indexIconPlane =
				GCD_FIND_CHILD_CAST(cardBg, kIndexIconPlaneId, paf::ui::Plane);
			if (m_indexIconPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(kTexDefaultIndexIcon));
				m_indexIconPlane->SetTexture(tex);
			}

			paf::ui::Plane *holder =
				GCD_FIND_CHILD_CAST(cardBg, kAppIconHolderId, paf::ui::Plane);
			if (holder != NULL) {
				m_appIcon = new paf::ui::AppIconSimple(holder, NULL);
				if (m_appIcon != NULL)
					m_appIcon->Hide(0xff, NULL, NULL, 0.0f);
			}

			m_platformHint =
				GCD_FIND_CHILD_CAST(cardBg, kPlatformHintTextId, paf::ui::Text);
			if (m_platformHint != NULL) {
				const wchar_t *str =
					plugin->GetString(paf::IDParam(kStrDefaultHint));
				m_platformHint->SetString(paf::wstring(str != NULL ? str : L""));
			}

			paf::ui::Widget *ps4 = cardBg->FindChild(paf::IDParam(kPs4BadgeId), 0);
			if (ps4 != NULL)
				ps4->DestroyWidget();

			m_expireText = GCD_FIND_CHILD_CAST(cardBg, kExpireTextId, paf::ui::Text);

			paf::ui::Box *resizeBox =
				GCD_FIND_CHILD_CAST(cardBg, kCardResizeBoxId, paf::ui::Box);
			if (resizeBox != NULL)
				resizeBox->AddEventListener(
					0x00100004, this, true);
		}
	}

	paf::Plugin::TemplateOpenParam footerParam;
	plugin->TemplateOpen(root, paf::IDParam(kFooterTemplateId), footerParam);

	paf::ui::Plane *footer = GCD_FIND_CHILD_CAST(root, kFooterPlaneId, paf::ui::Plane);
	if (footer != NULL) {
		m_backBtn = GCD_FIND_CHILD_CAST(footer, kBackBtnId, paf::ui::PlaneButton);
		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

		paf::Plugin::TemplateOpenParam partsParam;
		plugin->TemplateOpen(footer, paf::IDParam(kFooterPartsTmplId), partsParam);

		m_busyShowWidget = GCD_FIND_CHILD_CAST(footer, kBusyShowTextId, paf::ui::Text);

		m_refreshBtn = GCD_FIND_CHILD_CAST(footer, kRefreshBtnId, paf::ui::Button);
		if (m_refreshBtn != NULL) {
			m_refreshBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
			m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
		}

		m_spinnerPlane = GCD_FIND_CHILD_CAST(footer, kSpinnerPlaneId, paf::ui::Plane);
		if (m_spinnerPlane != NULL) {
			m_spinnerPlane->SetOrigin(2, 2, 0, NULL);
			paf::Timer *timer = new paf::Timer();
			if (timer != NULL)
				timer->InitTimer(0.0f, 0, 0, -1, NULL);
			paf::math::v4 rot(0.0f, 0.0f, -6.2831855f, 0.0f);
			m_spinnerPlane->SetRot(rot, 0, timer, 0x10010006, 0, 0.0f, NULL, NULL);
		}

		m_updatedTimeText = GCD_FIND_CHILD_CAST(footer, kUpdatedTimeTextId, paf::ui::Text);
		if (m_updatedTimeText != NULL)
			m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);

		paf::ui::Text *errText = GCD_FIND_CHILD_CAST(footer, kBusyHideTextId, paf::ui::Text);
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
		GCD_FIND_CHILD_CAST(root, kCornerBackBtnId, paf::ui::CornerButton);
	if (cornerBtn != NULL) {
		cornerBtn->Show(0xff, NULL, NULL, 0.0f);
		cornerBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
	}

	return true;
}

SceInt32 DataGetPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	(void)fromPageId;

	m_entry.Reset(NULL);
	if (m_pageWidget == NULL && !InitWidgets())
		return 0;

	if (GetApp()->GetParam().mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_RECV &&
	    param.Get() != NULL) {
		m_entry.Reset(static_cast<GcdItemEntry *>(param.Get()));
	}

	StartFetchDetail();
	UpdateUi();
	return 1;
}

SceInt32 DataGetPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;

	m_indexIconEntry.Reset(NULL);
	m_detailTask.Reset(NULL);
	m_indexIconTask.Reset(NULL);
	m_stateFlags &= ~(kFlagLoadingDetail | kFlagLoadingIndexIcon | kFlagLoadingTitleIcon);
	return 1;
}

} /* namespace gcd_dlg */
