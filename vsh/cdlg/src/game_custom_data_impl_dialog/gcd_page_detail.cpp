/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DataDetailPage (0x8100c658..0x81010c88, pageId=5, res=0x6DBC25A7) - received
 * Game Custom Data item detail view, thumbnail/title icon loading, and launch URI.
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
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId             = 0x6DBC25A7u;
static const SceUInt32 kRootPlaneId           = 0x2E33BA17u;
static const SceUInt32 kBodyTemplateId        = 0x00F1DED6u;
static const SceUInt32 kScrollBoxId           = 0xC8FF2005u;
static const SceUInt32 kBalloonPlaneId        = 0x9710D87Au;
static const SceUInt32 kAvatarPlaneId         = 0x5E4D4891u;
static const SceUInt32 kSenderTextId          = 0x0A62DB20u;
static const SceUInt32 kMsgTextId             = 0x8FFE801Bu;
static const SceUInt32 kDateTextId            = 0xA0F92BACu;
static const SceUInt32 kDescContainerBoxId    = 0xEDC4B00Du;
static const SceUInt32 kDescTemplateId        = 0xC1752AD6u;

static const SceUInt32 kCardHostBoxId         = 0x6C2E1E01u;
static const SceUInt32 kCardTemplateId        = 0x9D092DAFu;
static const SceUInt32 kCardBgPlaneId         = 0x0EDB7AA7u;
static const SceUInt32 kCardResizeBoxId       = 0x42F4ACC7u;
static const SceUInt32 kCardInnerBoxId        = 0x2D8AF5B1u;
static const SceUInt32 kTitleIconPlaneId      = 0x0326F5D8u;
static const SceUInt32 kTitleNameTextId       = 0x0EC240C5u;
static const SceUInt32 kExpireTextId          = 0x440D46EEu;
static const SceUInt32 kPlatformHintTextId    = 0x159596D0u;
static const SceUInt32 kPlatformBoxId         = 0x92D7F4EFu;
static const SceUInt32 kPs4BadgeId            = 0xC35130ECu;
static const SceUInt32 kVitaBadgeId           = 0x8056142Du;
static const SceUInt32 kLaunchBtnId           = 0x1B2E71E6u;

static const SceUInt32 kDataNameTextId        = 0x5ED6A24Fu;
static const SceUInt32 kDataDescTextId        = 0x9A143FB7u;
static const SceUInt32 kThumbPlaneId          = 0xB9B11FF4u;
static const SceUInt32 kLinkBoxId             = 0xE302B027u;
static const SceUInt32 kLinkBadgeId           = 0x52819D80u;
static const SceUInt32 kLinkBadgeTemplateId   = 0x97B06F88u;

static const SceUInt32 kFooterTemplateId      = 0x6CCBF889u;
static const SceUInt32 kFooterPlaneId         = 0xC76C8002u;
static const SceUInt32 kFooterPartsTmplId     = 0x2CF91E93u;
static const SceUInt32 kBackBtnId             = 0x7CEDD8B1u;
static const SceUInt32 kCornerBackTemplateId  = 0x5E30A3B2u;
static const SceUInt32 kCornerBackBtnId       = 0x4A5BFF6Fu;
static const SceUInt32 kBusyShowTextId        = 0x7F3D2562u;
static const SceUInt32 kRefreshBtnId          = 0xC3494A0Du;
static const SceUInt32 kSpinnerPlaneId        = 0xB2FEE7F2u;
static const SceUInt32 kUpdatedTimeTextId     = 0x5B86E01Au;
static const SceUInt32 kBusyHideTextId        = 0xAD24A0DDu;

static const SceUInt32 kTexBalloonSelf        = 0x91661F69u;
static const SceUInt32 kTexBalloonOther       = 0x580EB100u;
static const SceUInt32 kTexDefaultTitleIcon   = 0xB8B2468Du;
static const SceUInt32 kTexDefaultThumb       = 0x3C9F83C2u;

static const SceUInt32 kStrLoadError          = 0x5514BA2Du;
static const SceUInt32 kStrExpiredDialog      = 0xD248462Cu;
static const SceUInt32 kStrDefaultHint        = 0xF61D18D6u;
static const SceUInt32 kStrNotVitaHint        = 0xAAF5E15Du;

static const SceUInt32 kFlagLoadingDetail     = 0x10000u;
static const SceUInt32 kFlagLoadingTitleIcon  = 0x40000u;
static const SceUInt32 kFlagLoadingThumb      = 0x80000u;

} /* anonymous namespace */

DataDetailPage::DataDetailPage()
	: m_balloon(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_titleIcon(NULL),
	  m_thumbPlane(NULL),
	  m_launchBtn(NULL),
	  m_avatar(NULL),
	  m_senderText(NULL),
	  m_msgText(NULL),
	  m_updatedTimeText(NULL),
	  m_dateText(NULL),
	  m_titleNameText(NULL),
	  m_expireText(NULL),
	  m_platformHint(NULL),
	  m_platformBox(NULL),
	  m_dataNameText(NULL),
	  m_dataDescText(NULL),
	  m_linkBox(NULL),
	  m_cardBox(NULL)
{
}

DataDetailPage::~DataDetailPage()
{
}

void DataDetailPage::RefreshExpireAndLaunchBtn()
{
	if (m_entry.Get() == NULL)
		return;

	SetExpiredDateText(m_expireText, m_entry);

	if (m_entry->IsExpired() && m_entry->HasVitaPlatform() && m_platformHint != NULL)
		m_platformHint->SetString(paf::wstring(L""));

	bool canLaunch = m_entry->HasVitaPlatform() && !m_entry->IsExpired();
	SetLaunchButtonEnabled(m_launchBtn, canLaunch);
}

void DataDetailPage::UpdateUi()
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

	const gcd_core::GcdNpTitleDetail *td = gi->GetNpTitleDetail();
	if (m_titleNameText != NULL && td != NULL) {
		paf::string nameStr(td->GetNpTitleName() != NULL ? td->GetNpTitleName() : "");
		paf::wstring titleW = gcd_core::Utf8ToUtf16(nameStr);
		for (SceSize i = 0; i < titleW.size(); ++i) {
			if (titleW[i] == L'\n')
				titleW[i] = L' ';
		}
		m_titleNameText->SetString(titleW);
	}

	if (m_msgText != NULL) {
		const wchar_t *msgW = gi->GetMessage();
		m_msgText->SetString(paf::wstring(msgW != NULL ? msgW : L""));
	}

	if (m_entry->IsExpired()) {
		if (m_dataNameText != NULL)
			m_dataNameText->SetString(paf::wstring(L""));
		if (m_dataDescText != NULL)
			m_dataDescText->SetString(paf::wstring(L""));
		if (m_thumbPlane != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(kTexDefaultThumb));
			m_thumbPlane->SetTexture(tex);
		}
	} else {
		const gcd_core::GcdGameDataDetail *gd = gi->GetGameDataDetail();
		if (gd != NULL) {
			if (m_dataNameText != NULL) {
				const wchar_t *dn = gd->GetDataName();
				m_dataNameText->SetString(paf::wstring(dn != NULL ? dn : L""));
			}
			if (m_dataDescText != NULL) {
				const wchar_t *dd = gd->GetDataDescription();
				m_dataDescText->SetString(paf::wstring(dd != NULL ? dd : L""));
			}
		}
	}

	const gcd_core::GcdAttachmentDetail *ad = gi->GetAttachmentDetail();
	if (ad != NULL && ad->GetType() == 2 && m_linkBox != NULL) {
		if (m_linkBox->FindChild(paf::IDParam(kLinkBadgeId), 0) == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			plugin->TemplateOpen(m_linkBox, paf::IDParam(kLinkBadgeTemplateId),
					     openParam);
		}
	}

	if (m_dateText != NULL)
		m_dateText->SetString(FormatUtcDateTime(gi->GetReceivedDateTick(), L"%x %X"));

	if (m_platformBox != NULL) {
		if (!m_entry->HasPs4Platform()) {
			paf::ui::Widget *ps4 = m_platformBox->FindChild(paf::IDParam(kPs4BadgeId), 0);
			if (ps4 != NULL)
				ps4->DestroyWidget();
		}
		if (!m_entry->HasVitaPlatform()) {
			paf::ui::Widget *vita =
				m_platformBox->FindChild(paf::IDParam(kVitaBadgeId), 0);
			if (vita != NULL)
				vita->DestroyWidget();
			if (m_platformHint != NULL) {
				const wchar_t *str = plugin->GetString(paf::IDParam(kStrNotVitaHint));
				m_platformHint->SetString(paf::wstring(str != NULL ? str : L""));
			}
		}
	}

	RefreshExpireAndLaunchBtn();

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
}

void DataDetailPage::OnDetailDone(IntrusivePtr<DialogEvent> ev)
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

	if (m_titleIconEntry.Get() == NULL && m_entry.Get() != NULL &&
	    m_entry->GetItem() != NULL) {
		const gcd_core::GcdNpTitleDetail *td = m_entry->GetItem()->GetNpTitleDetail();
		if (td != NULL) {
			m_stateFlags |= kFlagLoadingTitleIcon;
			const char *iconUrl = td->GetNpTitleIconUrl();
			if (iconUrl != NULL && iconUrl[0] != '\0') {
				m_titleIconUrl = iconUrl;
				IntrusivePtr<StringPayload> payload(new StringPayload(m_titleIconUrl));
				GetApp()->GetEventMgr().PostSub(
					EV_NET_LOAD_IMAGE, 0, 0,
					IntrusivePtr<RefObj>(payload.Get()));
			} else {
				GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_TITLE_ICON);
			}
		}
	}

	EnqueueUpdateFlagTask(m_entry, 0);

	if (m_entry.Get() != NULL && !m_entry->IsExpired() && m_thumbEntry.Get() == NULL) {
		m_stateFlags |= kFlagLoadingThumb;
		m_thumbTask = EnqueueFetchThumbnailTask(m_entry);
		if (m_thumbTask.Get() == NULL)
			m_stateFlags &= ~kFlagLoadingThumb;
	}

	FinishBusySpinner(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);
	UpdateUi();
}

void DataDetailPage::OnThumbnailDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->GetObject().Get() != m_thumbTask.Get())
		return;

	m_stateFlags &= ~kFlagLoadingThumb;
	HideBusyIfIdle(m_updatedTimeText, m_spinnerPlane, m_refreshBtn);

	if (ev->m_valueA != 0)
		return;

	IntrusivePtr<IconEntry> thumb = GetApp()->GetDataMgr()->GetThumbnail();
	if (thumb.Get() != NULL && thumb->m_surface.get() != NULL && m_thumbPlane != NULL) {
		m_thumbEntry = thumb;
		paf::math::v4 sz(220.0f, 124.0f, 0.0f, 0.0f);
		m_thumbPlane->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		m_thumbPlane->Show(0xff, NULL, NULL, 0.0f);
		m_thumbPlane->SetTexture(thumb->m_surface);
	}
}

void DataDetailPage::OnTitleIconDone(IntrusivePtr<DialogEvent> ev, bool matchUrl)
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
	}
}

void DataDetailPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
{
	if (m_entry.Get() == NULL)
		return;

	IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->GetObject().Get()));
	if (user.Get() != NULL && m_entry->GetSender().Get() == user.Get()) {
		user->ApplyToWidgets(GetApp()->GetPlugin(), m_avatar, m_balloon, NULL, NULL);
	}
}

SceInt32 DataDetailPage::OnEvent(IntrusivePtr<DialogEvent> ev)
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

	case EV_TASK_THUMBNAIL_DONE:
		OnThumbnailDone(ev);
		return 1;

	case EV_NET_FETCH_TITLE_ICON_DONE:
		OnTitleIconDone(ev, false);
		break;

	case EV_NET_LOAD_IMAGE_DONE:
		OnTitleIconDone(ev, true);
		break;

	case EV_NET_FETCH_PROFILE_DONE:
		OnProfileDone(ev);
		break;

	default:
		break;
	}
	return 0;
}

void DataDetailPage::SyncCardSize()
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

void DataDetailPage::OnLaunchDecide()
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

	gcd_core::GcdItem *gi = m_entry->GetItem();
	const gcd_core::GcdAttachmentDetail *ad = gi->GetAttachmentDetail();
	if (ad != NULL && ad->GetType() == 2) {
		const char *url = ad->GetUrl();
		GetApp()->SetLaunchUri(url != NULL ? url : "");
	} else {
		const gcd_core::GcdNpTitleDetail *td = gi->GetNpTitleDetail();
		const char *titleId = (td != NULL && td->GetNpTitleId() != NULL &&
				       td->GetNpTitleId()[0] != '\0')
					      ? td->GetNpTitleId()
					      : GetApp()->GetTitleIdStr().c_str();
		const char *itemId = (gi->GetItemId() != NULL) ? gi->GetItemId() : "";
		paf::string uri = gcd_core::FormatString(
			"psgm:play?&type=GAME_CUSTOM_DATA&titleid=%s&itemid=%s",
			titleId, itemId);
		GetApp()->SetLaunchUri(uri.c_str());
	}

	GetApp()->SetResult(m_entry, 0, 0, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
}

void DataDetailPage::OnCornerBack()
{
	if (GetApp()->GetParam().mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_RECV) {
		GetApp()->GetTaskMgr()->CancelByMask(
			TASK_BIT_DETAIL | TASK_BIT_THUMBNAIL | TASK_BIT_UPDATE_FLAG);
		GetApp()->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_DATA_LIST);
	}
}

void DataDetailPage::StartFetchDetail()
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

int32_t DataDetailPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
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

void DataDetailPage::OnClose()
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

bool DataDetailPage::InitWidgets()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	m_pageWidget = OpenPageDefault(GetPageResId());
	if (m_pageWidget == NULL)
		return false;

	paf::ui::Plane *root = GCD_FIND_CHILD_CAST(m_pageWidget, kRootPlaneId, paf::ui::Plane);
	if (root == NULL)
		return false;

	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(root, paf::IDParam(kBodyTemplateId), openParam);

	m_senderText = GCD_FIND_CHILD_CAST(root, kSenderTextId, paf::ui::Text);
	m_msgText = GCD_FIND_CHILD_CAST(root, kMsgTextId, paf::ui::Text);
	if (m_msgText != NULL)
		m_msgText->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount, 512);
	m_dateText = GCD_FIND_CHILD_CAST(root, kDateTextId, paf::ui::Text);
	m_balloon = GCD_FIND_CHILD_CAST(root, kBalloonPlaneId, paf::ui::Plane);

	paf::ui::Box *scrollBox = GCD_FIND_CHILD_CAST(root, kScrollBoxId, paf::ui::Box);
	if (scrollBox != NULL)
		scrollBox->AddEventListener(0x00100004, this, true);

	m_avatar = GCD_FIND_CHILD_CAST(root, kAvatarPlaneId, paf::ui::Plane);
	m_dataNameText = GCD_FIND_CHILD_CAST(root, kDataNameTextId, paf::ui::Text);

	paf::ui::Box *descContainer = GCD_FIND_CHILD_CAST(root, kDescContainerBoxId, paf::ui::Box);
	if (descContainer != NULL) {
		paf::Plugin::TemplateOpenParam descParam;
		plugin->TemplateOpen(descContainer, paf::IDParam(kDescTemplateId), descParam);
	}

	m_dataDescText = GCD_FIND_CHILD_CAST(root, kDataDescTextId, paf::ui::Text);
	m_thumbPlane = GCD_FIND_CHILD_CAST(root, kThumbPlaneId, paf::ui::Plane);
	if (m_thumbPlane != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex =
			plugin->GetTexture(paf::IDParam(kTexDefaultThumb));
		m_thumbPlane->SetTexture(tex);
	}
	m_linkBox = GCD_FIND_CHILD_CAST(root, kLinkBoxId, paf::ui::Box);

	paf::Plugin::TemplateOpenParam footerParam;
	plugin->TemplateOpen(root, paf::IDParam(kFooterTemplateId), footerParam);

	paf::ui::Plane *footer = GCD_FIND_CHILD_CAST(root, kFooterPlaneId, paf::ui::Plane);
	if (footer != NULL) {
		paf::Plugin::TemplateOpenParam partsParam;
		plugin->TemplateOpen(footer, paf::IDParam(kFooterPartsTmplId), partsParam);

		m_backBtn = GCD_FIND_CHILD_CAST(footer, kBackBtnId, paf::ui::PlaneButton);
		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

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

	paf::ui::Box *cardHost = GCD_FIND_CHILD_CAST(root, kCardHostBoxId, paf::ui::Box);
	if (cardHost != NULL) {
		paf::Plugin::TemplateOpenParam cardParam;
		plugin->TemplateOpen(cardHost, paf::IDParam(kCardTemplateId), cardParam);

		paf::ui::Plane *cardBg = GCD_FIND_CHILD_CAST(cardHost, kCardBgPlaneId, paf::ui::Plane);
		if (cardBg != NULL) {
			m_cardBox = GCD_FIND_CHILD_CAST(cardBg, kCardInnerBoxId, paf::ui::Box);
			m_titleNameText = GCD_FIND_CHILD_CAST(cardBg, kTitleNameTextId, paf::ui::Text);

			m_titleIcon = GCD_FIND_CHILD_CAST(cardBg, kTitleIconPlaneId, paf::ui::Plane);
			if (m_titleIcon != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(kTexDefaultTitleIcon));
				m_titleIcon->SetTexture(tex);
			}

			m_platformHint =
				GCD_FIND_CHILD_CAST(cardBg, kPlatformHintTextId, paf::ui::Text);
			if (m_platformHint != NULL) {
				const wchar_t *str =
					plugin->GetString(paf::IDParam(kStrDefaultHint));
				m_platformHint->SetString(paf::wstring(str != NULL ? str : L""));
			}

			m_platformBox = GCD_FIND_CHILD_CAST(cardBg, kPlatformBoxId, paf::ui::Box);
			m_expireText = GCD_FIND_CHILD_CAST(cardBg, kExpireTextId, paf::ui::Text);

			m_launchBtn = GCD_FIND_CHILD_CAST(cardBg, kLaunchBtnId, paf::ui::Button);
			if (m_launchBtn != NULL)
				m_launchBtn->AddEventListener(
					paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

			paf::ui::Box *resizeBox =
				GCD_FIND_CHILD_CAST(cardBg, kCardResizeBoxId, paf::ui::Box);
			if (resizeBox != NULL)
				resizeBox->AddEventListener(0x00100004, this, true);
		}
	}

	return true;
}

SceInt32 DataDetailPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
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

SceInt32 DataDetailPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;

	m_thumbEntry.Reset(NULL);
	m_titleIconEntry.Reset(NULL);
	m_detailTask.Reset(NULL);
	m_thumbTask.Reset(NULL);
	m_titleIconUrl.clear();
	m_stateFlags &= ~(kFlagLoadingDetail | kFlagLoadingTitleIcon | kFlagLoadingThumb);
	return 1;
}

} /* namespace gcd_dlg */
