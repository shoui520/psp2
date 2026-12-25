/*
 * SceSettings psn_settings_plugin — PsnMainPage (psn_settings)
 * (0x8107eff8..0x810806c8 CEX).
 */
#include "psn_settings_internal.h"
#include <timer/timer.h>

extern "C" {
int32_t SceNpManager_BB384A4D(void);
}

class PsnMainPage;

static PsnMainPage *s_activeMainPage = NULL;

static const char *const kNoAccountStandalone[] = {
	"psn_settings", "wellcome", NULL
};

static const char *const kSignedInStandalone[] = {
	"psn_settings", "signin_id", "signout", NULL
};

static const char *const kSignedOutStandalone[] = {
	"psn_settings", "signin_id", NULL
};

static const char *const kNoAccount[] = {
	"psn_settings", "wellcome", "signup", NULL
};

static const char *const kSignedIn[] = {
	"psn_settings", "signin_id", "signout", "profile",
	"account_management", "auto_update", "subaccount_management",
	"activation", "privacy_setting", "facebook", "twitter", NULL
};

static const char *const kSignedOut[] = {
	"psn_settings", "signin_id", "signin", "profile",
	"account_management", "auto_update", "subaccount_management",
	"activation", "privacy_setting", "facebook", "twitter", NULL
};

/* the panel's image, faded in once it is there */
class PanelImageReadyListener : public paf::ui::EventListener {
public:
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *handler, paf::ui::Event *)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
		w->Show(0xff, new paf::Timer(100.0f, 0, 0, -1, NULL), NULL, 0.0f);
		return 0;
	}
};

class PsnMainPage : public PsnPageHandlerBase {
public:
	PsnMainPage();
	virtual ~PsnMainPage();

	virtual void onPageInit(void);
	virtual SceInt32 onPreCreate(void);
	virtual void onPostInit(void);
	virtual void onBack(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget);

	void closeSigninPage(void);
	void setupTopPanelImage(paf::ui::Widget *panelBg);
	static bool isElementVisible(const char *elementId);

	bool m_isInitDone;                /* +0x40 */
	bool m_plusIconVisible;           /* +0x41 */
	SceInt32 m_avatarId;              /* +0x44 */
	SceInt32 m_panelId;               /* +0x48 */
	paf::wstring m_signinIdText;      /* +0x4c */
	SceInt32 m_savedLocale;           /* +0x58 */
	paf::ui::Widget *m_panelImage;    /* +0x5c */
	paf::string m_pendingXml;         /* +0x60 */
};

static const PsnInitStepFn kMainPageInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate
};

static void onPasswordVerifyResult(SceInt32 result, void *userdata);
static void onSignupComplete(SceInt32 result);

PsnMainPage::PsnMainPage()
	: PsnPageHandlerBase(),
	  m_isInitDone(false),
	  m_avatarId(-1),
	  m_panelId(-1),
	  m_panelImage(NULL),
	  m_pendingXml("")
{
	s_activeMainPage = this;
}

void PsnMainPage::closeSigninPage(void)
{
	paf::Plugin::PageCloseParam param;
	param.fade_time_ms = 300.0f;
	paf::IDParam id("psn_setting_sign_in");
	g_psnPlugin->PageClose(id, param);
}

PsnMainPage::~PsnMainPage()
{
	s_activeMainPage = NULL;
	closeSigninPage();
}

void PsnMainPage::setupTopPanelImage(paf::ui::Widget *panelBg)
{
	m_panelImage = NULL;
	const char *url = psnAccountManagerGetPanelUrl();
	if (url == NULL || url[0] == '\0')
		return;
	if (g_psnPlugin->TemplateOpen(panelBg, paf::IDParam(0x24AA56D2u), /* template_top_panel */
				      paf::Plugin::TemplateOpenParam()) != 0)
		return;
	m_panelImage = panelBg->FindChild(paf::IDParam(0xC50166A4u), 0); /* panel_image */
	if (m_panelImage == NULL)
		return;

	paf::intrusive_ptr<paf::graph::Surface> tex;
	tex = g_psnPlugin->GetTexture(paf::IDParam(0xBDB13951u));
	m_panelImage->SetTexture(tex, 0, 1);

	paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
	PsnImageOption opt;
	if (psnImageCacheGetHandle(g_psnImageCache)->CreateCache(url, img, &opt, NULL, NULL) != 0)
		return;
	m_panelImage->SetDrawObjMaskBit(&img, 0, 0);
	m_panelImage->Hide(0xff, NULL, NULL, 0.0f);
	m_panelImage->AddEventListener(0x00100005, new PanelImageReadyListener(), false);
}

static void onPasswordVerifyResult(SceInt32 result, void *userdata)
{
	PsnMainPage *page = static_cast<PsnMainPage *>(userdata);
	if (page == NULL)
		return;
	if (result == 0) {
		page->openSubPage(page->m_pendingXml.c_str(), NULL);
		return;
	}
	psnShowErrorDialogModal(result);
	if (result == PSN_ERR_WRONG_PASSWORD)
		psnOpenPasswordPrompt(onPasswordVerifyResult, page);
}

void PsnMainPage::onPageInit(void)
{
	if (psnAccountManagerHasAccount() && psnAccountManagerIsSignedIn()) {
		if (m_pageWidget != NULL)
			m_pageWidget->Hide(0xff, NULL, NULL, 0.0f);
		SceNpManager_BB384A4D();
		initSteps(kMainPageInitSteps, 2);
	} else {
		m_active = false;
	}
}

SceInt32 PsnMainPage::onPreCreate(void)
{
	paf::ui::Widget *w = s_activeMainPage->m_pageWidget;
	if (w != NULL)
		w->Show(0xff, NULL, NULL, 0.0f);
	m_savedLocale = psnAccountManagerGetLocale();
	psnReloadPage();
	return 0;
}

void PsnMainPage::onPostInit(void)
{
	setInitialized();
	paf::ui::Widget *w = s_activeMainPage->m_pageWidget;
	if (w != NULL)
		w->Show(0xff, NULL, NULL, 0.0f);
	psnReloadPage();
}

void PsnMainPage::onBack(void)
{
	if (psnAccountManagerIsSignedIn() && m_savedLocale != psnAccountManagerGetLocale()) {
		m_savedLocale = psnAccountManagerGetLocale();
		if (m_pageWidget != NULL)
			m_pageWidget->Hide(0xff, NULL, NULL, 0.0f);
		SceNpManager_BB384A4D();
		initSteps(kMainPageInitSteps, 2);
		return;
	}
	if (m_avatarId != psnAccountManagerGetAvatarId() ||
		m_panelId != psnAccountManagerGetPanelId() ||
		m_plusIconVisible != psnAccountManagerIsAutoUpdateAvailable() ||
		!(m_signinIdText == psnAccountManagerGetMasterSigninId())) {
		UIManager::reloadElement("signin_id", false);
	}
}

void PsnMainPage::onPageClose(void)
{
	if (m_panelImage != NULL)
		m_panelImage->Hide(50.0f, 0.0f);
}

bool PsnMainPage::isElementVisible(const char *elementId)
{
	const char *const *table;
	if (psnAccountManagerHasAccount())
		table = psnAccountManagerIsSignedIn() ? kSignedIn : kSignedOut;
	else
		table = kNoAccount;

	if (UIManager::isStandaloneMode()) {
		if (psnAccountManagerHasAccount())
			table = psnAccountManagerIsSignedIn() ? kSignedInStandalone : kSignedOutStandalone;
		else
			table = kNoAccountStandalone;
	}

	for (SceInt32 i = 0; table[i] != NULL; ++i) {
		if (sce_paf_strcmp(elementId, table[i]) == 0)
			return true;
	}
	return false;
}

SceInt32 PsnMainPage::onCheckVisible(const char *elementId, bool *visible)
{
	if (psnAccountManagerHasAccount() && psnAccountManagerIsSignedIn() && !isInitialized()) {
		*visible = false;
		return 0;
	}
	bool vis = isElementVisible(elementId);
	if (vis && sce_paf_strcmp(elementId, "subaccount_management") == 0 &&
		!psnAccountManagerHasSubaccount()) {
		vis = false;
	}
	*visible = vis;
	return 0;
}

SceInt32 PsnMainPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "signin_id") == 0) {
		if (g_psnPlugin->TemplateOpen(widget, paf::IDParam(0x6C8583D5u), /* template_top */
					      paf::Plugin::TemplateOpenParam()) != 0)
			return 0;
		paf::ui::Box *top = static_cast<paf::ui::Box *>(
			widget->FindChild(paf::IDParam(0xAF2C7B4Cu), 0)); /* top */
		paf::ui::Box::LayoutVars vars = top->m_layout_vars;
		vars.top_margin = 14.0f;
		vars.bottom_margin = 14.0f;
		top->SetLayoutVars(vars);

		m_avatarId = psnAccountManagerGetAvatarId();
		m_panelId = psnAccountManagerGetPanelId();
		m_signinIdText = psnAccountManagerGetMasterSigninId();

		paf::cache::CacheManager *cacheMgr = psnImageCacheGetHandle(g_psnImageCache);
		paf::ui::Widget *avatar = top->FindChild(paf::IDParam(0x82B06710u), 0); /* avatar_image */
		paf::intrusive_ptr<paf::graph::Surface> tex =
			g_psnPlugin->GetTexture(paf::IDParam(0xAA3E58D1u));
		avatar->SetTexture(tex);
		top->AddToExclusiveList(avatar);
		const char *url = psnAccountManagerGetAvatarUrl();
		if (url != NULL) {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
			PsnImageOption opt;
			if (cacheMgr->CreateCache(url, img, &opt, NULL, NULL) == 0)
				avatar->SetDrawObjMaskBit(&img, 0, 0);
		}

		paf::ui::Widget *plusIcon = top->FindChild(paf::IDParam(0x80B51B46u), 0); /* plus_icon */
		if (plusIcon != NULL) {
			m_plusIconVisible = psnAccountManagerIsAutoUpdateAvailable();
			if (m_plusIconVisible)
				plusIcon->Show(0xff, NULL, NULL, 0.0f);
			else
				plusIcon->Hide(0xff, NULL, NULL, 0.0f);
		}

		paf::ui::Widget *title = top->FindChild(paf::IDParam(0x3C6DE1B7u), 0); /* title */
		title->SetString(psnAccountManagerGetOnlineId());

		paf::ui::Widget *info = top->FindChild(paf::IDParam(0x59BD0A3Fu), 0); /* info */
		paf::wstring infoText;
		infoText.append(m_signinIdText);
		infoText += L"\n";
		if (psnAccountManagerIsSignedIn()) {
			infoText += g_psnPlugin->GetString(paf::IDParam(0xE38C991Eu)); /* msg_signed_in */
			info->SetString(infoText);
		} else {
			SceInt32 error = psnAccountManagerGetSigninError();
			paf::wstring errorText;
			formatErrorString(error, &errorText);
			if (!errorText.empty() && error != SCE_NP_MANAGER_ERROR_SIGNOUT) {
				infoText += g_psnPlugin->GetString(
					paf::IDParam(0xE642F89Eu)); /* msg_error_sign_in */
				infoText += L"\n";
				infoText.append(errorText);
			} else {
				infoText += g_psnPlugin->GetString(
					paf::IDParam(0xA01C2E52u)); /* msg_not_signed_in */
			}
			info->SetString(infoText);
		}

		paf::ui::Widget *panelBg = top->FindChild(paf::IDParam(0xD6626B48u), 0); /* panel_bg */
		top->AddToExclusiveList(panelBg);
		panelBg->SetColor(psnUnpackColor(psnAccountManagerGetPanelColor()));
		setupTopPanelImage(panelBg);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "wellcome") == 0) {
		setNoticeText(widget, "wellcom_notice", 0x0D2B7C26u, 0.0f, 0.0f, 0);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "auto_update") == 0) {
		paf::ui::Widget *title = widget->FindChild(paf::IDParam(0x2FBCDEAEu), 0); /* menuitem_title */
		if (g_psnPlugin->TemplateOpen(title, paf::IDParam(0x4D08E52Au),
					      paf::Plugin::TemplateOpenParam()) == 0) {
			/* the text leaves room for the icon */
			paf::ui::AdjustParam param = title->GetAdjustParam();
			param.m_left_margin = 60.0f;
			ScePafWidget_622193BD(title, false);
			title->SetHitRegion(param);
		}
	}
	if (sce_paf_strcmp(elementId, "signup") == 0)
		widget->m_sound_mask = 0;

	if (!psnAccountManagerIsSignedIn() &&
		sce_paf_strcmp(elementId, "signup") != 0 &&
		sce_paf_strcmp(elementId, "quick_signup") != 0 &&
		sce_paf_strcmp(elementId, "signin") != 0 &&
		sce_paf_strcmp(elementId, "signout") != 0) {
		UIManager::disableElement(elementId);
	}
	return 0;
}

SceInt32 PsnMainPage::onPress(const char *elementId, const char *, paf::ui::Widget *)
{
	paf::string id(elementId);
	if (id == "signup") {
		psnAccountManagerLaunchSignup(onSignupComplete, false);
		return 0;
	}
	if (id == "quick_signup") {
		psnAccountManagerLaunchSignup(onSignupComplete, true);
		return 0;
	}
	if (id == "signin") {
		if (m_pageWidget != NULL)
			m_pageWidget->Hide(0xff, NULL, NULL, 0.0f);
		SceNpManager_BB384A4D();
		initSteps(kMainPageInitSteps, 2);
		return 0;
	}
	if (id == "signout") {
		signOut();
		return 0;
	}
	if (id == "account_management" || id == "subaccount_management" || id == "privacy_setting") {
		m_savedLocale = psnAccountManagerGetLocale();
		m_pendingXml = "psn_settings_";
		m_pendingXml.append(id + ".xml");
		psnOpenPasswordPrompt(onPasswordVerifyResult, this);
	}
	return 0;
}

static void onSignupComplete(SceInt32)
{
	psnReloadPage();
}

PsnPageHandlerBase *psnCreateMainPage(void)
{
	return new PsnMainPage();
}
