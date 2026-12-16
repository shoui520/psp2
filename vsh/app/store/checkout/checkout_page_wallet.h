/*
 * SceStoreCheckoutPlugin: Wallet & Funding pages
 * CheckoutPage204 (0x810195E4..0x81019850),
 * CheckoutPage405 (0x81019850..0x81019E20),
 * CheckoutPage404 (0x81019E20..0x8101A778),
 * CheckoutPage403 (0x8101A778..0x8101AAF4),
 * CheckoutPage401 (0x8101C83C..0x8101CB68),
 * CheckoutPage400 (0x8101CB68..0x8101D3CC).
 */
#ifndef STORE_CHECKOUT_PAGE_WALLET_H
#define STORE_CHECKOUT_PAGE_WALLET_H

#include <stdint.h>
#include "checkout_confirm_dialog_base.h"

struct CheckoutLegalData;
struct CheckoutDetailData;
struct CheckoutBillingData;

class CheckoutPage204 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage204();
	virtual ~CheckoutPage204() {}

	virtual int32_t GetPageType() { return 0x204; }
	virtual int32_t UnusedStub();
	virtual void OnAccept();
};

class CheckoutPage405 : public CheckoutPageBase {
public:
	CheckoutPage405();
	virtual ~CheckoutPage405() {}

	virtual int32_t GetPageType() { return 0x405; }
	virtual void OnUpdate();
	virtual void PageActivate();
	virtual void OnBack();
	virtual void OnLinkClick();

	static void OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);

private:
	CheckoutLegalData *m_legalData;		/* +0x20 */
};

class CheckoutPage404 : public CheckoutPageBase {
public:
	CheckoutPage404();
	virtual ~CheckoutPage404();

	virtual int32_t GetPageType() { return 0x404; }
	virtual void OnUpdate();
	virtual void PageActivate();
	virtual void OnBack();
	virtual void OnLinkClick();
	virtual void OpenAmountPopup();

	static void OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);
	static void OnAmountButtonEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData);
	static void OnAmountSelected(int index, void *userData);

private:
	CheckoutLegalData *m_legalData;		/* +0x20 */
};

class CheckoutPage403 : public CheckoutPageBase {
public:
	CheckoutPage403();
	virtual ~CheckoutPage403() {}

	virtual int32_t GetPageType() { return 0x403; }
	virtual void OnUpdate();
	virtual void PageActivate();
	virtual void OnBack();
	virtual void OnConfirm();
	virtual void OnLinkClick();

	static void OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);

private:
	CheckoutDetailData *m_detailData;	/* +0x20 */
};

class CheckoutPage402 : public CheckoutPageBase {
public:
	CheckoutPage402();
	virtual ~CheckoutPage402() {}

	virtual int32_t GetPageType() { return 0x402; }
	virtual void OnUpdate();
	virtual void PageActivate();
	virtual void OnBack();
	virtual void OnConfirm();
	virtual void OnLinkClick();
	virtual bool IsCodeComplete();

	static void OnBox1Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void OnBox2Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void OnBox3Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void OnBox1Enter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);
	static void OnBox2Enter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);
	static void OnBox3Enter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);
	static void OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);

private:
	CheckoutDetailData *m_detailData;	/* +0x20 */
};

class CheckoutPage401 : public CheckoutPageBase {
public:
	CheckoutPage401();
	virtual ~CheckoutPage401() {}

	virtual int32_t GetPageType() { return 0x401; }
	virtual void OnBack();
	virtual void OnLinkClick();

	static void OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);

private:
	CheckoutBillingData *m_billingData;	/* +0x20 */
};

class CheckoutPage400 : public CheckoutPageBase {
public:
	CheckoutPage400();
	virtual ~CheckoutPage400() {}

	virtual int32_t GetPageType() { return 0x400; }
	virtual void OnUpdate();
	virtual void PageActivate();
	virtual void OnBack();
	virtual void OnLinkClick();
	virtual void OnSelectMethod(int32_t method);

	static void OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);
	static void OnCreditCardEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnPrepaidCardEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
};

#endif
