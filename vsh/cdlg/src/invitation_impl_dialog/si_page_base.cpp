/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * PageBase, PopupPageBase, DialogCtrlBase, and SiInvitationEntry.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <common/transition.h>
#include <timer/timer.h>
#include <activity_drawobj.h>
#include <popup_list.h>
#include "si_common.h"

namespace si_dlg {

/* --- DialogCtrlBase --- */

DialogCtrlBase::DialogCtrlBase()
	: m_dialogId(-1)
{
}

DialogCtrlBase::~DialogCtrlBase()
{
	CloseAndClear();
}

bool DialogCtrlBase::IsMatchingType(SceInt32 type) const
{
	return (type == DIALOG_TYPE_NONE) || (type == GetDialogType());
}

SceInt32 DialogCtrlBase::OpenWithParam(const IntrusivePtr<DialogOpenPayload> &param)
{
	m_param = param;
	return Open(param);
}

void DialogCtrlBase::CloseAndClear()
{
	if (m_dialogId >= 0) {
		Close();
		m_dialogId = -1;
	}
	m_param.Reset(NULL);
}

/* --- SiInvitationEntry --- */

SiInvitationEntry::SiInvitationEntry(si_core::SiInvitation *inv, bool isDetail)
	: m_inv(inv),
	  m_isDetail(isDetail),
	  m_markedDeleted(false)
{
	if (inv != NULL && !inv->GetFromOnlineId().empty() &&
	    GetApp() != NULL && GetApp()->GetDataMgr() != NULL) {
		m_sender = GetApp()->GetDataMgr()->GetOrCreateUser(inv->GetFromOnlineId().c_str());
	}
}

SiInvitationEntry::~SiInvitationEntry()
{
}

bool SiInvitationEntry::IsExpired() const
{
	if (m_inv.Get() == NULL)
		return false;
	return m_inv->IsExpired();
}

bool SiInvitationEntry::IsVitaSupported() const
{
	if (m_inv.Get() == NULL)
		return true;
	const IntrusivePtr<si_core::SiSession> &sess = m_inv->GetSession();
	if (sess.Get() == NULL)
		return true;
	const paf::vector<paf::string> &plats = sess->GetAvailablePlatforms();
	if (plats.empty())
		return true;
	for (SceSize i = 0; i < plats.size(); ++i) {
		if (plats[i] == "PSVITA")
			return true;
	}
	return false;
}

/* --- PageBase --- */

PageBase::PageBase()
	: m_pageWidget(NULL),
	  m_busySpinner(NULL),
	  m_busyHideA(NULL),
	  m_busyHideB(NULL),
	  m_pageId(PAGE_ID_NONE),
	  m_active(false),
	  m_powerTickActive(false)
{
}

PageBase::~PageBase()
{
	StopPowerTickTimer();
	ClosePageWidget();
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

SceInt32 PageBase::Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
{
	(void)type;
	(void)self;
	(void)ev;
	return 0;
}

void PageBase::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	(void)ev;
}

void PageBase::Activate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	if (m_pageWidget == NULL && plugin != NULL) {
		paf::Plugin::PageOpenParam openParam;
		m_pageWidget = plugin->PageOpen(GetPageResourceId(), openParam);
	}

	if (m_pageWidget != NULL) {
		m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
		m_pageWidget->SetMetaAlpha(1.0f);
	}

	m_active = true;
	OnActivate(fromPageId, param);
}

void PageBase::Deactivate(SceInt32 toPageId)
{
	if (!m_active)
		return;
	m_active = false;
	StopPowerTickTimer();
	OnDeactivate(toPageId);
}

void PageBase::ClosePageWidget()
{
	if (m_pageWidget != NULL) {
		OnClosePage();
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (plugin != NULL) {
			paf::Plugin::PageCloseParam closeParam;
			plugin->PageClose(GetPageResourceId(), closeParam);
		}
		m_pageWidget = NULL;
	}
	m_busySpinner = NULL;
	m_busyHideA = NULL;
	m_busyHideB = NULL;
}

void PageBase::StartBusySpinner(paf::ui::Widget *spinner, paf::ui::Widget *hideA,
				paf::ui::Widget *hideB)
{
	m_busySpinner = spinner;
	m_busyHideA = hideA;
	m_busyHideB = hideB;

	if (m_busyHideA != NULL)
		m_busyHideA->Hide(0xff, NULL, NULL, 0.0f);
	if (m_busyHideB != NULL)
		m_busyHideB->Hide(0xff, NULL, NULL, 0.0f);
	if (m_busySpinner != NULL)
		m_busySpinner->Show(0xff, NULL, NULL, 0.0f);
}

void PageBase::ShowBusyDelayWidgets()
{
	if (m_busySpinner != NULL)
		m_busySpinner->Show(0xff, NULL, NULL, 0.0f);
	if (m_busyHideA != NULL)
		m_busyHideA->Hide(0xff, NULL, NULL, 0.0f);
	if (m_busyHideB != NULL)
		m_busyHideB->Hide(0xff, NULL, NULL, 0.0f);
}

void PageBase::HideRefreshSpinner(paf::ui::Widget *spinner, paf::ui::Widget *showA,
				  paf::ui::Widget *showB)
{
	if (spinner != NULL)
		spinner->Hide(0xff, NULL, NULL, 0.0f);
	if (showA != NULL)
		showA->Show(0xff, NULL, NULL, 0.0f);
	if (showB != NULL)
		showB->Show(0xff, NULL, NULL, 0.0f);
	m_busySpinner = NULL;
	m_busyHideA = NULL;
	m_busyHideB = NULL;
}

void PageBase::ShowErrorAndFinish(SceInt32 errorCode)
{
	IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
	pl->m_dialogType = DIALOG_TYPE_ERROR;
	pl->m_errorCode = errorCode;
	pl->m_okEventId = EV_ERROR_FINISH_OK;
	GetApp()->GetDialogMgr()->OpenDialog(pl);
}

void PageBase::ShowErrorDialog(SceInt32 errorCode, SceInt32 okEventId,
			       paf::ui::ButtonBase *focusBtn)
{
	(void)focusBtn;
	IntrusivePtr<DialogOpenPayload> pl(new DialogOpenPayload());
	pl->m_dialogType = DIALOG_TYPE_ERROR;
	pl->m_errorCode = errorCode;
	pl->m_okEventId = okEventId;
	GetApp()->GetDialogMgr()->OpenDialog(pl);
}

void PageBase::AttachUserAvatarBg(paf::ui::Widget *bgWidget, const IntrusivePtr<UserItem> &user)
{
	if (bgWidget == NULL || user.Get() == NULL)
		return;

	paf::common::SharedPtr<ActivityDrawObj> drawObj(new ActivityDrawObj());
	if (drawObj.get() != NULL) {
		drawObj->SetMode(0);
		drawObj->SetVariant(0);
		paf::intrusive_ptr<paf::graph::Surface> panel = user->GetPanelSurface();
		if (panel.get() != NULL) {
			drawObj->SetTexture(panel, 0);
		} else {
			SceUInt32 c = user->GetPanelColor();
			paf::math::v4 col(
				static_cast<float>(c & 0xFFu) / 255.0f,
				static_cast<float>((c >> 8) & 0xFFu) / 255.0f,
				static_cast<float>((c >> 16) & 0xFFu) / 255.0f,
				static_cast<float>((c >> 24) & 0xFFu) / 255.0f);
			drawObj->SetColor(col);
		}
		paf::common::SharedPtr<paf::graph::DrawObj> baseObj(drawObj);
		bgWidget->SwapDrawObj(baseObj, 0);
	}
}

void PageBase::AdjustScrollContentHeight(paf::ui::Widget *scrollBox, float extraPadding)
{
	if (scrollBox == NULL)
		return;
	paf::math::v4 curSz = *scrollBox->GetSize(0);
	float newH = curSz.extract_y() + extraPadding;
	if (newH < 0.0f)
		newH = 0.0f;
	curSz.set_y(newH);
	scrollBox->SetSize(curSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
}

void PageBase::OnPowerTickTimer(SceInt32 type, paf::ui::Handler *self,
				paf::ui::Event *ev, void *userData)
{
	(void)type;
	(void)self;
	(void)ev;
	PageBase *page = static_cast<PageBase *>(userData);
	if (page != NULL && page->m_powerTickActive)
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

void PageBase::StartPowerTickTimer()
{
	if (m_powerTickActive)
		return;
	m_powerTickActive = true;
	if (m_pageWidget != NULL) {
		m_pageWidget->AddEventListener(0x10000001,
			new paf::ui::EventCBListener(OnPowerTickTimer, this));
	}
}

void PageBase::StopPowerTickTimer()
{
	if (!m_powerTickActive)
		return;
	m_powerTickActive = false;
}

/* --- PopupPageBase --- */

PopupPageBase::PopupPageBase()
	: m_popupAnchor(NULL),
	  m_selectedValue(-1)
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
	if (page != NULL) {
		paf::ui::Widget *anchor = page->m_popupAnchor;
		SceInt32 val = page->m_selectedValue;
		page->m_popupAnchor = NULL;
		page->m_selectedValue = -1;
		page->OnPopupResult(anchor, result, val);
	}
}

void PopupPageBase::OpenPopupList(paf::ui::Widget *anchor,
				  const paf::vector<ShellPopupListItem> &items,
				  SceInt32 selectedIdx,
				  const wchar_t *headerText,
				  SceInt32 alignMode,
				  SceInt32 extraFlags,
				  float anchorOffsetX)
{
	(void)headerText;
	(void)alignMode;
	(void)extraFlags;
	(void)anchorOffsetX;

	if (anchor == NULL || items.empty())
		return;

	m_popupAnchor = anchor;
	m_selectedValue = -1;

	ShellPopupListParam cp(0, GetApp()->GetPlugin());
	cp.type = (alignMode == 0) ? 3 : alignMode;
	cp.anchor = anchor;
	cp.anchorOffset[0] = anchorOffsetX;
	cp.anchorOffset[1] = static_cast<float>(extraFlags);
	cp.minSize[0] = 200.0f;
	cp.maxSize[0] = 760.0f;
	cp.padding[0] = 20.0f;
	cp.padding[1] = 20.0f;
	if (headerText != NULL)
		cp.title = headerText;
	cp.focus = selectedIdx;
	cp.items = items;
	cp.SetSelectCallback(StaticPopupSelect, this);
	cp.SetCloseCallback(StaticPopupClose, this);
	shellPopupListOpen(&cp, 0, 0);
}

} /* namespace si_dlg */
