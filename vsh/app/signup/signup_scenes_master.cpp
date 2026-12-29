/*
 * signup_scenes_master.cpp: MasterNewScene, MasterExistScene,
 * SubBillingInfoScene, SubLegalNoticeScene, SubScene, and SubVerifyScene
 * (0x81003bf0..0x8100596c, 0x8100861c..0x8100a234).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <framework.h>
#include <graphics/drawobj/text_obj.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/w_text.h>
#include "signup_account_models.h"
#include "signup_app.h"
#include "signup_commerce.h"
#include "signup_env.h"
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_ui_base.h"
#include "signup_ui_rows.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

#define RCO_PAGE_MASTER			0xEF4C8C59U
#define RCO_PAGE_SUB			0xB997B935U
#define RCO_PAGE_SUB1			0x6F3E43D7U
#define RCO_PAGE_SUB2			0x456101E6U
#define RCO_PAGE_SUB_VERIFY		0x70709133U

#define RCO_SIGNIN_ID_NAME		0x2B165F49U
#define RCO_SIGNIN_ID_BUTTON		0xCBCF33CBU
#define RCO_PW_BASE			0xF97164E4U
#define RCO_FRAME			0x39D88B57U
#define RCO_DESC			0xDEB80331U
#define RCO_DESC2			0x6D78FAC7U
#define RCO_SCROLL_BASE			0x514BC8E5U
#define RCO_TITLE			0x3C6DE1B7U
#define RCO_TOSUA_BUTTON		0xF285569FU
#define RCO_PP_BUTTON			0xA21757E1U
#define RCO_HINT_BUTTON			0xF5628FEFU
#define RCO_MASTER_GUIDE		0x72F48D85U
#define RCO_SUB_GUIDE1			0x864AEF40U
#define RCO_NOTICE2			0x0085FF48U

#define RCO_TEXT_STYLE_DESC		0xF68FCB8EU
#define RCO_TEMPLATE_SUB_INFO		0xA0C26C26U
#define RCO_TEMPLATE_HINT_SUB_ACCOUNT	0x745F121BU

#define RCO_MSG_MASTER_ACCOUNT		0x7DF3E8C9U
#define RCO_MSG_CREATE_SUB_ACCOUNT	0x497D8C1AU
#define RCO_MSG_SIGNIN_ID		0xC1C0718BU
#define RCO_MSG_SIGNIN_PLACEHOLDER	0xB459CB1FU
#define RCO_MSG_PASSWORD		0x46F815EBU
#define RCO_MSG_CANCEL			0xADCD9ADFU
#define RCO_MSG_OK			0x805BECA6U
#define RCO_MSG_SUB_BILLING_DESC	0x80F601A4U
#define RCO_MSG_SUB_LEGAL_DESC		0x955DB0B7U
#define RCO_MSG_SUB_ELIGIBLE_AGE	0x24EF2A85U
#define RCO_MSG_SUB_ELIGIBLE_AGE_ALT	0xBBD1DFD4U
#define RCO_MSG_SUB_NOT_ELIGIBLE	0x57022B47U
#define RCO_MSG_SUB_NOT_ELIGIBLE_ALT	0x30DE7716U
#define RCO_MSG_ACCOUNT_TYPES		0xE693A8B8U
#define RCO_MSG_MASTER_ACCOUNT_GUIDE	0x2348B857U
#define RCO_MSG_SUB_ACCOUNT_GUIDE_NUM	0x9D6A33EDU
#define RCO_MSG_SUB_ACCOUNT_GUIDE	0x497E1F89U
#define RCO_MSG_SUB_VERIFY_DESC		0x8F322688U
#define RCO_MSG_SUB_VERIFY_JP_NOTICE	0x128E2B03U

#define EVENT_SUB_ENTER_TYPE1		30301
#define EVENT_SUB_ENTER_TYPE2		30302
#define EVENT_MASTER_ENTER		30304
#define EVENT_SUB_BILLING_ENTER		30305
#define EVENT_SUB_LEGAL_ENTER		30306

#define COUNTRY_CODE_JP			0x0000706AU

#define SIGNUP_ERR_MASTER_INVALID	static_cast<int32_t>(0x80551051U)
#define SIGNUP_ERR_SUB_VERIFY_ALREADY	static_cast<int32_t>(0x80551056U)
#define SIGNUP_ERR_INTERNAL_AUTH_FAIL	static_cast<int32_t>(0x8100000DU)

static wstring FormatTextWithValue(const wchar_t *fmt, const wchar_t *value)
{
	wstring out;
	if (fmt == NULL)
		return out;
	const wchar_t *p = fmt;
	while (*p != L'\0') {
		if (p[0] == L'%' && p[1] == L'1') {
			if (value != NULL)
				out.append(value);
			p += 2;
		} else {
			out.append(p, 1);
			p++;
		}
	}
	return out;
}

static inline void ShowMasterError(Widget *root, int32_t errorCode, Callback0 *onClosed)
{
	SignupErrorInfo info;
	info.titleId = IDParam(0U);
	info.errorCode = errorCode;
	info.detailFlags = 0;
	SignupErrorDialogShow(&info, root, onClosed);
}

/* ---- MasterNewScene (0x81003bf0..0x81004aa8) ---- */

class MasterNewScene : public SignupPageScene {
public:
	MasterNewScene()
		: SignupPageScene(IDParam(RCO_PAGE_MASTER)),
		  m_title(),
		  m_naviBar(),
		  m_signInIdRow(),
		  m_passwordRow(),
		  m_auth(NULL),
		  m_regionType(g_signupRegion->m_regionType)
	{
	}

	virtual ~MasterNewScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_MASTER_ENTER, string());
		m_auth = g_signupAuth;

		m_title.Init(m_scene, IDParam(RCO_MSG_MASTER_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<MasterNewScene, int32_t>(
			this, &MasterNewScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true, false);
		m_naviBar.SetButtonEnabled(1, true, false);

		Widget *idLabel = m_scene->FindChild(IDParam(RCO_SIGNIN_ID_NAME), 0);
		Widget *idBtn = m_scene->FindChild(IDParam(RCO_SIGNIN_ID_BUTTON), 0);
		Callback1<const wchar_t *> *onIdChanged =
			new MemberCallback1<MasterNewScene, const wchar_t *>(
				this, &MasterNewScene::OnSignInIdChanged);
		m_signInIdRow.BindWidgets(idLabel, idBtn, IDParam(RCO_MSG_SIGNIN_ID),
					  IDParam(RCO_MSG_SIGNIN_ID), &m_auth->m_login.m_loginId,
					  onIdChanged);
		m_signInIdRow.m_button.SetGuideText(IDParam(RCO_MSG_SIGNIN_PLACEHOLDER));
		m_signInIdRow.Refresh(0);

		Widget *pwBase = m_scene->FindChild(IDParam(RCO_PW_BASE), 0);
		Callback1<const wchar_t *> *onPwChanged =
			new MemberCallback1<MasterNewScene, const wchar_t *>(
				this, &MasterNewScene::OnPasswordChanged);
		m_passwordRow.Setup(pwBase, IDParam(RCO_MSG_PASSWORD), IDParam(RCO_MSG_PASSWORD),
				    &m_auth->m_login.m_password, onPwChanged, false);
		m_passwordRow.Refresh(0);

		Widget *frame = m_scene->FindChild(IDParam(RCO_FRAME), 0);
		Widget *desc = m_scene->FindChild(IDParam(RCO_DESC), 0);
		if (desc != NULL && frame != NULL) {
			desc->AddEventListener(
				0x20100004,
				new MemberEventListener<MasterNewScene>(
					this, &MasterNewScene::OnDescShrinkFrame, frame),
				false);
		}

		UpdateNextButton();
	}

	void OnDescShrinkFrame(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *desc = static_cast<Widget *>(self);
		Widget *frame = static_cast<Widget *>(userData);
		desc->DeleteEventListener(0x20100004, listener);
		float h = desc->GetSize(0)->extract_y();
		math::v4 size = *frame->GetSize(0);
		size.set_y(size.extract_y() - h);
		frame->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	void UpdateNextButton()
	{
		bool ready = (m_auth->m_login.m_loginId.m_length != 0) &&
			     (m_auth->m_login.m_password.m_length != 0);
		m_naviBar.SetNextFocusable(ready, true);
	}

	void OnSignInIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_loginId.SetWide(text);
		m_signInIdRow.Refresh(0);
		UpdateNextButton();
	}

	void OnPasswordChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_password.SetWide(text);
		m_passwordRow.Refresh(0);
		UpdateNextButton();
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		Callback1<int32_t> *onDone = new MemberCallback1<MasterNewScene, int32_t>(
			this, &MasterNewScene::OnGetProfileDone);
		SignupTaskStart(new Commerce2GetProfileTask(onDone));
	}

	void OnGetProfileDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			if (result == SIGNUP_ERR_COMMERCE_LOGIN_FAILED)
				result = SIGNUP_ERR_INTERNAL_AUTH_FAIL;
			ShowMasterError(m_scene, result, NULL);
			return;
		}
		if (m_regionType == 2) {
			Callback1<int32_t> *onDone = new MemberCallback1<MasterNewScene, int32_t>(
				this, &MasterNewScene::OnGetBillingDone);
			SignupTaskStart(new Commerce2GetBillingTask(onDone));
			return;
		}
		if (g_signupRegion->m_hasBillingInfo) {
			Callback1<int32_t> *onDone = new MemberCallback1<MasterNewScene, int32_t>(
				this, &MasterNewScene::OnCheckSubBillingDone);
			SignupTaskStart(new Commerce2CheckSubBillingTask(onDone));
			return;
		}
		SignupCommonDialogDismiss(-2);
		Complete(5);
	}

	void OnGetBillingDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowMasterError(m_scene, result, NULL);
			return;
		}
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	void OnCheckSubBillingDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowMasterError(m_scene, result, NULL);
			return;
		}
		SignupCommonDialogDismiss(-2);
		Complete(5);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
	InputRow m_signInIdRow;
	InputRow m_passwordRow;
	SignupAuthModel *m_auth;
	int32_t m_regionType;
};

/* ---- MasterExistScene (0x81004aa8..0x8100596c) ---- */

class MasterExistScene : public SignupPageScene {
public:
	MasterExistScene()
		: SignupPageScene(IDParam(RCO_PAGE_MASTER)),
		  m_title(),
		  m_naviBar(),
		  m_signInIdRow(),
		  m_passwordRow(),
		  m_auth(NULL)
	{
	}

	virtual ~MasterExistScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_MASTER_ENTER, string());
		m_auth = g_signupAuth;

		m_title.Init(m_scene, IDParam(RCO_MSG_MASTER_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<MasterExistScene, int32_t>(
			this, &MasterExistScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true, false);

		Widget *idLabel = m_scene->FindChild(IDParam(RCO_SIGNIN_ID_NAME), 0);
		Widget *idBtn = m_scene->FindChild(IDParam(RCO_SIGNIN_ID_BUTTON), 0);
		Callback1<const wchar_t *> *onIdChanged =
			new MemberCallback1<MasterExistScene, const wchar_t *>(
				this, &MasterExistScene::OnSignInIdChanged);
		m_signInIdRow.BindWidgets(idLabel, idBtn, IDParam(RCO_MSG_SIGNIN_ID),
					  IDParam(RCO_MSG_SIGNIN_ID), &m_auth->m_login.m_loginId,
					  onIdChanged);
		m_signInIdRow.m_button.SetGuideText(IDParam(RCO_MSG_SIGNIN_PLACEHOLDER));
		m_signInIdRow.Refresh(0);

		Widget *pwBase = m_scene->FindChild(IDParam(RCO_PW_BASE), 0);
		Callback1<const wchar_t *> *onPwChanged =
			new MemberCallback1<MasterExistScene, const wchar_t *>(
				this, &MasterExistScene::OnPasswordChanged);
		m_passwordRow.Setup(pwBase, IDParam(RCO_MSG_PASSWORD), IDParam(RCO_MSG_PASSWORD),
				    &m_auth->m_login.m_password, onPwChanged, false);
		m_passwordRow.Refresh(0);

		Widget *frame = m_scene->FindChild(IDParam(RCO_FRAME), 0);
		Widget *desc = m_scene->FindChild(IDParam(RCO_DESC), 0);
		if (desc != NULL && frame != NULL) {
			desc->AddEventListener(
				0x20100004,
				new MemberEventListener<MasterExistScene>(
					this, &MasterExistScene::OnDescShrinkFrame, frame),
				false);
		}

		UpdateNextButton();
	}

	void OnDescShrinkFrame(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *desc = static_cast<Widget *>(self);
		Widget *frame = static_cast<Widget *>(userData);
		desc->DeleteEventListener(0x20100004, listener);
		float h = desc->GetSize(0)->extract_y();
		math::v4 size = *frame->GetSize(0);
		size.set_y(size.extract_y() - h);
		frame->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	void UpdateNextButton()
	{
		bool ready = (m_auth->m_login.m_loginId.m_length != 0) &&
			     (m_auth->m_login.m_password.m_length != 0);
		m_naviBar.SetNextFocusable(ready, true);
	}

	void OnSignInIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_loginId.SetWide(text);
		m_signInIdRow.Refresh(0);
		UpdateNextButton();
	}

	void OnPasswordChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_password.SetWide(text);
		m_passwordRow.Refresh(0);
		UpdateNextButton();
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		Callback1<int32_t> *onDone = new MemberCallback1<MasterExistScene, int32_t>(
			this, &MasterExistScene::OnGetProfileDone);
		SignupTaskStart(new Commerce2GetProfileTask(onDone));
	}

	void LogoutWithError(int32_t errorCode)
	{
		Callback1<int32_t> *onLogout =
			new MemberCallback1<MasterExistScene, int32_t>(
				this, &MasterExistScene::OnLogoutAfterError,
				reinterpret_cast<void *>(errorCode));
		SignupTaskStart(new SignupCommerce2LogoutTask(onLogout));
	}

	void OnGetProfileDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			if (result == SIGNUP_ERR_MASTER_INVALID ||
			    result == SIGNUP_ERR_COMMERCE_LOGIN_FAILED) {
				result = SIGNUP_ERR_INTERNAL_AUTH_FAIL;
			}
			ShowMasterError(m_scene, result, NULL);
			return;
		}
		Callback1<int32_t> *onDone = new MemberCallback1<MasterExistScene, int32_t>(
			this, &MasterExistScene::OnGetAddressDone);
		SignupTaskStart(new Commerce2GetAddressTask(onDone));
	}

	void OnGetAddressDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutWithError(result);
			return;
		}
		Callback1<int32_t> *onDone = new MemberCallback1<MasterExistScene, int32_t>(
			this, &MasterExistScene::OnGetOptInDone);
		SignupTaskStart(new Commerce2GetOptInTask(onDone));
	}

	void OnGetOptInDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutWithError(result);
			return;
		}
		SignupCommonDialogDismiss(-2);
		if (g_signupAccountInfo != NULL && g_signupAccountInfo->m_mode == 2)
			Complete(0);
		else
			Complete(5);
	}

	void OnLogoutAfterError(int32_t unused, void *userData)
	{
		(void)unused;
		int32_t origError = reinterpret_cast<int32_t>(userData);
		SignupCommerceSetEnv(0);
		Callback0 *onClosed = new MemberCallback0<MasterExistScene>(
			this, &MasterExistScene::OnReturnToLogin);
		ShowMasterError(NULL, origError, onClosed);
	}

	void OnReturnToLogin(void *userData)
	{
		(void)userData;
		Complete(2);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
	InputRow m_signInIdRow;
	InputRow m_passwordRow;
	SignupAuthModel *m_auth;
};

/* ---- SubBillingInfoScene (page_sub1, 0x8100861c..0x81008c74) ---- */

class SubBillingInfoScene : public SignupPageScene {
public:
	SubBillingInfoScene()
		: SignupPageScene(IDParam(RCO_PAGE_SUB1)),
		  m_title(),
		  m_naviBar(),
		  m_hasBillingInfo(g_signupRegion->m_hasBillingInfo)
	{
	}

	virtual ~SubBillingInfoScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_SUB_BILLING_ENTER, string());
		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubBillingInfoScene, int32_t>(
			this, &SubBillingInfoScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true, false);
		m_naviBar.SetButtonEnabled(1, true, false);

		if (m_hasBillingInfo) {
			Widget *scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
			Widget *extra = SignupCreateWidget(scrollBase, Text::TypeName(),
							   IDParam(0U),
							   IDParam(RCO_TEXT_STYLE_DESC));
			Widget *desc2 = m_scene->FindChild(IDParam(RCO_DESC2), 0);
			if (extra != NULL) {
				if (desc2 != NULL)
					extra->SetBehind(desc2);
				extra->SetAdjust(1, 2, 0);
				const wchar_t *msg =
					SignupGetString(IDParam(RCO_MSG_SUB_BILLING_DESC));
				extra->SetString((msg != NULL) ? wstring(msg) : wstring());
			}
		}
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		if (m_hasBillingInfo && (g_signupBilling == NULL || !g_signupBilling->m_useAddress)) {
			Complete(5);
			return;
		}
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		Callback1<int32_t> *onDone = new MemberCallback1<SubBillingInfoScene, int32_t>(
			this, &SubBillingInfoScene::OnConfirmDone);
		SignupTaskStart(new Commerce2ConfirmSubAccountTask(onDone));
	}

	void OnConfirmDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowMasterError(m_scene, result, NULL);
			return;
		}
		Callback1<int32_t> *onPrefs = new MemberCallback1<SubBillingInfoScene, int32_t>(
			this, &SubBillingInfoScene::OnPrefsDone);
		SignupTaskStart(new SignupPreferencesTask(onPrefs));
	}

	void OnPrefsDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
	bool m_hasBillingInfo;
};

/* ---- SubLegalNoticeScene (page_sub2, 0x81008c74..0x81009154) ---- */

class SubLegalNoticeScene : public SignupPageScene {
public:
	SubLegalNoticeScene()
		: SignupPageScene(IDParam(RCO_PAGE_SUB2)),
		  m_title(),
		  m_naviBar()
	{
	}

	virtual ~SubLegalNoticeScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_SUB_LEGAL_ENTER, string());
		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubLegalNoticeScene, int32_t>(
			this, &SubLegalNoticeScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true, false);
		m_naviBar.SetButtonEnabled(1, true, false);

		Widget *title = m_scene->FindChild(IDParam(RCO_TITLE), 0);
		if (title != NULL) {
			const wchar_t *loginId = (g_signupAuth != NULL)
				? g_signupAuth->m_login.m_loginId.c_str()
				: L"";
			wstring desc = FormatTextWithValue(
				SignupGetString(IDParam(RCO_MSG_SUB_LEGAL_DESC)), loginId);
			title->SetString(desc);
		}

		Widget *tosuaBtn = m_scene->FindChild(IDParam(RCO_TOSUA_BUTTON), 0);
		Widget *ppBtn = m_scene->FindChild(IDParam(RCO_PP_BUTTON), 0);

		if (Framework::Instance()->GetLocale() == 8) {
			if (tosuaBtn != NULL && tosuaBtn->GetDrawObj(1) != NULL) {
				static_cast<TextObj *>(tosuaBtn->GetDrawObj(1))->SetStyleAttribute(
					TextStyleAttribute_Point, 0, 0, 24.0f);
			}
			if (ppBtn != NULL && ppBtn->GetDrawObj(1) != NULL) {
				static_cast<TextObj *>(ppBtn->GetDrawObj(1))->SetStyleAttribute(
					TextStyleAttribute_Point, 0, 0, 24.0f);
			}
		}

		if (tosuaBtn != NULL) {
			tosuaBtn->AddEventListener(
				0x10000008,
				new MemberEventListener<SubLegalNoticeScene>(
					this, &SubLegalNoticeScene::OnTosuaPressed, NULL),
				false);
		}
		if (ppBtn != NULL) {
			ppBtn->AddEventListener(
				0x10000008,
				new MemberEventListener<SubLegalNoticeScene>(
					this, &SubLegalNoticeScene::OnPrivacyPressed, NULL),
				false);
		}
	}

	void OnTosuaPressed(EventListener *listener, int32_t type,
			    Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		Complete(5);
	}

	void OnPrivacyPressed(EventListener *listener, int32_t type,
			      Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		Complete(6);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
};

/* ---- SubScene (page_sub, 0x81009154..0x81009adc) ---- */

class SubScene : public SignupPageScene {
public:
	SubScene()
		: SignupPageScene(IDParam(RCO_PAGE_SUB)),
		  m_title(),
		  m_naviBar()
	{
	}

	virtual ~SubScene() {}

	virtual void OnPageOpen()
	{
		SignupRegionModel *region = g_signupRegion;
		int32_t regionType = region->m_regionType;
		SignupEventSend((regionType == 1) ? EVENT_SUB_ENTER_TYPE1 : EVENT_SUB_ENTER_TYPE2,
				string());

		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubScene, int32_t>(
			this, &SubScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true, false);

		wstring desc;
		int32_t policy = region->m_genderPolicy;
		if (policy >= 2 && policy <= 4) {
			wchar_t ageBuf[8];
			sce_paf_swprintf(ageBuf, 3, L"%d", region->m_ageThreshold1);
			uint32_t msgId = (regionType == 1)
				? RCO_MSG_SUB_ELIGIBLE_AGE_ALT
				: RCO_MSG_SUB_ELIGIBLE_AGE;
			desc = FormatTextWithValue(SignupGetString(IDParam(msgId)), ageBuf);
		} else {
			uint32_t msgId = (regionType == 1)
				? RCO_MSG_SUB_NOT_ELIGIBLE_ALT
				: RCO_MSG_SUB_NOT_ELIGIBLE;
			const wchar_t *msg = SignupGetString(IDParam(msgId));
			if (msg != NULL)
				desc = msg;
		}

		Widget *descWidget = m_scene->FindChild(IDParam(RCO_DESC), 0);
		if (descWidget != NULL)
			descWidget->SetString(desc);

		if (regionType == 1) {
			Widget *scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
			Plugin::TemplateOpenParam openParam;
			SignupTemplateOpen(scrollBase, IDParam(RCO_TEMPLATE_SUB_INFO), openParam);
		}

		Widget *hintBtn = m_scene->FindChild(IDParam(RCO_HINT_BUTTON), 0);
		if (hintBtn != NULL) {
			hintBtn->AddEventListener(
				0x10000008,
				new MemberEventListener<SubScene>(
					this, &SubScene::OnHintPressed, NULL),
				false);
		}
	}

	void OnHintPressed(EventListener *listener, int32_t type,
			   Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		SignupHintDialogOpen(IDParam(RCO_MSG_ACCOUNT_TYPES),
				     IDParam(RCO_TEMPLATE_HINT_SUB_ACCOUNT), m_scene, NULL);
		Widget *scrollBase = SignupHintDialogGetScrollBase();
		if (scrollBase == NULL)
			return;

		SignupRegionModel *region = g_signupRegion;
		wchar_t ageBuf[8];
		sce_paf_swprintf(ageBuf, 3, L"%d", region->m_ageThreshold2);

		Widget *masterGuide = scrollBase->FindChild(IDParam(RCO_MASTER_GUIDE), 0);
		if (masterGuide != NULL) {
			wstring text = FormatTextWithValue(
				SignupGetString(IDParam(RCO_MSG_MASTER_ACCOUNT_GUIDE)), ageBuf);
			masterGuide->SetString(text);
		}

		wstring subText;
		int32_t policy = region->m_genderPolicy;
		if (policy >= 2 && policy <= 4) {
			wchar_t subAgeBuf[8];
			sce_paf_swprintf(subAgeBuf, 3, L"%d", region->m_ageThreshold2 - 1);
			subText = FormatTextWithValue(
				SignupGetString(IDParam(RCO_MSG_SUB_ACCOUNT_GUIDE_NUM)),
				subAgeBuf);
		} else {
			const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_SUB_ACCOUNT_GUIDE));
			if (msg != NULL)
				subText = msg;
		}

		Widget *subGuide = scrollBase->FindChild(IDParam(RCO_SUB_GUIDE1), 0);
		if (subGuide != NULL)
			subGuide->SetString(subText);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
};

/* ---- SubVerifyScene (0x81009adc..0x8100a234) ---- */

class SubVerifyScene : public SignupPageScene {
public:
	SubVerifyScene()
		: SignupPageScene(IDParam(RCO_PAGE_SUB_VERIFY)),
		  m_title(),
		  m_naviBar()
	{
	}

	virtual ~SubVerifyScene() {}

	virtual void OnPageOpen()
	{
		m_title.Init(m_scene, IDParam(RCO_MSG_PASSWORD), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubVerifyScene, int32_t>(
			this, &SubVerifyScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true, false);
		m_naviBar.SetButtonEnabled(0, true, false);
		m_naviBar.SetBackLabel(IDParam(RCO_MSG_CANCEL));
		m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));

		const wchar_t *loginId = (g_signupAccount != NULL)
			? g_signupAccount->m_login.m_loginId.c_str()
			: L"";
		wstring desc = FormatTextWithValue(
			SignupGetString(IDParam(RCO_MSG_SUB_VERIFY_DESC)), loginId);
		Widget *descWidget = m_scene->FindChild(IDParam(RCO_DESC), 0);
		if (descWidget != NULL)
			descWidget->SetString(desc);

		uint32_t jp = COUNTRY_CODE_JP;
		if (g_signupRegion->m_country.EqualsCodeRaw(&jp)) {
			Widget *notice2 = m_scene->FindChild(IDParam(RCO_NOTICE2), 0);
			if (notice2 != NULL) {
				const wchar_t *msg =
					SignupGetString(IDParam(RCO_MSG_SUB_VERIFY_JP_NOTICE));
				notice2->SetString((msg != NULL) ? wstring(msg) : wstring());
			}
		}

		m_naviBar.FocusNext();
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 0 && button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		if (button == 1) {
			Callback1<int32_t> *onDone = new MemberCallback1<SubVerifyScene, int32_t>(
				this, &SubVerifyScene::OnSendResetMailDone);
			SignupTaskStart(new SignupCommerce2SendResetMailTask(onDone));
		} else {
			Callback1<int32_t> *onDone = new MemberCallback1<SubVerifyScene, int32_t>(
				this, &SubVerifyScene::OnLogoutDone);
			SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
		}
	}

	void OnSendResetMailDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result == SIGNUP_ERR_SUB_VERIFY_ALREADY || result >= 0) {
			SignupCommonDialogDismiss(-2);
			if (g_signupAccount != NULL)
				g_signupAccount->m_login.m_password.SetWide(NULL);
			Complete(0);
			return;
		}
		ShowMasterError(m_scene, result, NULL);
	}

	void OnLogoutDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		Complete(2);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
};

/* ---- Scene factories ---- */

SignupScene *CreateMasterNewScene()
{
	return new MasterNewScene();
}

SignupScene *CreateMasterExistScene()
{
	return new MasterExistScene();
}

SignupScene *CreateSubScene()
{
	return new SubScene();
}

SignupScene *CreateSubBillingInfoScene()
{
	return new SubBillingInfoScene();
}

SignupScene *CreateSubLegalNoticeScene()
{
	return new SubLegalNoticeScene();
}

SignupScene *CreateSubVerifyScene()
{
	return new SubVerifyScene();
}
