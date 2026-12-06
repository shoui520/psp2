/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * PageBase, PopupPageBase, GcdItemEntry, and DialogCtrlBase.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <common/transition.h>
#include <timer/timer.h>
#include <activity_drawobj.h>
#include "gcd_common.h"

namespace gcd_dlg {

static const SceInt32 kPowerTickTimerId = 0x02000001;
static const float kPowerTickIntervalMs = 5000.0f;
static const float kPowerTickMaxMs      = 300000.0f;
static const float kBusyDelayMs         = 3000.0f;
static const float kFadeAnimMs          = 200.0f;
static const float kSpinnerAnimMs       = 1000.0f;
static const float kPi                  = 3.14159265f;

/* --- PageBase --- */

PageBase::PageBase()
	: m_pageWidget(NULL),
	  m_stateFlags(0),
	  m_busyShowWidget(NULL),
	  m_busyHideWidget(NULL),
	  m_powerTickElapsedMs(0),
	  m_busyTimerId(0)
{
}

PageBase::~PageBase()
{
	StopPowerTickTimer();
}

void PageBase::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	(void)ev;
}

int32_t PageBase::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;
	return 0;
}

void PageBase::OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
{
	(void)fromPageId;
	(void)param;
}

void PageBase::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
}

void PageBase::OnClosePage()
{
}

void PageBase::Activate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
{
	if (GetPageId() != fromPageId) {
		m_stateFlags |= 1u;
		if (m_pageWidget == NULL && GetApp() != NULL && GetApp()->GetPlugin() != NULL) {
			paf::Plugin::PageOpenParam openParam;
			m_pageWidget = GetApp()->GetPlugin()->PageOpen(GetPageResourceId(), openParam);
		}
		if (m_pageWidget != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_pageWidget,
					      paf::common::transition::Type_SlideFromRight1,
					      false, false);
			m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
			m_pageWidget->SetMetaAlpha(1.0f);
		}
	}
	OnActivate(fromPageId, param);
}

void PageBase::Deactivate(SceInt32 toPageId)
{
	m_stateFlags &= ~1u;
	StopPowerTickTimer();
	if (m_busyShowWidget != NULL && m_busyTimerId != 0) {
		m_busyShowWidget->KillTimer(m_busyTimerId);
		m_busyTimerId = 0;
	}
	if (m_pageWidget != NULL) {
		ScePafCommon_B48C9BDC(0.0f, m_pageWidget,
				      paf::common::transition::Type_SlideFromRight1,
				      false, false);
	}
	OnDeactivate(toPageId);
}

void PageBase::ClosePageWidget()
{
	if ((m_stateFlags & 2u) == 0 && m_pageWidget != NULL) {
		OnClosePage();
		if (GetApp() != NULL && GetApp()->GetPlugin() != NULL) {
			paf::Plugin::PageCloseParam closeParam;
			GetApp()->GetPlugin()->PageClose(GetPageResourceId(), closeParam);
		}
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

void PageBase::ShowBusyDelayWidgets()
{
	if (m_busyShowWidget != NULL) {
		paf::Timer *t = new paf::Timer(kFadeAnimMs);
		m_busyShowWidget->Show(0xff, t, NULL, 0.0f);
	}
	if (m_busyHideWidget != NULL) {
		paf::Timer *t = new paf::Timer(kFadeAnimMs);
		m_busyHideWidget->Hide(0xff, t, NULL, 0.0f);
	}
}

void PageBase::OnBusyDelayTimer(SceInt32 type, paf::ui::Handler *self,
				paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	PageBase *page = static_cast<PageBase *>(userData);
	if (page != NULL) {
		page->m_busyTimerId = 0;
		page->ShowBusyDelayWidgets();
	}
}

void PageBase::StartBusySpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
				paf::ui::Widget *refreshBtn)
{
	if (statusPlane != NULL)
		statusPlane->Hide(0xff, NULL, NULL, 0.0f);
	if (refreshBtn != NULL) {
		refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
		refreshBtn->ReleaseFocus();
	}
	if (spinnerPlane != NULL) {
		paf::Timer *t = new paf::Timer(kSpinnerAnimMs);
		paf::math::v4 rot(0.0f, 0.0f, -kPi, 0.0f);
		spinnerPlane->SetRot(rot, 0, t, 0x10010006, 0, 0.0f, NULL, NULL);
	}
	if (m_busyShowWidget != NULL && m_busyTimerId != 0) {
		m_busyShowWidget->KillTimer(m_busyTimerId);
		m_busyTimerId = 0;
		ShowBusyDelayWidgets();
	}
}

void PageBase::StopBusySpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
			       paf::ui::Widget *refreshBtn)
{
	if (m_busyShowWidget != NULL) {
		paf::Timer *t = new paf::Timer(kFadeAnimMs);
		m_busyShowWidget->Show(0xff, t, NULL, 0.0f);
	}
	if (m_busyHideWidget != NULL) {
		paf::Timer *t = new paf::Timer(kFadeAnimMs);
		m_busyHideWidget->Hide(0xff, t, NULL, 0.0f);
	}
	if (statusPlane != NULL) {
		paf::ui::Text *txt = static_cast<paf::ui::Text *>(statusPlane);
		paf::wstring emptyStr;
		txt->SetString(emptyStr);
		statusPlane->Show(0xff, NULL, NULL, 0.0f);
	}
	if (spinnerPlane != NULL) {
		paf::math::v4 rot(0.0f, 0.0f, -kPi, 0.0f);
		spinnerPlane->SetRot(rot, 0, NULL, 0, 0, 0.0f, NULL, NULL);
	}
	if (refreshBtn != NULL)
		refreshBtn->Hide(0xff, NULL, NULL, 0.0f);

	if (m_busyShowWidget != NULL) {
		m_busyTimerId = m_busyShowWidget->SetTimeoutEvent(
			0x01000000 | (reinterpret_cast<uintptr_t>(m_busyShowWidget) & 0xFFFF),
			kBusyDelayMs, OnBusyDelayTimer, this);
	}
}

void PageBase::HideRefreshSpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
				  paf::ui::Widget *refreshBtn)
{
	if (m_busyHideWidget != NULL)
		m_busyHideWidget->Show(0xff, NULL, NULL, 0.0f);

	if (statusPlane != NULL) {
		paf::ui::Text *txt = static_cast<paf::ui::Text *>(statusPlane);
		paf::wstring nowStr = FormatCurrentDateTime();
		txt->SetString(nowStr);
	}

	if ((m_stateFlags & 0x000F0000u) == 0) {
		if (statusPlane != NULL)
			statusPlane->Hide(0xff, NULL, NULL, 0.0f);
		if (spinnerPlane != NULL) {
			paf::math::v4 rot(0.0f, 0.0f, -kPi, 0.0f);
			spinnerPlane->SetRot(rot, 0, NULL, 0, 0, 0.0f, NULL, NULL);
		}
		if (refreshBtn != NULL)
			refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
	}
}

void PageBase::ShowErrorAndFinish(SceInt32 errorCode)
{
	if (GetApp() == NULL)
		return;
	if (GetApp()->GetTaskMgr() != NULL)
		GetApp()->GetTaskMgr()->CancelTasks(-1);
	GetApp()->FinishWithError(errorCode, SCE_COMMON_DIALOG_RESULT_OK, false);
	GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_OK);
}

void PageBase::ShowErrorDialog(SceInt32 errorCode, SceInt32 okEventId,
			       paf::ui::ButtonBase *reEnableBtn)
{
	if (reEnableBtn != NULL)
		reEnableBtn->Enable(true);

	IntrusivePtr<DialogOpenPayload> payload(new DialogOpenPayload());
	payload->m_dialogType = DIALOG_TYPE_ERROR;
	payload->m_errorCode = errorCode;
	payload->m_okEventId = okEventId;
	payload->m_cancelEventId = okEventId;

	if (GetApp() != NULL && GetApp()->GetDialogMgr() != NULL)
		GetApp()->GetDialogMgr()->OpenDialog(payload);
}

void PageBase::AdjustScrollContentHeight(paf::ui::Widget *child, float extraHeight)
{
	if (child == NULL)
		return;
	paf::ui::Widget *parent = child->m_parent;
	if (parent == NULL)
		return;
	paf::math::v4 childSize = *child->GetSize(0);
	paf::math::v4 parentSize = *parent->GetSize(0);
	parentSize.set_y(childSize.extract_y() + extraHeight);
	parent->SetSize(parentSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
}

void PageBase::AttachUserAvatarBg(paf::ui::Widget *widget, const IntrusivePtr<UserItem> &user)
{
	if (widget == NULL || user.Get() == NULL)
		return;

	paf::common::SharedPtr<ActivityDrawObj> drawObj(new ActivityDrawObj());
	paf::common::SharedPtr<paf::graph::DrawObj> baseObj(drawObj);
	widget->SwapDrawObj(baseObj, 0);

	ActivityDrawObj *attached = static_cast<ActivityDrawObj *>(widget->GetDrawObj(0));
	if (attached != NULL) {
		attached->SetMode(ACTIVITY_DRAW_MODE_COLOR_ONLY);
		SceUInt32 c = user->GetPanelColor();
		paf::math::v4 col(
			static_cast<float>(c & 0xFFu) / 255.0f,
			static_cast<float>((c >> 8) & 0xFFu) / 255.0f,
			static_cast<float>((c >> 16) & 0xFFu) / 255.0f,
			static_cast<float>((c >> 24) & 0xFFu) / 255.0f);
		attached->SetColor(col);
		attached->SetVariant(1);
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
	page->m_powerTickElapsedMs += static_cast<SceUInt32>(kPowerTickIntervalMs);
	if (static_cast<float>(page->m_powerTickElapsedMs) > kPowerTickMaxMs)
		page->StopPowerTickTimer();
	else
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

void PageBase::StartPowerTickTimer()
{
	if (GetApp() == NULL || m_pageWidget == NULL)
		return;

	const SceGameCustomDataDialogParam &param = GetApp()->GetDialogParam();
	if (param.dataParam == NULL)
		return;

	bool suspendBlock = false;
	if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND ||
	    param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL) {
		suspendBlock = (param.dataParam->SendInfo.options &
				SCE_GAME_CUSTOM_DATA_DIALOG_OPTION_SUSPEND_BLOCK) != 0;
	} else if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_RECV) {
		suspendBlock = (param.dataParam->RecvInfo.options &
				SCE_GAME_CUSTOM_DATA_DIALOG_OPTION_SUSPEND_BLOCK) != 0;
	}

	if (!suspendBlock)
		return;

	StopPowerTickTimer();
	m_powerTickElapsedMs = 0;
	m_pageWidget->SetTimeoutEvent(kPowerTickTimerId, kPowerTickIntervalMs,
				      OnPowerTickTimer, this);
}

void PageBase::StopPowerTickTimer()
{
	if (m_pageWidget != NULL)
		m_pageWidget->KillTimer(kPowerTickTimerId);
}

/* --- PopupPageBase --- */

PopupPageBase::PopupPageBase()
	: m_popupAnchor(NULL), m_selectedValue(0)
{
}

PopupPageBase::~PopupPageBase()
{
}

void PopupPageBase::OnPopupResult(paf::ui::Widget *anchor, SceInt32 result, SceInt32 value)
{
	(void)anchor;
	(void)result;
	(void)value;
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

/* --- GcdItemEntry --- */

GcdItemEntry::GcdItemEntry(gcd_core::GcdItem *item, bool isDetail)
	: m_item(item),
	  m_isDetail(isDetail),
	  m_markedDeleted(false)
{
	if (item != NULL && GetApp() != NULL && GetApp()->GetDataMgr() != NULL) {
		const paf::string &fromId = item->GetFromOnlineId();
		if (!fromId.empty())
			m_sender = GetApp()->GetDataMgr()->GetOrCreateUser(fromId.c_str());
	}
}

GcdItemEntry::~GcdItemEntry()
{
}

bool GcdItemEntry::IsExpired() const
{
	if (m_item.Get() == NULL)
		return true;
	const gcd_core::GcdGameDataDetail &gd = m_item->GetGameDataDetail();
	if (gd.IsExpired())
		return true;
	SceInt64 expTick = gd.GetExpiredDateTick();
	if (expTick > 0) {
		SceInt64 nowTick = gcd_core::GetCurrentTickUs();
		if (nowTick > expTick)
			return true;
	}
	return false;
}

bool GcdItemEntry::IsVitaSupported() const
{
	if (m_item.Get() == NULL)
		return false;
	const paf::vector<paf::string> &platforms =
		m_item->GetGameDataDetail().GetAvailablePlatforms();
	if (platforms.empty())
		return true;
	for (SceSize i = 0; i < platforms.size(); ++i) {
		if (platforms[i] == SCE_GAME_CUSTOM_DATA_DIALOG_AVAILABLE_PLATFORM_PSVITA)
			return true;
	}
	return false;
}

/* --- DialogCtrlBase --- */

DialogCtrlBase::DialogCtrlBase()
	: m_handle(-1)
{
}

DialogCtrlBase::~DialogCtrlBase()
{
}

bool DialogCtrlBase::IsMatchingType(SceInt32 type) const
{
	if (type == DIALOG_TYPE_ANY_A || type == DIALOG_TYPE_ANY_B)
		return true;
	return GetDialogType() == type;
}

SceInt32 DialogCtrlBase::OpenWithParam(const IntrusivePtr<DialogOpenPayload> &param)
{
	m_param = param;
	return Open(param);
}

void DialogCtrlBase::CloseAndClear()
{
	Close();
	m_param.Reset(NULL);
}

} /* namespace gcd_dlg */
