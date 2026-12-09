/*
 * nc_signin_ui.cpp: SigninUi, SigninUi::ErrorDialogHandler, and privacy option
 * ID table (0x8100EBD4..0x81011897).
 */
#include "nc_signin_internal.h"

using namespace paf;
using namespace paf::ui;

namespace nc_dlg {

static const IDParam s_privacyOptIds[4] = {
	IDParam("", SIGNIN_PRIV_OPT_ANYONE),
	IDParam("", SIGNIN_PRIV_OPT_FOF),
	IDParam("", SIGNIN_PRIV_OPT_FRIENDS),
	IDParam("", SIGNIN_PRIV_OPT_NOONE)
};

SigninUi::SigninUi(SigninData *data, SigninPrivacyModel *privacy)
	: m_data(data),
	  m_privacy(privacy),
	  m_reservedDialogState(0),
	  m_reservedLayoutState(0),
	  m_errDialogId(0),
	  m_waitDialogId(0),
	  m_selectedActivity(0),
	  m_selectedFriend(0),
	  m_pageRoot(NULL),
	  m_signinBtn(NULL),
	  m_timerWidget(NULL),
	  m_idBox(NULL),
	  m_pwBox(NULL)
{
}

SigninUi::~SigninUi()
{
	if (m_actionCb != NULL)
		m_actionCb = NULL;
}

void SigninUi::SetButtonEnabled(bool enabled, Button *btn)
{
	if (enabled) {
		btn->Show(0xff, NULL, NULL, 0.0f);
		btn->Enable(false);
	} else {
		btn->Show(0xff, NULL, NULL, 0.0f);
		btn->Disable(false);
	}
}

void SigninUi::UpdateSigninButtonState()
{
	if (m_signinBtn == NULL)
		return;
	bool ready = false;
	if (m_data->GetLoginId().size() != 0 && m_data->GetPassword().size() != 0)
		ready = true;
	SetButtonEnabled(ready, m_signinBtn);
}

void SigninUi::OpenSigninPage()
{
	Plugin *plugin = Plugin::Find("signin_plugin");
	Plugin::PageOpenParam param;
	param.overwrite_draw_priority = 79;
	int isPwOnly = m_data->m_isPasswordOnly;
	if (m_pageRoot != NULL)
		return;

	if (isPwOnly != 0) {
		m_pageRoot = plugin->PageOpen(IDParam("", SIGNIN_PAGE_PASSWORD_ONLY), param);
	} else {
		getSigninPlugin()->Notify(4);
		m_pageRoot = plugin->PageOpen(IDParam("", SIGNIN_PAGE_ID_AND_PASSWORD), param);
	}

	if (m_pageRoot != NULL) {
		ScePafWidget_42C5A4D4(m_pageRoot, 0, 0);

		Button *btn = NULL;
		if (m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_SIGNIN_BTN), 0) != NULL &&
		    m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_SIGNIN_BTN), 0)->IsInherit(Button::TypeName())) {
			btn = static_cast<Button *>(
				m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_SIGNIN_BTN), 0));
		}
		m_signinBtn = btn;

		TextBox *pwBox = NULL;
		if (m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0) != NULL &&
		    m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0)->IsInherit(TextBox::TypeName())) {
			pwBox = static_cast<TextBox *>(
				m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0));
		}
		m_pwBox = pwBox;

		if (isPwOnly == 0) {
			TextBox *idBox = NULL;
			if (m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_ID_BOX), 0) != NULL &&
			    m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_ID_BOX), 0)->IsInherit(TextBox::TypeName())) {
				idBox = static_cast<TextBox *>(
					m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_ID_BOX), 0));
			}
			m_idBox = idBox;
			if (m_idBox != NULL)
				m_idBox->SetCaretIndex(0);
		} else if (m_pwBox != NULL) {
			m_pwBox->SetCaretIndex(0);
		}
	}

	UpdateSigninButtonState();
	Widget *cancelBtn = m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_CANCEL_BTN), 0);
	if (cancelBtn != NULL) {
		cancelBtn->m_event_enable |= 0x10u;
		ScePafWidget_21125870(cancelBtn, 32);
	}
}

void SigninUi::CloseSigninPage()
{
	Plugin *plugin = Plugin::Find("signin_plugin");
	if (plugin != NULL && m_pageRoot != NULL) {
		if (m_data->m_isPasswordOnly != 0)
			plugin->PageClose(IDParam("", SIGNIN_PAGE_PASSWORD_ONLY), Plugin::PageCloseParam());
		else
			plugin->PageClose(IDParam("", SIGNIN_PAGE_ID_AND_PASSWORD), Plugin::PageCloseParam());
		m_pageRoot = NULL;
	}
	if (m_signinBtn != NULL)
		m_signinBtn = NULL;
}

void SigninUi::OpenPrivacyPage()
{
	Plugin *plugin = Plugin::Find("signin_plugin");
	Plugin::PageOpenParam param;
	param.overwrite_draw_priority = 80;
	Widget *page = plugin->PageOpen(IDParam("", SIGNIN_PAGE_PRIVACY), param);
	if (page != NULL) {
		ScePafWidget_42C5A4D4(page, 0, 0);

		TextBox *focusBox = NULL;
		if (page->FindChild(IDParam("", SIGNIN_WIDGET_PRIV_FRIEND), 0) != NULL &&
		    page->FindChild(IDParam("", SIGNIN_WIDGET_PRIV_FRIEND), 0)->IsInherit(TextBox::TypeName())) {
			focusBox = static_cast<TextBox *>(
				page->FindChild(IDParam("", SIGNIN_WIDGET_PRIV_FRIEND), 0));
		}
		if (focusBox != NULL)
			focusBox->SetCaretIndex(0);

		Button *okBtn = NULL;
		if (page->FindChild(IDParam("", SIGNIN_WIDGET_PRIV_OK_BTN), 0) != NULL &&
		    page->FindChild(IDParam("", SIGNIN_WIDGET_PRIV_OK_BTN), 0)->IsInherit(Button::TypeName())) {
			okBtn = static_cast<Button *>(
				page->FindChild(IDParam("", SIGNIN_WIDGET_PRIV_OK_BTN), 0));
		}
		m_signinBtn = okBtn;
	}
	if (m_signinBtn != NULL)
		SetButtonEnabled(m_selectedFriend > 0 && m_selectedActivity > 0, m_signinBtn);
}

void SigninUi::ClosePrivacyPage()
{
	Plugin *plugin = Plugin::Find("signin_plugin");
	if (plugin != NULL && plugin->PageRoot(IDParam("", SIGNIN_PAGE_PRIVACY)) != NULL)
		plugin->PageClose(IDParam("", SIGNIN_PAGE_PRIVACY), Plugin::PageCloseParam());
	if (m_signinBtn != NULL)
		m_signinBtn = NULL;
}

void SigninUi::OpenWaitDialog()
{
	m_waitDialogId = openSigninWaitDialog(IDParam("", SIGNIN_MSG_WAIT_DIALOG),
					      OnWaitDialogButton, this);
}

void SigninUi::CloseWaitDialog()
{
	if (m_waitDialogId >= 0) {
		closeSigninGuiDialog(m_waitDialogId);
		m_waitDialogId = -1;
	}
}

void SigninUi::OpenPrivacyPopup(int kind)
{
	ShellPopupListParam param(0, getSigninPlugin());
	if (kind != 0) {
		param.title = getSigninString(IDParam("", SIGNIN_MSG_PRIV_ACT_HDR));
		param.SetCloseCallback(OnActivityPopupClosedThunk, this);
	} else {
		param.title = getSigninString(IDParam("", SIGNIN_MSG_PRIV_FRIEND_HDR));
		param.SetCloseCallback(OnFriendPopupClosedThunk, this);
	}

	param.padding[0] = 50.0f;
	param.padding[1] = 50.0f;
	param.minSize[0] = 760.0f;
	param.minSize[1] = 420.0f;
	param.minSize[2] = 0.0f;
	param.minSize[3] = 0.0f;
	param.maxSize[0] = 760.0f;
	param.maxSize[1] = 420.0f;
	param.maxSize[2] = 0.0f;
	param.maxSize[3] = 0.0f;

	paf::vector<paf::wstring> texts;
	for (int i = 0; i < 4; ++i)
		texts.push_back(paf::wstring(getSigninString(s_privacyOptIds[i])));
	param.texts = texts;
	shellPopupListOpen(&param, 0, 0);
}

void SigninUi::NotifyBusy()
{
	getSigninPlugin()->Notify(1);
}

void SigninUi::NotifyReady()
{
	getSigninPlugin()->Notify(2);
}

void SigninUi::OpenErrorDialog(int errorCode)
{
	m_errDialogId = openSigninErrorDialog(errorCode, new ErrorDialogHandler(this), NULL);
}

void SigninUi::CloseErrorDialog()
{
	if (m_errDialogId >= 0) {
		closeSigninGuiDialog(m_errDialogId);
		m_errDialogId = -1;
	}
}

void SigninUi::OpenWaitingPage()
{
	Plugin *plugin = Plugin::Find("signin_plugin");
	Plugin::PageOpenParam param;
	param.overwrite_draw_priority = 80;
	Widget *page = plugin->PageOpen(IDParam("", SIGNIN_PAGE_WAITING), param);
	if (page != NULL)
		m_timerWidget = page->FindChild(IDParam("", SIGNIN_WIDGET_WAIT_VIEW), 0);
}

void SigninUi::CloseWaitingPage()
{
	Plugin *plugin = Plugin::Find("signin_plugin");
	if (plugin != NULL) {
		if (plugin->PageRoot(IDParam("", SIGNIN_PAGE_WAITING)) != NULL)
			plugin->PageClose(IDParam("", SIGNIN_PAGE_WAITING), Plugin::PageCloseParam());
		if (m_timerWidget != NULL)
			m_timerWidget = NULL;
	}
}

Widget *SigninUi::GetTimerWidget()
{
	return m_timerWidget;
}

void SigninUi::SetActionCallback(ActionCallback cb, void *arg)
{
	m_actionCb = cb;
	m_actionArg = arg;
}

void SigninUi::SyncLoginIdBox()
{
	if (m_pageRoot == NULL)
		return;
	TextBox *box = NULL;
	if (m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_ID_BOX), 0) != NULL &&
	    m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_ID_BOX), 0)->IsInherit(TextBox::TypeName())) {
		box = static_cast<TextBox *>(
			m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_ID_BOX), 0));
	}
	if (box != NULL)
		box->SetString(m_data->GetLoginId());
}

void SigninUi::SyncPasswordBox()
{
	if (m_pageRoot == NULL)
		return;
	TextBox *box = NULL;
	if (m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0) != NULL &&
	    m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0)->IsInherit(TextBox::TypeName())) {
		box = static_cast<TextBox *>(
			m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0));
	}
	if (box != NULL)
		box->SetString(m_data->GetPassword());
}

void SigninUi::OnInitPageRoot(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)handler;
	(void)ev;
}

void SigninUi::OnInitSigninButton(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	Widget *widget = static_cast<Widget *>(handler);
	widget->SetAlign(2, widget->m_align_y, widget->m_align_z, NULL);
	widget->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				 new EventCBListener(OnSigninButtonPressed, this), false);
}

void SigninUi::OnInitCancelButton(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	Widget *widget = static_cast<Widget *>(handler);
	widget->SetAlign(1, widget->m_align_y, widget->m_align_z, NULL);
	widget->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				 new EventCBListener(OnCancelButtonPressed, this), false);
}

void SigninUi::OnInitForgotButton(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	Widget *widget = static_cast<Widget *>(handler);
	widget->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				 new EventCBListener(OnForgotButtonPressed, this), false);
}

void SigninUi::OnInitLoginIdBox(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	TextBox *textBox = static_cast<TextBox *>(handler);
	TextBox::ImeParam param;
	param.type = 4;
	param.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
		ScePafWidget_48D5B0D2);
	textBox->SetImeParam(param);

	paf::wstring loginId;
	loginId = m_data->GetLoginId();
	if (loginId.size() != 0) {
		textBox->SetString(loginId);
	} else {
		paf::wstring hintText(getSigninString(IDParam("", SIGNIN_MSG_ID_PLACEHOLDER)));
		ScePafWidget_3CA096AE(textBox, hintText);
	}
	UpdateSigninButtonState();
	textBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
				  new EventCBListener(OnLoginIdDecidedThunk, this), false);
	textBox->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
				  new EventCBListener(OnLoginIdChangedThunk, this), false);
	textBox->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
				  new EventCBListener(OnLoginIdEnterThunk, this), false);
}

void SigninUi::OnInitLoginIdText(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	Text *text = static_cast<Text *>(handler);
	paf::wstring loginId;
	loginId = m_data->GetLoginId();
	if (loginId.size() != 0)
		text->SetString(loginId);
	UpdateSigninButtonState();
}

void SigninUi::OnInitPasswordBox(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	TextBox *textBox = static_cast<TextBox *>(handler);
	TextBox::ImeParam param;
	param.type = 1;
	textBox->SetImeParam(param);

	paf::wstring password;
	password = m_data->GetPassword();
	if (password.size() != 0)
		textBox->SetString(password);
	UpdateSigninButtonState();
	textBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
				  new EventCBListener(OnPasswordDecidedThunk, this), false);
	textBox->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
				  new EventCBListener(OnPasswordChangedThunk, this), false);
	textBox->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
				  new EventCBListener(OnPasswordEnterThunk, this), false);
}

void SigninUi::OnInitPrivacyPage(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)handler;
	(void)ev;
}

void SigninUi::OnInitPrivacyOkButton(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	Widget *widget = static_cast<Widget *>(handler);
	widget->SetAlign(2, widget->m_align_y, widget->m_align_z, NULL);
	widget->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				 new EventCBListener(OnPrivacyOkPressed, this), false);
}

void SigninUi::OnInitPrivacyCancelButton(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	Widget *widget = static_cast<Widget *>(handler);
	widget->SetAlign(1, widget->m_align_y, widget->m_align_z, NULL);
	widget->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				 new EventCBListener(OnPrivacyCancelPressed, this), false);
}

void SigninUi::OnInitFriendPrivacyField(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	TextBox *field = static_cast<TextBox *>(handler);
	int level = m_privacy->GetFriendPrivacyLevel();
	switch (level) {
	case 99:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_ANYONE))));
		break;
	case 20:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_FOF))));
		break;
	case 10:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_FRIENDS))));
		break;
	case 1:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_NOONE))));
		break;
	default:
		break;
	}
	m_selectedFriend = level;
	if (m_signinBtn != NULL)
		SetButtonEnabled(level > 0 && m_selectedActivity > 0, m_signinBtn);
	field->SetSelectionMode(false);
	ScePafWidget_10E22E5A(field, false);
	field->AddEventListener(TextBox::CB_TEXT_BOX_TAPPED,
				new EventCBListener(OnFriendPrivacyTapped, this), false);
	m_friendField = field;
}

void SigninUi::OnInitActivityPrivacyField(int eventId, Handler *handler, Event *ev)
{
	(void)eventId;
	(void)ev;
	TextBox *field = static_cast<TextBox *>(handler);
	int level = m_privacy->GetActivityPrivacyLevel();
	switch (level) {
	case 99:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_ANYONE))));
		break;
	case 20:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_FOF))));
		break;
	case 10:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_FRIENDS))));
		break;
	case 1:
		field->SetString(paf::wstring(getSigninString(IDParam("", SIGNIN_PRIV_OPT_NOONE))));
		break;
	default:
		break;
	}
	m_selectedActivity = level;
	if (m_signinBtn != NULL)
		SetButtonEnabled(m_selectedFriend > 0 && level > 0, m_signinBtn);
	field->SetSelectionMode(false);
	ScePafWidget_10E22E5A(field, false);
	field->AddEventListener(TextBox::CB_TEXT_BOX_TAPPED,
				new EventCBListener(OnActivityPrivacyTapped, this), false);
	m_activityField = field;
}

void SigninUi::ReadLoginIdBox(paf::wstring *outStr)
{
	if (m_idBox != NULL) {
		outStr->assign(NULL, 0);
		m_idBox->GetString(*outStr);
	}
}

void SigninUi::ReadPasswordBox(paf::wstring *outStr)
{
	if (m_pwBox != NULL) {
		outStr->assign(NULL, 0);
		m_pwBox->GetString(*outStr);
	}
}

void SigninUi::EndAnyBoxEdit()
{
	if (m_idBox != NULL) {
		if (m_idBox->IsEditing())
			m_idBox->EndEdit();
	} else if (m_pwBox != NULL && m_pwBox->IsEditing()) {
		m_pwBox->EndEdit();
	}
}

void SigninUi::OnSigninButtonPressed(int32_t eventId, Handler *handler,
				     Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL && self->m_actionCb != NULL)
		self->m_actionCb(0, self->m_actionArg);
}

void SigninUi::OnCancelButtonPressed(int32_t eventId, Handler *handler,
				     Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL && self->m_actionCb != NULL)
		self->m_actionCb(1, self->m_actionArg);
}

void SigninUi::OnForgotButtonPressed(int32_t eventId, Handler *handler,
				     Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL && self->m_actionCb != NULL)
		self->m_actionCb(4, self->m_actionArg);
}

void SigninUi::HandleLoginIdChanged(int eventId, Widget *widget)
{
	(void)eventId;
	TextBox *textBox = static_cast<TextBox *>(widget);
	uint32_t len = 0;
	textBox->GetLength(len);
	if (len != 0) {
		m_pwBox->GetLength(len);
		if (len != 0)
			SetButtonEnabled(true, m_signinBtn);
	} else {
		paf::wstring hintText(getSigninString(IDParam("", SIGNIN_MSG_ID_PLACEHOLDER)));
		ScePafWidget_3CA096AE(textBox, hintText);
		SetButtonEnabled(false, m_signinBtn);
	}
}

void SigninUi::OnLoginIdChangedThunk(int32_t eventId, Handler *handler,
				     Event *ev, void *userData)
{
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->HandleLoginIdChanged(eventId, static_cast<Widget *>(handler));
}

void SigninUi::OnPasswordChangedThunk(int32_t eventId, Handler *handler,
				      Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL) {
		uint32_t len = 0;
		static_cast<TextBox *>(handler)->GetLength(len);
		if (len != 0) {
			if (self->m_data->m_isPasswordOnly != 0) {
				self->SetButtonEnabled(true, self->m_signinBtn);
			} else {
				self->m_idBox->GetLength(len);
				if (len != 0)
					self->SetButtonEnabled(true, self->m_signinBtn);
			}
		} else {
			self->SetButtonEnabled(false, self->m_signinBtn);
		}
	}
}

void SigninUi::HandleLoginIdDecided(int eventId, Widget *widget)
{
	(void)eventId;
	paf::wstring text;
	static_cast<TextBox *>(widget)->GetString(text);
	m_data->SetLoginId(text);
	UpdateSigninButtonState();
}

void SigninUi::OnLoginIdDecidedThunk(int32_t eventId, Handler *handler,
				     Event *ev, void *userData)
{
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->HandleLoginIdDecided(eventId, static_cast<Widget *>(handler));
}

void SigninUi::FocusPasswordBox()
{
	TextBox *pwBox = NULL;
	if (m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0) != NULL &&
	    m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0)->IsInherit(TextBox::TypeName())) {
		pwBox = static_cast<TextBox *>(
			m_pageRoot->FindChild(IDParam("", SIGNIN_WIDGET_PW_BOX), 0));
	}
	if (pwBox != NULL) {
		pwBox->SetCaretIndex(0);
		pwBox->BeginEdit();
	}
}

void SigninUi::OnLoginIdEnterThunk(int32_t eventId, Handler *handler,
				   Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->FocusPasswordBox();
}

void SigninUi::HandlePasswordDecided(int eventId, Widget *widget)
{
	(void)eventId;
	paf::wstring text;
	static_cast<TextBox *>(widget)->GetString(text);
	m_data->SetPassword(text);
	UpdateSigninButtonState();
}

void SigninUi::OnPasswordDecidedThunk(int32_t eventId, Handler *handler,
				      Event *ev, void *userData)
{
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->HandlePasswordDecided(eventId, static_cast<Widget *>(handler));
}

void SigninUi::OnPasswordEnterThunk(int32_t eventId, Handler *handler,
				    Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	if (userData != NULL)
		static_cast<TextBox *>(handler)->EndEdit();
}

void SigninUi::OnPrivacyOkPressed(int32_t eventId, Handler *handler,
				  Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL) {
		self->m_privacy->UpdateFriendPrivacyLevel(self->m_selectedFriend);
		self->m_privacy->UpdateActivityPrivacyLevel(self->m_selectedActivity);
		if (self->m_actionCb != NULL)
			self->m_actionCb(0, self->m_actionArg);
		self->m_selectedActivity = 0;
		self->m_selectedFriend = 0;
	}
}

void SigninUi::OnPrivacyCancelPressed(int32_t eventId, Handler *handler,
				      Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL) {
		if (self->m_actionCb != NULL)
			self->m_actionCb(1, self->m_actionArg);
		self->m_selectedActivity = 0;
		self->m_selectedFriend = 0;
	}
}

void SigninUi::OnFriendPrivacyTapped(int32_t eventId, Handler *handler,
				     Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->OpenPrivacyPopup(0);
}

void SigninUi::OnActivityPrivacyTapped(int32_t eventId, Handler *handler,
				       Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->OpenPrivacyPopup(1);
}

void SigninUi::HandleFriendPopupClosed(int index)
{
	if (index < 0)
		return;
	int level;
	if (index > 1)
		level = (index <= 2) ? 10 : 1;
	else
		level = (index <= 0) ? 99 : 20;
	m_selectedFriend = level;
	m_friendField->SetString(paf::wstring(getSigninString(s_privacyOptIds[index])));
	if (m_signinBtn != NULL)
		SetButtonEnabled(m_selectedFriend > 0 && m_selectedActivity > 0, m_signinBtn);
}

void SigninUi::OnFriendPopupClosedThunk(int index, void *userData)
{
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->HandleFriendPopupClosed(index);
}

void SigninUi::HandleActivityPopupClosed(int index)
{
	if (index < 0)
		return;
	int level;
	if (index > 1)
		level = (index <= 2) ? 10 : 1;
	else
		level = (index <= 0) ? 99 : 20;
	m_selectedActivity = level;
	m_activityField->SetString(paf::wstring(getSigninString(s_privacyOptIds[index])));
	if (m_signinBtn != NULL)
		SetButtonEnabled(m_selectedFriend > 0 && m_selectedActivity > 0, m_signinBtn);
}

void SigninUi::OnActivityPopupClosedThunk(int index, void *userData)
{
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL)
		self->HandleActivityPopupClosed(index);
}

void SigninUi::OnWaitDialogButton(SceInt32 value, SceInt32 button, void *userData)
{
	(void)value;
	(void)button;
	SigninUi *self = static_cast<SigninUi *>(userData);
	if (self != NULL && self->m_actionCb != NULL)
		self->m_actionCb(2, self->m_actionArg);
}

void SigninUi::ErrorDialogHandler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	if (m_owner != NULL) {
		closeSigninGuiDialog(m_owner->m_errDialogId);
		m_owner->m_errDialogId = -1;
		if (m_owner->m_actionCb != NULL)
			m_owner->m_actionCb(2, m_owner->m_actionArg);
	}
}

} /* namespace nc_dlg */
