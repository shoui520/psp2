/*
 * SceStoreCheckoutPlugin: CheckoutPage406 (payment & billing address entry page)
 * (0x81028E80..0x8102DE88, vtable 0x810A85F0).
 */
#ifndef STORE_CHECKOUT_PAGE_PAYMENT_INFO_H
#define STORE_CHECKOUT_PAGE_PAYMENT_INFO_H

#include <stdint.h>
#include <std/vector>
#include <widget/core/widget.h>
#include "checkout_data.h"
#include "checkout_page_base.h"

typedef void (*CheckoutEventCallback)(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

struct CheckoutAddressFieldConfig {
	int32_t fieldType;			/* +0x00 */
	int32_t widgetSlot;			/* +0x04 */
	int32_t inputKind;			/* +0x08 (0=static, 1=textbox, 2=popup) */
	int32_t imeType;			/* +0x0C */
	int32_t maxLen;				/* +0x10 */
	uint32_t labelHash;			/* +0x14 */
	CheckoutEventCallback callback;		/* +0x18 */
};

class CheckoutPage406 : public CheckoutPageBase {
public:
	CheckoutPage406();
	virtual ~CheckoutPage406();

	virtual int32_t GetPageType() { return 0x406; }
	virtual void OnUpdate();

	virtual void OpenCardPopup(int32_t fieldIndex);
	virtual void OpenAddressPopup(int32_t fieldSlot);
	virtual void OnPostalCodeLookup();
	virtual void OnDeleteCard();
	virtual void OnPrivacyLink();
	virtual bool IsInputValid();

	int32_t FindCityIndex();
	int32_t FindProvinceIndex();
	bool IsMaestroOrSolo();
	int32_t FindCardTypeIndex();
	void SetupBrazilTextBox(paf::ui::Widget *widget, int32_t maxLen,
				CheckoutEventCallback callback);
	void FocusNextField(paf::ui::Widget *widget);

	static void OnTextBoxEnter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userData);
	static void OnTextBoxFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData);
	static void OnTextBoxFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnCardTypeClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData);
	static void OnCardTypeSelected(int32_t index, void *userData);
	static void OnCardHolderChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData);
	static void OnCardNumberChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData);
	static void OnSecurityCodeChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData);
	static void OnIssueNumberChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData);
	static void OnBrazilCpfChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
	static void OnBrazilPhoneChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData);
	static void OnExpYearClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userData);
	static void OnExpYearSelected(int32_t index, void *userData);
	static void OnExpMonthClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData);
	static void OnExpMonthSelected(int32_t index, void *userData);
	static void OnStartYearClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData);
	static void OnStartYearSelected(int32_t index, void *userData);
	static void OnStartMonthClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnStartMonthSelected(int32_t index, void *userData);
	static void OnStandardCardGroupUpdate(int32_t type, paf::ui::Handler *self,
					      paf::ui::Event *e, void *userData);
	static void OnBrazilGroupUpdate(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData);
	static void OnMaestroGroupUpdate(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData);
	static void OnAddress1Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnAddress2Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnAddress3Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnCityTextChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnCityPopupClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData);
	static void OnCitySelected(int32_t index, void *userData);
	static void OnProvinceTextChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData);
	static void OnProvincePopupClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData);
	static void OnProvinceSelected(int32_t index, void *userData);
	static void OnPostalCodeChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData);
	static void OnPostalCodeLookupClick(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userData);
	static void OnDeleteCardClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);
	static void OnPrivacyLinkClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
	static void OnDeleteCardQueued(void *userData);

	CheckoutPaymentData *m_paymentData;		/* +0x20 */
	int32_t m_cardTypeIndex;			/* +0x24 */
	int32_t m_reservedState;			/* +0x28 */
	uint16_t m_currentYear;				/* +0x2C */
	int32_t m_provinceIndex;			/* +0x30 */
	int32_t m_cityIndex;				/* +0x34 */
	int32_t m_addressFieldCount;			/* +0x38 */
	CheckoutAddressFieldConfig m_addressFields[7];	/* +0x3C..+0xFC */
	paf::ui::Widget *m_cardLogoWidget;		/* +0x100 */
	paf::ui::Widget *m_reservedWidget;		/* +0x104 */
	paf::ui::Widget *m_cardWidgets[11];		/* +0x108..+0x130 */
	paf::ui::Widget *m_addressWidgets[7];		/* +0x134..+0x14C */
	paf::vector<paf::ui::Widget *> m_focusableFields; /* +0x150..+0x15C */
	paf::ui::Widget *m_activeTextBox;		/* +0x160 */
};

typedef char CheckoutPage406SizeCheck[sizeof(CheckoutPage406) == 0x164 ? 1 : -1];

#endif
