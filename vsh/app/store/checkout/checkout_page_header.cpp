/*
 * SceStoreCheckoutPlugin: CheckoutWebView (wallet/billing header overlay) and
 * CheckoutLegalDialogHandler (0x8102DE88..0x81030C50, vtables 0x810A8648 & 0x810A8694).
 */
#include "checkout_page_base.h"

#include <std/new>
#include <std/string>
#include <common/transition.h>
#include <versatileparam/idparam.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_text.h>
#include "checkout_data.h"
#include "checkout_manager.h"
#include "checkout_page_controller.h"
#include "checkout_store_xml.h"

namespace {

typedef void (*CheckoutHeaderEventCallback)(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userData);

#define FIND_HEADER_CHILD(T, idHash) \
	((m_rootWidget->FindChild(paf::IDParam(idHash), 0) != NULL && \
	  m_rootWidget->FindChild(paf::IDParam(idHash), 0)->IsInherit(T::TypeName())) \
		 ? static_cast<T *>(m_rootWidget->FindChild(paf::IDParam(idHash), 0)) \
		 : NULL)

static inline __attribute__((always_inline)) void ShowButton(paf::ui::Button *btn,
							     float duration, float delay)
{
	if (duration > 0.0f || delay > 0.0f)
		btn->Show(0xFF, new paf::Timer(duration), NULL, delay);
	else
		btn->Show(0xFF, NULL, NULL, 0.0f);
}

class CheckoutLegalDialogHandler : public CheckoutLegalDialogCallbackBase {
public:
	CheckoutLegalDialogHandler(int32_t pageType, CheckoutManager *manager, int32_t dialogType)
		: m_pageType(pageType),
		  m_manager(manager),
		  m_dialogType(dialogType)
	{
	}

	virtual ~CheckoutLegalDialogHandler() {}
	virtual void OnAccept();

	int32_t m_pageType;		/* +0x04 */
	CheckoutManager *m_manager;	/* +0x08 */
	int32_t m_dialogType;		/* +0x0C */
};

void CheckoutLegalDialogHandler::OnAccept()
{
	if (m_dialogType == 4 && m_manager != NULL &&
	    m_manager->m_storeXmlParser->HasLegalText(6) && m_pageType == 0x405) {
		if (m_manager != NULL) {
			m_manager->m_pageController->PopToPage(m_pageType, -1, true);
			CheckoutLegalDialogHandler *next =
				new CheckoutLegalDialogHandler(m_pageType, m_manager, 5);
			m_manager->m_pageController->PushCustomDialog(
				5, (int32_t)(intptr_t)next);
		}
	} else {
		int32_t jobId = -1;
		switch (m_pageType) {
		case 0x403:
			jobId = 13;
			break;
		case 0x405:
			jobId = 15;
			break;
		default:
			return;
		}

		if (m_manager != NULL) {
			m_manager->m_pageController->CloseCurrentPageForward();
			CheckoutPageBase::OpenWaitDialog(
				paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
				false, NULL, true);
			m_manager->StartJob(jobId);
		}
	}
}

} /* anonymous namespace */

CheckoutWebView::CheckoutWebView(int32_t priority)
	: CheckoutPageBase(0x2ECDAE8Fu, priority)
{
	paf::ui::PlaneButton *closeBtn =
		FIND_HEADER_CHILD(paf::ui::PlaneButton, 0x5204364Eu);
	if (closeBtn != NULL) {
		paf::ui::EventCBListener *cb =
			new paf::ui::EventCBListener(
				static_cast<CheckoutHeaderEventCallback>(OnCloseClick), this);
		closeBtn->AddEventListener(0x10000008, cb, true);
	}

	paf::ui::Button *backBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0xA20371F2u);
	if (backBtn != NULL) {
		ScePafWidget_21125870(backBtn, 32);
		paf::ui::EventCBListener *cb =
			new paf::ui::EventCBListener(
				static_cast<CheckoutHeaderEventCallback>(OnBackClick), this);
		backBtn->AddEventListener(0x10000008, cb, true);
	}

	paf::ui::Button *nextBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0x74757C2Du);
	if (nextBtn != NULL) {
		paf::ui::EventCBListener *cb =
			new paf::ui::EventCBListener(
				static_cast<CheckoutHeaderEventCallback>(OnNextClick), this);
		nextBtn->AddEventListener(0x10000008, cb, true);
	}

	ScePafCommon_6CF3A3C8(0.0f, m_rootWidget,
			      static_cast<paf::common::transition::Type>(15), false, false);
}

CheckoutWebView::~CheckoutWebView()
{
	ScePafCommon_B48C9BDC(0.0f, m_rootWidget,
			      static_cast<paf::common::transition::Type>(15), false, false);
}

void CheckoutWebView::OnUpdate()
{
	paf::ui::Text *titleText =
		FIND_HEADER_CHILD(paf::ui::Text, 0xE0F4A49Eu);
	paf::ui::Button *backBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0xA20371F2u);
	paf::ui::Button *nextBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0x74757C2Du);

	if (titleText != NULL && backBtn != NULL && nextBtn != NULL) {
		switch (s_manager->m_pageController->GetCurrentPageType()) {
		case 0x400:
			SetWidgetTextByHash(titleText, 0xCB595412u, 0);
			SetWidgetTextByHash(nextBtn, 0x1EFC6CBEu, 0);
			break;
		case 0x401:
			if (GetDialogType() == 7)
				SetWidgetTextByHash(titleText, 0x6202DEDFu, 0);
			else
				SetWidgetTextByHash(titleText, 0xCB595412u, 0);
			SetWidgetTextByHash(nextBtn, 0x805BECA6u, 0);
			break;
		case 0x402:
			SetWidgetTextByHash(titleText, 0xCB595412u, 0);
			SetWidgetTextByHash(nextBtn, 0x1EFC6CBEu, 0);
			SetWidgetTextByHash(backBtn, 0xAA2C6D2Au, 0);
			break;
		case 0x403:
			SetWidgetTextByHash(titleText, 0xCB595412u, 0);
			SetWidgetTextByHash(nextBtn, 0x8B4347BFu, 0);
			SetWidgetTextByHash(backBtn, 0xAA2C6D2Au, 0);
			break;
		case 0x404:
			SetWidgetTextByHash(titleText, 0xCB595412u, 0);
			SetWidgetTextByHash(nextBtn, 0x1EFC6CBEu, 0);
			SetWidgetTextByHash(backBtn, 0xAA2C6D2Au, 0);
			break;
		case 0x405:
			SetWidgetTextByHash(titleText, 0xCB595412u, 0);
			SetWidgetTextByHash(nextBtn, 0x8B4347BFu, 0);
			SetWidgetTextByHash(backBtn, 0xAA2C6D2Au, 0);
			break;
		case 0x406:
			SetWidgetTextByHash(titleText, 0xBDC7DE0Bu, 0);
			SetWidgetTextByHash(nextBtn, 0x1D41314Fu, 0);
			SetWidgetTextByHash(backBtn, 0xADCD9ADFu, 0);
			break;
		default:
			break;
		}
	}
}

void CheckoutWebView::AnimateHeader(float duration, float delay)
{
	paf::ui::Button *backBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0xA20371F2u);
	paf::ui::Button *nextBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0x74757C2Du);

	if (backBtn != NULL && nextBtn != NULL) {
		switch (s_manager->m_pageController->GetCurrentPageType()) {
		case 0x400:
			backBtn->Hide(0xFF, NULL, NULL, 0.0f);
			ShowButton(nextBtn, duration, delay);
			break;
		case 0x401:
			backBtn->Hide(0xFF, NULL, NULL, 0.0f);
			ShowButton(nextBtn, duration, delay);
			nextBtn->SetFocus(NULL);
			break;
		case 0x402:
			ShowButton(backBtn, duration, delay);
			ShowButton(nextBtn, duration, delay);
			break;
		case 0x403:
			ShowButton(backBtn, duration, delay);
			backBtn->SetFocus(NULL);
			ShowButton(nextBtn, duration, delay);
			break;
		case 0x404:
			ShowButton(backBtn, duration, delay);
			ShowButton(nextBtn, duration, delay);
			break;
		case 0x405:
			ShowButton(backBtn, duration, delay);
			backBtn->SetFocus(NULL);
			ShowButton(nextBtn, duration, delay);
			break;
		case 0x406:
			ShowButton(backBtn, duration, delay);
			ShowButton(nextBtn, duration, delay);
			break;
		default:
			break;
		}
	}
}

void CheckoutWebView::HideButtons(float duration, float delay)
{
	paf::ui::Button *backBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0xA20371F2u);
	paf::ui::Button *nextBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0x74757C2Du);

	if (backBtn != NULL && nextBtn != NULL) {
		backBtn->Hide(duration, delay);
		nextBtn->Hide(duration, delay);
	}
}

void CheckoutWebView::OnPageActivate()
{
	paf::ui::Button *nextBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0x74757C2Du);
	if (nextBtn != NULL)
		nextBtn->Enable(false);
}

void CheckoutWebView::OnPageInactivate()
{
	paf::ui::Button *nextBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0x74757C2Du);
	if (nextBtn != NULL)
		nextBtn->Disable(false);
}

void CheckoutWebView::OnPageClose()
{
	paf::ui::Button *nextBtn =
		FIND_HEADER_CHILD(paf::ui::Button, 0x74757C2Du);
	if (nextBtn != NULL)
		nextBtn->SetFocus(NULL);
}

void CheckoutWebView::ShowHeader(bool flag)
{
	paf::ui::Plane *plane =
		FIND_HEADER_CHILD(paf::ui::Plane, 0x4821651Bu);
	if (plane != NULL) {
		paf::math::v4 pos(0.0f, -238.0f, 0.0f, 0.0f);
		plane->SetPos(pos);
		plane->SetMetaAlpha(1.0f);
		ScePafCommon_6CF3A3C8(0.0f, plane,
				      static_cast<paf::common::transition::Type>(8), false, flag);
	}
}

void CheckoutWebView::SetVisible(bool visible)
{
	paf::ui::Plane *plane =
		FIND_HEADER_CHILD(paf::ui::Plane, 0x4821651Bu);
	if (plane != NULL) {
		paf::math::v4 pos(0.0f, -238.0f, 0.0f, 0.0f);
		plane->SetPos(pos);
		plane->SetMetaAlpha(1.0f);
		ScePafCommon_B48C9BDC(0.0f, plane,
				      static_cast<paf::common::transition::Type>(8), false, visible);
	}
}

bool CheckoutWebView::NeedsLegalConfirm(int32_t pageType)
{
	switch (pageType) {
	case 0x403:
		if (s_manager->m_storeXmlParser->HasLegalText(5))
			return true;
		break;
	case 0x405:
		if (s_manager->m_storeXmlParser->HasLegalText(5) ||
		    s_manager->m_storeXmlParser->HasLegalText(6))
			return true;
		break;
	default:
		return false;
	}
	return false;
}

void CheckoutWebView::OnCloseButton()
{
	if (s_busyJobCount == 0) {
		OnPageActivate();
		HideButtons(0.0f, 0.0f);
		if (s_manager->m_pageController->GetCurrentPageType() == 0x401) {
			if (GetDialogType() == 6 || GetDialogType() == 7)
				Abort(0);
			else
				StartJob(3);
		} else {
			if (GetDialogType() == 6 || GetDialogType() == 7)
				NavigateToPage(1, 1);
			else
				NavigateToPage(0x100, 1);
		}
	}
}

void CheckoutWebView::OnBackButton()
{
	if (s_busyJobCount == 0) {
		OnPageActivate();
		HideButtons(0.0f, 0.0f);
		switch (s_manager->m_pageController->GetCurrentPageType()) {
		case 0x400:
		case 0x401:
			break;
		case 0x402:
			CheckoutDestroyDetailData();
			NavigateToPage(0, 1);
			break;
		case 0x403:
			NavigateToPage(0, 1);
			break;
		case 0x404:
			CheckoutDestroyLegalData();
			NavigateToPage(0x400, 1);
			break;
		case 0x405:
			NavigateToPage(0, 1);
			break;
		case 0x406:
			CheckoutDestroyPaymentData();
			NavigateToPage(0, 1);
			break;
		default:
			break;
		}
	}
}

void CheckoutWebView::OnNextButton()
{
	if (s_busyJobCount == 0) {
		OnPageActivate();
		HideButtons(0.0f, 0.0f);
		switch (s_manager->m_pageController->GetCurrentPageType()) {
		case 0x400:
			break;
		case 0x401:
			if (GetDialogType() == 6 || GetDialogType() == 7)
				Abort(0);
			else
				StartJob(3);
			break;
		case 0x402:
			OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL, true);
			StartJob(12);
			break;
		case 0x403:
			if (NeedsLegalConfirm(0x403)) {
				int32_t dlgType;
				if (s_manager->m_storeXmlParser->HasLegalText(5))
					dlgType = 4;
				else if (s_manager->m_storeXmlParser->HasLegalText(6))
					dlgType = 5;
				else
					break;
				CheckoutLegalDialogHandler *handler =
					new CheckoutLegalDialogHandler(0x403, s_manager, dlgType);
				s_manager->m_pageController->PushCustomDialog(
					dlgType, (int32_t)(intptr_t)handler);
			} else {
				OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL,
					       true);
				StartJob(13);
			}
			break;
		case 0x404:
			RequestPageAction(0x405);
			break;
		case 0x405:
			if (NeedsLegalConfirm(0x405)) {
				int32_t dlgType;
				if (s_manager->m_storeXmlParser->HasLegalText(5))
					dlgType = 4;
				else if (s_manager->m_storeXmlParser->HasLegalText(6))
					dlgType = 5;
				else
					break;
				CheckoutLegalDialogHandler *handler =
					new CheckoutLegalDialogHandler(0x405, s_manager, dlgType);
				s_manager->m_pageController->PushCustomDialog(
					dlgType, (int32_t)(intptr_t)handler);
			} else {
				OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL,
					       true);
				StartJob(15);
			}
			break;
		case 0x406:
			OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL, true);
			StartJob(17);
			break;
		default:
			break;
		}
	}
}

void CheckoutWebView::OnCloseClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutWebView *>(userData)->OnCloseButton();
}

void CheckoutWebView::OnBackClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutWebView *>(userData)->OnBackButton();
}

void CheckoutWebView::OnNextClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutWebView *>(userData)->OnNextButton();
}
