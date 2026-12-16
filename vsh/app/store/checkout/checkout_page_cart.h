/*
 * SceStoreCheckoutPlugin: Cart / Confirm Purchase page
 * CheckoutPage100 (0x810167C0..0x810195E4, vtable 0x810A7EC4).
 */
#ifndef STORE_CHECKOUT_PAGE_CART_H
#define STORE_CHECKOUT_PAGE_CART_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <widget/w_scroll_view_base.h>
#include "checkout_page_base.h"

class CheckoutCartData;
class CheckoutManager;

void CheckoutProceedToPurchase(CheckoutManager *manager, paf::Plugin *plugin);

class CheckoutPage100 : public CheckoutPageBase {
public:
	CheckoutPage100();
	virtual ~CheckoutPage100();
	virtual int32_t GetPageType() { return 0x100; }
	virtual void OnUpdate();
	virtual void Close(float delay = -1.0f);
	virtual int32_t UnusedStub();
	virtual void OnBack();
	virtual void UpdateCartItems();
	virtual void OnAddFunds();
	virtual void OnConfirmPurchase();
	virtual void OnLegalLink();

	static int32_t LoadRatingImage(paf::ui::Widget *widget, const paf::string &url,
				       bool keepAspect);
	void UpdateScrollIndicator(paf::ui::ScrollView *scrollView);
	void OpenLegalDialog();
	bool NeedsLegalDialog();

	static void OnScrollEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void OnAddFundsClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnConfirmClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData);
	static void OnBackClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void OnLegalLinkClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
	static void OnAddFundsDeferred(void *userData);

	CheckoutCartData *m_cartData;				/* +0x20 */
	paf::vector<paf::ui::Widget *> m_iconWidgets;		/* +0x24 */
	paf::vector<paf::ui::Widget *> m_ratingIconWidgets;	/* +0x34 */
	paf::vector<paf::ui::Widget *> m_ratingDescWidgets[9];	/* +0x44..+0xD3 */
	paf::vector<paf::ui::Widget *> m_ratingTextWidgets;	/* +0xD4 */
	paf::vector<paf::ui::Widget *> m_titleWidgets;		/* +0xE4 */
	paf::vector<paf::ui::Widget *> m_subtitleWidgets;	/* +0xF4 */
	paf::vector<paf::ui::Widget *> m_priceWidgets;		/* +0x104 */
	paf::vector<paf::ui::Widget *> m_platformWidgets;	/* +0x114 */
	paf::ui::Widget *m_subtotalWidget;			/* +0x124 */
	paf::ui::Widget *m_taxWidget;				/* +0x128 */
	paf::ui::Widget *m_totalWidget;				/* +0x12C */
	paf::ui::Widget *m_discountWidget;			/* +0x130 */
	paf::ui::Widget *m_walletWidget;			/* +0x134 */
	paf::ui::Widget *m_requiredFundsWidget;			/* +0x138 */
};

typedef char CheckoutPage100SizeCheck[sizeof(CheckoutPage100) == 0x13C ? 1 : -1];

#endif
