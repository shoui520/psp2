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

PsnHttpClient *g_psnPageHttpClient = NULL;

namespace {

static paf::Plugin *s_pageMgrPlugin = NULL;
static void *s_imageCache = NULL;
static paf::thread::Semaphore *s_cacheSema = NULL;
static SceInt32 s_pageMgrState = 0;
static paf::vector<PsnPageHandlerBase *> s_pageStack;
static paf::string s_signinArgUtf8;
static SceInt32 s_changeSubaccountIdx = 0;

template <typename T, SceSize N>
SceSize psnArrayCount(const T (&)[N])
{
	return N;
}

static const SceInt32 kSigninStepsA[3] = { 8, 2, 5 };
static const SceInt32 kSigninStepsB[2] = { 8, 4 };
static SceSize s_signinStepsACount = psnArrayCount(kSigninStepsA);
static SceSize s_signinStepsBCount = psnArrayCount(kSigninStepsB);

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

static SceInt32 s_pwDialogId = -1;
static SceInt32 s_modalErrorDialogId = -1;
static SceInt32 s_subaccountDialogId = -1;
static SceInt32 s_busyDialogId = -1;
static SceInt32 s_errorDialogId = -1;
static paf::ui::Widget *s_psnBgPlane = NULL;
static SceInt32 s_pwDialogResult = 0;
static void (*s_afterPwCloseFn)(void) = NULL;
static paf::string s_enteredPassword;

static void runNextInitStep(PsnPageHandlerBase *page);

static void backToPsnSettings(void)
{
	UIManager::backToPage("psn_settings", true);
}

static void reloadPsnTopPage(void)
{
	PsnPageHandlerBase *top = s_pageStack.back();
	if (top != NULL) {
		if (!s_pageStack.empty()) {
			top->m_hasTitle = false;
			UIManager::reloadPage(false, NULL);
		}
		top->onPageInit();
	}
}

static void onImageCacheDestroyed(void)
{
	s_cacheSema->Release();
}

class PageBackButtonListener : public paf::ui::EventListener {
public:
	typedef void (*Callback)(PsnPageHandlerBase *);
	PageBackButtonListener(PsnPageHandlerBase *page, Callback fn)
		: m_page(page), m_fn(fn) {}
	virtual ~PageBackButtonListener() {}
	virtual int32_t Do(int32_t, paf::ui::Handler *, paf::ui::Event *)
	{
		if (m_fn != NULL)
			m_fn(m_page);
		return 0;
	}
	PsnPageHandlerBase *m_page;
	Callback m_fn;
};

class ButtonTextAdjustListener : public paf::ui::EventListener {
public:
	explicit ButtonTextAdjustListener(paf::ui::Widget *btn) : m_btn(btn) {}
	virtual ~ButtonTextAdjustListener() {}
	virtual int32_t Do(int32_t, paf::ui::Handler *self, paf::ui::Event *)
	{
		paf::ui::Text *text = static_cast<paf::ui::Text *>(self);
		SceUInt32 lines = 0;
		text->GetLineCount(lines);
		if (lines == 1) {
			if (m_btn->GetSize(0)->extract_x() < 760.0f) {
				m_btn->SetAlign(1, m_btn->m_align_y, m_btn->m_align_z, NULL);
				m_btn->SetAnchor(1, m_btn->m_anchor_y, m_btn->m_anchor_z, NULL);
			}
			text->SetAdjust(2, text->m_adjust_y, text->m_adjust_z);
		} else {
			m_btn->SetAlign(2, m_btn->m_align_y, m_btn->m_align_z, NULL);
			m_btn->SetAnchor(2, m_btn->m_anchor_y, m_btn->m_anchor_z, NULL);
			paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 pos = m_btn->GetPos(0, NULL, zero);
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
	virtual ~FatalErrorCloseCallback() {}
	virtual void onComplete(SceInt32)
	{
		if (s_busyDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(s_busyDialogId);
			s_busyDialogId = -1;
		}
		if (UIManager::isSubMode()) {
			UIManager::closeAllPages();
			return;
		}
		if (UIManager::backToPage(NULL, false) == static_cast<SceInt32>(0x80100841u)) {
			paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
			if (mainPlugin != NULL) {
				void *iface = mainPlugin->GetInterface(1);
				if (iface != NULL) {
					typedef void (*NotifyFn)(void);
					(*reinterpret_cast<NotifyFn *>(static_cast<char *>(iface) + 0x10))();
				}
			}
		}
	}
};

class PasswordVerifyCallback : public PsnAsyncCallback {
public:
	PasswordVerifyCallback(void (*cb)(SceInt32, void *), void *userdata)
		: m_cb(cb), m_userdata(userdata) {}
	virtual ~PasswordVerifyCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		if (paf::inputdevice::pad::IsLocked())
			paf::inputdevice::pad::Unlock();
		if (paf::inputdevice::touchscreen::IsLocked(0))
			paf::inputdevice::touchscreen::Unlock(0);
		if (m_cb != NULL)
			m_cb(result, m_userdata);
	}
	void (*m_cb)(SceInt32, void *);
	void *m_userdata;
};

class PageInitStepCallback : public PsnAsyncCallback {
public:
	explicit PageInitStepCallback(PsnPageHandlerBase *page) : m_page(page) {}
	virtual ~PageInitStepCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		if (s_pageMgrState != 1 || s_pageStack.empty())
			return;
		bool found = false;
		for (SceSize i = 0; i < s_pageStack.size(); ++i) {
			if (s_pageStack[i] == m_page) {
				found = true;
				break;
			}
		}
		if (!found)
			return;
		if (result == 0) {
			++m_page->m_initStepIdx;
			runNextInitStep(m_page);
			return;
		}
		if (result == 1000) {
			if (s_busyDialogId >= 0) {
				SceCommonGuiDialog_BC311DC0(s_busyDialogId);
				s_busyDialogId = -1;
			}
			if (m_page->m_pageWidget != NULL)
				m_page->m_pageWidget->Hide(0xff, NULL, NULL, 0.0f);
			return;
		}
		if (result == PSN_ERR_INVALID_STATE)
			m_page->m_needRefresh = true;
		m_page->onLeave();
		if (s_busyDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(s_busyDialogId);
			s_busyDialogId = -1;
		}
		if (result == 1 && m_page->m_active) {
			psnPopPage(m_page);
			return;
		}
		if (m_page->m_pageWidget != NULL)
			m_page->m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
		m_page->m_active = false;
		psnShowErrorDialog(result, NULL);
	}
	PsnPageHandlerBase *m_page;
};

static void runNextInitStep(PsnPageHandlerBase *page)
{
	if (page->m_initStepIdx < page->m_initStepCount) {
		PsnInitStepFn *steps = static_cast<PsnInitStepFn *>(page->m_initSteps);
		steps[page->m_initStepIdx](new PageInitStepCallback(page));
		if (!page->m_needRefresh)
			page->onTermPage();
		return;
	}
	page->m_active = false;
	page->m_ready = true;
	if (s_busyDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_busyDialogId);
		s_busyDialogId = -1;
	}
	if (page->m_pageWidget != NULL) {
		page->m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
		page->onLeave();
	}
}

static void setupBackButton(PsnPageHandlerBase *page)
{
	paf::IDParam backId(0x4810335Bu); /* main_page_button_back */
	paf::ui::Widget *btn = page->m_pageWidget->FindChild(backId, 0);
	if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName())) {
		btn->AddEventListener(0x10000008,
			new PageBackButtonListener(page, psnPopPage), true);
	}
}

static void applyPageTitle(PsnPageHandlerBase *page)
{
	if (!page->m_titleText.empty()) {
		paf::ui::Widget *title = page->m_pageWidget->FindChild(paf::IDParam(0x857FDA14u), 0);
		title->SetString(page->m_titleText);
	}
	if (!page->m_hasTitle)
		page->m_hasTitle = true;
}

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
		if (s_pwDialogId > 0) {
			paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
			s_pwDialogResult = 1;
			SceCommonGuiDialog_BC311DC0(s_pwDialogId);
			s_afterPwCloseFn = reloadPsnTopPage;
		} else {
			reloadPsnTopPage();
		}
	} else if (sce_paf_strcmp(top->m_pageId, "auto_update") == 0) {
		top->onPageInit();
	} else {
		if (s_busyDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(s_busyDialogId);
			s_busyDialogId = -1;
		}
		if (s_pwDialogId > 0) {
			paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
			s_pwDialogResult = 1;
			SceCommonGuiDialog_BC311DC0(s_pwDialogId);
			s_afterPwCloseFn = backToPsnSettings;
		} else {
			backToPsnSettings();
		}
	}
}

class PasswordPromptOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	explicit PasswordPromptOpenHandler(SceInt32 priority) : m_priority(priority) {}
	virtual void operator()(SceInt32)
	{
		psnLaunchSigninPlugin(reinterpret_cast<void (*)(SceInt32, void *)>(static_cast<intptr_t>(m_priority)));
	}

	SceInt32 m_priority;
};

static void psnFillErrorDialogParam(CommonGuiMessageDialogParam *param)
{
	wchar_t numBuf[16];
	sce_paf_memset(numBuf, 0, sizeof(numBuf));
	SceUInt32 msgId = 0;
	bool hasMsgId = false;

	switch (param->type) {
	case static_cast<SceInt32>(0x8010382Du): {
		SceInt32 drmCount = psnAccountManagerGetDrmResult();
		msgId = (drmCount <= 3) ? 0xED1F4838u : 0x832354E8u;
		sce_paf_swprintf(numBuf, 16, L"%d", psnAccountManagerGetDrmResult());
		hasMsgId = true;
		break;
	}
	case static_cast<SceInt32>(0x80550821u):
		msgId = 0x07EB1F13u;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x80550F16u):
		msgId = 0x43E94314u;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x80550F91u):
	case static_cast<SceInt32>(0x80550F95u):
	case static_cast<SceInt32>(0x80551005u):
		msgId = 0xADAF0EBAu;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x80550F93u):
		msgId = 0xD25537E8u;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x80551014u):
		param->buttonCount = 1;
		param->defaultButton = 1;
		param->cancelButton = 0;
		msgId = 0xD7D2840Bu;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x8055101Bu):
	case static_cast<SceInt32>(0x8055101Cu):
		msgId = 0x6FF4BFE4u;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x8055101Du):
		msgId = 0x391BA5FAu;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x8055102Au):
	case static_cast<SceInt32>(0x80551041u):
		msgId = 0x84A8F1B0u;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x80551044u):
		msgId = 0xDBE504BCu;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x80558228u):
	case static_cast<SceInt32>(0x80558350u):
		sce_paf_swprintf(numBuf, 16, L"%d", psnAccountManagerGetDrmResult());
		msgId = 0x4F66B4F0u;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x808A0384u):
	case static_cast<SceInt32>(0x808F0460u):
		msgId = 0xFE9FF86Au;
		hasMsgId = true;
		break;
	case static_cast<SceInt32>(0x808F048Bu):
		sce_paf_swprintf(numBuf, 16, L"%d", psnAccountManagerGetDrmResult());
		msgId = 0x71FCAB00u;
		hasMsgId = true;
		break;
	case -1023:
		param->type = 0;
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		break;
	case -1022:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		msgId = 0x462FD403u;
		hasMsgId = true;
		break;
	case -1020:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		msgId = 0x7398FC27u;
		hasMsgId = true;
		break;
	case -1019:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		msgId = 0x33750881u;
		hasMsgId = true;
		break;
	case -1018:
		param->buttonCount = 0;
		param->defaultButton = 0;
		param->cancelButton = 0;
		msgId = 0x5A21866Au;
		hasMsgId = true;
		break;
	case -1017:
		param->type = static_cast<SceInt32>(0x80010013u);
		param->buttonCount = 1;
		param->defaultButton = 1;
		param->cancelButton = 0;
		msgId = 0xDC27698Fu;
		hasMsgId = true;
		break;
	default:
		break;
	}
	if (hasMsgId)
		param->messageId = msgId;
	if (numBuf[0] != 0) {
		paf::wstring argStr;
		argStr.assign(numBuf, sce_paf_wcslen(numBuf));
		param->title.args.push_back(argStr);
	}
}

static void onTitleTextLayout(PsnPageHandlerBase *page)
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
	if (!found)
		return;
	SceUInt32 lineCount = 0;
	static_cast<paf::ui::Text *>(page->m_titleWidget)->GetLineCount(lineCount);
	if (lineCount > 1) {
		static_cast<paf::ui::Text *>(page->m_titleWidget)->SetLayoutAttribute(
			static_cast<paf::graph::TextLayoutAttribute>(5), 24.0f);
		scePafWidgetSetFontSize(page->m_titleWidget, 24.0f,
			static_cast<paf::graph::TextStyleAttribute>(1), 0, 0);
	}
}

class TitleTextLayoutListener : public paf::ui::EventListener {
public:
	explicit TitleTextLayoutListener(PsnPageHandlerBase *page) : m_page(page) {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *, paf::ui::Event *)
	{
		onTitleTextLayout(m_page);
		return 0;
	}

	PsnPageHandlerBase *m_page;
};

static void setupTitleText(PsnPageHandlerBase *page)
{
	paf::ui::Widget *root = page->m_pageWidget;
	if (root == NULL)
		return;
	paf::ui::Widget *title = NULL;
	paf::IDParam id1(0x857FDA14u);
	if (root->FindChild(id1, 0) != NULL) {
		paf::IDParam id2(0x857FDA14u);
		paf::ui::Widget *w = root->FindChild(id2, 0);
		if (w->IsInherit(paf::ui::Text::TypeName())) {
			paf::IDParam id3(0x857FDA14u);
			title = root->FindChild(id3, 0);
		}
	}
	page->m_titleWidget = title;
	if (page->m_titleWidget != NULL) {
		paf::math::v4 sz(912.0f, 0.0f, 0.0f, 0.0f);
		page->m_titleWidget->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		static_cast<paf::ui::Text *>(page->m_titleWidget)->SetLayoutAttribute(
			static_cast<paf::graph::TextLayoutAttribute>(13), true);
		page->m_titleWidget->AddEventListener(0x100004, new TitleTextLayoutListener(page), false);
	}
}

static void setupPsnBackground(void)
{
	paf::ui::Widget *bgRoot = reinterpret_cast<paf::ui::Widget *>(UIManager::getBgPageRoot());
	if (bgRoot == NULL)
		return;
	paf::ui::Widget *plane = NULL;
	paf::IDParam id1(0xEBFCF606u);
	if (bgRoot->FindChild(id1, 0) != NULL) {
		paf::IDParam id2(0xEBFCF606u);
		paf::ui::Widget *w = bgRoot->FindChild(id2, 0);
		if (w->IsInherit(paf::ui::Plane::TypeName())) {
			paf::IDParam id3(0xEBFCF606u);
			plane = bgRoot->FindChild(id3, 0);
		}
	}
	s_psnBgPlane = plane;
	if (s_psnBgPlane != NULL)
		return;
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	if (mainPlugin == NULL)
		return;
	paf::IDParam tmplId(0x74FEA2F3u);
	paf::Plugin::TemplateOpenParam openParam;
	if (mainPlugin->TemplateOpen(bgRoot, tmplId, openParam) != 0)
		return;
	paf::ui::Widget *newPlane = NULL;
	paf::IDParam id4(0xEBFCF606u);
	if (bgRoot->FindChild(id4, 0) != NULL) {
		paf::IDParam id5(0xEBFCF606u);
		paf::ui::Widget *w = bgRoot->FindChild(id5, 0);
		if (w->IsInherit(paf::ui::Plane::TypeName())) {
			paf::IDParam id6(0xEBFCF606u);
			newPlane = bgRoot->FindChild(id6, 0);
		}
	}
	s_psnBgPlane = newPlane;
	if (s_psnBgPlane == NULL)
		return;
	SceInt32 res;
	if (UIManager::isStandaloneMode()) {
		paf::math::v4 col(0.0f, 0.0f, 1.0f, 1.0f);
		res = s_psnBgPlane->SetColor(col, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	} else {
		paf::IDParam texId(0x316754D2u); /* tex_psn_bg */
		paf::intrusive_ptr<paf::graph::Surface> surf = s_pageMgrPlugin->GetTexture(texId);
		res = s_psnBgPlane->SetTexture(surf);
	}
	if (res == 0)
		s_psnBgPlane->Show(0xff, NULL, NULL, 0.0f);
}

static void onSigninDialogClosed(PsnPageHandlerBase *page)
{
	if (paf::inputdevice::pad::IsLocked())
		paf::inputdevice::pad::Unlock();
	if (paf::inputdevice::touchscreen::IsLocked(0))
		paf::inputdevice::touchscreen::Unlock(0);
	if (sce_paf_strcmp(page->m_pageId, "psn_settings") == 0) {
		if (page->m_pageWidget != NULL)
			page->m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
		if (!s_pageStack.empty()) {
			s_pageStack.back()->m_hasTitle = false;
			UIManager::reloadPage(false, NULL);
		}
		page->onPageInit();
	} else {
		if (s_busyDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(s_busyDialogId);
			s_busyDialogId = -1;
		}
		if (s_pwDialogId > 0) {
			paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
			s_pwDialogResult = 1;
			SceCommonGuiDialog_BC311DC0(s_pwDialogId);
			s_afterPwCloseFn = backToPsnSettings;
		} else {
			backToPsnSettings();
		}
	}
}

class PsnSignOutCallback : public PsnAsyncCallback {
public:
	explicit PsnSignOutCallback(PsnPageHandlerBase *page) : m_page(page) {}
	virtual void onComplete(SceInt32)
	{
		onSigninDialogClosed(m_page);
	}

	PsnPageHandlerBase *m_page;
};

class PageDialogCallback : public CommonGuiDialogHandler {
public:
	explicit PageDialogCallback(PsnPageHandlerBase *page) : m_page(page) {}
	virtual void operator()(SceInt32, SceInt32 button)
	{
		s_errorDialogId = -1;
		if (s_pageMgrState != 1 || s_pageStack.empty())
			return;
		for (SceSize i = 0; i < s_pageStack.size(); ++i) {
			if (s_pageStack[i] == m_page) {
				m_page->onEvent(reinterpret_cast<void *>(static_cast<intptr_t>(button)));
				return;
			}
		}
	}

	PsnPageHandlerBase *m_page;
};

} /* anonymous namespace */

void psnOnSigninComplete(SceInt32 result, void *arg)
{
	s_pwDialogResult = result;
	const wchar_t *warg = static_cast<const wchar_t *>(arg);
	{
		paf::wstring wstr(warg);
		paf::common::Utf16ToUtf8(wstr, &s_signinArgUtf8);
	}
	paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
	SceCommonGuiDialog_BC311DC0(s_pwDialogId);
}

PsnPageHandlerBase::PsnPageHandlerBase()
	: m_hasTitle(false),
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

static const PsnInitStepFn kDefaultPageInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate,
};

void PsnPageHandlerBase::onPageInit(void)
{
	if (psnAccountManagerIsAnyJobOrDialogBusy()) {
		onPostInit();
		return;
	}
	m_initSteps = const_cast<PsnInitStepFn *>(kDefaultPageInitSteps);
	m_initStepCount = 2;
	m_ready = false;
	m_initStepIdx = 0;
	runNextInitStep(this);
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

	psnTwitterInit();

	PsnImageCacheParam cacheParam;
	cacheParam.name = "psn_image_cacheman";
	cacheParam.memSize = 0x40000;
	cacheParam.poolSize = 0x30000;
	cacheParam.maxItems = 0x2000;
	cacheParam.totalSize = 0x80000;
	s_imageCache = psnImageCacheCreate(&cacheParam);
	s_cacheSema = new paf::thread::Semaphore("SceVshSettingsPsnMainCacheManContext", 0, 1, 0);
	psnImageCacheSetCallback(
		s_imageCache, reinterpret_cast<PsnImageCacheCallback *>(onImageCacheDestroyed));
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
			setupTitleText(page);
			setupPsnBackground();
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
	if (top != NULL) {
		setupBackButton(top);
		if (mode != 0)
			top->onPageResume();
	}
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
	if (elementId == NULL || widget == NULL)
		return static_cast<SceInt32>(0x80100801u);
	if (s_pageStack.empty())
		return static_cast<SceInt32>(0x80100801u);
	PsnPageHandlerBase *top = s_pageStack.back();
	applyPageTitle(top);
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
		psnPopPage(top);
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

void psnPageInitSteps(PsnPageHandlerBase *page, const PsnInitStepFn *steps, SceInt32 count)
{
	if (page == NULL)
		return;
	page->m_initSteps = const_cast<PsnInitStepFn *>(steps);
	page->m_initStepCount = count;
	page->m_ready = false;
	page->m_initStepIdx = 0;
	runNextInitStep(page);
}

void psnSetButtonSound(paf::ui::Widget *widget, SceUInt32 soundHash)
{
	paf::ui::WidgetSoundParam::Sound *soundObj = NULL;
	SceUInt32 soundNum = 0;
	paf::IDParam id(soundHash);
	if (ScePafToplevel_DA3D4AF0(s_pageMgrPlugin, id, &soundObj, &soundNum) == 0) {
		widget->m_sound_num = static_cast<uint8_t>(soundNum);
		widget->m_sounds = soundObj;
	}
}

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
	param.resourcePlugin = s_pageMgrPlugin;
	psnFillErrorDialogParam(&param);
	CommonGuiDialogHandler *handler = static_cast<CommonGuiDialogHandler *>(cb);
	if (handler == NULL && !s_pageStack.empty())
		handler = new PageDialogCallback(s_pageStack.back());
	s_errorDialogId = SceCommonGuiDialog_A6422883(s_pageMgrPlugin, &param, handler, NULL);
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
		CommonGuiListDialogParam param;
		param.resourcePlugin = s_pageMgrPlugin;
		param.type = 1;
		param.items.resize(6);

		const wchar_t *hdrText = s_pageMgrPlugin->GetString(paf::IDParam("", 0x970B278Bu));
		param.items[0].text.assign(hdrText != NULL ? hdrText : L"");
		param.items[0].mark = false;

		const wchar_t *lenNotice = s_pageMgrPlugin->GetString(paf::IDParam("", 0xFE9BC4DBu));
		param.items[1].text.assign(lenNotice != NULL ? lenNotice : L"");
		if ((flags & 0x3) != 0) {
			paf::math::v4 errColor(1.0f, 0.0f, 0.0f, 1.0f);
			param.items[1].markColor = errColor;
			param.items[1].textColor = errColor;
		}

		const wchar_t *charNotice = s_pageMgrPlugin->GetString(paf::IDParam("", 0xBDC9EA3Du));
		param.items[2].text.assign(charNotice != NULL ? charNotice : L"");
		if ((flags & 0xC) != 0) {
			paf::math::v4 errColor(1.0f, 0.0f, 0.0f, 1.0f);
			param.items[2].markColor = errColor;
			param.items[2].textColor = errColor;
		}

		const wchar_t *repeatNotice = s_pageMgrPlugin->GetString(paf::IDParam("", 0x60695FB3u));
		param.items[3].text.assign(repeatNotice != NULL ? repeatNotice : L"");
		if ((flags & 0x10) != 0) {
			paf::math::v4 errColor(1.0f, 0.0f, 0.0f, 1.0f);
			param.items[3].markColor = errColor;
			param.items[3].textColor = errColor;
		}

		const wchar_t *caseNotice = s_pageMgrPlugin->GetString(paf::IDParam("", 0x6C6D342Du));
		param.items[4].text.assign(caseNotice != NULL ? caseNotice : L"");

		const wchar_t *emailNotice = s_pageMgrPlugin->GetString(paf::IDParam("", 0xA7DA53EDu));
		param.items[5].text.assign(emailNotice != NULL ? emailNotice : L"");
		if ((flags & 0x300) != 0) {
			paf::math::v4 errColor(1.0f, 0.0f, 0.0f, 1.0f);
			param.items[5].markColor = errColor;
			param.items[5].textColor = errColor;
		}

		endTextFieldEdit();
		SceCommonGuiDialog_BC311DC0(s_errorDialogId);
		s_errorDialogId = SceCommonGuiDialog_F3D37CAE(&param);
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
		psnAccountManagerDeleteSession(new FatalErrorCloseCallback());
	}
}

void psnForceSignin(PsnPageHandlerBase *)
{
	if (s_busyDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_busyDialogId);
		s_busyDialogId = -1;
	}
	if (s_pwDialogId > 0) {
		paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
		s_pwDialogResult = 1;
		SceCommonGuiDialog_BC311DC0(s_pwDialogId);
		s_afterPwCloseFn = backToPsnSettings;
	} else {
		backToPsnSettings();
	}
}

bool psnIsVitaTv(void)
{
	bool ret = false;
	if ((ScePafMisc_C51EF81D() & 1) != 0)
		ret = true;
	return ret;
}

void psnAdjustButtonStyle(PsnPageHandlerBase *, const char *elementId, paf::ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return;
	if (psnIsVitaTv()) {
		paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(widget->GetDrawObj(1));
		if (textObj != NULL)
			textObj->SetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(14), 0, 0, false);
	}
	widget->AddEventListener(0x00100001, new ButtonTextAdjustListener(widget), false);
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
	if (widget == NULL)
		return;
	paf::ui::Widget *titleWidget = widget->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
	if (titleWidget == NULL)
		return;
	paf::wstring hintStr(s_pageMgrPlugin->GetString(paf::IDParam(rcoHash)));
	SceSize hintLen = hintStr.size();
	paf::wstring curStr;
	titleWidget->GetString(curStr);
	curStr.append(L"\n");
	SceSize hintPos = curStr.size();
	curStr.append(hintStr.c_str(), hintStr.size());
	titleWidget->SetString(curStr);
	scePafWidgetSetFontSize(titleWidget, 20.0f, static_cast<paf::graph::TextStyleAttribute>(1),
		static_cast<SceInt32>(hintPos), static_cast<SceInt32>(hintLen));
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
	if (!s_pageStack.empty()) {
		s_pageStack.back()->m_hasTitle = false;
		UIManager::reloadPage(false, NULL);
	}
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
	SceCommonGuiDialog_BC311DC0(s_subaccountDialogId);
	s_subaccountDialogId = -1;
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

void psnSignOut(PsnPageHandlerBase *page)
{
	PsnSignOutCallback *cb = new PsnSignOutCallback(page);
	paf::inputdevice::touchscreen::Lock(0);
	paf::inputdevice::pad::Lock();
	psnAccountManagerFetchSigninResult(cb);
}

void psnOpenSubPage(PsnPageHandlerBase *, const char *xmlName, SceInt32 arg)
{
	UIManager::open(xmlName, reinterpret_cast<const char *>(arg), 0);
}

SceInt32 psnOpenPasswordPrompt(void (*cb)(SceInt32, void *), void *userdata)
{
	if (cb == NULL)
		return 1;
	CommonGuiDialogPage page = { { 0xFD0A3AD2u, 0x438C7285u, 0xBB3E0CC0u } };
	paf::ui::Dialog::PartsList parts = { 0, paf::IDParam("") };
	CommonGuiDialogButton buttons[1] = { { 0, 0, 0, 0 } };

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = s_pageMgrPlugin;
	sce_paf_memset(param.dimmerColor, 0, sizeof(param.dimmerColor));
	param.priority = 90;
	param.notifyClose = true;
	param.outId = &s_pwDialogId;
	param.wait = true;
	param.layout.page = &page;
	param.layout.parts = &parts;
	param.layout.buttons = buttons;
	param.text.assign(L"", sce_paf_wcslen(L""));
	param.openHandler = new PasswordPromptOpenHandler(param.priority);
	s_enteredPassword.assign(NULL, 0);
	SceCommonGuiDialog_CCFCD9A6(&param);
	s_pwDialogId = -1;
	SceInt32 ret = 0;
	if (s_pwDialogResult != 0) {
		ret = 1;
	} else {
		paf::inputdevice::touchscreen::Lock(0);
		paf::inputdevice::pad::Lock();
		psnAccountManagerVerifyPassword(s_enteredPassword, new PasswordVerifyCallback(cb, userdata));
	}
	if (s_afterPwCloseFn != NULL) {
		s_afterPwCloseFn();
		s_afterPwCloseFn = NULL;
	}
	return ret;
}

void psnShowErrorDialogModal(SceInt32 errorCode)
{
	CommonGuiMessageDialogParam param(errorCode);
	param.resourcePlugin = s_pageMgrPlugin;
	param.priority = 10;
	param.notifyClose = true;
	param.outId = &s_modalErrorDialogId;
	param.closeOnSelect = true;
	psnFillErrorDialogParam(&param);
	SceCommonGuiDialog_20B141F1(&param);
	s_modalErrorDialogId = -1;
}

void psnFormatErrorString(PsnPageHandlerBase *, SceInt32 errorCode, paf::wstring *outStr)
{
	if (sceRegMgrIsBlueScreen(errorCode) == 1) {
		showSystemError(errorCode, 0);
		return;
	}
	CommonGuiMessageDialogParam param(errorCode);
	param.resourcePlugin = s_pageMgrPlugin;
	param.message.assign(L"-", sce_paf_wcslen(L"-"));
	psnFillErrorDialogParam(&param);
	paf::wstring codeStr;
	SceCommonGuiDialog_6FF8219B(&param, outStr, &codeStr);
	if (outStr->c_str()[0] == param.message.c_str()[0] &&
	    sce_paf_wcscmp(outStr->c_str(), param.message.c_str()) == 0) {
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

void *psnPageManagerGetImageCache(void)
{
	return psnImageCacheGetHandle(s_imageCache);
}
