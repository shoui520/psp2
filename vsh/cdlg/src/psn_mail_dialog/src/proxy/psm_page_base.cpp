/*
 * PageBase and PopupPageBase for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include <wchar.h>
#include <common/transition.h>
#include <timer/timer.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

/* --- PageBase --- */

PageBase::PageBase()
	: m_pageWidget(NULL),
	  m_stateFlags(0),
	  m_busyShowWidget(NULL),
	  m_busyHideWidget(NULL),
	  m_busyTimerId(0)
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

void PageBase::Activate(SceInt32 fromPageId, msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	if (GetPageId() != fromPageId) {
		m_stateFlags |= 1u;
		if (m_pageWidget != NULL) {
			ScePafCommon_6CF3A3C8(0.0f, m_pageWidget, paf::common::transition::Type_SlideFromRight1,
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
	if (GetPageId() != PAGE_ID_MESSAGE_LIST && m_busyShowWidget != NULL && m_busyTimerId != 0) {
		m_busyShowWidget->KillTimer(m_busyTimerId);
		m_busyTimerId = 0;
	}
	if (m_pageWidget != NULL) {
		ScePafCommon_B48C9BDC(0.0f, m_pageWidget, paf::common::transition::Type_SlideFromRight1,
				      false, false);
	}
	OnDeactivate(toPageId);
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

void PageBase::OnBusyDelayTimer(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData)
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
	if (spinnerPlane != NULL) {
		paf::Timer *t = new paf::Timer(300.0f);
		paf::math::v4 rot(0.0f, 0.0f, -3.14159265f, 0.0f);
		spinnerPlane->SetRot(rot, 0, t, 0x10010006, 0, 0.0f, NULL, NULL);
	}
	if (refreshBtn != NULL) {
		refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
		refreshBtn->ReleaseFocus();
	}
	if (statusPlane != NULL)
		statusPlane->Hide(0xff, NULL, NULL, 0.0f);

	if (m_busyShowWidget != NULL && m_busyTimerId != 0) {
		m_busyShowWidget->KillTimer(m_busyTimerId);
		m_busyTimerId = 0;
		ShowBusyDelayWidgets();
	}
}

void PageBase::StopBusySpinner(paf::ui::Widget *statusPlane, paf::ui::Widget *spinnerPlane,
			       paf::ui::Widget *refreshBtn)
{
	if (spinnerPlane != NULL) {
		paf::Timer *t = new paf::Timer(300.0f);
		paf::math::v4 rot(0.0f, 0.0f, 0.0f, 0.0f);
		spinnerPlane->SetRot(rot, 0, t, 0x10010006, 0, 0.0f, NULL, NULL);
	}
	if (refreshBtn != NULL) {
		paf::Timer *t = new paf::Timer(200.0f);
		refreshBtn->Show(0xff, t, NULL, 0.0f);
	}
	if (statusPlane != NULL) {
		m_busyShowWidget = statusPlane;
		m_busyHideWidget = spinnerPlane;
		if (m_busyTimerId != 0) {
			statusPlane->KillTimer(m_busyTimerId);
			m_busyTimerId = 0;
		}
		m_busyTimerId = statusPlane->SetTimeoutEvent(0xFEFE, 1000.0f, OnBusyDelayTimer, this);
	}
}

/* --- PopupPageBase --- */

PopupPageBase::PopupPageBase()
	: m_popupAnchor(NULL), m_selectedValue(0)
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

} /* namespace psm_proxy */
