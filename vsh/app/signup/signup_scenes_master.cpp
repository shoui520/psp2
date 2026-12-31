/*
 * signup_scenes_master.cpp: MasterNewScene, MasterExistScene,
 * SubBillingInfoScene, SubLegalNoticeScene, SubScene, and SubVerifyScene
 * (0x81003bf0..0x8100596c, 0x8100861c..0x8100a234).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/math.h>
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
#include "msg_dialog_util.h"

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
#define RCO_MSG_PP			0xAF122628U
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
	SignupErrorInfo info(paf::IDParam(), errorCode, 0);
	SignupErrorDialogShow(&info, root, onClosed);
}

/* ---- MasterNewScene (0x81003bf0..0x81004aa8) ---- */

class MasterNewScene : public SignupPageScene {
public:
	MasterNewScene();

	virtual ~MasterNewScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_MASTER_ENTER, string((const char *)0, 0));
		m_auth = g_signupAuth;

		m_title.Init(m_scene, IDParam(RCO_MSG_MASTER_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<MasterNewScene, int32_t>(
			this, &MasterNewScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true);
		m_naviBar.SetButtonEnabled(1, true);

		m_hasFooterLink = 1;

		m_signInIdRow.BindWidgets(
			m_scene->FindChild(IDParam(RCO_SIGNIN_ID_NAME), 0),
			m_scene->FindChild(IDParam(RCO_SIGNIN_ID_BUTTON), 0),
			IDParam(RCO_MSG_SIGNIN_ID), &m_auth->m_login.m_loginId,
			new MemberCallback1<MasterNewScene, const wchar_t *>(
				this, &MasterNewScene::OnSignInIdChanged));
		m_signInIdRow.m_button.SetGuideText(IDParam(RCO_MSG_SIGNIN_PLACEHOLDER));
		m_signInIdRow.Refresh(0);

		m_passwordRow.Setup(
			m_scene->FindChild(IDParam(RCO_PW_BASE), 0),
			IDParam(RCO_MSG_PASSWORD), &m_auth->m_login.m_password,
			new MemberCallback1<MasterNewScene, const wchar_t *>(
				this, &MasterNewScene::OnPasswordChanged),
			false);
		m_passwordRow.Refresh(0);

		Widget *frame = m_scene->FindChild(IDParam(RCO_FRAME), 0);
		m_scene->FindChild(IDParam(RCO_DESC), 0)->AddEventListener(
			0x20100004,
			new MemberEventListener<MasterNewScene>(
				this, &MasterNewScene::OnDescShrinkFrame, frame),
			false);
		m_scene->FindChild(IDParam(RCO_MSG_PP), 0)->AddEventListener(
			0x20100004,
			new MemberEventListener<MasterNewScene>(
				this, &MasterNewScene::OnMsgPpShrinkFrame, frame),
			false);

		UpdateNextButton(false);
		m_scene->FindChild(IDParam(RCO_SIGNIN_ID_BUTTON), 0)->SetFocus(NULL);
	}

	void OnDescShrinkFrame(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *desc = static_cast<Widget *>(self);
		Widget *frame = static_cast<Widget *>(userData);
		desc->DeleteEventListener(0x20100004, listener);
		float h = sce_paf_floorf(desc->GetSize(0)->extract_y());
		math::v4 size = *frame->GetSize(0);
		size.set_y(size.extract_y() - h);
		frame->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	void OnMsgPpShrinkFrame(EventListener *listener, int32_t type,
				Handler *self, Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *msgPp = static_cast<Widget *>(self);
		Widget *frame = static_cast<Widget *>(userData);
		msgPp->DeleteEventListener(0x20100004, listener);
		float h = sce_paf_floorf(msgPp->GetSize(0)->extract_y());
		math::v4 pos = frame->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() + h);
		frame->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		math::v4 size = *frame->GetSize(0);
		size.set_y(size.extract_y() - h);
		frame->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	void UpdateNextButton(bool immediate)
	{
		bool ready = (m_auth->m_login.m_loginId.m_length != 0) &&
			     (m_auth->m_login.m_password.m_length != 0);
		m_naviBar.SetNextFocusable(ready, immediate);
	}

	void OnSignInIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_loginId.SetWide(text);
		m_signInIdRow.Refresh(0);
		UpdateNextButton(true);
	}

	void OnPasswordChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_password.SetWide(text);
		m_passwordRow.Refresh(0);
		UpdateNextButton(true);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<MasterNewScene>(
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
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<MasterNewScene>(
				this, &MasterNewScene::OnGetBillingDone);
			SignupTaskStart(new Commerce2GetBillingTask(onDone));
			return;
		}
		if (g_signupRegion->m_hasBillingInfo) {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<MasterNewScene>(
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
MasterNewScene::MasterNewScene()
	: SignupPageScene(IDParam(RCO_PAGE_MASTER)),
	  m_title(),
	  m_naviBar(),
	  m_signInIdRow(),
	  m_passwordRow(),
	  m_auth(NULL),
	  m_regionType(g_signupRegion->m_genderPolicy)
{
}


/* ---- MasterExistScene (0x81004aa8..0x8100596c) ---- */

class MasterExistScene : public SignupPageScene {
public:
	MasterExistScene();

	virtual ~MasterExistScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_MASTER_ENTER, string((const char *)0, 0));
		m_auth = g_signupAuth;

		m_title.Init(m_scene, IDParam(RCO_MSG_MASTER_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<MasterExistScene, int32_t>(
			this, &MasterExistScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true);

		m_hasFooterLink = 1;

		m_signInIdRow.BindWidgets(
			m_scene->FindChild(IDParam(RCO_SIGNIN_ID_NAME), 0),
			m_scene->FindChild(IDParam(RCO_SIGNIN_ID_BUTTON), 0),
			IDParam(RCO_MSG_SIGNIN_ID), &m_auth->m_login.m_loginId,
			new MemberCallback1<MasterExistScene, const wchar_t *>(
				this, &MasterExistScene::OnSignInIdChanged));
		m_signInIdRow.m_button.SetGuideText(IDParam(RCO_MSG_SIGNIN_PLACEHOLDER));
		m_signInIdRow.Refresh(0);

		m_passwordRow.Setup(
			m_scene->FindChild(IDParam(RCO_PW_BASE), 0),
			IDParam(RCO_MSG_PASSWORD), &m_auth->m_login.m_password,
			new MemberCallback1<MasterExistScene, const wchar_t *>(
				this, &MasterExistScene::OnPasswordChanged),
			false);
		m_passwordRow.Refresh(0);

		Widget *frame = m_scene->FindChild(IDParam(RCO_FRAME), 0);
		m_scene->FindChild(IDParam(RCO_DESC), 0)->AddEventListener(
			0x20100004,
			new MemberEventListener<MasterExistScene>(
				this, &MasterExistScene::OnDescShrinkFrame, frame),
			false);
		m_scene->FindChild(IDParam(RCO_MSG_PP), 0)->AddEventListener(
			0x20100004,
			new MemberEventListener<MasterExistScene>(
				this, &MasterExistScene::OnMsgPpShrinkFrame, frame),
			false);

		UpdateNextButton(false);
		m_scene->FindChild(IDParam(RCO_SIGNIN_ID_BUTTON), 0)->SetFocus(NULL);
	}

	void OnDescShrinkFrame(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *desc = static_cast<Widget *>(self);
		Widget *frame = static_cast<Widget *>(userData);
		desc->DeleteEventListener(0x20100004, listener);
		float h = sce_paf_floorf(desc->GetSize(0)->extract_y());
		math::v4 size = *frame->GetSize(0);
		size.set_y(size.extract_y() - h);
		frame->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	void OnMsgPpShrinkFrame(EventListener *listener, int32_t type,
				Handler *self, Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *msgPp = static_cast<Widget *>(self);
		Widget *frame = static_cast<Widget *>(userData);
		msgPp->DeleteEventListener(0x20100004, listener);
		float h = sce_paf_floorf(msgPp->GetSize(0)->extract_y());
		math::v4 pos = frame->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() + h);
		frame->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		math::v4 size = *frame->GetSize(0);
		size.set_y(size.extract_y() - h);
		frame->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	void UpdateNextButton(bool immediate)
	{
		bool ready = (m_auth->m_login.m_loginId.m_length != 0) &&
			     (m_auth->m_login.m_password.m_length != 0);
		m_naviBar.SetNextFocusable(ready, immediate);
	}

	void OnSignInIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_loginId.SetWide(text);
		m_signInIdRow.Refresh(0);
		UpdateNextButton(true);
	}

	void OnPasswordChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_auth->m_login.m_password.SetWide(text);
		m_passwordRow.Refresh(0);
		UpdateNextButton(true);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<MasterExistScene>(
			this, &MasterExistScene::OnGetProfileDone);
		SignupTaskStart(new Commerce2GetProfileTask(onDone));
	}

	void LogoutWithError(int32_t errorCode)
	{
		Callback1<int32_t> *onLogout =
			new SignupSceneTaskCallback<MasterExistScene>(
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
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<MasterExistScene>(
			this, &MasterExistScene::OnGetNameInfoDone);
		SignupTaskStart(new Commerce2GetNameInfoTask(onDone));
	}

	void OnGetNameInfoDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutWithError(result);
			return;
		}
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<MasterExistScene>(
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
		SignupCommonDialogDismiss(-2);
		if (g_signupAccountInfo->m_mode == 2)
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
MasterExistScene::MasterExistScene()
	: SignupPageScene(IDParam(RCO_PAGE_MASTER)),
	  m_title(),
	  m_naviBar(),
	  m_signInIdRow(),
	  m_passwordRow(),
	  m_auth(NULL)
{
}


/* ---- SubBillingInfoScene (page_sub1, 0x8100861c..0x81008c74) ---- */

class SubBillingInfoScene : public SignupPageScene {
public:
	SubBillingInfoScene();

	virtual ~SubBillingInfoScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_SUB_BILLING_ENTER, string((const char *)0, 0));
		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubBillingInfoScene, int32_t>(
			this, &SubBillingInfoScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true);
		m_naviBar.SetButtonEnabled(1, true);

		m_hasFooterLink = 1;

		if (m_hasBillingInfo) {
			Widget *extra = SignupCreateWidget(
				m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0),
				Text::TypeName(), IDParam(0U),
				IDParam(RCO_TEXT_STYLE_DESC));
			extra->SetBehind(m_scene->FindChild(IDParam(RCO_DESC2), 0));
			extra->SetAdjust(1, 2, 0);
			extra->SetString(wstring(SignupGetString(
				IDParam(RCO_MSG_SUB_BILLING_DESC))));
		}
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		if (m_hasBillingInfo && !g_signupBilling->m_useAddress) {
			Complete(5);
			return;
		}
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<SubBillingInfoScene>(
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
		Callback1<int32_t> *onPrefs = new SignupSceneTaskCallback<SubBillingInfoScene>(
			this, &SubBillingInfoScene::OnPrefsDone);
		SignupTaskStart(new SignupCommerce2TermTask(onPrefs));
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
SubBillingInfoScene::SubBillingInfoScene()
	: SignupPageScene(IDParam(RCO_PAGE_SUB1)),
	  m_title(),
	  m_naviBar(),
	  m_hasBillingInfo(g_signupRegion->m_hasBillingInfo)
{
}


/* ---- SubLegalNoticeScene (page_sub2, 0x81008c74..0x81009154) ---- */

class SubLegalNoticeScene : public SignupPageScene {
public:
	SubLegalNoticeScene();

	virtual ~SubLegalNoticeScene() {}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_SUB_LEGAL_ENTER, string((const char *)0, 0));
		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubLegalNoticeScene, int32_t>(
			this, &SubLegalNoticeScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true);
		m_naviBar.SetButtonEnabled(1, true);

		m_scene->FindChild(IDParam(RCO_TITLE), 0)->SetString(
			MsgDialogFormat(SignupGetString(IDParam(RCO_MSG_SUB_LEGAL_DESC)),
					g_signupAuth->m_login.m_loginId.c_str()));

		Widget *tosuaBtn = m_scene->FindChild(IDParam(RCO_TOSUA_BUTTON), 0);
		Widget *ppBtn = m_scene->FindChild(IDParam(RCO_PP_BUTTON), 0);

		if (Framework::Instance()->GetLocale() == 8) {
			static_cast<TextObj *>(tosuaBtn->GetDrawObj(1))->SetStyleAttribute(
				TextStyleAttribute_Point, 0, 0, 24.0f);
			static_cast<TextObj *>(ppBtn->GetDrawObj(1))->SetStyleAttribute(
				TextStyleAttribute_Point, 0, 0, 24.0f);
		}

		tosuaBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<SubLegalNoticeScene>(
				this, &SubLegalNoticeScene::OnTosuaPressed, NULL),
			false);
		ppBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<SubLegalNoticeScene>(
				this, &SubLegalNoticeScene::OnPrivacyPressed, NULL),
			false);

		tosuaBtn->m_focus_in_group = false;
		ppBtn->m_focus_in_group = false;
	}

	void OnTosuaPressed(EventListener *listener, int32_t type,
			    Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)e;
		(void)userData;
		OnSaveScrollFocus(static_cast<Widget *>(self), true);
		Complete(5);
	}

	void OnPrivacyPressed(EventListener *listener, int32_t type,
			      Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)e;
		(void)userData;
		OnSaveScrollFocus(static_cast<Widget *>(self), true);
		Complete(6);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
};
SubLegalNoticeScene::SubLegalNoticeScene()
	: SignupPageScene(IDParam(RCO_PAGE_SUB2)),
	  m_title(),
	  m_naviBar()
{
}


/* ---- SubScene (page_sub, 0x81009154..0x81009adc) ---- */

class SubScene : public SignupPageScene {
public:
	SubScene();

	virtual ~SubScene() {}

	virtual void OnPageOpen()
	{
		SignupRegionModel *region = g_signupRegion;
		int32_t regionType = region->m_genderPolicy;
		if (regionType == 1)
			SignupEventSend(EVENT_SUB_ENTER_TYPE1, string((const char *)0, 0));
		else
			SignupEventSend(EVENT_SUB_ENTER_TYPE2, string((const char *)0, 0));

		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubScene, int32_t>(
			this, &SubScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true);
		m_hasFooterLink = 1;

		wstring desc;
		int32_t policy = region->m_regionType;
		switch (policy) {
		case 4:
		case 3:
		case 2: {
			wchar_t ageBuf[3];
			sce_paf_swprintf(ageBuf, 3, L"%d", region->m_ageThreshold1);
			uint32_t msgId = (regionType == 1)
				? RCO_MSG_SUB_ELIGIBLE_AGE_ALT
				: RCO_MSG_SUB_ELIGIBLE_AGE;
			desc = MsgDialogFormat(SignupGetString(IDParam(msgId)), ageBuf);
			break;
		}
		default: {
			uint32_t msgId = (regionType == 1)
				? RCO_MSG_SUB_NOT_ELIGIBLE_ALT
				: RCO_MSG_SUB_NOT_ELIGIBLE;
			desc = SignupGetString(IDParam(msgId));
			break;
		}
		}

		m_scene->FindChild(IDParam(RCO_DESC), 0)->SetString(desc);

		if (regionType == 1) {
			Widget *scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
			SignupTemplateOpen(scrollBase, IDParam(RCO_TEMPLATE_SUB_INFO),
					   Plugin::TemplateOpenParam());
		}

		m_scene->FindChild(IDParam(RCO_HINT_BUTTON), 0)->AddEventListener(
			0x10000008,
			new MemberEventListener<SubScene>(
				this, &SubScene::OnHintPressed, NULL),
			false);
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
		wchar_t ageBuf[3];
		sce_paf_swprintf(ageBuf, 3, L"%d", region->m_ageThreshold2);

		scrollBase->FindChild(IDParam(RCO_MASTER_GUIDE), 0)->SetString(
			MsgDialogFormat(
				SignupGetString(IDParam(RCO_MSG_MASTER_ACCOUNT_GUIDE)),
				ageBuf));

		wstring subText;
		int32_t policy = region->m_regionType;
		switch (policy) {
		case 4:
		case 3:
		case 2: {
			sce_paf_swprintf(ageBuf, 3, L"%d", region->m_ageThreshold2 - 1);
			IDParam guideNumId(RCO_MSG_SUB_ACCOUNT_GUIDE_NUM);
			subText = MsgDialogFormat(SignupGetString(guideNumId), ageBuf);
			break;
		}
		default:
			subText = SignupGetString(IDParam(RCO_MSG_SUB_ACCOUNT_GUIDE));
			break;
		}
		scrollBase->FindChild(IDParam(RCO_SUB_GUIDE1), 0)->SetString(subText);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
};
SubScene::SubScene()
	: SignupPageScene(IDParam(RCO_PAGE_SUB)),
	  m_title(),
	  m_naviBar()
{
}


/* ---- SubVerifyScene (0x81009adc..0x8100a234) ---- */

class SubVerifyScene : public SignupPageScene {
public:
	SubVerifyScene();

	virtual ~SubVerifyScene() {}

	virtual void OnPageOpen()
	{
		m_title.Init(m_scene, IDParam(RCO_MSG_PASSWORD), false);

		Callback1<int32_t> *onNav = new MemberCallback1<SubVerifyScene, int32_t>(
			this, &SubVerifyScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true);
		m_naviBar.SetButtonEnabled(0, true);
		m_naviBar.SetBackLabel(IDParam(RCO_MSG_CANCEL));
		m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));

		wstring desc = MsgDialogFormat(
			SignupGetString(IDParam(RCO_MSG_SUB_VERIFY_DESC)),
			g_signupAccount->m_login.m_loginId.c_str());
		m_scene->FindChild(IDParam(RCO_DESC), 0)->SetString(desc);

		uint32_t jp = COUNTRY_CODE_JP;
		if (g_signupRegion->m_country.EqualsCodeRaw(&jp)) {
			m_scene->FindChild(IDParam(RCO_NOTICE2), 0)->SetString(
				wstring(SignupGetString(
					IDParam(RCO_MSG_SUB_VERIFY_JP_NOTICE))));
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
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		if (button == 1) {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<SubVerifyScene>(
				this, &SubVerifyScene::OnSendResetMailDone);
			SignupTaskStart(new SignupCommerce2SendResetMailTask(onDone));
		} else {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<SubVerifyScene>(
				this, &SubVerifyScene::OnLogoutDone);
			SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
		}
	}

	void OnSendResetMailDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result == SIGNUP_ERR_SUB_VERIFY_ALREADY || result >= 0) {
			SignupCommonDialogDismiss(-2);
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
SubVerifyScene::SubVerifyScene()
	: SignupPageScene(IDParam(RCO_PAGE_SUB_VERIFY)),
	  m_title(),
	  m_naviBar()
{
}


/* ---- Scene factories ---- */
