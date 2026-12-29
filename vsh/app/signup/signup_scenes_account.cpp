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
#define RCO_SIGNIN_ID_ERROR		0xC131F95FU
#define RCO_PASSWORD_ERROR		0xD32C5677U
#define RCO_NAME_ERROR			0x5F33B745U
#define RCO_ADDRESS_ERROR		0xA071FA97U
#define RCO_RRN_ERROR			0x851D13A5U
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

static inline void ShowAccountError(Widget *root, const IDParam &titleId, int32_t errorCode,
			     uint32_t detailFlags, Callback0 *onClosed)
{
	SignupErrorInfo info;
	info.titleId = titleId;
	info.errorCode = errorCode;
	info.detailFlags = detailFlags;
	SignupErrorDialogShow(&info, root, onClosed);
}

static void ShowErrorBox(Widget *parent, const IDParam &boxId, int32_t errorCode,
			 uint32_t detailFlags)
{
	if (parent == NULL || errorCode >= 0)
		return;
	Plugin::TemplateOpenParam openParam;
	SignupTemplateOpen(parent, IDParam(RCO_TEMPLATE_ERROR_BOX), openParam);
	Widget *box = parent->FindChild(IDParam(RCO_ERROR_BOX), 0);
	if (box != NULL) {
		box->m_name = boxId;
		SignupErrorInfo info;
		info.titleId = IDParam(0U);
		info.errorCode = errorCode;
		info.detailFlags = detailFlags;
		SignupErrorBuildContent(box, &info, false);
	}
}

/* ---- ConfirmScene (0x81006da8..0x8100861c) ---- */

class ConfirmScene : public SignupPageScene {
public:
	ConfirmScene()
		: SignupPageScene(IDParam(RCO_PAGE_CONFIRM)),
		  m_scrollBase(NULL),
		  m_focusTarget(NULL),
		  m_suppressFocus(false)
	{
	}

	virtual ~ConfirmScene()
	{
		for (list<ConfirmRow *>::iterator it = m_rows.begin(); it != m_rows.end(); ++it) {
			delete *it;
		}
		m_rows.clear();
	}

	void AddRow(ConfirmRowParam &param, int32_t nextState, int32_t stepCode, int32_t subIndex)
	{
		param.parent = m_scrollBase;
		Callback0 *onClick = NULL;
		if (param.clickable) {
			int32_t packed = (stepCode << 16) | (subIndex & 0xFFFF);
			onClick = new MemberCallback0<ConfirmScene, int32_t>(
				this, &ConfirmScene::OnRowClicked,
				(nextState << 24) | (packed & 0xFFFFFF));
		}
		ConfirmRow *row = new ConfirmRow();
		row->Setup(param, onClick);
		m_rows.push_back(row);
		if (m_focusTarget == NULL && row->m_container != NULL) {
			Widget *child = row->m_container->GetChild(0);
			if (child != NULL && child->IsInherit(Button::TypeName()))
				m_focusTarget = child;
		}
	}

	void AddAddressRows()
	{
		AddressModel &addr = g_signupAccountInfo->m_address;
		int32_t count = static_cast<int32_t>(addr.m_activeFields.size());
		int32_t rowIndex = 0;
		for (int32_t i = 0; i < count; i++) {
			AddressFieldBase *field = addr.GetActiveField(i);
			if (field == NULL || field->m_fieldId == 6)
				continue;
			ConfirmRowParam param;
			param.labelId = IDParam(field->GetLabelRcoId());
			const wchar_t *val = field->GetText();
			param.value = (val != NULL) ? wstring(val) : wstring();
			param.required = true;
			param.clickable = true;
			param.wrapText = false;
			param.hasSeparator = false;
			AddRow(param, 7, 9, rowIndex);
			rowIndex++;
		}
	}

	void AddOptInRows()
	{
		int32_t count = OptInModel::GetEntryCount();
		for (int32_t i = 0; i < count; i++) {
			ConfirmRowParam param;
			param.labelId = IDParam(OptInModel::GetOptionTitleRcoId(i));
			const wchar_t *val = g_signupAccountInfo->m_optIn.GetSelectionLabel(i);
			param.value = (val != NULL) ? wstring(val) : wstring();
			param.required = false;
			param.clickable = true;
			param.wrapText = true;
			param.hasSeparator = false;
			AddRow(param, 7, 10, i);
		}
	}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_CONFIRM_ENTER, string());
		m_title.InitWithStyle(m_scene, 4);

		Callback1<int32_t> *onNav = new MemberCallback1<ConfirmScene, int32_t>(
			this, &ConfirmScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(0, true, false);
		m_naviBar.SetButtonEnabled(1, true, false);
		m_naviBar.SetNextLabel(IDParam(RCO_MSG_CONFIRM_OK));

		m_scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);

		SignupAccountInfoModel *info = g_signupAccountInfo;
		SignupRegionModel *region = g_signupRegion;

		for (list<int32_t>::iterator it = info->m_steps.begin();
		     it != info->m_steps.end(); ++it) {
			ConfirmRowParam param;
			switch (*it) {
			case 0:
				param.labelId = IDParam(RCO_MSG_COUNTRY);
				param.value = wstring(region->m_country.GetLabel(
					region->m_country.m_selectedIndex));
				param.hasSeparator = true;
				param.separatorIconId = IDParam(RCO_TEX_COUNTRY);
				AddRow(param, -3, -1, -1);
				break;
			case 1:
				param.labelId = IDParam(RCO_MSG_LANGUAGE);
				param.value = wstring(region->m_language.GetLabel(
					region->m_language.m_selectedIndex));
				param.required = (region->m_language.GetCount() > 1);
				AddRow(param, -3, -1, -1);
				break;
			case 2:
				param.labelId = IDParam(RCO_MSG_DOB);
				param.value = region->m_birthDate.Format();
				AddRow(param, -3, -1, -1);
				break;
			case 3:
				param.labelId = IDParam(RCO_MSG_RRN_KR);
				param.value = info->m_postalCode.Format();
				param.hasSeparator = true;
				param.separatorIconId = IDParam(RCO_TEX_ADDRESS);
				AddRow(param, 7, 3, 0);
				break;
			case 4:
				param.labelId = IDParam(RCO_MSG_ONLINE_ID);
				param.value = wstring(info->m_credentials.m_onlineId.c_str());
				param.clickable = true;
				param.hasSeparator = true;
				param.separatorIconId = IDParam(RCO_TEX_ONLINE_ID);
				AddRow(param, 5, 4, 0);
				break;
			case 5:
				param.labelId = IDParam(RCO_MSG_SIGNIN_ID);
				param.value = wstring(info->m_credentials.m_signInId.c_str());
				param.required = true;
				param.clickable = true;
				param.hasSeparator = true;
				param.separatorIconId = IDParam(RCO_TEX_MAIL);
				AddRow(param, 6, 5, 0);
				break;
			case 6:
				param.labelId = IDParam(RCO_MSG_PASSWORD);
				param.value = wstring(info->m_credentials.m_password.c_str());
				param.required = true;
				param.clickable = true;
				param.wrapText = true;
				AddRow(param, 6, 6, 0);
				break;
			case 7:
				param.labelId = IDParam(RCO_MSG_NAME);
				param.value = info->m_fullName.Format();
				param.required = g_postalCodeEnabled;
				param.clickable = !g_hideGender;
				param.hasSeparator = true;
				param.separatorIconId = IDParam(RCO_TEX_ADDRESS);
				AddRow(param, 7, 7, 0);
				break;
			case 8:
				param.labelId = IDParam(RCO_MSG_GENDER_OPTIONAL);
				param.value = wstring(info->m_gender.GetLabel(
					info->m_gender.m_selectedIndex));
				param.clickable = !g_hideGender;
				AddRow(param, 7, 8, 0);
				break;
			case 9:
				AddAddressRows();
				break;
			case 10:
				AddOptInRows();
				break;
			default:
				break;
			}
		}

		Widget *scrollView = m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0);
		if (scrollView != NULL) {
			scrollView->AddEventListener(
				0x40005,
				new MemberEventListener<ConfirmScene>(
					this, &ConfirmScene::OnScrollFocusReady, NULL),
				false);
		}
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

	void OnRowClicked(int32_t packed)
	{
		int32_t nextState = (packed >> 24) & 0xFF;
		int32_t stepCode = (packed >> 16) & 0xFF;
		int32_t subIndex = packed & 0xFFFF;

		SignupScrollEntry stepEntry;
		stepEntry.kind = 1;
		stepEntry.posY = static_cast<float>(subIndex);
		g_signupScrollHistory.push_back(stepEntry);

		SignupScrollEntry codeEntry;
		codeEntry.kind = 1;
		codeEntry.posY = static_cast<float>(stepCode);
		g_signupScrollHistory.push_back(codeEntry);

		Complete(nextState);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button == 1) {
			wstring emptyMsg;
			SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
			if (g_signupAccountInfo->m_mode == 2) {
				Callback1<int32_t> *onDone =
					new MemberCallback1<ConfirmScene, int32_t>(
						this, &ConfirmScene::OnCheckSingleOnlineIdDone);
				SignupTaskStart(
					new Commerce2CheckSingleOnlineIdTask(onDone));
			} else {
				Callback1<int32_t> *onDone =
					new MemberCallback1<ConfirmScene, int32_t>(
						this, &ConfirmScene::OnCheckOnlineIdDone);
				SignupTaskStart(new Commerce2CheckOnlineIdTask(onDone));
			}
		} else {
			Complete(button);
		}
	}

	void OnCheckOnlineIdDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			if (g_signupAccountInfo->m_mode != 0) {
				Callback1<int32_t> *onDone =
					new MemberCallback1<ConfirmScene, int32_t>(
						this, &ConfirmScene::OnCheckSingleOnlineIdDone);
				SignupTaskStart(
					new Commerce2CheckSingleOnlineIdTask(onDone));
			} else {
				Callback1<int32_t> *onDone =
					new MemberCallback1<ConfirmScene, int32_t>(
						this, &ConfirmScene::OnCreateAccountDone);
				SignupTaskStart(new Commerce2CreateAccountTask(onDone));
			}
		} else {
			int32_t idErr = g_signupAccountInfo->m_credentials.m_onlineId.m_error;
			if (idErr < 0) {
				Callback0 *onClosed = new MemberCallback0<ConfirmScene>(
					this, &ConfirmScene::OnOnlineIdErrorClosed);
				ShowAccountError(m_scene, IDParam(RCO_MSG_ONLINE_ID), idErr, 0,
						 onClosed);
			} else {
				ShowAccountError(m_scene, IDParam(0U), result, 0, NULL);
			}
		}
	}

	void OnOnlineIdErrorClosed(void *userData)
	{
		(void)userData;
		Complete(5);
	}

	void OnCreateAccountDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			StartRegisterAccount();
		} else {
			ShowAccountError(m_scene, IDParam(0U), result, 0, NULL);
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

		Callback1<int32_t> *onDone = new MemberCallback1<ConfirmScene, int32_t>(
			this, &ConfirmScene::OnRegisterAccountDone);
		SignupTaskStart(new SignupRegisterAccountTask(
			onDone, signInId, password, info->m_accountId, onlineId));
	}

	void OnRegisterAccountDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone = new MemberCallback1<ConfirmScene, int32_t>(
				this, &ConfirmScene::OnTermDone);
			SignupTaskStart(new SignupCommerce2TermTask(onDone));
		} else {
			ShowAccountError(m_scene, IDParam(0U), result, 0, NULL);
		}
	}

	void OnCheckSingleOnlineIdDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone = new MemberCallback1<ConfirmScene, int32_t>(
				this, &ConfirmScene::OnTermDone);
			SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
		} else {
			ShowAccountError(m_scene, IDParam(0U), result, 0, NULL);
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

/* ---- OnlineIdScene (0x8100f0a8..0x8100fd90) ---- */

class OnlineIdScene : public SignupPageScene {
public:
	explicit OnlineIdScene(int32_t mode)
		: SignupPageScene(IDParam(RCO_PAGE_ONLINE_ID)),
		  m_mode(mode),
		  m_onlineId(NULL)
	{
	}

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
			SignupEventSend(EVENT_ONLINE_ID_ENTER, string());
		else
			SignupEventSend(EVENT_ONLINE_ID_EDIT_ENTER, string());

		m_onlineId = &g_signupAccountInfo->m_credentials.m_onlineId;
		m_title.InitWithStyle(m_scene, 2);

		Callback1<int32_t> *onNav = new MemberCallback1<OnlineIdScene, int32_t>(
			this, &OnlineIdScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true, false);
		if (m_mode == 1) {
			m_naviBar.SetButtonEnabled(0, true, false);
			m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));
			m_naviBar.SetBackLabel(IDParam(RCO_MSG_CANCEL));
		}


		Widget *base = m_scene->FindChild(IDParam(RCO_ONLINE_ID_BASE), 0);
		Callback1<const wchar_t *> *onChanged =
			new MemberCallback1<OnlineIdScene, const wchar_t *>(
				this, &OnlineIdScene::OnOnlineIdChanged);
		m_onlineIdRow.Setup(base, m_onlineId, onChanged, false);

		m_naviBar.SetButtonEnabled(1, m_onlineId->m_status != 2, false);
	}

	virtual void Finish()
	{
		if (m_mode == 1 && g_signupAccountInfoBackup != NULL) {
			if (m_result == 0) {
				delete g_signupAccountInfoBackup;
				g_signupAccountInfoBackup = NULL;
			} else if (m_result != 3 && m_result != 5) {
				delete g_signupAccountInfo;
				g_signupAccountInfo = g_signupAccountInfoBackup;
				g_signupAccountInfoBackup = NULL;
			}
		}
		SignupPageScene::Finish();
	}

	void OnOnlineIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_onlineId->SetWide(text);
		m_onlineIdRow.Refresh();
		m_naviBar.SetButtonEnabled(1, m_onlineId->m_status != 2, true);
		if (m_onlineId->m_error < 0) {
			ShowAccountError(m_scene, IDParam(RCO_MSG_ONLINE_ID),
					 m_onlineId->m_error, m_onlineId->m_errorBits, NULL);
		}
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button == 1) {
			if (m_onlineId->m_status != 0) {
				wstring emptyMsg;
				SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
				Callback1<int32_t> *onDone =
					new MemberCallback1<OnlineIdScene, int32_t>(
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
		if (result < 0) {
			if (m_onlineId->m_error < 0) {
				ShowAccountError(m_scene, IDParam(RCO_MSG_ONLINE_ID),
						 m_onlineId->m_error, m_onlineId->m_errorBits,
						 NULL);
			} else {
				ShowAccountError(m_scene, IDParam(0U), result, 0, NULL);
			}
			return;
		}
		const wchar_t *val = m_onlineId->c_str();
		Callback0 *onConfirmed = new MemberCallback0<OnlineIdScene>(
			this, &OnlineIdScene::OnConfirmed);
		SignupCommonDialogShow(3, (val != NULL) ? val : L"", m_scene,
				       reinterpret_cast<Callback1<int32_t> *>(onConfirmed));
	}

	void OnConfirmed(void *userData)
	{
		(void)userData;
		Complete(0);
	}

	int32_t m_mode;
	SignupTitleView m_title;
	OnlineIdRow m_onlineIdRow;
	NaviBar m_naviBar;
	OnlineIdField *m_onlineId;
};

/* ---- AccountScene (0x8100a234..0x8100e0a8) ---- */

class AccountScene : public SignupPageScene {
public:
	explicit AccountScene(int32_t step)
		: SignupPageScene(IDParam(RCO_PAGE_ACCOUNT)),
		  m_step(step),
		  m_region(NULL),
		  m_info(NULL),
		  m_scrollBase(NULL)
	{
		m_frames[0] = NULL;
		m_frames[1] = NULL;
		m_frames[2] = NULL;
	}

	virtual ~AccountScene() {}

	Widget *GetOrCreateFrame(int32_t index)
	{
		if (m_frames[index] != NULL)
			return m_frames[index];

		uint32_t titleId = 0;
		uint32_t iconId = 0;
		uint32_t descId = 0;
		if (index == 0) {
			titleId = RCO_MSG_SIGNIN_INFO;
			iconId = RCO_TEX_MAIL;
			descId = RCO_MSG_INFO_INVISIBLE;
		} else if (index == 1) {
			titleId = RCO_MSG_USER_INFO;
			iconId = RCO_TEX_ADDRESS;
			descId = RCO_MSG_INFO_INVISIBLE;
		} else {
			descId = OptInModel::GetSectionTitleRcoId();
		}

		Plugin::TemplateOpenParam openParam;
		if (SignupTemplateOpen(m_scrollBase, IDParam(RCO_TEMPLATE_FRAME), openParam) < 0)
			return NULL;
		Widget *frame = m_scrollBase->FindChild(IDParam(RCO_FRAME), 0);
		if (frame == NULL)
			return NULL;
		m_frames[index] = frame;

		if (titleId != 0 || iconId != 0) {
			Plugin::TemplateOpenParam titleParam;
			if (SignupTemplateOpen(frame, IDParam(RCO_TEMPLATE_FRAME_TITLE),
					       titleParam) >= 0) {
				Widget *iconW = frame->FindChild(IDParam(RCO_FRAME_ICON), 0);
				if (iconW != NULL && iconId != 0) {
					intrusive_ptr<Surface> tex =
						SignupGetTexture(IDParam(iconId));
					iconW->SetTexture(tex);
				}
				Widget *titleW = frame->FindChild(IDParam(RCO_FRAME_TITLE), 0);
				if (titleW != NULL && titleId != 0) {
					const wchar_t *msg = SignupGetString(IDParam(titleId));
					titleW->SetString((msg != NULL) ? wstring(msg) : wstring());
				}
			}
		}

		if (descId != 0) {
			Plugin::TemplateOpenParam descParam;
			if (SignupTemplateOpen(frame, IDParam(RCO_TEMPLATE_FRAME_DESC),
					       descParam) >= 0) {
				Widget *descW = frame->FindChild(IDParam(RCO_FRAME_DESC), 0);
				if (descW != NULL) {
					const wchar_t *msg = SignupGetString(IDParam(descId));
					descW->SetString((msg != NULL) ? wstring(msg) : wstring());
				}
			}
		}

		return frame;
	}

	void OpenLine(Widget *frame)
	{
		Plugin::TemplateOpenParam openParam;
		SignupTemplateOpen(frame, IDParam(RCO_TEMPLATE_LINE), openParam);
	}

	void BuildSignInIdRow()
	{
		bool showErr = ((m_step == 4 || m_step == 5) &&
				m_info->m_credentials.m_signInId.m_error < 0 &&
				m_info->m_credentials.m_signInId.m_status != 2);
		Widget *frame = GetOrCreateFrame(0);
		OpenLine(frame);
		if (showErr) {
			ShowErrorBox(frame, IDParam(RCO_SIGNIN_ID_ERROR),
				     m_info->m_credentials.m_signInId.m_error, 0);
		}
		Callback1<const wchar_t *> *onChanged =
			new MemberCallback1<AccountScene, const wchar_t *>(
				this, &AccountScene::OnSignInIdChanged);
		m_signInIdRow.Setup(frame, &m_info->m_credentials.m_signInId, onChanged, true);
		if (Framework::Instance()->GetLocale() == 12) {
			Widget *nameW = frame->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_NAME), 0);
			if (nameW != NULL) {
				const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_SIGNIN_ID));
				nameW->SetString((msg != NULL) ? wstring(msg) : wstring());
			}
		}
	}

	void BuildPasswordRow()
	{
		bool showErr = ((m_step == 4 || m_step == 5) &&
				m_info->m_credentials.m_password.m_error < 0 &&
				m_info->m_credentials.m_password.m_status != 2);
		Widget *frame = GetOrCreateFrame(0);
		OpenLine(frame);
		if (showErr) {
			ShowErrorBox(frame, IDParam(RCO_PASSWORD_ERROR),
				     m_info->m_credentials.m_password.m_error,
				     m_info->m_credentials.m_password.m_errorBits);
		}
		Callback2<int32_t, const wchar_t *> *onChanged =
			new MemberCallback2<AccountScene, int32_t, const wchar_t *>(
				this, &AccountScene::OnPasswordChanged);
		m_passwordRow.Setup(frame, &m_info->m_credentials.m_password,
				    &m_info->m_credentials.m_confirmPassword,
				    &m_region->m_birthDate, onChanged, true);
	}

	void BuildRrnRow()
	{
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		if ((m_step == 4 || m_step == 5) && m_info->m_postalCode.m_error < 0)
			ShowErrorBox(frame, IDParam(RCO_RRN_ERROR), m_info->m_postalCode.m_error, 0);
		Callback1<const wchar_t *> *onChanged =
			new MemberCallback1<AccountScene, const wchar_t *>(
				this, &AccountScene::OnRrnChanged);
		m_rrnRow.Setup(frame, &m_info->m_postalCode, onChanged, true);
	}

	void BuildFullNameRow()
	{
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		if ((m_step == 4 || m_step == 5) && m_info->m_fullName.m_error < 0)
			ShowErrorBox(frame, IDParam(RCO_NAME_ERROR), m_info->m_fullName.m_error, 0);
		Callback2<int32_t, const wchar_t *> *onChanged =
			new MemberCallback2<AccountScene, int32_t, const wchar_t *>(
				this, &AccountScene::OnFullNameChanged);
		m_fullNameRow.Setup(frame, &m_info->m_fullName, onChanged, true);
	}

	void BuildGenderRow()
	{
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		Callback1<int32_t> *onChanged =
			new MemberCallback1<AccountScene, int32_t>(
				this, &AccountScene::OnGenderChanged);
		m_genderRow.Setup(frame, &m_info->m_gender, onChanged, true);
	}

	void BuildAddressRow()
	{
		Widget *frame = GetOrCreateFrame(1);
		OpenLine(frame);
		if ((m_step == 4 || m_step == 5) && m_info->m_address.m_error < 0) {
			ShowErrorBox(frame, IDParam(RCO_ADDRESS_ERROR),
				     m_info->m_address.m_error, 0);
		}
		Callback2<int32_t, const wchar_t *> *onText =
			new MemberCallback2<AccountScene, int32_t, const wchar_t *>(
				this, &AccountScene::OnAddressTextChanged);
		Callback2<int32_t, int32_t> *onList =
			new MemberCallback2<AccountScene, int32_t, int32_t>(
				this, &AccountScene::OnAddressListChanged);
		Callback0 *onLookup = new MemberCallback0<AccountScene>(
			this, &AccountScene::OnPostalLookupPressed);
		m_addressRow.Setup(frame, &m_info->m_address, onText, onList, onLookup, true);
	}

	void BuildOptInRow()
	{
		Widget *frame = GetOrCreateFrame(2);
		OpenLine(frame);
		Callback2<int32_t, bool> *onChanged =
			new MemberCallback2<AccountScene, int32_t, bool>(
				this, &AccountScene::OnOptInChanged);
		m_optInRow.Setup(frame, &m_info->m_optIn, onChanged, false);
		Plugin::TemplateOpenParam descParam;
		if (SignupTemplateOpen(frame, IDParam(RCO_TEMPLATE_FRAME_DESC),
				       descParam) >= 0) {
			Widget *descW = frame->FindChild(IDParam(RCO_FRAME_DESC), 0);
			if (descW != NULL) {
				const wchar_t *msg = SignupGetString(IDParam(RCO_MSG_PRIVACY_INFO));
				descW->SetString((msg != NULL) ? wstring(msg) : wstring());
			}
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
		if (m_step == 0)
			SignupEventSend(EVENT_ACCOUNT_ENTER_NEW, string());
		else if (m_step == 1)
			SignupEventSend(EVENT_ACCOUNT_ENTER_SIGNIN, string());
		else if (m_step == 2)
			SignupEventSend(EVENT_ACCOUNT_ENTER_USER, string());
		else if (m_step == 3)
			SignupEventSend(EVENT_ACCOUNT_ENTER_EXTRA, string());
		else
			SignupEventSend(EVENT_ACCOUNT_ENTER_EDIT, string());

		m_region = g_signupRegion;
		m_info = g_signupAccountInfo;
		m_title.InitWithStyle(m_scene, 3);

		Callback1<int32_t> *onNav = new MemberCallback1<AccountScene, int32_t>(
			this, &AccountScene::OnNaviPressed);
		m_naviBar.Setup(m_scene, onNav);
		m_naviBar.SetButtonEnabled(1, true, false);
		m_naviBar.SetNextLabel(IDParam(RCO_MSG_OK));
		if ((m_step != 0 && m_step != 4) || m_info->m_mode == 2) {
			m_naviBar.SetButtonEnabled(0, true, false);
			if (m_step != 0 && m_step != 4)
				m_naviBar.SetBackLabel(IDParam(RCO_MSG_CANCEL));
		}

		m_scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if ((m_step == 4 || m_step == 5) && m_scrollBase != NULL) {
			Plugin::TemplateOpenParam openParam;
			SignupTemplateOpen(m_scrollBase, IDParam(RCO_TEMPLATE_EDIT_ERROR_DESC),
					   openParam);
		}

		for (list<int32_t>::iterator it = m_info->m_steps.begin();
		     it != m_info->m_steps.end(); ++it) {
			switch (*it) {
			case 3: BuildRrnRow(); break;
			case 5: BuildSignInIdRow(); break;
			case 6: BuildPasswordRow(); break;
			case 7: BuildFullNameRow(); break;
			case 8: BuildGenderRow(); break;
			case 9: BuildAddressRow(); break;
			case 10: BuildOptInRow(); break;
			default: break;
			}
		}

		UpdateNextEnabled(false);
	}

	virtual void Finish()
	{
		if (m_step != 0 && m_step != 4 && g_signupAccountInfoBackup != NULL) {
			if (m_result == 0) {
				delete g_signupAccountInfoBackup;
				g_signupAccountInfoBackup = NULL;
			} else if (m_result != 3 && m_result != 5) {
				delete g_signupAccountInfo;
				g_signupAccountInfo = g_signupAccountInfoBackup;
				g_signupAccountInfoBackup = NULL;
			}
		}
		SignupPageScene::Finish();
	}

	void OnSignInIdChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		AccountCredentials &credentials = m_info->m_credentials;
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
		if (credentials.m_signInId.m_error < 0) {
			ShowAccountError(m_scene, IDParam(RCO_MSG_SIGNIN_ID),
					 credentials.m_signInId.m_error, 0, NULL);
		} else if (credentials.m_password.m_errorBits & 0x20U) {
			const int32_t passwordMatchesSignInId = static_cast<int32_t>(0x81000006U);
			ShowAccountError(m_scene, IDParam(RCO_MSG_PASSWORD),
					 passwordMatchesSignInId, 0, NULL);
		} else if (!credentials.m_signInId.Equals(previous)) {
			SignupCommonDialogShow(4, credentials.m_signInId.m_buf, m_scene, NULL);
		}
	}

	void OnPasswordChanged(int32_t slot, const wchar_t *text, void *userData)
	{
		(void)userData;
		if (slot == 0)
			m_info->m_credentials.m_password.SetWide(text);
		else
			m_info->m_credentials.m_confirmPassword.SetWide(text);
		m_passwordRow.Refresh();
		UpdateNextEnabled(true);
		if (m_info->m_credentials.m_password.m_error < 0) {
			ShowAccountError(m_scene,
					 IDParam((slot == 0) ? RCO_MSG_PASSWORD : RCO_MSG_PW_REENTER),
					 m_info->m_credentials.m_password.m_error,
					 m_info->m_credentials.m_password.m_errorBits, NULL);
		}
	}

	void OnRrnChanged(const wchar_t *text, void *userData)
	{
		(void)userData;
		m_info->m_postalCode.SetCode(text);
		m_rrnRow.Refresh();
		UpdateNextEnabled(true);
		if (m_info->m_postalCode.m_error < 0) {
			ShowAccountError(m_scene, IDParam(RCO_MSG_RRN_KR),
					 m_info->m_postalCode.m_error, 0, NULL);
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
		m_info->m_gender.SetSelectedIndex(index);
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
		if (fieldIndex == 5 && g_requirePostalCode) {
			AddressFieldBase *postal = m_info->m_address.GetField(5);
			if (postal != NULL && !postal->IsEmpty()) {
				AddressFieldBase *cityField = m_info->m_address.GetField(4);
				AddressFieldBase *stateField = m_info->m_address.GetField(3);
				AddressFieldBase *line1Field = m_info->m_address.GetField(0);
				if ((cityField == NULL || cityField->IsEmpty()) &&
				    (stateField == NULL || stateField->IsEmpty()) &&
				    (line1Field == NULL || line1Field->IsEmpty())) {
					wstring emptyMsg;
					SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
					Callback1<int32_t> *onDone =
						new MemberCallback1<AccountScene, int32_t>(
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
		if (field == NULL || field->IsEmpty())
			return;
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		Callback1<int32_t> *onDone = new MemberCallback1<AccountScene, int32_t>(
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
		Widget *scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = target->GetPos(0, scrollBase, zero);
		const math::v4 *targetSize = target->GetSize(0);
		const math::v4 *viewSize = m_scene->GetSize(0);
		const math::v4 *baseSize = scrollBase->GetSize(0);

		float targetY = pos.extract_y() - targetSize->extract_y();
		float upper = (viewSize->extract_y() * 0.5f) - baseSize->extract_y();
		if (upper > targetY)
			targetY = upper;
		float lower = viewSize->extract_y() * -0.5f;
		if (lower > targetY)
			lower = targetY;

		Timer *timer = new Timer(200.0f);
		static_cast<ScrollViewBase *>(m_scene)->SetViewFocus(
			math::v2(0.0f, lower), timer, true, true);
	}

	virtual void OnNaviPressed(int32_t button, void *userData)
	{
		(void)userData;
		if (button != 1) {
			SignupPageScene::OnNaviPressed(button, userData);
			return;
		}
		if (!m_info->HasNoErrors()) {
			string empty;
			IDParam titleId(0U);
			Widget *target = NULL;
			int32_t errorCode = 0;
			uint32_t detailFlags = 0;
			if (!m_info->m_credentials.HasNoErrors()) {
				if (m_info->m_credentials.m_signInId.m_status == 2) {
					titleId = IDParam(RCO_MSG_SIGNIN_ID);
					target = m_signInIdRow.m_container;
					errorCode = m_info->m_credentials.m_signInId.m_error;
				} else if (m_info->m_credentials.m_password.m_status == 2) {
					titleId = IDParam(RCO_MSG_PASSWORD);
					target = m_passwordRow.GetPasswordBaseWidget(0);
					errorCode = m_info->m_credentials.m_password.m_error;
					detailFlags = m_info->m_credentials.m_password.m_errorBits;
				} else if (m_info->m_credentials.m_confirmPassword.m_status == 1) {
					titleId = IDParam(RCO_MSG_PW_REENTER);
					target = m_passwordRow.GetPasswordBaseWidget(1);
					errorCode = m_info->m_credentials.m_confirmPassword.m_error;
				}
			} else if (m_info->m_postalCode.m_status == 2) {
				titleId = IDParam(RCO_MSG_RRN_KR);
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
		wstring emptyMsg;
		SignupCommonDialogShow(1, emptyMsg.c_str(), m_scene, NULL);
		m_info->m_extraSteps.clear();
		Callback1<int32_t> *onDone = new MemberCallback1<AccountScene, int32_t>(
			this, &AccountScene::OnCheckSignInDone);
		SignupTaskStart(new Commerce2CheckSignInOnlineTask(onDone));
	}

	void OnCheckSignInDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result == SIGNUP_ERR_SIGNIN_LOGOUT) {
			Callback1<int32_t> *onDone = new MemberCallback1<AccountScene, int32_t>(
				this, &AccountScene::OnLogoutDone,
				reinterpret_cast<void *>(result));
			SignupTaskStart(new SignupCommerce2LogoutTask(onDone));
			return;
		}
		if (result >= 0) {
			Callback1<int32_t> *onDone = new MemberCallback1<AccountScene, int32_t>(
				this, &AccountScene::OnVerifyCredsDone);
			SignupTaskStart(new Commerce2VerifyCredentialsTask(onDone));
			return;
		}
		Callback0 *onClosed = new MemberCallback0<AccountScene>(
			this, &AccountScene::OnErrorClosed);
		ShowAccountError(m_scene, IDParam(0U), result, 0, onClosed);
	}

	void OnVerifyCredsDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone = new MemberCallback1<AccountScene, int32_t>(
				this, &AccountScene::OnSetSecDone);
			SignupTaskStart(new Commerce2SetSecQuestionTask(onDone));
			return;
		}
		Callback0 *onClosed = new MemberCallback0<AccountScene>(
			this, &AccountScene::OnErrorClosed);
		ShowAccountError(m_scene, IDParam(0U), result, 0, onClosed);
	}

	void OnSetSecDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone = new MemberCallback1<AccountScene, int32_t>(
				this, &AccountScene::OnSetAddressDone);
			SignupTaskStart(new Commerce2SetAddressTask(onDone));
			return;
		}
		Callback0 *onClosed = new MemberCallback0<AccountScene>(
			this, &AccountScene::OnErrorClosed);
		ShowAccountError(m_scene, IDParam(0U), result, 0, onClosed);
	}

	void OnSetAddressDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			Callback1<int32_t> *onDone = new MemberCallback1<AccountScene, int32_t>(
				this, &AccountScene::OnSetOptInDone);
			SignupTaskStart(new Commerce2SetOptInTask(onDone));
			return;
		}
		Callback0 *onClosed = new MemberCallback0<AccountScene>(
			this, &AccountScene::OnErrorClosed);
		ShowAccountError(m_scene, IDParam(0U), result, 0, onClosed);
	}

	void OnSetOptInDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result >= 0) {
			SignupCommonDialogDismiss(-2);
			if (m_info->m_extraSteps.size() != 0) {
				SignupScrollEntry entry;
				entry.kind = 0;
				entry.posY = 0.0f;
				g_signupScrollHistory.push_back(entry);
				Complete(5);
			} else {
				Complete(0);
			}
			return;
		}
		Callback0 *onClosed = new MemberCallback0<AccountScene>(
			this, &AccountScene::OnErrorClosed);
		ShowAccountError(m_scene, IDParam(0U), result, 0, onClosed);
	}

	void OnLogoutDone(int32_t unused, void *userData)
	{
		(void)unused;
		int32_t errorCode = reinterpret_cast<int32_t>(userData);
		Callback0 *onClosed = new MemberCallback0<AccountScene>(
			this, &AccountScene::OnLogoutErrorClosed);
		ShowAccountError(m_scene, IDParam(0U), errorCode, 0, onClosed);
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
	Widget *m_scrollBase;
	Widget *m_frames[3];
};

/* ---- Scene factories ---- */

SignupScene *CreateConfirmScene()
{
	return new ConfirmScene();
}

SignupScene *CreateAccountScene(int32_t step)
{
	return new AccountScene(step);
}

SignupScene *CreateOnlineIdScene(int32_t mode)
{
	return new OnlineIdScene(mode);
}
