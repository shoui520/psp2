/*
 * SceSettings psn_settings_plugin — PsnEulaPage (eula)
 * (0x8107d408..0x8107efbc CEX).
 */
#include "psn_settings_internal.h"
#include <std/map>
#include <widget/w_rich_text.h>
#include <cache/cache_manager.h>

class PsnEulaPage;

static SceInt32 s_eulaLocale = -1;
static char s_eulaLangBuf[5];
static PsnEulaCallback s_eulaCb = NULL;
static PsnEulaPage *s_activeEulaPage = NULL;
static bool s_eulaHttpReady = false;

class EulaHttpCb : public PsnHttpCallback {
public:
	EulaHttpCb(PsnEulaPage *page, bool isCount) : m_page(page), m_isCount(isCount) {}
	virtual ~EulaHttpCb() {}
	virtual void onHttpComplete(SceInt32 result, const void *data, SceSize size);

	PsnEulaPage *m_page;
	bool m_isCount;
};

class PsnEulaPage : public PsnPageHandlerBase {
public:
	PsnEulaPage();
	virtual ~PsnEulaPage();

	virtual void onPageInit(void);
	virtual void onPageResume(void);
	virtual void onPageClose(void);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget);

	void buildUrl(paf::string *outUrl, const char *country, const char *docName,
		const char *lang, SceInt32 pageNum);
	void requestEulaPage(void);
	void setupRichText(paf::ui::Widget *container);
	void onCountFetched(SceInt32 result, const char *data);
	void onHtmlFetched(SceInt32 result, const char *data);
	void onDecline(void);
	void onAccept(void);

	bool m_readyFlag;                             /* +0x40 */
	SceInt32 m_totalPages;                        /* +0x44 */
	SceInt32 m_currentPage;                       /* +0x48 */
	paf::ui::RichText *m_richText;                /* +0x54 */
	paf::ui::BusyIndicator *m_busyIndicator;      /* +0x58 */
	paf::ui::Widget *m_scrollBar;                 /* +0x5c */
	paf::ui::Widget *m_buttonBase;                /* +0x60 */
	paf::ui::Widget *m_acceptButton;              /* +0x64 */
	paf::map<SceInt32, paf::string> m_pendingImgs;/* +0x68 */
	void *m_imageCache;                           /* +0x74 */
	paf::cache::CacheManager *m_cacheMgr;         /* +0x78 */
};

PsnEulaPage::PsnEulaPage()
	: PsnPageHandlerBase(),
	  m_readyFlag(false),
	  m_totalPages(-1),
	  m_currentPage(-1),
	  m_richText(NULL),
	  m_busyIndicator(NULL),
	  m_scrollBar(NULL),
	  m_buttonBase(NULL),
	  m_acceptButton(NULL),
	  m_imageCache(NULL),
	  m_cacheMgr(NULL)
{
	s_activeEulaPage = this;
	PsnImageCacheParam param;
	param.name = "psn_eula_image_cacheman";
	param.memSize = 0x20000;
	param.poolSize = 0xE0000;
	param.maxItems = 0x4000;
	param.totalSize = 0x200000;
	m_imageCache = psnImageCacheCreate(&param);
	m_cacheMgr = static_cast<paf::cache::CacheManager *>(psnImageCacheGetHandle(m_imageCache));
}

PsnEulaPage::~PsnEulaPage()
{
	s_activeEulaPage = NULL;
	psnImageCacheDestroy(m_imageCache);
	m_imageCache = NULL;
}

void psnSetEulaLocale(SceInt32 locale)
{
	s_eulaLocale = locale;
	const char *lang = psnAccountManagerGetLangCode(locale);
	if (lang != NULL)
		sce_paf_strlcpy(s_eulaLangBuf, lang, sizeof(s_eulaLangBuf));
}

void psnSetEulaCallback(PsnEulaCallback cb)
{
	s_eulaCb = cb;
}

void PsnEulaPage::onPageInit(void)
{
	UIManager::hideBackButton();
	psnAccountManagerSetLocale(s_eulaLocale);
	if (g_psnPlugin != NULL) {
		paf::IDParam id(0x7BD1C964u); /* msg_tosua_pp */
		const wchar_t *str = g_psnPlugin->GetString(id);
		paf::wstring ws(str != NULL ? str : L"");
		m_titleText = ws;
	}
}

void PsnEulaPage::onPageResume(void)
{
	s_eulaHttpReady = true;
}

void PsnEulaPage::onPageClose(void)
{
	psnAccountManagerSetLocale(psnAccountManagerGetLocale());
	if (m_richText != NULL) {
		m_richText->DeleteEventCallback(0, NULL, NULL);
		m_richText = NULL;
	}
	s_eulaHttpReady = false;
	if (g_psnPageHttpClient != NULL)
		g_psnPageHttpClient->cancelAll();
}

void PsnEulaPage::buildUrl(paf::string *outUrl, const char *country, const char *docName,
	const char *lang, SceInt32 pageNum)
{
	*outUrl = "http://legaldoc.dl.playstation.net/ps3-eula/psn/";
	paf::string lowerCountry(country != NULL ? country : "");
	for (SceSize i = 0; i < lowerCountry.size(); ++i) {
		char c = lowerCountry[i];
		if (c >= 'A' && c <= 'Z')
			lowerCountry[i] = static_cast<char>(c + 32);
	}
	outUrl->append(lowerCountry.c_str(), lowerCountry.size());
	*outUrl += "_";
	if (docName != NULL)
		*outUrl += docName;
	*outUrl += "_";
	if (lang != NULL)
		*outUrl += lang;
	if (pageNum < 0) {
		*outUrl += ".dat";
	} else if (pageNum == 0) {
		*outUrl += ".html";
	} else {
		char numBuf[8];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%02d.html", pageNum);
		*outUrl += numBuf;
	}
}

void PsnEulaPage::requestEulaPage(void)
{
	paf::string url;
	SceInt32 pageNum = (m_totalPages < 0) ? -1 : m_currentPage;
	buildUrl(&url, psnAccountManagerGetCountryCode(), "tosua_privacy", s_eulaLangBuf, pageNum);
	if (g_psnPageHttpClient != NULL)
		g_psnPageHttpClient->request(url.c_str(), 0, new EulaHttpCb(this, m_totalPages < 0));
}

void PsnEulaPage::setupRichText(paf::ui::Widget *container)
{
	paf::ui::Box *box = static_cast<paf::ui::Box *>(container);
	box->SetLayoutType(paf::ui::Box::LAYOUT_MANUAL);
	paf::ui::Box::LayoutVars vars = box->m_layout_vars;
	vars.boundary_mode_x = false;
	box->SetLayoutVars(vars);

	if (g_psnPlugin == NULL)
		return;
	paf::IDParam tmplId(0xB1987A73u);
	paf::Plugin::TemplateOpenParam openParam;
	if (g_psnPlugin->TemplateOpen(container, tmplId, openParam) != 0)
		return;

	paf::IDParam rtId(0xE9B9C88Bu); /* rich_text */
	m_richText = static_cast<paf::ui::RichText *>(container->FindChild(rtId, 0));
	if (m_richText == NULL)
		return;

	paf::IDParam langBaseId(0x00900E9Au); /* lang_base */
	paf::ui::Widget *langBase = container->FindChild(langBaseId, 0);
	if (langBase != NULL)
		langBase->DeleteEventCallback(0, NULL, NULL);

	paf::IDParam btnBaseId(0x67B23A7Cu); /* button_base */
	m_buttonBase = container->FindChild(btnBaseId, 0);

	paf::IDParam acceptId(0x2A371B86u); /* accept_button */
	m_acceptButton = container->FindChild(acceptId, 0);

	paf::IDParam scrollId(0xD2C8F0C2u); /* scrollbar */
	m_scrollBar = container->FindChild(scrollId, 0);

	paf::IDParam busyId(0xDCF8BB0Cu);
	m_busyIndicator = static_cast<paf::ui::BusyIndicator *>(container->FindChild(busyId, 0));
	if (m_busyIndicator != NULL) {
		m_richText->Clear();
		m_busyIndicator->Start();
	}
}

void PsnEulaPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "eula_list") == 0) {
		setupRichText(widget);
		requestEulaPage();
	}
}

void PsnEulaPage::onCountFetched(SceInt32 result, const char *data)
{
	if (result == static_cast<SceInt32>(0x80AF50B4u)) {
		m_totalPages = 0;
		m_currentPage = 0;
		requestEulaPage();
		return;
	}
	if (result < 0) {
		psnShowErrorDialog(result, NULL);
		psnPopPage(this);
		return;
	}
	m_totalPages = (data != NULL) ? sce_paf_strtol(data, NULL, 0) : 0;
	m_currentPage = (m_totalPages != 0) ? 1 : 0;
	requestEulaPage();
}

void PsnEulaPage::onHtmlFetched(SceInt32 result, const char *data)
{
	if (result < 0) {
		psnShowErrorDialog(result, NULL);
		psnPopPage(this);
		return;
	}
	if (m_richText != NULL && data != NULL) {
		m_richText->Clear();
		m_richText->SetCText(data, sce_paf_strlen(data));
	}
	if (m_busyIndicator != NULL)
		m_busyIndicator->Stop();
	if (m_currentPage > 0 && m_acceptButton != NULL && g_psnPlugin != NULL) {
		paf::IDParam id(0xAC29B742u); /* msg_accept */
		const wchar_t *str = g_psnPlugin->GetString(id);
		paf::wstring ws(str != NULL ? str : L"");
		wchar_t suffix[16];
		sce_paf_swprintf(suffix, 16, L" (%d/%d)", m_currentPage, m_totalPages);
		ws.append(suffix, sce_paf_wcslen(suffix));
		m_acceptButton->SetString(ws);
	}
}

void PsnEulaPage::onDecline(void)
{
	psnAccountManagerSetLocale(psnAccountManagerGetLocale());
	if (s_eulaCb != NULL)
		s_eulaCb(false);
	psnPopPage(this);
}

void PsnEulaPage::onAccept(void)
{
	if (m_totalPages > 0 && m_currentPage < m_totalPages) {
		++m_currentPage;
		if (m_richText != NULL) {
			m_richText->DeleteEventCallback(0, NULL, NULL);
			m_richText = NULL;
		}
		if (m_scrollBar != NULL) {
			m_scrollBar->DeleteEventCallback(0, NULL, NULL);
			m_scrollBar = NULL;
		}
		psnReloadPage();
	} else {
		psnAccountManagerSetLocale(psnAccountManagerGetLocale());
		if (s_eulaCb != NULL)
			s_eulaCb(true);
		psnPopPage(this);
	}
}

void EulaHttpCb::onHttpComplete(SceInt32 result, const void *data, SceSize)
{
	if (m_page == NULL)
		return;
	if (m_isCount)
		m_page->onCountFetched(result, static_cast<const char *>(data));
	else
		m_page->onHtmlFetched(result, static_cast<const char *>(data));
}

PsnPageHandlerBase *psnCreateEulaPage(void)
{
	return new PsnEulaPage();
}
