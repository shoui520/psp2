/*
 * SceSettings psn_settings_plugin — PsnPanelPage (select_panel)
 * (0x810806c8..0x81080d30 CEX).
 */
#include "psn_settings_internal.h"

class PsnPanelPage;

static PsnPanelSelectCallback s_panelSelectCb = NULL;
static PsnPanelPage *s_activePanelPage = NULL;

class PsnPanelPage : public PsnPageHandlerBase {
public:
	PsnPanelPage();
	virtual ~PsnPanelPage();

	virtual void onPageInit(void);
	virtual SceInt32 onPreCreate(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);

	void populatePanelList(paf::ui::Widget *container);
	void onPanelsFetched(SceInt32 result);
	void onPanelSet(SceInt32 result);

	bool m_reservedFlag;       /* +0x40 */
	bool m_closing;            /* +0x41 */
	void *m_imageCache;        /* +0x44 */
	SceInt32 m_panelReserved;  /* +0x48 */
};

static SceInt32 panelGetItemInfo(SceInt32 idx, const char **outUrl, SceUInt32 *outColor);
static void panelRequestRange(SceInt32 startIdx, PsnAsyncCallback *cb);
static void panelOnItemSelected(SceInt32 idx);
static void panelOnItemError(SceInt32 err);

PsnPanelPage::PsnPanelPage()
	: PsnPageHandlerBase(),
	  m_reservedFlag(false),
	  m_closing(false),
	  m_imageCache(NULL)
{
	s_activePanelPage = this;
}

PsnPanelPage::~PsnPanelPage()
{
	if (m_closing)
		psnAbortAllJobs();
	s_activePanelPage = NULL;
	if (m_imageCache != NULL)
		psnImageCacheDestroy(m_imageCache);
}

void psnSetPanelSelectCallback(PsnPanelSelectCallback cb)
{
	s_panelSelectCb = cb;
}

void PsnPanelPage::onPageInit(void)
{
	static const PsnInitStepFn kSteps[3] = {
		psnAccountManagerInitSession,
		psnAccountManagerAuthenticate,
		psnAccountManagerFetchPanelCategories
	};
	initSteps(kSteps, 3);
}

SceInt32 PsnPanelPage::onPreCreate(void)
{
	if (m_imageCache == NULL) {
		PsnImageCacheParam param;
		param.name = "psn_panel_image_cacheman";
		param.memSize = 0x20000;
		param.poolSize = 0xC0000;
		param.maxItems = 0x10000;
		param.totalSize = 0x200000;
		m_imageCache = psnImageCacheCreate(&param);
	}
	if (psnImageCacheGetHandle(m_imageCache) != NULL)
		psnReloadPage();
	else
		popPage();
	return 0;
}

void PsnPanelPage::onPageClose(void)
{
	psnAccountManagerStop();
	psnTermImageGridListView();
	paf::ui::Widget *list = m_pageWidget->FindChild(paf::IDParam(0x6E794CA8u), 0);
	if (list != NULL)
		list->DestroyWidget();
}

SceInt32 PsnPanelPage::onCheckVisible(const char *, bool *visible)
{
	*visible = isInitialized();
	return 0;
}

void PsnPanelPage::populatePanelList(paf::ui::Widget *container)
{
	if (container->FindChild(paf::IDParam(0x6E794CA8u), 0) == NULL &&
	    g_psnPlugin->TemplateOpen(container, paf::IDParam(0xB1BB771Cu), /* template_panel_list */
				      paf::Plugin::TemplateOpenParam()) != 0)
		return;
	paf::ui::Widget *listWidget = container->FindChild(paf::IDParam(0x6E794CA8u), 0);
	if (listWidget != NULL) {
		PsnGridListViewParam gridParam;
		gridParam.plugin = g_psnPlugin;
		gridParam.listView = static_cast<paf::ui::ListView *>(listWidget);
		gridParam.type = 0;
		gridParam.cacheHandle = psnImageCacheGetHandle(m_imageCache);
		gridParam.itemTemplateHash = 0xBCDB8D71u; /* template_panel_item */
		gridParam.itemCount = psnAccountManagerGetPanelCount(0);
		gridParam.cellSize = paf::math::v2(400.0f, 152.0f);
		gridParam.columns = 2;
		gridParam.getInfoFn = panelGetItemInfo;
		gridParam.requestRangeFn = panelRequestRange;
		gridParam.onSelectFn = panelOnItemSelected;
		gridParam.onErrorFn = panelOnItemError;
		psnSetupImageGridListView(&gridParam);
	}
	paf::ui::Box *box = static_cast<paf::ui::Box *>(container);
	paf::ui::Box::LayoutVars vars = box->m_layout_vars;
	vars.space = 20.0f;
	box->SetLayoutVars(vars);
}

SceInt32 PsnPanelPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "panel_list") == 0) {
		if (psnAccountManagerHasPanelCategory(0)) {
			populatePanelList(widget);
		} else {
			psnAccountManagerFetchPanelRange(0, 0, 15, 
				new PsnMemberCallback<PsnPanelPage>(this, &PsnPanelPage::onPanelsFetched));
		}
	}
	return 0;
}

static SceInt32 panelGetItemInfo(SceInt32 idx, const char **outUrl, SceUInt32 *outColor)
{
	PsnPanelInfo info;
	SceInt32 ret = psnAccountManagerGetPanelInfo(0, idx, &info);
	if (ret == 0) {
		*outUrl = info.url;
		*outColor = info.color;
	}
	return ret;
}

static void panelRequestRange(SceInt32 startIdx, PsnAsyncCallback *cb)
{
	SceInt32 total = psnAccountManagerGetPanelCount(0);
	SceInt32 endIdx = startIdx + 15;
	if (endIdx >= total)
		endIdx = total;
	psnAccountManagerFetchPanelRange(0, static_cast<SceUInt32>(startIdx),
		static_cast<SceUInt32>(endIdx), cb);
}

static void panelOnItemSelected(SceInt32 idx)
{
	PsnPanelInfo info;
	if (psnAccountManagerGetPanelInfo(0, idx, &info) != 0)
		return;
	s_activePanelPage->m_closing = true;
	if (s_activePanelPage->isRootPage()) {
		SceInt32 panelId = info.id;
		psnOpenBusyDialog();
		psnAccountManagerSetProfilePanel(NULL, NULL, NULL, &panelId,
			new PsnMemberCallback<PsnPanelPage>(s_activePanelPage, &PsnPanelPage::onPanelSet));
	} else {
		psnLockInput();
		if (s_panelSelectCb != NULL)
			s_panelSelectCb(info.id, info.url, info.color);
		s_activePanelPage->popPage();
	}
}

static void panelOnItemError(SceInt32 err)
{
	if (s_activePanelPage != NULL) {
		psnShowErrorDialog(err,
			new PsnPageDialogHandler(s_activePanelPage, &PsnPageHandlerBase::popPage));
	}
}

void PsnPanelPage::onPanelsFetched(SceInt32)
{
	if (psnAccountManagerHasPanelCategory(0))
		UIManager::reloadElement("panel_list", false);
}

void PsnPanelPage::onPanelSet(SceInt32 result)
{
	psnCloseBusyDialog();
	if (result == 0) {
		popPage();
		return;
	}
	if (result == static_cast<SceInt32>(0x80AF0021u) || result == PSN_ERR_INVALID_STATE) {
		if (psnAccountManagerIsSessionError(result))
			popPage();
		return;
	}
	psnShowErrorDialog(result, NULL);
}

PsnPageHandlerBase *psnCreatePanelPage(void)
{
	return new PsnPanelPage();
}
