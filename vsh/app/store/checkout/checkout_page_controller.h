/*
 * SceStoreCheckoutPlugin: CheckoutPageController ("CheckoutPageManager")
 * (0x81013A18..0x81014D58, vtable 0x810A7D94).
 */
#ifndef STORE_CHECKOUT_PAGE_CONTROLLER_H
#define STORE_CHECKOUT_PAGE_CONTROLLER_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <std/vector>
#include "checkout_page_base.h"

class CheckoutManager;

class CheckoutPageController {
public:
	CheckoutPageController(CheckoutManager *manager);
	virtual ~CheckoutPageController();

	void CloseSubPage();
	void CloseHeaderPage();
	void CloseBgPage();
	void CloseCurrentPage(int32_t direction);
	void ClearStack();

	void SendAnalyticsPageView(int32_t pageType);
	paf::string BuildChargeQuery();
	static paf::string BuildSkuQuery();
	int32_t GetPageEventId(int32_t pageType);
	void SendPageEvent(int32_t pageType);

	void OpenPage(int32_t *entry, int32_t direction, float delay);
	void PushPage(int32_t pageType);
	void PopToPage(int32_t targetPageType, int32_t abortReason, bool reopen);
	void UpdatePages();
	void EnqueueUpdate();
	void OpenSubPage();
	int32_t GetCurrentPageType();
	void PushCustomDialog(int32_t dialogType, int32_t dialogParam);
	void CloseCurrentPageForward();
	void OpenPaymentEntryPage();

	static void OnUpdateCallback(void *userData);

	CheckoutManager *m_manager;			/* +0x04 */
	CheckoutPageBase *m_currentPage;		/* +0x08 */
	CheckoutPageBase *m_overlayPrevPage;		/* +0x0C */
	CheckoutPageBase *m_bgPage;			/* +0x10 */
	CheckoutWebView *m_headerPage;			/* +0x14 */
	CheckoutPageBase *m_subPage;			/* +0x18 */
	paf::vector<int32_t *> m_pageStack;		/* +0x1C */
};

typedef char CheckoutPageControllerSizeCheck[sizeof(CheckoutPageController) == 0x2C ? 1 : -1];

#endif
