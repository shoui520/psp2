/*
 * SceStoreCheckoutPlugin: CheckoutPageController ("CheckoutPageManager")
 * (0x81013A18..0x81014D58, vtable 0x810A7D94).
 */
#include "checkout_page_controller.h"

#include <std/new>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include "checkout_analytics.h"
#include "checkout_confirm_dialog_base.h"
#include "checkout_page_cart.h"
#include "checkout_page_wallet.h"
#include "checkout_page_download.h"
#include "checkout_page_subpages.h"
#include "checkout_page_confirm_dialogs.h"
#include "checkout_page_payment_info.h"
#include "checkout_page_misc.h"
#include "checkout_data.h"
#include "checkout_job_manager.h"
#include "checkout_manager.h"
#include "checkout_util.h"

CheckoutPageController::CheckoutPageController(CheckoutManager *manager)
	: m_manager(manager),
	  m_currentPage(NULL),
	  m_overlayPrevPage(NULL),
	  m_bgPage(NULL),
	  m_headerPage(NULL),
	  m_subPage(NULL),
	  m_pageStack()
{
}

void CheckoutPageController::CloseSubPage()
{
	if (m_subPage != NULL) {
		m_subPage->PopTransition(NULL, paf::common::transition::Type_SlideFromBottom4,
					 false, 0.0f);
		m_subPage->Close(-1.0f);
		m_subPage = NULL;
	}
}

void CheckoutPageController::CloseHeaderPage()
{
	if (m_headerPage != NULL) {
		m_headerPage->Close(-1.0f);
		m_headerPage = NULL;
	}
}

void CheckoutPageController::CloseBgPage()
{
	if (m_bgPage != NULL) {
		m_bgPage->Close(-1.0f);
		m_bgPage = NULL;
	}
}

void CheckoutPageController::CloseCurrentPage(int32_t direction)
{
	if (m_overlayPrevPage != NULL) {
		m_overlayPrevPage->Close(-1.0f);
		m_overlayPrevPage = NULL;
	}

	if (m_currentPage != NULL) {
		float delay = -1.0f;
		if (m_currentPage->GetPageType() == 0x100)
			delay = m_currentPage->HideDialogTransition(
				NULL, paf::common::transition::Type_Popup1, false, 0.0f);

		if (m_currentPage->GetPageType() == 0x102)
			delay = m_currentPage->PopTransition(
				NULL, paf::common::transition::Type_SlideFromBottom4, false, 0.0f);

		if ((m_currentPage->GetPageType() & 0x400) != 0) {
			paf::common::transition::Type trans =
				(direction > 0) ? paf::common::transition::Type_SlideFromLeft1
						: paf::common::transition::Type_SlideFromRight2;
			int32_t nonRootCount = 0;
			int32_t page400Count = 0;
			for (paf::vector<int32_t *>::iterator it = m_pageStack.begin();
			     it != m_pageStack.end(); ++it) {
				int32_t type = **it;
				if ((type & 0x400) != 0) {
					++page400Count;
					if (type != 0x400)
						++nonRootCount;
				}
			}

			if (direction == 0 || page400Count == 0) {
				delay = m_currentPage->PopTransition(
					NULL, paf::common::transition::Type_SlideFromBottom4,
					false, 0.0f);
				if (m_headerPage != NULL) {
					m_headerPage->Close(delay);
					m_headerPage = NULL;
				}
			} else if (direction < 0 && page400Count > 0 && nonRootCount == 0) {
				if (m_headerPage != NULL)
					m_headerPage->SetVisible(false);
			} else {
				delay = m_currentPage->PopTransition(NULL, trans, false, 0.0f);
			}
		}

		if ((m_currentPage->GetPageType() & 0x200) != 0)
			delay = m_currentPage->PopTransition(
				NULL, paf::common::transition::Type_Popup1, false, 0.0f);

		m_currentPage->Close(delay);
		m_currentPage = NULL;
	}

	if (m_bgPage != NULL)
		m_bgPage->PageActivate();
}

void CheckoutPageController::ClearStack()
{
	CloseCurrentPage(0);
	for (paf::vector<int32_t *>::iterator it = m_pageStack.begin();
	     it != m_pageStack.end(); ++it) {
		delete *it;
	}
	m_pageStack.clear();
}

CheckoutPageController::~CheckoutPageController()
{
	ClearStack();
	CloseBgPage();
	CloseHeaderPage();
	CloseSubPage();
}

void CheckoutPageController::SendAnalyticsPageView(int32_t pageType)
{
	int32_t eventType;
	switch (pageType) {
	case 0x400:
		eventType = 8;
		break;
	case 0x401:
		eventType = 13;
		break;
	case 0x402:
		eventType = 9;
		break;
	case 0x403:
		eventType = 10;
		break;
	case 0x404:
		eventType = 11;
		break;
	case 0x405:
		eventType = 12;
		break;
	case 0x406:
		eventType = 14;
		break;
	default:
		return;
	}

	paf::common::SharedPtr<paf::job::JobItem> ev(
		new CheckoutAnalyticsJob(eventType, 0));
	CheckoutAnalyticsManager::GetInstance()->PostJob(ev);
}

paf::string CheckoutPageController::BuildChargeQuery()
{
	paf::string query("");
	CheckoutBillingData *billing = CheckoutGetBillingData();
	query = "&charge=";
	query += CheckoutIntToString((int)billing->flags).c_str();
	query += "&value=";
	query += CheckoutIntToString((int)billing->state).c_str();
	query += "&offset=";
	query += CheckoutIntToString((int)g_checkoutCurrencyDecimals).c_str();
	query += "&method=";
	query += (billing->resultCode != 0) ? "voucher" : "cc";
	return query;
}

paf::string CheckoutPageController::BuildSkuQuery()
{
	paf::string query("");
	for (uint32_t i = 0; i < g_checkoutSkuIdCount; ++i) {
		if (i == 0)
			query = "&skuid=";
		else
			query += ",";
		query += g_checkoutSkuIdList[i];
	}
	return query;
}

int32_t CheckoutPageController::GetPageEventId(int32_t pageType)
{
	int32_t eventId = -1;
	switch (pageType) {
	case 0x100:
		eventId = 20301;
		break;
	case 0x101:
		eventId = (g_checkoutDialogType == 5) ? 20903 : 20303;
		break;
	case 0x102:
		eventId = 20901;
		break;
	case 0x203:
		eventId = 20305;
		break;
	case 0x400:
		eventId = 20401;
		break;
	case 0x401:
		eventId = 20402;
		break;
	case 0x402:
		eventId = (g_checkoutDialogType == 7) ? 20701 : 20601;
		break;
	case 0x403:
		eventId = 20604;
		break;
	case 0x404:
		eventId = 20501;
		break;
	case 0x405:
		eventId = 20502;
		break;
	case 0x406:
		eventId = 21601;
		break;
	default:
		break;
	}
	return eventId;
}

void CheckoutPageController::SendPageEvent(int32_t pageType)
{
	int32_t eventId = GetPageEventId(pageType);
	paf::string query("");
	switch (pageType) {
	case 0x101:
		query = BuildSkuQuery();
		break;
	case 0x401:
		query = BuildChargeQuery();
		break;
	case 0x203:
	case 0x400:
	case 0x403:
	case 0x404:
	case 0x405:
		eventId = -1;
		break;
	case 0x402:
	case 0x406:
		break;
	default:
		break;
	}
	if (eventId > 0)
		m_manager->m_eventJobManager->SendEvent(eventId, query.c_str());
}

void CheckoutPageController::OpenPage(int32_t *entry, int32_t direction, float delay)
{
	SendPageEvent(*entry);
	switch (*entry) {
	case 0x100:
		m_currentPage = new CheckoutPage100();
		break;
	case 0x101:
		m_currentPage = new CheckoutPage101();
		break;
	case 0x102:
		m_currentPage = new CheckoutPage102();
		break;
	case 0x104:
		m_currentPage = new CheckoutPage104();
		break;
	case 0x200:
		m_currentPage = new CheckoutPage200();
		break;
	case 0x201:
		m_currentPage = new CheckoutPage201();
		break;
	case 0x202:
		m_currentPage = new CheckoutPage202();
		break;
	case 0x203:
		m_currentPage = new CheckoutPage203();
		break;
	case 0x204:
		m_currentPage = new CheckoutPage204();
		break;
	case 0x205:
		m_currentPage = new CheckoutPage205();
		break;
	case 0x206:
		m_currentPage = new CheckoutPage206();
		break;
	case 0x207:
		m_currentPage = new CheckoutPage207();
		break;
	case 0x208:
		m_currentPage = new CheckoutPage208();
		break;
	case 0x209:
		m_currentPage = new CheckoutPage209();
		break;
	case 0x400:
		m_currentPage = new CheckoutPage400();
		break;
	case 0x401:
		m_currentPage = new CheckoutPage401();
		break;
	case 0x402:
		m_currentPage = new CheckoutPage402();
		break;
	case 0x403:
		m_currentPage = new CheckoutPage403();
		break;
	case 0x404:
		m_currentPage = new CheckoutPage404();
		break;
	case 0x405:
		m_currentPage = new CheckoutPage405();
		break;
	case 0x406:
		m_currentPage = new CheckoutPage406();
		break;
	default:
		break;
	}

	if (m_currentPage != NULL) {
		if ((m_currentPage->GetPageType() & 0x100) != 0) {
			if (*entry == 0x100 || *entry == 0x101) {
				CloseBgPage();
			} else {
				if (m_bgPage == NULL)
					m_bgPage = new CheckoutBgPage();
				if (m_currentPage != NULL)
					m_currentPage->PageActivate();
				else if (m_bgPage != NULL)
					m_bgPage->PageActivate();
			}
		}

		if ((m_currentPage->GetPageType() & 0x400) != 0) {
			if (m_bgPage == NULL)
				m_bgPage = new CheckoutBgPage();
			if (m_currentPage != NULL)
				m_currentPage->PageActivate();
			else if (m_bgPage != NULL)
				m_bgPage->PageActivate();
		} else if (m_headerPage != NULL && m_currentPage->GetPageType() == 0x200) {
			if (m_bgPage == NULL)
				m_bgPage = new CheckoutBgPage();
			if (m_currentPage != NULL)
				m_currentPage->PageActivate();
			else if (m_bgPage != NULL)
				m_bgPage->PageActivate();
		} else {
			CloseBgPage();
		}

		if (m_currentPage->GetPageType() == 0x100)
			m_currentPage->ShowDialogTransition(
				NULL, paf::common::transition::Type_Popup1, false, delay);

		if (m_currentPage->GetPageType() == 0x102)
			m_currentPage->PushTransition(
				NULL, paf::common::transition::Type_SlideFromBottom4, false, delay);

		if ((m_currentPage->GetPageType() & 0x400) != 0) {
			paf::common::transition::Type trans =
				(direction > 0) ? paf::common::transition::Type_SlideFromRight2
						: paf::common::transition::Type_SlideFromLeft1;
			int32_t nonRootCount = 0;
			int32_t page400Count = 0;
			for (paf::vector<int32_t *>::iterator it = m_pageStack.begin();
			     it != m_pageStack.end(); ++it) {
				int32_t type = **it;
				if ((type & 0x400) != 0) {
					++page400Count;
					if (type != 0x400)
						++nonRootCount;
				}
			}

			bool animateHeader = true;
			if (direction == 1 && page400Count == 1) {
				CloseHeaderPage();
				m_headerPage = new CheckoutWebView(
					CheckoutPageBase::s_plugin->m_draw_priority - 1);
				trans = paf::common::transition::Type_SlideFromBottom4;
				animateHeader = false;
			} else if (direction == 1 && page400Count > 1 && nonRootCount == 1) {
				if (m_headerPage != NULL)
					m_headerPage->ShowHeader(false);
				animateHeader = false;
			}

			float d = m_currentPage->PushTransition(NULL, trans, false, delay);
			m_headerPage->OnUpdate();
			if (animateHeader)
				m_headerPage->AnimateHeader(200.0f, d);
			else
				m_headerPage->AnimateHeader(0.0f, 0.0f);
		}

		if ((m_currentPage->GetPageType() & 0x200) != 0)
			m_currentPage->PushTransition(
				NULL, paf::common::transition::Type_Popup1, false, delay);
	}

	if (m_currentPage != NULL)
		m_currentPage->PageActivate();
	else if (m_bgPage != NULL)
		m_bgPage->PageActivate();

	SendAnalyticsPageView(*entry);
}

void CheckoutPageController::PushPage(int32_t pageType)
{
	float delay = 400.0f;
	int32_t direction = 1;
	if ((pageType & 0x200) != 0) {
		direction = 0;
		delay = 200.0f;
	} else if ((pageType & 0x400) != 0) {
		delay = 200.0f;
	}

	int32_t *entry = new int32_t;
	if (entry != NULL) {
		*entry = pageType;
		m_pageStack.push_back(entry);
		CloseCurrentPage(1);
		OpenPage(entry, direction, delay);
	}
}

void CheckoutPageController::PopToPage(int32_t targetPageType, int32_t abortReason, bool reopen)
{
	float delay = 400.0f;
	int32_t *nextEntry = NULL;
	int32_t direction = -1;

	if (!m_pageStack.empty()) {
		int32_t *top = m_pageStack.back();
		if (targetPageType == *top)
			return;
		if ((*top & 0x200) != 0) {
			delay = 200.0f;
			direction = 0;
		}
		delete top;
		m_pageStack.pop_back();

		while (!m_pageStack.empty()) {
			nextEntry = m_pageStack.back();
			if (targetPageType == 0 || targetPageType == *nextEntry)
				break;
			delete nextEntry;
			nextEntry = NULL;
			m_pageStack.pop_back();
		}
	}

	CloseCurrentPage(direction);

	if (!m_pageStack.empty()) {
		if (reopen && nextEntry != NULL)
			OpenPage(nextEntry, direction, delay);
	} else if (abortReason != -1) {
		m_manager->Abort(abortReason, false);
	}
}

void CheckoutPageController::UpdatePages()
{
	if (m_subPage != NULL)
		m_subPage->OnUpdate();
	if (m_currentPage != NULL)
		m_currentPage->OnUpdate();
}

void CheckoutPageController::EnqueueUpdate()
{
	paf::thread::CallQueue::main_thread_callqueue.Enqueue("CheckoutPageManager",
							      OnUpdateCallback, this);
}

void CheckoutPageController::OpenSubPage()
{
	CloseSubPage();
	m_subPage = new CheckoutLegalSubPage(CheckoutPageBase::s_plugin->m_draw_priority - 2);
	if (m_subPage != NULL)
		m_subPage->PushTransition(NULL, paf::common::transition::Type_SlideFromBottom4,
					  false, 0.0f);
	if (m_currentPage != NULL)
		m_currentPage->PageActivate();
	else if (m_bgPage != NULL)
		m_bgPage->PageActivate();
}

int32_t CheckoutPageController::GetCurrentPageType()
{
	if (m_currentPage != NULL)
		return m_currentPage->GetPageType();
	return 0;
}

void CheckoutPageController::PushCustomDialog(int32_t dialogType, int32_t dialogParam)
{
	int32_t *entry = new int32_t;
	if (entry != NULL) {
		*entry = 0x20A;
		m_pageStack.push_back(entry);
		int32_t curType = 0;
		if (m_currentPage != NULL)
			curType = m_currentPage->GetPageType();
		if ((curType & 0x400) != 0)
			m_overlayPrevPage = m_currentPage;
		else
			CloseCurrentPage(1);
	}

	m_currentPage = new CheckoutPage20A(
		dialogType, reinterpret_cast<CheckoutLegalDialogCallbackBase *>(dialogParam));
	m_currentPage->PushTransition(NULL, paf::common::transition::Type_Popup1, false, 0.0f);
}

void CheckoutPageController::CloseCurrentPageForward()
{
	CloseCurrentPage(1);
}

void CheckoutPageController::OpenPaymentEntryPage()
{
	CheckoutCartData *cart = CheckoutGetCartData();
	if (cart != NULL)
		cart->m_hasTax = false;

	if ((g_checkoutPaymentMethodFlags & 1) == 0 && (g_checkoutPaymentMethodFlags & 2) != 0)
		PushPage(0x402);
	else
		PushPage(0x400);
}

void CheckoutPageController::OnUpdateCallback(void *userData)
{
	CheckoutPageController *self = static_cast<CheckoutPageController *>(userData);
	if (self != NULL) {
		if (self->m_subPage != NULL)
			self->m_subPage->OnUpdate();
		if (self->m_currentPage != NULL)
			self->m_currentPage->OnUpdate();
	}
}
