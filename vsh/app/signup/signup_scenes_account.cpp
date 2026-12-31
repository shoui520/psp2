/*
 * signup_scenes_account.cpp: ConfirmScene, AccountScene, and OnlineIdScene
 * (0x81006da8..0x8100861c, 0x8100a234..0x8100e0a8, 0x8100f0a8..0x8100fd90).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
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
using namespace paf::graph;
using namespace paf::ui;

#define RCO_PAGE_CONFIRM		0x7D5C82DAU
#define RCO_PAGE_ACCOUNT		0x505B70C1U
#define RCO_PAGE_ONLINE_ID		0x793E92E9U

#define RCO_SCROLL_BASE			0x514BC8E5U
#define RCO_SCROLL_VIEW			0xC8E58A1FU
#define RCO_TEMPLATE_FRAME		0x91767A96U
#define RCO_FRAME			0x39D88B57U
#define RCO_TEMPLATE_FRAME_TITLE	0xB9E91D57U
#define RCO_FRAME_ICON			0xC23B474EU
#define RCO_FRAME_TITLE			0x0771659BU
#define RCO_TEMPLATE_FRAME_DESC		0x4552A5CEU
#define RCO_FRAME_DESC			0xE353E2DCU
#define RCO_TEMPLATE_LINE		0x1BAFFE80U
#define RCO_TEMPLATE_ERROR_BOX		0x5F4F9BCFU
#define RCO_ERROR_BOX			0x4467E993U
#define RCO_TEMPLATE_EDIT_ERROR_DESC	0x34CAC7BEU

#define RCO_SIGNIN_ID_ITEM_NAME		0x2B165F49U
#define RCO_SIGNIN_ID_ITEM_BUTTON	0xCBCF33CBU
#define RCO_SIGNIN_ID_ERROR		0xC131F95FU
#define RCO_PASSWORD_ERROR		0xD32C5677U
#define RCO_PASSWORD_ITEM_BUTTON	0x907D567EU
#define RCO_NAME_ERROR			0x5F33B745U
#define RCO_NAME_ITEM_1ST_BASE		0xB152FC08U
#define RCO_ADDRESS_ERROR		0xA071FA97U
#define RCO_ADDR_PC_BUTTON		0xDCADDA46U
#define RCO_RRN_ERROR			0x851D13A5U
#define RCO_RRN_ITEM_LAST		0x57EE3E29U
#define RCO_ONLINE_ID_BASE		0x1405DF66U

#define RCO_TEX_COUNTRY			0xF40E859EU
#define RCO_TEX_ADDRESS			0xF1DAF470U
#define RCO_TEX_ONLINE_ID		0x7FC2B334U
#define RCO_TEX_MAIL			0xD626A5D7U

#define RCO_MSG_CONFIRM_OK		0x1D41314FU
#define RCO_MSG_OK			0x805BECA6U
#define RCO_MSG_CANCEL			0xADCD9ADFU
#define RCO_MSG_COUNTRY			0x07431CEFU
#define RCO_MSG_LANGUAGE		0x3B761AF1U
#define RCO_MSG_DOB			0x02987E29U
#define RCO_MSG_RRN_KR			0x7CF8D9E6U
#define RCO_MSG_ONLINE_ID		0x40010FBFU
#define RCO_MSG_SIGNIN_ID		0xC1C0718BU
#define RCO_MSG_PASSWORD		0x46F815EBU
#define RCO_MSG_PW_REENTER		0xBA366822U
#define RCO_MSG_NAME			0x5231C770U
#define RCO_MSG_GENDER_OPTIONAL		0x79286A18U
#define RCO_MSG_USER_INFO		0xB970836DU
#define RCO_MSG_SIGNIN_INFO		0x8A9E798CU
#define RCO_MSG_INFO_INVISIBLE		0x9490B308U
#define RCO_MSG_PRIVACY_INFO		0x55A2615EU

#define EVENT_ONLINE_ID_ENTER		30113
#define EVENT_ACCOUNT_ENTER_NEW		30116
#define EVENT_CONFIRM_ENTER		30119
#define EVENT_ONLINE_ID_EDIT_ENTER	30120
#define EVENT_ACCOUNT_ENTER_EDIT	30121
#define EVENT_ACCOUNT_ENTER_SIGNIN	30122
#define EVENT_ACCOUNT_ENTER_USER	30124
#define EVENT_ACCOUNT_ENTER_EXTRA	30706

#define SIGNUP_ERR_SIGNIN_LOGOUT	static_cast<int32_t>(0x8055105EU)

static inline void ShowAccountError(Widget *root, uint32_t titleHash, int32_t errorCode,
			     uint32_t detailFlags, Callback0 *onClosed)
{
	SignupErrorInfo info(IDParam(titleHash), errorCode, detailFlags);
	SignupErrorDialogShow(&info, root, onClosed);
}

static inline void ShowAccountError(Widget *root, const IDParam &titleId, int32_t errorCode,
			     uint32_t detailFlags, Callback0 *onClosed)
{
	SignupErrorInfo info(titleId, errorCode, detailFlags);
	SignupErrorDialogShow(&info, root, onClosed);
}

/* ---- ConfirmScene (0x81006da8..0x8100861c) ---- */

template <typename Obj>
class ConfirmRowCallback : public Callback0 {
public:
	typedef void (Obj::*Method)(int32_t, int32_t, int32_t);

	ConfirmRowCallback(Obj *obj, Method method, int32_t index, int32_t nextState,
			   int32_t packed)
		: m_obj(obj), m_method(method), m_index(index), m_nextState(nextState),
		  m_packed(packed)
	{
	}

	virtual ~ConfirmRowCallback() {}

	virtual void Invoke()
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(m_nextState, m_packed, m_index);
	}

	Obj *m_obj;
	Method m_method;
	int32_t m_index;
	int32_t m_nextState;
	int32_t m_packed;
};

class ConfirmScene : public SignupPageScene {
public:
	ConfirmScene();

	virtual ~ConfirmScene()
	{
		for (list<ConfirmRow *>::iterator it = m_rows.begin(); it != m_rows.end(); ++it) {
			delete *it;
		}
	}

	void AddRow(ConfirmRowParam &param, int32_t nextState, int32_t stepCode, int32_t subIndex)
	{
		param.parent = m_scrollBase;
		Callback0 *onClick = NULL;
		if (param.clickable) {
			int32_t packed = (stepCode << 16) | subIndex;
			onClick = new ConfirmRowCallback<ConfirmScene>(
				this, &ConfirmScene::OnRowClicked,
				static_cast<int32_t>(m_rows.size()), nextState, packed);
		}
		ConfirmRow *row = new ConfirmRow();
		row->Setup(param, onClick);
		m_rows.push_back(row);
		if (m_focusTarget == NULL) {
			Widget *parent = row->GetContainer()->m_parent;
			if (parent != NULL && parent->IsInherit(Button::TypeName()))
				m_focusTarget = parent;
		}
	}

	void AddAddressRows()
	{
		AddressModel &addr = g_signupAccountInfo->m_address;
		ConfirmRowParam param;
		int32_t count = static_cast<int32_t>(addr.m_activeFields.size());
		int32_t rowIndex = 0;
		for (int32_t i = 0; i < count; i++) {
			AddressFieldBase *field = addr.GetActiveField(i);
			if (field->m_fieldId != 6) {
				param.labelId.SetIDHash(field->GetLabelRcoId());
				param.value = field->GetText();
				param.required = true;
				param.clickable = true;
				param.wrapText = false;
				param.hasSeparator = false;
				AddRow(param, 7, 9, rowIndex);
				rowIndex++;
			}
		}
	}

	void AddOptInRows()
	{
		ConfirmRowParam param;
		param.hasSeparator = true;
		int32_t count = OptInModel::GetEntryCount();
		for (int32_t i = 0; i < count; i++) {
			param.labelId.SetIDHash(OptInModel::GetOptionTitleRcoId(i));
			param.value = g_signupAccountInfo->m_optIn.GetSelectionLabel(i);
			param.required = true;
			param.clickable = true;
			param.wrapText = false;
			AddRow(param, 8, 10, i);
			param.hasSeparator = false;
		}
	}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_CONFIRM_ENTER, string((const char *)0, 0));
		m_title.InitWithStyle(m_scene, 4);

		m_naviBar.Setup(m_scene, new MemberCallback1<ConfirmScene, int32_t>(
			this, &ConfirmScene::OnNaviPressed));
		m_naviBar.SetButtonEnabled(0, true);
		m_naviBar.SetButtonEnabled(1, true);
		m_naviBar.SetNextLabel(IDParam(RCO_MSG_CONFIRM_OK));

		m_hasFooterLink = 1;
		m_footerLinkOffset = 12.0f;

		m_scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);

		SignupRegionModel *region = g_signupRegion;
		SignupAccountInfoModel *info = g_signupAccountInfo;
		ListModel *country = &region->m_country;
		ListModel *language = &region->m_language;
		ListModel *gender = &info->m_gender;

		ConfirmRowParam param;
		list<int32_t>::iterator end = info->m_extraSteps.end();
		for (list<int32_t>::iterator it = info->m_extraSteps.begin();
		     it != end; ++it) {
			switch (*it) {
			case 0:
				param.labelId.SetIDHash(RCO_MSG_COUNTRY);
				param.value = country->GetLabel(country->m_selectedIndex);
				param.required = false;
				param.clickable = false;
				param.wrapText = false;
				param.hasSeparator = true;
				param.separatorIconId.SetIDHash(RCO_TEX_COUNTRY);
				AddRow(param, -3, -1, -1);
				break;
			case 1:
				param.labelId.SetIDHash(RCO_MSG_LANGUAGE);
				param.value = language->GetLabel(language->m_selectedIndex);
				param.required = (language->GetCount() > 1);
				param.clickable = false;
				param.wrapText = false;
				param.hasSeparator = false;
				AddRow(param, -3, -1, -1);
				break;
			case 2:
				param.labelId.SetIDHash(RCO_MSG_DOB);
				param.value = region->m_birthDate.Format();
				param.required = false;
				param.clickable = false;
				param.wrapText = false;
				param.hasSeparator = false;
				AddRow(param, -3, -1, -1);
				break;
			case 4:
				param.labelId.SetIDHash(RCO_MSG_ONLINE_ID);
				param.value = info->m_credentials.m_onlineId.c_str();
				param.required = false;
				param.clickable = true;
				param.wrapText = false;
				param.hasSeparator = true;
				param.separatorIconId.SetIDHash(RCO_TEX_ONLINE_ID);
				AddRow(param, 5, 4, 0);
				break;
			case 5:
				param.labelId.SetIDHash(RCO_MSG_SIGNIN_ID);
				param.value = info->m_credentials.m_signInId.c_str();
				param.required = true;
				param.clickable = true;
				param.wrapText = false;
				param.hasSeparator = true;
				param.separatorIconId.SetIDHash(RCO_TEX_MAIL);
				AddRow(param, 6, 5, 0);
				break;
			case 6:
				param.labelId.SetIDHash(RCO_MSG_PASSWORD);
				param.value = info->m_credentials.m_password.c_str();
				param.required = true;
				param.clickable = true;
				param.wrapText = true;
				param.hasSeparator = false;
				AddRow(param, 6, 6, 0);
				break;
			case 7:
				param.labelId.SetIDHash(RCO_MSG_NAME);
				param.value = info->m_fullName.Format();
				param.required = g_hideGender;
				param.clickable = !g_postalCodeEnabled;
				param.wrapText = false;
				param.hasSeparator = !g_postalCodeEnabled;
				param.separatorIconId.SetIDHash(RCO_TEX_ADDRESS);
				AddRow(param, 7, 7, 0);
				break;
			case 8:
				param.labelId.SetIDHash(RCO_MSG_GENDER_OPTIONAL);
				param.value = gender->GetLabel(gender->m_selectedIndex);
				param.required = false;
				param.clickable = !g_postalCodeEnabled;
				param.wrapText = false;
				param.hasSeparator = false;
				AddRow(param, 7, 8, 0);
				break;
			case 9:
				AddAddressRows();
				break;
			case 10:
				AddOptInRows();
				break;
			case 3:
				param.labelId.SetIDHash(RCO_MSG_RRN_KR);
				param.value = info->m_postalCode.Format();
				param.required = false;
				param.clickable = false;
				param.wrapText = false;
				param.hasSeparator = true;
				param.separatorIconId.SetIDHash(RCO_TEX_ADDRESS);
				AddRow(param, 7, 3, 0);
				break;
			default:
				break;
			}
		}

		m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0)->AddEventListener(
			0x40005,
			new MemberEventListener<ConfirmScene>(
				this, &ConfirmScene::OnScrollFocusReady, NULL),
			false);
		m_suppressFocus = true;
	}

	void OnScrollFocusReady(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		if (m_focusTarget != NULL) {
			m_suppressFocus = true;
			m_focusTarget->SetFocus(NULL);
		}
	}

	void OnRowClicked(int32_t nextState, int32_t packed, int32_t rowIndex)
	{
		SignupScrollEntry stepEntry;
		stepEntry.kind = 1;
		stepEntry.widgetId = static_cast<uint32_t>(rowIndex);
		g_signupScrollHistory.m_entries.push_back(stepEntry);

		SignupScrollEntry codeEntry;
		codeEntry.kind = 1;
		codeEntry.widgetId = static_cast<uint32_t>(packed);
		g_signupScrollHistory.m_entries.push_back(codeEntry);

		CloseWithResult(nextState);
	}

	virtual void OnFocusIn(EventListener *listener, int32_t type, Handler *src,
			       Event *e, void *userData)
	{
		if (m_suppressFocus) {
			m_suppressFocus = false;
			if (src == m_focusTarget)
				return;
		}
		SignupPageScene::OnFocusIn(listener, type, src, e, userData);
	}

	virtual void OnRestoreScrollFocus()
	{
		if (m_scrollView == NULL || g_signupScrollHistory.m_entries.empty())
			return;
		if (g_signupScrollHistory.m_entries.back().kind != 1) {
			SignupPageScene::OnRestoreScrollFocus();
			return;
		}
		SignupScrollEntry entry = g_signupScrollHistory.m_entries.back();
		g_signupScrollHistory.m_entries.pop_back();
		Widget *scrollBase = m_scrollView->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if (scrollBase == NULL)
			return;
		scrollBase->AddEventListener(
			0x20100004,
			new MemberEventListener<ConfirmScene>(
				this, &ConfirmScene::OnRestoreScrollRowFocus,
				reinterpret_cast<void *>(entry.widgetId)),
			false);
	}

	void OnRestoreScrollRowFocus(EventListener *listener, int32_t type, Handler *src,
				     Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *scrollBase = static_cast<Widget *>(src);
		scrollBase->DeleteEventListener(0x20100004, listener);
		int32_t index = static_cast<int32_t>(reinterpret_cast<intptr_t>(userData));
		ConfirmRow *row = NULL;
		list<ConfirmRow *>::iterator it = m_rows.begin();
		while (it != m_rows.end() && index > 0) {
			++it;
			--index;
		}
		if (it != m_rows.end())
			row = *it;
		if (row == NULL)
			return;
		Widget *container = row->GetContainer();
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = container->GetPos(0, scrollBase, zero);
		float targetY = pos.extract_y() - container->GetSize(0)->extract_y();
		float viewH = m_scrollView->GetSize(0)->extract_y();
		const math::v4 *baseSize = scrollBase->GetSize(0);
		float upper = viewH * 0.5f - baseSize->extract_y();
		if (upper > targetY)
			targetY = upper;
		float lower = viewH * -0.5f;
		if (lower > targetY)
			lower = targetY;
		m_scrollView->SetViewFocus(math::v2(0.0f, lower), NULL, true, true);
		Widget *child = container->m_parent;
		if (child != NULL && child->IsInherit(Button::TypeName()))
			child->SetFocus(NULL);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button == 1) {
			SignupCommonDialogShow(1, NULL, m_scene, NULL);
			if (g_signupAccountInfo->m_mode == 2) {
				Callback1<int32_t> *onDone =
					new SignupSceneTaskCallback<ConfirmScene>(
						this, &ConfirmScene::OnCheckSingleOnlineIdDone);
				SignupTaskStart(
					new Commerce2CheckSingleOnlineIdTask(onDone));
			} else {
				Callback1<int32_t> *onDone =
					new SignupSceneTaskCallback<ConfirmScene>(
						this, &ConfirmScene::OnCheckOnlineIdDone);
				SignupTaskStart(new Commerce2CheckOnlineIdTask(onDone));
			}
		} else {
			SignupPageScene::OnNaviPressed(button, userData);
		}
	}

	void OnCheckOnlineIdDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			int32_t idErr =
				g_signupAccountInfo->m_credentials.m_onlineId.m_error;
			if (idErr < 0) {
				IDParam titleId(RCO_MSG_ONLINE_ID);
				Callback0 *onClosed =
					new MemberCallback0<ConfirmScene, int32_t>(
						this, &SignupPageScene::Complete, 5);
				SignupErrorInfo errorInfo(titleId, idErr, 0);
				SignupErrorDialogShow(&errorInfo, m_scene, onClosed);
			} else {
				ShowAccountError(m_scene, static_cast<uint32_t>(0),
						 result, 0, NULL);
			}
			return;
		}
		if (g_signupAccountInfo->m_mode != 0) {
			Callback1<int32_t> *onDone =
				new SignupSceneTaskCallback<ConfirmScene>(
					this, &ConfirmScene::OnCheckSingleOnlineIdDone);
			SignupTaskStart(new Commerce2CheckSingleOnlineIdTask(onDone));
		} else {
			Callback1<int32_t> *onDone =
				new SignupSceneTaskCallback<ConfirmScene>(
					this, &ConfirmScene::OnCreateAccountDone);
			SignupTaskStart(new Commerce2CreateAccountTask(onDone));
		}
	}

	void OnLogoutDone(int32_t result, void *userData)
	{
		(void)result;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	void OnCreateAccountDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			StartRegisterAccount();
		} else {
			ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, NULL);
		}
	}

	void StartRegisterAccount()
	{
		SignupAccountInfoModel *info = g_signupAccountInfo;
		string signInId;
		string password;
		string onlineId;
		info->m_credentials.m_signInId.ToUtf8(&signInId);
		info->m_credentials.m_password.ToUtf8(&password);
		info->m_credentials.m_onlineId.ToUtf8(&onlineId);

		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<ConfirmScene>(
			this, &ConfirmScene::OnRegisterAccountDone);
		SignupTaskStart(new SignupRegisterAccountTask(
			onDone, signInId, password, g_signupAccountInfo->m_accountId, onlineId));
	}

	void OnRegisterAccountDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<ConfirmScene>(
				this, &ConfirmScene::OnTermDone);
			SignupTaskStart(new SignupCommerce2TermTask(onDone));
		} else {
			ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, NULL);
		}
	}

	void OnCheckSingleOnlineIdDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<ConfirmScene>(
				this, &ConfirmScene::OnLogoutDone);
			SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
		} else {
			ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, NULL);
		}
	}

	void OnTermDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		Complete(0);
	}

	SignupTitleView m_title;
	NaviBar m_naviBar;
	Widget *m_scrollBase;
	list<ConfirmRow *> m_rows;
	Widget *m_focusTarget;
	bool m_suppressFocus;
};
ConfirmScene::ConfirmScene()
	: SignupPageScene(IDParam(RCO_PAGE_CONFIRM)),
	  m_scrollBase(NULL),
	  m_focusTarget(NULL),
	  m_suppressFocus(false)
{
}


/* ---- OnlineIdScene (0x8100f0a8..0x8100fd90) ---- */

class OnlineIdScene : public SignupPageScene {
public:
	explicit OnlineIdScene(int32_t mode);

	virtual ~OnlineIdScene() {}

	virtual void Start(Callback1<int32_t> *callback)
	{
		if (m_mode == 1 && g_signupAccountInfo != NULL &&
		    g_signupAccountInfoBackup == NULL) {
			g_signupAccountInfoBackup = new SignupAccountInfoModel(*g_signupAccountInfo);
		}
		SignupPageScene::Start(callback);
	}

	virtual void OnPageOpen()
	{
		if (m_mode == 0)
			SignupEventSend(EVENT_ONLINE_ID_ENTER, string((const char *)0, 0));
		else
			SignupEventSend(EVENT_ONLINE_ID_EDIT_ENTER, string((const char *)0, 0));

		AccountCredentials *credentials = &g_signupAccountInfo->m_credentials;
		m_onlineId = credentials;
		m_title.InitWithStyle(m_scene, 2);

		m_naviBar.Setup(m_scene, new MemberCallback1<OnlineIdScene, int32_t>(
			this, &OnlineIdScene::OnNaviPressed));
		m_naviBar.SetButtonEnabled(1, true);
		if (m_mode == 1) {
			m_naviBar.SetButtonEnabled(0, true);
			m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));
			m_naviBar.SetBackLabel(IDParam(RCO_MSG_CANCEL));
		}

		m_hasFooterLink = 1;

		m_onlineIdRow.Setup(
			m_scene->FindChild(IDParam(RCO_ONLINE_ID_BASE), 0),
			&credentials->m_onlineId,
			new MemberCallback1<OnlineIdScene, const wchar_t *>(
				this, &OnlineIdScene::OnOnlineIdChanged),
			false);

		m_naviBar.SetNextFocusable(m_onlineId->m_onlineId.m_status != 2, false);
	}

	virtual void OnRestoreScrollFocus()
	{
		if (m_scrollView == NULL || g_signupScrollHistory.m_entries.empty())
			return;
		if (m_mode == 0 || g_signupScrollHistory.m_entries.back().kind != 1) {
			SignupPageScene::OnRestoreScrollFocus();
			return;
		}
		g_signupScrollHistory.m_entries.pop_back();
		Widget *scrollBase = m_scrollView->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if (scrollBase == NULL)
			return;
		scrollBase->AddEventListener(
			0x20100004,
			new MemberEventListener<OnlineIdScene>(
				this, &OnlineIdScene::OnRestoreScrollRowFocus, NULL),
			false);
	}

	void OnRestoreScrollRowFocus(EventListener *listener, int32_t type, Handler *src,
				     Event *e, void *userData)
	{
		(void)type;
		(void)e;
		(void)userData;
		Widget *scrollBase = static_cast<Widget *>(src);
		scrollBase->DeleteEventListener(0x20100004, listener);
		float viewH = m_scrollView->GetSize(0)->extract_y();
		float baseH = scrollBase->GetSize(0)->extract_y();
		float targetY = viewH * 0.5f - baseH;
		m_scrollView->SetViewFocus(math::v2(0.0f, targetY), NULL, true, true);
		Widget *target = m_onlineIdRow.m_container->GetChild(1);
		target->SetFocus(NULL);
	}

	virtual void OnPageClose()
	{
		if (m_result == 2 && m_mode == 1) {
			g_signupTransitionMode = 4;
			return;
		}
		SignupPageScene::OnPageClose();
	}

	virtual void Finish()
	{
		if (m_mode == 1) {
			switch (m_result) {
			case 0:
				if (g_signupAccountInfo != NULL &&
				    g_signupAccountInfoBackup != NULL) {
					delete g_signupAccountInfoBackup;
					g_signupAccountInfoBackup = NULL;
				}
				break;
			case 3:
				break;
			default:
				if (g_signupAccountInfo != NULL &&
				    g_signupAccountInfoBackup != NULL) {
					SignupAccountInfoModel *old = g_signupAccountInfo;
					g_signupAccountInfo = g_signupAccountInfoBackup;
					g_signupAccountInfoBackup = NULL;
					delete old;
				}
				break;
			}
		}
		SignupPageScene::Finish();
	}

	void OnOnlineIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_onlineId->SetOnlineId(text);
		m_onlineIdRow.Refresh();
		m_naviBar.SetNextFocusable(m_onlineId->m_onlineId.m_status != 2, true);
		AccountCredentials *creds = m_onlineId;
		int32_t error = creds->m_onlineId.m_error;
		if (error < 0) {
			uint32_t errorBits = creds->m_onlineId.m_errorBits;
			IDParam titleId(RCO_MSG_ONLINE_ID);
			SignupErrorInfo errorInfo(titleId, error, errorBits);
			SignupErrorDialogShow(&errorInfo, m_scene, NULL);
		}
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button == 1) {
			if (m_onlineId->m_onlineId.m_status != 0) {
				SignupCommonDialogShow(1, NULL, m_scene, NULL);
				Callback1<int32_t> *onDone =
					new SignupSceneTaskCallback<OnlineIdScene>(
						this, &OnlineIdScene::OnCheckOnlineIdDone);
				SignupTaskStart(
					new Commerce2CheckNameOnlineIdTask(onDone));
			} else {
				Complete(0);
			}
		} else {
			SignupPageScene::OnNaviPressed(button, userData);
		}
	}

	void OnCheckOnlineIdDone(int32_t result, void *userData)
	{
		(void)userData;
		m_onlineIdRow.Refresh();
		AccountCredentials *creds = m_onlineId;
		if (result < 0) {
			int32_t error = creds->m_onlineId.m_error;
			if (error < 0) {
				IDParam titleId(RCO_MSG_ONLINE_ID);
				SignupErrorInfo errorInfo(titleId, error, 0);
				SignupErrorDialogShow(&errorInfo, m_scene, NULL);
			} else {
				SignupErrorInfo info(IDParam(static_cast<uint32_t>(0)), result, 0);
				SignupErrorDialogShow(&info, m_scene, NULL);
			}
			return;
		}
		SignupCommonDialogShow(
			3, creds->m_onlineId.c_str(), m_scene,
			new SignupPopupResultCallback<OnlineIdScene>(
				this, &OnlineIdScene::OnConfirmed));
	}

	void OnConfirmed(int32_t result, void *userData)
	{
		(void)userData;
		CloseWithResult(result);
	}

	int32_t m_mode;
	SignupTitleView m_title;
	OnlineIdRow m_onlineIdRow;
	NaviBar m_naviBar;
	AccountCredentials *m_onlineId;
};
OnlineIdScene::OnlineIdScene(int32_t mode)
	: SignupPageScene(IDParam(RCO_PAGE_ONLINE_ID)),
	  m_mode(mode),
	  m_onlineId(NULL)
{
}


/* ---- AccountScene (0x8100a234..0x8100e0a8) ---- */

class AccountScene : public SignupPageScene {
public:
	explicit AccountScene(int32_t step);

	virtual ~AccountScene() {}

	void ShowErrorBox(Widget *parent, uint32_t boxId, int32_t errorCode,
			  uint32_t detailFlags);

	Widget *GetOrCreateFrame(int32_t index)
	{
		if (m_frames[index] != NULL)
			return m_frames[index];

		IDParam titleId;
		IDParam iconId;
		IDParam descId;
		switch (index) {
		case 0:
			titleId.SetIDHash(RCO_MSG_SIGNIN_INFO);
			iconId.SetIDHash(RCO_TEX_MAIL);
			descId.SetIDHash(RCO_MSG_INFO_INVISIBLE);
			break;
		case 1:
			titleId.SetIDHash(RCO_MSG_USER_INFO);
			iconId.SetIDHash(RCO_TEX_ADDRESS);
			descId.SetIDHash(RCO_MSG_INFO_INVISIBLE);
			break;
		default:
			titleId.SetIDHash(0);
			iconId.SetIDHash(0);
			descId.SetIDHash(OptInModel::GetSectionTitleRcoId());
			break;
		}

		int32_t result = SignupTemplateOpen(m_scrollBase, IDParam(RCO_TEMPLATE_FRAME),
						    Plugin::TemplateOpenParam());
		if (result < 0)
			return NULL;
		Widget *frame = m_scrollBase->FindChild(IDParam(RCO_FRAME), 0);
		frame->m_name.SetIDHash(0);
		m_frames[index] = frame;

		if (titleId.m_idhash != 0 || iconId.m_idhash != 0) {
			int32_t titleResult = SignupTemplateOpen(
				frame, IDParam(RCO_TEMPLATE_FRAME_TITLE),
				Plugin::TemplateOpenParam());
			if (titleResult < 0)
				return frame;
			Widget *iconW = frame->FindChild(IDParam(RCO_FRAME_ICON), 0);
			if (iconId.m_idhash != 0) {
				intrusive_ptr<Surface> tex = SignupGetTexture(iconId);
				iconW->SetTexture(tex);
			} else {
				iconW->Hide(0xff, NULL, NULL, 0.0f);
			}
			Widget *titleW = frame->FindChild(IDParam(RCO_FRAME_TITLE), 0);
			if (titleId.m_idhash != 0) {
				const wchar_t *msg = SignupGetString(titleId);
				titleW->SetString(wstring(msg));
			} else {
				titleW->Hide(0xff, NULL, NULL, 0.0f);
			}
			static_cast<Box *>(frame)->AddToExclusiveList(iconW);
		}

		if (m_step != 4 && m_step != 5 && descId.m_idhash != 0) {
			int32_t descResult = SignupTemplateOpen(
				frame, IDParam(RCO_TEMPLATE_FRAME_DESC),
				Plugin::TemplateOpenParam());
			if (descResult < 0)
				return frame;
			Widget *descW = frame->FindChild(IDParam(RCO_FRAME_DESC), 0);
			descW->m_name.SetIDHash(0);
			const wchar_t *msg = SignupGetString(descId);
			descW->SetString(wstring(msg));
		}

		return frame;
	}

	void OpenLine(Widget *frame)
	{
		SignupTemplateOpen(frame, IDParam(RCO_TEMPLATE_LINE),
				   Plugin::TemplateOpenParam());
	}

	void BuildSignInIdRow()
	{
		if (m_step > 1) {
			if (m_step <= 3 || m_step > 5 ||
			    (!m_info->HasSubStep(5) && !m_info->HasSubStep(6)))
				return;
		} else if (m_step < 0) {
			return;
		}
		SignupAccountInfoModel *info = m_info;
		bool showErr = ((m_step == 4 || m_step == 5) &&
				info->m_credentials.m_signInId.m_error < 0 &&
				info->m_credentials.m_signInId.m_status != 2);
		Widget *frame = GetOrCreateFrame(0);
		OpenLine(frame);
		if (showErr) {
			ShowErrorBox(frame, RCO_SIGNIN_ID_ERROR,
				     info->m_credentials.m_signInId.m_error, 0);
		}
		Callback1<const wchar_t *> *onChanged =
			new MemberCallback1<AccountScene, const wchar_t *>(
				this, &AccountScene::OnSignInIdChanged);
		m_signInIdRow.Setup(frame, &info->m_credentials.m_signInId, onChanged, true);
		if (Framework::Instance()->GetLocale() == 12) {
			Widget *nameW = frame->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_NAME), 0);
			scePafWidgetSetFontSize(nameW, 26.0f, graph::TextStyleAttribute_Point, 0, 0);
		}
	}

	void BuildPasswordRow()
	{
		if (m_step <= 1) {
			if (m_step < 0)
				return;
		} else {
			if (m_step <= 3 || m_step > 5 ||
			    (!m_info->HasSubStep(5) && !m_info->HasSubStep(6)))
				return;
		}
		SignupAccountInfoModel *info = m_info;
		bool showErr = false;
		const SignupBirthDateModel *birthDate = NULL;
		if ((m_step == 4 || m_step == 5) &&
		    info->m_credentials.m_password.m_error < 0 &&
		    info->m_credentials.m_password.m_status != 2)
			showErr = true;
		else
			birthDate = &m_region->m_birthDate;
		Widget *frame = GetOrCreateFrame(0);
		OpenLine(frame);
		if (showErr) {
			ShowErrorBox(frame, RCO_PASSWORD_ERROR,
				     info->m_credentials.m_password.m_error,
				     info->m_credentials.m_password.m_errorBits);
		}
		Callback2<int32_t, const wchar_t *> *onChanged =
			new SignupPasswordRowCallback<AccountScene>(
				this, &AccountScene::OnPasswordChanged);
		m_passwordRow.Setup(frame, &info->m_credentials.m_password,
				    &m_info->m_credentials.m_confirmPassword,
				    birthDate, onChanged, true);
	}

	void BuildRrnRow()
	{
		if (m_step > 3) {
			if (m_step > 5 ||
			    (!m_info->HasSubStep(3) && !m_info->HasSubStep(7)))
				return;
		} else if (m_step > 0) {
			if (m_step != 2 || g_postalCodeEnabled)
				return;
		} else if (m_step < 0) {
			return;
		}
		SignupAccountInfoModel *info = m_info;
		bool showErr = ((m_step == 4 || m_step == 5) &&
				info->m_postalCode.m_error < 0 &&
				info->m_postalCode.m_status != 2);
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		if (showErr)
			ShowErrorBox(frame, RCO_RRN_ERROR, info->m_postalCode.m_error, 0);
		Callback1<const wchar_t *> *onChanged =
			new SignupInputTextCallback<AccountScene>(
				this, &AccountScene::OnRrnChanged);
		m_rrnRow.Setup(frame, &info->m_postalCode, onChanged, true);
	}

	void BuildFullNameRow()
	{
		if (m_step > 3) {
			if (m_step > 5 ||
			    (!m_info->HasSubStep(3) && !m_info->HasSubStep(7)))
				return;
		} else if (m_step > 0) {
			if (m_step != 2 || g_postalCodeEnabled)
				return;
		} else if (m_step < 0) {
			return;
		}
		SignupAccountInfoModel *info = m_info;
		bool showErr = ((m_step == 4 || m_step == 5) &&
				info->m_fullName.m_error < 0 &&
				info->m_fullName.m_status != 2);
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		if (showErr)
			ShowErrorBox(frame, RCO_NAME_ERROR, info->m_fullName.m_error, 0);
		SignupFullNameRowCallbackBase *onChanged =
			new SignupFullNameRowCallback<AccountScene>(
				this, &AccountScene::OnFullNameChanged);
		m_fullNameRow.Setup(frame, &info->m_fullName, onChanged, true);
	}

	void BuildGenderRow()
	{
		if (m_step > 3) {
			if (m_step > 5 || !m_info->HasSubStep(8))
				return;
		} else if (m_step > 0) {
			if (m_step != 2 || g_postalCodeEnabled)
				return;
		} else if (m_step < 0) {
			return;
		}
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		SignupAccountInfoModel *info = m_info;
		Callback1<int32_t> *onChanged =
			new SignupRowSelectCallback<AccountScene>(
				this, &AccountScene::OnGenderChanged);
		m_genderRow.Setup(frame, &info->m_gender, onChanged, true);
	}

	void BuildAddressRow()
	{
		if (m_step > 3) {
			if (m_step > 5 || !m_info->HasSubStep(9))
				return;
		} else if (m_step > 0) {
			if (m_step != 2)
				return;
		} else if (m_step < 0) {
			return;
		}
		SignupAccountInfoModel *info = m_info;
		bool showErr = ((m_step == 4 || m_step == 5) &&
				info->m_address.m_error < 0 &&
				info->m_address.m_status != 2);
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		if (showErr) {
			ShowErrorBox(frame, RCO_ADDRESS_ERROR,
				     info->m_address.m_error, 0);
		}
		SignupAddressTextCallbackBase *onText =
			new SignupAddressTextCallback<AccountScene>(
				this, &AccountScene::OnAddressTextChanged);
		SignupAddressListCallbackBase *onList =
			new SignupAddressListCallback<AccountScene>(
				this, &AccountScene::OnAddressListChanged);
		Callback0 *onLookup = new SignupAddressLookupCallback<AccountScene>(
			this, &AccountScene::OnPostalLookupPressed);
		m_addressRow.Setup(frame, &info->m_address, onText, onList, onLookup, true);
	}

	void BuildOptInRow()
	{
		if (m_step > 2) {
			if (m_step > 3 && (m_step > 5 || !m_info->HasSubStep(10)))
				return;
		} else if (m_step != 0) {
			return;
		}
		Widget *frame = GetOrCreateFrame(2);
		OpenLine(frame);
		Callback2<int32_t, bool> *onChanged =
			new MemberCallback2<AccountScene, int32_t, bool>(
				this, &AccountScene::OnOptInChanged);
		m_optInRow.Setup(frame, &m_info->m_optIn, onChanged, false);
		const uint32_t kCountryUs = 'u' | ('s' << 8);
		if (g_signupRegion->m_country.EqualsCodeRaw(&kCountryUs)) {
			int32_t openResult = SignupTemplateOpen(
				frame, IDParam(RCO_TEMPLATE_FRAME_DESC),
				Plugin::TemplateOpenParam());
			if (openResult < 0)
				return;
			Widget *descW = frame->FindChild(IDParam(RCO_FRAME_DESC), 0);
			descW->m_name.SetIDHash(0);
			descW->SetString(wstring(SignupGetString(IDParam(RCO_MSG_PRIVACY_INFO))));
		}
	}

	void RefreshAll()
	{
		m_signInIdRow.Refresh();
		m_passwordRow.Refresh();
		m_rrnRow.Refresh();
		m_fullNameRow.Refresh();
		m_genderRow.Refresh();
		m_addressRow.Refresh();
	}

	void UpdateNextEnabled(bool immediate)
	{
		m_naviBar.SetNextFocusable(m_info->AreAllSet(), immediate);
	}

	virtual void Start(Callback1<int32_t> *callback)
	{
		if (m_step != 0 && m_step != 4 && g_signupAccountInfo != NULL &&
		    g_signupAccountInfoBackup == NULL) {
			g_signupAccountInfoBackup = new SignupAccountInfoModel(*g_signupAccountInfo);
		}
		SignupPageScene::Start(callback);
	}

	virtual void OnPageOpen()
	{
		switch (m_step) {
		case 0:
			SignupEventSend(EVENT_ACCOUNT_ENTER_NEW, string((const char *)0, 0));
			break;
		case 1:
			SignupEventSend(EVENT_ACCOUNT_ENTER_EDIT, string((const char *)0, 0));
			break;
		case 2:
			SignupEventSend(EVENT_ACCOUNT_ENTER_SIGNIN, string((const char *)0, 0));
			break;
		case 3:
			SignupEventSend(EVENT_ACCOUNT_ENTER_USER, string((const char *)0, 0));
			break;
		default:
			SignupEventSend(EVENT_ACCOUNT_ENTER_EXTRA, string((const char *)0, 0));
			break;
		}

		m_region = g_signupRegion;
		m_info = g_signupAccountInfo;
		m_title.InitWithStyle(m_scene, 3);

		Callback1<int32_t> *onNav = new MemberCallback1<AccountScene, int32_t>(
			this, &AccountScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true);
		m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));
		if ((m_step != 0 && m_step != 4) || m_info->m_mode == 2) {
			m_naviBar.SetButtonEnabled(0, true);
			if (m_step != 0 && m_step != 4)
				m_naviBar.SetBackLabel(IDParam(RCO_MSG_CANCEL));
		}

		m_footerLinkOffset = -12.0f;
		m_hasFooterLink = 1;

		m_scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if (m_step == 4 || m_step == 5) {
			SignupTemplateOpen(m_scrollBase,
					   IDParam(RCO_TEMPLATE_EDIT_ERROR_DESC),
					   Plugin::TemplateOpenParam());
		}

		SignupAccountInfoModel *info = m_info;
		list<int32_t>::iterator end = info->m_steps.end();
		for (list<int32_t>::iterator it = info->m_steps.begin();
		     it != end; ++it) {
			switch (*it) {
			case 5: BuildSignInIdRow(); break;
			case 6: BuildPasswordRow(); break;
			case 3: BuildRrnRow(); break;
			case 7: BuildFullNameRow(); break;
			case 8: BuildGenderRow(); break;
			case 9: BuildAddressRow(); break;
			case 10: BuildOptInRow(); break;
			default: break;
			}
		}

		UpdateNextEnabled(false);
	}

	virtual void OnRestoreScrollFocus()
	{
		if (m_scrollView == NULL || g_signupScrollHistory.m_entries.empty())
			return;
		if (m_step == 0 || g_signupScrollHistory.m_entries.back().kind != 1) {
			SignupPageScene::OnRestoreScrollFocus();
			return;
		}
		SignupScrollEntry entry = g_signupScrollHistory.m_entries.back();
		g_signupScrollHistory.m_entries.pop_back();
		Widget *scrollBase = m_scrollView->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if (scrollBase == NULL)
			return;
		scrollBase->AddEventListener(
			0x20100004,
			new MemberEventListener<AccountScene>(
				this, &AccountScene::OnRestoreScrollRowFocus,
				reinterpret_cast<void *>(entry.widgetId)),
			false);
	}

	void OnRestoreScrollRowFocus(EventListener *listener, int32_t type, Handler *src,
				     Event *e, void *userData)
	{
		(void)type;
		(void)e;
		Widget *scrollBase = static_cast<Widget *>(src);
		scrollBase->DeleteEventListener(0x20100004, listener);
		uint32_t packed = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(userData));
		int32_t step = static_cast<int32_t>(packed >> 16);
		int32_t index = static_cast<int32_t>(packed & 0xFFFF);
		Widget *row = NULL;
		Widget *focus = NULL;
		switch (step) {
		case 5:
			row = m_signInIdRow.m_container;
			focus = row->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_BUTTON), 0);
			break;
		case 6:
			row = m_passwordRow.m_container;
			focus = row->FindChild(IDParam(RCO_PASSWORD_ITEM_BUTTON), 0);
			break;
		case 3:
			row = m_rrnRow.m_container;
			focus = row->FindChild(IDParam(RCO_RRN_ITEM_LAST), 0);
			break;
		case 7:
			row = m_fullNameRow.m_container;
			focus = row->FindChild(IDParam(RCO_NAME_ITEM_1ST_BASE), 0)->GetChild(1);
			break;
		case 8:
			row = m_genderRow.m_container;
			focus = row->GetChild(1);
			break;
		case 9:
			row = m_addressRow.GetRowContainer(index);
			focus = row->FindChild(IDParam(RCO_ADDR_PC_BUTTON), 0);
			if (focus == NULL)
				focus = row->GetChild(1);
			break;
		case 10:
			row = m_optInRow.GetItemContainer(index);
			focus = row->GetChild(0);
			break;
		case 4:
		default:
			break;
		}
		if (row == NULL)
			return;
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = row->GetPos(0, scrollBase, zero);
		float targetY = pos.extract_y() - row->GetSize(0)->extract_y();
		float viewH = m_scrollView->GetSize(0)->extract_y();
		const math::v4 *baseSize = scrollBase->GetSize(0);
		float upper = viewH * 0.5f - baseSize->extract_y();
		if (upper > targetY)
			targetY = upper;
		float lower = viewH * -0.5f;
		if (lower > targetY)
			lower = targetY;
		m_scrollView->SetViewFocus(math::v2(0.0f, lower), NULL, true, true);
		if (focus != NULL)
			focus->SetFocus(NULL);
	}

	virtual void OnPageClose()
	{
		if (m_result == 5) {
			g_signupTransitionMode = 1;
			SignupPlayCommonSE(5, 1.0f);
			return;
		}
		if (m_result == 2 && m_step != 0 && m_step != 4) {
			g_signupTransitionMode = 4;
			return;
		}
		SignupPageScene::OnPageClose();
	}

	virtual void Finish()
	{
		if (m_step != 0 && m_step != 4) {
			if (m_result != 5 && m_result != 3) {
				if (m_result == 0) {
					if (g_signupAccountInfo != NULL &&
					    g_signupAccountInfoBackup != NULL) {
						delete g_signupAccountInfoBackup;
						g_signupAccountInfoBackup = NULL;
					}
				} else {
					if (g_signupAccountInfo != NULL &&
					    g_signupAccountInfoBackup != NULL) {
						SignupAccountInfoModel *old = g_signupAccountInfo;
						g_signupAccountInfo = g_signupAccountInfoBackup;
						g_signupAccountInfoBackup = NULL;
						delete old;
					}
				}
			}
		}
		SignupPageScene::Finish();
	}

	void OnSignInIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		SignupAccountInfoModel *info = m_info;
		AccountCredentials &credentials = info->m_credentials;
		TextInputField previous(credentials.m_signInId);
		credentials.SetSignInId(text);
		if (m_step == 4 || m_step == 5) {
			Widget *err = GetOrCreateFrame(0)->FindChild(IDParam(RCO_SIGNIN_ID_ERROR), 0);
			if (err != NULL)
				err->DestroyWidget();
		}
		m_signInIdRow.Refresh();
		m_passwordRow.Refresh();
		UpdateNextEnabled(true);
		if (credentials.m_signInId.m_length == 0)
			return;
		int32_t error = credentials.m_signInId.m_error;
		if (error < 0) {
			IDParam titleId(RCO_MSG_SIGNIN_ID);
			SignupErrorInfo errorInfo(titleId, error, 0);
			SignupErrorDialogShow(&errorInfo, m_scene, NULL);
			return;
		}
		if (credentials.m_password.m_errorBits & 0x20U) {
			const int32_t passwordMatchesSignInId =
				static_cast<int32_t>(0x81000006U);
			IDParam titleId(RCO_MSG_PASSWORD);
			SignupErrorInfo errorInfo(titleId, passwordMatchesSignInId, 0);
			SignupErrorDialogShow(&errorInfo, m_scene, NULL);
			return;
		}
		if (!credentials.m_signInId.Equals(previous)) {
			SignupCommonDialogShow(4, credentials.m_signInId.m_buf, m_scene, NULL);
		}
	}

	void OnPasswordChanged(int32_t slot, const wchar_t *text, void *userData)
	{
		(void)userData;
		AccountCredentials &credentials = m_info->m_credentials;
		IDParam titleId;
		int32_t errorCode = 0;
		uint32_t detailFlags = 0;
		if (slot > 0) {
			if (slot <= 1) {
				credentials.SetConfirmPassword(text);
				titleId.SetIDHash(RCO_MSG_PW_REENTER);
				errorCode = credentials.m_confirmPassword.m_error;
			}
		} else if (slot >= 0) {
			credentials.SetPassword(text);
			titleId.SetIDHash(RCO_MSG_PASSWORD);
			errorCode = credentials.m_password.m_error;
			detailFlags = credentials.m_password.m_errorBits;
		}
		if (m_step == 4 || m_step == 5) {
			Widget *err = GetOrCreateFrame(0)->FindChild(IDParam(RCO_PASSWORD_ERROR), 0);
			if (err != NULL)
				err->DestroyWidget();
		}
		m_passwordRow.Refresh();
		UpdateNextEnabled(true);
		if (errorCode < 0) {
			ShowAccountError(m_scene, titleId, errorCode, detailFlags, NULL);
		}
	}

	void OnRrnChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		SignupAccountInfoModel *info = m_info;
		info->m_postalCode.SetCode(text);
		if (m_step == 4 || m_step == 5) {
			Widget *err = GetOrCreateFrame(1)->FindChild(IDParam(RCO_RRN_ERROR), 0);
			if (err != NULL)
				err->DestroyWidget();
		}
		m_rrnRow.Refresh();
		UpdateNextEnabled(true);
		int32_t error = info->m_postalCode.m_error;
		if (error < 0) {
			IDParam titleId(RCO_MSG_RRN_KR);
			SignupErrorInfo errorInfo(titleId, error, 0);
			SignupErrorDialogShow(&errorInfo, m_scene, NULL);
		}
	}

	void OnFullNameChanged(int32_t slot, const wchar_t *text, void *userData)
	{
		(void)userData;
		m_info->m_fullName.SetField(slot, text);
		if (g_postalCodeEnabled)
			m_info->m_postalCode.MarkDirtyIfValid();
		if (m_step == 4 || m_step == 5) {
			Widget *err = GetOrCreateFrame(1)->FindChild(IDParam(RCO_NAME_ERROR), 0);
			if (err != NULL)
				err->DestroyWidget();
		}
		m_fullNameRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnGenderChanged(int32_t index, void *userData)
	{
		(void)userData;
		ListModel *gender = &m_info->m_gender;
		gender->SetSelectedIndex(index);
		m_genderRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnAddressTextChanged(int32_t fieldIndex, const wchar_t *text, void *userData)
	{
		(void)userData;
		m_info->m_address.SetTextWide(fieldIndex, text);
		if (m_step == 4 || m_step == 5) {
			Widget *err = GetOrCreateFrame(1)->FindChild(IDParam(RCO_ADDRESS_ERROR), 0);
			if (err != NULL)
				err->DestroyWidget();
		}
		m_addressRow.Refresh();
		UpdateNextEnabled(true);
		if (fieldIndex == 5) {
			AddressFieldBase *postal = m_info->m_address.GetField(5);
			if (g_requirePostalCode && !postal->IsEmpty()) {
				AddressFieldBase *cityField = m_info->m_address.GetField(4);
				AddressFieldBase *stateField = m_info->m_address.GetField(3);
				AddressFieldBase *line1Field = m_info->m_address.GetField(0);
				if ((cityField == NULL || cityField->IsEmpty()) &&
				    (stateField == NULL || stateField->IsEmpty()) &&
				    (line1Field == NULL || line1Field->IsEmpty())) {
					SignupCommonDialogShow(1, NULL, m_scene, NULL);
					Callback1<int32_t> *onDone =
						new SignupSceneTaskCallback<AccountScene>(
							this, &AccountScene::OnPostalLookupDone);
					SignupTaskStart(new Commerce2PostalLookupTask(onDone));
				}
			}
		}
	}

	void OnAddressListChanged(int32_t fieldIndex, int32_t index, void *userData)
	{
		(void)userData;
		m_info->m_address.SetListSelectionByIndex(fieldIndex, index);
		if (m_step == 4 || m_step == 5) {
			Widget *err = GetOrCreateFrame(1)->FindChild(IDParam(RCO_ADDRESS_ERROR), 0);
			if (err != NULL)
				err->DestroyWidget();
		}
		m_addressRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnPostalLookupPressed(void *userData)
	{
		(void)userData;
		AddressFieldBase *field = m_info->m_address.GetField(5);
		if (field->IsEmpty())
			return;
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
			this, &AccountScene::OnPostalLookupDone);
		SignupTaskStart(new Commerce2PostalLookupTask(onDone));
	}

	void OnPostalLookupDone(int32_t unused, void *userData)
	{
		(void)unused;
		(void)userData;
		SignupCommonDialogDismiss(-2);
		SignupPlayCommonSE(2, 1.0f);
		if (m_step == 4 || m_step == 5) {
			Widget *err = GetOrCreateFrame(1)->FindChild(IDParam(RCO_ADDRESS_ERROR), 0);
			if (err != NULL)
				err->DestroyWidget();
		}
		m_addressRow.Refresh();
		UpdateNextEnabled(true);
	}

	void OnOptInChanged(int32_t index, bool enabled, void *userData)
	{
		(void)userData;
		m_info->m_optIn.SetEnabled(index, enabled);
		UpdateNextEnabled(true);
	}

	void ScrollFieldIntoView(void *userData)
	{
		Widget *target = static_cast<Widget *>(userData);
		Widget *scrollBase = m_scrollView->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = target->GetPos(0, scrollBase, zero);
		const math::v4 *targetSize = target->GetSize(0);
		const math::v4 *viewSize = m_scrollView->GetSize(0);
		const math::v4 *baseSize = scrollBase->GetSize(0);

		float targetY = pos.extract_y() - targetSize->extract_y();
		float upper = (viewSize->extract_y() * 0.5f) - baseSize->extract_y();
		if (upper > targetY)
			targetY = upper;
		float lower = viewSize->extract_y() * -0.5f;
		if (lower > targetY)
			lower = targetY;

		Timer *timer = new Timer(g_signupDialogOpenTime);
		m_scrollView->SetViewFocus(math::v2(0.0f, lower), timer, true, true);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		if (!m_info->HasNoErrors()) {
			IDParam titleId;
			Widget *target = NULL;
			int32_t errorCode = 0;
			uint32_t detailFlags = 0;
			if (!m_info->m_credentials.HasNoErrors()) {
				if (m_info->m_credentials.m_signInId.m_status == 2) {
					titleId.SetIDHash(RCO_MSG_SIGNIN_ID);
					target = m_signInIdRow.m_container;
					errorCode = m_info->m_credentials.m_signInId.m_error;
				} else if (m_info->m_credentials.m_password.m_status == 2) {
					titleId.SetIDHash(RCO_MSG_PASSWORD);
					errorCode = m_info->m_credentials.m_password.m_error;
					detailFlags = m_info->m_credentials.m_password.m_errorBits;
					target = m_passwordRow.GetPasswordBaseWidget(0);
				} else if (m_info->m_credentials.m_confirmPassword.m_status == 1) {
					titleId.SetIDHash(RCO_MSG_PW_REENTER);
					errorCode = m_info->m_credentials.m_confirmPassword.m_error;
					target = m_passwordRow.GetPasswordBaseWidget(1);
				}
			} else if (m_info->m_postalCode.m_status == 2) {
				titleId.SetIDHash(RCO_MSG_RRN_KR);
				target = m_rrnRow.m_container;
				errorCode = m_info->m_postalCode.m_error;
			}
			if (target != NULL) {
				Callback0 *onClosed = new MemberCallback0<AccountScene>(
					this, &AccountScene::ScrollFieldIntoView, target);
				ShowAccountError(m_scene, titleId, errorCode, detailFlags, onClosed);
				return;
			}
		}
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		m_info->m_subSteps.clear();
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
			this, &AccountScene::OnCheckSignInDone);
		SignupTaskStart(new Commerce2CheckSignInOnlineTask(onDone));
	}

	void OnCheckSignInDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result == SIGNUP_ERR_SIGNIN_LOGOUT) {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
				this, &AccountScene::OnLogoutDone,
				reinterpret_cast<void *>(result));
			SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
			return;
		}
		if (result < 0) {
			bool hasRowError = false;
			if (m_info->m_credentials.m_signInId.m_error < 0) {
				m_info->m_subSteps.push_back(5);
				hasRowError = true;
			}
			if (m_info->m_credentials.m_password.m_error < 0) {
				m_info->m_subSteps.push_back(6);
				hasRowError = true;
			}
			if (!hasRowError) {
				m_info->m_subSteps.clear();
				Callback0 *onClosed = new MemberCallback0<AccountScene>(
					this, &AccountScene::OnErrorClosed);
				ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, onClosed);
				return;
			}
		}
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
			this, &AccountScene::OnVerifyCredsDone);
		SignupTaskStart(new Commerce2VerifyCredentialsTask(onDone));
	}

	void OnVerifyCredsDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			if (m_info->m_fullName.m_error < 0) {
				m_info->m_subSteps.push_back(7);
			} else {
				m_info->m_subSteps.clear();
				Callback0 *onClosed = new MemberCallback0<AccountScene>(
					this, &AccountScene::OnErrorClosed);
				ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, onClosed);
				return;
			}
		}
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
			this, &AccountScene::OnSetSecDone);
		SignupTaskStart(new Commerce2SetAddressTask(onDone));
	}

	void OnSetSecDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			if (m_info->m_address.m_error < 0) {
				m_info->m_subSteps.push_back(9);
			} else {
				m_info->m_subSteps.clear();
				Callback0 *onClosed = new MemberCallback0<AccountScene>(
					this, &AccountScene::OnErrorClosed);
				ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, onClosed);
				return;
			}
		}
		if (g_postalCodeEnabled) {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
				this, &AccountScene::OnSetAddressDone);
			SignupTaskStart(new Commerce2SetSecQuestionTask(onDone));
		} else {
			Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
				this, &AccountScene::OnSetOptInDone);
			SignupTaskStart(new Commerce2SetOptInTask(onDone));
		}
	}

	void OnSetAddressDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			if (m_info->m_postalCode.m_error < 0) {
				m_info->m_subSteps.push_back(3);
			} else {
				Callback0 *onClosed = new MemberCallback0<AccountScene>(
					this, &AccountScene::OnErrorClosed);
				ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, onClosed);
				return;
			}
		}
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<AccountScene>(
			this, &AccountScene::OnSetOptInDone);
		SignupTaskStart(new Commerce2SetOptInTask(onDone));
	}

	void OnSetOptInDone(int32_t result, void *userData)
	{
		(void)userData;
		m_optInRow.Refresh();
		if (result < 0) {
			m_info->m_subSteps.clear();
			Callback0 *onClosed = new MemberCallback0<AccountScene>(
				this, &AccountScene::OnErrorClosed);
			ShowAccountError(m_scene, static_cast<uint32_t>(0), result, 0, onClosed);
			return;
		}
		SignupCommonDialogDismiss(-2);
		if (m_info->m_subSteps.size() != 0) {
			SignupScrollEntry entry;
			entry.kind = 0;
			entry.posY = 0.0f;
			g_signupScrollHistory.m_entries.push_back(entry);
			Complete(5);
		} else {
			Complete(0);
		}
	}

	void OnLogoutDone(int32_t unused, void *userData)
	{
		(void)unused;
		ShowAccountError(m_scene, static_cast<uint32_t>(0),
				 reinterpret_cast<int32_t>(userData), 0,
				 new MemberCallback0<AccountScene>(
					 this, &AccountScene::OnLogoutErrorClosed));
	}

	void OnLogoutErrorClosed(void *userData)
	{
		(void)userData;
		Complete(6);
	}

	void OnErrorClosed(void *userData)
	{
		(void)userData;
		RefreshAll();
	}

	int32_t m_step;
	SignupTitleView m_title;
	SignInIdRow m_signInIdRow;
	PasswordRow m_passwordRow;
	RrnRow m_rrnRow;
	FullNameRow m_fullNameRow;
	GenderRow m_genderRow;
	AddressRow m_addressRow;
	OptInRow m_optInRow;
	NaviBar m_naviBar;
	SignupRegionModel *m_region;
	SignupAccountInfoModel *m_info;
	void *m_reserved;
	Widget *m_scrollBase;
	Widget *m_frames[3];
};

void AccountScene::ShowErrorBox(Widget *parent, uint32_t boxId, int32_t errorCode,
				uint32_t detailFlags)
{
	SignupTemplateOpen(parent, IDParam(RCO_TEMPLATE_ERROR_BOX),
			   Plugin::TemplateOpenParam());
	Widget *box = parent->FindChild(IDParam(RCO_ERROR_BOX), 0);
	box->m_name = IDParam(boxId);
	SignupErrorInfo info(paf::IDParam(static_cast<uint32_t>(0)), errorCode, detailFlags);
	SignupErrorBuildContent(box, &info, false);
}

AccountScene::AccountScene(int32_t step)
	: SignupPageScene(IDParam(RCO_PAGE_ACCOUNT)),
	  m_step(step),
	  m_region(NULL),
	  m_info(NULL),
	  m_reserved(NULL),
	  m_scrollBase(NULL)
{
	m_frames[0] = NULL;
	m_frames[1] = NULL;
	m_frames[2] = NULL;
}


/* ---- Scene factories ---- */
