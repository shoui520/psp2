/*
 * SceStoreCheckoutPlugin: CheckoutPage20A (custom legal dialog), CheckoutPage209,
 * CheckoutPage104 (password verify page), and CheckoutPage208
 * (0x8103CC68..0x8103EDCC).
 */
#ifndef STORE_CHECKOUT_PAGE_MISC_H
#define STORE_CHECKOUT_PAGE_MISC_H

#include <stdint.h>
#include <common/shared_ptr.h>
#include "checkout_confirm_dialog_base.h"
#include "checkout_manager.h"

class CheckoutPage20A : public CheckoutConfirmDialogBase {
public:
	CheckoutPage20A(int32_t dialogType, CheckoutLegalDialogCallbackBase *callback);
	virtual ~CheckoutPage20A();

	virtual int32_t GetPageType() { return 0x20A; }
	virtual void OnBack();
	virtual void OnAccept();

	void SetupDialog(int32_t dialogType);

	int32_t m_dialogType;						/* +0x28 */
	int32_t m_analyticsEventId;					/* +0x2C */
	paf::common::SharedPtr<CheckoutLegalDialogCallbackBase> m_callback;	/* +0x30 */
};

typedef char CheckoutPage20ASizeCheck[sizeof(CheckoutPage20A) == 0x38 ? 1 : -1];

class CheckoutPage209 : public CheckoutPageBase {
public:
	CheckoutPage209();
	virtual ~CheckoutPage209();

	virtual int32_t GetPageType() { return 0x209; }

	void OpenMessageDialog();
};

class CheckoutPage104 : public CheckoutPageBase {
public:
	CheckoutPage104();
	virtual ~CheckoutPage104();

	virtual int32_t GetPageType() { return 0x104; }
	virtual int32_t UnusedStub();
};

class CheckoutPage208 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage208();
	virtual ~CheckoutPage208() {}

	virtual int32_t GetPageType() { return 0x208; }
	virtual void OnAccept();
};

#endif
