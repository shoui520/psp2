/*
 * account_bind_wizard.cpp: Wizard UI pages for linking a Sony Entertainment Network
 * account over PC or PS3 (account_bind_plugin).
 * Sony path: vsh/app/host_collabo/content_manager/src/account_bind_plugin/
 * 3.650.011-TOOL: 0x810168DA..0x8101B5AA
 */
#include <stddef.h>
#include <stdlib.h>
#include <scetypes.h>
#include <framework.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/core/environment.h>
#include <std/string.h>
#include <std/string>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "account_bind_plugin.h"

using namespace paf;

/* Wizard callback statuses reported via AccountBindWizardResult::status */
#define AB_WIZARD_OK				0
#define AB_WIZARD_CANCEL			(-1)
#define AB_WIZARD_CONNECTION_ERROR		(-2)
#define AB_WIZARD_BIND_ERROR			(-3)
#define AB_WIZARD_PSN_ERROR			(-4)
#define AB_WIZARD_INVALID_COUNTRY_CANCEL	(-5)
#define AB_WIZARD_INVALID_COUNTRY		(-6)

/* Bind job statuses reported via AccountBindJobResult::status */
#define AB_JOB_RESULT_OK			0
#define AB_JOB_RESULT_WRONG_PASSWORD		(-1)
#define AB_JOB_RESULT_CONNECTION_ERROR		(-2)
#define AB_JOB_RESULT_BIND_ERROR		(-3)
#define AB_JOB_RESULT_PSN_ERROR			(-4)
#define AB_JOB_RESULT_INVALID_COUNTRY		(-5)

#define AB_BIND_MODE_PS3			1
#define AB_BIND_MODE_PC				2

#define AB_BUSY_MIN_MS				1500.0f
#define AB_SIGNIN_ROW_WIDTH			832.0f

/* PSN / account errors returned from PC sign-in */
#define AB_ERR_PSN_CLOSED			((int)0x80106400)
#define AB_ERR_PSN_MAINTENANCE_1		((int)0x80106401)
#define AB_ERR_PSN_BUSY				((int)0x80106402)
#define AB_ERR_PSN_MAINTENANCE_2		((int)0x80106403)
#define AB_ERR_WRONG_SIGNIN_ID_PW		((int)0x80106421)
#define AB_ERR_PSN_ACCESS_RESTRICTED		((int)0x80106427)
#define AB_ERR_ACCOUNT_BANNED_1			((int)0x80106430)
#define AB_ERR_ACCOUNT_BANNED_2			((int)0x80106431)
#define AB_ERR_SIGNIN_REQUIRED_1		((int)0x80106432)
#define AB_ERR_SIGNIN_REQUIRED_2		((int)0x80106440)
#define AB_ERR_CANNOT_USE_PSN			((int)0x80106441)
#define AB_ERR_NEED_TOSUA_SUBACCOUNT		((int)0x8010644F)
#define AB_ERR_SIGNIN_REQUIRED_3		((int)0x80106460)

/* Host network errors returned from PC sign-in */
#define AB_ERR_PC_OFFLINE			((int)0x80540016)
#define AB_ERR_SERVER_TIMEOUT_1			((int)0x80540017)
#define AB_ERR_SERVER_TIMEOUT_2			((int)0x80540018)
#define AB_ERR_SERVER_MAINTENANCE		((int)0x80540019)

/* RCO IDs from account_bind_plugin.xml / common_resource */
#define RCO_ID_TEMPLATE_TOOLBAR			0xF1B9232Du
#define RCO_ID_PLANE_TOOLBAR			0x772A9311u
#define RCO_ID_BUTTON_TOOLBAR_CANCEL		0x227AC2B0u
#define RCO_ID_BUTTON_TOOLBAR_LINK		0x1049674Cu
#define RCO_ID_BUTTON_TOOLBAR_NEXT		0x836D5F98u
#define RCO_ID_BUTTON_TOOLBAR_SIGNUP		0x0A282838u
#define RCO_ID_PAGE_WAIT			0x7B4012B7u
#define RCO_ID_PAGE_PC_INTRO			0xE9D6D424u
#define RCO_ID_PAGE_PC_SIGNIN			0x26355D05u
#define RCO_ID_PAGE_PS3_CONFIRM			0xDA5E8A96u
#define RCO_ID_PAGE_PS3_SIGNIN			0x93983F54u
#define RCO_ID_PAGE_SIGNUP_PC			0xBAFA34DFu
#define RCO_ID_PAGE_SIGNUP_PS3			0x81C480D2u
#define RCO_ID_BUSY				0xE18A89F9u
#define RCO_ID_SIGNIN_INPUT_1			0x9FB3FBC9u
#define RCO_ID_SIGNIN_INPUT_2			0x1B42B9DEu
#define RCO_ID_TEXT_SIGNIN_ID_LABEL		0x7F577DF8u
#define RCO_ID_TEXT_SIGNIN_ID_VALUE		0xAE7C065Cu

#define RCO_ID_MSG_ERROR_OCCURRED		0xC51AA4A4u
#define RCO_ID_MSG_ERROR_PSN_CLOSED		0x31B24123u
#define RCO_ID_MSG_ERROR_PSN_BUSY		0x72A1B782u
#define RCO_ID_MSG_ERROR_PSN_MAINTENANCE	0x43E94314u
#define RCO_ID_MSG_ERROR_WRONG_SIGNIN_ID_PW	0xD7D2840Bu
#define RCO_ID_MSG_ERROR_ACCOUNT_BANNED		0x6FF4BFE4u
#define RCO_ID_MSG_ERROR_CANNOT_USE_PSN		0x079BB341u
#define RCO_ID_MSG_ERROR_NEED_TOSUA_SUBACCOUNT	0xFB8F2D1Cu
#define RCO_ID_MSG_ERROR_SIGNIN_FIRST		0x5F75FF0Du
#define RCO_ID_MSG_CONNECT_PC_INTERNET		0x599658E5u
#define RCO_ID_MSG_ERROR_SERVER_TIMEOUT		0xADAF0EBAu
#define RCO_ID_MSG_ERROR_SERVER_MAINTENANCE	0xCFA85A67u
#define RCO_ID_MSG_PASSWORD_INCORRECT		0x7398FC27u
#define RCO_ID_MSG_LINK_THIS_ACCOUNT		0xFF7B885Bu

static const wchar_t kSignupUrlSuffix[] = L"\nhttp://signup.playstation.net/";

static inline __attribute__((always_inline)) IDParam cmIdParam(uint32_t idHash)
{
	return IDParam(idHash);
}

template <typename T>
static inline T *findTypedChild(ui::Widget *root, uint32_t idHash)
{
	if (root->FindChild(cmIdParam(idHash), 0) != NULL) {
		ui::Widget *w = root->FindChild(cmIdParam(idHash), 0);
		if (w->IsInherit(T::TypeName()))
			return static_cast<T *>(root->FindChild(cmIdParam(idHash), 0));
	}
	return NULL;
}

static void layoutSignInIdText(int32_t eventCode, ui::Handler *handler,
			       ui::Event *event, void *userData)
{
	(void)eventCode;
	(void)event;

	ui::Widget *label = static_cast<ui::Widget *>(handler);
	ui::Box *box = NULL;
	if (label->m_parent != NULL && label->m_parent->IsInherit(ui::Box::TypeName()))
		box = static_cast<ui::Box *>(label->m_parent);
	ui::Widget *value = static_cast<ui::Widget *>(userData);

	if (value != NULL && box != NULL) {
		float width = (AB_SIGNIN_ROW_WIDTH - label->GetSize(0)->extract_x()) -
			      box->GetLayoutVars().space;
		math::v4 size = *value->GetSize(0);
		size.set_x(width);
		value->SetSize(size);
	}
}

static void layoutSignUpIdText(int32_t eventCode, ui::Handler *handler,
			       ui::Event *event, void *userData)
{
	(void)eventCode;
	(void)event;

	ui::Widget *label = static_cast<ui::Widget *>(handler);
	ui::Box *box = NULL;
	if (label->m_parent != NULL && label->m_parent->IsInherit(ui::Box::TypeName()))
		box = static_cast<ui::Box *>(label->m_parent);
	ui::Widget *value = static_cast<ui::Widget *>(userData);

	if (value != NULL && box != NULL) {
		float width = (AB_SIGNIN_ROW_WIDTH - label->GetSize(0)->extract_x()) -
			      box->GetLayoutVars().space;
		math::v4 size = *value->GetSize(0);
		size.set_x(width);
		value->SetSize(size);
	}
}

static inline __attribute__((always_inline)) void setToolbarButtonVisible(PageToolbar *toolbar, uint32_t idHash, bool show)
{
	if (show)
		toolbar->ShowButton(cmIdParam(idHash));
	else
		toolbar->HideButton(cmIdParam(idHash));
}

/* ============================================================================
 * AccountBindWizardBase
 * ============================================================================ */

AccountBindWizardBase::AccountBindWizardBase()
	: m_wizard(NULL),
	  m_toolbar(NULL),
	  m_dialogId(-1),
	  m_callback(NULL),
	  m_userData(NULL)
{
}

AccountBindWizardBase::~AccountBindWizardBase()
{
}

void AccountBindWizardBase::SetCallback(AccountBindWizardCallback callback, void *userData)
{
	m_callback = callback;
	m_userData = userData;
}

void AccountBindWizardBase::OnPageNotify(PageObservable *sender, int32_t eventCode,
					 const IDParam &pageId)
{
	WizardPage *currentPage = m_wizard->GetCurrentPage();
	if (sender == m_toolbar) {
		if (eventCode != 0 || m_wizard->IsTransitioning())
			return;
		switch (pageId.m_idhash) {
		case RCO_ID_BUTTON_TOOLBAR_SIGNUP:
		case RCO_ID_BUTTON_TOOLBAR_LINK:
		case RCO_ID_BUTTON_TOOLBAR_NEXT:
			OnToolbarNext(currentPage->GetID(), currentPage->GetRoot());
			break;
		case RCO_ID_BUTTON_TOOLBAR_CANCEL:
			OnToolbarCancel(currentPage->GetID(), currentPage->GetRoot());
			break;
		default:
			break;
		}
	} else {
		PageObservable *obs = (currentPage != NULL)
					      ? static_cast<PageObservable *>(currentPage)
					      : NULL;
		if (obs == sender && eventCode == 0)
			OnPageShown(currentPage->GetID(), currentPage->GetRoot());
	}
}

void AccountBindWizardBase::Start()
{
}

void AccountBindWizardBase::Finish()
{
}

void AccountBindWizardBase::OnPageShown(const IDParam &pageId, ui::Widget *root)
{
	(void)pageId;
	(void)root;
}

void AccountBindWizardBase::OnToolbarNext(const IDParam &pageId, ui::Widget *root)
{
	(void)pageId;
	(void)root;
}

void AccountBindWizardBase::OnToolbarCancel(const IDParam &pageId, ui::Widget *root)
{
	(void)pageId;
	(void)root;
}

void AccountBindWizardBase::OnBindJobDone(int result)
{
	(void)result;
}

void AccountBindWizardBase::InitWizardAndToolbar()
{
	if (m_wizard == NULL) {
		m_wizard = PageWizard::GetInstance();
		m_toolbar = new PageToolbar(Plugin::Find("account_bind_plugin"),
					    cmIdParam(RCO_ID_TEMPLATE_TOOLBAR),
					    cmIdParam(RCO_ID_PLANE_TOOLBAR));
		m_toolbar->AddObserver(this);
	}
}

void AccountBindWizardBase::DestroyWizardAndToolbar()
{
	if (m_wizard != NULL) {
		m_toolbar->RemoveObserver(this);
		m_wizard->ClearPages();
		delete m_toolbar;
		m_toolbar = NULL;
		PageWizard::DestroyInstance();
		m_wizard = NULL;
	}
}

void AccountBindWizardBase::InitializeWizard()
{
	if (m_wizard != NULL) {
		PageWizard::InitParam param;
		m_wizard->Initialize(Plugin::Find("account_bind_plugin"), param);
		ui::EntryRange range;
		range.m_first = static_cast<uint32_t>(param.foregroundPriority);
		range.m_last = static_cast<uint32_t>(param.backgroundPriority);
		ScePafWidget_094DF388(Framework::Instance()->GetEnvironmentInstance(), &range);
	}
}

void AccountBindWizardBase::FinalizeWizard()
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	if (m_wizard != NULL)
		m_wizard->Finalize();
}

void AccountBindWizardBase::RegisterPage(const IDParam &pageId)
{
	if (m_wizard != NULL) {
		Plugin *plugin = Plugin::Find("account_bind_plugin");
		Plugin::PageOpenParam openParam;
		WizardPage *page = new WizardPage(plugin, pageId, openParam);
		m_wizard->RegisterPage(page);
		page->AddObserver(this);
	}
}

void AccountBindWizardBase::UnregisterPage(const IDParam &pageId)
{
	if (m_wizard != NULL) {
		WizardPage *page = m_wizard->FindPage(pageId);
		if (page != NULL) {
			page->RemoveObserver(this);
			delete page;
		}
	}
}

void AccountBindWizardBase::BusyTimerCallback(int32_t eventCode, ui::Handler *handler,
					      ui::Event *event, void *userData)
{
	(void)eventCode;
	(void)handler;
	(void)event;

	AccountBindWizardBase *self = static_cast<AccountBindWizardBase *>(userData);
	if (self != NULL)
		self->OnBindJobDone(0);
}

void AccountBindWizardBase::StartBusyIndicator(const IDParam &pageId)
{
	if (m_wizard == NULL)
		return;
	WizardPage *page = m_wizard->FindPage(pageId);
	if (page == NULL)
		return;
	ui::Widget *root = page->GetRoot();
	if (root == NULL)
		return;
	ui::BusyIndicator *busy = findTypedChild<ui::BusyIndicator>(root, RCO_ID_BUSY);
	if (busy != NULL) {
		busy->Start();
		busy->SetTimerListener(ui::Handler::CB_TIMEOUT, AB_BUSY_MIN_MS,
				       new ui::EventCBListener(BusyTimerCallback, this));
	}
}

void AccountBindWizardBase::StopBusyIndicator(const IDParam &pageId)
{
	if (m_wizard == NULL)
		return;
	WizardPage *page = m_wizard->FindPage(pageId);
	if (page == NULL)
		return;
	ui::Widget *root = page->GetRoot();
	if (root == NULL)
		return;
	ui::BusyIndicator *busy = findTypedChild<ui::BusyIndicator>(root, RCO_ID_BUSY);
	if (busy != NULL)
		busy->Stop();
}

void AccountBindWizardBase::DialogHandler::operator()(SceInt32 dialogId, SceInt32 button)
{
	(void)dialogId;
	(void)button;

	if (m_owner != NULL && m_owner->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_owner->m_dialogId);
		m_owner->m_dialogId = -1;
	}
}

void AccountBindWizardBase::ShowMessageDialog(const IDParam &msgId, const wchar_t *suffix)
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}

	Plugin *plugin = Plugin::Find("account_bind_plugin");
	const wchar_t *msg = plugin->GetString(msgId);
	wstring text;
	if (msg != NULL)
		text.assign(msg);
	if (suffix != NULL)
		text.append(suffix);

	DialogHandler *handler = new DialogHandler(this);
	wstring heading;
	m_dialogId = SceCommonGuiDialog_FA31832E(plugin, heading, text,
						 &SceCommonGuiDialog_AF75CA6D, handler);
}

void AccountBindWizardBase::ShowErrorDialog(const IDParam &msgId, int errorCode)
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
	param.defaultButton = 1;
	param.cancelButton = 0;
	param.messageId = msgId.m_idhash;

	Plugin *plugin = Plugin::Find("account_bind_plugin");
	DialogHandler *handler = new DialogHandler(this);
	m_dialogId = SceCommonGuiDialog_A6422883(plugin, &param, handler, NULL);
}

void AccountBindWizardBase::NotifyResult(int status, int errorCode)
{
	if (m_callback != NULL) {
		AccountBindWizardResult res;
		res.status = status;
		res.errorCode = errorCode;
		m_callback(&res, m_userData);
	}
}

/* ============================================================================
 * AccountBindPcSignIn
 * ============================================================================ */

AccountBindPcSignIn::AccountBindPcSignIn()
	: m_jobDone(false),
	  m_timerDone(false)
{
	m_signInId.assign(NULL, 0);
	m_password.assign(NULL, 0);
}

AccountBindPcSignIn::~AccountBindPcSignIn()
{
	Finish();
}

void AccountBindPcSignIn::Finish()
{
	FinalizeWizard();
	UnregisterPage(cmIdParam(RCO_ID_PAGE_WAIT));
	UnregisterPage(cmIdParam(RCO_ID_PAGE_PC_SIGNIN));
	UnregisterPage(cmIdParam(RCO_ID_PAGE_PC_INTRO));
	DestroyWizardAndToolbar();
}

void AccountBindPcSignIn::Start()
{
	m_signInId.assign(NULL, 0);
	m_password.assign(NULL, 0);
	new (&m_jobResult) AccountBindJobResult();

	InitWizardAndToolbar();
	RegisterPage(cmIdParam(RCO_ID_PAGE_PC_INTRO));
	RegisterPage(cmIdParam(RCO_ID_PAGE_PC_SIGNIN));
	RegisterPage(cmIdParam(RCO_ID_PAGE_WAIT));
	InitializeWizard();

	m_toolbar->Create(m_wizard->GetForegroundScene());
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_CANCEL));
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));
	m_toolbar->Show();

	m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_PC_INTRO), PageWizard::TRANSITION_TURN_FORWARD);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, true);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_SIGNUP, false);
}

void AccountBindPcSignIn::UpdateNextButton()
{
	if (m_password.size() != 0 && m_signInId.size() != 0)
		m_toolbar->EnableButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));
	else
		m_toolbar->DisableButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));
}

void AccountBindPcSignIn::OnPageShown(const IDParam &pageId, ui::Widget *root)
{
	switch (pageId.m_idhash) {
	case RCO_ID_PAGE_PC_INTRO: {
		ui::Text *urlText = findTypedChild<ui::Text>(root, RCO_ID_TEXT_SIGNIN_ID_LABEL);
		if (urlText != NULL) {
			wstring url(kSignupUrlSuffix);
			urlText->SetString(url);
		}
		m_signInId.assign(NULL, 0);
		m_password.assign(NULL, 0);
		m_toolbar->EnableButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));
		break;
	}
	case RCO_ID_PAGE_PC_SIGNIN: {
		ui::TextBox *pwBox = findTypedChild<ui::TextBox>(root, RCO_ID_SIGNIN_INPUT_2);
		if (pwBox != NULL) {
			pwBox->m_name.SetID("passwd");
			ui::TextBox::ImeParam ime;
			pwBox->GetImeParam(ime);
			ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *,
								  const wchar_t *, uint32_t)>(
				ScePafWidget_48D5B0D2);
			pwBox->SetImeParam(ime);

			wstring value;
			common::Utf8ToUtf16(m_password, &value, 0);
			pwBox->SetString(value);

			pwBox->DeleteEventCallback(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, NULL, NULL);
			pwBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED,
						new ui::EventCBListener(OnTextBoxEvent, this));
			pwBox->DeleteEventCallback(ui::TextBox::CB_TEXT_BOX_EDIT_END, NULL, NULL);
			pwBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END,
						new ui::EventCBListener(OnTextBoxEvent, this));
			pwBox->m_user_data[0] = NULL;
		}

		ui::TextBox *idBox = findTypedChild<ui::TextBox>(root, RCO_ID_SIGNIN_INPUT_1);
		if (idBox != NULL) {
			idBox->m_name.SetID("id");
			ui::TextBox::ImeParam ime;
			idBox->GetImeParam(ime);
			ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *,
								  const wchar_t *, uint32_t)>(
				ScePafWidget_48D5B0D2);
			idBox->SetImeParam(ime);

			wstring value;
			common::Utf8ToUtf16(m_signInId, &value, 0);
			idBox->SetString(value);

			idBox->DeleteEventCallback(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, NULL, NULL);
			idBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED,
						new ui::EventCBListener(OnTextBoxEvent, this));
			idBox->DeleteEventCallback(ui::TextBox::CB_TEXT_BOX_EDIT_END, NULL, NULL);
			idBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END,
						new ui::EventCBListener(OnTextBoxEvent, this));
			idBox->m_user_data[0] = pwBox;
		}

		UpdateNextButton();
		break;
	}
	case RCO_ID_PAGE_WAIT: {
		m_timerDone = false;
		StartBusyIndicator(cmIdParam(RCO_ID_PAGE_WAIT));
		m_jobDone = false;

		AccountBindJobParam param;
		AccountBindJobParamReset(&param, AB_BIND_MODE_PC);
		AccountBindJobParamSetCredentials(&param, m_signInId.c_str(), m_password.c_str());
		AccountBindStartBindJob(&param, OnJobDoneCallback, this);
		break;
	}
	default:
		break;
	}
}

void AccountBindPcSignIn::OnToolbarNext(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	switch (pageId.m_idhash) {
	case RCO_ID_PAGE_PC_INTRO:
		m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_PC_SIGNIN),
				   PageWizard::TRANSITION_TURN_FORWARD);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
		break;
	case RCO_ID_PAGE_PC_SIGNIN:
		m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_WAIT),
				   PageWizard::TRANSITION_TURN_FORWARD);
		m_toolbar->Hide();
		break;
	default:
		break;
	}
}

void AccountBindPcSignIn::OnToolbarCancel(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	switch (pageId.m_idhash) {
	case RCO_ID_PAGE_PC_INTRO:
		NotifyResult(AB_WIZARD_CANCEL, 0);
		Finish();
		break;
	case RCO_ID_PAGE_PC_SIGNIN:
		m_wizard->PopPage(PageWizard::TRANSITION_TURN_BACKWARD);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
		break;
	default:
		break;
	}
}

void AccountBindPcSignIn::ProcessCompletion()
{
	if (!m_timerDone || !m_jobDone)
		return;

	StopBusyIndicator(cmIdParam(RCO_ID_PAGE_WAIT));

	bool shouldRecover = false;
	switch (m_jobResult.status) {
	case AB_JOB_RESULT_OK:
		NotifyResult(AB_WIZARD_OK, 0);
		Finish();
		break;

	case AB_JOB_RESULT_INVALID_COUNTRY:
		NotifyResult(AB_WIZARD_INVALID_COUNTRY, 0);
		Finish();
		break;

	case AB_JOB_RESULT_BIND_ERROR:
		NotifyResult(AB_WIZARD_BIND_ERROR, m_jobResult.errorCode);
		Finish();
		break;

	case AB_JOB_RESULT_CONNECTION_ERROR:
		NotifyResult(AB_WIZARD_CONNECTION_ERROR, m_jobResult.errorCode);
		Finish();
		break;

	case AB_JOB_RESULT_WRONG_PASSWORD: {
		if (m_jobResult.errorCode == AB_ERR_PSN_ACCESS_RESTRICTED) {
			NotifyResult(AB_WIZARD_PSN_ERROR, m_jobResult.errorCode);
			Finish();
			return;
		}
		IDParam param(0u);
		const wchar_t *suffix = NULL;
		bool showError = false;
		switch (m_jobResult.errorCode) {
		case AB_ERR_PSN_CLOSED:
			param.SetIDHash(RCO_ID_MSG_ERROR_PSN_CLOSED);
			break;
		case AB_ERR_PSN_BUSY:
			param.SetIDHash(RCO_ID_MSG_ERROR_PSN_BUSY);
			break;
		case AB_ERR_PSN_MAINTENANCE_1:
		case AB_ERR_PSN_MAINTENANCE_2:
			param.SetIDHash(RCO_ID_MSG_ERROR_PSN_MAINTENANCE);
			break;
		case AB_ERR_WRONG_SIGNIN_ID_PW:
			param.SetIDHash(RCO_ID_MSG_ERROR_WRONG_SIGNIN_ID_PW);
			break;
		case AB_ERR_ACCOUNT_BANNED_1:
		case AB_ERR_ACCOUNT_BANNED_2:
			param.SetIDHash(RCO_ID_MSG_ERROR_ACCOUNT_BANNED);
			break;
		case AB_ERR_CANNOT_USE_PSN:
			param.SetIDHash(RCO_ID_MSG_ERROR_CANNOT_USE_PSN);
			break;
		case AB_ERR_NEED_TOSUA_SUBACCOUNT:
			param.SetIDHash(RCO_ID_MSG_ERROR_NEED_TOSUA_SUBACCOUNT);
			break;
		case AB_ERR_SIGNIN_REQUIRED_1:
		case AB_ERR_SIGNIN_REQUIRED_2:
		case AB_ERR_SIGNIN_REQUIRED_3:
			param.SetIDHash(RCO_ID_MSG_ERROR_SIGNIN_FIRST);
			suffix = kSignupUrlSuffix;
			break;
		default:
			param.SetIDHash(RCO_ID_MSG_ERROR_OCCURRED);
			if (m_jobResult.errorCode != 0)
				showError = true;
			break;
		}
		if (showError)
			ShowErrorDialog(param, m_jobResult.errorCode);
		else
			ShowMessageDialog(param, suffix);
		shouldRecover = true;
		break;
	}

	case AB_JOB_RESULT_PSN_ERROR: {
		IDParam param(0u);
		bool showError = false;
		switch (m_jobResult.errorCode) {
		case AB_ERR_PC_OFFLINE:
			param.SetIDHash(RCO_ID_MSG_CONNECT_PC_INTERNET);
			break;
		case AB_ERR_SERVER_TIMEOUT_1:
		case AB_ERR_SERVER_TIMEOUT_2:
			param.SetIDHash(RCO_ID_MSG_ERROR_SERVER_TIMEOUT);
			break;
		case AB_ERR_SERVER_MAINTENANCE:
			param.SetIDHash(RCO_ID_MSG_ERROR_SERVER_MAINTENANCE);
			break;
		default:
			param.SetIDHash(RCO_ID_MSG_ERROR_OCCURRED);
			if (m_jobResult.errorCode != 0)
				showError = true;
			break;
		}
		if (showError)
			ShowErrorDialog(param, m_jobResult.errorCode);
		else
			ShowMessageDialog(param, NULL);
		shouldRecover = true;
		break;
	}

	default:
		break;
	}

	if (shouldRecover) {
		m_password.assign(NULL, 0);
		m_wizard->PopPage(PageWizard::TRANSITION_TURN_BACKWARD);
		m_toolbar->Show();
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
	}
}

void AccountBindPcSignIn::OnBindJobDone(int result)
{
	(void)result;
	m_timerDone = true;
	ProcessCompletion();
}

void AccountBindPcSignIn::OnJobDoneCallback(const AccountBindJobResult *result, void *userData)
{
	AccountBindPcSignIn *self = static_cast<AccountBindPcSignIn *>(userData);
	if (self != NULL) {
		self->m_jobResult = *result;
		self->m_jobDone = true;
		self->ProcessCompletion();
	}
}

void AccountBindPcSignIn::OnTextBoxEvent(int32_t eventCode, ui::Handler *handler,
					 ui::Event *event, void *userData)
{
	(void)event;

	ui::Widget *widget = static_cast<ui::Widget *>(handler);
	ui::TextBox *textBox = (widget != NULL && widget->IsInherit(ui::TextBox::TypeName()))
				       ? static_cast<ui::TextBox *>(widget)
				       : NULL;
	AccountBindPcSignIn *self = static_cast<AccountBindPcSignIn *>(userData);
	if (textBox == NULL || self == NULL)
		return;

	ui::Widget *nextWidget = static_cast<ui::Widget *>(textBox->m_user_data[0]);
	ui::TextBox *nextBox = (nextWidget != NULL && nextWidget->IsInherit(ui::TextBox::TypeName()))
				       ? static_cast<ui::TextBox *>(nextWidget)
				       : NULL;

	wstring text;
	textBox->GetString(text);
	string name = textBox->m_name.m_id;

	if (eventCode == ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED) {
		if (nextBox != NULL)
			nextBox->BeginEdit();
		else
			textBox->EndEdit();
	} else if (eventCode == ui::TextBox::CB_TEXT_BOX_EDIT_END) {
		if (sce_paf_strcmp(name.c_str(), "passwd") == 0) {
			string utf8;
			common::Utf16ToUtf8(text, &utf8);
			self->m_password = utf8;
			self->UpdateNextButton();
		} else if (sce_paf_strcmp(name.c_str(), "id") == 0) {
			string utf8;
			common::Utf16ToUtf8(text, &utf8);
			self->m_signInId = utf8;
			self->UpdateNextButton();
		}
	}
}

/* ============================================================================
 * AccountBindPs3SignIn
 * ============================================================================ */

AccountBindPs3SignIn::AccountBindPs3SignIn(const AccountBindHostAccount &hostAccount)
	: m_hostAccount(hostAccount),
	  m_jobDone(false),
	  m_timerDone(false)
{
	m_password.assign(NULL, 0);
}

AccountBindPs3SignIn::~AccountBindPs3SignIn()
{
	Finish();
}

void AccountBindPs3SignIn::Finish()
{
	FinalizeWizard();
	UnregisterPage(cmIdParam(RCO_ID_PAGE_WAIT));
	UnregisterPage(cmIdParam(RCO_ID_PAGE_PS3_SIGNIN));
	UnregisterPage(cmIdParam(RCO_ID_PAGE_PS3_CONFIRM));
	DestroyWizardAndToolbar();
}

void AccountBindPs3SignIn::Start()
{
	m_password.assign(NULL, 0);
	new (&m_jobResult) AccountBindJobResult();

	InitWizardAndToolbar();
	RegisterPage(cmIdParam(RCO_ID_PAGE_PS3_CONFIRM));
	RegisterPage(cmIdParam(RCO_ID_PAGE_PS3_SIGNIN));
	RegisterPage(cmIdParam(RCO_ID_PAGE_WAIT));
	InitializeWizard();

	m_toolbar->Create(m_wizard->GetForegroundScene());
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_CANCEL));
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_LINK));
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));
	m_toolbar->Show();

	m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_PS3_CONFIRM), PageWizard::TRANSITION_TURN_FORWARD);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, true);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, false);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_SIGNUP, false);
}

void AccountBindPs3SignIn::OnPageShown(const IDParam &pageId, ui::Widget *root)
{
	switch (pageId.m_idhash) {
	case RCO_ID_PAGE_PS3_CONFIRM: {
		ui::Text *valueText = findTypedChild<ui::Text>(root, RCO_ID_TEXT_SIGNIN_ID_VALUE);
		if (valueText != NULL) {
			string id(m_hostAccount.signInId);
			wstring wide;
			common::Utf8ToUtf16(id, &wide, 0);
			valueText->SetString(wide);
		}
		ui::Widget *label = root->FindChild(cmIdParam(RCO_ID_TEXT_SIGNIN_ID_LABEL), 0);
		if (label != NULL) {
			label->AddEventListener(ui::Handler::CB_STATE_READY,
						new ui::EventCBListener(layoutSignInIdText,
									valueText));
			layoutSignInIdText(ui::Handler::CB_STATE_READY, label, NULL, valueText);
		}
		break;
	}
	case RCO_ID_PAGE_PS3_SIGNIN: {
		ui::TextBox *idBox = findTypedChild<ui::TextBox>(root, RCO_ID_SIGNIN_INPUT_1);
		if (idBox != NULL) {
			string id(m_hostAccount.signInId);
			wstring wide;
			common::Utf8ToUtf16(id, &wide, 0);
			idBox->SetString(wide);
		}
		ui::TextBox *pwBox = findTypedChild<ui::TextBox>(root, RCO_ID_SIGNIN_INPUT_2);
		if (pwBox != NULL) {
			ui::TextBox::ImeParam ime;
			pwBox->GetImeParam(ime);
			ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *,
								  const wchar_t *, uint32_t)>(
				ScePafWidget_48D5B0D2);
			pwBox->SetImeParam(ime);

			wstring empty(L"");
			pwBox->SetString(empty);
			m_toolbar->DisableButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));

			pwBox->DeleteEventCallback(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, NULL, NULL);
			pwBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED,
						new ui::EventCBListener(OnTextBoxEvent, this));
			pwBox->DeleteEventCallback(ui::TextBox::CB_TEXT_BOX_EDIT_END, NULL, NULL);
			pwBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END,
						new ui::EventCBListener(OnTextBoxEvent, this));
		}
		break;
	}
	case RCO_ID_PAGE_WAIT: {
		m_timerDone = false;
		StartBusyIndicator(cmIdParam(RCO_ID_PAGE_WAIT));
		m_jobDone = false;

		AccountBindJobParam param;
		AccountBindJobParamReset(&param, AB_BIND_MODE_PS3);
		AccountBindJobParamSetHostAccount(&param, &m_hostAccount, m_password.c_str());
		AccountBindStartBindJob(&param, OnJobDoneCallback, this);
		break;
	}
	default:
		break;
	}
}

void AccountBindPs3SignIn::OnToolbarNext(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	switch (pageId.m_idhash) {
	case RCO_ID_PAGE_PS3_CONFIRM:
		m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_PS3_SIGNIN),
				   PageWizard::TRANSITION_TURN_FORWARD);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, true);
		break;
	case RCO_ID_PAGE_PS3_SIGNIN:
		m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_WAIT),
				   PageWizard::TRANSITION_TURN_FORWARD);
		m_toolbar->Hide();
		break;
	default:
		break;
	}
}

void AccountBindPs3SignIn::OnToolbarCancel(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	switch (pageId.m_idhash) {
	case RCO_ID_PAGE_PS3_CONFIRM:
		NotifyResult(AB_WIZARD_CANCEL, 0);
		Finish();
		break;
	case RCO_ID_PAGE_PS3_SIGNIN:
		m_wizard->PopPage(PageWizard::TRANSITION_TURN_BACKWARD);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, false);
		break;
	default:
		break;
	}
}

void AccountBindPs3SignIn::ProcessCompletion()
{
	if (!m_timerDone || !m_jobDone)
		return;

	StopBusyIndicator(cmIdParam(RCO_ID_PAGE_WAIT));

	switch (m_jobResult.status) {
	case AB_JOB_RESULT_INVALID_COUNTRY:
		NotifyResult(AB_WIZARD_INVALID_COUNTRY, 0);
		Finish();
		break;
	case AB_JOB_RESULT_BIND_ERROR:
		NotifyResult(AB_WIZARD_BIND_ERROR, m_jobResult.errorCode);
		Finish();
		break;
	case AB_JOB_RESULT_CONNECTION_ERROR:
		NotifyResult(AB_WIZARD_CONNECTION_ERROR, m_jobResult.errorCode);
		Finish();
		break;
	case AB_JOB_RESULT_WRONG_PASSWORD:
		ShowMessageDialog(cmIdParam(RCO_ID_MSG_PASSWORD_INCORRECT), NULL);
		m_wizard->PopPage(PageWizard::TRANSITION_TURN_BACKWARD);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
		setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, true);
		m_toolbar->Show();
		break;
	case AB_JOB_RESULT_OK:
		NotifyResult(AB_WIZARD_OK, 0);
		Finish();
		break;
	default:
		break;
	}
}

void AccountBindPs3SignIn::OnBindJobDone(int result)
{
	(void)result;
	m_timerDone = true;
	ProcessCompletion();
}

void AccountBindPs3SignIn::OnJobDoneCallback(const AccountBindJobResult *result, void *userData)
{
	AccountBindPs3SignIn *self = static_cast<AccountBindPs3SignIn *>(userData);
	if (self != NULL) {
		self->m_jobResult = *result;
		self->m_jobDone = true;
		self->ProcessCompletion();
	}
}

void AccountBindPs3SignIn::UpdatePasswordFromText(const wstring &text)
{
	{
		string utf8;
		common::Utf16ToUtf8(text, &utf8);
		m_password = utf8;
	}
	if (text.size() == 0)
		m_toolbar->DisableButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));
	else
		m_toolbar->EnableButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_NEXT));
}

void AccountBindPs3SignIn::OnTextBoxEvent(int32_t eventCode, ui::Handler *handler,
					  ui::Event *event, void *userData)
{
	(void)event;

	ui::TextBox *textBox = NULL;
	if (handler != NULL) {
		ui::Widget *widget = static_cast<ui::Widget *>(handler);
		if (widget->IsInherit(ui::TextBox::TypeName()))
			textBox = static_cast<ui::TextBox *>(widget);
	}
	if (eventCode > ui::TextBox::CB_TEXT_BOX_EDIT_END) {
		if (eventCode == ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED && textBox != NULL)
			textBox->EndEdit();
	} else if (eventCode > 0x10000007 && textBox != NULL && userData != NULL) {
		wstring text;
		textBox->GetString(text);
		static_cast<AccountBindPs3SignIn *>(userData)->UpdatePasswordFromText(text);
	}
}

/* ============================================================================
 * AccountBindPcSignUp
 * ============================================================================ */

AccountBindPcSignUp::AccountBindPcSignUp()
	: m_jobDone(false), m_timerDone(false)
{
}

AccountBindPcSignUp::~AccountBindPcSignUp()
{
	Finish();
}

void AccountBindPcSignUp::Finish()
{
	FinalizeWizard();
	UnregisterPage(cmIdParam(RCO_ID_PAGE_SIGNUP_PC));
	DestroyWizardAndToolbar();
}

void AccountBindPcSignUp::Start()
{
	InitWizardAndToolbar();
	RegisterPage(cmIdParam(RCO_ID_PAGE_SIGNUP_PC));
	InitializeWizard();

	m_toolbar->Create(m_wizard->GetForegroundScene());
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_CANCEL));
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_SIGNUP));
	m_toolbar->Show();

	m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_SIGNUP_PC), PageWizard::TRANSITION_TURN_FORWARD);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, false);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_SIGNUP, true);
}

void AccountBindPcSignUp::OnPageShown(const IDParam &pageId, ui::Widget *root)
{
	(void)pageId;
	(void)root;
}

void AccountBindPcSignUp::OnToolbarNext(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	if (pageId.m_idhash == RCO_ID_PAGE_SIGNUP_PC) {
		NotifyResult(AB_WIZARD_INVALID_COUNTRY_CANCEL, 0);
		Finish();
	}
}

void AccountBindPcSignUp::OnToolbarCancel(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	if (pageId.m_idhash == RCO_ID_PAGE_SIGNUP_PC) {
		NotifyResult(AB_WIZARD_CANCEL, 0);
		Finish();
	}
}

void AccountBindPcSignUp::OnBindJobDone(int result)
{
	(void)result;
	m_timerDone = true;
}

/* ============================================================================
 * AccountBindPs3SignUp
 * ============================================================================ */

AccountBindPs3SignUp::AccountBindPs3SignUp(const AccountBindHostAccount &hostAccount)
	: m_hostAccount(hostAccount), m_jobDone(false), m_timerDone(false)
{
}

AccountBindPs3SignUp::~AccountBindPs3SignUp()
{
	Finish();
}

void AccountBindPs3SignUp::Finish()
{
	FinalizeWizard();
	UnregisterPage(cmIdParam(RCO_ID_PAGE_SIGNUP_PS3));
	DestroyWizardAndToolbar();
}

void AccountBindPs3SignUp::Start()
{
	InitWizardAndToolbar();
	RegisterPage(cmIdParam(RCO_ID_PAGE_SIGNUP_PS3));
	InitializeWizard();

	ui::Scene *scene = m_wizard->GetForegroundScene();
	m_toolbar->Create(scene);
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_CANCEL));
	m_toolbar->AddButton(cmIdParam(RCO_ID_BUTTON_TOOLBAR_SIGNUP));
	m_toolbar->Show();

	m_wizard->PushPage(cmIdParam(RCO_ID_PAGE_SIGNUP_PS3), PageWizard::TRANSITION_TURN_FORWARD);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_CANCEL, true);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_LINK, false);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_NEXT, false);
	setToolbarButtonVisible(m_toolbar, RCO_ID_BUTTON_TOOLBAR_SIGNUP, true);

	ui::Widget *signupButton = scene->FindChild(cmIdParam(RCO_ID_BUTTON_TOOLBAR_SIGNUP), 0);
	Plugin *plugin = Plugin::Find("account_bind_plugin");
	const wchar_t *label = plugin->GetString(cmIdParam(RCO_ID_MSG_LINK_THIS_ACCOUNT));
	wstring text;
	if (label != NULL)
		text.assign(label);
	signupButton->SetString(text);
}

void AccountBindPs3SignUp::OnPageShown(const IDParam &pageId, ui::Widget *root)
{
	if (pageId.m_idhash != RCO_ID_PAGE_SIGNUP_PS3)
		return;

	ui::Text *valueText = findTypedChild<ui::Text>(root, RCO_ID_TEXT_SIGNIN_ID_VALUE);
	if (valueText != NULL) {
		string id(m_hostAccount.signInId);
		wstring wide;
		common::Utf8ToUtf16(id, &wide, 0);
		valueText->SetString(wide);
	}
	ui::Widget *label = root->FindChild(cmIdParam(RCO_ID_TEXT_SIGNIN_ID_LABEL), 0);
	if (label != NULL) {
		label->AddEventListener(ui::Handler::CB_STATE_READY,
					new ui::EventCBListener(layoutSignUpIdText, valueText));
		layoutSignUpIdText(ui::Handler::CB_STATE_READY, label, NULL, valueText);
	}
}

void AccountBindPs3SignUp::OnToolbarNext(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	if (pageId.m_idhash == RCO_ID_PAGE_SIGNUP_PS3) {
		NotifyResult(AB_WIZARD_INVALID_COUNTRY_CANCEL, 0);
		Finish();
	}
}

void AccountBindPs3SignUp::OnToolbarCancel(const IDParam &pageId, ui::Widget *root)
{
	(void)root;
	if (pageId.m_idhash == RCO_ID_PAGE_SIGNUP_PS3) {
		NotifyResult(AB_WIZARD_CANCEL, 0);
		Finish();
	}
}

void AccountBindPs3SignUp::OnBindJobDone(int result)
{
	(void)result;
	m_timerDone = true;
}
