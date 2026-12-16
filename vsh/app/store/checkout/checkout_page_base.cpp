/*
 * SceStoreCheckoutPlugin: CheckoutPageBase & UI helper utilities
 * (0x8102629A..0x81027DC4).
 */
#include "checkout_page_base.h"

#include <std/new>
#include <std/string.h>
#include <framework.h>
#include <graphics/text/text_style.h>
#include <timer/timer.h>
#include <widget/w_dialog.h>
#include <widget/w_scene.h>
#include "checkout_job_manager.h"
#include "checkout_manager.h"
#include "checkout_page_controller.h"
#include "checkout_string.h"
#include "checkout_util.h"

struct CheckoutLegalLangEntry {
	const char *lang;
	paf::IDParam id;
};

struct CheckoutLegalCountryEntry {
	const char *country;
	const CheckoutLegalLangEntry *langs;
};

paf::Plugin *CheckoutPageBase::s_plugin = NULL;
CheckoutManager *CheckoutPageBase::s_manager = NULL;
int32_t CheckoutPageBase::s_dialogId = -1;
int32_t CheckoutPageBase::s_busyJobCount = 0;
bool CheckoutPageBase::s_uiFlag = false;

static CheckoutLegalLangEntry s_legalCz[] = {
	{ "en", paf::IDParam((uint32_t)0x719E4273u) },
	{ NULL, paf::IDParam() },
};

static CheckoutLegalLangEntry s_legalHu[] = {
	{ "en", paf::IDParam((uint32_t)0x9CF72ABDu) },
	{ NULL, paf::IDParam() },
};

static CheckoutLegalLangEntry s_legalPl[] = {
	{ "en", paf::IDParam((uint32_t)0x8D4166C2u) },
	{ "pl", paf::IDParam((uint32_t)0xF6302672u) },
	{ NULL, paf::IDParam() },
};

static CheckoutLegalLangEntry s_legalRo[] = {
	{ "en", paf::IDParam((uint32_t)0x2B54F0C3u) },
	{ NULL, paf::IDParam() },
};

static CheckoutLegalLangEntry s_legalSk[] = {
	{ "en", paf::IDParam((uint32_t)0x71D208BAu) },
	{ NULL, paf::IDParam() },
};

static const CheckoutLegalCountryEntry s_legalTable[5] = {
	{ "cz", s_legalCz },
	{ "hu", s_legalHu },
	{ "pl", s_legalPl },
	{ "ro", s_legalRo },
	{ "sk", s_legalSk },
};

class CheckoutCallbackBase {
public:
	virtual ~CheckoutCallbackBase() {}
};

CheckoutPageBase::CheckoutPageBase(uint32_t pageIdHash, int32_t priority)
	: m_pageId("")
{
	paf::Plugin::PageOpenParam param;
	if (priority >= 0)
		param.overwrite_draw_priority = priority;
	m_pageId.SetIDHash(pageIdHash);
	if (s_plugin != NULL) {
		s_plugin->PageOpen(m_pageId, param);
		m_rootWidget = s_plugin->PageRoot(m_pageId);
	}
	m_pageFlags = -1;
	m_subDialog = NULL;
}

void CheckoutPageBase::Close(float delay)
{
	DestroySubDialog();
	if (m_pageFlags != -1) {
		int32_t dlgId = m_pageFlags;
		m_pageFlags = -1;
		SceCommonGuiDialog_BC311DC0(dlgId);
	}
	bool deleteNow = true;
	if (delay > 0.0f) {
		deleteNow = false;
		m_rootWidget->AddEventListener(
			0x100002,
			new paf::ui::EventCBListener(DeleteCallbackData, this),
			false);
		ScePafWidget_5A9793B0(m_rootWidget, delay);
	}
	if (s_plugin != NULL) {
		paf::Plugin::PageCloseParam param;
		s_plugin->PageClose(m_pageId, param);
	}
	if (deleteNow)
		delete this;
}

void CheckoutPageBase::PageActivate()
{
	if (s_plugin != NULL)
		s_plugin->PageActivate(m_pageId);
}

void CheckoutPageBase::PageInactivate()
{
	if (s_plugin != NULL)
		s_plugin->PageInactivate(m_pageId);
}

void CheckoutPageBase::ShowPageFade(float duration)
{
	m_rootWidget->Hide(0xFF, NULL, NULL, 0.0f);
	m_rootWidget->Show(0xFF, new paf::Timer(duration * 0.3f, paf::Timer::FUNC_QUAD_IN), NULL,
			   duration * 0.7f);
}

float CheckoutPageBase::PushTransition(paf::ui::Widget *widget,
				       paf::common::transition::Type type,
				       bool autoDelete, float delay)
{
	paf::ui::Widget *target = widget;
	if (target == NULL)
		target = m_rootWidget;
	return ScePafCommon_6CF3A3C8(delay, target, type, autoDelete, false);
}

float CheckoutPageBase::ShowDialogTransition(paf::ui::Widget *unused,
					     paf::common::transition::Type type,
					     bool autoDelete, float delay)
{
	(void)unused;
	paf::ui::Widget *dialog = m_rootWidget->FindChild(paf::IDParam((uint32_t)0x55A3A4C0u), 0);
	paf::ui::Widget *box = m_rootWidget->FindChild(paf::IDParam((uint32_t)0x4A7D36DDu), 0);
	float dur = ScePafCommon_6CF3A3C8(delay, box, type, autoDelete, false);

	paf::ui::Widget *child = dialog->FindChild(paf::IDParam((uint32_t)0x28BE1C5Cu), 0);
	if (child != NULL)
		child->Hide(0xFF, NULL, NULL, 0.0f);

	child = dialog->FindChild(paf::IDParam((uint32_t)0x083630C3u), 0);
	if (child != NULL)
		child->Hide(0xFF, NULL, NULL, 0.0f);

	child = dialog->FindChild(paf::IDParam((uint32_t)0x8D7B54F2u), 0);
	if (child != NULL)
		child->Hide(0xFF, NULL, NULL, 0.0f);

	dialog->SetTimerListener(0x1000000, dur, new paf::ui::EventCBListener(OnDialogTimer, NULL));
	return dur;
}

float CheckoutPageBase::PopTransition(paf::ui::Widget *widget,
				      paf::common::transition::Type type,
				      bool autoDelete, float delay)
{
	paf::ui::Widget *target = widget;
	if (target == NULL)
		target = m_rootWidget;
	return ScePafCommon_B48C9BDC(delay, target, type, autoDelete, false);
}

float CheckoutPageBase::HideDialogTransition(paf::ui::Widget *unused,
					     paf::common::transition::Type type,
					     bool autoDelete, float delay)
{
	(void)unused;
	paf::ui::Widget *dialog = m_rootWidget->FindChild(paf::IDParam((uint32_t)0x55A3A4C0u), 0);
	paf::ui::Widget *box = m_rootWidget->FindChild(paf::IDParam((uint32_t)0x4A7D36DDu), 0);
	float dur = ScePafCommon_B48C9BDC(delay, box, type, autoDelete, false);
	dialog->m_clip_mode = 3;
	return dur;
}

void CheckoutPageBase::SetupTextLinkStyle(paf::ui::Text *text)
{
	if (text == NULL)
		return;

	uint32_t len = 0;
	text->GetLength(len);
	ScePafWidget_4D5F35D5(text, 0, len);

	paf::graph::TextStyle style;
	text->GetStyle(0, style);

	paf::math::v4 pressedColor(1.0f, 1.0f, 1.0f, 0.7f);
	style.SetStyleAttribute(paf::graph::TextStyleAttribute_Color, pressedColor);
	ScePafWidget_B2A7DF66(text, 1, style);

	paf::math::v4 focusedColor(1.0f, 1.0f, 1.0f, 1.0f);
	style.SetStyleAttribute(paf::graph::TextStyleAttribute_Color, focusedColor);
	ScePafWidget_B2A7DF66(text, 2, style);

	text->m_link_event = true;
}

void CheckoutPageBase::SetContext(paf::Plugin *plugin, CheckoutManager *manager)
{
	s_plugin = plugin;
	s_manager = manager;
}

void CheckoutPageBase::ClearContext()
{
	s_plugin = NULL;
	s_manager = NULL;
	s_busyJobCount = 0;
	s_uiFlag = false;
}

void CheckoutPageBase::IncBusyCount()
{
	++s_busyJobCount;
}

void CheckoutPageBase::DecBusyCount()
{
	--s_busyJobCount;
}

const wchar_t *CheckoutPageBase::GetString(uint32_t idHash)
{
	if (s_plugin != NULL)
		return s_plugin->GetString(paf::IDParam(idHash));
	return L"";
}

paf::intrusive_ptr<paf::graph::Surface> CheckoutPageBase::GetTexture(uint32_t idHash)
{
	if (s_plugin != NULL)
		return s_plugin->GetTexture(paf::IDParam(idHash));
	return paf::intrusive_ptr<paf::graph::Surface>();
}

void CheckoutPageBase::SetLocale(Locale locale)
{
	if (s_plugin != NULL)
		s_plugin->SetLocale(locale);
	paf::Framework::Instance()->SetCommonResourceLocale(locale);
}

int32_t CheckoutPageBase::GetPluginLocale()
{
	if (s_plugin != NULL)
		return s_plugin->m_locale;
	return 1;
}

void CheckoutPageBase::OpenWaitDialog(const paf::wstring &message, bool showCancel,
				      CommonGuiDialogHandler *handler, bool waitTransition)
{
	if (s_dialogId >= 0)
		return;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = s_plugin;
	param.dialogId = -1;
	param.priority = s_plugin->m_draw_priority - 3;
	param.waitTransition = waitTransition;
	param.notifyClose = false;
	param.dimmer = 0;
	param.text = message;
	if (showCancel)
		param.layout = SceCommonGuiDialog_F8B2D7E1;
	else
		param.layout = SceCommonGuiDialog_2A68B4A4;
	param.handler = handler;
	s_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

bool CheckoutPageBase::IsSubDialogOpen()
{
	if (m_subDialog != NULL)
		return m_subDialog->IsOpen();
	return false;
}

void CheckoutPageBase::CloseSubDialog()
{
	if (m_subDialog != NULL)
		m_subDialog->Close();
}

int32_t CheckoutPageBase::OpenLegalDialog(const paf::wstring &message)
{
	CommonGuiDialogButton buttons[2] = {
		{ 12, 0x805BECA6u, 2, 0 },
		{ 0, 0, 0, 0 },
	};
	CommonGuiDialogPage page = { { 0x3A918C2Cu, 0x438C7285u, 0xD3AA1490u } };
	paf::ui::Dialog::PartsList parts[3] = {
		{ 1, paf::IDParam((uint32_t)0xD0791765u) },
		{ 12, paf::IDParam((uint32_t)0x5049F5E4u) },
		{ 0, paf::IDParam("") },
	};

	CommonGuiLayoutDialogParam param;
	param.wait = true;
	param.text = message;
	param.layout.page = &page;
	param.layout.parts = parts;
	param.layout.buttons = buttons;
	param.priority = s_plugin->m_draw_priority - 3;
	param.resourcePlugin = s_plugin;
	return SceCommonGuiDialog_CCFCD9A6(&param);
}

void CheckoutPageBase::GetCountryLegalMessage(paf::wstring &outMessage)
{
	outMessage.assign((const wchar_t *)NULL, 0);

	for (uint32_t i = 0; i < 5; ++i) {
		if (sce_paf_strncmp(s_legalTable[i].country, g_checkoutSessionCountry, 2) == 0) {
			const CheckoutLegalLangEntry *entry = s_legalTable[i].langs;
			while (entry->lang != NULL) {
				if (sce_paf_strncmp(entry->lang, g_checkoutSessionLanguage, 2) == 0) {
					const wchar_t *str = s_plugin->GetString(entry->id);
					outMessage = str;
					return;
				}
				++entry;
			}
			return;
		}
	}
}

int32_t CheckoutPageBase::UnusedStub()
{
	return 0;
}

CheckoutSignInSubView *CheckoutPageBase::GetOrCreateSubDialog()
{
	if (m_subDialog == NULL)
		m_subDialog = new CheckoutSignInSubView(s_plugin, s_manager);
	return m_subDialog;
}

void CheckoutPageBase::DestroySubDialog()
{
	if (m_subDialog != NULL) {
		m_subDialog->Close();
		if (m_subDialog != NULL)
			delete m_subDialog;
		m_subDialog = NULL;
	}
}

uint32_t CheckoutPageBase::GetMode()
{
	return g_checkoutMode;
}

uint32_t CheckoutPageBase::GetDialogType()
{
	return g_checkoutDialogType;
}

void CheckoutPageBase::Abort(int32_t reason)
{
	if (s_manager != NULL)
		s_manager->Abort(reason, false);
}

void CheckoutPageBase::StartJob(int32_t jobIndex)
{
	if (s_manager != NULL)
		s_manager->StartJob(jobIndex);
}

void CheckoutPageBase::CancelCurrentJob()
{
	if (s_manager != NULL)
		s_manager->CancelCurrentJob();
}

void CheckoutPageBase::RequestPageAction(int32_t action)
{
	if (s_manager != NULL)
		s_manager->m_pageController->PushPage(action);
}

void CheckoutPageBase::NavigateToPage(int32_t pageId, int32_t arg)
{
	if (s_manager != NULL)
		s_manager->m_pageController->PopToPage(pageId, arg, true);
}

void CheckoutPageBase::PopPage()
{
	if (s_manager != NULL)
		s_manager->m_pageController->ClearStack();
}

void CheckoutPageBase::WebViewActivate()
{
	if (s_manager != NULL) {
		CheckoutWebView *webView = s_manager->m_pageController->m_headerPage;
		if (webView != NULL)
			webView->OnPageActivate();
	}
}

void CheckoutPageBase::WebViewInactivate()
{
	if (s_manager != NULL) {
		CheckoutWebView *webView = s_manager->m_pageController->m_headerPage;
		if (webView != NULL)
			webView->OnPageInactivate();
	}
}

void CheckoutPageBase::WebViewClose()
{
	if (s_manager != NULL) {
		CheckoutWebView *webView = s_manager->m_pageController->m_headerPage;
		if (webView != NULL)
			webView->OnPageClose();
	}
}

void CheckoutPageBase::WebViewSetVisible(bool visible)
{
	if (s_manager != NULL) {
		CheckoutWebView *webView = s_manager->m_pageController->m_headerPage;
		if (webView != NULL)
			webView->SetVisible(visible);
	}
}

void CheckoutPageBase::NotifyPageReady()
{
	if (s_manager != NULL)
		s_manager->m_pageController->OpenSubPage();
}

void CheckoutPageBase::CloseCurrentPage()
{
	if (s_manager != NULL)
		s_manager->m_pageController->CloseSubPage();
}

paf::intrusive_ptr<paf::graph::Surface> CheckoutPageBase::RequestImage(const char *url,
								       int32_t width,
								       int32_t height,
								       float scale,
								       int32_t *outStatus)
{
	if (s_manager != NULL)
		return s_manager->m_imageLoader->RequestImage(url, width, height, scale, outStatus);
	return paf::intrusive_ptr<paf::graph::Surface>();
}

void CheckoutPageBase::CancelImageRequests()
{
	if (s_manager != NULL)
		s_manager->m_imageLoader->Cancel();
}

void CheckoutPageBase::SendAnalyticsEvent(int32_t eventId, const char *querySuffix)
{
	if (s_manager != NULL)
		s_manager->m_eventJobManager->SendEvent(eventId, querySuffix);
}

void CheckoutPageBase::SetWidgetTexture(paf::ui::Widget *widget,
					const paf::intrusive_ptr<paf::graph::Surface> &surf,
					bool showHide)
{
	paf::intrusive_ptr<paf::graph::Surface> cur;
	widget->GetTexture(cur);
	if (surf.get() != cur.get())
		widget->SetTexture(surf);
	if (showHide) {
		if (surf.get() != NULL)
			widget->Show(0xFF, NULL, NULL, 0.0f);
		else
			widget->Hide(0xFF, NULL, NULL, 0.0f);
	}
}

void CheckoutPageBase::LoadWidgetImage(paf::ui::Widget *widget, const paf::string &url,
				       bool showHide)
{
	int32_t status = 0;
	paf::intrusive_ptr<paf::graph::Surface> surf;

	if (url != "") {
		paf::math::v4 *size = widget->GetSize(0);
		surf = RequestImage(url.c_str(), (int32_t)size->extract_x(),
				    (int32_t)size->extract_y(), 0.0f, &status);
	}

	if (status == 3 && surf.get() == NULL)
		surf = GetTexture(0xD1117ADCu);

	SetWidgetTexture(widget, surf, showHide);
}

void CheckoutPageBase::LoadWidgetImageWithFallback(paf::ui::Widget *widget, const paf::string &url,
						   bool showHide)
{
	int32_t status = 3;
	paf::intrusive_ptr<paf::graph::Surface> surf;

	if (url != "") {
		paf::math::v4 *size = widget->GetSize(0);
		surf = RequestImage(url.c_str(), (int32_t)size->extract_x(),
				    (int32_t)size->extract_y(), 0.0f, &status);
	}

	if (status == 3) {
		if (surf.get() == NULL)
			surf = GetTexture(0xD1117ADCu);
	} else {
		surf = GetTexture(0x80412F2Eu);
	}

	SetWidgetTexture(widget, surf, showHide);
}

void CheckoutPageBase::SetWidgetText(paf::ui::Widget *widget, const paf::wstring &text,
				     int32_t obj)
{
	paf::wstring cur;
	widget->GetString(cur, obj);
	if (text != cur)
		widget->SetString(text);
}

void CheckoutPageBase::SetWidgetTextByHash(paf::ui::Widget *widget, uint32_t idHash, int32_t obj)
{
	paf::wstring text(GetString(idHash));
	paf::wstring cur;
	widget->GetString(cur, obj);
	if (text != cur)
		widget->SetString(text);
}

void CheckoutPageBase::SetWidgetTextUtf8(paf::ui::Widget *widget, const paf::string &utf8,
					 int32_t obj)
{
	paf::wstring text = CheckoutUtf8ToWstring(utf8);
	paf::wstring cur;
	widget->GetString(cur, obj);
	if (text != cur)
		widget->SetString(text);
}

void CheckoutPageBase::SetWidgetTextTick(paf::ui::Widget *widget, const SceRtcTick &tick,
					 int32_t obj)
{
	paf::wstring text = CheckoutFormatTickDate(&tick);
	paf::wstring cur;
	widget->GetString(cur, obj);
	if (text != cur)
		widget->SetString(text);
}

void CheckoutPageBase::SetWidgetTextDirect(paf::ui::Widget *widget, const paf::wstring &text)
{
	paf::wstring cur;
	widget->GetString(cur);
	if (text != cur)
		widget->SetString(text);
}

void CheckoutPageBase::OnDialogTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::Widget *dialog = static_cast<paf::ui::Widget *>(self);
	if (dialog == NULL)
		return;

	paf::ui::Widget *child = dialog->FindChild(paf::IDParam((uint32_t)0x28BE1C5Cu), 0);
	if (child != NULL)
		child->Show(0xFF, new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR), NULL, 0.0f);

	child = dialog->FindChild(paf::IDParam((uint32_t)0x083630C3u), 0);
	if (child != NULL)
		child->Show(0xFF, new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR), NULL, 0.0f);

	child = dialog->FindChild(paf::IDParam((uint32_t)0x8D7B54F2u), 0);
	if (child != NULL)
		child->Show(0xFF, new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR), NULL, 0.0f);
}

void CheckoutPageBase::DeleteCallbackData(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					  void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	CheckoutCallbackBase *cb = static_cast<CheckoutCallbackBase *>(userData);
	if (cb != NULL)
		delete cb;
}
