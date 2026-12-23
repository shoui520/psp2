/*
 * SceSettings psn_settings_plugin — PsnAvatarPage (select_avatar)
 * (0x81076cd0..0x8107770c CEX).
 */
#include "psn_settings_internal.h"
#include <generic_page/element_types.h>

class PsnAvatarPage;

static PsnAvatarSelectCallback s_avatarSelectCb = NULL;
static SceUInt32 s_avatarCategoryIdx = 0;
static PsnAvatarPage *s_activeAvatarPage = NULL;

class AvatarDummyJob : public paf::job::JobItem {
public:
	AvatarDummyJob() : paf::job::JobItem("AvatarDmmyJob", NULL) {}
	virtual ~AvatarDummyJob() {}
	virtual SceInt32 Run() { return 0; }
	virtual void Finish(SceInt32)
	{
		UIManager::reloadElement("avatar_list", false);
	}
};

class AvatarFetchCb : public PsnAsyncCallback {
public:
	explicit AvatarFetchCb(PsnAvatarPage *page) : m_page(page) {}
	virtual ~AvatarFetchCb() {}
	virtual void onComplete(SceInt32 result);

	PsnAvatarPage *m_page;
};

class PsnAvatarPage : public PsnPageHandlerBase {
public:
	PsnAvatarPage();
	virtual ~PsnAvatarPage();

	virtual void onPageInit(void);
	virtual void onPreCreate(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, Element *elem);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget);

	void populateAvatarList(paf::ui::Widget *container);
	void onAvatarFetchComplete(SceInt32 result);

	bool m_fetching;                    /* +0x40 */
	bool m_selected;                    /* +0x41 */
	void *m_imageCache;                 /* +0x44 */
	paf::ui::Widget *m_categoryWidget;  /* +0x48 */
};

static void enqueueAvatarDummyJob(void);
static SceInt32 avatarGetItemInfo(SceInt32 idx, const char **outUrl, SceUInt32 *outColor);
static void avatarRequestRange(SceInt32 startIdx, PsnAsyncCallback *cb);
static void avatarOnItemSelected(SceInt32 idx);
static void avatarOnItemError(SceInt32 err);

PsnAvatarPage::PsnAvatarPage()
	: PsnPageHandlerBase(),
	  m_fetching(false),
	  m_selected(false),
	  m_imageCache(NULL),
	  m_categoryWidget(NULL)
{
	s_activeAvatarPage = this;
}

PsnAvatarPage::~PsnAvatarPage()
{
	if (m_selected)
		psnAbortAllJobs();
	s_activeAvatarPage = NULL;
	if (m_imageCache != NULL) {
		psnImageCacheDestroy(m_imageCache);
		m_imageCache = NULL;
	}
}

void psnSetAvatarSelectCallback(PsnAvatarSelectCallback cb)
{
	s_avatarSelectCb = cb;
}

void PsnAvatarPage::onPageInit(void)
{
	static const PsnInitStepFn kSteps[5] = {
		psnAccountManagerInitSession,
		psnAccountManagerAuthenticate,
		psnAccountManagerFetchAvatarCategories1,
		psnAccountManagerFetchAvatarCategories2,
		psnAccountManagerFetchAvatarCategories3
	};
	psnPageInitSteps(this, kSteps, 5);
}

void PsnAvatarPage::onPreCreate(void)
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
		psnPopPage(this);
}

void PsnAvatarPage::onPageClose(void)
{
	psnAbortAllJobs();
	psnTermImageGridListView();
	if (m_pageWidget != NULL) {
		paf::IDParam listId(0x2CBC58BAu);
		paf::ui::Widget *list = m_pageWidget->FindChild(listId, 0);
		if (list != NULL)
			list->DeleteEventCallback(0, NULL, NULL);
	}
}

SceInt32 PsnAvatarPage::onCheckVisible(const char *, bool *visible)
{
	*visible = psnIsAccountDataReady();
	return 0;
}

SceInt32 PsnAvatarPage::onGetValue(const char *elementId, Element *elem)
{
	if (sce_paf_strcmp(elementId, "avatar_category") == 0) {
		ListElement *listElem = static_cast<ListElement *>(elem);
		listElem->m_items.clear();
		char curBuf[64];
		sce_paf_snprintf(curBuf, sizeof(curBuf), "%u", s_avatarCategoryIdx);
		paf::string curStr(curBuf);
		SceAppSettings_736A13B1(elem, curStr.c_str());

		SceUInt32 count = psnAccountManagerGetAvatarCategoryCount();
		for (SceUInt32 i = 0; i < count; ++i) {
			ListItemElement *item = new ListItemElement(true);
			PsnAvatarCategoryInfo info;
			if (psnAccountManagerGetAvatarCategoryInfo(i, &info) == 0) {
				SceAppSettings_5FD4997E(item, "title", info.name);
				char idxBuf[64];
				sce_paf_snprintf(idxBuf, sizeof(idxBuf), "%u", i);
				paf::string idxStr(idxBuf);
				SceAppSettings_5FD4997E(item, "value", idxStr.c_str());
				listElem->addChild(item);
			}
		}
	}
	return 0;
}

void PsnAvatarPage::populateAvatarList(paf::ui::Widget *container)
{
	SceInt32 catId = -1;
	PsnAvatarCategoryInfo catInfo;
	if (psnAccountManagerGetAvatarCategoryInfo(s_avatarCategoryIdx, &catInfo) == 0)
		catId = catInfo.id;

	SceInt32 count = psnAccountManagerGetAvatarCount(s_avatarCategoryIdx);
	if (catId == 99 && count == 0) {
		psnSetStaticText(this, container, 0x28CF3186u, 0);
		return;
	}

	paf::IDParam listId(0x2CBC58BAu);
	paf::ui::Widget *listWidget = container->FindChild(listId, 0);
	if (listWidget == NULL && g_psnPlugin != NULL) {
		paf::IDParam tmplId(0x2D1B3B8Cu); /* template_avatar_list */
		paf::Plugin::TemplateOpenParam openParam;
		if (g_psnPlugin->TemplateOpen(container, tmplId, openParam) != 0)
			return;
		listWidget = container->FindChild(listId, 0);
	}
	if (listWidget != NULL) {
		PsnGridListViewParam gridParam;
		gridParam.plugin = g_psnPlugin;
		gridParam.listView = static_cast<paf::ui::ListView *>(listWidget);
		gridParam.type = static_cast<SceInt32>(s_avatarCategoryIdx);
		gridParam.cacheHandle = psnImageCacheGetHandle(m_imageCache);
		gridParam.itemTemplateHash = 0xBC7142FCu; /* template_avatar_item */
		gridParam.itemCount = psnAccountManagerGetAvatarCount(s_avatarCategoryIdx);
		gridParam.cellWidth = 112.0f;
		gridParam.cellHeight = 112.0f;
		gridParam.columns = 6;
		gridParam.getInfoFn = avatarGetItemInfo;
		gridParam.requestRangeFn = avatarRequestRange;
		gridParam.onSelectFn = avatarOnItemSelected;
		gridParam.onErrorFn = avatarOnItemError;
		psnSetupImageGridListView(&gridParam);
	}
	paf::ui::Box *box = static_cast<paf::ui::Box *>(container);
	paf::ui::Box::LayoutVars vars = box->m_layout_vars;
	vars.space = 20.0f;
	box->SetLayoutVars(vars);
}

void PsnAvatarPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "avatar_category") == 0) {
		paf::IDParam valId(0x4C5DFE96u); /* menuitem_value */
		paf::ui::Widget *valWidget = widget->FindChild(valId, 0);
		m_categoryWidget = valWidget;
		if (valWidget != NULL) {
			paf::math::v4 size = *valWidget->GetSize(0);
			size.set_x(800.0f);
			valWidget->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
		return;
	}
	if (sce_paf_strcmp(elementId, "avatar_list") == 0) {
		if (psnAccountManagerHasAvatarCategory(s_avatarCategoryIdx)) {
			populateAvatarList(widget);
		} else if (!m_fetching) {
			m_fetching = true;
			psnAccountManagerFetchAvatarRange(s_avatarCategoryIdx, 0, 18, new AvatarFetchCb(this));
		}
	}
}

static void enqueueAvatarDummyJob(void)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new AvatarDummyJob());
	paf::job::JobQueue::default_queue->Enqueue(job);
}

SceInt32 PsnAvatarPage::onPress(const char *elementId, const char *value, paf::ui::Widget *)
{
	if (sce_paf_strcmp(elementId, "avatar_category") == 0) {
		psnImageCacheClear(m_imageCache);
		s_avatarCategoryIdx = static_cast<SceUInt32>(sce_paf_atoi(value));
		psnAccountManagerStop();
		psnTermImageGridListView();
		if (!m_fetching)
			enqueueAvatarDummyJob();
	}
	return 0;
}

static SceInt32 avatarGetItemInfo(SceInt32 idx, const char **outUrl, SceUInt32 *outColor)
{
	PsnAvatarItemInfo info;
	SceInt32 ret = psnAccountManagerGetAvatarInfo(static_cast<SceInt32>(s_avatarCategoryIdx), idx, &info);
	if (ret == 0) {
		*outUrl = info.url;
		*outColor = 0;
	}
	return ret;
}

static void avatarRequestRange(SceInt32 startIdx, PsnAsyncCallback *cb)
{
	SceInt32 total = psnAccountManagerGetAvatarCount(s_avatarCategoryIdx);
	SceInt32 endIdx = startIdx + 18;
	if (endIdx >= total)
		endIdx = total;
	psnAccountManagerFetchAvatarRange(s_avatarCategoryIdx, static_cast<SceUInt32>(startIdx),
		static_cast<SceUInt32>(endIdx), cb);
}

static void avatarOnItemSelected(SceInt32 idx)
{
	PsnAvatarItemInfo info;
	if (psnAccountManagerGetAvatarInfo(static_cast<SceInt32>(s_avatarCategoryIdx), idx, &info) != 0)
		return;
	psnNotifyProfilePanelChanged();
	if (s_activeAvatarPage != NULL) {
		s_activeAvatarPage->m_selected = true;
		if (s_avatarSelectCb != NULL)
			s_avatarSelectCb(info.id, info.url);
		psnPopPage(s_activeAvatarPage);
	}
}

static void avatarOnItemError(SceInt32 err)
{
	if (s_activeAvatarPage != NULL) {
		psnShowErrorDialog(err, NULL);
		psnPopPage(s_activeAvatarPage);
	}
}

void PsnAvatarPage::onAvatarFetchComplete(SceInt32 result)
{
	if (!psnIsCurrentPageTop())
		return;
	m_fetching = false;
	if (result == static_cast<SceInt32>(0x80AF0021u)) {
		psnAbortAllJobs();
		enqueueAvatarDummyJob();
		return;
	}
	if (result >= 0 || result == PSN_ERR_INVALID_STATE) {
		enqueueAvatarDummyJob();
		return;
	}
	if (s_activeAvatarPage != NULL) {
		psnShowErrorDialog(result, NULL);
		psnPopPage(s_activeAvatarPage);
	}
}

void AvatarFetchCb::onComplete(SceInt32 result)
{
	if (m_page != NULL)
		m_page->onAvatarFetchComplete(result);
}

PsnPageHandlerBase *psnCreateAvatarPage(void)
{
	return new PsnAvatarPage();
}
