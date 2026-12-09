/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * PageBase (0x810207e8..0x81021e68), PopupPageBase (0x81016708..0x81016ab4),
 * DialogEvent (0x81020764..0x810207c0), and DialogCtrlBase (0x81021e68..0x81021ecc).
 */
#include <stddef.h>
#include <scetypes.h>
#include <wchar.h>
#include <kernel/processmgr.h>
#include <common/transition.h>
#include <timer/timer.h>
#include <activity_drawobj.h>
#include <msg_dialog_util.h>
#include "gcd_common.h"

namespace gcd_dlg {

/* --- DialogEvent --- */

DialogEvent::DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			 const IntrusivePtr<RefObj> &obj)
	: m_id(id),
	  m_pad(0),
	  m_valueA(valueA),
	  m_valueB(valueB),
	  m_obj(obj),
	  m_flags(0)
{
}

DialogEvent::~DialogEvent()
{
}

void DialogEvent::Cancel()
{
	m_flags |= 1u;
}

/* --- PageBase --- */

PageBase::PageBase()
	: m_pageWidget(NULL),
	  m_stateFlags(0),
	  m_busyShowWidget(NULL),
	  m_busyHideWidget(NULL),
	  m_powerTickElapsedMs(0),
	  m_busyTimerWidget(NULL)
{
}

PageBase::~PageBase()
{
}

int32_t PageBase::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;
	return 0;
}

void PageBase::Activate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	if (GetPageId() != fromPageId) {
		m_stateFlags |= 1u;
		if (m_pageWidget != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_pageWidget,
					      paf::common::transition::Type_SlideFromRight1,
					      false, false);
			m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
			m_pageWidget->SetMetaAlpha(1.0f);
		}
	}

	OnActivate(fromPageId, param);

	if (m_pageWidget != NULL) {
		paf::ui::PlaneButton *backBtn =
			GCD_FIND_CHILD_CAST(m_pageWidget, 0x7CEDD8B1u, paf::ui::PlaneButton);
		if (backBtn != NULL)
			ScePafWidget_EC6175D6(backBtn, 1);
	}
}

void PageBase::ShowBusyDelayWidgets()
{
	if (m_busyShowWidget != NULL) {
		paf::Timer *t = new paf::Timer(200.0f);
		m_busyShowWidget->Show(0xff, t, NULL, 0.0f);
	}
	if (m_busyHideWidget != NULL) {
		paf::Timer *t = new paf::Timer(200.0f);
		m_busyHideWidget->Hide(0xff, t, NULL, 0.0f);
	}
}

void PageBase::Deactivate(SceInt32 toPageId)
{
	m_stateFlags &= ~1u;
	if (GetPageId() != PAGE_ID_DATA_LIST &&
	    m_busyShowWidget != NULL && m_busyTimerWidget != NULL) {
		m_busyShowWidget->KillTimeoutEvent(
			static_cast<int32_t>(reinterpret_cast<uintptr_t>(m_busyTimerWidget)));
		m_busyTimerWidget = NULL;
	}

	if (m_pageWidget != NULL) {
		ScePafCommon_B48C9BDC(0.0f, m_pageWidget,
				      paf::common::transition::Type_SlideFromRight1,
				      false, false);
		m_pageWidget->SetTimeoutEvent(0, 300.0f, OnCloseAnimFinished, this);
	}

	OnDeactivate(toPageId);
}

void PageBase::SetExpiredDateText(paf::ui::Text *textWidget, IntrusivePtr<GcdItemEntry> entry)
{
	if (textWidget == NULL || entry.Get() == NULL)
		return;

	gcd_core::GcdItem *item = entry->GetItem();
	if (item == NULL)
		return;

	textWidget->SetString(paf::wstring(L""));
	if (entry->IsExpired()) {
		const wchar_t *str = GetApp()->GetPlugin()->GetString(paf::IDParam(0x7B505BD4u));
		textWidget->SetString(paf::wstring(str != NULL ? str : L""));
		return;
	}

	const gcd_core::GcdGameDataDetail *gd = item->GetGameDataDetail();
	if (gd != NULL) {
		SceUInt64 expTick = gd->GetExpiredDateTick();
		if (expTick != 0) {
			const wchar_t *fmtStr =
				GetApp()->GetPlugin()->GetString(paf::IDParam(0xE2C01FF5u));
			paf::wstring dateStr = FormatUtcDateTime(expTick, L"%x %X");
			paf::wstring formatted =
				MsgDialogFormat(fmtStr != NULL ? fmtStr : L"", dateStr.c_str());
			textWidget->SetString(formatted);
		}
	}
}

void PageBase::SwitchToErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId)
{
	GetApp()->SetResult(IntrusivePtr<GcdItemEntry>(), errorCode, 2, 1);

	ErrorOnlyPage *page = new ErrorOnlyPage(errorCode, msgResId);
	if (page == NULL) {
		GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
		return;
	}

	GetApp()->GetPageMgr()->AddPage(IntrusivePtr<PageBase>(page));
	GetApp()->GetEventMgr().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ERROR_ONLY);
}

void PageBase::HandleInitOrErrorEvent(IntrusivePtr<DialogEvent> ev, paf::ui::ButtonBase *btn)
{
	SceInt32 err = static_cast<SceInt32>(ev->m_valueA);
	if (err != 0) {
		GetApp()->GetTaskMgr()->CancelByMask(TASK_BIT_ALL);
		if (err == -1)
			err = kErrParentalControl;
		SwitchToErrorOnlyPage(err, 0xC51AA4A4u);
		return;
	}

	if (btn != NULL)
		btn->Enable(false);

	if (GetApp()->GetDataMgr()->IsDbCorrupt()) {
		const wchar_t *str = GetApp()->GetPlugin()->GetString(paf::IDParam(0x611188EBu));
		paf::wstring body(str != NULL ? str : L"");
		ErrorDialogCtrl *ctrl = new ErrorDialogCtrl(err, body, 0, 0);
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
	}
}

void PageBase::StopBusySpinner(paf::ui::Text *statusText, paf::ui::Widget *spinnerPlane,
			       paf::ui::Widget *refreshBtn)
{
	if (m_busyShowWidget != NULL) {
		paf::Timer *t = new paf::Timer(200.0f);
		m_busyShowWidget->Hide(0xff, t, NULL, 0.0f);
	}
	if (m_busyHideWidget != NULL) {
		paf::Timer *t = new paf::Timer(200.0f);
		m_busyHideWidget->Show(0xff, t, NULL, 0.0f);
	}
	if (statusText != NULL) {
		statusText->SetString(paf::wstring(L""));
		statusText->Hide(0xff, NULL, NULL, 0.0f);
	}
	if (spinnerPlane != NULL) {
		paf::math::v4 rot(0.0f, 0.0f, -3.14159265f, 0.0f);
		spinnerPlane->SetRot(rot, 0, NULL, paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
	}
	if (refreshBtn != NULL)
		refreshBtn->Show(0xff, NULL, NULL, 0.0f);

	if (m_busyShowWidget != NULL) {
		m_busyTimerWidget = m_busyShowWidget;
		m_busyShowWidget->SetTimeoutEvent(
			static_cast<int32_t>(reinterpret_cast<uintptr_t>(m_busyShowWidget)),
			1000.0f, OnBusyDelayTimer, this);
	}
}

void PageBase::HideBusyIfIdle(paf::ui::Widget *statusText, paf::ui::Widget *spinnerPlane,
			      paf::ui::Widget *refreshBtn)
{
	if ((m_stateFlags & 0xF0000u) == 0) {
		if (statusText != NULL)
			statusText->Show(0xff, NULL, NULL, 0.0f);
		if (spinnerPlane != NULL) {
			paf::math::v4 rot(0.0f, 0.0f, -3.14159265f, 0.0f);
			spinnerPlane->SetRot(rot, 0, NULL, paf::ui::Widget::ANIM_ROT, 0, 0.0f,
					     NULL, NULL);
		}
		if (refreshBtn != NULL)
			refreshBtn->Show(0xff, NULL, NULL, 0.0f);
	}
}

void PageBase::FinishBusySpinner(paf::ui::Text *statusText, paf::ui::Widget *spinnerPlane,
				 paf::ui::Widget *refreshBtn)
{
	if (m_busyHideWidget != NULL)
		m_busyHideWidget->Hide(0xff, NULL, NULL, 0.0f);
	if (statusText != NULL)
		statusText->SetString(FormatCurrentLocalDateTime());
	HideBusyIfIdle(statusText, spinnerPlane, refreshBtn);
}

void PageBase::StartBusySpinner(paf::ui::Widget *statusText, paf::ui::Widget *spinnerPlane,
				paf::ui::Widget *refreshBtn)
{
	if (statusText != NULL)
		statusText->Hide(0xff, NULL, NULL, 0.0f);
	if (refreshBtn != NULL) {
		refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
		refreshBtn->ReleaseFocus();
	}
	if (spinnerPlane != NULL) {
		paf::Timer *t = new paf::Timer(300.0f);
		paf::math::v4 rot(0.0f, 0.0f, -3.14159265f, 0.0f);
		spinnerPlane->SetRot(rot, 0, t, 0x10010006, 0, 0.0f, NULL, NULL);
	}
	if (m_busyShowWidget != NULL && m_busyTimerWidget != NULL) {
		m_busyShowWidget->KillTimeoutEvent(
			static_cast<int32_t>(reinterpret_cast<uintptr_t>(m_busyTimerWidget)));
		m_busyTimerWidget = NULL;
		ShowBusyDelayWidgets();
	}
}

void PageBase::FinishDialogWithError(SceInt32 errorCode)
{
	GetApp()->GetTaskMgr()->CancelByMask(TASK_BIT_ALL);
	GetApp()->SetResult(IntrusivePtr<GcdItemEntry>(), errorCode, 1, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
}

void PageBase::AdjustScrollContentHeight(paf::ui::Widget *child, float extraHeight)
{
	if (child == NULL || child->m_parent == NULL)
		return;

	paf::ui::Widget *parent = child->m_parent;
	paf::math::v4 childSize = *child->GetSize(0);
	paf::math::v4 parentSize = *parent->GetSize(0);
	parentSize.set_y(childSize.extract_y() + extraHeight);
	parent->SetSize(parentSize, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
}

void PageBase::AttachUserAvatarBg(paf::ui::Widget *widget, const IntrusivePtr<UserItem> &user)
{
	if (widget == NULL || user.Get() == NULL)
		return;

	paf::common::SharedPtr<paf::graph::DrawObj> obj(new ActivityDrawObj());
	widget->SwapDrawObj(obj, 0);

	ActivityDrawObj *drawObj = static_cast<ActivityDrawObj *>(widget->GetDrawObj(0));
	if (drawObj != NULL) {
		drawObj->SetMode(ACTIVITY_DRAW_MODE_COLOR_ONLY);
		drawObj->m_color = user->m_panelColor;
		drawObj->SetVariant(1);
	}
}

void PageBase::SetLaunchButtonEnabled(paf::ui::ButtonBase *btn, bool enable)
{
	if (btn == NULL)
		return;

	if (enable) {
		btn->Enable(false);
		paf::math::v4 bgColor(1.0f, 1.0f, 1.0f, 0.05f);
		btn->GetDrawObj(0)->SetColor(bgColor);
		paf::math::v4 lblColor(1.0f, 1.0f, 1.0f, 1.0f);
		btn->GetDrawObj(0x43)->SetColor(lblColor);
	} else {
		btn->Disable(false);
		paf::math::v4 bgColor(0.0f, 0.0f, 0.0f, 1.0f);
		btn->GetDrawObj(0)->SetColor(bgColor);
		paf::math::v4 lblColor(0.0f, 0.0f, 0.0f, 0.0f);
		btn->GetDrawObj(0x43)->SetColor(lblColor);
	}
}

void PageBase::StopPowerTickTimer()
{
	if (m_pageWidget == NULL)
		return;

	if (m_pageWidget->m_map_t_listener.find(paf::ui::Handler::CB_INTERVAL | 1) !=
	    m_pageWidget->m_map_t_listener.end()) {
		m_pageWidget->KillIntervalEvent(1);
	}
}

void PageBase::OnPowerTickTimer(SceInt32 type, paf::ui::Handler *self,
				paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	PageBase *page = static_cast<PageBase *>(userData);
	if (page == NULL)
		return;

	page->m_powerTickElapsedMs =
		static_cast<SceUInt32>(static_cast<float>(page->m_powerTickElapsedMs) + 5000.0f);
	if (static_cast<float>(page->m_powerTickElapsedMs) > 300000.0f)
		page->StopPowerTickTimer();
	else
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

void PageBase::StartPowerTickTimer()
{
	const SceGameCustomDataDialogParam &param = GetApp()->GetParam();
	if (param.dataParam == NULL)
		return;

	if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND) {
		if ((param.dataParam->SendInfo.options & 2) == 0)
			return;
	} else if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_RECV) {
		if ((param.dataParam->RecvInfo.options & 2) == 0)
			return;
	} else {
		return;
	}

	if (m_pageWidget == NULL)
		return;

	if (m_pageWidget->m_map_t_listener.find(paf::ui::Handler::CB_INTERVAL | 1) !=
	    m_pageWidget->m_map_t_listener.end()) {
		m_pageWidget->KillIntervalEvent(1);
	}

	m_powerTickElapsedMs = 0;
	m_pageWidget->SetIntervalEvent(1, 5000.0f, OnPowerTickTimer, this);
}

void PageBase::OnBusyDelayTimer(SceInt32 type, paf::ui::Handler *self,
				paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	PageBase *page = static_cast<PageBase *>(userData);
	if (page != NULL)
		page->ShowBusyDelayWidgets();
}

void PageBase::ClosePageWidget()
{
	if ((m_stateFlags & 2u) == 0 && m_pageWidget != NULL) {
		OnClose();
		paf::Plugin::PageCloseParam closeParam;
		GetApp()->GetPlugin()->PageClose(GetPageResId(), closeParam);
		m_pageWidget = NULL;
	}
}

void PageBase::OnCloseAnimFinished(SceInt32 type, paf::ui::Handler *self,
				   paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;

	PageBase *page = static_cast<PageBase *>(userData);
	if (page != NULL)
		page->ClosePageWidget();
}

/* --- PopupPageBase --- */

PopupPageBase::PopupPageBase()
	: m_popupAnchor(NULL),
	  m_selectedValue(0)
{
}

PopupPageBase::~PopupPageBase()
{
}

void PopupPageBase::StaticPopupSelect(int index, const ShellPopupListItem *item, void *ctx)
{
	(void)index;
	PopupPageBase *page = static_cast<PopupPageBase *>(ctx);
	if (page != NULL && item != NULL)
		page->m_selectedValue = item->value;
}

void PopupPageBase::StaticPopupClose(int result, void *ctx)
{
	PopupPageBase *page = static_cast<PopupPageBase *>(ctx);
	if (page != NULL)
		page->OnPopupResult(page->m_popupAnchor, result, page->m_selectedValue);
}

void PopupPageBase::OpenPopupList(paf::ui::Widget *anchor,
				  const paf::vector<ShellPopupListItem> &items,
				  SceInt32 popupMode, const wchar_t *title,
				  SceInt32 focusIndex, SceInt32 anchorOffsetY,
				  float anchorOffsetX)
{
	m_popupAnchor = anchor;
	m_selectedValue = 0;

	ShellPopupListParam param(0, GetApp()->GetPlugin());
	if (popupMode == 0) {
		param.type = 0;
		param.minSize[0] = 760.0f;
		param.minSize[1] = 440.0f;
		param.maxSize[0] = 760.0f;
		param.maxSize[1] = 440.0f;
		param.padding[0] = 0.0f;
		param.padding[1] = 0.0f;
		if (title != NULL)
			param.title = title;
	} else if (popupMode == 1) {
		param.type = 1;
		param.minSize[0] = 300.0f;
		param.maxSize[0] = 800.0f;
		param.padding[0] = 70.0f;
		param.padding[1] = 70.0f;
	} else {
		param.type = 3;
		param.checkMarkSide = 0;
		param.padding[0] = 20.0f;
		param.padding[1] = 20.0f;
		param.anchor = anchor;
		param.anchorOffset[0] = anchorOffsetX;
		param.anchorOffset[1] = static_cast<float>(anchorOffsetY);
		param.minSize[0] = 200.0f;
		param.maxSize[0] = 760.0f;
	}

	param.focus = focusIndex;
	param.items = items;
	param.SetSelectCallback(StaticPopupSelect, this);
	param.SetCloseCallback(StaticPopupClose, this);
	shellPopupListOpen(&param, 0, 0);
}

/* --- DialogCtrlBase --- */

DialogCtrlBase::DialogCtrlBase()
	: m_owner(NULL),
	  m_activeOwner(NULL)
{
}

DialogCtrlBase::~DialogCtrlBase()
{
}

SceInt32 DialogCtrlBase::Open(PageBase *owner)
{
	m_owner = owner;
	return OpenImpl(owner);
}

SceInt32 DialogCtrlBase::Close()
{
	m_owner = NULL;
	return CloseImpl();
}

} /* namespace gcd_dlg */
