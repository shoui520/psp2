/*
 * signup_scenes_intro.cpp: WelcomeScene, CountryScene, ExistScene,
 * CompleteScene, and CompleteAltScene
 * (0x8100596c..0x81006da8, 0x81014fa4..0x81016ad0,
 *  0x81016c18..0x81018510, 0x810192c4..0x810197a8).
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/w_text.h>
#include "signup_account_models.h"
#include "signup_app.h"
#include "signup_commerce.h"
#include "signup_env.h"
#include "signup_http.h"
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_nsx.h"
#include "signup_ui_base.h"
#include "signup_ui_rows.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::ui;

#define RCO_PAGE_WELCOME		0x17C50704U
#define RCO_PAGE_COUNTRY		0x9CDE4429U
#define RCO_PAGE_EXIST			0x09C9565DU
#define RCO_PAGE_COMPLETE		0x6CD7E7B8U

#define RCO_CREATE_BUTTON		0x17BC2E43U
#define RCO_EXIST_BUTTON		0x776FBBE0U
#define RCO_COUNTRY_BASE		0x3D7E472BU
#define RCO_LANG_BASE			0x00900E9AU
#define RCO_DOB_BASE			0x801E7179U
#define RCO_KR_NOTICE			0xFD160CD9U
#define RCO_MSG				0x19F34EE1U
#define RCO_MSG_2			0x5E24EB5EU
#define RCO_MSG_3			0x79232D3AU
#define RCO_LOGO_IMAGE			0x37F93A07U
#define RCO_SIGNIN_ID_NAME		0x2B165F49U
#define RCO_SIGNIN_ID_BUTTON		0xCBCF33CBU
#define RCO_PW_BASE			0xF97164E4U
#define RCO_RESET_BUTTON		0xBCC81D0DU
#define RCO_FRAME			0x39D88B57U
#define RCO_EXIST_LAYOUT_HOST		0xAF122628U

#define RCO_MSG_SIGNUP			0x27B537BDU
#define RCO_MSG_COUNTRY_RESIDENCE	0x07431CEFU
#define RCO_MSG_LANGUAGE		0x3B761AF1U
#define RCO_MSG_DATE_OF_BIRTH		0x02987E29U
#define RCO_MSG_USE_EXISTING_ACCOUNT	0x60126EE3U
#define RCO_MSG_SIGNIN_ID		0xC1C0718BU
#define RCO_MSG_SIGNIN_PLACEHOLDER	0xB459CB1FU
#define RCO_MSG_PASSWORD		0x46F815EBU
#define RCO_MSG_CREATE_SUB_ACCOUNT	0x497D8C1AU
#define RCO_MSG_ACCOUNT_INFORMATION	0x59D72900U
#define RCO_MSG_ACCOUNT_INFO_UPDATED	0xE66F6E29U
#define RCO_MSG_OK			0x805BECA6U
#define RCO_MSG_THANKS_ENJOY		0x05885930U
#define RCO_MSG_THANKS_ENJOY_EMAIL	0x34E93263U
#define RCO_MSG_SUB_EMAIL_SENT		0x8AF5D54CU
#define RCO_MSG_PW_EMAIL_SENT		0xCFEF0105U
#define RCO_MSG_KR_NOTICE_CONFIRM	0x2DAE2CCBU
#define RCO_MSG_BILLING_EXISTS		0x7AE60324U
#define RCO_MSG_PASSWORD_EXPIRED	0xEF8B3350U
#define RCO_MSG_SUB_PROFILE_READY	0x65C951A3U
#define RCO_MSG_SUB_PROFILE_READY_ALT	0x51414B1BU

#define EVENT_WELCOME_ENTER		30102
#define EVENT_EXIST_ENTER		30104
#define EVENT_COUNTRY_ENTER		30105
#define EVENT_COMPLETE_ENTER		30123
#define EVENT_COMPLETE_SUB_ENTER	30308
#define EVENT_PASSWORD_EXPIRED		31804

#define COUNTRY_CODE_KR			0x0000726BU

#define SIGNUP_ERR_NEED_PW_LOGIN	static_cast<int32_t>(0x8055105BU)
#define SIGNUP_ERR_DOB_KR_INVALID	static_cast<int32_t>(0x80551047U)
#define SIGNUP_ERR_INTERNAL_DOB_LIMIT	static_cast<int32_t>(0x81000002U)
#define SIGNUP_ERR_INTERNAL_KR_DOB	static_cast<int32_t>(0x8100000AU)

static wstring FormatPositionalMessage(const wchar_t *fmt, const wchar_t *firstValue,
				       const wchar_t *secondValue)
{
	wstring out;
	if (fmt == NULL)
		return out;
	const wchar_t *p = fmt;
	while (*p != L'\0') {
		if (p[0] == L'%' && p[1] == L'1') {
			if (firstValue != NULL)
				out.append(firstValue);
			p += 2;
		} else if (p[0] == L'%' && p[1] == L'2') {
			if (secondValue != NULL)
				out.append(secondValue);
			p += 2;
		} else {
			out.append(p, 1);
			p++;
		}
	}
	return out;
}

static inline void ShowSceneError(Widget *root, int32_t errorCode, const IDParam &titleId,
				  Callback0 *onClosed)
{
	SignupErrorInfo info;
	info.titleId = titleId;
	info.errorCode = errorCode;
	info.detailFlags = 0;
	SignupErrorDialogShow(&info, root, onClosed);
}

static inline void StartRegisterAndPrefs(Callback1<int32_t> *onComplete)
{
	SignupAccountModel *acct = g_signupAccount;
	string loginUtf8;
	string passwordUtf8;
	string onlineIdUtf8;
	Utf16ToUtf8(acct->m_login.m_loginId.c_str(), &loginUtf8);
	Utf16ToUtf8(acct->m_login.m_password.c_str(), &passwordUtf8);
	Utf16ToUtf8(acct->m_onlineId.c_str(), &onlineIdUtf8);
	SignupTaskStart(new SignupRegisterAccountTask(
		onComplete, loginUtf8, passwordUtf8, acct->m_accountId, onlineIdUtf8));
}

/* ---- WelcomeScene (0x810192c4..0x810197a8) ---- */

class WelcomeScene : public SignupPageScene {
public:
	WelcomeScene()
		: SignupPageScene(IDParam(RCO_PAGE_WELCOME)),
		  m_title()
	{
	}

	virtual ~WelcomeScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_WELCOME_ENTER, string());
		m_title.Init(m_scene, IDParam(RCO_MSG_SIGNUP), true);

		Widget *createBtn = m_scene->FindChild(IDParam(RCO_CREATE_BUTTON), 0);
		createBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<WelcomeScene>(
				this, &WelcomeScene::OnCreatePressed, NULL),
			false);

		Widget *existBtn = m_scene->FindChild(IDParam(RCO_EXIST_BUTTON), 0);
		existBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<WelcomeScene>(
				this, &WelcomeScene::OnExistPressed, NULL),
			false);

		if (Framework::Instance()->GetLocale() == 8) {
			static const uint32_t kMsgIds[3] = { RCO_MSG, RCO_MSG_2, RCO_MSG_3 };
			for (int32_t i = 0; i < 3; i++) {
				Text *txt = static_cast<Text *>(
					m_scene->FindChild(IDParam(kMsgIds[i]), 0));
				if (txt != NULL)
					txt->SetLayoutAttribute(
						graph::TextLayoutAttribute_Size, 21.0f);
			}
		}

		if (g_signupRegion != NULL && g_signupRegion->m_surface.get() != NULL) {
			Widget *logo = m_scene->FindChild(IDParam(RCO_LOGO_IMAGE), 0);
			if (logo != NULL)
				logo->SetTexture(g_signupRegion->m_surface);
		}
	}

	void OnCreatePressed(EventListener *listener, int32_t type,
			     Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		Complete(0);
	}

	void OnExistPressed(EventListener *listener, int32_t type,
			    Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		Complete(5);
	}

	SignupTitleView m_title;
};

/* ---- CountryScene (0x81014fa4..0x81016ad0) ---- */

class CountryScene : public SignupPageScene {
public:
	CountryScene()
		: SignupPageScene(IDParam(RCO_PAGE_COUNTRY)),
		  m_title(),
		  m_countryRow(),
		  m_langRow(),
		  m_dobRow(),
		  m_naviBar(),
		  m_krNotice(NULL),
		  m_krNoticeParent(NULL),
		  m_krNoticeSibling(NULL),
		  m_region(NULL),
		  m_httpClient(SignupGetJobQueue()),
		  m_nsxClient(SignupGetJobQueue())
	{
	}

	virtual ~CountryScene() {}

	virtual void Start(Callback1<int32_t> *callback)
	{
		int32_t locale = SignupGetOrigLocale();
		if (locale >= 20)
			locale = 1;
		SignupSetLocale(locale);
		SignupPageScene::Start(callback);
	}

	virtual void Finish()
	{
		if (m_httpClient.HasActiveJobs()) {
			m_httpClient.CancelAll();
			return;
		}
		if (m_nsxClient.HasActiveJobs()) {
			m_nsxClient.CancelAll();
			return;
		}
		if (m_result == 0 || m_result == 5)
			g_signupRegion->ApplyLanguageLocale();
		SignupPageScene::Finish();
	}

	void UpdateKrNoticeVisibility()
	{
		uint32_t kr = COUNTRY_CODE_KR;
		if (m_region->m_country.EqualsCodeRaw(&kr)) {
			m_krNotice->SetParent(m_krNoticeParent, m_krNoticeSibling, 0);
		} else {
			m_krNotice->Hide(0.0f, 0.0f);
			m_krNotice->SetParent(m_scene, NULL, 0);
		}
	}

	void UpdateNextButton()
	{
		bool enabled = false;
		if (m_region->m_country.m_selectedIndex >= 0 &&
		    m_region->m_language.m_selectedIndex >= 0) {
			enabled = (m_region->m_birthDate.m_status != 2);
		}
		m_naviBar.SetButtonEnabled(1, enabled, true);
	}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_COUNTRY_ENTER, string());
		m_region = g_signupRegion;
		m_title.InitWithStyle(m_scene, 0);

		Callback1<int32_t> *onNav = new MemberCallback1<CountryScene, int32_t>(
			this, &CountryScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true, false);
		m_naviBar.SetButtonEnabled(1, true, false);

		Widget *countryBase = m_scene->FindChild(IDParam(RCO_COUNTRY_BASE), 0);
		Callback1<int32_t> *onCountry = new MemberCallback1<CountryScene, int32_t>(
			this, &CountryScene::OnCountrySelected);
		m_countryRow.Setup(countryBase, IDParam(RCO_MSG_COUNTRY_RESIDENCE),
				   IDParam(RCO_MSG_COUNTRY_RESIDENCE), &m_region->m_country,
				   onCountry, false);
		Widget *firstChild = countryBase->GetChild(0);
		if (firstChild != NULL) {
			math::v4 size = *firstChild->GetSize(0);
			size.set_x(305.0f);
			firstChild->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}

		Widget *langBase = m_scene->FindChild(IDParam(RCO_LANG_BASE), 0);
		Callback1<int32_t> *onLang = new MemberCallback1<CountryScene, int32_t>(
			this, &CountryScene::OnLanguageSelected);
		m_langRow.Setup(langBase, IDParam(RCO_MSG_LANGUAGE), IDParam(RCO_MSG_LANGUAGE),
				&m_region->m_language, onLang, false);

		Widget *dobBase = m_scene->FindChild(IDParam(RCO_DOB_BASE), 0);
		Callback1<SignupBirthDateModel *> *onDob =
			new MemberCallback1<CountryScene, SignupBirthDateModel *>(
				this, &CountryScene::OnDobSelected);
		m_dobRow.Setup(dobBase, IDParam(RCO_MSG_DATE_OF_BIRTH),
			       IDParam(RCO_MSG_DATE_OF_BIRTH), &m_region->m_birthDate, onDob, false);

		m_countryRow.m_label.SetError(1);
		m_dobRow.m_label.SetError(1);
		m_langRow.m_label.SetError((m_region->m_language.GetCount() <= 1) ? 1 : 0);

		m_krNotice = m_scene->FindChild(IDParam(RCO_KR_NOTICE), 0);
		m_krNoticeParent = m_krNotice->m_parent;
		m_krNoticeSibling = NULL;
		if (m_krNoticeParent != NULL) {
			list<Widget *>::iterator it = m_krNoticeParent->m_children.begin();
			while (it != m_krNoticeParent->m_children.end()) {
				if (*it == m_krNotice) {
					++it;
					if (it != m_krNoticeParent->m_children.end())
						m_krNoticeSibling = *it;
					break;
				}
				++it;
			}
		}
		UpdateKrNoticeVisibility();
		UpdateNextButton();
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::Complete(button);
			return;
		}
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		Callback1<int32_t> *onCheckDob = new MemberCallback1<CountryScene, int32_t>(
			this, &CountryScene::OnCheckDobDone);
		SignupTaskStart(new Commerce2CheckDobTask(onCheckDob));
	}

	void OnCountrySelected(int32_t index, void *userData)
	{
		(void)userData;
		m_region->SetCountryIndex(index);
		m_countryRow.Refresh(0);
		m_langRow.Refresh(0);
		m_dobRow.Refresh();
		m_langRow.m_label.SetError((m_region->m_language.GetCount() <= 1) ? 1 : 0);
		UpdateKrNoticeVisibility();
		UpdateNextButton();
	}

	void OnLanguageSelected(int32_t index, void *userData)
	{
		(void)userData;
		m_region->SetLanguageIndex(index);
		m_langRow.Refresh(0);
		UpdateNextButton();
	}

	void OnDobSelected(SignupBirthDateModel *model, void *userData)
	{
		(void)userData;
		m_region->m_birthDate.CopyFrom(*model);
		m_dobRow.Refresh();
		UpdateNextButton();
	}

	void OnCheckDobDone(int32_t result, void *userData)
	{
		(void)userData;
		m_dobRow.Refresh();
		if (result < 0) {
			if (m_region->m_birthDate.m_error < 0) {
				ShowSceneError(m_scene, m_region->m_birthDate.m_error,
					       IDParam(RCO_MSG_DATE_OF_BIRTH), NULL);
				return;
			}
			uint32_t kr = COUNTRY_CODE_KR;
			if (result == SIGNUP_ERR_DOB_KR_INVALID &&
			    m_region->m_country.EqualsCodeRaw(&kr)) {
				Callback0 *onClosed = new MemberCallback0<CountryScene>(
					this, &CountryScene::OnAbortErrorClosed);
				ShowSceneError(m_scene, SIGNUP_ERR_INTERNAL_KR_DOB,
					       IDParam(0U), onClosed);
				return;
			}
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}

		if (g_signupRegionBackup != NULL) {
			if (m_region->m_country.m_selectedIndex !=
				    g_signupRegionBackup->m_country.m_selectedIndex ||
			    m_region->m_genderPolicy != g_signupRegionBackup->m_genderPolicy) {
				if (g_signupBilling != NULL) {
					delete g_signupBilling;
					g_signupBilling = NULL;
				}
				if (g_signupAccountInfo != NULL) {
					delete g_signupAccountInfo;
					g_signupAccountInfo = NULL;
				}
				if (g_signupBillingBackup != NULL) {
					delete g_signupBillingBackup;
					g_signupBillingBackup = NULL;
				}
				if (g_signupAccountInfoBackup != NULL) {
					delete g_signupAccountInfoBackup;
					g_signupAccountInfoBackup = NULL;
				}
				if (g_signupAuth != NULL) {
					delete g_signupAuth;
					g_signupAuth = NULL;
				}
				if (g_signupAuthBackup != NULL) {
					delete g_signupAuthBackup;
					g_signupAuthBackup = NULL;
				}
			}
			if (g_signupRegion != NULL && g_signupRegionBackup != NULL) {
				delete g_signupRegionBackup;
				g_signupRegionBackup = NULL;
			}
		}

		Callback1<int32_t> *onEmailVerify = new MemberCallback1<CountryScene, int32_t>(
			this, &CountryScene::OnEmailVerifyDone);
		m_nsxClient.FetchEmailVerify(onEmailVerify);
	}

	void OnEmailVerifyDone(int32_t result, void *userData)
	{
		(void)userData;
		if (m_result != 0x7FFFFFFF) {
			if (!m_nsxClient.HasActiveJobs())
				Finish();
			return;
		}
		if (result == -1)
			return;
		if (result < 0) {
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}

		uint32_t kr = COUNTRY_CODE_KR;
		if (m_region->m_country.EqualsCodeRaw(&kr)) {
			const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_KR_NOTICE_CONFIRM));
			wstring text = (msg != NULL) ? wstring(msg) : wstring();
			Callback1<int32_t> *onChoice = new MemberCallback1<CountryScene, int32_t>(
				this, &CountryScene::OnKrConfirmClosed);
			SignupCommonDialogShow(6, text.c_str(), m_scene, onChoice);
			return;
		}

		ContinueAfterDobCheck();
	}

	void OnKrConfirmClosed(int32_t choice, void *userData)
	{
		(void)userData;
		if (choice == 0)
			ContinueAfterDobCheck();
	}

	void ContinueAfterDobCheck()
	{
		int32_t policy = m_region->m_genderPolicy;
		if (policy == 1) {
			Callback1<int32_t> *onLegal = new MemberCallback1<CountryScene, int32_t>(
				this, &CountryScene::OnLegalTextDone);
			m_nsxClient.FetchLegalText(onLegal);
			return;
		}
		if (policy == 2 || policy == 3) {
			Callback1<int32_t> *onSec = new MemberCallback1<CountryScene, int32_t>(
				this, &CountryScene::OnGetSecQuestionsDone);
			SignupTaskStart(new Commerce2GetSecQuestionsTask(onSec));
			return;
		}
		Callback0 *onClosed = new MemberCallback0<CountryScene>(
			this, &CountryScene::OnAbortErrorClosed);
		ShowSceneError(m_scene, SIGNUP_ERR_INTERNAL_DOB_LIMIT, IDParam(0U), onClosed);
	}

	void OnLegalTextDone(int32_t result, void *userData)
	{
		(void)userData;
		if (m_result != 0x7FFFFFFF) {
			if (!m_nsxClient.HasActiveJobs())
				Finish();
			return;
		}
		if (result == -1)
			return;
		if (result < 0) {
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		Callback1<int32_t> *onStates = new MemberCallback1<CountryScene, int32_t>(
			this, &CountryScene::OnGetStatesDone);
		SignupTaskStart(new Commerce2GetStatesTask(onStates));
	}

	void OnGetSecQuestionsDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		Callback1<int32_t> *onStates = new MemberCallback1<CountryScene, int32_t>(
			this, &CountryScene::OnGetStatesDone);
		SignupTaskStart(new Commerce2GetStatesTask(onStates));
	}

	void OnGetStatesDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		uint32_t kr = COUNTRY_CODE_KR;
		if (m_region->m_genderPolicy == 3 || m_region->m_country.EqualsCodeRaw(&kr)) {
			char url[128];
			const char *cc = reinterpret_cast<const char *>(
				m_region->m_country.GetEntry(m_region->m_country.m_selectedIndex));
			const char *lang = m_region->m_language.GetCode(
				m_region->m_language.m_selectedIndex);
			sce_paf_snprintf(
				url, sizeof(url),
				"http://legaldoc.dl.playstation.net/ps3-eula/psn/%s_tosua_privacy_%s.dat",
				cc, lang);
			Callback2<SignupHttpRequestJob *, int32_t> *onDone =
				new MemberCallback2<CountryScene, SignupHttpRequestJob *, int32_t>(
					this, &CountryScene::OnEulaVersionDone);
			m_httpClient.Enqueue(url, 0, onDone);
			return;
		}
		SignupCommonDialogDismiss(-2);
		Complete(5);
	}

	void OnEulaVersionDone(SignupHttpRequestJob *job, int32_t result, void *userData)
	{
		(void)userData;
		if (m_result != 0x7FFFFFFF) {
			if (!m_httpClient.HasActiveJobs())
				Finish();
			return;
		}
		if (result == -1)
			return;
		if (result >= 0) {
			const char *body = static_cast<const char *>(job->m_buffer->GetAddr());
			int32_t count = static_cast<int32_t>(sce_paf_strtol(body, NULL, 0));
			m_region->SetStepRange(count);
		} else if (result != SIGNUP_ERROR_NSX_EMPTY_BODY || job->m_statusCode != 404) {
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	void OnAbortErrorClosed(void *userData)
	{
		(void)userData;
		Complete(-3);
	}

	SignupTitleView m_title;
	ListSelectRow m_countryRow;
	ListSelectRow m_langRow;
	DateRow m_dobRow;
	NaviBar m_naviBar;
	Widget *m_krNotice;
	Widget *m_krNoticeParent;
	Widget *m_krNoticeSibling;
	SignupRegionModel *m_region;
	SignupHttpClient m_httpClient;
	SignupNsxClient m_nsxClient;
};

/* ---- ExistScene (0x81016c18..0x81018510) ---- */

class ExistScene : public SignupPageScene {
public:
	ExistScene()
		: SignupPageScene(IDParam(RCO_PAGE_EXIST)),
		  m_title(),
		  m_naviBar(),
		  m_signInIdRow(),
		  m_passwordRow(),
		  m_region(NULL),
		  m_account(NULL)
	{
	}

	virtual ~ExistScene() {}

	virtual void Start(Callback1<int32_t> *callback)
	{
		int32_t locale = SignupGetOrigLocale();
		if (locale >= 20)
			locale = 1;
		SignupSetLocale(locale);
		SignupCommerceSetEnv(0);
		SignupPageScene::Start(callback);
	}

	virtual void Finish()
	{
		if (m_result == 0)
			g_signupRegion->ApplyLanguageLocale();
		SignupPageScene::Finish();
	}

	void StartLogin()
	{
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnLoginDone);
		SignupTaskStart(new Commerce2LoginTask(onDone));
	}

	void StartRegister()
	{
		Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnRegisterDone);
		StartRegisterAndPrefs(onDone);
	}

	void LogoutAndShowError(int32_t errorCode)
	{
		Callback1<int32_t> *onLogout =
			new MemberCallback1<ExistScene, int32_t, int32_t>(
				this, &ExistScene::OnLogoutAfterError, errorCode);
		SignupTaskStart(new SignupCommerce2LogoutTask(onLogout));
	}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_EXIST_ENTER, string());
		m_region = g_signupRegion;
		m_account = g_signupAccount;

		m_title.Init(m_scene, IDParam(RCO_MSG_USE_EXISTING_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true, false);
		m_naviBar.SetButtonEnabled(0, true, false);

		Widget *idLabel = m_scene->FindChild(IDParam(RCO_SIGNIN_ID_NAME), 0);
		Widget *idBtn = m_scene->FindChild(IDParam(RCO_SIGNIN_ID_BUTTON), 0);
		Callback1<const wchar_t *> *onIdChanged =
			new MemberCallback1<ExistScene, const wchar_t *>(
				this, &ExistScene::OnSignInIdChanged);
		m_signInIdRow.BindWidgets(idLabel, idBtn, IDParam(RCO_MSG_SIGNIN_ID),
					  IDParam(RCO_MSG_SIGNIN_ID), &m_account->m_login.m_loginId,
					  onIdChanged);
		m_signInIdRow.m_button.SetGuideText(IDParam(RCO_MSG_SIGNIN_PLACEHOLDER));
		m_signInIdRow.Refresh(0);

		Widget *pwBase = m_scene->FindChild(IDParam(RCO_PW_BASE), 0);
		Callback1<const wchar_t *> *onPwChanged =
			new MemberCallback1<ExistScene, const wchar_t *>(
				this, &ExistScene::OnPasswordChanged);
		m_passwordRow.Setup(pwBase, IDParam(RCO_MSG_PASSWORD), IDParam(RCO_MSG_PASSWORD),
				    &m_account->m_login.m_password, onPwChanged, false);
		m_passwordRow.Refresh(0);

		Widget *resetBtn = m_scene->FindChild(IDParam(RCO_RESET_BUTTON), 0);
		resetBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<ExistScene>(
				this, &ExistScene::OnResetPressed, NULL),
			false);

		Widget *layoutHost = m_scene->FindChild(IDParam(RCO_EXIST_LAYOUT_HOST), 0);
		Widget *frame = m_scene->FindChild(IDParam(RCO_FRAME), 0);
		if (layoutHost != NULL && frame != NULL) {
			layoutHost->AddEventListener(
				0x20100004,
				new MemberEventListener<ExistScene>(
					this, &ExistScene::OnLayoutHostReady, frame),
				false);
		}

		m_naviBar.SetNextFocusable(m_account->HasCredentials(), false);
	}

	void OnLayoutHostReady(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *host = static_cast<Widget *>(self);
		Widget *frame = static_cast<Widget *>(userData);
		host->DeleteEventListener(0x20100004, listener);
		float hostH = host->GetSize(0)->extract_y();
		math::v4 size = *frame->GetSize(0);
		size.set_y(size.extract_y() - hostH);
		frame->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button == 1)
			StartLogin();
		else
			SignupPageScene::Complete(button);
	}

	void OnSignInIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_account->m_login.m_loginId.SetWide(text);
		m_signInIdRow.Refresh(0);
		m_naviBar.SetNextFocusable(m_account->HasCredentials(), true);
	}

	void OnPasswordChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_account->m_login.m_password.SetWide(text);
		m_passwordRow.Refresh(0);
		m_naviBar.SetNextFocusable(m_account->HasCredentials(), true);
	}

	void OnResetPressed(EventListener *listener, int32_t type,
			    Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)e;
		(void)userData;
		(void)self;
		SignupPlayCommonSE(0, 1.0f);
		Complete(5);
	}

	void OnLoginDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result == SIGNUP_ERR_NEED_PW_LOGIN) {
			SignupCommerceSetEnv(1);
			Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
				this, &ExistScene::OnPasswordLoginDone);
			SignupTaskStart(new SignupCommerce2PasswordLoginTask(onDone));
			return;
		}
		if (result == SIGNUP_ERR_COMMERCE_SUB_REQUIRED) {
			SignupCommerceSetEnv(4);
			Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
				this, &ExistScene::OnSubProfileForResetDone);
			SignupTaskStart(new Commerce2GetSubProfileTask(onDone));
			return;
		}
		if (result == SIGNUP_ERR_COMMERCE_SESSION_EXIST) {
			SignupCommerceSetEnv(3);
			Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
				this, &ExistScene::OnSubProfileForUpdateDone);
			SignupTaskStart(new Commerce2GetSubProfileTask(onDone));
			return;
		}
		if (result < 0) {
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		StartRegister();
	}

	void OnPasswordLoginDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			SignupCommerceSetEnv(0);
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnMasterLoginDone);
		SignupTaskStart(new Commerce2MasterLoginTask(onDone));
	}

	void OnMasterLoginDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutAndShowError(result);
			return;
		}
		m_region->ApplyLanguageLocale();
		const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_BILLING_EXISTS));
		wstring text = (msg != NULL) ? wstring(msg) : wstring();
		Callback1<int32_t> *onClosed = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnCompleteBilling);
		SignupCommonDialogShow(0, text.c_str(), m_scene, onClosed);
	}

	void OnSubProfileForResetDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0 && result != SIGNUP_ERR_COMMERCE_SUB_REQUIRED) {
			SignupCommerceSetEnv(0);
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		m_region->ApplyLanguageLocale();
		SignupEventSend(EVENT_PASSWORD_EXPIRED, string());
		const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_PASSWORD_EXPIRED));
		wstring text = (msg != NULL) ? wstring(msg) : wstring();
		Callback1<int32_t> *onClosed = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnCompleteReset);
		SignupCommonDialogShow(0, text.c_str(), m_scene, onClosed);
	}

	void OnSubProfileForUpdateDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			SignupCommerceSetEnv(0);
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnGetSecQuestionsDone);
		SignupTaskStart(new Commerce2GetSecQuestionsTask(onDone));
	}

	void OnGetSecQuestionsDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutAndShowError(result);
			return;
		}
		Callback1<int32_t> *onDone = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnGetStatesDone);
		SignupTaskStart(new Commerce2GetStatesTask(onDone));
	}

	void OnGetStatesDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutAndShowError(result);
			return;
		}
		m_region->ApplyLanguageLocale();
		uint32_t msgId = (m_region->m_genderPolicy == 1)
			? RCO_MSG_SUB_PROFILE_READY_ALT
			: RCO_MSG_SUB_PROFILE_READY;
		const wchar_t *msg = SignupGetString(IDParam(msgId));
		wstring text = (msg != NULL) ? wstring(msg) : wstring();
		Callback1<int32_t> *onClosed = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnCompleteSubUpdate);
		SignupCommonDialogShow(0, text.c_str(), m_scene, onClosed);
	}

	void OnLogoutAfterError(int32_t unused, int32_t origError)
	{
		(void)unused;
		SignupCommerceSetEnv(0);
		ShowSceneError(m_scene, origError, IDParam(0U), NULL);
	}

	void OnRegisterDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowSceneError(m_scene, result, IDParam(0U), NULL);
			return;
		}
		Callback1<int32_t> *onPrefs = new MemberCallback1<ExistScene, int32_t>(
			this, &ExistScene::OnPrefsDone);
		SignupTaskStart(new SignupPreferencesTask(onPrefs));
	}

	void OnPrefsDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	void OnCompleteBilling(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		Complete(6);
	}

	void OnCompleteReset(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		Complete(7);
	}

	void OnCompleteSubUpdate(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		Complete((m_region->m_genderPolicy == 1) ? 9 : 8);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
	InputRow m_signInIdRow;
	InputRow m_passwordRow;
	SignupRegionModel *m_region;
	SignupAccountModel *m_account;
};

/* ---- CompleteScene (0x8100596c..0x81005e74) ---- */

CompleteScene::CompleteScene(int32_t mode)
	: SignupPageScene(IDParam(RCO_PAGE_COMPLETE)),
	  m_mode(mode),
	  m_title(),
	  m_naviBar()
{
}

CompleteScene::~CompleteScene() {}

void CompleteScene::OnPageClose()
{
	if (m_result != 0) {
		SignupPageScene::OnPageClose();
		return;
	}
	g_signupTransitionMode = 1;
	SignupPlayCommonSE(0, 1.0f);
}

void CompleteScene::OnPageOpen()
{
	if (m_mode == 2) {
		SignupEventSend(EVENT_COMPLETE_SUB_ENTER, string());
	} else if (m_mode != 0 && m_mode != 3) {
		SignupEventSend(EVENT_COMPLETE_ENTER, string());
	}

	if (m_mode == 0) {
		m_title.InitWithStyle(m_scene, 5);
	} else if (m_mode == 2) {
		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);
	} else if (m_mode == 3) {
		m_title.Init(m_scene, IDParam(RCO_MSG_PASSWORD), false);
	} else {
		m_title.Init(m_scene, IDParam(RCO_MSG_ACCOUNT_INFORMATION), false);
	}

	Callback1<int32_t> *onNav = new MemberCallback1<CompleteScene, int32_t>(
		this, &CompleteScene::OnNaviPressed);
	m_naviBar.Setup(m_scene, onNav);
	m_naviBar.SetNextFocusable(true, true);
	m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));

	uint32_t msgId = RCO_MSG_THANKS_ENJOY;
	const wchar_t *firstValue = NULL;
	const wchar_t *secondValue = NULL;

	if (m_mode == 2) {
		msgId = RCO_MSG_SUB_EMAIL_SENT;
		if (g_signupAuth != NULL)
			firstValue = g_signupAuth->m_login.m_loginId.c_str();
	} else if (m_mode == 3) {
		msgId = RCO_MSG_PW_EMAIL_SENT;
		if (g_signupAccount != NULL)
			firstValue = g_signupAccount->m_login.m_loginId.c_str();
	} else if (m_mode == 1) {
		msgId = RCO_MSG_THANKS_ENJOY;
		if (g_signupAccount != NULL)
			firstValue = g_signupAccount->m_onlineId.c_str();
	} else {
		if (g_signupAccountInfo != NULL) {
			firstValue = g_signupAccountInfo->m_credentials.m_onlineId.c_str();
			if (g_signupAccountInfo->m_needsEmailVerify) {
				msgId = RCO_MSG_THANKS_ENJOY_EMAIL;
				secondValue =
					g_signupAccountInfo->m_credentials.m_signInId.c_str();
			}
		}
	}

	wstring formatted = FormatPositionalMessage(
		SignupGetString(IDParam(msgId)), firstValue, secondValue);
	Widget *msgWidget = m_scene->FindChild(IDParam(RCO_MSG), 0);
	if (msgWidget != NULL)
		msgWidget->SetString(formatted);
	m_naviBar.FocusNext();
}

/* ---- CompleteAltScene (0x81005e74..0x81006da8) ---- */

CompleteAltScene::CompleteAltScene()
	: SignupPageScene(IDParam(RCO_PAGE_COMPLETE)),
	  m_title(),
	  m_naviBar()
{
}

CompleteAltScene::~CompleteAltScene() {}

void CompleteAltScene::OnPageOpen()
{
	m_title.InitWithTitleAndStyle(m_scene, IDParam(RCO_MSG_ACCOUNT_INFORMATION), 5);

	Callback1<int32_t> *onNav = new MemberCallback1<CompleteAltScene, int32_t>(
		this, &CompleteAltScene::OnNaviPressed);
	m_naviBar.Setup(m_scene, onNav);
	m_naviBar.SetNextFocusable(true, true);
	m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));

	Widget *msgWidget = m_scene->FindChild(IDParam(RCO_MSG), 0);
	if (msgWidget != NULL) {
		const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_ACCOUNT_INFO_UPDATED));
		msgWidget->SetString((msg != NULL) ? wstring(msg) : wstring());
	}
	m_naviBar.FocusNext();
}

void CompleteAltScene::OnNaviPressed(int32_t button, void *userData)
{
	(void)userData;
	if (button != 1) {
		SignupPageScene::OnNaviPressed(button, userData);
		return;
	}
	wstring emptyMsg;
	SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
	SignupCommerceSetEnv(0);
	Callback1<int32_t> *onDone = new MemberCallback1<CompleteAltScene, int32_t>(
		this, &CompleteAltScene::OnLoginDone);
	SignupTaskStart(new Commerce2LoginTask(onDone));
}

void CompleteAltScene::OnLoginDone(int32_t result, void *userData)
{
	(void)userData;
	if (result == SIGNUP_ERR_NEED_PW_LOGIN) {
		SignupCommerceSetEnv(1);
		Callback1<int32_t> *onDone = new MemberCallback1<CompleteAltScene, int32_t>(
			this, &CompleteAltScene::OnPasswordLoginDone);
		SignupTaskStart(new SignupCommerce2PasswordLoginTask(onDone));
		return;
	}
	if (result == SIGNUP_ERR_COMMERCE_SUB_REQUIRED) {
		SignupCommerceSetEnv(4);
		Callback1<int32_t> *onDone = new MemberCallback1<CompleteAltScene, int32_t>(
			this, &CompleteAltScene::OnSubProfileForResetDone);
		SignupTaskStart(new Commerce2GetSubProfileTask(onDone));
		return;
	}
	if (result < 0) {
		Callback0 *onClosed = new MemberCallback0<CompleteAltScene>(
			this, &CompleteAltScene::OnCompleteRetry);
		ShowSceneError(m_scene, result, IDParam(0U), onClosed);
		return;
	}
	Callback1<int32_t> *onDone = new MemberCallback1<CompleteAltScene, int32_t>(
		this, &CompleteAltScene::OnRegisterDone);
	StartRegisterAndPrefs(onDone);
}

void CompleteAltScene::OnPasswordLoginDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		SignupCommerceSetEnv(0);
		Callback0 *onClosed = new MemberCallback0<CompleteAltScene>(
			this, &CompleteAltScene::OnCompleteRetry);
		ShowSceneError(m_scene, result, IDParam(0U), onClosed);
		return;
	}
	Callback1<int32_t> *onDone = new MemberCallback1<CompleteAltScene, int32_t>(
		this, &CompleteAltScene::OnMasterLoginDone);
	SignupTaskStart(new Commerce2MasterLoginTask(onDone));
}

void CompleteAltScene::OnMasterLoginDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		Callback1<int32_t> *onLogout =
			new MemberCallback1<CompleteAltScene, int32_t, int32_t>(
				this, &CompleteAltScene::OnLogoutAfterError, result);
		SignupTaskStart(new SignupCommerce2LogoutTask(onLogout));
		return;
	}
	const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_BILLING_EXISTS));
	wstring text = (msg != NULL) ? wstring(msg) : wstring();
	Callback1<int32_t> *onClosed = new MemberCallback1<CompleteAltScene, int32_t>(
		this, &CompleteAltScene::OnCompleteBilling);
	SignupCommonDialogShow(0, text.c_str(), m_scene, onClosed);
}

void CompleteAltScene::OnSubProfileForResetDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0 && result != SIGNUP_ERR_COMMERCE_SUB_REQUIRED) {
		SignupCommerceSetEnv(0);
		Callback0 *onClosed = new MemberCallback0<CompleteAltScene>(
			this, &CompleteAltScene::OnCompleteRetry);
		ShowSceneError(m_scene, result, IDParam(0U), onClosed);
		return;
	}
	SignupEventSend(EVENT_PASSWORD_EXPIRED, string());
	const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_PASSWORD_EXPIRED));
	wstring text = (msg != NULL) ? wstring(msg) : wstring();
	Callback1<int32_t> *onClosed = new MemberCallback1<CompleteAltScene, int32_t>(
		this, &CompleteAltScene::OnCompleteReset);
	SignupCommonDialogShow(0, text.c_str(), m_scene, onClosed);
}

void CompleteAltScene::OnLogoutAfterError(int32_t unused, int32_t origError)
{
	(void)unused;
	SignupCommerceSetEnv(0);
	Callback0 *onClosed = new MemberCallback0<CompleteAltScene>(
		this, &CompleteAltScene::OnCompleteRetry);
	ShowSceneError(m_scene, origError, IDParam(0U), onClosed);
}

void CompleteAltScene::OnRegisterDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		Callback0 *onClosed = new MemberCallback0<CompleteAltScene>(
			this, &CompleteAltScene::OnCompleteRetry);
		ShowSceneError(m_scene, result, IDParam(0U), onClosed);
		return;
	}
	Callback1<int32_t> *onPrefs = new MemberCallback1<CompleteAltScene, int32_t>(
		this, &CompleteAltScene::OnPrefsDone);
	SignupTaskStart(new SignupPreferencesTask(onPrefs));
}

void CompleteAltScene::OnPrefsDone(int32_t unused, void *userData)
{
	(void)unused;
	(void)userData;
	SignupCommonDialogDismiss(-2);
	Complete(0);
}

void CompleteAltScene::OnCompleteRetry(void *userData)
{
	(void)userData;
	Complete(5);
}

void CompleteAltScene::OnCompleteBilling(int32_t unused, void *userData)
{
	(void)unused;
	(void)userData;
	Complete(6);
}

void CompleteAltScene::OnCompleteReset(int32_t unused, void *userData)
{
	(void)unused;
	(void)userData;
	Complete(7);
}

/* ---- Scene factories ---- */

SignupScene *CreateWelcomeScene()
{
	return new WelcomeScene();
}

SignupScene *CreateCountryScene()
{
	return new CountryScene();
}

SignupScene *CreateExistScene()
{
	return new ExistScene();
}
