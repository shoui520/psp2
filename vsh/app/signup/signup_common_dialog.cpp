/*
 * signup_common_dialog.cpp: page_dialog, page_dialog_wait, and
 * CommonGuiDialog wrapper (0x8101dab8..0x8101e870).
 */
#include <stddef.h>
#include <stdint.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <plugin.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button_base.h>
#include <widget/w_scene.h>
#include "signup_env.h"
#include "signup_plugin.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;

#define RCO_PAGE_DIALOG			0xB25B9A27U
#define RCO_PAGE_DIALOG_WAIT		0xE6DE5320U
#define RCO_BASE			0x1405DF66U
#define RCO_BUTTON			0x7B7FCC78U
#define RCO_MSG_BASE			0xEE1E68F9U
#define RCO_BUSY			0xE18A89F9U
#define RCO_TEMPLATE_DIALOG		0x588E6FD9U
#define RCO_DIALOG_MSG			0x4295CBC4U
#define RCO_TEMPLATE_DIALOG_ONLINE_ID	0x2E6E8842U
#define RCO_DIALOG_ONLINE_ID		0x0604C213U
#define RCO_TEMPLATE_DIALOG_SIGNIN_ID	0xE7EBDA62U
#define RCO_DIALOG_SIGNIN_ID		0x364496CFU
#define RCO_DIALOG_SIGNIN_ID_DESC	0x69BDB249U
#define RCO_MSG_CONFIRM_EMAIL_INFO	0x3B4523A4U
#define RCO_COMMON_SND12		0xE0D9F918U
#define RCO_COMMON_TEMPLATE_DIALOG_BASE	0x3A918C2CU

#define SIGNUP_ERR_OUT_OF_MEMORY	static_cast<int32_t>(0x80AF0022U)

class SignupCommonDialog : public SignupDialogBase {
public:
	SignupCommonDialog();
	virtual ~SignupCommonDialog();

	virtual void PlayOpenAnim();
	virtual void PlayCloseAnim();
	virtual void Close(bool animate);

	void Open(int32_t kind, const wchar_t *message, Widget *parentScene);
	void OpenMessage(const IDParam &templateId, const IDParam &msgId, const wchar_t *message);
	void OpenWait(bool showAnim);
	void OpenCommonGui(const wchar_t *message, int32_t buttonType);
	void ShowWithFade(bool playSe);
	void OnAnimFinish(EventListener *listener, int32_t type, Handler *self,
			  Event *e, void *userData);
	void OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
			     Event *e, void *userData);
	void OnCommonGuiResult(int32_t status, void *userData);

	BusyIndicator *m_busy;
	SignupPowerTickGuard m_powerTick;
};

static SignupCommonDialog *s_commonDialog = NULL;
static Callback1<int32_t> *s_commonCallback = NULL;

SignupCommonDialog::SignupCommonDialog()
	: m_busy(NULL), m_powerTick()
{
}

SignupCommonDialog::~SignupCommonDialog()
{
}

void SignupCommonDialog::PlayOpenAnim()
{
	SignupDialogBase::PlayOpenAnim();
	if (m_busy != NULL)
		m_busy->Start();
}

void SignupCommonDialog::PlayCloseAnim()
{
	if (m_busy != NULL)
		m_busy->Stop();
	SignupDialogBase::PlayCloseAnim();
}

void SignupCommonDialog::Close(bool animate)
{
	if (animate && m_panel != NULL &&
	    m_panel->m_map_e_listener.find(0x20100004) != m_panel->m_map_e_listener.end()) {
		animate = false;
	}
	SignupDialogBase::Close(animate);
}

void SignupCommonDialog::OnAnimFinish(EventListener *listener, int32_t type, Handler *self,
				      Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	m_panel->DeleteEventListener(0x20100004, listener);
	if (userData != NULL)
		SignupPlayCommonSE(4, 1.0f);
	PlayOpenAnim();
}

void SignupCommonDialog::OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
					 Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	if (s_commonCallback == NULL)
		SignupPlayCommonSE(0, 1.0f);
	SignupCommonDialogDismiss(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
}

void SignupCommonDialog::ShowWithFade(bool playSe)
{
	m_panel->Hide(0xff, NULL, NULL, 0.0f);
	m_panel->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_panel->AddEventListener(
		0x20100004,
		new MemberEventListener<SignupCommonDialog>(
			this, &SignupCommonDialog::OnAnimFinish,
			reinterpret_cast<void *>(static_cast<intptr_t>(playSe ? 1 : 0))),
		false);
	PrepareAndShow(false);
}

void SignupCommonDialog::OpenMessage(const IDParam &templateId, const IDParam &msgId,
				     const wchar_t *message)
{
	m_pageId = IDParam(RCO_PAGE_DIALOG);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 2;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);
	Widget *btn = m_panel->FindChild(IDParam(RCO_BUTTON), 0);
	btn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupCommonDialog>(
			this, &SignupCommonDialog::OnButtonPressed, NULL),
		false);

	Widget *msgBase = m_panel->FindChild(IDParam(RCO_MSG_BASE), 0);
	if (SignupTemplateOpen(msgBase, templateId, Plugin::TemplateOpenParam()) < 0)
		return;

	Widget *msgText = m_panel->FindChild(msgId, 0);
	msgText->SetString((message != NULL) ? wstring(message) : wstring());
	btn->SetFocus(NULL);
	ShowWithFade(true);
}

void SignupCommonDialog::OpenWait(bool showAnim)
{
	m_pageId = IDParam(RCO_PAGE_DIALOG_WAIT);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 2;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);
	m_busy = static_cast<BusyIndicator *>(m_scene->FindChild(IDParam(RCO_BUSY), 0));
	ShowWithFade(showAnim);
	m_powerTick.Enable();
}

void SignupCommonDialog::OnCommonGuiResult(int32_t status, void *userData)
{
	(void)userData;
	int32_t result = -3;
	if (status == 2 || status == 4)
		result = 0;
	else if (status == 3 || status == 5)
		result = -1;

	SceCommonGuiDialog_BC311DC0(m_commonDialogId);
	m_commonDialogId = -1;

	if (s_commonDialog == NULL)
		return;
	s_commonDialog->Close(true);
	delete s_commonDialog;
	s_commonDialog = NULL;

	Callback1<int32_t> *cb = s_commonCallback;
	if (cb != NULL) {
		s_commonCallback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

void SignupCommonDialog::OpenCommonGui(const wchar_t *message, int32_t buttonType)
{
	class SignupCommonGuiHandler : public CommonGuiDialogHandler {
	public:
		SignupCommonGuiHandler(SignupCommonDialog *owner) : m_owner(owner) {}
		virtual void operator()(SceInt32 value, SceInt32 button)
		{
			(void)value;
			m_owner->OnCommonGuiResult(button, NULL);
		}
		SignupCommonDialog *m_owner;
	};

	CommonGuiLayoutDialogParam param;
	param.layout = (buttonType == 2)
		? SceCommonGuiDialog_92752DE2
		: SceCommonGuiDialog_6CD802FC;
	param.resourcePlugin = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin
		: NULL;
	param.handler = new SignupCommonGuiHandler(this);
	param.text = (message != NULL) ? wstring(message) : wstring();
	*(math::v4 *)param.bgColor = math::v4(0.15f, 0.13f, 0.26f, 1.0f);
	*(math::v4 *)param.dimmerColor = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	param.soundId = RCO_COMMON_SND12;

	int32_t id = SceCommonGuiDialog_CCFCD9A6(&param);
	if (id >= 0) {
		m_commonDialogId = id;
		PrepareAndShow(true);
	}
}

void SignupCommonDialog::Open(int32_t kind, const wchar_t *message, Widget *parentScene)
{
	m_parentScene = parentScene;
	switch (kind) {
	case 0:
		OpenMessage(IDParam(RCO_TEMPLATE_DIALOG), IDParam(RCO_DIALOG_MSG), message);
		break;
	case 1:
	case 2:
		OpenWait(kind != 2);
		break;
	case 3:
		OpenMessage(IDParam(RCO_TEMPLATE_DIALOG_ONLINE_ID),
			    IDParam(RCO_DIALOG_ONLINE_ID), message);
		break;
	case 4:
		OpenMessage(IDParam(RCO_TEMPLATE_DIALOG_SIGNIN_ID),
			    IDParam(RCO_DIALOG_SIGNIN_ID), message);
		if (!SignupPlugin::IsFlagSet()) {
			Widget *desc = m_panel->FindChild(IDParam(RCO_DIALOG_SIGNIN_ID_DESC), 0);
			if (desc != NULL) {
				const wchar_t *str = SignupGetString(IDParam(RCO_MSG_CONFIRM_EMAIL_INFO));
				desc->SetString((str != NULL) ? wstring(str) : wstring());
			}
		}
		break;
	case 5:
		OpenCommonGui(message, 1);
		break;
	case 6:
		OpenCommonGui(message, 2);
		break;
	default:
		break;
	}
}

void SignupCommonDialogDismiss(int32_t result)
{
	if (s_commonDialog == NULL)
		return;
	s_commonDialog->Close(true);
	delete s_commonDialog;
	s_commonDialog = NULL;

	Callback1<int32_t> *cb = s_commonCallback;
	if (cb != NULL) {
		s_commonCallback = NULL;
		if (result != -2)
			cb->Invoke(result);
		delete cb;
	}
}

int32_t SignupCommonDialogShow(int32_t kind, const wchar_t *message,
			       Widget *parentScene, Callback1<int32_t> *callback)
{
	if (s_commonDialog != NULL) {
		s_commonDialog->Close(true);
		delete s_commonDialog;
		s_commonDialog = NULL;
		if (s_commonCallback != NULL) {
			Callback1<int32_t> *old = s_commonCallback;
			s_commonCallback = NULL;
			delete old;
		}
	}

	s_commonDialog = new SignupCommonDialog();
	if (s_commonDialog == NULL) {
		if (callback != NULL)
			delete callback;
		return SIGNUP_ERR_OUT_OF_MEMORY;
	}

	s_commonDialog->Open(kind, message, parentScene);
	s_commonCallback = callback;
	return 0;
}

void SignupCommonDialogClose()
{
	if (s_commonDialog == NULL)
		return;
	s_commonDialog->Close(false);
	delete s_commonDialog;
	s_commonDialog = NULL;
	if (s_commonCallback != NULL) {
		delete s_commonCallback;
		s_commonCallback = NULL;
	}
}

void SignupCommonDialogTerm()
{
	SignupCommonDialogClose();
}
