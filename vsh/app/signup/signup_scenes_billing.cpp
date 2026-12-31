/*
 * signup_scenes_billing.cpp: BillingScene and VerifyBillingScene
 * (0x8100e0a8..0x8100f0a8, 0x81018510..0x810192c4).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_scroll_view_base.h>
#include "signup_account_models.h"
#include "signup_app.h"
#include "signup_commerce.h"
#include "signup_env.h"
#include "signup_extra_rows.h"
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_ui_base.h"
#include "signup_ui_rows.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

#define RCO_PAGE_BILLING		0x804CC274U
#define RCO_PAGE_VERIFY_BILLING		0xDFBD1004U

#define RCO_FRAME_CC			0xEA1F5934U
#define RCO_FRAME_ADDRESS		0x86FE4C6AU
#define RCO_FRAME_SAVE			0x5D60A2B1U
#define RCO_TEMPLATE_FRAME_DESC		0x4552A5CEU
#define RCO_FRAME_DESC			0xE353E2DCU
#define RCO_SCROLL_BASE			0x514BC8E5U
#define RCO_CC_ITEM_METHOD_BASE		0x00363C40U
#define RCO_CC_ITEM_EXPIRE_BASE		0xE85C8F73U
#define RCO_SKIP_CARD_BUTTON		0xADB14F74U

#define RCO_MSG_CREATE_SUB_ACCOUNT	0x497D8C1AU
#define RCO_MSG_BILLING_INFO		0xBDC7DE0BU
#define RCO_MSG_SAVE_BILLING		0x72A6A239U
#define RCO_MSG_OK			0x805BECA6U
#define RCO_MSG_NO_CREDIT_CARD_CONFIRM	0xC0EFD95DU

#define EVENT_BILLING_ENTER		30307
#define EVENT_VERIFY_BILLING_ENTER	31802
#define EVENT_VERIFY_BILLING_SKIP	31803

SignupScrollHistory::SignupScrollHistory()
{
}

SignupScrollHistory::~SignupScrollHistory()
{
}

SignupScrollHistory g_signupScrollHistory;

static inline void ShowBillingError(Widget *root, int32_t errorCode, Callback0 *onClosed)
{
	SignupErrorInfo info(paf::IDParam(), errorCode, 0);
	SignupErrorDialogShow(&info, root, onClosed);
}



/* ---- BillingScene (0x8100e0a8..0x8100f0a8) ---- */

class BillingScene : public SignupPageScene {
public:
	BillingScene();

	virtual ~BillingScene() {}

	virtual void Finish()
	{
		m_cardRow.ClearImages();
		SignupPageScene::Finish();
	}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_BILLING_ENTER, string((const char *)0, 0));
		m_billing = g_signupBilling;

		m_title.Init(m_scene, IDParam(RCO_MSG_CREATE_SUB_ACCOUNT), false);

		Callback1<int32_t> *onNav = new MemberCallback1<BillingScene, int32_t>(
			this, &BillingScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true);
		m_naviBar.SetButtonEnabled(1, true);

		m_footerLinkOffset = -12.0f;
		m_hasFooterLink = 1;

		m_cardRow.Setup(
			m_scene->FindChild(IDParam(RCO_FRAME_CC), 0),
			&m_billing->m_card,
			new MemberCallback2<BillingScene, int32_t, int32_t>(
				this, &BillingScene::OnCardTypeChanged),
			new SignupCardTextCallback<BillingScene>(
				this, &BillingScene::OnCardTextChanged),
			new MemberCallback2<BillingScene, int32_t, CardDateField *>(
				this, &BillingScene::OnCardDateChanged),
			false);

		m_addressRow.Setup(
			m_scene->FindChild(IDParam(RCO_FRAME_ADDRESS), 0),
			&m_billing->m_address,
			new SignupAddressTextCallback<BillingScene>(
				this, &BillingScene::OnAddressTextChanged),
			new SignupAddressListCallback<BillingScene>(
				this, &BillingScene::OnAddressListChanged),
			new SignupAddressLookupCallback<BillingScene>(
				this, &BillingScene::OnPostalLookupPressed),
			false);

		Widget *saveFrame = m_scene->FindChild(IDParam(RCO_FRAME_SAVE), 0);
		m_saveRow.Setup(saveFrame, IDParam(RCO_MSG_SAVE_BILLING),
				&m_billing->m_saveFlag,
				new MemberCallback1<BillingScene, bool>(
					this, &BillingScene::OnSaveChanged),
				true);
		m_saveRow.Refresh();

		const wchar_t *subtitle = g_signupRegion->m_subtitle.c_str();
		if (subtitle[0] != 0) {
			int32_t result = SignupTemplateOpen(
				saveFrame, IDParam(RCO_TEMPLATE_FRAME_DESC),
				Plugin::TemplateOpenParam());
			if (result >= 0) {
				Widget *descWidget =
					saveFrame->FindChild(IDParam(RCO_FRAME_DESC), 0);
				if (descWidget != NULL)
					descWidget->SetString(wstring(subtitle));
			}
		}

		UpdateNextEnabled(false);

		if (g_signupScrollHistory.m_entries.empty()) {
			m_scene->FindChild(IDParam(RCO_CC_ITEM_METHOD_BASE), 0)
				->GetChild(1)->SetFocus(NULL);
		}
	}

	void UpdateNextEnabled(bool immediate)
	{
		bool valid = (m_billing->m_card.m_status != 2) &&
			     (m_billing->m_address.m_status != 2);
		m_naviBar.SetNextFocusable(valid, immediate);
	}

	void OnCardTypeChanged(int32_t fieldIndex, int32_t index, void *userData)
	{
		(void)userData;
		m_billing->m_card.SetCardType(fieldIndex, index);
		m_cardRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnCardTextChanged(int32_t fieldIndex, const wchar_t *text, void *userData)
	{
		(void)userData;
		m_billing->m_card.SetTextField(fieldIndex, text);
		m_cardRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnCardDateChanged(int32_t fieldIndex, CardDateField *date, void *userData)
	{
		(void)userData;
		m_billing->m_card.SetDateField(fieldIndex, *date);
		m_cardRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnAddressTextChanged(int32_t fieldIndex, const wchar_t *text, void *userData)
	{
		(void)userData;
		m_billing->m_address.SetTextWide(fieldIndex, text);
		m_addressRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnAddressListChanged(int32_t fieldIndex, int32_t index, void *userData)
	{
		(void)userData;
		m_billing->m_address.SetListSelectionByIndex(fieldIndex, index);
		m_addressRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnPostalLookupPressed(void *userData)
	{
		(void)userData;
		AddressFieldBase *field = m_billing->m_address.GetField(5);
		if (field->IsEmpty())
			return;
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<BillingScene>(
			this, &BillingScene::OnPostalLookupDone);
		SignupTaskStart(new Commerce2PostalLookupTask(onDone));
	}

	void OnPostalLookupDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		SignupPlayCommonSE(2, 1.0f);
		m_addressRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnSaveChanged(bool checked, void *userData)
	{
		(void)userData;
		m_billing->m_saveFlag.m_enabled = checked;
		UpdateNextEnabled(true);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button == 1) {
			SignupCommonDialogShow(1, NULL, m_scene, NULL);
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<BillingScene>(
				this, &BillingScene::OnSetBillingDone);
			SignupTaskStart(new Commerce2SetBillingTask(onDone));
		} else {
			SignupPageScene::OnNaviPressed(button, userData);
		}
	}

	void OnSetBillingDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			Callback0 *onClosed = new MemberCallback0<BillingScene>(
				this, &BillingScene::OnErrorClosed);
			ShowBillingError(m_scene, result, onClosed);
			return;
		}
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<BillingScene>(
			this, &BillingScene::OnConfirmSubAccountDone);
		SignupTaskStart(new Commerce2ConfirmSubAccountTask(onDone));
	}

	void OnConfirmSubAccountDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			Callback0 *onClosed = new MemberCallback0<BillingScene>(
				this, &BillingScene::OnErrorClosed);
			ShowBillingError(m_scene, result, onClosed);
			return;
		}
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<BillingScene>(
			this, &BillingScene::OnTermDone);
		SignupTaskStart(new SignupCommerce2TermTask(onDone));
	}

	void OnTermDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	void OnErrorClosed(void *userData)
	{
		(void)userData;
		m_cardRow.Refresh();
		m_addressRow.Refresh();

		Widget *target = NULL;
		if (m_billing->m_card.m_error < 0)
			target = m_cardRow.m_container;
		else if (m_billing->m_address.m_error < 0)
			target = m_addressRow.m_container;
		if (target == NULL || m_scrollView == NULL)
			return;
		Widget *scrollBase = m_scrollView->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if (scrollBase == NULL)
			return;

		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 center = target->GetPosCenter(0, scrollBase, zero);
		const math::v4 *rowSize = target->GetSize(0);
		const math::v4 *viewSize = m_scrollView->GetSize(0);
		const math::v4 *baseSize = scrollBase->GetSize(0);

		float targetY = center.extract_y() + (rowSize->extract_y() * 0.5f);
		float upper = (viewSize->extract_y() * 0.5f) - baseSize->extract_y();
		if (upper > targetY)
			targetY = upper;
		float lower = viewSize->extract_y() * -0.5f;
		if (lower > targetY)
			lower = targetY;

		Timer *timer = new Timer(200.0f);
		m_scrollView->SetViewFocus(math::v2(0.0f, lower), timer, true, true);
	}

	SignupTitleView m_title;
	CreditCardRow m_cardRow;
	AddressRow m_addressRow;
	CheckRow m_saveRow;
	NaviBar m_naviBar;
	BillingInfoModel *m_billing;
};
BillingScene::BillingScene()
	: SignupPageScene(IDParam(RCO_PAGE_BILLING)),
	  m_billing(NULL)
{
}


/* ---- VerifyBillingScene (0x81018510..0x810192c4) ---- */

class VerifyBillingScene : public SignupPageScene {
public:
	VerifyBillingScene();

	virtual ~VerifyBillingScene() {}

	virtual void Finish()
	{
		m_cardDetailRow.ClearImages();
		SignupPageScene::Finish();
	}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_VERIFY_BILLING_ENTER, string((const char *)0, 0));
		m_account = g_signupAccount;

		m_title.Init(m_scene, IDParam(RCO_MSG_BILLING_INFO), false);

		Callback1<int32_t> *onNav = new SignupNavBarCallback<VerifyBillingScene>(
			this, &VerifyBillingScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true);
		m_naviBar.SetButtonEnabled(1, true);
		m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));

		m_footerLinkOffset = -12.0f;
		m_hasFooterLink = 1;

		m_cardDetailRow.SetupReadOnly(
			m_scene->FindChild(IDParam(RCO_FRAME_CC), 0),
			&m_account->m_card,
			new SignupCardTextCallback<VerifyBillingScene>(
				this, &VerifyBillingScene::OnCardTextChanged),
			new MemberCallback2<VerifyBillingScene, int32_t, CardDateField *>(
				this, &VerifyBillingScene::OnCardDateChanged),
			false);

		m_scene->FindChild(IDParam(RCO_SKIP_CARD_BUTTON), 0)->AddEventListener(
			0x10000008,
			new MemberEventListener<VerifyBillingScene>(
				this, &VerifyBillingScene::OnSkipCardPressed, NULL),
			false);

		m_naviBar.SetNextFocusable(m_account->HasCardStatus(), false);

		if (g_signupScrollHistory.m_entries.empty()) {
			m_scene->FindChild(IDParam(RCO_CC_ITEM_EXPIRE_BASE), 0)
				->GetChild(1)->SetFocus(NULL);
		}
	}

	void OnCardTextChanged(int32_t fieldIndex, const wchar_t *text, void *userData)
	{
		(void)userData;
		m_account->m_card.SetTextField(fieldIndex, text);
		m_cardDetailRow.Refresh();
		m_naviBar.SetNextFocusable(m_account->HasCardStatus(), true);
	}

	void OnCardDateChanged(int32_t fieldIndex, CardDateField *date, void *userData)
	{
		(void)userData;
		m_account->m_card.SetDateField(fieldIndex, *date);
		m_cardDetailRow.Refresh();
		m_naviBar.SetNextFocusable(m_account->HasCardStatus(), true);
	}

	void OnSkipCardPressed(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;

		IDParam title(RCO_MSG_NO_CREDIT_CARD_CONFIRM);
		const wchar_t *msg = SignupGetString(title);
		wstring text = wstring(msg);
		Callback1<int32_t> *onConfirm =
			new MemberCallback1<VerifyBillingScene, int32_t>(
				this, &VerifyBillingScene::OnSkipConfirm);
		SignupCommonDialogShow(5, text, m_scene, onConfirm);
	}

	void OnSkipConfirm(int32_t choice, void *userData)
	{
		(void)userData;
		const char *param = (choice == 0) ? "&choice=y" : "&choice=n";
		SignupEventSend(EVENT_VERIFY_BILLING_SKIP, string(param));
		if (choice == 0) {
			SignupCommonDialogShow(1, NULL, m_scene, NULL);
			Callback1<int32_t> *onDone =
				new SignupSceneTaskCallback<VerifyBillingScene>(
					this, &VerifyBillingScene::OnVerifySubBillingDone);
			SignupTaskStart(new Commerce2VerifySubBillingTask(onDone));
		}
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button == 1 || button == 0) {
			SignupCommonDialogShow(1, NULL, m_scene, NULL);
			if (button == 1) {
				Callback1<int32_t> *onDone =
					new SignupSceneTaskCallback<VerifyBillingScene>(
						this, &VerifyBillingScene::OnSubAccountRegisterDone);
				SignupTaskStart(new Commerce2SubAccountRegisterTask(onDone));
			} else {
				Callback1<int32_t> *onDone =
					new SignupSceneTaskCallback<VerifyBillingScene>(
						this, &VerifyBillingScene::OnLogoutDone,
						reinterpret_cast<void *>(2));
				SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
			}
		} else {
			SignupPageScene::OnNaviPressed(button, userData);
		}
	}

	void OnSubAccountRegisterDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			StartRegisterAccount();
		} else {
			ShowBillingError(m_scene, result, NULL);
		}
	}

	void OnVerifySubBillingDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			StartRegisterAccount();
		} else {
			ShowBillingError(m_scene, result, NULL);
		}
	}

	void StartRegisterAccount()
	{
		string loginId;
		string password;
		string onlineId;
		m_account->m_login.m_loginId.ToUtf8(&loginId);
		m_account->m_login.m_password.ToUtf8(&password);
		m_account->m_onlineId.ToUtf8(&onlineId);

		Callback1<int32_t> *onDone =
			new SignupSceneTaskCallback<VerifyBillingScene>(
				this, &VerifyBillingScene::OnRegisterAccountDone);
		SignupTaskStart(new SignupRegisterAccountTask(
			onDone, loginId, password, m_account->m_accountId, onlineId));
	}

	void OnRegisterAccountDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone =
				new SignupSceneTaskCallback<VerifyBillingScene>(
					this, &VerifyBillingScene::OnLogoutDone,
					reinterpret_cast<void *>(0));
			SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
		} else {
			ShowBillingError(m_scene, result, NULL);
		}
	}

	void OnLogoutDone(int32_t unused, void *userData)
	{
		(void)unused;
		if (reinterpret_cast<int32_t>(userData) == 2) {
			SignupCommonDialogDismiss(-2);
			Complete(2);
			return;
		}
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<VerifyBillingScene>(
			this, &VerifyBillingScene::OnTermDone);
		SignupTaskStart(new SignupCommerce2TermTask(onDone));
	}

	void OnTermDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	SignupTitleView m_title;
	CreditCardDetailRow m_cardDetailRow;
	NaviBar m_naviBar;
	SignupAccountModel *m_account;
};
VerifyBillingScene::VerifyBillingScene()
	: SignupPageScene(IDParam(RCO_PAGE_VERIFY_BILLING)),
	  m_account(NULL)
{
}


/* ---- Scene factories ---- */
