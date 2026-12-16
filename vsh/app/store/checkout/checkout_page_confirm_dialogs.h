/*
 * SceStoreCheckoutPlugin: Confirmation dialog pages
 * CheckoutPage207 (0x81027DC4..0x8102809C, vtable 0x810A84C0),
 * CheckoutPage205 (0x8102809C..0x81028434, vtable 0x810A850C),
 * CheckoutPage203 (0x81028434..0x810287C4, vtable 0x810A8558),
 * CheckoutPage206 (0x810287C4..0x81028E80, vtable 0x810A85A4).
 */
#ifndef STORE_CHECKOUT_PAGE_CONFIRM_DIALOGS_H
#define STORE_CHECKOUT_PAGE_CONFIRM_DIALOGS_H

#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include "checkout_confirm_dialog_base.h"

class CheckoutCartData;

class CheckoutPage207 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage207();
	virtual ~CheckoutPage207() {}

	virtual int32_t GetPageType() { return 0x207; }
	virtual void OnAccept();
};

class CheckoutPage205 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage205();
	virtual ~CheckoutPage205() {}

	virtual int32_t GetPageType() { return 0x205; }
	virtual void OnBack();
	virtual void OnAccept();

private:
	CheckoutCartData *m_cartData;	/* +0x28 */
};

class CheckoutPage203 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage203();
	virtual ~CheckoutPage203() {}

	virtual int32_t GetPageType() { return 0x203; }
	virtual void OnBack();
	virtual void OnAccept();
};

class CheckoutPage206 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage206();
	virtual ~CheckoutPage206() {}

	virtual int32_t GetPageType() { return 0x206; }
	virtual void OnBack();
	virtual void OnAccept();

private:
	static void OnFbDialogFinished(int32_t result);
	static void OnFbPluginLoaded(paf::Plugin *plugin);
	static void OnFbPluginUnloaded(const char *name);

	CheckoutCartData *m_cartData;	/* +0x28 */
};

#endif
