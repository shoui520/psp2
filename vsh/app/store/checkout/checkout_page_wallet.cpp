/*
 * SceStoreCheckoutPlugin: Wallet & Funding pages
 * CheckoutPage204, CheckoutPage405, CheckoutPage404, CheckoutPage403,
 * CheckoutPage401, CheckoutPage400.
 */
#include "checkout_page_wallet.h"

#include <std/new>
#include <common/encoded_string.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <vsh/app/shell/popup_list.h>
#include <vsh/cdlg/src/msg_dialog/msg_dialog_util.h>
#include "checkout_data.h"
#include "checkout_manager.h"
#include "checkout_page_controller.h"
#include "checkout_psm_xml.h"
#include "checkout_util.h"

/* -------------------------------------------------------------------------- */
/* CheckoutPage204 (0x810195E4..0x81019850)                                   */
/* -------------------------------------------------------------------------- */

class CheckoutPage204SubViewHandler : public CheckoutSignInSubViewHandler {
public:
	CheckoutPage204SubViewHandler(CheckoutManager *manager, CheckoutPage204 *page)
		: m_manager(manager), m_page(page)
	{
	}
	virtual ~CheckoutPage204SubViewHandler() {}

	virtual void OnResult(int32_t result, const paf::string &password)
	{
		(void)password;
		if (result != 0)
			m_manager->ReportErrorWrapper(result);
		else
			m_manager->m_pageController->OpenPaymentEntryPage();
	}

	virtual void OnCancel()
	{
		m_page->DestroySubDialog();
	}

	virtual void OnClose()
	{
		m_page->DestroySubDialog();
	}

private:
	CheckoutManager *m_manager;
	CheckoutPage204 *m_page;
};

CheckoutPage204::CheckoutPage204()
	: CheckoutConfirmDialogBase(false, 0, 0, 1)
{
	paf::wstring title(L"");
	paf::wstring msg(CheckoutPageBase::GetString(0x6C04DFF8u));
	OpenDialog(3, msg, title);
}

void CheckoutPage204::OnAccept()
{
	UnusedStub();
}

int32_t CheckoutPage204::UnusedStub()
{
	CheckoutSignInSubViewHandler *raw =
		new CheckoutPage204SubViewHandler(CheckoutPageBase::s_manager, this);
	CheckoutSignInSubView *sub = GetOrCreateSubDialog();
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> sp(raw);
	return sub->Open(sp);
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage405 (0x81019850..0x81019E20)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage405::CheckoutPage405()
	: CheckoutPageBase(0xFE64AE2Fu, -1)
{
	m_legalData = CheckoutGetLegalData();

	paf::ui::Widget *msgWidget = m_rootWidget->FindChild(paf::IDParam(0x4A1E1B1Eu), 0);
	paf::ui::Widget *noteWidget = m_rootWidget->FindChild(paf::IDParam(0x4270ED8Cu), 0);

	paf::wstring fmt(CheckoutPageBase::GetString(0x1F0C5D21u));
	paf::wstring priceStr = CheckoutFormatPrice((int32_t)m_legalData->flags);
	fmt = MsgDialogFormat(fmt.c_str(), priceStr.c_str(), m_legalData->bodyText.c_str(),
			      m_legalData->headerText.c_str(), L"", L"", L"", L"", L"", L"", L"",
			      L"");

	paf::wstring suffix(CheckoutPageBase::GetString(0x66E36966u));
	if ((g_checkoutSessionAccountFlags & 0x4000u) == 0) {
		if (g_checkoutSessionRegionFlag != 3)
			suffix = CheckoutPageBase::GetString(0x807B0147u);
		noteWidget->Hide(0xFF, NULL, NULL, 0.0f);
	}

	fmt.append(paf::wstring(L"\n\n") + suffix);
	CheckoutPageBase::SetWidgetText(msgWidget, fmt, 0);

	paf::ui::Widget *w = m_rootWidget->FindChild(paf::IDParam(0x61DD1AD2u), 0);
	paf::ui::Text *linkText = NULL;
	if (w != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x61DD1AD2u), 0)->IsInherit(paf::ui::Text::TypeName())) {
		linkText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0x61DD1AD2u), 0));
	}
	if (linkText != NULL) {
		paf::wstring label(CheckoutPageBase::GetString(0xB5E543A9u));
		paf::wstring bidi = CheckoutFormatBidiDate(label);
		CheckoutPageBase::SetWidgetText(linkText, bidi, 0);
		SetupTextLinkStyle(linkText);
		linkText->AddEventListener(0x10000003,
					   new paf::ui::EventCBListener(OnLinkEvent, this), true);
	}
}

void CheckoutPage405::OnUpdate()
{
}

void CheckoutPage405::PageActivate()
{
	CheckoutPageBase::PageActivate();
}

void CheckoutPage405::OnBack()
{
	if (g_checkoutBackDisabled == 0)
		CheckoutPageBase::NavigateToPage(0, 1);
}

void CheckoutPage405::OnLinkClick()
{
	CheckoutPageBase::NotifyPageReady();
}

void CheckoutPage405::OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage405 *>(userData)->OnLinkClick();
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage404 (0x81019E20..0x8101A778)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage404::CheckoutPage404()
	: CheckoutPageBase(0x639E0FBBu, -1)
{
	m_legalData = CheckoutGetLegalData();

	paf::ui::Widget *balWidget = m_rootWidget->FindChild(paf::IDParam(0x168E816Fu), 0);
	CheckoutPageBase::SetWidgetText(balWidget, CheckoutFormatPrice((int32_t)m_legalData->state), 0);

	paf::ui::Widget *w = m_rootWidget->FindChild(paf::IDParam(0x847FAC2Au), 0);
	paf::ui::Text *linkText = NULL;
	if (w != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x847FAC2Au), 0)->IsInherit(paf::ui::Text::TypeName())) {
		linkText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0x847FAC2Au), 0));
	}
	if (linkText != NULL) {
		paf::wstring label(CheckoutPageBase::GetString(0xB5E543A9u));
		paf::wstring bidi = CheckoutFormatBidiDate(label);
		CheckoutPageBase::SetWidgetText(linkText, bidi, 0);
		SetupTextLinkStyle(linkText);
		linkText->AddEventListener(0x10000003,
					   new paf::ui::EventCBListener(OnLinkEvent, this), true);
	}

	paf::ui::Widget *bw = m_rootWidget->FindChild(paf::IDParam(0x816BA6CCu), 0);
	paf::ui::Button *amtBtn = NULL;
	if (bw != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x816BA6CCu), 0)->IsInherit(paf::ui::Button::TypeName())) {
		amtBtn = static_cast<paf::ui::Button *>(
			m_rootWidget->FindChild(paf::IDParam(0x816BA6CCu), 0));
	}
	if (amtBtn != NULL) {
		amtBtn->AddEventListener(0x10000008,
					 new paf::ui::EventCBListener(OnAmountButtonEvent, this),
					 false);
		amtBtn->SetFocus(NULL);
	}

	paf::ui::Widget *amtWidget = m_rootWidget->FindChild(paf::IDParam(0x816BA6CCu), 0);
	CheckoutPageBase::SetWidgetText(
		amtWidget, CheckoutFormatPrice((int32_t)m_legalData->flags), 0);
}

CheckoutPage404::~CheckoutPage404()
{
	shellPopupListClose(0);
	CheckoutPageBase::CancelImageRequests();
}

void CheckoutPage404::OnUpdate()
{
}

void CheckoutPage404::PageActivate()
{
	CheckoutPageBase::PageActivate();
}

void CheckoutPage404::OnBack()
{
	CheckoutDestroyLegalData();
	CheckoutPageBase::NavigateToPage(0, 1);
}

void CheckoutPage404::OnLinkClick()
{
	CheckoutPageBase::NotifyPageReady();
}

void CheckoutPage404::OpenAmountPopup()
{
	ShellPopupListParam param(0, CheckoutPageBase::s_plugin);
	param.title = CheckoutPageBase::s_plugin->GetString(paf::IDParam(0xE7F9D07Cu));

	int32_t sel = -1;
	int32_t count = (int32_t)m_legalData->entries.size();
	for (int32_t i = 0; i < count; i++) {
		if (m_legalData->flags == m_legalData->entries[i]) {
			sel = i;
			break;
		}
	}
	param.focus = sel;
	param.SetCloseCallback(OnAmountSelected, this);

	for (paf::vector<uint32_t>::iterator it = m_legalData->entries.begin();
	     it != m_legalData->entries.end(); ++it) {
		param.texts.push_back(CheckoutFormatPrice((int32_t)*it));
	}

	shellPopupListOpen(&param, 0, 0);
}

void CheckoutPage404::OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage404 *>(userData)->OnLinkClick();
}

void CheckoutPage404::OnAmountButtonEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutPage404 *>(userData)->OpenAmountPopup();
}

void CheckoutPage404::OnAmountSelected(int index, void *userData)
{
	if (index >= 0) {
		CheckoutPage404 *self = static_cast<CheckoutPage404 *>(userData);
		self->m_legalData->flags = self->m_legalData->entries[index];
		paf::ui::Widget *amtWidget =
			self->m_rootWidget->FindChild(paf::IDParam(0x816BA6CCu), 0);
		CheckoutPageBase::SetWidgetText(
			amtWidget, CheckoutFormatPrice((int32_t)self->m_legalData->flags), 0);
	}
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage403 (0x8101A778..0x8101AAF4)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage403::CheckoutPage403()
	: CheckoutPageBase(0xA66DDFBDu, -1)
{
	m_detailData = CheckoutGetDetailData();

	const wchar_t *fmt = CheckoutPageBase::GetString(0x6471E28Fu);
	paf::wstring priceStr = CheckoutFormatPrice((int32_t)m_detailData->state);
	paf::ui::Widget *msgWidget = m_rootWidget->FindChild(paf::IDParam(0x3828B5F5u), 0);
	paf::wstring formatted =
		MsgDialogFormat(fmt, priceStr.c_str(), L"", L"", L"", L"", L"", L"", L"", L"",
				L"", L"");
	CheckoutPageBase::SetWidgetText(msgWidget, formatted, 0);

	paf::ui::Widget *w = m_rootWidget->FindChild(paf::IDParam(0xFA3E244Au), 0);
	paf::ui::Text *linkText = NULL;
	if (w != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0xFA3E244Au), 0)->IsInherit(paf::ui::Text::TypeName())) {
		linkText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0xFA3E244Au), 0));
	}
	if (linkText != NULL) {
		paf::wstring label(CheckoutPageBase::GetString(0xB5E543A9u));
		paf::wstring bidi = CheckoutFormatBidiDate(label);
		CheckoutPageBase::SetWidgetText(linkText, bidi, 0);
		SetupTextLinkStyle(linkText);
		linkText->AddEventListener(0x10000003,
					   new paf::ui::EventCBListener(OnLinkEvent, this), true);
	}
}

void CheckoutPage403::OnUpdate()
{
}

void CheckoutPage403::PageActivate()
{
	CheckoutPageBase::PageActivate();
}

void CheckoutPage403::OnConfirm()
{
	CheckoutPageBase::StartJob(13);
}

void CheckoutPage403::OnBack()
{
	if (g_checkoutBackDisabled == 0)
		CheckoutPageBase::NavigateToPage(0, 1);
}

void CheckoutPage403::OnLinkClick()
{
	CheckoutPageBase::NotifyPageReady();
}

void CheckoutPage403::OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage403 *>(userData)->OnLinkClick();
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage402 (0x8101AAF4..0x8101C83C)                                   */
/* -------------------------------------------------------------------------- */

static inline paf::ui::TextBox *FindVoucherTextBox(paf::ui::Widget *root, uint32_t hash)
{
	paf::ui::Widget *w = root->FindChild(paf::IDParam(hash), 0);
	if (w != NULL &&
	    root->FindChild(paf::IDParam(hash), 0)->IsInherit(paf::ui::TextBox::TypeName())) {
		return static_cast<paf::ui::TextBox *>(root->FindChild(paf::IDParam(hash), 0));
	}
	return NULL;
}

CheckoutPage402::CheckoutPage402()
	: CheckoutPageBase(0x0B675126u, -1)
{
	m_detailData = CheckoutGetDetailData();

	paf::ui::TextBox *box1 = FindVoucherTextBox(m_rootWidget, 0xE1F36013u);
	if (box1 != NULL) {
		box1->SetMaxLength(4);
		box1->SetEditMode(1);
		paf::ui::TextBox::ImeParam ime;
		ime.type = 1;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *,
							  uint32_t)>(ScePafWidget_48D5B0D2);
		box1->SetImeParam(ime);
		box1->AddEventListener(0x1000000C,
				       new paf::ui::EventCBListener(OnBox1Changed, this), false);
		box1->AddEventListener(0x1000000B,
				       new paf::ui::EventCBListener(OnBox1Enter, this), false);
		box1->SetFocus(NULL);
		box1->BeginEdit();
	}

	paf::ui::TextBox *box2 = FindVoucherTextBox(m_rootWidget, 0x7AACFBDDu);
	if (box2 != NULL) {
		box2->SetMaxLength(4);
		box2->SetEditMode(1);
		paf::ui::TextBox::ImeParam ime;
		ime.type = 1;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *,
							  uint32_t)>(ScePafWidget_48D5B0D2);
		box2->SetImeParam(ime);
		box2->AddEventListener(0x1000000C,
				       new paf::ui::EventCBListener(OnBox2Changed, this), false);
		box2->AddEventListener(0x1000000B,
				       new paf::ui::EventCBListener(OnBox2Enter, this), false);
	}

	paf::ui::TextBox *box3 = FindVoucherTextBox(m_rootWidget, 0x4165F3DBu);
	if (box3 != NULL) {
		box3->SetMaxLength(4);
		box3->SetEditMode(1);
		paf::ui::TextBox::ImeParam ime;
		ime.type = 1;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *,
							  uint32_t)>(ScePafWidget_48D5B0D2);
		box3->SetImeParam(ime);
		box3->AddEventListener(0x1000000C,
				       new paf::ui::EventCBListener(OnBox3Changed, this), false);
		box3->AddEventListener(0x1000000B,
				       new paf::ui::EventCBListener(OnBox3Enter, this), false);
	}

	paf::ui::Widget *w = m_rootWidget->FindChild(paf::IDParam(0xEB949217u), 0);
	paf::ui::Text *linkText = NULL;
	if (w != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0xEB949217u), 0)->IsInherit(paf::ui::Text::TypeName())) {
		linkText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0xEB949217u), 0));
	}
	if (linkText != NULL) {
		paf::wstring label(CheckoutPageBase::GetString(0xB5E543A9u));
		paf::wstring bidi = CheckoutFormatBidiDate(label);
		CheckoutPageBase::SetWidgetText(linkText, bidi, 0);
		SetupTextLinkStyle(linkText);
		linkText->AddEventListener(0x10000003,
					   new paf::ui::EventCBListener(OnLinkEvent, this), true);
	}
}

void CheckoutPage402::OnUpdate()
{
	paf::ui::Widget *box1 = m_rootWidget->FindChild(paf::IDParam(0xE1F36013u), 0);
	paf::ui::Widget *box2 = m_rootWidget->FindChild(paf::IDParam(0x7AACFBDDu), 0);
	paf::ui::Widget *box3 = m_rootWidget->FindChild(paf::IDParam(0x4165F3DBu), 0);

	CheckoutPageBase::SetWidgetTextUtf8(box1, paf::string(m_detailData->title.c_str()), 0);
	CheckoutPageBase::SetWidgetTextUtf8(box2, paf::string(m_detailData->subtitle.c_str()), 0);
	CheckoutPageBase::SetWidgetTextUtf8(box3, paf::string(m_detailData->description.c_str()), 0);

	if (IsCodeComplete()) {
		CheckoutPageBase::WebViewActivate();
		CheckoutPageBase::WebViewClose();
	} else {
		CheckoutPageBase::WebViewInactivate();
		if (m_detailData->title.length() != 4 && box1 != NULL) {
			box1->SetFocus(NULL);
		} else if (m_detailData->subtitle.length() != 4 && box1 != NULL) {
			box2->SetFocus(NULL);
		} else if (m_detailData->description.length() != 4 && box1 != NULL) {
			box3->SetFocus(NULL);
		}
	}
}

void CheckoutPage402::PageActivate()
{
	OnUpdate();
	CheckoutPageBase::PageActivate();
}

void CheckoutPage402::OnConfirm()
{
	CheckoutPageBase::StartJob(12);
}

void CheckoutPage402::OnBack()
{
	if (g_checkoutBackDisabled != 0) {
		CheckoutPageBase::CancelCurrentJob();
		return;
	}
	CheckoutDestroyDetailData();
	CheckoutPageBase::NavigateToPage(0, 1);
}

void CheckoutPage402::OnLinkClick()
{
	CheckoutPageBase::NotifyPageReady();
}

bool CheckoutPage402::IsCodeComplete()
{
	return m_detailData->title.length() == 4 &&
	       m_detailData->subtitle.length() == 4 &&
	       m_detailData->description.length() == 4;
}

void CheckoutPage402::OnBox1Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	paf::wstring text;
	CheckoutPage402 *page = static_cast<CheckoutPage402 *>(userData);
	if (page == NULL)
		return;
	paf::ui::TextBox *box1 = FindVoucherTextBox(page->m_rootWidget, 0xE1F36013u);
	paf::ui::TextBox *box2 = FindVoucherTextBox(page->m_rootWidget, 0x7AACFBDDu);
	if (box1 != NULL) {
		box1->GetString(text);
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, text, 2);
		page->m_detailData->title =
			CheckoutToUpper(paf::string(ScePafMisc_A7C6AF5C(&enc)));
		if (text.length() == 4 && box2 != NULL) {
			box2->SetFocus(NULL);
			box2->BeginEdit();
		}
		page->OnUpdate();
		ScePafMisc_B45A7521(&enc);
	}
}

void CheckoutPage402::OnBox2Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	paf::wstring text;
	CheckoutPage402 *page = static_cast<CheckoutPage402 *>(userData);
	if (page == NULL)
		return;
	paf::ui::TextBox *box2 = FindVoucherTextBox(page->m_rootWidget, 0x7AACFBDDu);
	paf::ui::TextBox *box3 = FindVoucherTextBox(page->m_rootWidget, 0x4165F3DBu);
	if (box2 != NULL) {
		box2->GetString(text);
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, text, 2);
		page->m_detailData->subtitle =
			CheckoutToUpper(paf::string(ScePafMisc_A7C6AF5C(&enc)));
		if (text.length() == 4 && box3 != NULL) {
			box3->SetFocus(NULL);
			box3->BeginEdit();
		}
		page->OnUpdate();
		ScePafMisc_B45A7521(&enc);
	}
}

void CheckoutPage402::OnBox3Changed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	paf::wstring firstPart, secondPart, thirdPart;
	CheckoutPage402 *page = static_cast<CheckoutPage402 *>(userData);
	if (page == NULL)
		return;
	paf::ui::TextBox *box1 = FindVoucherTextBox(page->m_rootWidget, 0xE1F36013u);
	paf::ui::TextBox *box2 = FindVoucherTextBox(page->m_rootWidget, 0x7AACFBDDu);
	paf::ui::TextBox *box3 = FindVoucherTextBox(page->m_rootWidget, 0x4165F3DBu);
	if (box1 != NULL && box2 != NULL && box3 != NULL) {
		box1->GetString(firstPart);
		box2->GetString(secondPart);
		box3->GetString(thirdPart);
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, thirdPart, 2);
		page->m_detailData->description =
			CheckoutToUpper(paf::string(ScePafMisc_A7C6AF5C(&enc)));
		if (firstPart.length() == 4 && secondPart.length() == 4 && thirdPart.length() == 4)
			box3->EndEdit();
		page->OnUpdate();
		ScePafMisc_B45A7521(&enc);
	}
}

void CheckoutPage402::OnBox1Enter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage402 *page = static_cast<CheckoutPage402 *>(userData);
	if (page != NULL) {
		paf::ui::TextBox *box = FindVoucherTextBox(page->m_rootWidget, 0xE1F36013u);
		if (box != NULL)
			box->EndEdit();
	}
}

void CheckoutPage402::OnBox2Enter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage402 *page = static_cast<CheckoutPage402 *>(userData);
	if (page != NULL) {
		paf::ui::TextBox *box = FindVoucherTextBox(page->m_rootWidget, 0x7AACFBDDu);
		if (box != NULL)
			box->EndEdit();
	}
}

void CheckoutPage402::OnBox3Enter(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutPage402 *page = static_cast<CheckoutPage402 *>(userData);
	if (page != NULL) {
		paf::ui::TextBox *box = FindVoucherTextBox(page->m_rootWidget, 0x4165F3DBu);
		if (box != NULL)
			box->EndEdit();
	}
}

void CheckoutPage402::OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage402 *>(userData)->OnLinkClick();
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage401 (0x8101C83C..0x8101CB68)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage401::CheckoutPage401()
	: CheckoutPageBase(0xE10E1A9Bu, -1)
{
	m_billingData = CheckoutGetBillingData();

	paf::ui::Widget *balWidget = m_rootWidget->FindChild(paf::IDParam(0x59A0F257u), 0);
	CheckoutPageBase::SetWidgetText(
		balWidget, CheckoutFormatPrice((int32_t)m_billingData->state), 0);

	paf::ui::Widget *w = m_rootWidget->FindChild(paf::IDParam(0x87EDE08Au), 0);
	paf::ui::Text *linkText = NULL;
	if (w != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x87EDE08Au), 0)->IsInherit(paf::ui::Text::TypeName())) {
		linkText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0x87EDE08Au), 0));
	}
	if (linkText != NULL) {
		paf::wstring label(CheckoutPageBase::GetString(0xB5E543A9u));
		paf::wstring bidi = CheckoutFormatBidiDate(label);
		CheckoutPageBase::SetWidgetText(linkText, bidi, 0);
		SetupTextLinkStyle(linkText);
		linkText->AddEventListener(0x10000003,
					   new paf::ui::EventCBListener(OnLinkEvent, this), true);
	}
}

void CheckoutPage401::OnBack()
{
	if (g_checkoutBackDisabled != 0)
		CheckoutPageBase::CancelCurrentJob();
	else
		CheckoutPageBase::NavigateToPage(0, 1);
}

void CheckoutPage401::OnLinkClick()
{
	CheckoutPageBase::NotifyPageReady();
}

void CheckoutPage401::OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage401 *>(userData)->OnLinkClick();
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage400 (0x8101CB68..0x8101D3CC)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage400::CheckoutPage400()
	: CheckoutPageBase(0xC56ECED3u, -1)
{
	paf::ui::Widget *listBox = m_rootWidget->FindChild(paf::IDParam(0x50565362u), 0);
	paf::ui::Button *firstBtn = NULL;

	if ((g_checkoutPaymentMethodFlags & 1u) != 0) {
		paf::Plugin::TemplateOpenParam tp;
		CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x0B6A1649u), tp);
		paf::ui::Widget *w = listBox->FindChild(paf::IDParam(0x7FDE801Cu), 0);
		paf::ui::Button *btn = NULL;
		if (w != NULL &&
		    listBox->FindChild(paf::IDParam(0x7FDE801Cu), 0)->IsInherit(paf::ui::Button::TypeName())) {
			btn = static_cast<paf::ui::Button *>(
				listBox->FindChild(paf::IDParam(0x7FDE801Cu), 0));
		}
		if (btn != NULL) {
			btn->m_name.SetIDHash(0);
			paf::wstring lbl(CheckoutPageBase::GetString(0x58E76F35u));
			btn->SetString(lbl);
			btn->AddEventListener(0x10000008,
					      new paf::ui::EventCBListener(OnCreditCardEvent, this),
					      true);
			firstBtn = btn;
		}
	}

	if ((g_checkoutPaymentMethodFlags & 2u) != 0) {
		paf::Plugin::TemplateOpenParam tp;
		CheckoutPageBase::s_plugin->TemplateOpen(listBox, paf::IDParam(0x0B6A1649u), tp);
		paf::ui::Widget *w = listBox->FindChild(paf::IDParam(0x7FDE801Cu), 0);
		paf::ui::Button *btn = NULL;
		if (w != NULL &&
		    listBox->FindChild(paf::IDParam(0x7FDE801Cu), 0)->IsInherit(paf::ui::Button::TypeName())) {
			btn = static_cast<paf::ui::Button *>(
				listBox->FindChild(paf::IDParam(0x7FDE801Cu), 0));
		}
		if (btn != NULL) {
			btn->m_name.SetIDHash(0);
			paf::wstring lbl(CheckoutPageBase::GetString(0x202DD141u));
			btn->SetString(lbl);
			btn->AddEventListener(
				0x10000008, new paf::ui::EventCBListener(OnPrepaidCardEvent, this),
				true);
		}
		if (firstBtn == NULL)
			firstBtn = btn;
	}

	if (firstBtn != NULL)
		firstBtn->SetFocus(NULL);

	paf::ui::Widget *w = m_rootWidget->FindChild(paf::IDParam(0xAA169493u), 0);
	paf::ui::Text *linkText = NULL;
	if (w != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0xAA169493u), 0)->IsInherit(paf::ui::Text::TypeName())) {
		linkText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0xAA169493u), 0));
	}
	if (linkText != NULL) {
		paf::wstring label(CheckoutPageBase::GetString(0xB5E543A9u));
		paf::wstring bidi = CheckoutFormatBidiDate(label);
		CheckoutPageBase::SetWidgetText(linkText, bidi, 0);
		SetupTextLinkStyle(linkText);
		linkText->AddEventListener(0x10000003,
					   new paf::ui::EventCBListener(OnLinkEvent, this), true);
	}
}

void CheckoutPage400::OnUpdate()
{
}

void CheckoutPage400::PageActivate()
{
	CheckoutPageBase::WebViewSetVisible(false);
	OnUpdate();
	CheckoutPageBase::PageActivate();
}

void CheckoutPage400::OnBack()
{
	if (g_checkoutBackDisabled != 0)
		CheckoutPageBase::CancelCurrentJob();
	else
		CheckoutPageBase::NavigateToPage(0, 1);
}

void CheckoutPage400::OnLinkClick()
{
	CheckoutPageBase::NotifyPageReady();
}

void CheckoutPage400::OnSelectMethod(int32_t method)
{
	if (g_checkoutBackDisabled != 0)
		return;
	if (method == 0)
		CheckoutPageBase::StartJob(14);
	else if (method == 1)
		CheckoutPageBase::RequestPageAction(0x402);
}

void CheckoutPage400::OnLinkEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage400 *>(userData)->OnLinkClick();
}

void CheckoutPage400::OnCreditCardEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage400 *>(userData)->OnSelectMethod(0);
}

void CheckoutPage400::OnPrepaidCardEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	static_cast<CheckoutPage400 *>(userData)->OnSelectMethod(1);
}
