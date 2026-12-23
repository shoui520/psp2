/*
 * SceSettings psn_settings_plugin — PsnPolicyViewPage (show_tosua, show_pp, etc.)
 * (0x81080d30..0x810822c0 CEX).
 */
#include "psn_settings_internal.h"
#include <std/map>
#include <widget/w_rich_text.h>
#include <cache/cache_manager.h>
#include <file/httpfile.h>
#include <timer/timer.h>

extern "C" {
void ScePafMisc_28BE7C38(paf::HttpFile *self,
	const paf::common::SharedPtr<paf::HttpFileReaderContext> &context);
paf::common::SharedPtr<paf::HttpFileReaderContext> ScePafMisc_84A50E1F(SceSize capacity);
}

class PsnPolicyViewPage;

static bool s_policyHttpReady = false;
static paf::common::SharedPtr<paf::HttpFileReaderContext> s_policyHttpReaderCtx;

static paf::common::SharedPtr<paf::File> policyCreateHttpFileCb(const char *path, void *, SceInt32 *error)
{
	if (!s_policyHttpReady) {
		*error = static_cast<SceInt32>(0x80AF5405u);
		return paf::common::SharedPtr<paf::File>();
	}
	if (path == NULL) {
		*error = static_cast<SceInt32>(0x80AF5002u);
		return paf::common::SharedPtr<paf::File>();
	}
	paf::HttpFile *file = new paf::HttpFile();
	if (file == NULL) {
		if (error != NULL)
			*error = static_cast<SceInt32>(0x80AF5003u);
		return paf::common::SharedPtr<paf::File>();
	}
	ScePafMisc_28BE7C38(file, s_policyHttpReaderCtx);
	return paf::common::SharedPtr<paf::File>(file);
}

static void initPolicyCacheImageOption(paf::cache::CacheImage::Option &opt)
{
	opt.auto_delete = true;
	opt.retry = true;
	opt.retry_count = -1;
	opt.reserved = true;
	opt.read_size = 0;
	opt.read_offset = 0;
	opt.max_size_kb = 0;
	opt.open_func = policyCreateHttpFileCb;
	opt.open_userdata = NULL;
	opt.sub_rect = paf::image::ImageRect(0, 0, 0, 0);
	opt.scale.w = 0;
	opt.scale.h = 0;
	opt.resize_type = static_cast<paf::image::ImageResizeType>(0);
	opt.direct_load = true;
	opt.image_order = static_cast<ImageOrder>(0);
	opt.image_order_param = -1;
	opt.check_image = NULL;
	opt.check_image_userdata = NULL;
	opt.surface_flag = false;
}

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
	void loadRichTextImage(const paf::string &url, SceInt32 itemIdx);
	void onRichTextImageError(paf::ui::Event *e);
	void onCacheImageLoaded(SceInt32 result, const paf::string &path);
	void onRichTextImageNeedSize(paf::ui::Event *e);
	void onRichTextItemNeed(paf::ui::Event *e);
	void onRichTextLayoutComplete(paf::ui::Event *e);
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
	  m_richText(NULL)
{
	PsnImageCacheParam param;
	param.name = "psn_policies_image_cacheman";
	param.memSize = 0x20000;
	param.poolSize = 0xE0000;
	param.maxItems = 0x4000;
	param.totalSize = 0x200000;
	m_imageCache = psnImageCacheCreate(&param);
	psnImageCacheSetCallback(m_imageCache,
		new PsnImageCacheMemberCallback<PsnPolicyViewPage>(this, &PsnPolicyViewPage::onCacheImageLoaded));
	m_cacheMgr = static_cast<paf::cache::CacheManager *>(psnImageCacheGetHandle(m_imageCache));
}

PsnPolicyViewPage::~PsnPolicyViewPage()
{
	psnImageCacheDestroy(m_imageCache);
}

void PsnPolicyViewPage::onPageInit(void)
{
	if (m_cacheMgr == NULL)
		psnPopPage(this);
}

void PsnPolicyViewPage::onPageResume(void)
{
	s_policyHttpReaderCtx = ScePafMisc_84A50E1F(1);
	s_policyHttpReady = true;
}

void PsnPolicyViewPage::onPageClose(void)
{
	if (m_richText != NULL) {
		m_richText->DestroyWidget();
		m_richText = NULL;
	}
	s_policyHttpReady = false;
	g_psnPageHttpClient->cancelAll();
	if (m_cacheMgr != NULL)
		m_cacheMgr->MakeSpaceSurfacePool();
	s_policyHttpReaderCtx.reset();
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
	m_richText->AddEventListener(0x00100006,
		new PsnMemberEventListener<PsnPolicyViewPage>(this, &PsnPolicyViewPage::onRichTextImageError), false);
	m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_REQ_IMG_SIZE,
		new PsnMemberEventListener<PsnPolicyViewPage>(this, &PsnPolicyViewPage::onRichTextImageNeedSize), false);
	m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_SCROLL_IN,
		new PsnMemberEventListener<PsnPolicyViewPage>(this, &PsnPolicyViewPage::onRichTextItemNeed), false);
	m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_FINISH_LAYOUT,
		new PsnMemberEventListener<PsnPolicyViewPage>(this, &PsnPolicyViewPage::onRichTextLayoutComplete), false);

	paf::IDParam busyId(0xDCF8BB0Cu);
	m_busyIndicator = static_cast<paf::ui::BusyIndicator *>(container->FindChild(busyId, 0));
	if (m_busyIndicator != NULL)
		m_busyIndicator->Start();
}

void PsnPolicyViewPage::loadRichTextImage(const paf::string &url, SceInt32 itemIdx)
{
	paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
	paf::cache::CacheImage::Option opt;
	initPolicyCacheImageOption(opt);
	paf::string key(url.c_str());
	SceInt32 ret = m_cacheMgr->CreateCache(key, img, &opt, NULL, NULL);
	if (ret == 0)
		m_richText->SetDrawObjMaskBit(&img, itemIdx, 0);
}

void PsnPolicyViewPage::onRichTextImageError(paf::ui::Event *e)
{
	SceInt32 itemIdx = e->m_data[1];
	paf::IDParam texId(0x5F99494Fu); /* tex_broken */
	paf::intrusive_ptr<paf::graph::Surface> tex = g_psnPlugin->GetTexture(texId);
	m_richText->SetTexture(tex, itemIdx, 0);
}

void PsnPolicyViewPage::onCacheImageLoaded(SceInt32 result, const paf::string &path)
{
	if (result != 0)
		return;
	paf::map<SceInt32, paf::string>::iterator it = m_pendingImgs.begin();
	while (it != m_pendingImgs.end()) {
		if (it->second == path) {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
			m_cacheMgr->FindCache(path, img, NULL);
			paf::intrusive_ptr<paf::graph::Surface> surf = img->GetImage();
			paf::math::v4 sz(static_cast<float>(surf->GetWidth()),
				static_cast<float>(surf->GetHeight()), 0.0f, 0.0f);
			m_richText->SetImageSize(it->first, sz);
			paf::map<SceInt32, paf::string>::iterator eraseIt = it++;
			m_pendingImgs.erase(eraseIt);
		} else {
			++it;
		}
	}
}

void PsnPolicyViewPage::onRichTextImageNeedSize(paf::ui::Event *e)
{
	SceInt32 imgIdx = e->m_data[0];
	paf::string url;
	m_richText->GetImageUrl(imgIdx, url);
	paf::math::v4 sz;
	m_richText->GetHtmlImageSize(imgIdx, sz);
	if (sz.extract_x() > 0.0f && sz.extract_y() > 0.0f) {
		m_richText->SetImageSize(imgIdx, sz);
		return;
	}
	paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
	paf::cache::CacheImage::Option opt;
	initPolicyCacheImageOption(opt);
	paf::string key(url.c_str());
	SceInt32 ret = m_cacheMgr->CreateCache(key, img, &opt, NULL, NULL);
	if (ret == 0)
		m_pendingImgs[imgIdx] = url;
}

void PsnPolicyViewPage::onRichTextItemNeed(paf::ui::Event *e)
{
	SceInt32 itemIdx = e->m_data[0];
	if (m_richText->GetItemType(itemIdx) == paf::ui::RichText::ITEM_TYPE_IMAGE) {
		paf::string url;
		m_richText->GetItemUrl(itemIdx, url);
		loadRichTextImage(url, itemIdx);
	}
}

void PsnPolicyViewPage::onRichTextLayoutComplete(paf::ui::Event *)
{
	paf::math::v4 col = m_busyIndicator->GetColor();
	col.set_w(0.3f);
	m_busyIndicator->SetColor(col, new paf::Timer(150.0f), 0x10001, 0, 0.0f, NULL, NULL);
	m_busyIndicator->Stop();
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
