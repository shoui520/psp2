/*
 * SceSettings psn_settings_plugin — PsnPolicyViewPage (show_tosua, show_pp, etc.)
 * (0x81080d30..0x810822c0 CEX).
 */
#include "psn_settings_internal.h"
#include <std/map>
#include <widget/w_rich_text.h>
#include <cache/cache_manager.h>

class PsnPolicyViewPage;

static bool s_policyHttpReady = false;

class PolicyHttpCb : public PsnHttpCallback {
public:
	explicit PolicyHttpCb(PsnPolicyViewPage *page) : m_page(page) {}
	virtual ~PolicyHttpCb() {}
	virtual void onHttpComplete(SceInt32 result, const void *data, SceSize size);

	PsnPolicyViewPage *m_page;
};

class PsnPolicyViewPage : public PsnPageHandlerBase {
public:
	PsnPolicyViewPage();
	virtual ~PsnPolicyViewPage();

	virtual void onPageInit(void);
	virtual void onPageResume(void);
	virtual void onPageClose(void);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget);

	void setupRichText(paf::ui::Widget *container);
	void buildUrl(paf::string *outUrl, const char *country, const char *docName, const char *lang);
	void fetchPolicyDoc(const char *docName);
	void onHtmlFetched(SceInt32 result, const char *data);

	bool m_readyFlag;                              /* +0x40 */
	paf::ui::RichText *m_richText;                 /* +0x44 */
	paf::ui::BusyIndicator *m_busyIndicator;       /* +0x48 */
	paf::map<SceInt32, paf::string> m_pendingImgs; /* +0x4c */
	void *m_imageCache;                            /* +0x58 */
	paf::cache::CacheManager *m_cacheMgr;          /* +0x5c */
};

PsnPolicyViewPage::PsnPolicyViewPage()
	: PsnPageHandlerBase(),
	  m_readyFlag(false),
	  m_richText(NULL),
	  m_busyIndicator(NULL),
	  m_imageCache(NULL),
	  m_cacheMgr(NULL)
{
	PsnImageCacheParam param;
	param.name = "psn_policies_image_cacheman";
	param.memSize = 0x20000;
	param.poolSize = 0xE0000;
	param.maxItems = 0x4000;
	param.totalSize = 0x200000;
	m_imageCache = psnImageCacheCreate(&param);
	m_cacheMgr = static_cast<paf::cache::CacheManager *>(psnImageCacheGetHandle(m_imageCache));
}

PsnPolicyViewPage::~PsnPolicyViewPage()
{
	psnImageCacheDestroy(m_imageCache);
	m_imageCache = NULL;
}

void PsnPolicyViewPage::onPageInit(void)
{
	if (m_cacheMgr == NULL)
		psnPopPage(this);
}

void PsnPolicyViewPage::onPageResume(void)
{
	s_policyHttpReady = true;
}

void PsnPolicyViewPage::onPageClose(void)
{
	if (m_richText != NULL) {
		m_richText->DeleteEventCallback(0, NULL, NULL);
		m_richText = NULL;
	}
	s_policyHttpReady = false;
	if (g_psnPageHttpClient != NULL)
		g_psnPageHttpClient->cancelAll();
}

void PsnPolicyViewPage::setupRichText(paf::ui::Widget *container)
{
	paf::ui::Box *box = static_cast<paf::ui::Box *>(container);
	box->SetLayoutType(paf::ui::Box::LAYOUT_MANUAL);
	paf::ui::Box::LayoutVars vars = box->m_layout_vars;
	vars.boundary_mode_x = false;
	box->SetLayoutVars(vars);

	if (g_psnPlugin == NULL)
		return;
	paf::IDParam tmplId(0x910D076Au); /* template_rich_text */
	paf::Plugin::TemplateOpenParam openParam;
	if (g_psnPlugin->TemplateOpen(container, tmplId, openParam) != 0)
		return;

	paf::IDParam rtId(0xE9B9C88Bu); /* rich_text */
	m_richText = static_cast<paf::ui::RichText *>(container->FindChild(rtId, 0));
	if (m_richText == NULL)
		return;
	m_richText->Clear();

	paf::IDParam busyId(0xDCF8BB0Cu);
	m_busyIndicator = static_cast<paf::ui::BusyIndicator *>(container->FindChild(busyId, 0));
	if (m_busyIndicator != NULL)
		m_busyIndicator->Start();
}

void PsnPolicyViewPage::buildUrl(paf::string *outUrl, const char *country,
	const char *docName, const char *lang)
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
	*outUrl += ".html";
}

void PsnPolicyViewPage::fetchPolicyDoc(const char *docName)
{
	paf::string url;
	buildUrl(&url, psnAccountManagerGetCountryCode(), docName, psnAccountManagerGetAccountLangCode());
	if (g_psnPageHttpClient != NULL)
		g_psnPageHttpClient->request(url.c_str(), 0, new PolicyHttpCb(this));
}

void PsnPolicyViewPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "tosua") == 0) {
		fetchPolicyDoc("tosua");
		setupRichText(widget);
	} else if (sce_paf_strcmp(elementId, "pp") == 0) {
		fetchPolicyDoc("privacy");
		setupRichText(widget);
	} else if (sce_paf_strcmp(elementId, "about_us") == 0) {
		fetchPolicyDoc("about");
		setupRichText(widget);
	} else if (sce_paf_strcmp(elementId, "health_warnings") == 0) {
		fetchPolicyDoc("health");
		setupRichText(widget);
	} else if (sce_paf_strcmp(elementId, "about_ratings") == 0) {
		fetchPolicyDoc("rating");
		setupRichText(widget);
	} else if (sce_paf_strcmp(elementId, "cr_tm_notice") == 0) {
		fetchPolicyDoc("copyright");
		setupRichText(widget);
	} else if (sce_paf_strcmp(elementId, "sw_usage_terms_scee") == 0) {
		fetchPolicyDoc("softwareusage");
		setupRichText(widget);
	}
}

void PsnPolicyViewPage::onHtmlFetched(SceInt32 result, const char *data)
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
}

void PolicyHttpCb::onHttpComplete(SceInt32 result, const void *data, SceSize)
{
	if (m_page != NULL)
		m_page->onHtmlFetched(result, static_cast<const char *>(data));
}

PsnPageHandlerBase *psnCreatePolicyViewPage(void)
{
	return new PsnPolicyViewPage();
}
