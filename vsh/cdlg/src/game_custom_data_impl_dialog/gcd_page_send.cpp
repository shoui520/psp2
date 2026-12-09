/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DataSendPage (0x81010c88..0x81015c54, pageId=2, res=0xDC1B805E) - compose and
 * send Game Custom Data or URL attachment.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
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
#include <msg_dialog_util.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId             = 0xDC1B805Eu;
static const SceUInt32 kRootPlaneId           = 0x3A42D037u;
static const SceUInt32 kBodyTemplateId        = 0x7F2E2B9Fu;
static const SceUInt32 kScrollViewId          = 0x7A643DB0u;
static const SceUInt32 kBalloonPlaneId        = 0xC3C7D798u;
static const SceUInt32 kScrollBoxId           = 0xACD22878u;
static const SceUInt32 kAvatarPlaneId         = 0x6567DA25u;
static const SceUInt32 kAddrBtnId             = 0xA6E49C81u;
static const SceUInt32 kAddrContainerId       = 0x5F45173Au;
static const SceUInt32 kAddrChipBoxId         = 0xBF37B2AAu;
static const SceUInt32 kAddrChipTemplateId    = 0x43E3087Cu;
static const SceUInt32 kAddrChipRootId        = 0xABF505A6u;
static const SceUInt32 kAddrChipBtnId         = 0xC5D23822u;
static const SceUInt32 kAddrChipAvatarId      = 0xEE80FB8Eu;
static const SceUInt32 kAddrChipNameId        = 0x84EC4936u;
static const SceUInt32 kMoreDotsId            = 0xD137ABFFu;

static const SceUInt32 kCardHostBoxId         = 0x14436D62u;
static const SceUInt32 kCardTemplateId        = 0x46FBF81Du;
static const SceUInt32 kCardBgPlaneId         = 0x0EDB7AA7u;
static const SceUInt32 kCardResizeBoxId       = 0x42F4ACC7u;
static const SceUInt32 kCardInnerBoxId        = 0x2D8AF5B1u;
static const SceUInt32 kDefaultIconPlaneId    = 0x0326F5D8u;
static const SceUInt32 kAppIconHolderId       = 0xC03266BDu;
static const SceUInt32 kTitleNameTextId       = 0x0EC240C5u;
static const SceUInt32 kExpireTextId          = 0x440D46EEu;
static const SceUInt32 kPlatformBoxId         = 0x92D7F4EFu;
static const SceUInt32 kPs4BadgeId            = 0xC35130ECu;
static const SceUInt32 kVitaBadgeId           = 0x8056142Du;
static const SceUInt32 kPreviewLaunchBtnId    = 0x1B2E71E6u;

static const SceUInt32 kDataNameTextId        = 0x5ED6A24Fu;
static const SceUInt32 kDataDescTextId        = 0x9A143FB7u;
static const SceUInt32 kThumbPlaneId          = 0xB9B11FF4u;
static const SceUInt32 kMessageTextBoxId      = 0x0E87AE1Cu;

static const SceUInt32 kFooterTemplateId      = 0x6CCBF889u;
static const SceUInt32 kFooterPlaneId         = 0xC76C8002u;
static const SceUInt32 kBackBtnId             = 0x7CEDD8B1u;
static const SceUInt32 kSendBtnTemplateId     = 0x6D62228Cu;
static const SceUInt32 kSendBtnId             = 0x569E4E3Eu;

static const SceUInt32 kTexBalloonSelf        = 0x91661F69u;

static const SceUInt32 kStrDiscardConfirm     = 0x08502E93u;
static const SceUInt32 kStrWaitMsg            = 0x632B6733u;
static const SceUInt32 kStrSendingProgress    = 0xB608AFF2u;
static const SceUInt32 kStrSendErrorGeneric   = 0x2C7000CBu;
static const SceUInt32 kStrSendErrorWebApi    = 0x42D4C19Bu;
static const SceUInt32 kStrExpireFormat       = 0xE2C01FF5u;

static const SceInt32  kErrSendCanceled       = (SceInt32)0x80109005u;
static const SceInt32  kErrWebApiA            = (SceInt32)0x80552907u;
static const SceInt32  kErrWebApiB            = (SceInt32)0x80559C07u;

} /* anonymous namespace */

DataSendPage::DataSendPage()
	: m_scrollView(NULL),
	  m_balloon(NULL),
	  m_avatar(NULL),
	  m_addrContainer(NULL),
	  m_addrBtn(NULL),
	  m_addrChipBox(NULL),
	  m_moreDots(NULL),
	  m_expireText(NULL),
	  m_defaultIconPlane(NULL),
	  m_appIcon(NULL),
	  m_thumbPlane(NULL),
	  m_textBox(NULL),
	  m_backBtn(NULL),
	  m_sendBtn(NULL),
	  m_titleNameText(NULL),
	  m_cardBox(NULL),
	  m_lookupSeq(0)
{
	m_stateFlags |= 2u;
	for (SceSize i = 0; i < kMaxVisibleChips; ++i)
		m_addrChips[i] = NULL;
}

DataSendPage::~DataSendPage()
{
}

void DataSendPage::OnSendCompleteTimer(SceInt32 type, paf::ui::Handler *self,
				       paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;

	GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
	GetApp()->SetResult(IntrusivePtr<GcdItemEntry>(), 0, 0, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
}

void DataSendPage::ShowSendError(SceInt32 errorCode)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	SceUInt32 msgResId = kStrSendErrorGeneric;
	if (errorCode == kErrWebApiA || errorCode == kErrWebApiB)
		msgResId = kStrSendErrorWebApi;

	const wchar_t *msgStr = plugin->GetString(paf::IDParam(msgResId));
	paf::wstring body(msgStr != NULL ? msgStr : L"");

	if ((GetApp()->GetParam().dataParam->SendInfo.options &
	     SCE_GAME_CUSTOM_DATA_DIALOG_OPTION_ASSUME_SEND) != 0) {
		GetApp()->SetResult(IntrusivePtr<GcdItemEntry>(), errorCode, 0, 1);
	}

	ErrorDialogCtrl *ctrl = new ErrorDialogCtrl(errorCode, body, EV_SEND_ERROR_OK, 0);
	if (ctrl != NULL) {
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
	} else {
		GetApp()->SetResult(IntrusivePtr<GcdItemEntry>(), errorCode, 2, 1);
		GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
	}
}

SceInt32 DataSendPage::OpenProgressDialog()
{
	MsgDialogCtrl *ctrl = new MsgDialogCtrl(kStrSendingProgress, SceCommonGuiDialog_446F8B49,
						0, EV_SEND_CANCEL_PROGRESS);
	if (ctrl == NULL)
		return kErrLackSslPool;

	GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
					     IntrusivePtr<PageBase>(this));
	return 0;
}

void DataSendPage::SaveSendState()
{
	SendState state;
	if (m_textBox != NULL)
		m_textBox->GetString(state.m_body);
	state.m_recipients = m_recipients;
	GetApp()->UpdateSendState(state);
}

void DataSendPage::OnLookupDone(IntrusivePtr<DialogEvent> ev)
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

	ret = EnqueueSendItemTask();
	if (ret != 0) {
		ShowSendError(ret);
		return;
	}

	StartPowerTickTimer();
}

void DataSendPage::OnTitleIconDone(IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_valueA != 0 || m_defaultIconPlane == NULL || m_appIcon == NULL)
		return;

	IntrusivePtr<IconEntry> icon(static_cast<IconEntry *>(ev->GetObject().Get()));
	if (icon.Get() == NULL || icon->m_surface.get() == NULL)
		return;

	m_defaultIconPlane->Hide(0xff, NULL, NULL, 0.0f);
	m_appIcon->SetTexture(icon->m_surface, 0, 0);
	m_appIcon->Show(0xff, NULL, NULL, 0.0f);
}

void DataSendPage::OnProfileDone(IntrusivePtr<DialogEvent> ev)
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
			GCD_FIND_CHILD_CAST(chip, kAddrChipNameId, paf::ui::Text);
		if (nameText == NULL)
			continue;

		paf::wstring chipName;
		nameText->GetString(chipName);
		if (chipName == userOid) {
			paf::ui::Plane *chipAvatar =
				GCD_FIND_CHILD_CAST(chip, kAddrChipAvatarId, paf::ui::Plane);
			user->ApplyToWidgets(plugin, chipAvatar, NULL, NULL, NULL);
		}
	}
}

void DataSendPage::OnSendCanceled()
{
	if ((GetApp()->GetParam().dataParam->SendInfo.options &
	     SCE_GAME_CUSTOM_DATA_DIALOG_OPTION_ASSUME_SEND) != 0) {
		GetApp()->SetResult(IntrusivePtr<GcdItemEntry>(), 0, 1, 1);
		GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
	}
}

void DataSendPage::OnSendDone(IntrusivePtr<DialogEvent> ev)
{
	StopPowerTickTimer();

	SceInt32 err = static_cast<SceInt32>(ev->m_valueA);
	if (err == kErrSendCanceled) {
		OnSendCanceled();
	} else if (err == 0) {
		if (m_pageWidget != NULL)
			m_pageWidget->SetTimeoutEvent(0, 1000.0f, OnSendCompleteTimer, NULL);
	} else {
		ShowSendError(err);
	}
}

static __attribute__((always_inline)) inline void UpdateSendExpireText(paf::ui::Text *expireText)
{
	if (expireText == NULL)
		return;

	SceInt32 expireMin = GetApp()->GetParam().dataParam->SendInfo.expireMinutes;
	if (expireMin <= 0) {
		expireText->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}

	SceUInt64 expTick = static_cast<SceUInt64>(gcd_core::GetCurrentTickUs()) +
			    60000000ULL * static_cast<SceUInt64>(expireMin);
	const wchar_t *fmtStr =
		GetApp()->GetPlugin()->GetString(paf::IDParam(kStrExpireFormat));
	paf::wstring dateStr = FormatUtcDateTime(expTick, L"%x %X");
	paf::wstring formatted = MsgDialogFormat(fmtStr != NULL ? fmtStr : L"", dateStr.c_str());
	expireText->SetString(formatted);
}

SceInt32 DataSendPage::OnEvent(IntrusivePtr<DialogEvent> ev)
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
		     SCE_GAME_CUSTOM_DATA_DIALOG_OPTION_ASSUME_SEND) != 0) {
			GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
		}
		break;

	case EV_SEND_PROGRESS:
		GetApp()->GetEventMgr().PostMain(EV_DIALOG_PROGRESS, ev->m_valueA);
		break;

	case EV_TASK_INIT_DONE:
		HandleInitOrErrorEvent(ev, m_backBtn);
		break;

	case EV_TASK_SEND_DONE:
		OnSendDone(ev);
		return 1;

	case EV_NET_LOOKUP_NPIDS_DONE:
		OnLookupDone(ev);
		break;

	case EV_NET_FETCH_TITLE_ICON_DONE:
		OnTitleIconDone(ev);
		break;

	case EV_NET_FETCH_PROFILE_DONE:
		OnProfileDone(ev);
		break;

	case EV_TIMER_TICK:
		UpdateSendExpireText(m_expireText);
		break;

	default:
		break;
	}
	return 0;
}

void DataSendPage::SyncCardSize()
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

void DataSendPage::BeginSend()
{
	MsgDialogCtrl *ctrl = new MsgDialogCtrl(kStrWaitMsg, SceCommonGuiDialog_2A68B4A4, 0, 0);
	if (ctrl != NULL) {
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
	}

	++m_lookupSeq;
	IntrusivePtr<UserItemListPayload> payload(new UserItemListPayload(m_recipients));
	GetApp()->GetEventMgr().PostSub(EV_NET_LOOKUP_NPIDS, 0, m_lookupSeq,
					IntrusivePtr<RefObj>(payload.Get()));
}

void DataSendPage::ConfirmDiscard()
{
	MsgDialogCtrl *ctrl = new MsgDialogCtrl(kStrDiscardConfirm, SceCommonGuiDialog_6CD802FC,
						EV_SEND_DISCARD_CONFIRM, 0);
	if (ctrl != NULL) {
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
	} else {
		FinishDialogWithError(kErrLackSslPool);
	}
}

inline void DataSendPage::LayoutRecipientChips()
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

int32_t DataSendPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (self == NULL)
		return 0;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = w->m_name.GetIDHash();

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		switch (hash) {
		case kAddrBtnId: {
			if (m_textBox != NULL && m_textBox->IsEditing())
				m_textBox->EndEdit();

			SendState state = GetApp()->GetSendState();
			state.m_addedRecipients = m_recipients;
			state.m_recipients = m_recipients;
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
		case kSendBtnId:
			if (m_textBox != NULL && m_textBox->IsEditing())
				m_textBox->EndEdit();
			BeginSend();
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
					t->InitTimer(0.0f, 0, 0, -1, NULL);
				m_pageWidget->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);
			}
			if (m_sendBtn != NULL) {
				paf::math::v4 pos = m_sendBtn->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() + 60.0f);
				paf::Timer *t = new paf::Timer();
				if (t != NULL)
					t->InitTimer(0.0f, 0, 0, -1, NULL);
				m_sendBtn->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						  0, 0.0f, NULL, NULL);
			}
			if (m_scrollView != NULL) {
				paf::math::v4 pos = m_scrollView->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() - 188.0f);
				paf::Timer *posTimer = new paf::Timer();
				if (posTimer != NULL)
					posTimer->InitTimer(0.0f, 0, 0, -1, NULL);
				m_scrollView->SetPos(pos, posTimer, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);

				paf::math::v4 sz = *m_scrollView->GetSize(0);
				sz.set_y(188.0f);
				paf::Timer *sizeTimer = new paf::Timer();
				if (sizeTimer != NULL)
					sizeTimer->InitTimer(0.0f, 0, 0, -1, NULL);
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
					t->InitTimer(0.0f, 0, 0, -1, NULL);
				m_pageWidget->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);
			}
			if (m_sendBtn != NULL) {
				paf::math::v4 pos = m_sendBtn->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() - 60.0f);
				paf::Timer *t = new paf::Timer();
				if (t != NULL)
					t->InitTimer(0.0f, 0, 0, -1, NULL);
				m_sendBtn->SetPos(pos, t, paf::ui::Widget::ANIM_MOVE,
						  0, 0.0f, NULL, NULL);
			}
			if (m_scrollView != NULL) {
				paf::math::v4 pos = m_scrollView->GetPos(0, NULL, zero);
				pos.set_y(pos.extract_y() + 188.0f);
				paf::Timer *posTimer = new paf::Timer();
				if (posTimer != NULL)
					posTimer->InitTimer(0.0f, 0, 0, -1, NULL);
				m_scrollView->SetPos(pos, posTimer, paf::ui::Widget::ANIM_MOVE,
						     0, 0.0f, NULL, NULL);

				paf::math::v4 sz = *m_scrollView->GetSize(0);
				sz.set_y(440.0f);
				paf::Timer *sizeTimer = new paf::Timer();
				if (sizeTimer != NULL)
					sizeTimer->InitTimer(0.0f, 0, 0, -1, NULL);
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
					t->InitTimer(0.0f, 0, 0, -1, NULL);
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
				t->InitTimer(0.0f, 0, 0, -1, NULL);
			m_scrollView->SetViewFocus(focus, t, true, true);
			break;
		}
		default:
			break;
		}
	}

	return 0;
}

void DataSendPage::OnClose()
{
	if (m_addrContainer != NULL)
		m_addrContainer->DeleteEventListener(0x00100008, this);

	if (m_pageWidget != NULL) {
		paf::ui::Box *cardBox =
			GCD_FIND_CHILD_CAST(m_pageWidget, kCardResizeBoxId, paf::ui::Box);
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
			GCD_FIND_CHILD_CAST(m_pageWidget, kScrollBoxId, paf::ui::Box);
		if (scrollBox != NULL)
			scrollBox->DeleteEventListener(0x00100004, this);
	}
}

void DataSendPage::UpdateRecipientUi()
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
				GCD_FIND_CHILD_CAST(chip, kAddrChipAvatarId, paf::ui::Plane);
			if (chipAvatar != NULL) {
				m_recipients[idx]->ApplyToWidgets(plugin, chipAvatar, NULL, NULL,
								  NULL);
				chipAvatar->Show(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Text *chipName =
				GCD_FIND_CHILD_CAST(chip, kAddrChipNameId, paf::ui::Text);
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
				GCD_FIND_CHILD_CAST(chip, kAddrChipAvatarId, paf::ui::Plane);
			if (chipAvatar != NULL)
				chipAvatar->Hide(0xff, NULL, NULL, 0.0f);

			paf::ui::Text *chipName =
				GCD_FIND_CHILD_CAST(chip, kAddrChipNameId, paf::ui::Text);
			if (chipName != NULL)
				chipName->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

void DataSendPage::ApplyActivateParam(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	UserItemListPayload *listPayload = static_cast<UserItemListPayload *>(param.Get());
	if (fromPageId == PAGE_ID_ADDRESS_LIST) {
		m_recipients = listPayload->m_items;
		if (m_textBox != NULL)
			m_textBox->SetString(GetApp()->GetSendState().m_body);
	} else if (fromPageId == PAGE_ID_NONE) {
		m_recipients = listPayload->m_items;
		if (m_textBox != NULL) {
			const char *comment = reinterpret_cast<const char *>(
				GetApp()->GetParam().dataParam->SendInfo.userMessage);
			paf::string utf8(comment != NULL ? comment : "");
			m_textBox->SetString(gcd_core::Utf8ToUtf16(utf8));
		}
	}
}

bool DataSendPage::InitWidgets()
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	const SceGameCustomDataDialogParam &param = GetApp()->GetParam();

	m_pageWidget = OpenPageDefault(GetPageResId());
	if (m_pageWidget == NULL)
		return false;

	paf::ui::Plane *root = GCD_FIND_CHILD_CAST(m_pageWidget, kRootPlaneId, paf::ui::Plane);
	if (root == NULL)
		return false;

	paf::Plugin::TemplateOpenParam bodyParam;
	plugin->TemplateOpen(root, paf::IDParam(kBodyTemplateId), bodyParam);

	m_scrollView = GCD_FIND_CHILD_CAST(root, kScrollViewId, paf::ui::ScrollView);
	if (m_scrollView != NULL) {
		paf::math::v4 clearColor(0.0f, 0.0f, 0.0f, 0.0f);
		m_scrollView->SetColor(clearColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}

	m_balloon = GCD_FIND_CHILD_CAST(root, kBalloonPlaneId, paf::ui::Plane);
	m_avatar = GCD_FIND_CHILD_CAST(root, kAvatarPlaneId, paf::ui::Plane);

	paf::ui::Box *scrollBox = GCD_FIND_CHILD_CAST(root, kScrollBoxId, paf::ui::Box);
	if (scrollBox != NULL)
		scrollBox->AddEventListener(0x00100004, this, true);

	if (m_avatar != NULL && m_balloon != NULL) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 avatarPos = m_avatar->GetPos(0, NULL, zero);
		paf::math::v4 balloonPos = m_balloon->GetPos(0, NULL, zero);
		paf::math::v4 balloonSize = *m_balloon->GetSize(0);
		balloonPos = paf::math::v4(0.0f, balloonPos.extract_y(),
					   balloonPos.extract_z(), balloonPos.extract_w());
		avatarPos = paf::math::v4(balloonSize.extract_x() + 14.0f, avatarPos.extract_y(),
					  avatarPos.extract_z(), avatarPos.extract_w());

		IntrusivePtr<UserItem> selfUser = GetApp()->GetDataMgr()->GetSelfUser();
		AttachUserAvatarBg(m_balloon, selfUser);

		paf::intrusive_ptr<paf::graph::Surface> tex =
			plugin->GetTexture(paf::IDParam(kTexBalloonSelf));
		m_balloon->SetTexture(tex);

		m_avatar->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		m_balloon->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	m_addrBtn = GCD_FIND_CHILD_CAST(root, kAddrBtnId, paf::ui::Button);
	if (m_addrBtn != NULL) {
		m_addrBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		paf::ui::AdjustParam adj = (m_addrBtn->m_adjust_param != NULL)
						   ? *m_addrBtn->m_adjust_param
						   : ScePafWidget_BE1CEA2E;
		adj.m_max_size = paf::math::v4(280.0f, adj.m_max_size.extract_y(),
					       adj.m_max_size.extract_z(), adj.m_max_size.extract_w());
		ScePafWidget_B1C23134(m_addrBtn, adj);
	}

	m_addrContainer = root->FindChild(paf::IDParam(kAddrContainerId), 0);
	if (m_addrContainer != NULL)
		m_addrContainer->AddEventListener(0x00100008, this, true);

	m_addrChipBox = root->FindChild(paf::IDParam(kAddrChipBoxId), 0);
	if (m_addrChipBox != NULL) {
		for (SceSize i = 0; i < kMaxVisibleChips; ++i) {
			paf::Plugin::TemplateOpenParam chipParam;
			plugin->TemplateOpen(m_addrChipBox, paf::IDParam(kAddrChipTemplateId),
					     chipParam);
			paf::ui::Box *chip =
				GCD_FIND_CHILD_CAST(m_addrChipBox, kAddrChipRootId, paf::ui::Box);
			m_addrChips[i] = chip;
			if (chip != NULL) {
				char nameBuf[32];
				sce_paf_snprintf(nameBuf, sizeof(nameBuf), "address%u",
						 static_cast<unsigned int>(i));
				{
					paf::IDParam chipId(nameBuf);
					chip->m_name.m_id = chipId.m_id;
					chip->m_name.m_idhash = chipId.m_idhash;
				}

				paf::ui::Button *chipBtn =
					GCD_FIND_CHILD_CAST(chip, kAddrChipBtnId, paf::ui::Button);
				if (chipBtn != NULL) {
					char btnBuf[32];
					sce_paf_snprintf(btnBuf, sizeof(btnBuf), "button%u",
							 static_cast<unsigned int>(i));
					paf::IDParam btnId(btnBuf);
					chipBtn->m_name.m_id = btnId.m_id;
					chipBtn->m_name.m_idhash = btnId.m_idhash;
				}
			}
		}
	}

	m_moreDots = root->FindChild(paf::IDParam(kMoreDotsId), 0);
	if (m_moreDots != NULL)
		m_moreDots->Hide(0xff, NULL, NULL, 0.0f);

	paf::ui::Box *cardHost = GCD_FIND_CHILD_CAST(root, kCardHostBoxId, paf::ui::Box);
	if (cardHost != NULL) {
		paf::Plugin::TemplateOpenParam cardParam;
		plugin->TemplateOpen(cardHost, paf::IDParam(kCardTemplateId), cardParam);

		paf::ui::Plane *cardBg = GCD_FIND_CHILD_CAST(cardHost, kCardBgPlaneId, paf::ui::Plane);
		if (cardBg != NULL) {
			m_defaultIconPlane =
				GCD_FIND_CHILD_CAST(cardBg, kDefaultIconPlaneId, paf::ui::Plane);

			m_appIcon = GCD_FIND_CHILD_CAST(cardBg, kAppIconHolderId,
							paf::ui::AppIconSimple);
			if (m_appIcon != NULL)
				m_appIcon->Hide(0xff, NULL, NULL, 0.0f);

			m_cardBox = GCD_FIND_CHILD_CAST(cardBg, kCardInnerBoxId, paf::ui::Box);

			m_titleNameText = GCD_FIND_CHILD_CAST(cardBg, kTitleNameTextId, paf::ui::Text);
			if (m_titleNameText != NULL) {
				m_titleNameText->SetString(
					gcd_core::Utf8ToUtf16(GetApp()->GetTitleNameStr()));
			}

			m_expireText = GCD_FIND_CHILD_CAST(cardBg, kExpireTextId, paf::ui::Text);
			UpdateSendExpireText(m_expireText);

			paf::ui::Box *platBox =
				GCD_FIND_CHILD_CAST(cardBg, kPlatformBoxId, paf::ui::Box);
			if (platBox != NULL) {
				bool hasPs4 = false;
				bool hasVita = false;
				const SceGameCustomDataDialogPlatformInfo &platInfo =
					param.dataParam->SendInfo.availablePlatform;
				for (SceUInt32 i = 0; i < platInfo.count; ++i) {
					const char *pn = reinterpret_cast<const char *>(
						platInfo.platformName[i]);
					if (sce_paf_strcmp(pn, "PS4") == 0)
						hasPs4 = true;
					else if (sce_paf_strcmp(pn, "PSVITA") == 0)
						hasVita = true;
				}
				if (!hasPs4) {
					paf::ui::Widget *ps4 =
						platBox->FindChild(paf::IDParam(kPs4BadgeId), 0);
					if (ps4 != NULL)
						ps4->DestroyWidget();
				}
				if (!hasVita) {
					paf::ui::Widget *vita =
						platBox->FindChild(paf::IDParam(kVitaBadgeId), 0);
					if (vita != NULL)
						vita->DestroyWidget();
				}
			}

			paf::ui::Button *previewBtn =
				GCD_FIND_CHILD_CAST(cardBg, kPreviewLaunchBtnId, paf::ui::Button);
			if (previewBtn != NULL)
				previewBtn->Disable(false);

			paf::ui::Box *resizeBox =
				GCD_FIND_CHILD_CAST(cardBg, kCardResizeBoxId, paf::ui::Box);
			if (resizeBox != NULL)
				resizeBox->AddEventListener(
					0x00100004, this, true);
		}
	}

	paf::ui::Text *dataNameText = GCD_FIND_CHILD_CAST(root, kDataNameTextId, paf::ui::Text);
	if (dataNameText != NULL) {
		const char *dn =
			reinterpret_cast<const char *>(param.dataParam->SendInfo.dataName);
		paf::string utf8(dn != NULL ? dn : "");
		dataNameText->SetString(gcd_core::Utf8ToUtf16(utf8));
	}

	paf::ui::Text *dataDescText = GCD_FIND_CHILD_CAST(root, kDataDescTextId, paf::ui::Text);
	if (dataDescText != NULL) {
		const char *dd =
			reinterpret_cast<const char *>(param.dataParam->SendInfo.dataDetail);
		paf::string utf8(dd != NULL ? dd : "");
		dataDescText->SetString(gcd_core::Utf8ToUtf16(utf8));
	}

	m_thumbPlane = GCD_FIND_CHILD_CAST(root, kThumbPlaneId, paf::ui::Plane);

	m_textBox = GCD_FIND_CHILD_CAST(root, kMessageTextBoxId, paf::ui::TextBox);
	if (m_textBox != NULL) {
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
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_POS_CHANGED, this,
					    true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_LEFT, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_RIGHT, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_REPLACED, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this, true);
		m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END, this, true);
	}

	paf::Plugin::TemplateOpenParam footerParam;
	plugin->TemplateOpen(root, paf::IDParam(kFooterTemplateId), footerParam);

	paf::ui::Plane *footer = GCD_FIND_CHILD_CAST(root, kFooterPlaneId, paf::ui::Plane);
	if (footer != NULL) {
		m_backBtn = GCD_FIND_CHILD_CAST(footer, kBackBtnId, paf::ui::PlaneButton);
		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
	}

	paf::Plugin::TemplateOpenParam sendBtnParam;
	plugin->TemplateOpen(root, paf::IDParam(kSendBtnTemplateId), sendBtnParam);

	m_sendBtn = GCD_FIND_CHILD_CAST(root, kSendBtnId, paf::ui::Button);
	if (m_sendBtn != NULL)
		m_sendBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);

	if (param.dataParam->SendInfo.thumbnail != NULL &&
	    param.dataParam->SendInfo.thumbnailSize != 0) {
		SceInt32 decodeErr = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf = DecodeSurfaceFromBuffer(
			param.dataParam->SendInfo.thumbnail,
			param.dataParam->SendInfo.thumbnailSize,
			plugin, &decodeErr, NULL, 0);
		if (m_thumbPlane != NULL)
			m_thumbPlane->SetTexture(surf);
	}

	return true;
}

SceInt32 DataSendPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	if (m_pageWidget == NULL && !InitWidgets())
		return 0;

	GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_TITLE_ICON);

	if (param.Get() != NULL)
		ApplyActivateParam(fromPageId, param);

	UpdateRecipientUi();

	if ((GetApp()->GetParam().dataParam->SendInfo.options &
	     SCE_GAME_CUSTOM_DATA_DIALOG_OPTION_ASSUME_SEND) != 0) {
		BeginSend();
	}

	return 1;
}

SceInt32 DataSendPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace gcd_dlg */
