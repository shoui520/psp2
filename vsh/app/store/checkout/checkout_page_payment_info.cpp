/*
 * SceStoreCheckoutPlugin: CheckoutPage406 (payment & billing address entry page)
 * (0x81028E80..0x8102DE88, vtable 0x810A85F0).
 */
#include "checkout_page_payment_info.h"

#include <std/stdio.h>
#include <std/string.h>
#include <common/string_util.h>
#include <thread/thread.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <vsh/app/shell/popup_list.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "checkout_manager.h"
#include "checkout_store_xml.h"
#include "checkout_util.h"

namespace paf {
namespace common {
struct EncodedString {
	uint8_t raw[12];
};
}
}

extern "C" {
void ScePafMisc_C11CB5E4(paf::common::EncodedString *out, const char *str, int32_t encoding);
const wchar_t *ScePafMisc_53948F03(paf::common::EncodedString *enc);
void ScePafMisc_7709D1B2(paf::common::EncodedString *out, const paf::wstring &wstr, int32_t encoding);
const char *ScePafMisc_A7C6AF5C(paf::common::EncodedString *enc);
void ScePafMisc_B45A7521(paf::common::EncodedString *enc);
}

static const int32_t s_addrOrderDefault[7] = { 0, 1, 2, 3, 4, 5, 6 };
static const int32_t s_addrOrderCase2[6]   = { 0, 1, 2, 3, 4, 6 };
static const int32_t s_addrOrderCase3[6]   = { 0, 1, 2, 4, 3, 6 };
static const int32_t s_addrOrderCase4[6]   = { 0, 1, 2, 3, 5, 6 };
static const int32_t s_addrOrderCase5[7]   = { 6, 5, 4, 3, 0, 1, 2 };
static const int32_t s_addrOrderCase6[6]   = { 0, 1, 2, 5, 4, 6 };
static const int32_t s_addrOrderCase7[5]   = { 0, 1, 2, 4, 6 };
static const int32_t s_addrOrderCase8[5]   = { 0, 1, 2, 5, 6 };

static inline __attribute__((always_inline)) void EndActiveTextBoxEdit(paf::ui::Widget *&active)
{
	if (active != NULL && active->IsInherit(paf::ui::TextBox::TypeName())) {
		if (active != NULL)
			static_cast<paf::ui::TextBox *>(active)->EndEdit();
	}
}

static inline __attribute__((always_inline)) void StoreTextBoxToSecureString(
	paf::ui::Widget *widget, CheckoutPaymentData *&paymentData,
	CheckoutSecureString CheckoutPaymentData::*field)
{
	if (widget == NULL)
		return;
	paf::wstring text;
	widget->GetString(text);
	paf::common::EncodedString enc;
	ScePafMisc_7709D1B2(&enc, text, 2);
	paymentData->*field = paf::string(ScePafMisc_A7C6AF5C(&enc));
	int32_t len = static_cast<int32_t>(text.length());
	for (int32_t i = 0; i < len; ++i)
		text[i] = L'\0';
	ScePafMisc_B45A7521(&enc);
}

static inline __attribute__((always_inline)) void SetupPopupParamBase(ShellPopupListParam &param)
{
	param.checkMarkSide = 1;
	param.minSize[0] = 760.0f;
	param.minSize[1] = 440.0f;
	param.maxSize[0] = 760.0f;
	param.maxSize[1] = 440.0f;
	param.padding[0] = 80.0f;
	param.padding[1] = 32.0f;
}

static inline __attribute__((always_inline)) paf::ui::Text *FindTextChild(
	paf::ui::Widget *parent, uint32_t idHash)
{
	if (parent->FindChild(paf::IDParam(idHash), 0) != NULL) {
		if (parent->FindChild(paf::IDParam(idHash), 0)->IsInherit(paf::ui::Text::TypeName()))
			return static_cast<paf::ui::Text *>(parent->FindChild(paf::IDParam(idHash), 0));
	}
	return NULL;
}

/* 0x81028E80 */
int32_t CheckoutPage406::FindCityIndex()
{
	if (m_provinceIndex >= 0) {
		CheckoutPaymentSubItem *prov = m_paymentData->m_subItems[m_provinceIndex];
		for (uint32_t i = 0; i < prov->m_options.size(); ++i) {
			paf::string cur(m_paymentData->m_city.c_str());
			if (cur == prov->m_options[i]->name.c_str())
				return static_cast<int32_t>(i);
		}
	}
	return -1;
}

/* 0x81028F5E */
int32_t CheckoutPage406::FindProvinceIndex()
{
	for (uint32_t i = 0; i < m_paymentData->m_subItems.size(); ++i) {
		paf::string cur(m_paymentData->m_province.c_str());
		if (cur == m_paymentData->m_subItems[i]->m_name.c_str())
			return static_cast<int32_t>(i);
	}
	return -1;
}

/* 0x81029018 */
bool CheckoutPage406::IsMaestroOrSolo()
{
	if (m_cardTypeIndex < 0)
		return false;
	const char *label = m_paymentData->m_items[m_cardTypeIndex]->label.c_str();
	if (paf::string(label) == "Maestro" || paf::string(label) == "Solo")
		return true;
	return false;
}

/* 0x81029128 */
int32_t CheckoutPage406::FindCardTypeIndex()
{
	for (uint32_t i = 0; i < m_paymentData->m_items.size(); ++i) {
		paf::string cur(m_paymentData->m_cardNumber.c_str());
		if (cur == m_paymentData->m_items[i]->id.c_str())
			return static_cast<int32_t>(i);
	}
	return -1;
}

/* 0x810291E0 */
void CheckoutPage406::OnUpdate()
{
	m_cardTypeIndex = FindCardTypeIndex();

	for (int32_t i = 0; i < 11; ++i) {
		paf::string val("");
		char buf[5];
		switch (i) {
		case 0:
			if (m_cardTypeIndex >= 0)
				val = m_paymentData->m_items[m_cardTypeIndex]->label.c_str();
			break;
		case 1:
			val = m_paymentData->m_cardHolder.c_str();
			break;
		case 2:
			val = m_paymentData->m_securityCode.c_str();
			break;
		case 3:
			if (m_paymentData->m_expYear != 0) {
				sce_paf_snprintf(buf, sizeof(buf), "%02d", m_paymentData->m_expYear);
				val = buf;
			} else {
				val = "YYYY";
			}
			break;
		case 4:
			if (m_paymentData->m_billingFlags != 0) {
				sce_paf_snprintf(buf, sizeof(buf), "%02d", m_paymentData->m_billingFlags);
				val = buf;
			} else {
				val = "MM";
			}
			break;
		case 5:
			val = m_paymentData->m_extraA.c_str();
			break;
		case 6:
			if (m_paymentData->m_cardType != 0) {
				sce_paf_snprintf(buf, sizeof(buf), "%02d", m_paymentData->m_cardType);
				val = buf;
			} else {
				val = "YYYY";
			}
			break;
		case 7:
			if (m_paymentData->m_expMonth != 0) {
				sce_paf_snprintf(buf, sizeof(buf), "%02d", m_paymentData->m_expMonth);
				val = buf;
			} else {
				val = "MM";
			}
			break;
		case 8:
			val = m_paymentData->m_extraB.c_str();
			break;
		case 9:
			val = m_paymentData->m_phone.c_str();
			break;
		case 10:
			val = m_paymentData->m_country.c_str();
			break;
		default:
			break;
		}

		if (val != "")
			SetWidgetTextUtf8(m_cardWidgets[i], val, 0);

		for (int32_t j = 0; j < static_cast<int32_t>(val.length()); ++j)
			val[j] = '\0';
		sce_paf_memset(buf, 0, sizeof(buf));
	}

	if (m_cardTypeIndex < 0 || IsMaestroOrSolo()) {
		paf::intrusive_ptr<paf::graph::Surface> empty;
		SetWidgetTexture(m_cardLogoWidget, empty, true);
	} else {
		paf::string url(m_paymentData->m_items[m_cardTypeIndex]->value.c_str());
		LoadWidgetImage(m_cardLogoWidget, url, true);
	}

	paf::ui::Widget *cardContainer = m_rootWidget->FindChild(paf::IDParam(0xEA1F5934u), 0);
	paf::ui::Widget *stdGroup = m_rootWidget->FindChild(paf::IDParam(0xC4FFB81Au), 0);
	paf::ui::Widget *maestroGroup = m_rootWidget->FindChild(paf::IDParam(0xCBC8C0BBu), 0);

	if (stdGroup != NULL)
		stdGroup->Hide(0xFF, NULL, NULL, 0.0f);
	if (maestroGroup != NULL)
		maestroGroup->Hide(0xFF, NULL, NULL, 0.0f);

	if (IsMaestroOrSolo()) {
		if (stdGroup != NULL)
			stdGroup->SetParent(m_rootWidget, 0, false);
		if (maestroGroup != NULL)
			maestroGroup->SetParent(cardContainer, 0, false);
	} else if (m_cardTypeIndex < 0) {
		if (stdGroup != NULL)
			stdGroup->SetParent(m_rootWidget, 0, false);
		if (maestroGroup != NULL)
			maestroGroup->SetParent(m_rootWidget, 0, false);
	} else {
		if (stdGroup != NULL)
			stdGroup->SetParent(cardContainer, 0, false);
		if (maestroGroup != NULL)
			maestroGroup->SetParent(m_rootWidget, 0, false);
	}

	m_provinceIndex = FindProvinceIndex();
	m_cityIndex = FindCityIndex();

	for (int32_t i = 0; i < m_addressFieldCount; ++i) {
		paf::string val("");
		switch (m_addressFields[i].fieldType) {
		case 0:
			val = m_paymentData->m_address1.c_str();
			break;
		case 1:
			val = m_paymentData->m_address2.c_str();
			break;
		case 2:
			val = m_paymentData->m_address3.c_str();
			break;
		case 3:
			if (m_cityIndex < 0) {
				val = m_paymentData->m_city.c_str();
			} else {
				val = m_paymentData->m_subItems[m_provinceIndex]
					      ->m_options[m_cityIndex]
					      ->code.c_str();
			}
			break;
		case 4:
			if (m_provinceIndex < 0) {
				val = m_paymentData->m_province.c_str();
			} else {
				val = m_paymentData->m_subItems[m_provinceIndex]->m_code.c_str();
			}
			break;
		case 5:
			val = m_paymentData->m_postalCode.c_str();
			break;
		case 6:
			val = g_checkoutSessionCountry;
			break;
		default:
			break;
		}

		if (val != "")
			SetWidgetTextUtf8(m_addressWidgets[m_addressFields[i].widgetSlot], val, 0);

		for (int32_t j = 0; j < static_cast<int32_t>(val.length()); ++j)
			val[j] = '\0';
	}

	if (IsInputValid())
		WebViewActivate();
	else
		WebViewInactivate();
}

/* 0x810299B6 */
void CheckoutPage406::SetupBrazilTextBox(paf::ui::Widget *widget, int32_t maxLen,
					 CheckoutEventCallback callback)
{
	if (!widget->IsInherit(paf::ui::TextBox::TypeName()))
		return;
	paf::ui::TextBox *tb = static_cast<paf::ui::TextBox *>(widget);
	tb->SetMaxLength(maxLen);
	tb->SetEditMode(1);
	paf::ui::TextBox::ImeParam ime;
	ime.type = 2;
	ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
		ScePafWidget_48D5B0D2);
	tb->SetImeParam(ime);
	tb->AddEventListener(0x1000000C, new paf::ui::EventCBListener(callback, this), false);
	tb->AddEventListener(0x1000000B, new paf::ui::EventCBListener(OnTextBoxEnter, this), false);
	tb->AddEventListener(0x10000007, new paf::ui::EventCBListener(OnTextBoxFocusIn, this), false);
	tb->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnTextBoxFocusOut, this), false);
	m_focusableFields.push_back(widget);
}

/* 0x81029B90 */
CheckoutPage406::CheckoutPage406()
	: CheckoutPageBase(0xAA21611Bu, -1),
	  m_paymentData(CheckoutGetPaymentData()),
	  m_cardTypeIndex(-1),
	  m_reservedState(0),
	  m_provinceIndex(-1),
	  m_cityIndex(-1),
	  m_addressFieldCount(0),
	  m_focusableFields(),
	  m_activeTextBox(NULL)
{
	SceDateTime now;
	CheckoutGetCurrentDateTime(&now);
	m_currentYear = now.year;

	m_rootWidget->FindChild(paf::IDParam(0xC8E58A1Fu), 0);

	const int32_t *order = s_addrOrderDefault;
	switch (g_checkoutAddressFormatFlags) {
	case 2:
		m_addressFieldCount = 6;
		order = s_addrOrderCase2;
		break;
	case 3:
		m_addressFieldCount = 6;
		order = s_addrOrderCase3;
		break;
	case 4:
		m_addressFieldCount = 6;
		order = s_addrOrderCase4;
		break;
	case 5:
		m_addressFieldCount = 7;
		order = s_addrOrderCase5;
		break;
	case 6:
		m_addressFieldCount = 6;
		order = s_addrOrderCase6;
		break;
	case 7:
		m_addressFieldCount = 5;
		order = s_addrOrderCase7;
		break;
	case 8:
		m_addressFieldCount = 5;
		order = s_addrOrderCase8;
		break;
	default:
		m_addressFieldCount = 7;
		order = s_addrOrderDefault;
		break;
	}

	for (int32_t i = 0; i < m_addressFieldCount; ++i) {
		CheckoutAddressFieldConfig &cfg = m_addressFields[i];
		cfg.fieldType = order[i];
		cfg.inputKind = 1;
		cfg.imeType = 0;
		cfg.maxLen = 32;
		cfg.callback = NULL;
		switch (cfg.fieldType) {
		case 0:
			cfg.widgetSlot = 0;
			cfg.labelHash = 0x3D817FC0u;
			cfg.callback = OnAddress1Changed;
			break;
		case 1:
			cfg.widgetSlot = 1;
			cfg.labelHash = 0xAFC05904u;
			cfg.callback = OnAddress2Changed;
			break;
		case 2:
			cfg.widgetSlot = 2;
			cfg.labelHash = 0x9112A28Cu;
			cfg.callback = OnAddress3Changed;
			break;
		case 3:
			if (!m_paymentData->m_subItems.empty() &&
			    !m_paymentData->m_subItems[0]->m_options.empty()) {
				cfg.inputKind = 2;
				cfg.callback = OnCityPopupClick;
			} else {
				cfg.callback = OnCityTextChanged;
			}
			cfg.labelHash = 0xA0092E3Eu;
			cfg.widgetSlot = 3;
			break;
		case 4:
			if (!m_paymentData->m_subItems.empty()) {
				cfg.inputKind = 2;
				cfg.callback = OnProvincePopupClick;
			} else {
				cfg.callback = OnProvinceTextChanged;
			}
			if (sce_paf_strcmp(g_checkoutSessionCountry, "hk") == 0) {
				cfg.labelHash = 0xCDBA8ADEu;
			} else if (sce_paf_strcmp(g_checkoutSessionCountry, "tw") == 0) {
				cfg.labelHash = 0xA202F521u;
			} else {
				cfg.labelHash = 0x95208B77u;
			}
			cfg.widgetSlot = 4;
			break;
		case 5:
			cfg.imeType = (g_checkoutSessionRegionFlag == 1) ? 2 : 1;
			cfg.maxLen = 10;
			cfg.labelHash = 0x8273F53Bu;
			cfg.callback = OnPostalCodeChanged;
			cfg.widgetSlot = 5;
			break;
		case 6:
			cfg.inputKind = 0;
			cfg.widgetSlot = 6;
			cfg.labelHash = 0x07431CEFu;
			break;
		default:
			break;
		}
	}

	paf::ui::Widget *cardContainer = m_rootWidget->FindChild(paf::IDParam(0xEA1F5934u), 0);
	paf::Plugin::TemplateOpenParam tmplParam;
	s_plugin->TemplateOpen(cardContainer, paf::IDParam(0xFEBC6008u), tmplParam);

	/* Card type popup button */
	paf::ui::Widget *cardTypeBox = m_rootWidget->FindChild(paf::IDParam(0x00363C40u), 0);
	if (cardTypeBox != NULL) {
		paf::Plugin::TemplateOpenParam tp;
		s_plugin->TemplateOpen(cardTypeBox, paf::IDParam(0xA23E30E9u), tp);
		paf::ui::Widget *label = cardTypeBox->FindChild(paf::IDParam(0x1F717488u), 0);
		paf::ui::Widget *btn = cardTypeBox->FindChild(paf::IDParam(0x77CBEFD6u), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0x5A989DC1u)), 0);
		}
		if (btn != NULL) {
			btn->SetName(0u);
			btn->AddEventListener(0x10000008,
					      new paf::ui::EventCBListener(OnCardTypeClick, this),
					      false);
			btn->SetFocus(NULL);
			m_cardWidgets[0] = btn;
		}
	}

	/* Card holder textbox */
	paf::ui::Widget *holderBox = m_rootWidget->FindChild(paf::IDParam(0x0327DA28u), 0);
	if (holderBox != NULL) {
		paf::Plugin::TemplateOpenParam tp;
		s_plugin->TemplateOpen(holderBox, paf::IDParam(0x7CF3DC7Bu), tp);
		paf::ui::Widget *label = holderBox->FindChild(paf::IDParam(0x2B7F266Cu), 0);
		paf::ui::Widget *edit = holderBox->FindChild(paf::IDParam(0x7375A774u), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0x01E16B30u)), 0);
		}
		if (edit != NULL) {
			edit->SetName(0u);
			m_cardWidgets[1] = edit;
			if (edit->IsInherit(paf::ui::TextBox::TypeName())) {
				paf::ui::TextBox *tb = static_cast<paf::ui::TextBox *>(edit);
				tb->SetMaxLength(32);
				tb->SetEditMode(1);
				paf::ui::TextBox::ImeParam ime;
				ime.type = 1;
				tb->SetImeParam(ime);
				tb->AddEventListener(
					0x1000000C,
					new paf::ui::EventCBListener(OnCardHolderChanged, this),
					false);
				tb->AddEventListener(
					0x1000000B,
					new paf::ui::EventCBListener(OnTextBoxEnter, this), false);
				tb->AddEventListener(
					0x10000007,
					new paf::ui::EventCBListener(OnTextBoxFocusIn, this),
					false);
				tb->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(OnTextBoxFocusOut, this),
					false);
				m_focusableFields.push_back(edit);
			}
		}
	}

	/* Card number textbox */
	paf::ui::Widget *numberBox = m_rootWidget->FindChild(paf::IDParam(0x2412034Fu), 0);
	if (numberBox != NULL) {
		paf::Plugin::TemplateOpenParam tp;
		s_plugin->TemplateOpen(numberBox, paf::IDParam(0x7CF3DC7Bu), tp);
		paf::ui::Widget *label = numberBox->FindChild(paf::IDParam(0x2B7F266Cu), 0);
		paf::ui::Widget *edit = numberBox->FindChild(paf::IDParam(0x7375A774u), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0xED922D2Eu)), 0);
		}
		if (edit != NULL) {
			edit->SetName(0u);
			m_cardWidgets[2] = edit;
			if (edit->IsInherit(paf::ui::TextBox::TypeName())) {
				paf::ui::TextBox *tb = static_cast<paf::ui::TextBox *>(edit);
				tb->SetMaxLength(20);
				tb->SetEditMode(1);
				paf::ui::TextBox::ImeParam ime;
				ime.type = 2;
				ime.filter = reinterpret_cast<int32_t (*)(
					wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
					ScePafWidget_48D5B0D2);
				tb->SetImeParam(ime);
				tb->AddEventListener(
					0x1000000C,
					new paf::ui::EventCBListener(OnCardNumberChanged, this),
					false);
				tb->AddEventListener(
					0x1000000B,
					new paf::ui::EventCBListener(OnTextBoxEnter, this), false);
				tb->AddEventListener(
					0x10000007,
					new paf::ui::EventCBListener(OnTextBoxFocusIn, this),
					false);
				tb->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(OnTextBoxFocusOut, this),
					false);
				m_focusableFields.push_back(edit);
			}
		}
	}

	/* Expiry date (month + year) */
	paf::ui::Widget *expBox = m_rootWidget->FindChild(paf::IDParam(0xE85C8F73u), 0);
	if (expBox != NULL) {
		paf::ui::Widget *label = expBox->FindChild(paf::IDParam(0xBAD1FCB1u), 0);
		paf::ui::Widget *monthBtn = expBox->FindChild(paf::IDParam(0xFCB6BD69u), 0);
		paf::ui::Widget *yearBtn = expBox->FindChild(paf::IDParam(0xFC74F74Du), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0xB2652B02u)), 0);
		}
		if (monthBtn != NULL) {
			monthBtn->AddEventListener(
				0x10000008, new paf::ui::EventCBListener(OnExpMonthClick, this),
				false);
			m_cardWidgets[4] = monthBtn;
			m_focusableFields.push_back(monthBtn);
		}
		if (yearBtn != NULL) {
			yearBtn->AddEventListener(
				0x10000008, new paf::ui::EventCBListener(OnExpYearClick, this),
				false);
			m_cardWidgets[3] = yearBtn;
			m_focusableFields.push_back(yearBtn);
		}
	}

	/* Security code textbox */
	paf::ui::Widget *secBox = m_rootWidget->FindChild(paf::IDParam(0xC2288F8Bu), 0);
	if (secBox != NULL)
		secBox->SetName(0u);
	m_cardWidgets[5] = secBox;
	if (secBox != NULL && secBox->IsInherit(paf::ui::TextBox::TypeName())) {
		paf::ui::TextBox *tb = static_cast<paf::ui::TextBox *>(secBox);
		tb->SetMaxLength(4);
		tb->SetEditMode(1);
		paf::ui::TextBox::ImeParam ime;
		ime.type = 2;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *,
							  uint32_t)>(ScePafWidget_48D5B0D2);
		tb->SetImeParam(ime);
		tb->AddEventListener(0x1000000C,
				     new paf::ui::EventCBListener(OnSecurityCodeChanged, this),
				     false);
		tb->AddEventListener(0x1000000B,
				     new paf::ui::EventCBListener(OnTextBoxEnter, this), false);
		tb->AddEventListener(0x10000007,
				     new paf::ui::EventCBListener(OnTextBoxFocusIn, this), false);
		tb->AddEventListener(0x10000008,
				     new paf::ui::EventCBListener(OnTextBoxFocusOut, this), false);
		m_focusableFields.push_back(secBox);
	}

	m_cardLogoWidget = m_rootWidget->FindChild(paf::IDParam(0xDFDDC42Fu), 0);

	/* Maestro/Solo start date (month + year) */
	paf::ui::Widget *startBox = m_rootWidget->FindChild(paf::IDParam(0x0AFAAAEFu), 0);
	if (startBox != NULL) {
		paf::ui::Widget *label = startBox->FindChild(paf::IDParam(0xD4610F33u), 0);
		paf::ui::Widget *monthBtn = startBox->FindChild(paf::IDParam(0x321815DAu), 0);
		paf::ui::Widget *yearBtn = startBox->FindChild(paf::IDParam(0x2AF8556Eu), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0x2D445884u)), 0);
		}
		if (monthBtn != NULL) {
			monthBtn->AddEventListener(
				0x10000008, new paf::ui::EventCBListener(OnStartMonthClick, this),
				false);
			m_cardWidgets[7] = monthBtn;
			m_focusableFields.push_back(monthBtn);
		}
		if (yearBtn != NULL) {
			yearBtn->AddEventListener(
				0x10000008, new paf::ui::EventCBListener(OnStartYearClick, this),
				false);
			m_cardWidgets[6] = yearBtn;
			m_focusableFields.push_back(yearBtn);
		}
	}

	/* Maestro/Solo issue number */
	paf::ui::Widget *issueBox = m_rootWidget->FindChild(paf::IDParam(0x9FDE0F38u), 0);
	if (issueBox != NULL) {
		paf::Plugin::TemplateOpenParam tp;
		s_plugin->TemplateOpen(issueBox, paf::IDParam(0x7CF3DC7Bu), tp);
		paf::ui::Widget *label = issueBox->FindChild(paf::IDParam(0x2B7F266Cu), 0);
		paf::ui::Widget *edit = issueBox->FindChild(paf::IDParam(0x7375A774u), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0x0A603F1Eu)), 0);
		}
		if (edit != NULL) {
			edit->SetName(0u);
			m_cardWidgets[8] = edit;
			if (edit->IsInherit(paf::ui::TextBox::TypeName())) {
				paf::ui::TextBox *tb = static_cast<paf::ui::TextBox *>(edit);
				tb->SetMaxLength(4);
				tb->SetEditMode(1);
				paf::ui::TextBox::ImeParam ime;
				ime.type = 2;
				ime.filter = reinterpret_cast<int32_t (*)(
					wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
					ScePafWidget_48D5B0D2);
				tb->SetImeParam(ime);
				tb->AddEventListener(
					0x1000000C,
					new paf::ui::EventCBListener(OnIssueNumberChanged, this),
					false);
				tb->AddEventListener(
					0x1000000B,
					new paf::ui::EventCBListener(OnTextBoxEnter, this), false);
				tb->AddEventListener(
					0x10000007,
					new paf::ui::EventCBListener(OnTextBoxFocusIn, this),
					false);
				tb->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(OnTextBoxFocusOut, this),
					false);
				m_focusableFields.push_back(edit);
			}
		}
	}

	/* Brazil CPF */
	paf::ui::Widget *cpfBox = m_rootWidget->FindChild(paf::IDParam(0x7B06E8DFu), 0);
	if (cpfBox != NULL) {
		paf::Plugin::TemplateOpenParam tp;
		s_plugin->TemplateOpen(cpfBox, paf::IDParam(0x7CF3DC7Bu), tp);
		paf::ui::Widget *label = cpfBox->FindChild(paf::IDParam(0x2B7F266Cu), 0);
		paf::ui::Widget *edit = cpfBox->FindChild(paf::IDParam(0x7375A774u), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0x1589EA00u)), 0);
		}
		if (edit != NULL) {
			edit->SetName(0u);
			m_cardWidgets[9] = edit;
			SetupBrazilTextBox(edit, 11, OnBrazilCpfChanged);
		}
	}

	/* Brazil Phone */
	paf::ui::Widget *phoneBox = m_rootWidget->FindChild(paf::IDParam(0x25E719ECu), 0);
	if (phoneBox != NULL) {
		paf::Plugin::TemplateOpenParam tp;
		s_plugin->TemplateOpen(phoneBox, paf::IDParam(0x3A74CDC5u), tp);
		paf::ui::Widget *label = phoneBox->FindChild(paf::IDParam(0x2B7F266Cu), 0);
		paf::ui::Widget *prefix = phoneBox->FindChild(paf::IDParam(0x4C74E4BCu), 0);
		paf::ui::Widget *edit = phoneBox->FindChild(paf::IDParam(0x7375A774u), 0);
		if (label != NULL) {
			label->SetName(0u);
			SetWidgetText(label, paf::wstring(GetString(0x6DC142E7u)), 0);
		}
		if (prefix != NULL) {
			prefix->SetName(0u);
			SetWidgetTextUtf8(prefix, paf::string("+55"), 0);
		}
		if (edit != NULL) {
			edit->SetName(0u);
			m_cardWidgets[10] = edit;
			SetupBrazilTextBox(edit, 15, OnBrazilPhoneChanged);
		}
	}

	/* Dynamic card group visibility listeners */
	paf::ui::Widget *stdGroup = m_rootWidget->FindChild(paf::IDParam(0xC4FFB81Au), 0);
	paf::ui::Widget *brazilGroup = m_rootWidget->FindChild(paf::IDParam(0xD5BA75D4u), 0);
	paf::ui::Widget *maestroGroup = m_rootWidget->FindChild(paf::IDParam(0xCBC8C0BBu), 0);
	stdGroup->AddEventListener(0x20100004,
				   new paf::ui::EventCBListener(OnStandardCardGroupUpdate, this),
				   false);
	maestroGroup->AddEventListener(0x20100004,
				       new paf::ui::EventCBListener(OnMaestroGroupUpdate, this),
				       false);
	brazilGroup->AddEventListener(0x20100004,
				      new paf::ui::EventCBListener(OnBrazilGroupUpdate, this),
				      false);
	if (CheckoutIsBrazil())
		brazilGroup->SetParent(stdGroup, 0, false);
	else
		brazilGroup->SetParent(m_rootWidget, 0, false);

	/* Address fields */
	for (int32_t i = 0; i < m_addressFieldCount; ++i) {
		CheckoutAddressFieldConfig &cfg = m_addressFields[i];
		paf::ui::Widget *addrContainer =
			m_rootWidget->FindChild(paf::IDParam(0x86FE4C6Au), 0);
		paf::Plugin::TemplateOpenParam rowTp;
		s_plugin->TemplateOpen(addrContainer, paf::IDParam(0x6004E20Cu), rowTp);

		paf::ui::Widget *row = m_rootWidget->FindChild(paf::IDParam(0xD5558737u), 0);
		if (row == NULL)
			continue;
		row->SetName(0u);

		if (cfg.inputKind == 1) {
			if (cfg.fieldType == 5 && (g_checkoutPaymentMethodFlags & 0x10) != 0) {
				paf::Plugin::TemplateOpenParam tp;
				s_plugin->TemplateOpen(row, paf::IDParam(0x3698727Au), tp);
				paf::ui::Widget *label =
					row->FindChild(paf::IDParam(0x825B2CA5u), 0);
				paf::ui::Widget *edit =
					row->FindChild(paf::IDParam(0x46DF2629u), 0);
				if (label != NULL) {
					label->SetName(0u);
					SetWidgetText(label, paf::wstring(GetString(cfg.labelHash)),
						      0);
				}
				if (edit != NULL) {
					edit->SetName(0u);
					m_addressWidgets[cfg.widgetSlot] = edit;
					if (edit->IsInherit(paf::ui::TextBox::TypeName())) {
						paf::ui::TextBox *tb =
							static_cast<paf::ui::TextBox *>(edit);
						tb->SetMaxLength(cfg.maxLen);
						tb->SetEditMode(1);
						paf::ui::TextBox::ImeParam ime;
						ime.type = cfg.imeType;
						tb->SetImeParam(ime);
						tb->AddEventListener(
							0x1000000C,
							new paf::ui::EventCBListener(cfg.callback,
										     this),
							false);
						tb->AddEventListener(
							0x1000000B,
							new paf::ui::EventCBListener(OnTextBoxEnter,
										     this),
							false);
						tb->AddEventListener(
							0x10000007,
							new paf::ui::EventCBListener(
								OnTextBoxFocusIn, this),
							false);
						tb->AddEventListener(
							0x10000008,
							new paf::ui::EventCBListener(
								OnTextBoxFocusOut, this),
							false);
						m_focusableFields.push_back(edit);
					}
				}
				paf::ui::Widget *lookupBtn =
					row->FindChild(paf::IDParam(0xFDAFCB9Eu), 0);
				if (lookupBtn != NULL) {
					lookupBtn->AddEventListener(
						0x10000008,
						new paf::ui::EventCBListener(
							OnPostalCodeLookupClick, this),
						false);
				}
			} else {
				paf::Plugin::TemplateOpenParam tp;
				s_plugin->TemplateOpen(row, paf::IDParam(0x7CF3DC7Bu), tp);
				paf::ui::Widget *label =
					row->FindChild(paf::IDParam(0x2B7F266Cu), 0);
				paf::ui::Widget *edit =
					row->FindChild(paf::IDParam(0x7375A774u), 0);
				if (label != NULL) {
					label->SetName(0u);
					SetWidgetText(label, paf::wstring(GetString(cfg.labelHash)),
						      0);
				}
				if (edit != NULL) {
					edit->SetName(0u);
					m_addressWidgets[cfg.widgetSlot] = edit;
					if (edit->IsInherit(paf::ui::TextBox::TypeName())) {
						paf::ui::TextBox *tb =
							static_cast<paf::ui::TextBox *>(edit);
						tb->SetMaxLength(cfg.maxLen);
						tb->SetEditMode(1);
						paf::ui::TextBox::ImeParam ime;
						ime.type = cfg.imeType;
						tb->SetImeParam(ime);
						tb->AddEventListener(
							0x1000000C,
							new paf::ui::EventCBListener(cfg.callback,
										     this),
							false);
						tb->AddEventListener(
							0x1000000B,
							new paf::ui::EventCBListener(OnTextBoxEnter,
										     this),
							false);
						tb->AddEventListener(
							0x10000007,
							new paf::ui::EventCBListener(
								OnTextBoxFocusIn, this),
							false);
						tb->AddEventListener(
							0x10000008,
							new paf::ui::EventCBListener(
								OnTextBoxFocusOut, this),
							false);
						m_focusableFields.push_back(edit);
					}
				}
			}
		} else if (cfg.inputKind == 2) {
			paf::Plugin::TemplateOpenParam tp;
			s_plugin->TemplateOpen(row, paf::IDParam(0xA23E30E9u), tp);
			paf::ui::Widget *label = row->FindChild(paf::IDParam(0x1F717488u), 0);
			paf::ui::Widget *btn = row->FindChild(paf::IDParam(0x77CBEFD6u), 0);
			if (label != NULL) {
				label->SetName(0u);
				SetWidgetText(label, paf::wstring(GetString(cfg.labelHash)), 0);
			}
			if (btn != NULL) {
				btn->SetName(0u);
				m_addressWidgets[cfg.widgetSlot] = btn;
				btn->AddEventListener(
					0x10000008, new paf::ui::EventCBListener(cfg.callback, this),
					false);
				m_focusableFields.push_back(btn);
			}
		} else {
			paf::Plugin::TemplateOpenParam tp;
			s_plugin->TemplateOpen(row, paf::IDParam(0x96AB39B8u), tp);
			paf::ui::Widget *label = row->FindChild(paf::IDParam(0x13C4B1B7u), 0);
			paf::ui::Widget *valWidget = row->FindChild(paf::IDParam(0x5C55C570u), 0);
			if (label != NULL) {
				label->SetName(0u);
				SetWidgetText(label, paf::wstring(GetString(cfg.labelHash)), 0);
			}
			if (valWidget != NULL) {
				valWidget->SetName(0u);
				SetWidgetText(label, paf::wstring(GetString(cfg.labelHash)), 0);
				m_addressWidgets[cfg.widgetSlot] = valWidget;
			}
		}
	}

	/* Privacy link text */
	paf::ui::Text *privacyLink = FindTextChild(m_rootWidget, 0x18EF53D9u);
	if (privacyLink != NULL) {
		paf::wstring bidi = CheckoutFormatBidiDate(paf::wstring(GetString(0xB5E543A9u)));
		SetWidgetText(privacyLink, bidi, 0);
		SetupTextLinkStyle(privacyLink);
		privacyLink->AddEventListener(0x10000003,
					      new paf::ui::EventCBListener(OnPrivacyLinkClick, this),
					      true);
	}

	/* Delete saved card button */
	if (m_paymentData->m_isSavedCard) {
		paf::ui::Widget *addrContainer =
			m_rootWidget->FindChild(paf::IDParam(0x86FE4C6Au), 0);
		if (addrContainer != NULL) {
			paf::Plugin::TemplateOpenParam tp;
			s_plugin->TemplateOpen(addrContainer, paf::IDParam(0x481B7450u), tp);
			paf::ui::Widget *delBtn =
				addrContainer->FindChild(paf::IDParam(0xECEBF797u), 0);
			if (delBtn != NULL) {
				delBtn->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(OnDeleteCardClick, this),
					false);
			}
		}
	}

	/* Optional legal notice */
	paf::string legalUtf8;
	if (s_manager != NULL && s_manager->m_storeXmlParser->GetLegalText(4, &legalUtf8)) {
		paf::ui::Widget *addrContainer =
			m_rootWidget->FindChild(paf::IDParam(0x86FE4C6Au), 0);
		if (addrContainer != NULL) {
			paf::Plugin::TemplateOpenParam tp;
			s_plugin->TemplateOpen(addrContainer, paf::IDParam(0x45655CDDu), tp);
			paf::ui::Text *legalText = FindTextChild(addrContainer, 0x46056B74u);
			if (legalText != NULL) {
				paf::wstring legalWstr;
				paf::common::Utf8ToUtf16(legalUtf8, &legalWstr, 0);
				SetWidgetText(legalText, legalWstr, 0);
			}
		}
	}

	WebViewInactivate();
	OnUpdate();
}

/* 0x8102B7A2 */
CheckoutPage406::~CheckoutPage406()
{
	shellPopupListClose(0);
	CancelImageRequests();
}

/* 0x8102B814 */
void CheckoutPage406::FocusNextField(paf::ui::Widget *widget)
{
	paf::vector<paf::ui::Widget *>::iterator it = m_focusableFields.begin();
	paf::vector<paf::ui::Widget *>::iterator end = m_focusableFields.end();
	while (it != end) {
		if (*it == widget) {
			++it;
			while (it != end && (*it)->m_show_a_sum < 0.02f)
				++it;
			if (it != end) {
				paf::ui::Widget *next = *it;
				if (next != NULL && next->IsInherit(paf::ui::TextBox::TypeName())) {
					if (*it != NULL)
						static_cast<paf::ui::TextBox *>(*it)->BeginEdit();
					return;
				}
			}
			if (widget != NULL && widget->IsInherit(paf::ui::TextBox::TypeName()))
				static_cast<paf::ui::TextBox *>(widget)->EndEdit();
			return;
		}
		++it;
	}
}

/* 0x8102B8CE */
void CheckoutPage406::OpenCardPopup(int32_t fieldIndex)
{
	EndActiveTextBoxEdit(m_activeTextBox);

	switch (fieldIndex) {
	case 0: {
		ShellPopupListParam param(0, s_plugin);
		SetupPopupParamBase(param);
		param.title = s_plugin->GetString(paf::IDParam(0x5A989DC1u));
		param.focus = FindCardTypeIndex();
		param.SetCloseCallback(OnCardTypeSelected, this);
		for (paf::vector<CheckoutPaymentItem *>::iterator it =
			     m_paymentData->m_items.begin();
		     it != m_paymentData->m_items.end(); ++it) {
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, (*it)->label.c_str(), 1);
			param.texts.push_back(paf::wstring(ScePafMisc_53948F03(&enc)));
			ScePafMisc_B45A7521(&enc);
		}
		shellPopupListOpen(&param, 0, 0);
		break;
	}
	case 3: {
		ShellPopupListParam param(0, s_plugin);
		SetupPopupParamBase(param);
		param.title = s_plugin->GetString(paf::IDParam(0x8622F99Bu));
		param.focus = static_cast<int32_t>(m_paymentData->m_expYear) - m_currentYear;
		param.SetCloseCallback(OnExpYearSelected, this);
		for (int32_t i = 0; i < 12; ++i) {
			wchar_t buf[8];
			sce_paf_swprintf(buf, 8, L"%02d", m_currentYear + i);
			param.texts.push_back(paf::wstring(buf));
		}
		shellPopupListOpen(&param, 0, 0);
		break;
	}
	case 4: {
		ShellPopupListParam param(0, s_plugin);
		SetupPopupParamBase(param);
		param.title = s_plugin->GetString(paf::IDParam(0x5C0F43EEu));
		param.focus = static_cast<int32_t>(m_paymentData->m_billingFlags) - 1;
		param.SetCloseCallback(OnExpMonthSelected, this);
		for (int32_t i = 1; i <= 12; ++i) {
			wchar_t buf[8];
			sce_paf_swprintf(buf, 8, L"%02d", i);
			param.texts.push_back(paf::wstring(buf));
		}
		shellPopupListOpen(&param, 0, 0);
		break;
	}
	case 6: {
		ShellPopupListParam param(0, s_plugin);
		SetupPopupParamBase(param);
		int32_t startYear = m_currentYear - 11;
		param.title = s_plugin->GetString(paf::IDParam(0x8622F99Bu));
		param.focus = static_cast<int32_t>(m_paymentData->m_cardType) - startYear;
		param.SetCloseCallback(OnStartYearSelected, this);
		for (int32_t i = 0; i < 12; ++i) {
			wchar_t buf[8];
			sce_paf_swprintf(buf, 8, L"%02d", startYear + i);
			param.texts.push_back(paf::wstring(buf));
		}
		shellPopupListOpen(&param, 0, 0);
		break;
	}
	case 7: {
		ShellPopupListParam param(0, s_plugin);
		SetupPopupParamBase(param);
		param.title = s_plugin->GetString(paf::IDParam(0x5C0F43EEu));
		param.focus = static_cast<int32_t>(m_paymentData->m_expMonth) - 1;
		param.SetCloseCallback(OnStartMonthSelected, this);
		for (int32_t i = 1; i <= 12; ++i) {
			wchar_t buf[8];
			sce_paf_swprintf(buf, 8, L"%02d", i);
			param.texts.push_back(paf::wstring(buf));
		}
		shellPopupListOpen(&param, 0, 0);
		break;
	}
	default:
		break;
	}
}

/* 0x8102C59E */
void CheckoutPage406::OpenAddressPopup(int32_t fieldSlot)
{
	EndActiveTextBoxEdit(m_activeTextBox);

	int32_t idx = 0;
	while (idx < m_addressFieldCount && m_addressFields[idx].widgetSlot != fieldSlot)
		++idx;
	if (idx >= m_addressFieldCount)
		return;

	if (fieldSlot == 3) {
		if (m_provinceIndex < 0)
			return;
		ShellPopupListParam param(0, s_plugin);
		SetupPopupParamBase(param);
		param.title = s_plugin->GetString(paf::IDParam(m_addressFields[idx].labelHash));
		param.focus = FindCityIndex();
		param.SetCloseCallback(OnCitySelected, this);
		CheckoutPaymentSubItem *prov = m_paymentData->m_subItems[m_provinceIndex];
		for (paf::vector<CheckoutPaymentSubOption *>::iterator it = prov->m_options.begin();
		     it != prov->m_options.end(); ++it) {
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, (*it)->code.c_str(), 1);
			param.texts.push_back(paf::wstring(ScePafMisc_53948F03(&enc)));
			ScePafMisc_B45A7521(&enc);
		}
		shellPopupListOpen(&param, 0, 0);
	} else if (fieldSlot == 4) {
		ShellPopupListParam param(0, s_plugin);
		SetupPopupParamBase(param);
		param.title = s_plugin->GetString(paf::IDParam(m_addressFields[idx].labelHash));
		param.focus = FindProvinceIndex();
		param.SetCloseCallback(OnProvinceSelected, this);
		for (paf::vector<CheckoutPaymentSubItem *>::iterator it =
			     m_paymentData->m_subItems.begin();
		     it != m_paymentData->m_subItems.end(); ++it) {
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, (*it)->m_code.c_str(), 1);
			param.texts.push_back(paf::wstring(ScePafMisc_53948F03(&enc)));
			ScePafMisc_B45A7521(&enc);
		}
		shellPopupListOpen(&param, 0, 0);
	}
}

/* 0x8102CB42 */
void CheckoutPage406::OnPostalCodeLookup()
{
	EndActiveTextBoxEdit(m_activeTextBox);
	StartJob(16);
}

/* 0x8102CB70 */
void CheckoutPage406::OnDeleteCard()
{
	EndActiveTextBoxEdit(m_activeTextBox);

	CommonGuiLayoutDialogParam param;
	param.layout = SceCommonGuiDialog_6CD802FC;
	*(paf::math::v4 *)param.bgColor = s_manager->m_bgColor;
	*(paf::math::v4 *)param.dimmerColor = s_manager->m_dimmerColor;
	param.resourcePlugin = s_plugin;
	param.wait = true;
	param.outId = &m_pageFlags;
	param.text = GetString(0xB7BA60BAu);
	param.priority = s_plugin->m_draw_priority - 3;

	if (SceCommonGuiDialog_CCFCD9A6(&param) == 2) {
		NavigateToPage(0, -1);
		OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL, true);
		CheckoutDestroyPaymentData();
		StartJob(20);
	}
}

/* 0x8102CD3A */
void CheckoutPage406::OnPrivacyLink()
{
	EndActiveTextBoxEdit(m_activeTextBox);
	NotifyPageReady();
}

/* 0x8102CD66 */
bool CheckoutPage406::IsInputValid()
{
	if (CheckoutIsBrazil()) {
		if (paf::string(m_paymentData->m_phone.c_str()).empty() ||
		    paf::string(m_paymentData->m_country.c_str()).empty())
			return false;
	}
	if (paf::string(m_paymentData->m_cardNumber.c_str()) != "" &&
	    paf::string(m_paymentData->m_cardHolder.c_str()) != "" &&
	    paf::string(m_paymentData->m_securityCode.c_str()) != "" &&
	    m_paymentData->m_billingFlags != 0 &&
	    m_paymentData->m_expYear != 0 &&
	    paf::string(m_paymentData->m_address1.c_str()) != "") {
		return true;
	}
	return false;
}

/* 0x8102CFF8 */
void CheckoutPage406::OnTextBoxEnter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData)
{
	(void)type;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->FocusNextField(static_cast<paf::ui::Widget *>(self));
}

/* 0x8102D004 */
void CheckoutPage406::OnTextBoxFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData)
{
	(void)type;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->m_activeTextBox = static_cast<paf::ui::Widget *>(self);
}

/* 0x8102D00C */
void CheckoutPage406::OnTextBoxFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->m_activeTextBox = NULL;
}

/* 0x8102D016 */
void CheckoutPage406::OnCardTypeClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OpenCardPopup(0);
}

/* 0x8102D026 */
void CheckoutPage406::OnCardTypeSelected(int32_t index, void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (index >= 0) {
		page->m_paymentData->m_cardNumber = page->m_paymentData->m_items[index]->id;
		page->OnUpdate();
	}
}

/* 0x8102D04E */
void CheckoutPage406::OnCardHolderChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_cardWidgets[1], page->m_paymentData,
					   &CheckoutPaymentData::m_cardHolder);
		page->OnUpdate();
	}
}

/* 0x8102D13C */
void CheckoutPage406::OnCardNumberChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_cardWidgets[2], page->m_paymentData,
					   &CheckoutPaymentData::m_securityCode);
		page->OnUpdate();
	}
}

/* 0x8102D22A */
void CheckoutPage406::OnSecurityCodeChanged(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_cardWidgets[5], page->m_paymentData,
					   &CheckoutPaymentData::m_extraA);
		page->OnUpdate();
	}
}

/* 0x8102D318 */
void CheckoutPage406::OnIssueNumberChanged(int32_t type, paf::ui::Handler *self,
					   paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_cardWidgets[8], page->m_paymentData,
					   &CheckoutPaymentData::m_extraB);
		page->OnUpdate();
	}
}

/* 0x8102D406 */
void CheckoutPage406::OnBrazilCpfChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL && page->m_cardWidgets[9] != NULL) {
		paf::wstring text;
		page->m_cardWidgets[9]->GetString(text);
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, text, 2);
		page->m_paymentData->m_phone = paf::string(ScePafMisc_A7C6AF5C(&enc));
		int32_t len = static_cast<int32_t>(text.length());
		for (int32_t i = 0; i < len; ++i)
			text[i] = L'\0';
		page->OnUpdate();
		ScePafMisc_B45A7521(&enc);
	}
}

/* 0x8102D4EC */
void CheckoutPage406::OnBrazilPhoneChanged(int32_t type, paf::ui::Handler *self,
					   paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL && page->m_cardWidgets[10] != NULL) {
		paf::wstring text;
		page->m_cardWidgets[10]->GetString(text);
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, text, 2);
		page->m_paymentData->m_country = paf::string(ScePafMisc_A7C6AF5C(&enc));
		int32_t len = static_cast<int32_t>(text.length());
		for (int32_t i = 0; i < len; ++i)
			text[i] = L'\0';
		page->OnUpdate();
		ScePafMisc_B45A7521(&enc);
	}
}

/* 0x8102D5D2 */
void CheckoutPage406::OnExpYearClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OpenCardPopup(3);
}

/* 0x8102D5E2 */
void CheckoutPage406::OnExpYearSelected(int32_t index, void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (index >= 0) {
		page->m_paymentData->m_expYear = static_cast<uint32_t>(index + page->m_currentYear);
		page->OnUpdate();
	}
}

/* 0x8102D5FE */
void CheckoutPage406::OnExpMonthClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OpenCardPopup(4);
}

/* 0x8102D60E */
void CheckoutPage406::OnExpMonthSelected(int32_t index, void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (index >= 0) {
		page->m_paymentData->m_billingFlags = static_cast<uint32_t>(index + 1);
		page->OnUpdate();
	}
}

/* 0x8102D628 */
void CheckoutPage406::OnStartYearClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OpenCardPopup(6);
}

/* 0x8102D638 */
void CheckoutPage406::OnStartYearSelected(int32_t index, void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (index >= 0) {
		page->m_paymentData->m_cardType =
			static_cast<uint32_t>(index + page->m_currentYear - 11);
		page->OnUpdate();
	}
}

/* 0x8102D656 */
void CheckoutPage406::OnStartMonthClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OpenCardPopup(7);
}

/* 0x8102D666 */
void CheckoutPage406::OnStartMonthSelected(int32_t index, void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (index >= 0) {
		page->m_paymentData->m_expMonth = static_cast<uint32_t>(index + 1);
		page->OnUpdate();
	}
}

/* 0x8102D680 */
void CheckoutPage406::OnStandardCardGroupUpdate(int32_t type, paf::ui::Handler *self,
						paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (page != NULL) {
		if (page->m_cardTypeIndex < 0 || page->IsMaestroOrSolo())
			w->Hide(0xFF, NULL, NULL, 0.0f);
		else
			w->Show(0xFF, NULL, NULL, 0.0f);
	}
}

/* 0x8102D716 */
void CheckoutPage406::OnBrazilGroupUpdate(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData)
{
	(void)type;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (page != NULL && w != NULL) {
		if (CheckoutIsBrazil())
			w->Show(0xFF, NULL, NULL, 0.0f);
		else
			w->Hide(0xFF, NULL, NULL, 0.0f);
	}
}

/* 0x8102D7A6 */
void CheckoutPage406::OnMaestroGroupUpdate(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					   void *userData)
{
	(void)type;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (page != NULL) {
		if (page->IsMaestroOrSolo())
			w->Show(0xFF, NULL, NULL, 0.0f);
		else
			w->Hide(0xFF, NULL, NULL, 0.0f);
	}
}

/* 0x8102D832 */
void CheckoutPage406::OnAddress1Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_addressWidgets[0], page->m_paymentData,
					   &CheckoutPaymentData::m_address1);
		page->OnUpdate();
	}
}

/* 0x8102D920 */
void CheckoutPage406::OnAddress2Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_addressWidgets[1], page->m_paymentData,
					   &CheckoutPaymentData::m_address2);
		page->OnUpdate();
	}
}

/* 0x8102DA0E */
void CheckoutPage406::OnAddress3Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_addressWidgets[2], page->m_paymentData,
					   &CheckoutPaymentData::m_address3);
		page->OnUpdate();
	}
}

/* 0x8102DAFC */
void CheckoutPage406::OnCityTextChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_addressWidgets[3], page->m_paymentData,
					   &CheckoutPaymentData::m_city);
		page->OnUpdate();
	}
}

/* 0x8102DBEA */
void CheckoutPage406::OnCityPopupClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OpenAddressPopup(3);
}

/* 0x8102DBFA */
void CheckoutPage406::OnCitySelected(int32_t index, void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (index >= 0 && page->m_provinceIndex >= 0) {
		page->m_paymentData->m_city =
			page->m_paymentData->m_subItems[page->m_provinceIndex]
				->m_options[index]
				->name;
		page->OnUpdate();
	}
}

/* 0x8102DC2A */
void CheckoutPage406::OnProvinceTextChanged(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_addressWidgets[4], page->m_paymentData,
					   &CheckoutPaymentData::m_province);
		page->OnUpdate();
	}
}

/* 0x8102DD18 */
void CheckoutPage406::OnProvincePopupClick(int32_t type, paf::ui::Handler *self,
					   paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OpenAddressPopup(4);
}

/* 0x8102DD28 */
void CheckoutPage406::OnProvinceSelected(int32_t index, void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (index >= 0) {
		page->m_paymentData->m_province =
			page->m_paymentData->m_subItems[index]->m_name;
		page->OnUpdate();
	}
}

/* 0x8102DD50 */
void CheckoutPage406::OnPostalCodeChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL) {
		StoreTextBoxToSecureString(page->m_addressWidgets[5], page->m_paymentData,
					   &CheckoutPaymentData::m_postalCode);
		page->OnUpdate();
	}
}

/* 0x8102DE3E */
void CheckoutPage406::OnPostalCodeLookupClick(int32_t type, paf::ui::Handler *self,
					      paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OnPostalCodeLookup();
}

/* 0x8102DE4C */
void CheckoutPage406::OnDeleteCardClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	paf::thread::CallQueue::main_thread_callqueue.Enqueue("CheckoutDelete", OnDeleteCardQueued,
							      userData);
}

/* 0x8102DE6C */
void CheckoutPage406::OnPrivacyLinkClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OnPrivacyLink();
}

/* 0x8102DE7A */
void CheckoutPage406::OnDeleteCardQueued(void *userData)
{
	CheckoutPage406 *page = static_cast<CheckoutPage406 *>(userData);
	if (page != NULL)
		page->OnDeleteCard();
}
