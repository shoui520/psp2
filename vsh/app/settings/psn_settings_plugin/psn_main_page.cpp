/*
 * SceSettings psn_settings_plugin — PsnMainPage (psn_settings)
 * (0x8107eff8..0x810806c8 CEX).
 */
#include "psn_settings_internal.h"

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

class PsnMainPage : public PsnPageHandlerBase {
public:
	PsnMainPage();
	virtual ~PsnMainPage();

	virtual void onPageInit(void);
	virtual void onPreCreate(void);
	virtual void onPostInit(void);
	virtual void onBack(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget);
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

static void onPasswordVerifyResult(SceInt32 result, void *userdata);
static void onSignupComplete(SceInt32 result);

PsnMainPage::PsnMainPage()
	: PsnPageHandlerBase(),
	  m_isInitDone(false),
	  m_plusIconVisible(false),
	  m_avatarId(-1),
	  m_panelId(-1),
	  m_savedLocale(0),
	  m_panelImage(NULL),
	  m_pendingXml("")
{
	s_activeMainPage = this;
}

void PsnMainPage::closeSigninPage(void)
{
	if (g_psnPlugin == NULL)
		return;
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
	const char *panelUrl = psnAccountManagerGetPanelUrl();
	if (panelUrl == NULL || panelUrl[0] == '\0' || g_psnPlugin == NULL)
		return;
	paf::IDParam tmplId(0x24AA56D2u); /* template_top_panel */
	paf::Plugin::TemplateOpenParam openParam;
	if (g_psnPlugin->TemplateOpen(panelBg, tmplId, openParam) != 0)
		return;
	paf::IDParam imgId(0xC50166A4u); /* panel_image */
	m_panelImage = panelBg->FindChild(imgId, 0);
	if (m_panelImage != NULL)
		m_panelImage->Hide(0xff, NULL, NULL, 0.0f);
}

static void onPasswordVerifyResult(SceInt32 result, void *userdata)
{
	PsnMainPage *page = static_cast<PsnMainPage *>(userdata);
	if (page == NULL)
		return;
	if (result == 0) {
		psnOpenSubPage(page, page->m_pendingXml.c_str(), 0);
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
		static const PsnInitStepFn kSteps[2] = {
			psnAccountManagerInitSession,
			psnAccountManagerAuthenticate
		};
		psnPageInitSteps(this, kSteps, 2);
	} else {
		m_active = false;
	}
}

void PsnMainPage::onPreCreate(void)
{
	if (s_activeMainPage != NULL && s_activeMainPage->m_pageWidget != NULL)
		s_activeMainPage->m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
	m_savedLocale = psnAccountManagerGetLocale();
	psnReloadPage();
}

void PsnMainPage::onPostInit(void)
{
	psnMarkInitDone();
	if (s_activeMainPage != NULL && s_activeMainPage->m_pageWidget != NULL)
		s_activeMainPage->m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
	psnReloadPage();
}

void PsnMainPage::onBack(void)
{
	if (psnAccountManagerIsSignedIn() && m_savedLocale != psnAccountManagerGetLocale()) {
		m_savedLocale = psnAccountManagerGetLocale();
		if (m_pageWidget != NULL)
			m_pageWidget->Hide(0xff, NULL, NULL, 0.0f);
		SceNpManager_BB384A4D();
		static const PsnInitStepFn kSteps[2] = {
			psnAccountManagerInitSession,
			psnAccountManagerAuthenticate
		};
		psnPageInitSteps(this, kSteps, 2);
		return;
	}
	if (m_avatarId != psnAccountManagerGetAvatarId() ||
		m_panelId != psnAccountManagerGetPanelId() ||
		m_plusIconVisible != psnAccountManagerIsAutoUpdateAvailable() ||
		m_signinIdText != psnAccountManagerGetMasterSigninId()) {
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
	if (psnAccountManagerHasAccount() && psnAccountManagerIsSignedIn() && !psnIsAccountDataReady()) {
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

void PsnMainPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "signin_id") == 0) {
		if (g_psnPlugin == NULL)
			return;
		paf::IDParam tmplId(0x6C8583D5u); /* template_top */
		paf::Plugin::TemplateOpenParam openParam;
		if (g_psnPlugin->TemplateOpen(widget, tmplId, openParam) != 0)
			return;
		paf::IDParam topId(0xAF2C7B4Cu); /* top */
		paf::ui::Widget *topWidget = widget->FindChild(topId, 0);
		if (topWidget == NULL)
			return;
		paf::ui::Box *topBox = static_cast<paf::ui::Box *>(topWidget);
		paf::ui::Box::LayoutVars vars = topBox->m_layout_vars;
		vars.space = 14.0f;
		topBox->SetLayoutVars(vars);

		m_avatarId = psnAccountManagerGetAvatarId();
		m_panelId = psnAccountManagerGetPanelId();
		const wchar_t *signinId = psnAccountManagerGetMasterSigninId();
		m_signinIdText = (signinId != NULL) ? signinId : L"";

		paf::IDParam plusId(0x80B51B46u); /* plus_icon */
		paf::ui::Widget *plusIcon = topWidget->FindChild(plusId, 0);
		if (plusIcon != NULL) {
			m_plusIconVisible = psnAccountManagerIsAutoUpdateAvailable();
			if (m_plusIconVisible)
				plusIcon->Show(0xff, NULL, NULL, 0.0f);
			else
				plusIcon->Hide(0xff, NULL, NULL, 0.0f);
		}

		paf::IDParam titleId(0x3C6DE1B7u); /* title */
		paf::ui::Widget *titleWidget = topWidget->FindChild(titleId, 0);
		if (titleWidget != NULL) {
			const wchar_t *onlineId = psnAccountManagerGetOnlineId();
			paf::wstring ws(onlineId != NULL ? onlineId : L"");
			titleWidget->SetString(ws);
		}

		paf::IDParam infoId(0x59BD0A3Fu); /* info */
		paf::ui::Widget *infoWidget = topWidget->FindChild(infoId, 0);
		if (infoWidget != NULL) {
			paf::wstring infoStr(m_signinIdText);
			infoStr.append(L"\n", 1);
			if (psnAccountManagerIsSignedIn()) {
				paf::IDParam id(0xE38C991Eu); /* msg_signed_in */
				const wchar_t *s = g_psnPlugin->GetString(id);
				if (s != NULL)
					infoStr.append(s, sce_paf_wcslen(s));
			} else {
				paf::IDParam id(0xA01C2E52u); /* msg_not_signed_in */
				const wchar_t *s = g_psnPlugin->GetString(id);
				if (s != NULL)
					infoStr.append(s, sce_paf_wcslen(s));
				SceInt32 signinErr = psnAccountManagerGetSigninError();
				if (signinErr != 0) {
					paf::wstring errStr;
					psnFormatErrorString(this, signinErr, &errStr);
					if (!errStr.empty()) {
						infoStr.append(L"\n", 1);
						infoStr.append(errStr.c_str(), errStr.size());
					}
				}
			}
			infoWidget->SetString(infoStr);
		}

		paf::IDParam panelBgId(0xD6626B48u); /* panel_bg */
		paf::ui::Widget *panelBg = topWidget->FindChild(panelBgId, 0);
		if (panelBg != NULL) {
			topBox->AddToExclusiveList(panelBg);
			setupTopPanelImage(panelBg);
		}
		return;
	}

	if (sce_paf_strcmp(elementId, "wellcome") == 0) {
		psnSetNoticeText(this, widget, "wellcom_notice", 0x0D2B7C26u, 0);
		return;
	}

	if (!psnAccountManagerIsSignedIn() &&
		sce_paf_strcmp(elementId, "signup") != 0 &&
		sce_paf_strcmp(elementId, "quick_signup") != 0 &&
		sce_paf_strcmp(elementId, "signin") != 0 &&
		sce_paf_strcmp(elementId, "signout") != 0) {
		UIManager::disableElement(elementId);
	}
}

SceInt32 PsnMainPage::onPress(const char *elementId, const char *, paf::ui::Widget *)
{
	paf::string id(elementId != NULL ? elementId : "");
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
		static const PsnInitStepFn kSteps[2] = {
			psnAccountManagerInitSession,
			psnAccountManagerAuthenticate
		};
		psnPageInitSteps(this, kSteps, 2);
		return 0;
	}
	if (id == "signout") {
		psnSignOut(this);
		return 0;
	}
	if (id == "account_management" || id == "subaccount_management" || id == "privacy_setting") {
		m_savedLocale = psnAccountManagerGetLocale();
		m_pendingXml = "psn_settings_";
		m_pendingXml.append(id.c_str(), id.size());
		m_pendingXml += ".xml";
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
