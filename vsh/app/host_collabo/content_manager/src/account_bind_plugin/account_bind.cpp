/*
 * account_bind.cpp: Account-link check orchestration and error dialogs for
 * SceContentManager account_bind_plugin.
 * Sony path: vsh/app/host_collabo/content_manager/src/account_bind_plugin/account_bind.cpp
 * 3.650.011-TOOL: 0x810140EC..0x81015446
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <common/char_encoding.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <std/string.h>
#include <std/string>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "account_bind_plugin.h"

using namespace paf;

static const char *kAccountBindSourcePath =
	"W:\\Build\\" CM_BUILD_ID
	"\\vsh\\app\\host_collabo\\content_manager\\src\\account_bind_plugin\\account_bind.cpp";

static inline __attribute__((always_inline)) const char *abBasename(const char *path)
{
	return CM_BASENAME(path);
}

/* Status codes reported via AccountBindResult::status */
#define AB_STATUS_OK				0
#define AB_STATUS_ERROR				(-1)
#define AB_STATUS_CONNECTION_ERROR		(-2)
#define AB_STATUS_BIND_REQUIRED			(-3)
#define AB_STATUS_INVALID_COUNTRY		(-4)

/* Wizard callback statuses */
#define AB_WIZARD_OK				0
#define AB_WIZARD_CANCEL			(-1)
#define AB_WIZARD_CONNECTION_ERROR		(-2)
#define AB_WIZARD_BIND_ERROR			(-3)
#define AB_WIZARD_PSN_ERROR			(-4)
#define AB_WIZARD_INVALID_COUNTRY_CANCEL	(-5)
#define AB_WIZARD_INVALID_COUNTRY		(-6)

#define AB_HOST_KIND_PS3			1
#define AB_HOST_KIND_PC				2

#define AB_ERROR_PSN_ACCESS_RESTRICTED		((int)0x80106427)
#define AB_ERROR_HOST_SIGNED_OUT		((int)0x80106004)
#define AB_ERROR_PC_DISCONNECTED		((int)0x8054001F)
#define AB_ERROR_PS3_DISCONNECTED		((int)0x80540020)
#define AB_ERROR_PC_DB_ERROR			((int)0x80540022)
#define AB_ERROR_PC_CMA_GUIDE_1			((int)0x80540028)
#define AB_ERROR_PC_CMA_GUIDE_2			((int)0x8054002A)
#define AB_ERROR_MTP_DISCONNECTED		((int)0x80540105)

#define RCO_ID_MSG_WAIT				0x632B6733u
#define RCO_ID_MSG_ERROR_OCCURRED		0xC51AA4A4u
#define RCO_ID_MSG_PS3_SIGN_IN			0xC9A65752u
#define RCO_ID_MSG_NEED_SEN_ACCOUNT		0x0A34576Cu
#define RCO_ID_MSG_MUST_LINK_ACCOUNT		0x30F128D7u
#define RCO_ID_MSG_PS3_DISCONNECTED		0xE6446368u
#define RCO_ID_MSG_PS3_SIGNED_OUT_PSN		0xFC667251u
#define RCO_ID_MSG_PC_DISCONNECTED		0x4CC21C81u
#define RCO_ID_MSG_PC_DB_ERROR			0xEF8264A0u
#define RCO_ID_MSG_START_CMA_GUIDE2		0xB28EEB5Du
#define RCO_ID_MSG_PSN_ACCESS_RESTRICTED	0xF3B1ACFEu
#define RCO_ID_MSG_UNAVAILABLE_COUNTRY		0x546E63C5u
#define RCO_ID_TEMPLATE_MISMATCH		0xD0231E20u
#define RCO_ID_BOX_MISMATCH			0x85AD8E99u
#define RCO_ID_TEXT_SIGNIN_ID_VALUE		0xAE7C065Cu
#define RCO_ID_TEXT_SIGNIN_ID_LABEL		0x7F577DF8u

static inline __attribute__((always_inline)) IDParam cmIdParam(uint32_t idHash)
{
	return IDParam(idHash);
}

static inline ui::Text *findTextWidget(ui::Widget *root, uint32_t idHash)
{
	ui::Widget *w = root->FindChild(cmIdParam(idHash), 0);
	if (w != NULL && w->IsInherit(ui::Text::TypeName()))
		return static_cast<ui::Text *>(w);
	return NULL;
}

AccountBind::AccountBind(Plugin *plugin)
	: m_callback(NULL),
	  m_userData(NULL),
	  m_plugin(plugin),
	  m_wizardUi(NULL),
	  m_dialogId(-1)
{
	m_result.status = 0;
	m_result.errorCode = 0;
	m_result.hostKind = 0;
	m_result.bindState = 0;
}

AccountBind::~AccountBind()
{
}

void AccountBind::Start(AccountBindCallback callback, void *userData)
{
	m_callback = callback;
	m_userData = userData;
	m_result.status = 0;
	m_result.errorCode = 0;
	m_result.hostKind = 0;
	m_result.bindState = 0;
	ShowWaitDialog();
	mtpStartAccountLinkCheck(
		reinterpret_cast<void (*)(const AccountLinkCheckResult *, void *)>(OnLinkCheckDone),
		this);
}

void AccountBind::Stop()
{
	m_callback = NULL;
	m_userData = NULL;
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	if (m_wizardUi != NULL) {
		m_wizardUi->Finish();
		delete m_wizardUi;
		m_wizardUi = NULL;
	}
	mtpJobQueueCancelAll();
}

void AccountBind::ShowWaitDialog()
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}

	const wchar_t *msg = m_plugin->GetString(cmIdParam(RCO_ID_MSG_WAIT));
	wstring text;
	if (msg != NULL)
		text.assign(msg);
	wstring heading;
	m_dialogId = SceCommonGuiDialog_FA31832E(m_plugin, heading, text,
						 &SceCommonGuiDialog_2A68B4A4, NULL);
}

void AccountBind::ShowMessageDialog(const IDParam &msgId, const wchar_t *suffix)
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}

	const wchar_t *msg = m_plugin->GetString(msgId);
	wstring text;
	if (msg != NULL)
		text.assign(msg);
	if (suffix != NULL)
		text.append(suffix);

	DialogHandler *handler = new DialogHandler(this);
	wstring heading;
	m_dialogId = SceCommonGuiDialog_FA31832E(m_plugin, heading, text,
						 &SceCommonGuiDialog_AF75CA6D, handler);
}

void AccountBind::ShowErrorDialog(const IDParam &msgId, int errorCode)
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}

	CommonGuiMessageDialogParam param;
	param.type = errorCode;
	param.option.flags = 0;
	param.buttonType = -2;
	param.buttonCount = 2;
	param.messageId = msgId.m_idhash;
	param.defaultButton = 1;
	param.cancelButton = 0;

	DialogHandler *handler = new DialogHandler(this);
	m_dialogId = SceCommonGuiDialog_A6422883(m_plugin, &param, handler, NULL);
}

void AccountBind::ShowMismatchDialog(const string &localSignInId)
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}

	wstring text;
	text.assign(L"");
	DialogHandler *handler = new DialogHandler(this);
	wstring heading;
	m_dialogId = SceCommonGuiDialog_FA31832E(m_plugin, heading, text,
						 &SceCommonGuiDialog_1424609E, handler);

	ui::Widget *frame = SceCommonGuiDialog_8947FC23(m_dialogId, 4);
	ui::Widget *container = SceCommonGuiDialog_8947FC23(m_dialogId, 10);
	if (frame == NULL || container == NULL)
		return;

	Plugin *plugin = Plugin::Find("account_bind_plugin");
	Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(container, cmIdParam(RCO_ID_TEMPLATE_MISMATCH), openParam);

	ui::Widget *box = container->FindChild(cmIdParam(RCO_ID_BOX_MISMATCH), 0);
	math::v4 boxSize = *box->GetSize(0);
	boxSize.set_x(frame->GetSize(0)->extract_x() - 100.0f);
	box->SetSize(boxSize);

	ui::Text *valueText = findTextWidget(box, RCO_ID_TEXT_SIGNIN_ID_VALUE);
	wstring valueWide;
	common::Utf8ToUtf16(localSignInId, &valueWide, 0);
	valueText->SetString(valueWide);

	ui::Text *labelText = findTextWidget(box, RCO_ID_TEXT_SIGNIN_ID_LABEL);
	labelText->AddEventListener(ui::Handler::CB_STATE_READY,
				    new ui::EventCBListener(OnMismatchLabelLayout, valueText));
}

void AccountBind::HandleLinkCheckResult(const LinkCheckResult *result)
{
	m_result.status = AB_STATUS_OK;
	m_result.errorCode = 0;

	if (result->status != 0) {
		m_result.status = AB_STATUS_CONNECTION_ERROR;
		m_result.errorCode = result->errorCode;
		m_result.hostKind = 0;
		m_result.bindState = 0;
		thread::CallQueue::main_thread_callqueue.Enqueue("notify", OnNotifyCallback, this);
		return;
	}

	m_result.hostKind = result->hostKind;
	m_result.bindState = result->localAccount.isBound ? 2 : 1;

	if (result->hostKind == AB_HOST_KIND_PS3) {
		if (result->localAccount.isBound) {
			if (result->hostAccount.hasAccount && result->hostAccount.isOnlineUser &&
			    result->hostAccount.accountId == result->localAccount.accountId) {
				m_result.status = AB_STATUS_OK;
				thread::CallQueue::main_thread_callqueue.Enqueue(
					"notify", OnNotifyCallback, this);
			} else {
				m_result.status = AB_STATUS_BIND_REQUIRED;
				string localId(result->localAccount.signInId);
				ShowMismatchDialog(localId);
			}
			return;
		}

		if (!result->hostAccount.hasAccount) {
			m_result.status = AB_STATUS_BIND_REQUIRED;
			ShowMessageDialog(cmIdParam(RCO_ID_MSG_NEED_SEN_ACCOUNT), NULL);
			return;
		}

		if (!result->hostAccount.isOnlineUser) {
			m_result.status = AB_STATUS_BIND_REQUIRED;
			ShowMessageDialog(cmIdParam(RCO_ID_MSG_PS3_SIGN_IN), NULL);
			return;
		}

		if (result->interfaceKind == 2)
			m_wizardUi = new AccountBindPs3SignUp(result->hostAccount);
		else
			m_wizardUi = new AccountBindPs3SignIn(result->hostAccount);

		if (m_wizardUi != NULL) {
			m_wizardUi->SetCallback(OnWizardDone, this);
			m_wizardUi->Start();
		}
		return;
	}

	if (result->hostKind == AB_HOST_KIND_PC) {
		if (result->localAccount.isBound) {
			m_result.status = AB_STATUS_OK;
			thread::CallQueue::main_thread_callqueue.Enqueue(
				"notify", OnNotifyCallback, this);
			return;
		}

		if (result->interfaceKind == 2)
			m_wizardUi = new AccountBindPcSignUp();
		else
			m_wizardUi = new AccountBindPcSignIn();

		if (m_wizardUi != NULL) {
			m_wizardUi->SetCallback(OnWizardDone, this);
			m_wizardUi->Start();
		}
	}
}

void AccountBind::OnLinkCheckDone(const void *result, void *userData)
{
	AccountBind *self = static_cast<AccountBind *>(userData);
	if (self == NULL)
		return;

	if (self->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_dialogId);
		self->m_dialogId = -1;
	}
	self->HandleLinkCheckResult(static_cast<const LinkCheckResult *>(result));
}

void AccountBind::HandleWizardResult(const AccountBindWizardResult *result)
{
	IDParam msgId(0u);
	int errCode = 0;

	switch (result->status) {
	case AB_WIZARD_OK:
		m_result.bindState = 2;
		m_result.status = AB_STATUS_OK;
		thread::CallQueue::main_thread_callqueue.Enqueue("notify", OnNotifyCallback, this);
		return;

	case AB_WIZARD_CANCEL:
		if (m_result.hostKind == AB_HOST_KIND_PS3) {
			m_result.status = AB_STATUS_BIND_REQUIRED;
			msgId.m_idhash = RCO_ID_MSG_MUST_LINK_ACCOUNT;
			ShowMessageDialog(msgId, NULL);
			return;
		}
		m_result.status = AB_STATUS_BIND_REQUIRED;
		thread::CallQueue::main_thread_callqueue.Enqueue("notify", OnNotifyCallback, this);
		return;

	case AB_WIZARD_CONNECTION_ERROR:
		sceClibPrintf("%s %s():%d ", abBasename(kAccountBindSourcePath),
			      "onBindUiDone", 313);
		sceClibPrintf("ConnectionError.\n");
		m_result.status = AB_STATUS_CONNECTION_ERROR;
		errCode = result->errorCode;
		if (m_result.hostKind == AB_HOST_KIND_PS3) {
			if (errCode == AB_ERROR_MTP_DISCONNECTED ||
			    errCode == AB_ERROR_PS3_DISCONNECTED) {
				msgId.m_idhash = RCO_ID_MSG_PS3_DISCONNECTED;
				ShowMessageDialog(msgId, NULL);
				return;
			}
			if (errCode == AB_ERROR_HOST_SIGNED_OUT) {
				msgId.m_idhash = RCO_ID_MSG_PS3_SIGNED_OUT_PSN;
				ShowMessageDialog(msgId, NULL);
				return;
			}
			msgId.m_idhash = RCO_ID_MSG_ERROR_OCCURRED;
		} else {
			switch (errCode) {
			case AB_ERROR_PC_DISCONNECTED:
				msgId.m_idhash = RCO_ID_MSG_PC_DISCONNECTED;
				ShowMessageDialog(msgId, NULL);
				return;
			case AB_ERROR_PC_DB_ERROR:
				msgId.m_idhash = RCO_ID_MSG_PC_DB_ERROR;
				ShowMessageDialog(msgId, NULL);
				return;
			case AB_ERROR_PC_CMA_GUIDE_1:
			case AB_ERROR_PC_CMA_GUIDE_2:
				msgId.m_idhash = RCO_ID_MSG_START_CMA_GUIDE2;
				ShowMessageDialog(msgId, NULL);
				return;
			default:
				msgId.m_idhash = RCO_ID_MSG_ERROR_OCCURRED;
				break;
			}
		}
		break;

	case AB_WIZARD_BIND_ERROR:
		sceClibPrintf("%s %s():%d ", abBasename(kAccountBindSourcePath),
			      "onBindUiDone", 306);
		sceClibPrintf("BindError.\n");
		m_result.status = AB_STATUS_ERROR;
		errCode = result->errorCode;
		msgId.m_idhash = RCO_ID_MSG_ERROR_OCCURRED;
		break;

	case AB_WIZARD_PSN_ERROR:
		sceClibPrintf("%s %s():%d ", abBasename(kAccountBindSourcePath),
			      "onBindUiDone", 358);
		sceClibPrintf("PSN Error.\n");
		errCode = result->errorCode;
		msgId.m_idhash = RCO_ID_MSG_ERROR_OCCURRED;
		if (errCode == AB_ERROR_PSN_ACCESS_RESTRICTED) {
			msgId.m_idhash = RCO_ID_MSG_PSN_ACCESS_RESTRICTED;
			errCode = 0;
		}
		break;

	case AB_WIZARD_INVALID_COUNTRY_CANCEL:
		m_result.bindState = 2;
		m_result.status = AB_STATUS_INVALID_COUNTRY;
		thread::CallQueue::main_thread_callqueue.Enqueue("notify", OnNotifyCallback, this);
		return;

	case AB_WIZARD_INVALID_COUNTRY:
		sceClibPrintf("%s %s():%d ", abBasename(kAccountBindSourcePath),
			      "onBindUiDone", 372);
		sceClibPrintf("Invalid Country.\n");
		m_result.status = AB_STATUS_ERROR;
		msgId.m_idhash = RCO_ID_MSG_UNAVAILABLE_COUNTRY;
		ShowMessageDialog(msgId, NULL);
		return;

	default:
		return;
	}

	if (errCode != 0)
		ShowErrorDialog(msgId, errCode);
	else
		ShowMessageDialog(msgId, NULL);
}

void AccountBind::OnWizardDone(const AccountBindWizardResult *result, void *userData)
{
	AccountBind *self = static_cast<AccountBind *>(userData);
	if (self != NULL)
		self->HandleWizardResult(result);
}

void AccountBind::OnMismatchLabelLayout(int32_t eventCode, ui::Handler *handler,
					ui::Event *event, void *userData)
{
	(void)eventCode;
	(void)event;

	ui::Widget *labelWidget = static_cast<ui::Widget *>(handler);
	ui::Widget *valueWidget = static_cast<ui::Widget *>(userData);
	ui::Widget *parent = labelWidget->m_parent;
	ui::Box *box = (parent != NULL && parent->IsInherit(ui::Box::TypeName()))
			       ? static_cast<ui::Box *>(parent)
			       : NULL;

	float boxWidth = box->GetSize(0)->extract_x();
	float spacing = box->GetLayoutVars().space;
	float maxLabelWidth = (boxWidth - spacing) * 0.5f;
	float labelWidth = labelWidget->GetSize(0)->extract_x();

	if (labelWidth > maxLabelWidth) {
		labelWidth = maxLabelWidth;
		labelWidget->SetAdjust(0, labelWidget->m_adjust_y, labelWidget->m_adjust_z);
		math::v4 labelSize = *labelWidget->GetSize(0);
		labelSize.set_x(labelWidth);
		labelWidget->SetSize(labelSize);
	}

	math::v4 valueSize = *valueWidget->GetSize(0);
	valueSize.set_x((boxWidth - labelWidth) - spacing);
	valueWidget->SetSize(valueSize);
}

void AccountBind::NotifyAndCleanup()
{
	if (m_callback != NULL)
		m_callback(&m_result, m_userData);

	m_callback = NULL;
	m_userData = NULL;
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	if (m_wizardUi != NULL) {
		m_wizardUi->Finish();
		delete m_wizardUi;
		m_wizardUi = NULL;
	}
	mtpJobQueueCancelAll();
}

void AccountBind::OnNotifyCallback(void *userData)
{
	AccountBind *self = static_cast<AccountBind *>(userData);
	if (self != NULL)
		self->NotifyAndCleanup();
}

void AccountBind::DialogHandler::operator()(SceInt32 dialogId, SceInt32 button)
{
	(void)dialogId;
	(void)button;

	if (m_owner == NULL)
		return;
	if (m_owner->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_owner->m_dialogId);
		m_owner->m_dialogId = -1;
	}
	thread::CallQueue::main_thread_callqueue.Enqueue("notify", OnNotifyCallback, m_owner);
}
