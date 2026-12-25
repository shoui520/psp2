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

class PsnAvatarPage : public PsnPageHandlerBase {
public:
	PsnAvatarPage();
	virtual ~PsnAvatarPage();

	virtual void onPageInit(void);
	virtual SceInt32 onPreCreate(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, Element *elem);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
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
	if (m_imageCache != NULL)
		psnImageCacheDestroy(m_imageCache);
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
	initSteps(kSteps, 5);
}

SceInt32 PsnAvatarPage::onPreCreate(void)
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

void PsnAvatarPage::onPageClose(void)
{
	psnAccountManagerStop();
	psnTermImageGridListView();
	paf::ui::Widget *list = m_pageWidget->FindChild(paf::IDParam(0x2CBC58BAu), 0);
	if (list != NULL)
		list->DestroyWidget();
}

SceInt32 PsnAvatarPage::onCheckVisible(const char *, bool *visible)
{
	*visible = isInitialized();
	return 0;
}

SceInt32 PsnAvatarPage::onGetValue(const char *elementId, Element *elem)
{
	if (sce_paf_strcmp(elementId, "avatar_category") == 0) {
		ListElement *listElem = static_cast<ListElement *>(elem);
		listElem->m_items.clear();
		char curBuf[64];
		sce_paf_snprintf(curBuf, sizeof(curBuf), "%u", s_avatarCategoryIdx);
		{
			paf::string curStr(curBuf);
			SceAppSettings_736A13B1(elem, curStr.c_str());
		}

		SceUInt32 count = psnAccountManagerGetAvatarCategoryCount();
		for (SceUInt32 i = 0; i < count; ++i) {
			ListItemElement *item = new ListItemElement(true);
			PsnAvatarCategoryInfo info;
			if (psnAccountManagerGetAvatarCategoryInfo(i, &info) == 0) {
				SceAppSettings_5FD4997E(item, "title", info.name);
				char idxBuf[64];
				sce_paf_snprintf(idxBuf, sizeof(idxBuf), "%u", i);
				{
					paf::string idxStr(idxBuf);
					SceAppSettings_5FD4997E(item, "value", idxStr.c_str());
				}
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
		setStaticText(container, 0x28CF3186u, 232.0f, false);
		return;
	}

	if (container->FindChild(paf::IDParam(0x2CBC58BAu), 0) == NULL &&
	    g_psnPlugin->TemplateOpen(container, paf::IDParam(0x2D1B3B8Cu), /* template_avatar_list */
				      paf::Plugin::TemplateOpenParam()) != 0)
		return;
	paf::ui::Widget *listWidget = container->FindChild(paf::IDParam(0x2CBC58BAu), 0);
	if (listWidget != NULL) {
		PsnGridListViewParam gridParam;
		gridParam.plugin = g_psnPlugin;
		gridParam.listView = static_cast<paf::ui::ListView *>(listWidget);
		gridParam.type = static_cast<SceInt32>(s_avatarCategoryIdx);
		gridParam.cacheHandle = psnImageCacheGetHandle(m_imageCache);
		gridParam.itemTemplateHash = 0xBC7142FCu; /* template_avatar_item */
		gridParam.itemCount = psnAccountManagerGetAvatarCount(s_avatarCategoryIdx);
		gridParam.cellSize = paf::math::v2(112.0f, 112.0f);
		gridParam.columns = 6;
		gridParam.getInfoFn = avatarGetItemInfo;
		gridParam.requestRangeFn = avatarRequestRange;
		gridParam.onSelectFn = avatarOnItemSelected;
		gridParam.onErrorFn = avatarOnItemError;
		psnSetupImageGridListView(&gridParam);
		if (m_categoryWidget != NULL)
			m_categoryWidget->SetFocusDirectionWidget(1, listWidget);
	}
	paf::ui::Box *box = static_cast<paf::ui::Box *>(container);
	paf::ui::Box::LayoutVars vars = box->m_layout_vars;
	vars.space = 20.0f;
	box->SetLayoutVars(vars);
}

SceInt32 PsnAvatarPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "avatar_category") == 0) {
		paf::ui::Widget *valWidget =
			widget->FindChild(paf::IDParam(0x4C5DFE96u), 0); /* menuitem_value */
		m_categoryWidget = valWidget;
		if (valWidget != NULL) {
			valWidget->SetAlign(0, valWidget->m_align_y, valWidget->m_align_z, NULL);
			paf::math::v4 size = *valWidget->GetSize(0);
			size.set_x(800.0f);
			valWidget->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
		return 0;
	}
	if (sce_paf_strcmp(elementId, "avatar_list") == 0) {
		if (psnAccountManagerHasAvatarCategory(s_avatarCategoryIdx)) {
			populateAvatarList(widget);
		} else if (!m_fetching) {
			m_fetching = true;
			psnAccountManagerFetchAvatarRange(s_avatarCategoryIdx, 0, 18, 
				new PsnMemberCallback<PsnAvatarPage>(this,
					&PsnAvatarPage::onAvatarFetchComplete));
		}
	}
	return 0;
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
	psnLockInput();
	s_activeAvatarPage->m_selected = true;
	if (s_avatarSelectCb != NULL)
		s_avatarSelectCb(info.id, info.url);
	s_activeAvatarPage->popPage();
}

static void avatarOnItemError(SceInt32 err)
{
	if (s_activeAvatarPage != NULL) {
		psnShowErrorDialog(err,
			new PsnPageDialogHandler(s_activeAvatarPage, &PsnPageHandlerBase::popPage));
	}
}

void PsnAvatarPage::onAvatarFetchComplete(SceInt32 result)
{
	if (!psnIsPageOpen(this))
		return;
	m_fetching = false;
	if (result == static_cast<SceInt32>(0x80AF0021u)) {
		psnAccountManagerStop();
		enqueueAvatarDummyJob();
		return;
	}
	if (result >= 0 || result == PSN_ERR_INVALID_STATE) {
		enqueueAvatarDummyJob();
		return;
	}
	psnShowErrorDialog(result,
		new PsnPageDialogHandler(s_activeAvatarPage, &PsnPageHandlerBase::popPage));
}

PsnPageHandlerBase *psnCreateAvatarPage(void)
{
	return new PsnAvatarPage();
}
