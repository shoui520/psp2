/*
 * SceSettings psn_settings_plugin — page manager & PsnPageHandlerBase
 * (0x81072026..0x8107525c CEX).
 */
#include "psn_settings_internal.h"
#include <common/char_encoding.h>

namespace paf {
namespace inputdevice {
namespace pad {
bool IsLocked(void);
void Lock(void);
void Unlock(void);
}
namespace touchscreen {
bool IsLocked(SceUInt32 port);
void Lock(SceUInt32 port);
void Unlock(SceUInt32 port);
}
}
}

extern "C" {
int32_t ScePafMisc_C51EF81D(void);
void SceSystemSettingsCore_A6927617(paf::ui::Widget *widget, void *items);
SceInt32 sceRegMgrIsBlueScreen(SceInt32 err);
}
extern void showSystemError(SceInt32 err, SceInt32 flags);

paf::Plugin *g_psnPlugin = NULL;
PsnHttpClient *g_psnPageHttpClient = NULL;
void *g_psnImageCache = NULL;

namespace {

static paf::thread::Semaphore *s_cacheSema = NULL;
static SceInt32 s_pageMgrState = 0;
static paf::vector<PsnPageHandlerBase *> s_pageStack;

template <typename T, SceSize N>
SceSize psnArrayCount(const T (&)[N])
{
	return N;
}

struct PsnLocaleList {
	const SceInt32 *locales;
	SceSize count;
};

struct PsnButtonLocales {
	const char *elementId;
	const PsnLocaleList *locales;
};

/* the languages whose text for a button is too long for it on PS Vita TV */
static const SceInt32 kChangePasswordLocales[3] = { 8, 2, 5 };
static const SceInt32 kFormButtonLocales[2] = { 8, 4 };
static PsnLocaleList s_changePasswordLocales = {
	kChangePasswordLocales, psnArrayCount(kChangePasswordLocales)
};
static PsnLocaleList s_formButtonLocales = {
	kFormButtonLocales, psnArrayCount(kFormButtonLocales)
};
static const PsnButtonLocales kButtonLocales[4] = {
	{ "change_subaccount_password", &s_changePasswordLocales },
	{ "cancel", &s_formButtonLocales },
	{ "policies", &s_formButtonLocales },
	{ "send", &s_formButtonLocales },
};

struct PsnPageFactoryEntry {
	const char *pageName;
	PsnPageHandlerBase *(*createFn)(void);
};

static const PsnPageFactoryEntry kPageFactories[34] = {
	{ "psn_settings",             psnCreateMainPage },
	{ "profile",                  psnCreateProfilePage },
	{ "account_management",       psnCreateAccountInfoPage },
	{ "select_avatar",            psnCreateAvatarPage },
	{ "select_panel",             psnCreatePanelPage },
	{ "auto_update",              psnCreateAutoUpdatePage },
	{ "change_password",          psnCreateChangePasswordPage },
	{ "subaccount_management",    psnCreateSubaccountPage },
	{ "change_subaccount",        psnCreateChangeSubaccountPage },
	{ "privacy_setting",          psnCreatePrivacyPage },
	{ "activation",               psnCreateActivationPage },
	{ "game_activation",          psnCreateActivationPage },
	{ "video_activation",         psnCreateActivationPage },
	{ "psm_activation",           psnCreateActivationPage },
	{ "activate_game",            psnCreateActivationPage },
	{ "deactivate_game",          psnCreateActivationPage },
	{ "activate_video",           psnCreateActivationPage },
	{ "deactivate_video",         psnCreateActivationPage },
	{ "activate_psm",             psnCreateActivationPage },
	{ "deactivate_psm",           psnCreateActivationPage },
	{ "deactivate_all",           psnCreateActivationPage },
	{ "policies",                 psnCreatePoliciesPage },
	{ "show_tosua",               psnCreatePolicyViewPage },
	{ "show_pp",                  psnCreatePolicyViewPage },
	{ "show_about_us",            psnCreatePolicyViewPage },
	{ "show_health_warnings",     psnCreatePolicyViewPage },
	{ "show_about_ratings",       psnCreatePolicyViewPage },
	{ "show_cr_tm_notice",        psnCreatePolicyViewPage },
	{ "show_sw_usage_terms_scee", psnCreatePolicyViewPage },
	{ "eula",                     psnCreateEulaPage },
	{ "facebook",                 psnCreateFacebookPage },
	{ "facebook_delete_account",  psnCreateFacebookPage },
	{ "twitter",                  psnCreateTwitterPage },
	{ "twitter_delete_account",   psnCreateTwitterDeletePage },
};

static SceInt32 s_errorDialogId = -1;
static SceInt32 s_modalDialogId = -1;
static SceInt32 s_busyDialogId = -1;
static SceInt32 s_plusDialogId = -1;
static paf::ui::Widget *s_psnBgPlane = NULL;
static SceInt32 s_signinResult = 0;
static void (*s_afterSigninClose)(void) = NULL;
static paf::string s_signinPassword;

static inline void closeBusyDialog(void)
{
	if (s_busyDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_busyDialogId);
		s_busyDialogId = -1;
	}
}

/* the sign-in dialog closed where it is open, and what goes on after it called */
static inline void closeSigninDialog(void (*next)(void))
{
	if (s_modalDialogId > 0) {
		paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
		s_signinResult = 1;
		SceCommonGuiDialog_BC311DC0(s_modalDialogId);
		s_afterSigninClose = next;
	} else if (next != NULL) {
		next();
	}
}

static void backToPsnSettings(void)
{
	UIManager::backToPage("psn_settings", true);
}

static void reloadPsnTopPage(void)
{
	PsnPageHandlerBase *top = s_pageStack.back();
	if (top != NULL) {
		psnReloadPage();
		top->onPageInit();
	}
}

static void onImageCacheDestroyed(void)
{
	s_cacheSema->Release();
}

class ButtonTextAdjustListener : public paf::ui::EventListener {
public:
	explicit ButtonTextAdjustListener(paf::ui::Widget *btn) : m_btn(btn) {}
	virtual int32_t Do(int32_t, paf::ui::Handler *self, paf::ui::Event *)
	{
		paf::ui::Text *text = static_cast<paf::ui::Text *>(self);
		SceUInt32 lines;
		text->GetLineCount(lines);
		if (lines == 1) {
			if (m_btn->GetSize(0)->extract_x() < 760.0f) {
				m_btn->SetAlign(1, m_btn->m_align_y, m_btn->m_align_z, NULL);
				m_btn->SetOrigin(1, m_btn->m_origin_y, m_btn->m_origin_z, NULL);
			}
			text->SetAdjust(2, text->m_adjust_y, text->m_adjust_z);
		} else {
			m_btn->SetAlign(2, m_btn->m_align_y, m_btn->m_align_z, NULL);
			m_btn->SetOrigin(2, m_btn->m_origin_y, m_btn->m_origin_z, NULL);
			paf::math::v4 pos = m_btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(380.0f);
			m_btn->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			paf::math::v4 sz = *m_btn->GetSize(0);
			sz.set_x(760.0f);
			m_btn->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
		return 0;
	}
	paf::ui::Widget *m_btn;
};

class FatalErrorCloseCallback : public PsnAsyncCallback {
public:
	virtual void onComplete(SceInt32)
	{
		closeBusyDialog();
		if (UIManager::isSubMode()) {
			UIManager::closeAllPages();
			return;
		}
		if (UIManager::backToPage(NULL, false) == static_cast<SceInt32>(0x80100841u)) {
			paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
			if (mainPlugin != NULL) {
				SystemSettingsMainInterface *iface =
					static_cast<SystemSettingsMainInterface *>(mainPlugin->GetInterface(1));
				if (iface != NULL)
					iface->onCloseAll();
			}
		}
	}
};

class PasswordVerifyCallback : public PsnAsyncCallback {
public:
	PasswordVerifyCallback(void (*cb)(SceInt32, void *), void *userdata)
		: m_cb(cb), m_userdata(userdata) {}
	virtual void onComplete(SceInt32 result)
	{
		if (paf::inputdevice::pad::IsLocked())
			paf::inputdevice::pad::Unlock();
		if (paf::inputdevice::touchscreen::IsLocked(0))
			paf::inputdevice::touchscreen::Unlock(0);
		if (m_cb != NULL)
			m_cb(result, m_userdata);
	}
	SceInt32 m_reserved;
	void (*m_cb)(SceInt32, void *);
	void *m_userdata;
};

class PageInitStepCallback : public PsnAsyncCallback {
public:
	explicit PageInitStepCallback(PsnPageHandlerBase *page) : m_page(page) {}
	virtual void onComplete(SceInt32 result)
	{
		if (!psnIsPageOpen(m_page))
			return;
		if (result == 0) {
			++m_page->m_initStepIdx;
			m_page->runNextInitStep();
			return;
		}
		if (result == 1000) {
			closeBusyDialog();
			if (m_page->m_pageWidget != NULL)
				m_page->m_pageWidget->Hide(0xff, NULL, NULL, 0.0f);
			return;
		}
		if (result == PSN_ERR_INVALID_STATE)
			m_page->m_needRefresh = true;
		m_page->onLeave();

		paf::ui::Widget *widget = m_page->m_pageWidget;
		closeBusyDialog();
		PsnPageDialogHandler::Method method;
		if (result == static_cast<SceInt32>(0x80551014u)) {
			method = &PsnPageHandlerBase::signOut;
		} else {
			if (result == 1 && m_page->m_active) {
				m_page->popPage();
				return;
			}
			method = &PsnPageHandlerBase::onPostInit;
		}
		if (widget != NULL)
			widget->Show(0xff, NULL, NULL, 0.0f);
		m_page->m_active = false;
		psnShowErrorDialog(result, new PsnPageDialogHandler(m_page, method));
	}
	PsnPageHandlerBase *m_page;
};

static void handleAccountStateChange(void)
{
	if (psnAccountManagerIsDialogBusy())
		return;
	if (psnAccountManagerIsAnyJobOrDialogBusy())
		return;
	bool prevHasAcc = psnAccountManagerHasAccount();
	bool prevSignedIn = psnAccountManagerIsSignedIn();
	psnAccountManagerRefreshSignInState();
	bool curHasAcc = psnAccountManagerHasAccount();
	bool curSignedIn = psnAccountManagerIsSignedIn();
	bool sessionValid = false;
	if (psnAccountManagerIsSessionActive())
		sessionValid = psnAccountManagerIsCommerce2SessionValid();

	PsnPageHandlerBase *top = s_pageStack.back();
	if ((!curHasAcc || !curSignedIn || sessionValid) &&
	    prevHasAcc == curHasAcc && prevSignedIn == curSignedIn) {
		if (top != NULL)
			top->onPostEvent();
		return;
	}
	psnAccountManagerResetCommerce2();
	if (top == NULL)
		return;
	if (sce_paf_strcmp(top->m_pageId, "psn_settings") == 0) {
		closeSigninDialog(reloadPsnTopPage);
	} else if (sce_paf_strcmp(top->m_pageId, "auto_update") == 0) {
		top->onPageInit();
	} else {
		closeBusyDialog();
		closeSigninDialog(backToPsnSettings);
	}
}

class PasswordPromptOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	explicit PasswordPromptOpenHandler(SceInt32 priority) : m_priority(priority) {}
	virtual void operator()(SceInt32)
	{
		psnLaunchSigninPlugin(m_priority);
	}

	SceInt32 m_priority;
};

} /* anonymous namespace */

void psnFillErrorDialogParam(CommonGuiMessageDialogParam *param)
{
	wchar_t numBuf[16] = { 0 };

	switch (param->type) {
	case static_cast<SceInt32>(0x8010382Du):
		param->messageId = (psnAccountManagerGetDrmResult() <= 3) ? 0xED1F4838u : 0x832354E8u;
		sce_paf_swprintf(numBuf, 16, L"%d", psnAccountManagerGetDrmResult());
		break;
	case static_cast<SceInt32>(0x80550821u):
		param->messageId = 0x07EB1F13u;
		break;
	case static_cast<SceInt32>(0x80550F16u):
		param->messageId = 0x43E94314u;
		break;
	case static_cast<SceInt32>(0x80550F91u):
	case static_cast<SceInt32>(0x80550F95u):
	case static_cast<SceInt32>(0x80551005u):
		param->messageId = 0xADAF0EBAu;
		break;
	case static_cast<SceInt32>(0x80550F93u):
		param->messageId = 0xD25537E8u;
		break;
	case static_cast<SceInt32>(0x80551014u):
		param->buttonCount = 1;
		param->defaultButton = 1;
		param->cancelButton = 0;
		param->messageId = 0xD7D2840Bu;
		break;
	case static_cast<SceInt32>(0x8055101Bu):
	case static_cast<SceInt32>(0x8055101Cu):
		param->messageId = 0x6FF4BFE4u;
		break;
	case static_cast<SceInt32>(0x8055101Du):
		param->messageId = 0x391BA5FAu;
		break;
	case static_cast<SceInt32>(0x8055102Au):
	case static_cast<SceInt32>(0x80551041u):
		param->messageId = 0x84A8F1B0u;
		break;
	case static_cast<SceInt32>(0x80551044u):
		param->messageId = 0xDBE504BCu;
		break;
	case static_cast<SceInt32>(0x80558228u):
	case static_cast<SceInt32>(0x80558350u):
		sce_paf_swprintf(numBuf, 16, L"%d", psnAccountManagerGetDrmResult());
		param->messageId = 0x4F66B4F0u;
		break;
	case static_cast<SceInt32>(0x808A0384u):
	case static_cast<SceInt32>(0x808F0460u):
		param->messageId = 0xFE9FF86Au;
		break;
	case static_cast<SceInt32>(0x808F048Bu):
		sce_paf_swprintf(numBuf, 16, L"%d", psnAccountManagerGetDrmResult());
		param->messageId = 0x71FCAB00u;
		break;
	case PSN_ERR_INVALID_STATE:
		param->type = 0;
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		break;
	case PSN_ERR_WRONG_EMAIL:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		param->messageId = 0x462FD403u;
		break;
	case PSN_ERR_WRONG_PASSWORD:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		param->messageId = 0x7398FC27u;
		break;
	case PSN_ERR_PW_MISMATCH:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		param->messageId = 0x33750881u;
		break;
	case PSN_ERR_SUBACCOUNT_DENIED:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		param->messageId = 0x5A21866Au;
		break;
	case PSN_ERR_NO_MEMORY_CARD:
		param->type = static_cast<SceInt32>(0x80010013u);
		param->buttonCount = 1;
		param->defaultButton = 1;
		param->cancelButton = 0;
		param->messageId = 0xDC27698Fu;
		break;
	default:
		break;
	}
	if (numBuf[0] != 0)
		param->title.args.push_back(numBuf);
}

namespace {

static void setupPsnBackground(void)
{
	paf::ui::Scene *bgRoot = UIManager::getBgPageRoot();
	if (bgRoot == NULL)
		return;
	s_psnBgPlane = SETTINGS_WIDGET_CAST(paf::ui::Plane,
		bgRoot->FindChild(paf::IDParam(0xEBFCF606u), 0));
	if (s_psnBgPlane != NULL)
		return;
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	if (mainPlugin == NULL)
		return;
	if (mainPlugin->TemplateOpen(bgRoot, paf::IDParam(0x74FEA2F3u),
				     paf::Plugin::TemplateOpenParam()) != 0)
		return;
	s_psnBgPlane = SETTINGS_WIDGET_CAST(paf::ui::Plane,
		bgRoot->FindChild(paf::IDParam(0xEBFCF606u), 0));
	if (s_psnBgPlane == NULL)
		return;
	SceInt32 res;
	if (UIManager::isStandaloneMode())
		res = s_psnBgPlane->SetColor(paf::math::v4(0.0f, 0.0f, 1.0f, 1.0f), NULL, 0x10001, 0,
					     0.0f, NULL, NULL);
	else
		res = s_psnBgPlane->SetTexture(
			g_psnPlugin->GetTexture(paf::IDParam(0x316754D2u))); /* tex_psn_bg */
	if (res == 0)
		s_psnBgPlane->Show(0xff, NULL, NULL, 0.0f);
}

/* the PlayStation Plus dialog's button passed on to the page */
class PlusDialogHandler : public CommonGuiDialogHandler {
public:
	explicit PlusDialogHandler(PsnPageHandlerBase *page) : m_page(page) {}
	virtual void operator()(SceInt32, SceInt32 button)
	{
		s_plusDialogId = -1;
		if (psnIsPageOpen(m_page))
			m_page->onEvent(button);
	}

	PsnPageHandlerBase *m_page;
};

} /* anonymous namespace */

void psnOnSigninComplete(SceInt32 result, void *arg)
{
	s_signinResult = result;
	paf::common::Utf16ToUtf8(paf::wstring(static_cast<const wchar_t *>(arg)), &s_signinPassword);
	paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
	SceCommonGuiDialog_BC311DC0(s_modalDialogId);
}

bool psnIsPageOpen(PsnPageHandlerBase *page)
{
	if (s_pageMgrState != 1 || s_pageStack.empty())
		return false;
	for (SceSize i = 0; i < s_pageStack.size(); ++i) {
		if (s_pageStack[i] == page)
			return true;
	}
	return false;
}

void PsnPageDialogHandler::operator()(SceInt32 dialogId, SceInt32 button)
{
	(void)dialogId;
	(void)button;
	if (m_page != NULL && psnIsPageOpen(m_page) && m_method != NULL)
		(m_page->*m_method)();
}

PsnPageContext::~PsnPageContext()
{
}

PsnPageHandlerBase::PsnPageHandlerBase()
	: m_hasTitle(false),
	  m_isOpened(false),
	  m_isPopPending(false),
	  m_ready(false),
	  m_initSteps(NULL),
	  m_initStepCount(0),
	  m_initStepIdx(0),
	  m_needRefresh(false),
	  m_context(NULL)
{
}

PsnPageHandlerBase::~PsnPageHandlerBase()
{
	delete m_context;
}

void PsnPageHandlerBase::runNextInitStep(void)
{
	if (m_initStepIdx < m_initStepCount) {
		m_initSteps[m_initStepIdx](new PageInitStepCallback(this));
		if (!m_needRefresh)
			onTermPage();
		return;
	}
	m_active = false;
	m_ready = true;
	closeBusyDialog();
	if (m_pageWidget != NULL) {
		m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
		onLeave();
	}
	SceInt32 ret = onPreCreate();
	if (ret != 0)
		psnShowErrorDialog(ret, new PsnPageDialogHandler(this, &PsnPageHandlerBase::onPostInit));
}

void PsnPageHandlerBase::setupBackButton(void)
{
	paf::ui::Widget *btn =
		m_pageWidget->FindChild(paf::IDParam(0x4810335Bu), 0); /* main_page_button_back */
	if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName()))
		btn->AddEventListener(0x10000008,
			new PsnPageEventListener(this, &PsnPageHandlerBase::popPage), true);
}

void PsnPageHandlerBase::applyTitle(void)
{
	if (!m_titleText.empty()) {
		paf::ui::Widget *title = m_pageWidget->FindChild(paf::IDParam(0x857FDA14u), 0);
		title->SetString(m_titleText);
	}
	if (!m_hasTitle)
		m_hasTitle = true;
}

void PsnPageHandlerBase::onTitleTextLayout(void)
{
	if (!psnIsPageOpen(this))
		return;
	SceUInt32 lineCount;
	static_cast<paf::ui::Text *>(m_titleWidget)->GetLineCount(lineCount);
	if (lineCount > 1) {
		static_cast<paf::ui::Text *>(m_titleWidget)->SetLayoutAttribute(
			static_cast<paf::graph::TextLayoutAttribute>(5), 24.0f);
		scePafWidgetSetFontSize(m_titleWidget, 24.0f,
			static_cast<paf::graph::TextStyleAttribute>(1), 0, 0);
	}
}

void PsnPageHandlerBase::setupTitle(void)
{
	paf::ui::Widget *root = m_pageWidget;
	if (root == NULL)
		return;
	m_titleWidget = SETTINGS_WIDGET_CAST(paf::ui::Text,
		root->FindChild(paf::IDParam(0x857FDA14u), 0)); /* main_page_title_text */
	if (m_titleWidget != NULL) {
		paf::math::v4 sz(912.0f, 0.0f, 0.0f, 0.0f);
		m_titleWidget->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		static_cast<paf::ui::Text *>(m_titleWidget)->SetLayoutAttribute(
			static_cast<paf::graph::TextLayoutAttribute>(13), true);
		m_titleWidget->AddEventListener(0x100004,
			new PsnPageEventListener(this, &PsnPageHandlerBase::onTitleTextLayout), false);
	}
}

/* signed out: the main page shown again, any other page left for it */
void PsnPageHandlerBase::onSignedOut(void)
{
	if (paf::inputdevice::pad::IsLocked())
		paf::inputdevice::pad::Unlock();
	if (paf::inputdevice::touchscreen::IsLocked(0))
		paf::inputdevice::touchscreen::Unlock(0);
	if (sce_paf_strcmp(m_pageId, "psn_settings") == 0) {
		if (m_pageWidget != NULL)
			m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
		psnReloadPage();
		onPageInit();
	} else {
		closeBusyDialog();
		closeSigninDialog(backToPsnSettings);
	}
}

bool PsnPageHandlerBase::isInitialized(void)
{
	return m_ready;
}

void PsnPageHandlerBase::setInitialized(void)
{
	m_ready = true;
}

bool PsnPageHandlerBase::isRootPage(void)
{
	bool ret = false;
	if (!s_pageStack.empty())
		ret = (s_pageStack[0] == this);
	return ret;
}

static const PsnInitStepFn kDefaultPageInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate,
};

void PsnPageHandlerBase::onPageInit(void)
{
	initSteps(kDefaultPageInitSteps, 2);
}

void PsnPageHandlerBase::onTermPage(void)
{
	if (psnAccountManagerIsBusy())
		psnOpenBusyDialog();
}

void psnPageManagerInit(paf::Plugin *plugin)
{
	g_psnPlugin = plugin;
	g_psnPageHttpClient = new PsnHttpClient(GetGlobalHeapAllocator(), NULL);
	s_pageStack.clear();

	psnTwitterInit();

	PsnImageCacheParam cacheParam;
	cacheParam.name = "psn_image_cacheman";
	cacheParam.memSize = 0x40000;
	cacheParam.poolSize = 0x30000;
	cacheParam.maxItems = 0x2000;
	cacheParam.totalSize = 0x80000;
	g_psnImageCache = psnImageCacheCreate(&cacheParam);
	s_cacheSema = new paf::thread::Semaphore("SceVshSettingsPsnMainCacheManContext", 0, 1, 0);
	psnImageCacheSetDestroyCallback(g_psnImageCache, onImageCacheDestroyed);
}

void psnPageManagerStart(void)
{
	s_pageMgrState = 1;
}

void psnPageManagerStop(void)
{
	s_pageMgrState = 2;
	psnImageCacheDestroy(g_psnImageCache);
	g_psnImageCache = NULL;
	if (s_psnBgPlane != NULL) {
		s_psnBgPlane->DestroyWidget();
		s_psnBgPlane = NULL;
	}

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
	psnTwitterExit();
	s_cacheSema->Acquire();
	delete s_cacheSema;
	s_cacheSema = NULL;
	delete g_psnPageHttpClient;
	g_psnPageHttpClient = NULL;
}

void psnPageManagerOnPageOpen(const char *pageId, SceInt32 mode, paf::ui::Widget *pageWidget)
{
	if (mode != 0)
		return;

	for (SceInt32 i = 0; i < 34; ++i) {
		if (sce_paf_strcmp(pageId, kPageFactories[i].pageName) == 0) {
			if (!s_pageStack.empty() && s_pageStack.back() != NULL &&
			    s_pageStack.back()->m_pageIndex == i)
				return;
			PsnPageHandlerBase *page = kPageFactories[i].createFn();
			endTextFieldEdit();
			s_pageStack.push_back(page);
			page->m_pageIndex = i;
			page->m_pageId = kPageFactories[i].pageName;
			page->m_pageWidget = pageWidget;
			setupPsnBackground();
			page->setupTitle();
			SceInt32 ret = psnAccountManagerGetInitResult();
			if (ret < 0) {
				psnShowErrorDialog(ret, new PsnPageDialogHandler(page, &PsnPageHandlerBase::popPage));
			} else {
				page->m_active = true;
				page->onPageInit();
			}
			return;
		}
	}

	PsnPageHandlerBase *page = new PsnPageHandlerBase();
	s_pageStack.push_back(page);
	page->popPage();
}

void psnPageManagerOnPageActivate(const char *, SceInt32 mode)
{
	if (mode != 0) {
		if (!s_pageStack.empty())
			s_pageStack.back()->onBack();
	} else if (!s_pageStack.empty()) {
		PsnPageHandlerBase *top = s_pageStack.back();
		if (top->isRootPage())
			top->setupBackButton();
		top->onPageResume();
		top->m_isOpened = true;
		if (top->m_isPopPending) {
			top->m_isPopPending = false;
			UIManager::backToPage(NULL, false);
		}
	}
}

void psnPageManagerOnPageDeactivate(const char *, SceInt32 mode)
{
	if (mode != 0) {
		if (!s_pageStack.empty()) {
			s_pageStack.back()->onPageClose();
			delete s_pageStack.back();
			s_pageStack.pop_back();
		}
	} else if (!s_pageStack.empty()) {
		s_pageStack.back()->onCancel();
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
	if (elementId == NULL || widget == NULL)
		return static_cast<SceInt32>(0x80100801u);
	if (s_pageStack.empty())
		return static_cast<SceInt32>(0x80100801u);
	PsnPageHandlerBase *top = s_pageStack.back();
	top->applyTitle();
	top->onPostCreate(elementId, widget);
	return 0;
}

SceInt32 psnPageManagerOnPress(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return static_cast<SceInt32>(0x80100801u);
	if (s_pageStack.empty())
		return static_cast<SceInt32>(0x80100801u);
	SceInt32 cmp = sce_paf_strcmp(elementId, "cancel");
	PsnPageHandlerBase *top = s_pageStack.back();
	if (cmp == 0) {
		top->popPage();
		return static_cast<SceInt32>(0x8010084Cu);
	}
	return top->onPress(elementId, value, widget);
}

SceInt32 psnPageManagerOnEvent(void *event)
{
	if (!s_pageStack.empty() && *static_cast<SceUInt32 *>(event) == 0x10000003u)
		handleAccountStateChange();
	return 0;
}

void psnPageManagerOpenPolicies(void)
{
	UIManager::open("psn_settings_policies.xml", NULL, 0);
}

void PsnPageHandlerBase::initSteps(const PsnInitStepFn *steps, SceInt32 count)
{
	if (psnAccountManagerIsAnyJobOrDialogBusy()) {
		onPostInit();
		return;
	}
	m_initSteps = steps;
	m_initStepCount = count;
	m_ready = false;
	m_initStepIdx = 0;
	runNextInitStep();
}

void psnSetButtonSound(paf::ui::Widget *widget, SceUInt32 soundHash)
{
	paf::ui::WidgetSoundParam::Sound *soundObj = NULL;
	SceUInt32 soundNum = 0;
	if (ScePafToplevel_DA3D4AF0(g_psnPlugin, paf::IDParam(soundHash), &soundObj, &soundNum) == 0) {
		widget->m_sound_num = static_cast<uint8_t>(soundNum);
		widget->m_sounds = soundObj;
	}
}

void psnOpenBusyDialog(void)
{
	if (s_busyDialogId >= 0)
		return;
	SceCommonGuiDialog_BC311DC0(s_errorDialogId);
	s_errorDialogId = -1;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_psnPlugin;
	param.priority = 90;
	param.text = g_psnPlugin->GetString(paf::IDParam(0x632B6733u)); /* msg_wait */
	param.layout = SceCommonGuiDialog_2A68B4A4;
	for (SceInt32 i = 0; i < 4; ++i)
		param.dimmerColor[i] = 0.0f;
	endTextFieldEdit();
	s_busyDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void psnShowErrorDialog(SceInt32 err, CommonGuiDialogHandler *handler)
{
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = g_psnPlugin;
	param.priority = 10;
	param.type = err;
	param.handler = handler;
	psnFillErrorDialogParam(&param);
	if (param.type < 0) {
		endTextFieldEdit();
		SceCommonGuiDialog_BC311DC0(s_errorDialogId);
		s_errorDialogId = SceCommonGuiDialog_20B141F1(&param);
	} else if (handler != NULL) {
		(*handler)(-1, 2);
		delete handler;
	}
}

static inline void openValidationMsgDialog(SceUInt32 msgHash)
{
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = g_psnPlugin;
	param.priority = 10;
	param.cancelButton = 0;
	param.messageId = msgHash;
	param.defaultButton = 0;
	endTextFieldEdit();
	SceCommonGuiDialog_BC311DC0(s_errorDialogId);
	s_errorDialogId = SceCommonGuiDialog_20B141F1(&param);
}

void psnShowValidationError(SceInt32 flags)
{
	if (paf::inputdevice::pad::IsLocked())
		paf::inputdevice::pad::Unlock();
	if (paf::inputdevice::touchscreen::IsLocked(0))
		paf::inputdevice::touchscreen::Unlock(0);
	if ((flags & 0x400) != 0) {
		openValidationMsgDialog(0x9BF6DAD5u);
	} else if ((flags & 0x80) != 0) {
		openValidationMsgDialog(0xD25537E8u);
	} else {
		const paf::math::v4 errColor(1.0f, 0.0f, 0.0f, 1.0f);
		CommonGuiListDialogParam param;
		param.resourcePlugin = g_psnPlugin;
		param.type = 1;
		param.items.resize(6);

		param.items[0].text = g_psnPlugin->GetString(paf::IDParam(0x970B278Bu));
		param.items[0].mark = false;

		param.items[1].text = g_psnPlugin->GetString(paf::IDParam(0xFE9BC4DBu));
		if ((flags & 0x3) != 0) {
			param.items[1].markColor = errColor;
			param.items[1].textColor = errColor;
		}

		param.items[2].text = g_psnPlugin->GetString(paf::IDParam(0xBDC9EA3Du));
		if ((flags & 0xC) != 0) {
			param.items[2].markColor = errColor;
			param.items[2].textColor = errColor;
		}

		param.items[3].text = g_psnPlugin->GetString(paf::IDParam(0x60695FB3u));
		if ((flags & 0x10) != 0) {
			param.items[3].markColor = errColor;
			param.items[3].textColor = errColor;
		}

		param.items[4].text = g_psnPlugin->GetString(paf::IDParam(0x6C6D342Du));

		param.items[5].text = g_psnPlugin->GetString(paf::IDParam(0xA7DA53EDu));
		if ((flags & 0x300) != 0) {
			param.items[5].markColor = errColor;
			param.items[5].textColor = errColor;
		}

		endTextFieldEdit();
		SceCommonGuiDialog_BC311DC0(s_errorDialogId);
		s_errorDialogId = SceCommonGuiDialog_F3D37CAE(&param);
	}
}

void PsnPageHandlerBase::popPage(void)
{
	if (!psnIsPageOpen(this))
		return;
	if (!m_isOpened) {
		m_isPopPending = true;
	} else if (s_pageStack.size() > 1) {
		closeBusyDialog();
		UIManager::backToPage(NULL, false);
	} else {
		psnOpenBusyDialog();
		psnAccountManagerDeleteSession(new FatalErrorCloseCallback());
	}
}

void PsnPageHandlerBase::backToMainPage(void)
{
	closeBusyDialog();
	closeSigninDialog(backToPsnSettings);
}

bool psnIsVitaTv(void)
{
	bool ret = false;
	if ((ScePafMisc_C51EF81D() & 1) != 0)
		ret = true;
	return ret;
}

void PsnPageHandlerBase::adjustButtonStyle(const char *elementId, paf::ui::Widget *widget)
{
	if (elementId == NULL || !psnIsVitaTv())
		return;
	SceInt32 locale = psnAccountManagerGetLocale();
	for (SceInt32 i = 0; i < 4; ++i) {
		if (sce_paf_strcmp(kButtonLocales[i].elementId, elementId) != 0)
			continue;
		const PsnLocaleList *list = kButtonLocales[i].locales;
		for (SceSize j = 0; j < list->count; ++j) {
			if (list->locales[j] == locale) {
				if (widget != NULL) {
					paf::graph::TextObj *textObj =
						static_cast<paf::graph::TextObj *>(widget->GetDrawObj(1));
					if (textObj != NULL)
						textObj->SetStyleAttribute(
							static_cast<paf::graph::TextStyleAttribute>(14),
							0, 0, false);
				}
				return;
			}
		}
		return;
	}
}

void PsnPageHandlerBase::setStaticText(paf::ui::Widget *widget, SceUInt32 rcoHash, float height,
	bool showBusy)
{
	if (g_psnPlugin->TemplateOpen(widget, paf::IDParam(0x1F1C4EEFu), /* template_message */
					  paf::Plugin::TemplateOpenParam()) != 0)
		return;
	paf::ui::Widget *text = widget->FindChild(paf::IDParam(0x5E732355u), 0); /* message_text */
	if (text != NULL)
		text->SetString(g_psnPlugin->GetString(paf::IDParam(rcoHash)));

	paf::math::v4 size = *widget->GetSize(0);
	size.set_y(height);
	widget->SetAdjust(widget->m_adjust_x, 0, widget->m_adjust_z);
	widget->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	paf::ui::Widget *busy = widget->FindChild(paf::IDParam(0x1332D6FCu), 0); /* busyindicator */
	if (showBusy) {
		if (busy != NULL)
			static_cast<paf::ui::BusyIndicator *>(busy)->Start();
	} else {
		busy->DestroyWidget();
	}
}

void PsnPageHandlerBase::setNoticeText(paf::ui::Widget *widget, const char *id, SceUInt32 rcoHash,
	float topMargin, float bottomMargin, SceInt32 flags)
{
	if (widget != NULL && widget->IsInherit(paf::ui::Box::TypeName())) {
		paf::ui::Box *box = static_cast<paf::ui::Box *>(widget);
		paf::ui::Box::LayoutVars vars = box->m_layout_vars;
		vars.top_margin = topMargin;
		vars.bottom_margin = bottomMargin + 30.0f;
		box->SetLayoutVars(vars);
	}

	SceInt32 style = flags & 0xF;
	SceUInt32 tmplHash = 0xBC01F75Au;
	if (style == 0 || style == 1)
		tmplHash = 0xCEC5C17Bu;
	if (g_psnPlugin->TemplateOpen(widget, paf::IDParam(tmplHash),
					  paf::Plugin::TemplateOpenParam()) != 0)
		return;
	if ((flags & 0x10000) == 0) {
		paf::ui::Widget *asterisk = widget->FindChild(paf::IDParam(0x13E70E47u), 0); /* asterisk */
		if (asterisk != NULL)
			asterisk->DestroyWidget();
	}
	paf::ui::Widget *text = widget->FindChild(paf::IDParam(0x4CE8E4B5u), 0);
	if (text != NULL) {
		text->SetName(id);
		text->SetString(g_psnPlugin->GetString(paf::IDParam(rcoHash)));
		if (style == 1) {
			static_cast<paf::ui::Text *>(text)->SetLayoutAttribute(
				static_cast<paf::graph::TextLayoutAttribute>(0), 0);
		} else if (style == 2) {
			paf::ui::Widget *btn = widget->FindChild(paf::IDParam(0xF3151822u), 0);
			if (btn != NULL)
				text->AddEventListener(0x100004, new ButtonTextAdjustListener(btn), false);
		}
	}
}

void PsnPageHandlerBase::setFieldHint(paf::ui::Widget *widget, SceUInt32 rcoHash)
{
	if (widget == NULL)
		return;
	paf::ui::Widget *titleWidget = widget->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
	if (titleWidget == NULL)
		return;
	paf::wstring hintStr(g_psnPlugin->GetString(paf::IDParam(rcoHash)));
	SceSize hintLen = hintStr.size();
	paf::wstring curStr;
	titleWidget->GetString(curStr);
	curStr.append(L"\n");
	SceSize hintPos = curStr.size();
	curStr.append(hintStr.c_str(), hintStr.size());
	titleWidget->SetString(curStr);
	scePafWidgetSetFontSize(titleWidget, 20.0f, static_cast<paf::graph::TextStyleAttribute>(1),
		static_cast<SceInt32>(hintPos), static_cast<SceInt32>(hintLen));
	static_cast<paf::ui::Text *>(titleWidget)->SetLayoutAttribute(
		static_cast<paf::graph::TextLayoutAttribute>(2), 1);
}

void PsnPageHandlerBase::setupPasswordField(paf::ui::Widget *widget,
	paf::vector<CommonGuiListDialogItem> *items)
{
	static const SceUInt32 kPwHelpHashes[7] = {
		0xFE9BC4DBu, 0xBDC9EA3Du, 0x60695FB3u, 0x33750881u,
		0x6C6D342Du, 0xA7DA53EDu, 0x9F38B5A5u
	};
	CommonGuiListDialogItem item;
	SceCommonGuiDialog_96B9C9F6(&item, 1, g_psnPlugin->GetString(paf::IDParam(0x21FE7D2Cu)));
	items->push_back(item);
	for (SceInt32 i = 0; i < 7; ++i) {
		SceCommonGuiDialog_96B9C9F6(&item, 0,
			g_psnPlugin->GetString(paf::IDParam(kPwHelpHashes[i])));
		items->push_back(item);
	}
	SceSystemSettingsCore_A6927617(widget, items);
}

void psnReloadPage(void)
{
	if (!s_pageStack.empty()) {
		s_pageStack.back()->m_hasTitle = false;
		UIManager::reloadPage(false, NULL);
	}
}

void PsnPageHandlerBase::openPlusDialog(void)
{
	if (s_plusDialogId < 0) {
		CommonGuiPlusDialogParam param;
		param.handler = new PlusDialogHandler(this);
		s_plusDialogId = SceCommonGuiDialog_D6B6809B(&param);
	}
}

void psnClosePlusDialog(void)
{
	SceCommonGuiDialog_BC311DC0(s_plusDialogId);
	s_plusDialogId = -1;
}

void psnLockInput(void)
{
	paf::inputdevice::touchscreen::Lock(0);
	paf::inputdevice::pad::Lock();
}

void PsnPageHandlerBase::signOut(void)
{
	PsnPageAsyncCallback *cb = new PsnPageAsyncCallback(this, &PsnPageHandlerBase::onSignedOut);
	psnLockInput();
	psnAccountManagerFetchSigninResult(cb);
}

void PsnPageHandlerBase::openSubPage(const char *xmlName, const char *pageId)
{
	UIManager::open(xmlName, pageId, 0);
}

SceInt32 psnOpenPasswordPrompt(void (*cb)(SceInt32, void *), void *userdata)
{
	if (cb == NULL)
		return 1;
	CommonGuiDialogPage page = { { 0xFD0A3AD2u, 0x438C7285u, 0xBB3E0CC0u } };
	paf::ui::Dialog::PartsList parts = { 0, paf::IDParam(0u) };
	CommonGuiDialogButton buttons[1] = { { 0, 0, 0, 0 } };

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_psnPlugin;
	param.notifyClose = true;
	param.outId = &s_modalDialogId;
	param.wait = true;
	param.layout.page = &page;
	param.layout.parts = &parts;
	param.layout.buttons = buttons;
	param.priority = 90;
	for (SceInt32 i = 0; i < 4; ++i)
		param.dimmerColor[i] = 0.0f;
	param.text = L"";
	param.openHandler = new PasswordPromptOpenHandler(param.priority);
	s_signinPassword = NULL;
	SceCommonGuiDialog_CCFCD9A6(&param);
	s_modalDialogId = -1;
	SceInt32 ret;
	if (s_signinResult != 0) {
		ret = 1;
	} else {
		psnLockInput();
		psnAccountManagerVerifyPassword(s_signinPassword, new PasswordVerifyCallback(cb, userdata));
		ret = 0;
	}
	if (s_afterSigninClose != NULL) {
		s_afterSigninClose();
		s_afterSigninClose = NULL;
	}
	return ret;
}

void psnShowErrorDialogModal(SceInt32 errorCode)
{
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = g_psnPlugin;
	param.priority = 10;
	param.closeOnSelect = true;
	param.outId = &s_modalDialogId;
	param.notifyClose = true;
	param.type = errorCode;
	psnFillErrorDialogParam(&param);
	SceCommonGuiDialog_20B141F1(&param);
	s_modalDialogId = -1;
}

void PsnPageHandlerBase::formatErrorString(SceInt32 errorCode, paf::wstring *outStr)
{
	if (sceRegMgrIsBlueScreen(errorCode) == 1) {
		showSystemError(errorCode, 0);
		return;
	}
	CommonGuiMessageDialogParam param(errorCode);
	param.resourcePlugin = g_psnPlugin;
	param.message.assign(L"-", sce_paf_wcslen(L"-"));
	psnFillErrorDialogParam(&param);
	paf::wstring codeStr;
	SceCommonGuiDialog_6FF8219B(&param, outStr, &codeStr);
	if (*outStr == param.message) {
		outStr->assign(NULL, 0);
	} else if (codeStr.size() != 0) {
		paf::wstring padded;
		padded.append(codeStr.size() * 2, static_cast<wchar_t>(0));
		for (SceSize i = 0; i < codeStr.size(); ++i) {
			padded[i * 2] = codeStr[i];
			padded[i * 2 + 1] = 0x0083;
		}
		outStr->append(L" ", sce_paf_wcslen(L" "));
		outStr->append(padded.c_str(), padded.size());
	}
}

paf::cache::CacheManager *psnPageManagerGetImageCache(void)
{
	return psnImageCacheGetHandle(g_psnImageCache);
}
