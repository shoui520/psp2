/*
 * SceStoreCheckoutPlugin: Cart / Confirm Purchase page
 * CheckoutPage100 (0x810167C0..0x810195E4, vtable 0x810A7EC4).
 */
#include <std/vector>
namespace paf {
namespace ui { class Widget; }
template<>
inline __attribute__((noinline))
vector<ui::Widget *, allocator<ui::Widget *> >::vector()
{
	ptr = NULL;
	limit = 0;
	count = 0;
}
template<>
inline __attribute__((noinline))
vector<ui::Widget *, allocator<ui::Widget *> >::vector(const allocator<ui::Widget *> &al)
	: alloc(al)
{
	ptr = NULL;
	limit = 0;
	count = 0;
}
}
#include "checkout_page_cart.h"

#include <std/new>
#include <std/string.h>
#include <common/job_call_queue.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <vsh/cdlg/src/msg_dialog/msg_dialog_util.h>
#include "checkout_data.h"
#include "checkout_manager.h"
#include "checkout_page_controller.h"
#include "checkout_store_xml.h"
#include "checkout_util.h"

class CheckoutPage100LegalCallback : public CheckoutLegalDialogCallbackBase {
public:
	CheckoutPage100LegalCallback(CheckoutManager *manager, paf::Plugin *plugin,
				     int32_t legalStep)
		: m_manager(manager), m_plugin(plugin), m_legalStep(legalStep)
	{
	}
	virtual ~CheckoutPage100LegalCallback() {}
	virtual void OnAccept();

	int32_t GetNextLegalStep(int32_t currentStep);

private:
	CheckoutManager *m_manager;
	paf::Plugin *m_plugin;
	int32_t m_legalStep;
};

class CheckoutPage100SubViewHandler : public CheckoutSignInSubViewHandler {
public:
	CheckoutPage100SubViewHandler(CheckoutManager *manager, CheckoutPage100 *page)
		: m_manager(manager), m_page(page)
	{
	}
	virtual ~CheckoutPage100SubViewHandler();
	virtual void OnResult(int32_t result, const paf::string &password);
	virtual void OnCancel();
	virtual void OnClose();

private:
	CheckoutManager *m_manager;
	CheckoutPage100 *m_page;
};

/* -------------------------------------------------------------------------- */
/* CheckoutPage100                                                            */
/* -------------------------------------------------------------------------- */

void CheckoutPage100::OnUpdate()
{
	if (m_subtotalWidget != NULL) {
		paf::wstring price = CheckoutFormatPrice((int32_t)m_cartData->m_totalPrice);
		CheckoutPageBase::SetWidgetText(m_subtotalWidget, price, 0);
	}
	if (m_taxWidget != NULL) {
		paf::wstring price = CheckoutFormatPrice((int32_t)m_cartData->m_walletBalance);
		CheckoutPageBase::SetWidgetText(m_taxWidget, price, 0);
	}
	if (m_totalWidget != NULL) {
		paf::wstring price = CheckoutFormatPrice((int32_t)m_cartData->m_requiredFunds);
		CheckoutPageBase::SetWidgetText(m_totalWidget, price, 0);
	}
	if (m_discountWidget != NULL) {
		paf::wstring price = CheckoutFormatPrice((int32_t)m_cartData->m_taxAmount);
		CheckoutPageBase::SetWidgetText(m_discountWidget, price, 0);
	}
	if (m_walletWidget != NULL) {
		paf::wstring price = CheckoutFormatPrice((int32_t)m_cartData->m_subtotal);
		CheckoutPageBase::SetWidgetText(m_walletWidget, price, 0);
	}
	if (m_requiredFundsWidget != NULL) {
		paf::wstring price = CheckoutFormatPrice((int32_t)m_cartData->m_itemCount);
		CheckoutPageBase::SetWidgetText(m_requiredFundsWidget, price, 0);
	}
	UpdateCartItems();
}

CheckoutPage100::CheckoutPage100()
	: CheckoutPageBase(0xCC567820u, -1),
	  m_cartData(CheckoutGetCartData()),
	  m_iconWidgets(paf::allocator<paf::ui::Widget *>()),
	  m_ratingIconWidgets(paf::allocator<paf::ui::Widget *>()),
	  m_ratingTextWidgets(paf::allocator<paf::ui::Widget *>()),
	  m_titleWidgets(paf::allocator<paf::ui::Widget *>()),
	  m_subtitleWidgets(paf::allocator<paf::ui::Widget *>()),
	  m_priceWidgets(),
	  m_platformWidgets()
{
	ScePafWidget_42C5A4D4(m_rootWidget, 0, 0);

	int32_t itemCount = (int32_t)m_cartData->m_items.size();
	paf::ui::Widget *widget = m_rootWidget->FindChild(paf::IDParam(0x4FFCDCD7u), 0);
	if (widget != NULL) {
		widget->SetColor(CheckoutPageBase::s_manager->m_dimmerColor, NULL, 0, 0x10001,
				 0.0f, NULL, NULL);
		PushTransition(widget, (paf::common::transition::Type)5, false, 0.0f);
	}

	paf::ui::Widget *bodyContainer = m_rootWidget->FindChild(paf::IDParam(0xE07D9AADu), 0);
	{
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(bodyContainer, paf::IDParam(0xD7E62F73u),
							 openParam);
	}

	widget = m_rootWidget->FindChild(paf::IDParam(0x438C7285u), 0);

	widget = m_rootWidget->FindChild(paf::IDParam(0x2C5B8B18u), 0);
	if (widget != NULL) {
		widget->SetColor(CheckoutPageBase::s_manager->m_bgColor, NULL, 0, 0x10001,
				 0.0f, NULL, NULL);
	}

	widget = m_rootWidget->FindChild(paf::IDParam(0x1BCD9CA1u), 0);
	if (widget != NULL) {
		widget->SetColor(CheckoutPageBase::s_manager->m_bgColor, NULL, 0, 0x10001,
				 0.0f, NULL, NULL);
	}

	widget = m_rootWidget->FindChild(paf::IDParam(0x85A75B2Eu), 0);
	if (widget != NULL) {
		widget->SetColor(CheckoutPageBase::s_manager->m_bgColor, NULL, 0, 0x10001,
				 0.0f, NULL, NULL);
	}

	paf::ui::ScrollView *scrollView = NULL;
	if (m_rootWidget->FindChild(paf::IDParam(0x55A3A4C0u), 0) != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x55A3A4C0u), 0)
		    ->IsInherit(paf::ui::ScrollView::TypeName())) {
		scrollView = static_cast<paf::ui::ScrollView *>(
			m_rootWidget->FindChild(paf::IDParam(0x55A3A4C0u), 0));
	}
	if (scrollView != NULL) {
		scrollView->AddEventListener(0x10000001,
					     new paf::ui::EventCBListener(OnScrollEvent, this),
					     true);
	}

	paf::ui::Widget *scrollContent = m_rootWidget->FindChild(paf::IDParam(0x0771659Bu), 0);
	if (g_checkoutMode == 0x100) {
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(scrollContent, paf::IDParam(0x88A11777u),
							 openParam);
	} else {
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(scrollContent, paf::IDParam(0x3CEA1164u),
							 openParam);
	}

	{
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(scrollContent, paf::IDParam(0x4D224524u),
							 openParam);
	}

	paf::ui::Widget *listBox = m_rootWidget->FindChild(paf::IDParam(0x19B334D6u), 0);
	for (int32_t i = 0; i < itemCount; ++i) {
		CheckoutCartItem *item = m_cartData->m_items[i];
		if (item->skuType == 1) {
			paf::Plugin::TemplateOpenParam openParam;
			CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x3A60CBE6u),
								 openParam);
		} else {
			paf::Plugin::TemplateOpenParam openParam;
			CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x4F785698u),
								 openParam);
		}

		widget = listBox->FindChild(paf::IDParam(0xF61053A1u), 0);
		if (widget != NULL)
			widget->SetName((const char *)NULL);
		m_iconWidgets.push_back(widget);

		widget = listBox->FindChild(paf::IDParam(0x214CA676u), 0);
		if (widget != NULL)
			widget->SetName((const char *)NULL);
		m_titleWidgets.push_back(widget);

		widget = listBox->FindChild(paf::IDParam(0xC77446B0u), 0);
		if (widget != NULL)
			widget->SetName((const char *)NULL);
		m_subtitleWidgets.push_back(widget);

		widget = listBox->FindChild(paf::IDParam(0x73F13637u), 0);
		if (widget != NULL)
			widget->SetName((const char *)NULL);
		m_priceWidgets.push_back(widget);

		if (item->skuType == 1 && g_checkoutMode == 0x100 &&
		    (item->contentId.length() != 0 || item->description.length() != 0 ||
		     !item->entitlementIds.empty())) {
			paf::Plugin::TemplateOpenParam openParam;
			CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0xF3877864u),
								 openParam);
			CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x1BAFFE80u),
								 openParam);
			widget = listBox->FindChild(paf::IDParam(0x264F39CAu), 0);
			if (widget != NULL)
				widget->SetName((const char *)NULL);
		}

		widget = listBox->FindChild(paf::IDParam(0x5B1CE9B4u), 0);
		if (widget != NULL) {
			widget->SetName((const char *)NULL);
			if (item->ratingSystem == 2) {
				paf::math::v4 sz(48.0f, 58.0f, 0.0f, 0.0f);
				widget->SetSize(sz, NULL, 0, 0x10004, 0.0f, NULL, NULL);
			} else if (item->ratingSystem == 1) {
				paf::math::v4 sz(350.0f, 58.0f, 0.0f, 0.0f);
				widget->SetSize(sz, NULL, 0, 0x10004, 0.0f, NULL, NULL);

				paf::ui::Box *ratingBox = NULL;
				if (listBox->FindChild(paf::IDParam(0x9BB47E70u), 0) != NULL &&
				    listBox->FindChild(paf::IDParam(0x9BB47E70u), 0)
					    ->IsInherit(paf::ui::Box::TypeName())) {
					ratingBox = static_cast<paf::ui::Box *>(
						listBox->FindChild(paf::IDParam(0x9BB47E70u), 0));
				}
				if (ratingBox != NULL) {
					struct AlignHelper {
						static __attribute__((noinline)) int32_t SetAlignY(
							paf::ui::Widget *w, uint32_t ay, paf::Timer *t)
						{
							return w->SetAlign(w->m_align_x, ay, w->m_align_z, t);
						}
					};
					AlignHelper::SetAlignY(ratingBox, 2, NULL);
					paf::ui::Box::LayoutVars vars = ratingBox->GetLayoutVars();
					vars.children_align_y = 2;
					ratingBox->SetLayoutVars(vars);
				}
			}
		}
		m_ratingIconWidgets.push_back(widget);

		paf::ui::Widget *descBox = listBox->FindChild(paf::IDParam(0xC40169EEu), 0);
		if (descBox != NULL) {
			descBox->SetName((const char *)NULL);
			if (item->description.length() != 0) {
				paf::Plugin::TemplateOpenParam openParam;
				CheckoutPageBase::s_plugin->TemplateOpen(
					descBox, paf::IDParam(0x35310B03u), openParam);
			}
		}

		paf::ui::Widget *ratingText = listBox->FindChild(paf::IDParam(0x9A92A642u), 0);
		if (ratingText != NULL)
			ratingText->SetName((const char *)NULL);
		m_ratingTextWidgets.push_back(ratingText);

		for (int32_t k = 0; k < 9; ++k) {
			if (descBox != NULL && ratingText == NULL) {
				paf::Plugin::TemplateOpenParam openParam;
				CheckoutPageBase::s_plugin->TemplateOpen(
					descBox, paf::IDParam(0x57156FF1u), openParam);
			}
			widget = listBox->FindChild(paf::IDParam(0x0392D9F4u), 0);
			if (widget != NULL) {
				widget->SetName((const char *)NULL);
				if (item->ratingSystem == 2) {
					widget->SetAdjust(0, 0, 0);
					paf::math::v4 sz(32.0f, 32.0f, 0.0f, 0.0f);
					widget->SetSize(sz, NULL, 0, 0x10004, 0.0f, NULL, NULL);
				}
			}
			m_ratingDescWidgets[k].push_back(widget);
		}

		if (item->skuType == 2) {
			widget = listBox->FindChild(paf::IDParam(0x999B9A06u), 0);
			if (widget != NULL)
				widget->SetName((const char *)NULL);
		}
		m_platformWidgets.push_back(widget);
	}

	paf::ui::Widget *addFundsBtn = m_rootWidget->FindChild(paf::IDParam(0xE1572345u), 0);
	paf::ui::Widget *backBtn = m_rootWidget->FindChild(paf::IDParam(0x28BE1C5Cu), 0);
	paf::ui::Widget *confirmBtn = m_rootWidget->FindChild(paf::IDParam(0x083630C3u), 0);

	paf::ui::Text *legalLink = NULL;
	if (m_rootWidget->FindChild(paf::IDParam(0x8D7B54F2u), 0) != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x8D7B54F2u), 0)
		    ->IsInherit(paf::ui::Text::TypeName())) {
		legalLink = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0x8D7B54F2u), 0));
	}

	if (addFundsBtn != NULL) {
		m_requiredFundsWidget = addFundsBtn;
		addFundsBtn->SetFocusDirectionOff(false);
		addFundsBtn->SetFocusDirectionWidget(2, addFundsBtn);
		addFundsBtn->SetFocusDirectionWidget(3, addFundsBtn);
	}

	if (backBtn != NULL) {
		backBtn->SetFocus(NULL);
		ScePafWidget_21125870(backBtn, 32);
		backBtn->AddEventListener(0x10000008,
					  new paf::ui::EventCBListener(OnBackClicked, this),
					  false);
	}

	if (confirmBtn != NULL) {
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				paf::wstring label(CheckoutPageBase::GetString(0xA941BC32u));
				CheckoutPageBase::SetWidgetText(confirmBtn, label, 0);
				break;
			}
		}

		confirmBtn->AddEventListener(0x10000008,
					     new paf::ui::EventCBListener(OnConfirmClicked, this),
					     false);
		confirmBtn->SetFocusDirectionWidget(3, confirmBtn);
		if (backBtn != NULL) {
			backBtn->SetFocusDirectionWidget(3, confirmBtn);
			confirmBtn->SetFocusDirectionWidget(2, backBtn);
		}
	}

	if (legalLink != NULL) {
		paf::wstring raw(CheckoutPageBase::GetString(0xB5E543A9u));
		paf::wstring formatted = CheckoutFormatBidiDate(raw);
		CheckoutPageBase::SetWidgetText(legalLink, formatted, 0);
		SetupTextLinkStyle(legalLink);
		legalLink->AddEventListener(0x10000003,
					    new paf::ui::EventCBListener(OnLegalLinkClicked, this),
					    true);
		if (confirmBtn != NULL)
			legalLink->SetFocusDirectionWidget(0, confirmBtn);
	}

	if ((g_checkoutApiType == 1 && (g_checkoutTaxDisplayMode & 1u) != 0) ||
	    (g_checkoutApiType == 2 && (g_checkoutTaxDisplayMode & 2u) != 0) ||
	    (g_checkoutApiType == 4 && (g_checkoutTaxDisplayMode & 4u) != 0) ||
	    (g_checkoutApiType == 3 && (g_checkoutTaxDisplayMode & 1u) != 0)) {
		if (itemCount == 1) {
			paf::Plugin::TemplateOpenParam openParam;
			CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x0787D946u),
								 openParam);
		} else {
			paf::Plugin::TemplateOpenParam openParam;
			CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0xD34E003Cu),
								 openParam);
		}
		paf::Plugin::TemplateOpenParam sepParam;
		CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x1BAFFE80u),
							 sepParam);
		widget = listBox->FindChild(paf::IDParam(0x264F39CAu), 0);
		if (widget != NULL)
			widget->SetName(paf::IDParam((uint32_t)0));
	}

	if (m_cartData->m_requiredFunds != 0) {
		bool hasTaxIncl = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			if ((*it)->isTaxIncluded) {
				hasTaxIncl = true;
				break;
			}
		}
		if (!hasTaxIncl) {
			bool hasPreorderItem = false;
			for (paf::vector<CheckoutCartItem *>::iterator it =
				     m_cartData->m_items.begin();
			     it != m_cartData->m_items.end(); ++it) {
				if (((*it)->itemFlags & 4u) != 0) {
					hasPreorderItem = true;
					break;
				}
			}
			if (!hasPreorderItem) {
				paf::Plugin::TemplateOpenParam openParam;
				CheckoutPageBase::s_plugin->TemplateOpen(
					listBox, paf::IDParam(0x5094BABBu), openParam);
				CheckoutPageBase::s_plugin->TemplateOpen(
					listBox, paf::IDParam(0x1BAFFE80u), openParam);
				widget = listBox->FindChild(paf::IDParam(0x264F39CAu), 0);
				if (widget != NULL)
					widget->SetName(paf::IDParam((uint32_t)0));
			}
		}
	}

	{
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x8232BEEAu),
							 openParam);
	}

	if (g_checkoutIsSubAccount) {
		m_requiredFundsWidget->Hide(0xFF, NULL, NULL, 0.0f);
		paf::ui::Widget *label = m_rootWidget->FindChild(paf::IDParam(0x02D3610Du), 0);
		if (label != NULL)
			label->Hide(0xFF, NULL, NULL, 0.0f);
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0xAD764639u),
							 openParam);
	} else {
		bool hasTaxIncl = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			if ((*it)->isTaxIncluded) {
				hasTaxIncl = true;
				break;
			}
		}
		if (hasTaxIncl) {
			m_requiredFundsWidget->Hide(0xFF, NULL, NULL, 0.0f);
			paf::ui::Widget *label =
				m_rootWidget->FindChild(paf::IDParam(0x02D3610Du), 0);
			if (label != NULL)
				label->Hide(0xFF, NULL, NULL, 0.0f);
			paf::Plugin::TemplateOpenParam openParam;
			CheckoutPageBase::s_plugin->TemplateOpen(
				listBox, paf::IDParam(0x7A664803u), openParam);
		} else {
			m_requiredFundsWidget->AddEventListener(
				0x10000008,
				new paf::ui::EventCBListener(OnAddFundsClicked, this), false);
			bool hasPreorderItem = false;
			for (paf::vector<CheckoutCartItem *>::iterator it =
				     m_cartData->m_items.begin();
			     it != m_cartData->m_items.end(); ++it) {
				if (((*it)->itemFlags & 4u) != 0) {
					hasPreorderItem = true;
					break;
				}
			}
			if (!hasPreorderItem) {
				paf::Plugin::TemplateOpenParam openParam;
				CheckoutPageBase::s_plugin->TemplateOpen(
					listBox, paf::IDParam(0x1BAFFE80u), openParam);
				widget = listBox->FindChild(paf::IDParam(0x264F39CAu), 0);
				if (widget != NULL)
					widget->SetName(paf::IDParam((uint32_t)0));
				CheckoutPageBase::s_plugin->TemplateOpen(
					listBox, paf::IDParam(0x1CBCB4D6u), openParam);
			}
		}
	}

	{
		paf::Plugin::TemplateOpenParam openParam;
		CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x74F51363u),
							 openParam);
	}

	for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
	     it != m_cartData->m_items.end(); ++it) {
		if (((*it)->itemFlags & 4u) != 0) {
			paf::ui::Widget *dateWidget =
				listBox->FindChild(paf::IDParam(0x73FC6C26u), 0);
			if (dateWidget != NULL) {
				paf::wstring fmt(CheckoutPageBase::GetString(0xBCCFF9A6u));
				paf::wstring startStr;
				paf::wstring endStr;
				SceRtcTick minExpiry;
				SceRtcTick maxRelease;
				for (int32_t i = 0; i < itemCount; ++i) {
					CheckoutCartItem *cur = m_cartData->m_items[i];
					if (i == 0) {
						minExpiry.tick = cur->expiryDate;
						maxRelease.tick = cur->releaseDate;
					} else {
						if (minExpiry.tick > cur->expiryDate)
							minExpiry.tick = cur->expiryDate;
						if (maxRelease.tick < cur->releaseDate)
							maxRelease.tick = cur->releaseDate;
					}
				}
				CheckoutFormatDateRange(&minExpiry, &maxRelease, &startStr,
							&endStr);
				paf::wstring out = MsgDialogFormat(
					fmt.c_str(), startStr.c_str(), endStr.c_str(), L"", L"",
					L"", L"", L"", L"", L"", L"", L"");
				CheckoutPageBase::SetWidgetText(dateWidget, out, 0);
			}
			break;
		}
	}

	if (!g_checkoutFundAmounts.empty()) {
		paf::ui::Widget *minFundWidget =
			m_rootWidget->FindChild(paf::IDParam(0xB4EF2CD6u), 0);
		paf::wstring fmt;
		if (g_checkoutSessionRegionFlag == 3)
			fmt = CheckoutPageBase::GetString(0x17B23E48u);
		else
			fmt = CheckoutPageBase::GetString(0x7E8ED575u);
		paf::wstring minPrice = CheckoutFormatPrice((int32_t)g_checkoutFundAmounts[0]);
		if (minFundWidget != NULL) {
			paf::wstring out = MsgDialogFormat(fmt.c_str(), minPrice.c_str(), L"", L"",
							   L"", L"", L"", L"", L"", L"", L"", L"");
			CheckoutPageBase::SetWidgetText(minFundWidget, out, 0);
		}
	}

	m_subtotalWidget = m_rootWidget->FindChild(paf::IDParam(0x6F5681E3u), 0);
	m_taxWidget = m_rootWidget->FindChild(paf::IDParam(0x0A436B58u), 0);
	m_totalWidget = m_rootWidget->FindChild(paf::IDParam(0x6C12CE33u), 0);
	m_discountWidget = m_rootWidget->FindChild(paf::IDParam(0xF7097C8Fu), 0);
	m_walletWidget = m_rootWidget->FindChild(paf::IDParam(0x903D87E7u), 0);

	OnUpdate();
}

CheckoutPage100::~CheckoutPage100()
{
}

void CheckoutPage100::Close(float delay)
{
	CheckoutPageBase::CancelCurrentJob();
	CheckoutPageBase::CancelImageRequests();

	paf::ui::ScrollView *scrollView = NULL;
	if (m_rootWidget->FindChild(paf::IDParam(0x55A3A4C0u), 0) != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x55A3A4C0u), 0)
		    ->IsInherit(paf::ui::ScrollView::TypeName())) {
		scrollView = static_cast<paf::ui::ScrollView *>(
			m_rootWidget->FindChild(paf::IDParam(0x55A3A4C0u), 0));
	}
	if (scrollView != NULL)
		scrollView->DeleteEventCallback(0x10000001, OnScrollEvent, this);

	if (delay > 0.0f) {
		paf::ui::Widget *dimmer = m_rootWidget->FindChild(paf::IDParam(0x4FFCDCD7u), 0);
		if (dimmer != NULL)
			PopTransition(dimmer, (paf::common::transition::Type)5, false, 0.0f);
	}
	CheckoutPageBase::Close(delay);
}

int32_t CheckoutPage100::UnusedStub()
{
	CheckoutSignInSubViewHandler *raw =
		new CheckoutPage100SubViewHandler(CheckoutPageBase::s_manager, this);
	CheckoutSignInSubView *sub = GetOrCreateSubDialog();
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> sp(raw);
	return sub->Open(sp);
}

int32_t CheckoutPage100::LoadRatingImage(paf::ui::Widget *widget, const paf::string &url,
					 bool keepAspect)
{
	int32_t status = 0;
	paf::intrusive_ptr<paf::graph::Surface> surf;

	if (url != "") {
		const paf::math::v4 *curSize = widget->GetSize(0);
		if (keepAspect) {
			surf = CheckoutPageBase::RequestImage(url.c_str(), 0,
							      (int32_t)curSize->extract_y(), 0.0f,
							      &status);
		} else {
			surf = CheckoutPageBase::RequestImage(url.c_str(),
							      (int32_t)curSize->extract_x(),
							      (int32_t)curSize->extract_y(), 0.0f,
							      &status);
		}
		if (surf.get() != NULL) {
			paf::math::v4 newSize((float)surf->GetWidth(), (float)surf->GetHeight(),
					      0.0f, 0.0f);
			widget->SetSize(newSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);
		}
	}

	if (status == 3 && surf.get() == NULL)
		surf = CheckoutPageBase::GetTexture(0xD1117ADCu);

	CheckoutPageBase::SetWidgetTexture(widget, surf, true);
	return status;
}

void CheckoutPage100::UpdateCartItems()
{
	int32_t itemCount = (int32_t)m_cartData->m_items.size();
	for (int32_t i = 0; i < itemCount; ++i) {
		CheckoutCartItem *item = m_cartData->m_items[i];
		paf::ui::Widget *titleWidget = m_titleWidgets[i];
		if (titleWidget != NULL) {
			float fontSize = (item->productName.length() > 40) ? 22.0f : 25.0f;
			if (titleWidget->IsInherit(paf::ui::Text::TypeName())) {
				paf::ui::Text *titleText =
					static_cast<paf::ui::Text *>(m_titleWidgets[i]);
				if (titleText != NULL)
					scePafWidgetSetFontSize(
						titleText, fontSize,
						(paf::graph::TextStyleAttribute)1, 0, 0);
			}
		}

		{
			paf::wstring name(item->productName.c_str());
			CheckoutPageBase::SetWidgetTextDirect(m_titleWidgets[i], name);
		}
		{
			paf::wstring sku(item->skuName.c_str());
			CheckoutPageBase::SetWidgetTextDirect(m_subtitleWidgets[i], sku);
		}
		{
			paf::wstring price = CheckoutFormatPrice((int32_t)item->skuPrice);
			CheckoutPageBase::SetWidgetTextDirect(m_priceWidgets[i], price);
		}
		{
			paf::string iconUrl(item->priceText.c_str());
			CheckoutPageBase::LoadWidgetImageWithFallback(m_iconWidgets[i], iconUrl,
								      true);
		}

		if (item->skuType == 2) {
			paf::wstring badge(L"");
			bool hasPrefix = true;
			if ((item->periodUnit & 5u) != 0)
				badge.append(CheckoutPageBase::GetString(0x9C8E360Au));
			else if ((item->periodUnit & 0xAu) != 0)
				badge.append(CheckoutPageBase::GetString(0x25078A44u));
			else
				hasPrefix = false;

			if (item->periodValue == 1) {
				if (hasPrefix)
					badge.append(paf::wstring(L" "));
				badge.append(CheckoutPageBase::GetString(0x67D5F57Du));
			} else if (item->periodValue == 2) {
				if (hasPrefix)
					badge.append(paf::wstring(L" "));
				badge.append(CheckoutPageBase::GetString(0x9243398Bu));
			}

			if (m_platformWidgets[i] != NULL)
				CheckoutPageBase::SetWidgetText(m_platformWidgets[i], badge, 0);
		} else {
			if (m_platformWidgets[i] != NULL) {
				paf::wstring empty(L"");
				CheckoutPageBase::SetWidgetText(m_platformWidgets[i], empty, 0);
			}
		}

		paf::ui::Widget *ratingIcon = m_ratingIconWidgets[i];
		if (item->skuType == 1) {
			if (ratingIcon != NULL) {
				bool keepDescAspect = (item->ratingSystem != 2);
				paf::string ratingUrl(item->contentId.c_str());
				int32_t status = LoadRatingImage(ratingIcon, ratingUrl, true);
				paf::ui::Widget *ratingText = m_ratingTextWidgets[i];
				if (status != 3 && status != 0) {
					if (ratingText != NULL) {
						paf::wstring empty(L"");
						CheckoutPageBase::SetWidgetTextDirect(ratingText,
										      empty);
					}
				} else if (ratingText != NULL) {
					paf::wstring desc(item->description.c_str());
					CheckoutPageBase::SetWidgetTextDirect(ratingText, desc);
				}

				for (int32_t k = 0; k < 9; ++k) {
					if (k >= (int32_t)item->entitlementIds.size() ||
					    (status != 3 && status != 0)) {
						paf::ui::Widget *descWidget =
							m_ratingDescWidgets[k][i];
						if (descWidget != NULL) {
							paf::intrusive_ptr<paf::graph::Surface>
								nullSurf;
							CheckoutPageBase::SetWidgetTexture(
								descWidget, nullSurf, true);
						}
					} else {
						paf::ui::Widget *descWidget =
							m_ratingDescWidgets[k][i];
						if (descWidget != NULL) {
							paf::string descUrl(
								item->entitlementIds[k].c_str());
							status = LoadRatingImage(descWidget,
										 descUrl,
										 keepDescAspect);
						}
					}
				}
			}
		} else {
			if (ratingIcon != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> nullSurf;
				CheckoutPageBase::SetWidgetTexture(ratingIcon, nullSurf, true);
			}
			if (m_ratingTextWidgets[i] != NULL) {
				paf::wstring empty(L"");
				CheckoutPageBase::SetWidgetTextDirect(m_ratingTextWidgets[i],
								      empty);
			}
			for (int32_t k = 0; k < 9; ++k) {
				if (m_ratingDescWidgets[k][i] != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> nullSurf;
					CheckoutPageBase::SetWidgetTexture(
						m_ratingDescWidgets[k][i], nullSurf, true);
				}
			}
		}
	}
}

void CheckoutPage100::UpdateScrollIndicator(paf::ui::ScrollView *scrollView)
{
	if (scrollView == NULL)
		return;

	paf::ui::Widget *indicator = m_rootWidget->FindChild(paf::IDParam(0x1BCD9CA1u), 0);
	if (indicator == NULL)
		return;

	paf::math::v2 focus = scrollView->GetViewFocus();
	const paf::math::v4 *size = scrollView->GetSize(0);
	if (size->extract_y() * -0.5f - focus.extract_y() > 0.0f)
		indicator->Show(0xFF, NULL, NULL, 0.0f);
	else
		indicator->Hide(0xFF, NULL, NULL, 0.0f);
}

void CheckoutPage100::OnAddFunds()
{
	if (CheckoutPageBase::s_busyJobCount == 0)
		UnusedStub();
}

void CheckoutPage100::OnConfirmPurchase()
{
	if (CheckoutPageBase::s_busyJobCount == 0)
		CheckoutProceedToPurchase(CheckoutPageBase::s_manager, CheckoutPageBase::s_plugin);
}

void CheckoutPage100::OnBack()
{
	if (CheckoutPageBase::s_busyJobCount == 0)
		CheckoutPageBase::NavigateToPage(0, 1);
}

void CheckoutPage100::OnLegalLink()
{
	CheckoutPageBase::NotifyPageReady();
}

void CheckoutPage100::OpenLegalDialog()
{
	int32_t step = 0;
	if (CheckoutPageBase::s_manager->m_storeXmlParser->HasLegalText(1) &&
	    m_cartData != NULL && m_cartData->m_taxAmount != 0) {
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			CheckoutCartItem *item = *it;
			if (!item->isPreorder && (item->itemFlags & 4u) == 0 &&
			    item->skuPrice != 0) {
				step = 1;
				break;
			}
		}
	}

	if (step == 0 && CheckoutPageBase::s_manager->m_storeXmlParser->HasLegalText(2) &&
	    m_cartData != NULL) {
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			if ((*it)->isPreorder) {
				step = 2;
				break;
			}
		}
	}

	if (step == 0 && CheckoutPageBase::s_manager->m_storeXmlParser->HasLegalText(3) &&
	    m_cartData != NULL) {
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				step = 3;
				break;
			}
		}
	}

	if (step == 0)
		return;

	CheckoutPage100LegalCallback *cb = new CheckoutPage100LegalCallback(
		CheckoutPageBase::s_manager, CheckoutPageBase::s_plugin, step);
	CheckoutPageBase::s_manager->m_pageController->PushCustomDialog(
		step, (int32_t)(intptr_t)cb);
}

bool CheckoutPage100::NeedsLegalDialog()
{
	if (m_cartData != NULL) {
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				if (CheckoutPageBase::s_manager->m_storeXmlParser->HasLegalText(3))
					return true;
				break;
			}
		}
	}

	if (m_cartData != NULL) {
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			if ((*it)->isPreorder) {
				if (CheckoutPageBase::s_manager->m_storeXmlParser->HasLegalText(2))
					return true;
				break;
			}
		}
	}

	if (m_cartData != NULL && m_cartData->m_taxAmount != 0) {
		for (paf::vector<CheckoutCartItem *>::iterator it = m_cartData->m_items.begin();
		     it != m_cartData->m_items.end(); ++it) {
			CheckoutCartItem *item = *it;
			if (!item->isPreorder && (item->itemFlags & 4u) == 0 &&
			    item->skuPrice != 0) {
				return CheckoutPageBase::s_manager->m_storeXmlParser->HasLegalText(
					1);
			}
		}
	}

	return false;
}

void CheckoutPage100::OnScrollEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData)
{
	(void)type;
	(void)e;
	paf::ui::ScrollView *sv = NULL;
	if (self != NULL &&
	    static_cast<paf::ui::Widget *>(self)->IsInherit(paf::ui::ScrollView::TypeName()))
		sv = static_cast<paf::ui::ScrollView *>(self);
	if (userData != NULL)
		static_cast<CheckoutPage100 *>(userData)->UpdateScrollIndicator(sv);
}

void CheckoutPage100::OnAddFundsClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	paf::thread::CallQueue::main_thread_callqueue.Enqueue("CheckoutAddFunds",
							      OnAddFundsDeferred, userData);
}

void CheckoutPage100::OnConfirmClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL) {
		CheckoutPage100 *page = static_cast<CheckoutPage100 *>(userData);
		if (page->NeedsLegalDialog())
			page->OpenLegalDialog();
		else
			page->OnConfirmPurchase();
	}
}

void CheckoutPage100::OnBackClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutPage100 *>(userData)->OnBack();
}

void CheckoutPage100::OnLegalLinkClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutPage100 *>(userData)->OnLegalLink();
}

void CheckoutPage100::OnAddFundsDeferred(void *userData)
{
	if (userData != NULL)
		static_cast<CheckoutPage100 *>(userData)->OnAddFunds();
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage100LegalCallback                                               */
/* -------------------------------------------------------------------------- */

int32_t CheckoutPage100LegalCallback::GetNextLegalStep(int32_t currentStep)
{
	if (currentStep == 1) {
		CheckoutCartData *cart = CheckoutGetCartData();
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if ((*it)->isPreorder) {
				if (m_manager->m_storeXmlParser->HasLegalText(2))
					return 2;
				break;
			}
		}
	} else if (currentStep != 2) {
		return 0;
	}

	CheckoutCartData *cart = CheckoutGetCartData();
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if (((*it)->itemFlags & 4u) != 0) {
			if (m_manager->m_storeXmlParser->HasLegalText(3))
				return 3;
			break;
		}
	}
	return 0;
}

void CheckoutPage100LegalCallback::OnAccept()
{
	if (m_manager == NULL)
		return;

	m_manager->m_pageController->PopToPage(0x100, -1, 1);
	int32_t nextStep = GetNextLegalStep(m_legalStep);
	if (nextStep != 0) {
		CheckoutPage100LegalCallback *cb =
			new CheckoutPage100LegalCallback(m_manager, m_plugin, nextStep);
		m_manager->m_pageController->PushCustomDialog(
			nextStep, (int32_t)(intptr_t)cb);
	} else {
		CheckoutProceedToPurchase(m_manager, m_plugin);
	}
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage100SubViewHandler                                              */
/* -------------------------------------------------------------------------- */

CheckoutPage100SubViewHandler::~CheckoutPage100SubViewHandler()
{
}

void CheckoutPage100SubViewHandler::OnResult(int32_t result, const paf::string &password)
{
	(void)password;
	if (result != 0)
		m_manager->ReportErrorWrapper(result);
	else
		m_manager->m_pageController->OpenPaymentEntryPage();
}

void CheckoutPage100SubViewHandler::OnCancel()
{
	paf::ui::Widget *btn = m_page->m_rootWidget->FindChild(paf::IDParam(0xE1572345u), 0);
	if (btn != NULL)
		btn->SetFocus(NULL);
	m_page->DestroySubDialog();
}

void CheckoutPage100SubViewHandler::OnClose()
{
	m_page->DestroySubDialog();
}
