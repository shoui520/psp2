/*
 * SceSettings psn_settings_plugin — PsnEulaPage (eula)
 * (0x8107d408..0x8107efbc CEX).
 */
#include "psn_settings_internal.h"
#include <std/map>
#include <widget/w_rich_text.h>
#include <widget/w_scroll_bar.h>
#include <widget/w_scroll_view_base.h>
#include <cache/cache_manager.h>
#include <file/httpfile.h>
#include <timer/timer.h>

extern "C" {
void ScePafMisc_28BE7C38(paf::HttpFile *self,
	paf::common::SharedPtr<paf::HttpFileReaderContext> context);
paf::common::SharedPtr<paf::HttpFileReaderContext> ScePafMisc_84A50E1F(SceSize capacity);
}

class PsnEulaPage;

static SceInt32 s_eulaLocale = -1;
static char s_eulaLangBuf[5];
static PsnEulaCallback s_eulaCb = NULL;
static PsnEulaPage *s_activeEulaPage = NULL;
static bool s_eulaHttpReady = false;
static paf::common::SharedPtr<paf::HttpFileReaderContext> s_eulaHttpReaderCtx;

static paf::common::SharedPtr<paf::File> eulaCreateHttpFileCb(const char *path, void *, SceInt32 *error)
{
	if (!s_eulaHttpReady) {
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
	ScePafMisc_28BE7C38(file, s_eulaHttpReaderCtx);
	return paf::common::SharedPtr<paf::File>(file);
}

class EulaScrollBarController : public paf::ui::ScrollViewScrollBarController {
public:
	EulaScrollBarController() {}
	virtual ~EulaScrollBarController() {}
	virtual void UpdateLayout(const paf::ui::ScrollViewBarLayout &layout)
	{
		if (layout.m_vertical_bar != NULL) {
			paf::math::v4 sz = *layout.m_vertical_bar->GetSize(0);
			sz.set_y(layout.m_view_size.extract_y() - 36.0f);
			layout.m_vertical_bar->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE,
						       0, 0.0f, NULL, NULL);
		}
	}
};

class PsnEulaPage : public PsnPageHandlerBase {
public:
	PsnEulaPage();
	virtual ~PsnEulaPage();

	virtual void onPageInit(void);
	virtual void onPageResume(void);
	virtual void onPageClose(void);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);

	void buildUrl(paf::string *outUrl, const char *country, const char *docName,
		const char *lang, SceInt32 pageNum);
	void requestEulaPage(void);
	void setupRichText(paf::ui::Widget *container);
	void loadRichTextImage(const paf::string &url, SceInt32 itemIdx);
	void onRichTextImageError(paf::ui::Event *e);
	void onCacheImageLoaded(SceInt32 result, const paf::string &path);
	void onRichTextImageNeedSize(paf::ui::Event *e);
	void onRichTextItemNeed(paf::ui::Event *e);
	void onRichTextLayoutComplete(paf::ui::Event *e);
	void onCountFetched(PsnHttpJobItem *job, SceInt32 result, void *userdata);
	void onHtmlFetched(PsnHttpJobItem *job, SceInt32 result, void *userdata);
	void onDecline(paf::ui::Event *e);
	void onAccept(paf::ui::Event *e);

	bool m_readyFlag;                             /* +0x40 */
	SceInt32 m_totalPages;                        /* +0x44 */
	SceInt32 m_currentPage;                       /* +0x48 */
	SceInt32 m_pageReserved[2];                   /* +0x4c */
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
	  m_richText(NULL)
{
	s_activeEulaPage = this;
	PsnImageCacheParam param;
	param.name = "psn_eula_image_cacheman";
	param.memSize = 0x20000;
	param.poolSize = 0xE0000;
	param.maxItems = 0x4000;
	param.totalSize = 0x200000;
	m_imageCache = psnImageCacheCreate(&param);
	psnImageCacheSetCallback(m_imageCache,
		new PsnImageCacheMemberCallback<PsnEulaPage>(this, &PsnEulaPage::onCacheImageLoaded));
	m_cacheMgr = psnImageCacheGetHandle(m_imageCache);
}

PsnEulaPage::~PsnEulaPage()
{
	s_activeEulaPage = NULL;
	psnImageCacheDestroy(m_imageCache);
}

void psnSetEulaLocale(SceInt32 locale)
{
	s_eulaLocale = locale;
	sce_paf_strlcpy(s_eulaLangBuf, psnAccountManagerGetLangCode(locale), sizeof(s_eulaLangBuf));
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
		m_titleText = paf::wstring(g_psnPlugin->GetString(paf::IDParam(0x7BD1C964u))); /* msg_tosua_pp */
	}
}

void PsnEulaPage::onPageResume(void)
{
	s_eulaHttpReaderCtx = ScePafMisc_84A50E1F(1);
	s_eulaHttpReady = true;
}

void PsnEulaPage::onPageClose(void)
{
	psnAccountManagerSetLocale(psnAccountManagerGetLocale());
	if (m_richText != NULL) {
		m_richText->DestroyWidget();
		m_richText = NULL;
	}
	s_eulaHttpReady = false;
	g_psnPageHttpClient->cancelAll();
	if (m_cacheMgr != NULL)
		m_cacheMgr->MakeSpaceSurfacePool();
	s_eulaHttpReaderCtx.reset();
}

void PsnEulaPage::buildUrl(paf::string *outUrl, const char *country, const char *docName,
	const char *lang, SceInt32 pageNum)
{
	*outUrl = "http://legaldoc.dl.playstation.net/ps3-eula/psn/";
	outUrl->append(psnToLower(country));
	*outUrl += "_";
	*outUrl += docName;
	*outUrl += "_";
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
	PsnHttpCallback *cb;
	SceInt32 pageNum;
	if (m_totalPages < 0) {
		pageNum = -1;
		cb = new PsnHttpMemberCallback<PsnEulaPage>(this, &PsnEulaPage::onCountFetched);
	} else {
		pageNum = m_currentPage;
		cb = new PsnHttpMemberCallback<PsnEulaPage>(this, &PsnEulaPage::onHtmlFetched);
	}
	buildUrl(&url, psnAccountManagerGetCountryCode(), "tosua_privacy", s_eulaLangBuf, pageNum);
	g_psnPageHttpClient->request(url.c_str(), 0, cb);
}

void PsnEulaPage::setupRichText(paf::ui::Widget *container)
{
	paf::ui::Box *box = static_cast<paf::ui::Box *>(container);
	box->SetLayoutType(paf::ui::Box::LAYOUT_MANUAL);
	box->SetOrigin(0, 0, 0, NULL);
	paf::ui::Box::LayoutVars vars = box->m_layout_vars;
	vars.boundary_mode_x = false;
	box->SetLayoutVars(vars);

	if (g_psnPlugin->TemplateOpen(container, paf::IDParam(0xB1987A73u),
				      paf::Plugin::TemplateOpenParam()) != 0)
		return;

	m_richText = static_cast<paf::ui::RichText *>(
		container->FindChild(paf::IDParam(0xE9B9C88Bu), 0)); /* rich_text */
	if (m_richText == NULL)
		return;
	container->FindChild(paf::IDParam(0x00900E9Au), 0)->DestroyWidget(); /* lang_base */
	m_buttonBase = container->FindChild(paf::IDParam(0x67B23A7Cu), 0); /* button_base */
	paf::ui::Widget *notAcceptBtn =
		container->FindChild(paf::IDParam(0x43014FF2u), 0); /* not_accept_button */
	m_acceptButton = container->FindChild(paf::IDParam(0x2A371B86u), 0); /* accept_button */
	m_scrollBar = container->FindChild(paf::IDParam(0xD2C8F0C2u), 0); /* scrollbar */
	m_busyIndicator = static_cast<paf::ui::BusyIndicator *>(
		container->FindChild(paf::IDParam(0xDCF8BB0Cu), 0));
	if (m_busyIndicator != NULL) {
		m_richText->m_no_list_type = true;
		m_richText->m_margin_x = 12.0f;
		m_richText->m_margin_y = m_buttonBase->GetSize(0)->extract_y();
		m_scrollBar->SetParent(m_pageWidget, NULL, 0);
		m_scrollBar->SetAnchor(2, m_scrollBar->m_anchor_y, m_scrollBar->m_anchor_z, NULL);
		m_scrollBar->SetAlign(2, m_scrollBar->m_align_y, m_scrollBar->m_align_z, NULL);
		m_scrollBar->SetPos(paf::math::v4(-24.0f, -40.0f, 0.0f, 0.0f));
		m_richText->SetScrollBarController(new EulaScrollBarController());
		m_richText->SetHorizontalScrollBar(NULL);
		m_richText->Clear();
		m_richText->AddEventListener(0x00100006,
			new PsnMemberEventListener<PsnEulaPage>(this, &PsnEulaPage::onRichTextImageError), false);
		m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_REQ_IMG_SIZE,
			new PsnMemberEventListener<PsnEulaPage>(this, &PsnEulaPage::onRichTextImageNeedSize), false);
		m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_SCROLL_IN,
			new PsnMemberEventListener<PsnEulaPage>(this, &PsnEulaPage::onRichTextItemNeed), false);
		m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_FINISH_LAYOUT,
			new PsnMemberEventListener<PsnEulaPage>(this, &PsnEulaPage::onRichTextLayoutComplete), false);
		notAcceptBtn->AddEventListener(0x10000008,
			new PsnMemberEventListener<PsnEulaPage>(this, &PsnEulaPage::onDecline), false);
		m_acceptButton->AddEventListener(0x10000008,
			new PsnMemberEventListener<PsnEulaPage>(this, &PsnEulaPage::onAccept), false);
		paf::math::v4 color = m_busyIndicator->GetColor();
		color.set_w(1.0f);
		m_busyIndicator->SetColor(color);
		m_busyIndicator->Start();
	}
}

void PsnEulaPage::loadRichTextImage(const paf::string &url, SceInt32 itemIdx)
{
	paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
	PsnImageOption opt(eulaCreateHttpFileCb);
	SceInt32 ret = m_cacheMgr->CreateCache(url.c_str(), img, &opt, NULL, NULL);
	if (ret == 0)
		m_richText->SetDrawObjMaskBit(&img, itemIdx, 0);
}

void PsnEulaPage::onRichTextImageError(paf::ui::Event *e)
{
	SceInt32 itemIdx = e->m_data[1];
	paf::IDParam texId(0x5F99494Fu); /* tex_broken */
	paf::intrusive_ptr<paf::graph::Surface> tex = g_psnPlugin->GetTexture(texId);
	m_richText->SetTexture(tex, itemIdx, 0);
}

void PsnEulaPage::onCacheImageLoaded(SceInt32 result, const paf::string &path)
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

void PsnEulaPage::onRichTextImageNeedSize(paf::ui::Event *e)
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
	PsnImageOption opt(eulaCreateHttpFileCb);
	SceInt32 ret = m_cacheMgr->CreateCache(url.c_str(), img, &opt, NULL, NULL);
	if (ret == 0)
		m_pendingImgs[imgIdx] = url;
}

void PsnEulaPage::onRichTextItemNeed(paf::ui::Event *e)
{
	SceInt32 itemIdx = e->m_data[0];
	if (m_richText->GetItemType(itemIdx) == paf::ui::RichText::ITEM_TYPE_IMAGE) {
		paf::string url;
		m_richText->GetItemUrl(itemIdx, url);
		loadRichTextImage(url, itemIdx);
	}
}

void PsnEulaPage::onRichTextLayoutComplete(paf::ui::Event *)
{
	paf::math::v4 col = m_busyIndicator->GetColor();
	col.set_w(0.3f);
	m_busyIndicator->SetColor(col, new paf::Timer(150.0f), 0x10001, 0, 0.0f, NULL, NULL);
	m_busyIndicator->Stop();
	if (m_currentPage > 0) {
		paf::wstring ws(g_psnPlugin->GetString(paf::IDParam(0xAC29B742u))); /* msg_accept */
		wchar_t suffix[16];
		sce_paf_swprintf(suffix, 16, L" (%d/%d)", m_currentPage, m_totalPages);
		ws.append(suffix, sce_paf_wcslen(suffix));
		m_acceptButton->SetString(ws);
	}
	paf::math::v4 pos(0.0f, -m_richText->GetSize(0)->extract_y(), 0.0f, 0.0f);
	m_buttonBase->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
}

SceInt32 PsnEulaPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "eula_list") == 0) {
		setupRichText(widget);
		requestEulaPage();
	}
	return 0;
}

void PsnEulaPage::onCountFetched(PsnHttpJobItem *job, SceInt32 result, void *)
{
	if (result == static_cast<SceInt32>(0x80AF50B4u)) {
		m_totalPages = 0;
		m_currentPage = 0;
		requestEulaPage();
	} else if (result < 0) {
		psnShowErrorDialog(result, new PsnPageDialogHandler(this, &PsnPageHandlerBase::popPage));
	} else {
		paf::common::SharedPtr<paf::Buffer> body = job->getBody();
		m_totalPages = sce_paf_strtol(static_cast<const char *>(body->GetAddr()), NULL, 0);
		m_currentPage = (m_totalPages != 0) ? 1 : 0;
		requestEulaPage();
	}
}

void PsnEulaPage::onHtmlFetched(PsnHttpJobItem *job, SceInt32 result, void *)
{
	if (result < 0) {
		psnShowErrorDialog(result, new PsnPageDialogHandler(this, &PsnPageHandlerBase::popPage));
	} else if (m_richText != NULL) {
		paf::common::SharedPtr<paf::Buffer> body = job->getBody();
		if (body.get() != NULL) {
			m_richText->Clear();
			m_cacheMgr->MakeSpaceSurfacePool();
			const char *html = static_cast<const char *>(body->GetAddr());
			m_richText->SetCText(html, sce_paf_strlen(html));
		}
	}
}

void PsnEulaPage::onDecline(paf::ui::Event *)
{
	psnAccountManagerSetLocale(psnAccountManagerGetLocale());
	if (s_eulaCb != NULL)
		s_eulaCb(false);
	popPage();
}

void PsnEulaPage::onAccept(paf::ui::Event *)
{
	if (m_totalPages > 0 && m_currentPage < m_totalPages) {
		++m_currentPage;
		m_richText->DestroyWidget();
		m_richText = NULL;
		m_scrollBar->DestroyWidget();
		m_scrollBar = NULL;
		psnReloadPage();
	} else {
		psnAccountManagerSetLocale(psnAccountManagerGetLocale());
		if (s_eulaCb != NULL)
			s_eulaCb(true);
		popPage();
	}
}


PsnPageHandlerBase *psnCreateEulaPage(void)
{
	return new PsnEulaPage();
}
