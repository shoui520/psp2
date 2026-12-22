/*
 * SceSettings psn_settings_plugin — page manager & PsnPageHandlerBase
 * (0x81072026..0x8107525c CEX).
 */
#include "psn_settings_internal.h"

namespace paf {
namespace inputdevice {
namespace pad {
bool IsLocked(void);
void Unlock(void);
}
namespace touchscreen {
bool IsLocked(SceUInt32 port);
void Unlock(SceUInt32 port);
}
}
}

extern "C" {
int32_t ScePafMisc_C51EF81D(void);
void SceSystemSettingsCore_A6927617(paf::ui::Widget *widget, void *items);
}

PsnHttpClient *g_psnPageHttpClient = NULL;

namespace {

static paf::Plugin *s_pageMgrPlugin = NULL;
static void *s_imageCache = NULL;
static paf::thread::Semaphore *s_cacheSema = NULL;
static SceInt32 s_pageMgrState = 0;
static paf::vector<PsnPageHandlerBase *> s_pageStack;
static SceInt32 s_changeSubaccountIdx = 0;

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
	g_psnPageHttpClient = new PsnHttpClient(GetGlobalHeapAllocator(), NULL);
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
	delete g_psnPageHttpClient;
	g_psnPageHttpClient = NULL;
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

void psnPageInitSteps(PsnPageHandlerBase *page, const PsnInitStepFn *steps, SceInt32 count)
{
	if (page == NULL)
		return;
	page->m_initSteps = const_cast<PsnInitStepFn *>(steps);
	page->m_initStepCount = count;
	page->m_ready = false;
	page->m_initStepIdx = 0;
	if (steps != NULL && count > 0) {
		for (SceInt32 i = 0; i < count; ++i)
			steps[i](NULL);
	}
	page->m_ready = true;
}

void psnSetButtonSound(paf::ui::Widget *widget, SceUInt32 soundHash)
{
	if (widget == NULL || s_pageMgrPlugin == NULL)
		return;
	paf::ui::WidgetSoundParam::Sound *soundObj = NULL;
	SceUInt32 soundIdx = 0;
	paf::IDParam id(soundHash);
	ScePafToplevel_DA3D4AF0(s_pageMgrPlugin, id, &soundObj, &soundIdx);
}

static SceInt32 s_busyDialogId = -1;
static SceInt32 s_errorDialogId = -1;

void psnOpenBusyDialog(void)
{
	if (s_busyDialogId >= 0)
		return;
	if (s_errorDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_errorDialogId);
		s_errorDialogId = -1;
	}
	paf::wstring title;
	paf::wstring msg;
	if (s_pageMgrPlugin != NULL) {
		paf::IDParam id(0x632B6733u); /* msg_wait */
		const wchar_t *s = s_pageMgrPlugin->GetString(id);
		if (s != NULL)
			msg = s;
	}
	s_busyDialogId = SceCommonGuiDialog_FA31832E(s_pageMgrPlugin, title, msg, &SceCommonGuiDialog_AF75CA6D, NULL);
}

void psnShowErrorDialog(SceInt32 err, void *cb)
{
	if (err >= 0)
		return;
	endTextFieldEdit();
	if (s_errorDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_errorDialogId);
		s_errorDialogId = -1;
	}
	CommonGuiMessageDialogParam param(err);
	s_errorDialogId = SceCommonGuiDialog_A6422883(s_pageMgrPlugin, &param, static_cast<CommonGuiDialogHandler *>(cb), NULL);
}

__attribute__((always_inline))
static inline void openValidationMsgDialog(SceUInt32 msgHash)
{
	if (s_pageMgrPlugin == NULL)
		return;
	endTextFieldEdit();
	if (s_errorDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_errorDialogId);
		s_errorDialogId = -1;
	}
	paf::IDParam id(msgHash);
	const wchar_t *str = s_pageMgrPlugin->GetString(id);
	paf::wstring title;
	paf::wstring msg(str != NULL ? str : L"");
	s_errorDialogId = SceCommonGuiDialog_FA31832E(s_pageMgrPlugin, title, msg, &SceCommonGuiDialog_AF75CA6D, NULL);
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
		openValidationMsgDialog(0x7A2B60C5u);
	} else if ((flags & 0x200) != 0) {
		openValidationMsgDialog(0x5E6F649Bu);
	} else if ((flags & 0x100) != 0) {
		openValidationMsgDialog(0x3F46F32Eu);
	} else if ((flags & 0x7F) != 0) {
		openValidationMsgDialog(0x0D7F17E3u);
	}
}

void psnPopPage(PsnPageHandlerBase *page)
{
	if (s_pageMgrState != 1 || s_pageStack.empty())
		return;
	bool found = false;
	for (SceSize i = 0; i < s_pageStack.size(); ++i) {
		if (s_pageStack[i] == page) {
			found = true;
			break;
		}
	}
	if (!found || page == NULL)
		return;
	if (!page->m_isClosing) {
		page->m_isBusy = true;
		return;
	}
	if (s_pageStack.size() > 1) {
		if (s_busyDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(s_busyDialogId);
			s_busyDialogId = -1;
		}
		UIManager::backToPage(NULL, false);
	} else {
		psnOpenBusyDialog();
	}
}

void psnForceSignin(PsnPageHandlerBase *)
{
	if (s_busyDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_busyDialogId);
		s_busyDialogId = -1;
	}
	psnLaunchSigninPlugin(onSigninComplete);
}

bool psnIsVitaTv(void)
{
	return (ScePafMisc_C51EF81D() & 1) != 0;
}

void psnAdjustButtonStyle(PsnPageHandlerBase *, const char *elementId, paf::ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL || !psnIsVitaTv())
		return;
	paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(widget->GetDrawObj(1));
	if (textObj != NULL)
		textObj->SetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(14), 0, 0, false);
}

void psnSetStaticText(PsnPageHandlerBase *, paf::ui::Widget *widget, SceUInt32 rcoHash, SceInt32 showBusy)
{
	if (widget == NULL || s_pageMgrPlugin == NULL)
		return;
	paf::IDParam tmplId(0x1F1C4EEFu); /* template_message */
	paf::Plugin::TemplateOpenParam openParam;
	if (s_pageMgrPlugin->TemplateOpen(widget, tmplId, openParam) != 0)
		return;
	paf::IDParam textId(0x5E732355u); /* message_text */
	paf::ui::Widget *textWidget = widget->FindChild(textId, 0);
	if (textWidget != NULL) {
		paf::IDParam strId(rcoHash);
		const wchar_t *str = s_pageMgrPlugin->GetString(strId);
		if (str != NULL) {
			paf::wstring ws(str);
			textWidget->SetString(ws);
		}
	}
	paf::IDParam busyId(0x1332D6FCu); /* busyindicator */
	paf::ui::Widget *busyWidget = widget->FindChild(busyId, 0);
	if (busyWidget != NULL) {
		if (showBusy != 0)
			static_cast<paf::ui::BusyIndicator *>(busyWidget)->Start();
		else
			busyWidget->SetShowAlpha(0.0f, NULL, 0, 0, 0.0f, NULL);
	}
}

void psnSetNoticeText(PsnPageHandlerBase *, paf::ui::Widget *widget, const char *name, SceUInt32 rcoHash, SceInt32 flags)
{
	if (widget == NULL || s_pageMgrPlugin == NULL)
		return;
	SceUInt32 tmplHash = ((flags & 0xF) == 0 || (flags & 0xF) == 1) ? 0xCEC5C17Bu : 0xBC01F75Au;
	paf::IDParam tmplId(tmplHash);
	paf::Plugin::TemplateOpenParam openParam;
	if (s_pageMgrPlugin->TemplateOpen(widget, tmplId, openParam) != 0)
		return;
	if ((flags & 0x10000) == 0) {
		paf::IDParam astId(0x13E70E47u); /* asterisk */
		paf::ui::Widget *ast = widget->FindChild(astId, 0);
		if (ast != NULL)
			ast->SetShowAlpha(0.0f, NULL, 0, 0, 0.0f, NULL);
	}
	paf::IDParam txtId(0x4CE8E4B5u);
	paf::ui::Widget *txt = widget->FindChild(txtId, 0);
	if (txt != NULL) {
		if (name != NULL) {
			paf::IDParam nameParam(name);
			txt->SetName(nameParam);
		}
		paf::IDParam strId(rcoHash);
		const wchar_t *str = s_pageMgrPlugin->GetString(strId);
		if (str != NULL) {
			paf::wstring ws(str);
			txt->SetString(ws);
		}
	}
}

void psnSetFieldHint(PsnPageHandlerBase *, paf::ui::Widget *widget, SceUInt32 rcoHash)
{
	if (widget == NULL || s_pageMgrPlugin == NULL)
		return;
	paf::IDParam titleId(0x2FBCDEAEu); /* menuitem_title */
	paf::ui::Widget *titleWidget = widget->FindChild(titleId, 0);
	if (titleWidget == NULL)
		return;
	paf::IDParam strId(rcoHash);
	const wchar_t *hint = s_pageMgrPlugin->GetString(strId);
	paf::wstring hintStr(hint != NULL ? hint : L"");
	paf::wstring curStr;
	titleWidget->GetString(curStr);
	curStr.append(L"\n", 1);
	SceSize hintPos = curStr.size();
	curStr.append(hintStr.c_str(), hintStr.size());
	titleWidget->SetString(curStr);
	scePafWidgetSetFontSize(titleWidget, 20.0f, static_cast<paf::graph::TextStyleAttribute>(1),
		static_cast<SceInt32>(hintPos), static_cast<SceInt32>(hintStr.size()));
	static_cast<paf::ui::Text *>(titleWidget)->SetLayoutAttribute(static_cast<paf::graph::TextLayoutAttribute>(2), 1);
}

void psnSetupPasswordField(PsnPageHandlerBase *, paf::ui::Widget *widget, void *outData)
{
	if (widget == NULL || outData == NULL || s_pageMgrPlugin == NULL)
		return;
	static const SceUInt32 kPwHelpHashes[7] = {
		0xFE9BC4DBu, 0xBDC9EA3Du, 0x60695FB3u, 0x33750881u,
		0x6C6D342Du, 0xA7DA53EDu, 0x9F38B5A5u
	};
	paf::vector<CommonGuiListDialogItem> *items =
		static_cast<paf::vector<CommonGuiListDialogItem> *>(outData);
	CommonGuiListDialogItem item;
	paf::IDParam hdrId(0x21FE7D2Cu);
	const wchar_t *hdr = s_pageMgrPlugin->GetString(hdrId);
	paf::wstring hdrStr(hdr != NULL ? hdr : L"");
	SceCommonGuiDialog_96B9C9F6(&item, 1, hdrStr);
	items->push_back(item);
	for (SceInt32 i = 0; i < 7; ++i) {
		paf::IDParam rowId(kPwHelpHashes[i]);
		const wchar_t *row = s_pageMgrPlugin->GetString(rowId);
		paf::wstring rowStr(row != NULL ? row : L"");
		SceCommonGuiDialog_96B9C9F6(&item, 0, rowStr);
		items->push_back(item);
	}
	SceSystemSettingsCore_A6927617(widget, items);
}

void psnReloadPage(void)
{
	UIManager::reloadPage(false, NULL);
}

void psnLaunchPsStore(void)
{
	if (!s_pageStack.empty()) {
		PsnPageHandlerBase *top = s_pageStack.back();
		if (top != NULL)
			top->onEvent(reinterpret_cast<void *>(static_cast<intptr_t>(7)));
	}
}

void psnClearSubaccountFocus(void)
{
}

bool psnIsAccountDataReady(void)
{
	if (s_pageStack.empty())
		return false;
	PsnPageHandlerBase *top = s_pageStack.back();
	return (top != NULL && top->isInitialized());
}

bool psnIsProfileEditPending(void)
{
	return (s_pageStack.size() >= 2 && s_pageStack[s_pageStack.size() - 2] != NULL);
}

void psnNotifyProfilePanelChanged(void)
{
	if (!s_pageStack.empty()) {
		PsnPageHandlerBase *top = s_pageStack.back();
		if (top != NULL)
			top->m_needRefresh = true;
	}
}

bool psnIsCurrentPageTop(void)
{
	return !s_pageStack.empty();
}

void psnMarkInitDone(void)
{
	if (!s_pageStack.empty()) {
		PsnPageHandlerBase *top = s_pageStack.back();
		if (top != NULL)
			top->setInitialized();
	}
}

void psnSignOut(PsnPageHandlerBase *)
{
	SceNpManager_4E94274C();
	psnReloadPage();
}

void psnOpenSubPage(PsnPageHandlerBase *, const char *xmlName, SceInt32)
{
	if (xmlName != NULL)
		UIManager::open(xmlName, NULL, 0);
}

void psnOpenPasswordPrompt(void (*cb)(SceInt32, void *), void *userdata)
{
	if (cb != NULL)
		cb(0, userdata);
}

void *psnPageManagerGetImageCache(void)
{
	return psnImageCacheGetHandle(s_imageCache);
}
