/*
 * SceStoreCheckoutPlugin: Error Dialog (0x200), Legal Notice SubPage (0x103),
 * and SKU List Dialog (0x202) (0x81023064..0x810260D8).
 */
#include "checkout_page_subpages.h"

#include <std/new>
#include <std/stdio.h>
#include <std/string.h>
#include <widget/core/event.h>
#include <widget/w_box.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <vsh/cdlg/src/msg_dialog/msg_dialog_util.h>
#include "checkout_data.h"
#include "checkout_http.h"
#include "checkout_manager.h"
#include "checkout_util.h"

PAF_VECTOR_INLINE_DTOR(SceUInt32)

/* -------------------------------------------------------------------------- */
/* Error message lookup table (0x810A38F8, 64 entries)                        */
/* -------------------------------------------------------------------------- */

struct CheckoutErrorMessageEntry {
	uint32_t errorCode;
	uint32_t msgHash;
};

static const CheckoutErrorMessageEntry s_checkoutErrorMessages[64] = {
	{ 0x80102283u, 0x546E63C5u },
	{ 0x80102284u, 0x7626CC76u },
	{ 0x80102285u, 0x7817BD17u },
	{ 0x80102286u, 0x435D36BEu },
	{ 0x80102288u, 0xD5728300u },
	{ 0x80102289u, 0x7F4A477Fu },
	{ 0x8010228Bu, 0xA8CC07F6u },
	{ 0x8010228Cu, 0x7C20382Du },
	{ 0x801022A2u, 0xDC2FE7CBu },
	{ 0x801022A4u, 0xDC2FE7CBu },
	{ 0x801022A5u, 0xDC2FE7CBu },
	{ 0x801022A6u, 0xD284CD71u },
	{ 0x80551005u, 0xCBDA11BDu },
	{ 0x80551013u, 0xD9A6E756u },
	{ 0x8055101Bu, 0x6FF4BFE4u },
	{ 0x8055101Cu, 0x6FF4BFE4u },
	{ 0x8055101Du, 0x391BA5FAu },
	{ 0x8055101Fu, 0xD569869Bu },
	{ 0x80551020u, 0xD6E95551u },
	{ 0x80551021u, 0x3BB785E2u },
	{ 0x80551022u, 0x06B4C1E4u },
	{ 0x8055102Bu, 0xDDB985B6u },
	{ 0x8055102Au, 0x84A8F1B0u },
	{ 0x8055102Cu, 0x6273DCDFu },
	{ 0x8055102Du, 0x72A0AEA5u },
	{ 0x8055105Au, 0x3498373Eu },
	{ 0x8055102Fu, 0xDC2FE7CBu },
	{ 0x80551030u, 0xDC2FE7CBu },
	{ 0x80551031u, 0x7626CC76u },
	{ 0x80551032u, 0xC5C27BF9u },
	{ 0x80551033u, 0xDC2FE7CBu },
	{ 0x80551034u, 0xDC2FE7CBu },
	{ 0x80551035u, 0xDC2FE7CBu },
	{ 0x80551036u, 0x3BB785E2u },
	{ 0x80551038u, 0x3BB785E2u },
	{ 0x80551057u, 0x435D36BEu },
	{ 0x80551071u, 0x656B4005u },
	{ 0x80550F16u, 0xD679B275u },
	{ 0x801022A7u, 0x50538183u },
	{ 0x801022A8u, 0xC0D2FA55u },
	{ 0x801022A9u, 0x0B9F6FA3u },
	{ 0x801022AAu, 0xD86752E2u },
	{ 0x80558350u, 0x50538183u },
	{ 0x80558228u, 0x50538183u },
	{ 0x8010382Du, 0xC0D2FA55u },
	{ 0x808F048Bu, 0x0B9F6FA3u },
	{ 0x808F0460u, 0x2F91F6E4u },
	{ 0x808A0384u, 0x2F91F6E4u },
	{ 0x80103A01u, 0x14CAE26Fu },
	{ 0x80103A02u, 0xD86752E2u },
	{ 0x80103A19u, 0x3D47B979u },
	{ 0x80103A07u, 0xA078FAF0u },
	{ 0x80103A47u, 0x26FCB046u },
	{ 0x80103A38u, 0x2F828A7Bu },
	{ 0x80103A21u, 0x2F828A7Bu },
	{ 0x80103A3Bu, 0xD09E6F9Du },
	{ 0x80103A41u, 0xC5A15D9Du },
	{ 0x80103A42u, 0xA07D67EFu },
	{ 0x8010228Eu, 0x77F396A2u },
	{ 0x80105022u, 0x69350AA6u },
	{ 0x80105053u, 0x69350AA6u },
	{ 0x80559409u, 0x048E6010u },
	{ 0x8055940Au, 0x048E6010u },
	{ 0x80558355u, 0x34931D1Du },
};

/* -------------------------------------------------------------------------- */
/* Legal Notice document table (0x810A3BAC, 7 entries) & static layout params */
/* -------------------------------------------------------------------------- */

struct CheckoutLegalDocEntry {
	const char *docName;
	uint32_t titleHash;
	uint32_t buttonHash;
};

static const CheckoutLegalDocEntry s_checkoutLegalDocs[7] = {
	{ "tosua",         0x4815B842u, 0x9DAB8330u },
	{ "privacy",       0x7E704BABu, 0x39D808A0u },
	{ "about",         0x1723102Fu, 0xE70644D0u },
	{ "health",        0x201547ACu, 0x740B9D4Au },
	{ "rating",        0x948B73A1u, 0x921454B2u },
	{ "copyright",     0x8D0F2B24u, 0xDA351259u },
	{ "softwareusage", 0xA1FE21AAu, 0x0B2328A1u },
};

static const paf::math::v4 s_legalRichTextPos(49.0f, -40.0f, 0.0f, 0.0f);
static const paf::math::v4 s_legalRichTextSize(868.0f, 424.0f, 0.0f, 0.0f);
static const paf::math::v4 s_legalRichTextColor(0.82f, 0.824f, 0.847f, 1.0f);

/* -------------------------------------------------------------------------- */
/* CheckoutPage200Listener (0x810A8368 / 0x810A8380)                          */
/* -------------------------------------------------------------------------- */

class CheckoutPage200Listener : public CommonGuiDialogHandler,
				public CommonGuiLayoutDialogOpenHandler {
public:
	explicit CheckoutPage200Listener(CheckoutPage200 *page) : m_page(page) {}
	virtual ~CheckoutPage200Listener() {}

	virtual void operator()(int dialogId, int buttonId)
	{
		(void)dialogId;
		if (buttonId == 2 || buttonId == 4)
			m_page->OnBack();
	}

	virtual void operator()(SceInt32 id)
	{
		(void)id;
	}

private:
	CheckoutPage200 *m_page;
};

/* -------------------------------------------------------------------------- */
/* CheckoutPage200 (0x81023064..0x81024094)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage200::CheckoutPage200()
	: CheckoutPageBase(0x70161365u, -1),
	  m_sessionData(CheckoutGetSessionData()),
	  m_dialogId(-1),
	  m_handled(false)
{
	CommonGuiMessageDialogParam param;
	*(paf::math::v4 *)param.bgColor = CheckoutPageBase::s_manager->m_bgColor;
	*(paf::math::v4 *)param.dimmerColor = CheckoutPageBase::s_manager->m_dimmerColor;
	param.type = (SceInt32)m_sessionData->state;
	param.defaultButton = 2;
	param.buttonCount = 2;
	param.option.flags = 11;

	paf::wstring msg(L"");
	for (uint32_t i = 0; i < 64; ++i) {
		if (m_sessionData->state == s_checkoutErrorMessages[i].errorCode) {
			msg = CheckoutPageBase::GetString(s_checkoutErrorMessages[i].msgHash);
			int32_t err = (int32_t)m_sessionData->state;
			switch ((uint32_t)err) {
			case 0x80102288u: {
				paf::wstring sz = CheckoutFormatSize(m_sessionData->serverTime);
				msg = MsgDialogFormat(msg.c_str(), sz.c_str(), L"", L"", L"", L"",
						      L"", L"", L"", L"", L"", L"");
				break;
			}
			case 0x80102289u:
			case 0x8010228Bu:
			case 0x8010228Cu:
				m_sessionData->isOnline = true;
				break;
			case 0x8055101Fu: {
				paf::wstring maxStr =
					CheckoutFormatPrice((int32_t)g_checkoutCurrencyMaxFund);
				msg = MsgDialogFormat(msg.c_str(), maxStr.c_str(), L"", L"", L"",
						      L"", L"", L"", L"", L"", L"", L"");
				break;
			}
			case 0x80551020u: {
				paf::wstring firstPriceStr =
					CheckoutFormatPrice((int32_t)m_sessionData->ctxId);
				paf::wstring secondPriceStr =
					CheckoutFormatPrice((int32_t)m_sessionData->sessionId);
				msg = MsgDialogFormat(msg.c_str(), firstPriceStr.c_str(),
						      secondPriceStr.c_str(), L"", L"", L"", L"",
						      L"", L"", L"", L"", L"");
				break;
			}
			case 0x801022A5u:
				if (CheckoutPageBase::GetDialogType() == 5 &&
				    (int32_t)g_checkoutFlags < 0) {
					m_sessionData->isOnline = true;
				}
				break;
			case 0x801022A7u:
			case 0x801022A9u: {
				paf::wstring cnt =
					CheckoutIntToWstring((int)m_sessionData->currencyDecimals);
				msg = MsgDialogFormat(msg.c_str(), cnt.c_str(), L"", L"", L"", L"",
						      L"", L"", L"", L"", L"", L"");
				m_sessionData->isOnline = true;
				break;
			}
			case 0x801022AAu:
				param.type = (SceInt32)0x80010013u;
				if (CheckoutPageBase::GetDialogType() != 5) {
					msg.append(paf::wstring(L"\n\n") +
						   CheckoutPageBase::GetString(0x7F4A477Fu));
				}
				m_sessionData->isOnline = true;
				break;
			case 0x80558350u:
			case 0x80558228u: {
				paf::wstring cnt =
					CheckoutIntToWstring((int)m_sessionData->currencyDecimals);
				if (m_sessionData->hasTicket)
					msg = CheckoutPageBase::GetString(0xF454BE52u);
				msg = MsgDialogFormat(msg.c_str(), cnt.c_str(), L"", L"", L"", L"",
						      L"", L"", L"", L"", L"", L"");
				m_sessionData->isOnline = true;
				break;
			}
			case 0x801022A8u:
			case 0x8010382Du: {
				paf::wstring cnt =
					CheckoutIntToWstring((int)m_sessionData->currencyDecimals);
				if (m_sessionData->currencyDecimals > 3) {
					if (m_sessionData->hasTicket)
						msg = CheckoutPageBase::GetString(0x83EC0C83u);
					else
						msg = CheckoutPageBase::GetString(0x40299134u);
				} else {
					if (m_sessionData->hasTicket)
						msg = CheckoutPageBase::GetString(0x6E0F89DDu);
					else
						msg = CheckoutPageBase::GetString(0xC0D2FA55u);
				}
				msg = MsgDialogFormat(msg.c_str(), cnt.c_str(), L"", L"", L"", L"",
						      L"", L"", L"", L"", L"", L"");
				m_sessionData->isOnline = true;
				break;
			}
			case 0x808F048Bu: {
				paf::wstring cnt =
					CheckoutIntToWstring((int)m_sessionData->currencyDecimals);
				if (m_sessionData->hasTicket)
					msg = CheckoutPageBase::GetString(0x05429023u);
				msg = MsgDialogFormat(msg.c_str(), cnt.c_str(), L"", L"", L"", L"",
						      L"", L"", L"", L"", L"", L"");
				m_sessionData->isOnline = true;
				break;
			}
			case 0x808F0460u:
			case 0x808A0384u:
				if (CheckoutPageBase::GetDialogType() != 5) {
					msg.append(paf::wstring(L"\n\n") +
						   CheckoutPageBase::GetString(0x7F4A477Fu));
				}
				break;
			case 0x80103A01u: {
				paf::wstring sz = CheckoutFormatSize(m_sessionData->serverTime);
				msg = MsgDialogFormat(msg.c_str(), sz.c_str(), L"", L"", L"", L"",
						      L"", L"", L"", L"", L"", L"");
				if (CheckoutPageBase::GetDialogType() != 5 &&
				    (g_checkoutDialogType != 3 ||
				     (g_checkoutFlags & 0x10000000u) == 0)) {
					msg.append(paf::wstring(L"\n\n") +
						   CheckoutPageBase::GetString(0x7F4A477Fu));
				}
				m_sessionData->isOnline = true;
				break;
			}
			case 0x80103A19u:
				if (CheckoutPageBase::GetDialogType() != 5 &&
				    (g_checkoutDialogType != 3 ||
				     (g_checkoutFlags & 0x10000000u) == 0)) {
					msg.append(paf::wstring(L"\n\n") +
						   CheckoutPageBase::GetString(0x7F4A477Fu));
				}
				msg.append(paf::wstring(L"\n\n"));
				for (paf::vector<CheckoutSecureWString>::iterator it =
					     m_sessionData->skuList.begin();
				     it != m_sessionData->skuList.end(); ++it) {
					msg.append(paf::wstring(it->c_str()) + paf::wstring(L"\n"));
				}
				m_sessionData->isOnline = true;
				break;
			case 0x8010228Eu:
			case 0x80103A02u:
			case 0x80103A07u:
			case 0x80103A21u:
			case 0x80103A38u:
			case 0x80103A3Bu:
			case 0x80103A41u:
			case 0x80103A42u:
			case 0x80103A47u:
				if (CheckoutPageBase::GetDialogType() != 5 &&
				    (g_checkoutDialogType != 3 ||
				     (g_checkoutFlags & 0x10000000u) == 0)) {
					msg.append(paf::wstring(L"\n\n") +
						   CheckoutPageBase::GetString(0x7F4A477Fu));
				}
				m_sessionData->isOnline = true;
				break;
			default:
				break;
			}
			break;
		}
	}

	param.title.format = msg;
	CheckoutPage200Listener *listener = new CheckoutPage200Listener(this);
	if (listener != NULL) {
		m_dialogId = SceCommonGuiDialog_A6422883(
			CheckoutPageBase::s_plugin, &param, listener,
			reinterpret_cast<CommonGuiMessageDialogOpenHandler *>(
				static_cast<CommonGuiLayoutDialogOpenHandler *>(listener)));
	}
}

CheckoutPage200::~CheckoutPage200()
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
}

void CheckoutPage200::OnBack()
{
	if (m_handled)
		return;
	m_handled = true;

	uint32_t err = m_sessionData->state;
	bool forceAbort = false;
	int32_t result = 0;

	switch (err) {
	case 0x80102282u:
		result = (int32_t)0x80102202u;
		forceAbort = true;
		break;
	case 0x80551005u:
	case 0x8055101Bu:
	case 0x8055101Cu:
	case 0x8055101Du:
		result = (int32_t)0x80102203u;
		forceAbort = true;
		break;
	case 0x80102289u:
	case 0x80103A01u:
	case 0x80103A02u:
	case 0x80103A07u:
	case 0x80103A19u:
	case 0x80103A47u:
		if (g_checkoutMode != 0x100 && CheckoutPageBase::GetDialogType() != 5 &&
		    (g_checkoutDialogType != 3 || (g_checkoutFlags & 0x10000000u) == 0)) {
			result = 3;
		}
		break;
	case 0x8010228Bu:
	case 0x8010228Cu:
		result = 0;
		break;
	default: {
		uint32_t facility = (err >> 16) & 0xFFFu;
		if (facility == 0x41u) {
			result = (int32_t)0x80102201u;
			forceAbort = true;
		} else if (facility == 0x55u) {
			result = (int32_t)0x80102203u;
		} else {
			result = (int32_t)0x80102201u;
		}
		break;
	}
	}

	if (g_checkoutSdkVersion < 0x02000000u || g_checkoutDialogType != 12 ||
	    g_checkoutMode != 0x100) {
		if (m_sessionData->errorCode > 0) {
			char buf[64];
			sce_paf_snprintf(buf, sizeof(buf), "&err=%08x&choice=y",
					 m_sessionData->state);
			CheckoutPageBase::SendAnalyticsEvent(m_sessionData->errorCode, buf);
		}
	}

	if (forceAbort || m_sessionData->isOnline)
		CheckoutPageBase::Abort(result);
	else
		CheckoutPageBase::NavigateToPage(0, result);
}

/* -------------------------------------------------------------------------- */
/* CheckoutLegalSubPage helpers (JobItem & EventListeners)                    */
/* -------------------------------------------------------------------------- */

class CheckoutLegalDocJob : public paf::job::JobItem {
public:
	explicit CheckoutLegalDocJob(CheckoutLegalSubPage *page)
		: paf::job::JobItem("JobLegalNoticePage", NULL), m_page(page)
	{
	}
	virtual ~CheckoutLegalDocJob() {}

	virtual int Run()
	{
		void *buf = NULL;
		uint32_t size = 0;
		int32_t ret = m_page->m_httpClient->Get(m_page->m_currentUrl.c_str(), &buf, &size,
							NULL, true);
		if (ret >= 0) {
			m_page->m_docBuffer = static_cast<char *>(buf);
			m_page->m_docSize = size;
		}
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (m_page != NULL)
			m_page->m_job.reset();
		m_page->OnJobFinished(this, result);
	}

private:
	CheckoutLegalSubPage *m_page;
};

class CheckoutLegalButtonListener : public paf::ui::EventCBListener {
public:
	CheckoutLegalButtonListener(CheckoutLegalSubPage *page, int32_t docIndex)
		: paf::ui::EventCBListener(NULL, NULL), m_page(page), m_docIndex(docIndex)
	{
	}
	virtual ~CheckoutLegalButtonListener() {}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_killed)
			return -1;
		if (m_page != NULL)
			m_page->OpenDocument(m_docIndex);
		return 0;
	}

private:
	CheckoutLegalSubPage *m_page;
	int32_t m_docIndex;
};

class CheckoutLegalFocusListener : public paf::ui::EventListener {
public:
	typedef void (CheckoutLegalSubPage::*Callback)();

	CheckoutLegalFocusListener(CheckoutLegalSubPage *page, Callback cb)
		: m_page(page), m_cb(cb)
	{
	}
	virtual ~CheckoutLegalFocusListener() {}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_killed)
			return (int32_t)0x80AF4101u;
		(m_page->*m_cb)();
		return 0;
	}

private:
	CheckoutLegalSubPage *m_page;
	Callback m_cb;
};

/* -------------------------------------------------------------------------- */
/* CheckoutLegalSubPage (0x81024094..0x81025F1C)                              */
/* -------------------------------------------------------------------------- */

void CheckoutLegalSubPage::OpenDocument(int32_t docIndex)
{
	paf::ui::Widget *container = m_rootWidget->FindChild(paf::IDParam(0xA32B0B38u), 0);
	if (container == NULL)
		return;

	paf::Plugin::TemplateOpenParam openParam;
	CheckoutPageBase::s_plugin->TemplateOpen(container, paf::IDParam(0x12B99991u), openParam);

	paf::ui::Widget *docPlane = m_rootWidget->FindChild(paf::IDParam(0xDC124804u), 0);
	if (docPlane == NULL)
		return;

	paf::ui::Widget *backBtn = m_rootWidget->FindChild(paf::IDParam(0xA0478214u), 0);
	if (backBtn != NULL)
		ScePafWidget_44B22ACA(backBtn, (paf::common::transition::Type)13, 0.0f,
				      NULL, NULL);

	paf::ui::Text *titleText = NULL;
	if (m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0) != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0)
		    ->IsInherit(paf::ui::Text::TypeName())) {
		titleText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0));
	}
	if (titleText != NULL) {
		CheckoutPageBase::SetWidgetTextByHash(titleText,
						      s_checkoutLegalDocs[docIndex].titleHash, 0);
		scePafWidgetSetFontSize(titleText, 30.0f, (paf::graph::TextStyleAttribute)1, 0, 0);
		titleText->SetLayoutAttribute((paf::graph::TextLayoutAttribute)13, true);
		titleText->SetLayoutAttribute((paf::graph::TextLayoutAttribute)15, false);
		titleText->AddEventListener(0x00100004,
					    new paf::ui::EventCBListener(OnTitleLayout, this),
					    true);
		titleText->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}

	m_furlStack->Push(docPlane);
	m_docIndex = docIndex;
	OnUpdate();
}

CheckoutLegalSubPage::CheckoutLegalSubPage(int32_t priority)
	: CheckoutPageBase(0xE71ED69Cu, priority),
	  m_richText(NULL),
	  m_docBuffer(NULL),
	  m_docSize(0),
	  m_httpClient(NULL),
	  m_job(),
	  m_currentUrl(paf::string("")),
	  m_docIndex(0),
	  m_furlStack(NULL),
	  m_closeFlags(0)
{
	ScePafWidget_42C5A4D4(m_rootWidget, 0, 0);
	m_job.reset();
	m_httpClient = new CheckoutHttpClient();

	paf::ui::Widget *menuPlane = m_rootWidget->FindChild(paf::IDParam(0x0C5B61D4u), 0);
	if (menuPlane != NULL)
		ScePafWidget_00AA6519(menuPlane);

	for (uint32_t i = 0; i < 7; ++i) {
		uint32_t btnHash = s_checkoutLegalDocs[i].buttonHash;
		paf::ui::Widget *btn = m_rootWidget->FindChild(paf::IDParam(btnHash), 0);
		if (btn == NULL)
			continue;

		if (g_checkoutSessionRegionFlag != 2 && btnHash == 0x0B2328A1u) {
			paf::ui::Box *listBox = NULL;
			if (m_rootWidget->FindChild(paf::IDParam(0xAA64FEBFu), 0) != NULL &&
			    m_rootWidget->FindChild(paf::IDParam(0xAA64FEBFu), 0)
				    ->IsInherit(paf::ui::Box::TypeName())) {
				listBox = static_cast<paf::ui::Box *>(
					m_rootWidget->FindChild(paf::IDParam(0xAA64FEBFu), 0));
			}
			if (listBox != NULL) {
				listBox->AddToExclusiveList(btn);
				btn->DestroyWidget();
				continue;
			}
		}

		btn->AddEventListener(0x10000008, new CheckoutLegalButtonListener(this, (int32_t)i),
				      false);
	}

	paf::ui::Box *listBox = NULL;
	if (m_rootWidget->FindChild(paf::IDParam(0xAA64FEBFu), 0) != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0xAA64FEBFu), 0)
		    ->IsInherit(paf::ui::Box::TypeName())) {
		listBox = static_cast<paf::ui::Box *>(
			m_rootWidget->FindChild(paf::IDParam(0xAA64FEBFu), 0));
	}
	if (listBox != NULL) {
		paf::math::v4 childrenInfo = listBox->GetChildrenInfo();
		paf::ui::ScrollView *sv = NULL;
		if (m_rootWidget->FindChild(paf::IDParam(0x3CFC2650u), 0) != NULL &&
		    m_rootWidget->FindChild(paf::IDParam(0x3CFC2650u), 0)
			    ->IsInherit(paf::ui::ScrollView::TypeName())) {
			sv = static_cast<paf::ui::ScrollView *>(
				m_rootWidget->FindChild(paf::IDParam(0x3CFC2650u), 0));
		}
		if (sv != NULL) {
			paf::math::v4 curSize = *sv->GetSize(0);
			if (childrenInfo.extract_y() < curSize.extract_y()) {
				curSize.set_y(childrenInfo.extract_y());
				sv->SetSize(curSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);
				sv->UpdateSize();
			}
		}
	}

	paf::ui::Widget *backBtn = m_rootWidget->FindChild(paf::IDParam(0xA0478214u), 0);
	if (backBtn != NULL) {
		backBtn->AddEventListener(0x10000008,
					  new paf::ui::EventCBListener(OnBackClicked, this), false);
		backBtn->AddEventListener(
			0x00040005,
			new CheckoutLegalFocusListener(this, &CheckoutLegalSubPage::FocusCloseButton),
			true);
		backBtn->Hide(0xFF, NULL, NULL, 0.0f);
	}

	paf::ui::Widget *closeBtn = m_rootWidget->FindChild(paf::IDParam(0x4636D869u), 0);
	if (closeBtn != NULL) {
		closeBtn->AddEventListener(0x10000008,
					   new paf::ui::EventCBListener(OnCloseClicked, this),
					   false);
	}

	m_furlStack = new FurlStack(false);
	if (m_furlStack != NULL)
		m_furlStack->SetUseOverlay(true);

	paf::ui::Widget *rootPlane = m_rootWidget->FindChild(paf::IDParam(0x0C5B61D4u), 0);
	if (rootPlane != NULL)
		m_furlStack->Push(rootPlane);

	paf::ui::Widget *docPlane = m_rootWidget->FindChild(paf::IDParam(0xDC124804u), 0);
	if (docPlane != NULL)
		docPlane->Hide(0xFF, NULL, NULL, 0.0f);
}

CheckoutLegalSubPage::~CheckoutLegalSubPage()
{
	if (m_furlStack != NULL)
		delete m_furlStack;
	if (m_httpClient != NULL)
		delete m_httpClient;
}

void CheckoutLegalSubPage::CancelJob()
{
	if (m_job.get() != NULL && !m_job->IsCanceled()) {
		m_httpClient->Abort();
		m_job->Cancel();
		m_job.reset();
	}
}

void CheckoutLegalSubPage::Close(float delay)
{
	CheckoutPageBase::CancelImageRequests();
	if (delay > 0.0f) {
		m_closeFlags |= 1u;
		m_rootWidget->AddEventListener(
			0x00100002, new paf::ui::EventCBListener(OnFadeOutFinished, this), false);
		ScePafWidget_5A9793B0(m_rootWidget, delay);
	}

	paf::Plugin::PageCloseParam closeParam;
	CheckoutPageBase::s_plugin->PageClose(m_pageId, closeParam);

	if (m_job.get() != NULL) {
		m_closeFlags |= 2u;
		CancelJob();
	}
	if (m_closeFlags == 0)
		delete this;
}

void CheckoutLegalSubPage::LoadItemImage(int32_t index)
{
	if (m_richText->GetItemWidget(index) == NULL)
		return;

	paf::string url("");
	m_richText->GetItemUrl(index, url);
	if (url != "") {
		int32_t status = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			CheckoutPageBase::RequestImage(url.c_str(), 0, 0, 1.0f, &status);
		if (status == 3 && surf.get() == NULL)
			surf = CheckoutPageBase::GetTexture(0xD1117ADCu);
		if (surf.get() != NULL)
			m_richText->SetTexture(surf, index, 0);
	}
}

void CheckoutLegalSubPage::LoadHtmlImageSize(int32_t index)
{
	paf::math::v4 size(0.0f, 0.0f, 0.0f, 0.0f);
	m_richText->GetHtmlImageSize(index, size);
	if (size.extract_x() == 0.0f || size.extract_y() == 0.0f) {
		paf::string url("");
		m_richText->GetImageUrl(index, url);
		if (url != "") {
			int32_t status = 0;
			paf::intrusive_ptr<paf::graph::Surface> surf =
				CheckoutPageBase::RequestImage(url.c_str(), 0, 0, 1.0f, &status);
			if (status == 3 && surf.get() == NULL)
				surf = CheckoutPageBase::GetTexture(0xD1117ADCu);
			if (surf.get() != NULL) {
				size.set_x((float)surf->GetWidth());
				size.set_y((float)surf->GetHeight());
				m_richText->SetImageSize(index, size);
			}
		}
	} else {
		size.set_x((float)(int32_t)size.extract_x());
		size.set_y((float)(int32_t)size.extract_y());
		m_richText->SetImageSize(index, size);
	}
}

void CheckoutLegalSubPage::UpdateFocusLinks()
{
	paf::ui::Widget *closeBtn = m_rootWidget->FindChild(paf::IDParam(0x4636D869u), 0);
	paf::ui::Widget *backBtn = m_rootWidget->FindChild(paf::IDParam(0xA0478214u), 0);
	if (closeBtn != NULL && backBtn != NULL) {
		closeBtn->SetFocusDirectionWidget(1, backBtn);
		backBtn->SetFocusDirectionWidget(0, closeBtn);
		if (m_richText != NULL) {
			closeBtn->SetFocusDirectionWidget(3, m_richText);
			backBtn->SetFocusDirectionWidget(3, m_richText);
			m_richText->SetFocusDirectionWidget(2, backBtn);
		}
	}
}

void CheckoutLegalSubPage::SetupRichText(const char *text, uint32_t len, const paf::math::v4 &pos,
					 const paf::math::v4 &size, const paf::math::v4 &color,
					 float marginX, bool flag)
{
	paf::ui::Widget *docPlane = m_rootWidget->FindChild(paf::IDParam(0xDC124804u), 0);
	if (docPlane == NULL)
		return;

	if (m_richText == NULL) {
		m_richText = new paf::ui::RichText(docPlane, NULL);
		if (m_richText == NULL)
			return;
		m_richText->m_alloc = CheckoutAlloc;
		m_richText->m_free = CheckoutFree;
		m_richText->m_builder_count = 2;
		m_richText->AddEventListener(
			paf::ui::RichText::CB_RICH_TEXT_REQ_IMG_SIZE,
			new paf::ui::EventCBListener(OnRichTextReqImgSize, this), true);
		m_richText->AddEventListener(
			paf::ui::RichText::CB_RICH_TEXT_SCROLL_IN,
			new paf::ui::EventCBListener(OnRichTextScrollIn, this), true);
		m_richText->SetPos(pos, NULL, 0, 0x10000, 0.0f, NULL, NULL);
		m_richText->SetSize(size, NULL, 0, 0x10004, 0.0f, NULL, NULL);
		m_richText->m_color = color;
		m_richText->m_line_spacing = 1.0f;
		m_richText->m_margin_x = marginX;
		m_richText->m_reserved_byte0 = flag;
		m_richText->m_margin_width = 98.0f;
		m_richText->m_no_image_size = true;
		m_richText->m_no_list_type = true;
		m_richText->SetCText(text, len);
		UpdateFocusLinks();
	}

	paf::graph::DrawObj *drawObj = m_richText->GetDrawObj(0);
	if (drawObj != NULL) {
		paf::math::v4 clearColor(0.0f, 0.0f, 0.0f, 0.0f);
		drawObj->SetColor(clearColor);
	}

	for (int32_t i = 0; i < (int32_t)m_richText->m_images.size(); ++i)
		LoadHtmlImageSize(i);
	for (int32_t i = 0; i < (int32_t)m_richText->m_items.size(); ++i)
		LoadItemImage(i);
}

void CheckoutLegalSubPage::OnUpdate()
{
	if (m_job.get() != NULL) {
		CancelJob();
		return;
	}

	char url[512];
	sce_paf_snprintf(url, sizeof(url),
			 "http://legaldoc.dl.playstation.net/ps3-eula/psn/%s_%s_%s.html",
			 g_checkoutSessionCountry, s_checkoutLegalDocs[m_docIndex].docName,
			 g_checkoutSessionLanguage);

	if (sce_paf_strcmp(url, m_currentUrl.c_str()) == 0) {
		SetupRichText(m_docBuffer, m_docSize, s_legalRichTextPos, s_legalRichTextSize,
			      s_legalRichTextColor, 3.0f, true);
		return;
	}

	CheckoutPageBase::CancelImageRequests();
	if (m_richText != NULL) {
		m_richText->DestroyWidget();
		m_richText = NULL;
	}

	m_currentUrl = paf::string(url);
	paf::common::SharedPtr<paf::job::JobItem> job(new CheckoutLegalDocJob(this));
	m_job = job;
	if (CheckoutPageBase::s_manager != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> ref(m_job);
		CheckoutPageBase::s_manager->EnqueueJob(ref);
	}
}

void CheckoutLegalSubPage::OnRichTextReqImgSize(int32_t type, paf::ui::Handler *self,
						paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	static_cast<CheckoutLegalSubPage *>(userData)->LoadHtmlImageSize(e->m_data[0]);
}

void CheckoutLegalSubPage::OnRichTextScrollIn(int32_t type, paf::ui::Handler *self,
					      paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	static_cast<CheckoutLegalSubPage *>(userData)->LoadItemImage(e->m_data[0]);
}

void CheckoutLegalSubPage::OnBack()
{
	CheckoutPageBase::CancelImageRequests();
	paf::ui::Widget *popped = m_furlStack->Pop();
	if (popped != NULL) {
		if (m_richText != NULL) {
			m_richText->DestroyWidget();
			m_richText = NULL;
		}
		popped->DestroyWidget();
		m_currentUrl = paf::string("");
	}

	paf::ui::Text *titleText = NULL;
	if (m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0) != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0)
		    ->IsInherit(paf::ui::Text::TypeName())) {
		titleText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0));
	}
	if (titleText != NULL) {
		paf::wstring empty(L"");
		CheckoutPageBase::SetWidgetText(titleText, empty, 0);
	}

	paf::ui::Widget *backBtn = m_rootWidget->FindChild(paf::IDParam(0xA0478214u), 0);
	if (backBtn != NULL)
		ScePafWidget_F1176ACC(backBtn, (paf::common::transition::Type)13, 0.0f,
				      NULL, NULL);
}

void CheckoutLegalSubPage::AdjustTitleFontSize()
{
	paf::ui::Text *titleText = NULL;
	if (m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0) != NULL &&
	    m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0)
		    ->IsInherit(paf::ui::Text::TypeName())) {
		titleText = static_cast<paf::ui::Text *>(
			m_rootWidget->FindChild(paf::IDParam(0x7842D6A4u), 0));
	}
	if (titleText != NULL) {
		uint32_t lineCount = 0;
		titleText->GetLineCount(lineCount);
		if (lineCount > 1)
			scePafWidgetSetFontSize(titleText, 26.0f,
						(paf::graph::TextStyleAttribute)1, 0, 0);
		else
			titleText->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}
}

void CheckoutLegalSubPage::FocusCloseButton()
{
	paf::ui::Widget *closeBtn = m_rootWidget->FindChild(paf::IDParam(0x4636D869u), 0);
	if (closeBtn != NULL)
		closeBtn->SetFocus(NULL);
}

void CheckoutLegalSubPage::OnJobFinished(paf::job::JobItem *job, int32_t result)
{
	(void)result;
	if (job->IsCanceled()) {
		m_currentUrl = paf::string("");
	} else if (m_closeFlags == 0) {
		OnUpdate();
	}

	if (m_docBuffer != NULL) {
		CheckoutFree(m_docBuffer);
		m_docBuffer = NULL;
		m_docSize = 0;
	}

	if (m_closeFlags != 0) {
		m_closeFlags &= ~2u;
		if (m_closeFlags == 0)
			delete this;
	}
}

void CheckoutLegalSubPage::OnBackClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutLegalSubPage *>(userData)->OnBack();
}

void CheckoutLegalSubPage::OnCloseClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL) {
		if (CheckoutPageBase::s_busyJobCount != 0) {
			static_cast<CheckoutLegalSubPage *>(userData)->CancelJob();
		} else {
			CheckoutPageBase::CloseCurrentPage();
			if (CheckoutPageBase::GetDialogType() == 9)
				CheckoutPageBase::NavigateToPage(1, 1);
		}
	}
}

void CheckoutLegalSubPage::OnTitleLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (userData != NULL)
		static_cast<CheckoutLegalSubPage *>(userData)->AdjustTitleFontSize();
}

void CheckoutLegalSubPage::OnFadeOutFinished(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutLegalSubPage *page = static_cast<CheckoutLegalSubPage *>(userData);
	page->m_closeFlags &= ~1u;
	if (page->m_closeFlags == 0)
		delete page;
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage202 (0x81025F1C..0x810260D8)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage202::CheckoutPage202()
	: CheckoutConfirmDialogBase(false, 0, 0, 1)
{
	paf::wstring body(L"");
	paf::wstring title(L"StoreCheckoutDialog SKU ID List");
	const char **skus = g_checkoutSkuIdList;
	uint32_t count = g_checkoutSkuIdCount;

	for (uint32_t i = 0; i < count; ++i) {
		paf::string skuUtf8(skus[i]);
		body.append(CheckoutUtf8ToWstring(skuUtf8));
		body.append(L"\n");
	}
	OpenDialog(0, body, title);
}

void CheckoutPage202::OnAccept()
{
	CheckoutPageBase::NavigateToPage(0, -1);
	CheckoutPageBase::s_manager->StartJob(0);
}
