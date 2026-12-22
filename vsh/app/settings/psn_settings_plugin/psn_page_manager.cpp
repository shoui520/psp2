/*
 * SceSettings psn_settings_plugin — page manager & PsnPageHandlerBase
 * (0x81072026..0x8107525c CEX).
 */
#include "psn_settings_internal.h"

namespace {

static paf::Plugin *s_pageMgrPlugin = NULL;
static PsnHttpClient *s_pageHttpClient = NULL;
static void *s_imageCache = NULL;
static paf::thread::Semaphore *s_cacheSema = NULL;
static SceInt32 s_pageMgrState = 0;
static paf::vector<PsnPageHandlerBase *> s_pageStack;

struct PsnPageFactoryEntry {
	const char *pageName;
	PsnPageHandlerBase *(*createFn)(void);
};

static PsnPageHandlerBase *createDefaultPage(void)
{
	return new PsnPageHandlerBase();
}

static const PsnPageFactoryEntry kPageFactories[34] = {
	{ "psn_settings",             createDefaultPage },
	{ "profile",                  createDefaultPage },
	{ "account_management",       createDefaultPage },
	{ "select_avatar",            createDefaultPage },
	{ "select_panel",             createDefaultPage },
	{ "auto_update",              createDefaultPage },
	{ "change_password",          createDefaultPage },
	{ "subaccount_management",    createDefaultPage },
	{ "change_subaccount",        createDefaultPage },
	{ "privacy_setting",          createDefaultPage },
	{ "activation",               createDefaultPage },
	{ "game_activation",          createDefaultPage },
	{ "video_activation",         createDefaultPage },
	{ "psm_activation",           createDefaultPage },
	{ "activate_game",            createDefaultPage },
	{ "deactivate_game",          createDefaultPage },
	{ "activate_video",           createDefaultPage },
	{ "deactivate_video",         createDefaultPage },
	{ "activate_psm",             createDefaultPage },
	{ "deactivate_psm",           createDefaultPage },
	{ "deactivate_all",           createDefaultPage },
	{ "policies",                 createDefaultPage },
	{ "show_tosua",               createDefaultPage },
	{ "show_pp",                  createDefaultPage },
	{ "show_about_us",            createDefaultPage },
	{ "show_health_warnings",     createDefaultPage },
	{ "show_about_ratings",       createDefaultPage },
	{ "show_cr_tm_notice",        createDefaultPage },
	{ "show_sw_usage_terms_scee", createDefaultPage },
	{ "eula",                     createDefaultPage },
	{ "facebook",                 createDefaultPage },
	{ "facebook_delete_account",  createDefaultPage },
	{ "twitter",                  createDefaultPage },
	{ "twitter_delete_account",   createDefaultPage },
};

static void onSigninComplete(SceInt32, void *)
{
	paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
}

} /* anonymous namespace */

PsnPageHandlerBase::PsnPageHandlerBase()
	: m_active(false),
	  m_pageIndex(-1),
	  m_pageId(NULL),
	  m_pageWidget(NULL),
	  m_titleWidget(NULL),
	  m_hasTitle(false),
	  m_isClosing(false),
	  m_isBusy(false),
	  m_ready(false),
	  m_initSteps(NULL),
	  m_initStepCount(0),
	  m_initStepIdx(0),
	  m_needRefresh(false),
	  m_pageState(0)
{
}

PsnPageHandlerBase::~PsnPageHandlerBase()
{
}

void PsnPageHandlerBase::onPageInit(void)
{
	if (psnAccountManagerIsBusy()) {
		onPreCreate();
		return;
	}
	m_ready = false;
	m_initStepIdx = 0;
}

void PsnPageHandlerBase::onPreCreate(void)
{
}

void PsnPageHandlerBase::onTermPage(void)
{
	if (psnAccountManagerIsBusy())
		psnLaunchSigninPlugin(NULL);
}

void psnPageManagerInit(paf::Plugin *plugin)
{
	s_pageMgrPlugin = plugin;
	s_pageHttpClient = new PsnHttpClient(GetGlobalHeapAllocator(), NULL);
	s_pageStack.clear();

	PsnImageCacheParam cacheParam;
	cacheParam.name = "psn_image_cacheman";
	cacheParam.memSize = 0x40000;
	cacheParam.poolSize = 0x30000;
	cacheParam.maxItems = 0x2000;
	cacheParam.totalSize = 0x80000;
	s_imageCache = psnImageCacheCreate(&cacheParam);
	s_cacheSema = new paf::thread::Semaphore("SceVshSettingsPsnMainCacheManContext", 0, 1, 0);
}

void psnPageManagerStart(void)
{
	s_pageMgrState = 1;
}

void psnPageManagerStop(void)
{
	s_pageMgrState = 2;
	psnImageCacheDestroy(s_imageCache);
	s_imageCache = NULL;

	while (!s_pageStack.empty()) {
		PsnPageHandlerBase *page = s_pageStack.back();
		s_pageStack.pop_back();
		if (page != NULL) {
			page->onPageClose();
			delete page;
		}
	}
}

void psnPageManagerExit(void)
{
	if (s_cacheSema != NULL) {
		s_cacheSema->Release();
		s_cacheSema->Acquire();
		delete s_cacheSema;
		s_cacheSema = NULL;
	}
	delete s_pageHttpClient;
	s_pageHttpClient = NULL;
}

void psnPageManagerOnPageOpen(const char *pageId, SceInt32 mode, paf::ui::Widget *pageWidget)
{
	if (mode != 0 || pageId == NULL)
		return;

	for (SceUInt32 i = 0; i < 34u; ++i) {
		if (sce_paf_strcmp(pageId, kPageFactories[i].pageName) == 0) {
			if (!s_pageStack.empty()) {
				PsnPageHandlerBase *top = s_pageStack.back();
				if (top != NULL && top->m_pageIndex == static_cast<SceInt32>(i))
					return;
			}
			PsnPageHandlerBase *page = kPageFactories[i].createFn();
			endTextFieldEdit();
			s_pageStack.push_back(page);
			page->m_pageIndex = static_cast<SceInt32>(i);
			page->m_pageId = kPageFactories[i].pageName;
			page->m_pageWidget = pageWidget;
			if (psnAccountManagerGetInitResult() >= 0) {
				page->m_active = true;
				page->onPageInit();
			}
			return;
		}
	}

	PsnPageHandlerBase *fallback = new PsnPageHandlerBase();
	s_pageStack.push_back(fallback);
}

void psnPageManagerOnPageActivate(const char *, SceInt32 mode)
{
	if (s_pageStack.empty())
		return;
	PsnPageHandlerBase *top = s_pageStack.back();
	if (mode != 0 && top != NULL)
		top->onPageResume();
}

void psnPageManagerOnPageDeactivate(const char *, SceInt32 mode)
{
	if (s_pageStack.empty())
		return;
	PsnPageHandlerBase *top = s_pageStack.back();
	if (mode != 0) {
		if (top != NULL) {
			top->onPageClose();
			delete top;
		}
		s_pageStack.pop_back();
	} else if (top != NULL) {
		top->onBack();
	}
}

SceInt32 psnPageManagerOnCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return static_cast<SceInt32>(0x80100801u);
	if (s_pageMgrState == 1 && !s_pageStack.empty())
		return s_pageStack.back()->onCheckVisible(elementId, visible);
	*visible = false;
	return 0;
}

SceInt32 psnPageManagerOnGetValue(const char *elementId, Element *elem)
{
	if (elementId == NULL || elem == NULL)
		return static_cast<SceInt32>(0x80100801u);
	if (!s_pageStack.empty())
		return s_pageStack.back()->onGetValue(elementId, elem);
	return static_cast<SceInt32>(0x80100801u);
}

SceInt32 psnPageManagerOnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (elementId == NULL)
		return static_cast<SceInt32>(0x80100801u);
	if (!s_pageStack.empty())
		s_pageStack.back()->onPostCreate(elementId, widget);
	return 0;
}

SceInt32 psnPageManagerOnPress(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	if (elementId == NULL)
		return static_cast<SceInt32>(0x80100801u);
	if (sce_paf_strcmp(elementId, "signin") == 0) {
		psnLaunchSigninPlugin(onSigninComplete);
		return 0;
	}
	if (!s_pageStack.empty())
		return s_pageStack.back()->onPress(elementId, value, widget);
	return 0;
}

SceInt32 psnPageManagerOnEvent(void *)
{
	return 0;
}

void psnPageManagerOpenPolicies(void)
{
	UIManager::open("psn_settings_policies.xml", NULL, 0);
}
