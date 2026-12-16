/*
 * SceStoreCheckoutPlugin: CheckoutConfirmDialogBase (0x8101D3CC..0x8101D990),
 * CheckoutBgPage (0x81016738..0x810167C0), and CheckoutPage201 (0x810164B4..0x81016738).
 */
#ifndef STORE_CHECKOUT_CONFIRM_DIALOG_BASE_H
#define STORE_CHECKOUT_CONFIRM_DIALOG_BASE_H

#include <stdint.h>
#include <std/string>
#include "checkout_page_base.h"

extern int32_t g_checkoutBackDisabled;
extern bool g_checkoutVoucherBgFade;

class CheckoutConfirmDialogBase : public CheckoutPageBase {
public:
	CheckoutConfirmDialogBase(bool openImmediately, uint32_t msgHash, uint32_t titleHash,
				  int32_t style);
	virtual ~CheckoutConfirmDialogBase();

	virtual void OnBack();
	virtual bool OpenDialog(int32_t style, paf::wstring msg, paf::wstring title);
	virtual int32_t GetDialogId() { return m_dialogId; }
	virtual void OnAccept() = 0;

protected:
	int32_t m_dialogId;		/* +0x20 */
	bool m_isClosing;		/* +0x24 */
	bool m_isDialogOpen;		/* +0x25 */
};

class CheckoutBgPage : public CheckoutPageBase {
public:
	CheckoutBgPage();
	virtual ~CheckoutBgPage() {}

	virtual int32_t GetPageType() { return 2; }
};

class CheckoutPage201 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage201();
	virtual ~CheckoutPage201() {}

	virtual int32_t GetPageType() { return 0x201; }
	virtual void OnBack();
	virtual void OnAccept();
};

#endif
