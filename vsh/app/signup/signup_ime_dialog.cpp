/*
 * signup_ime_dialog.cpp: page_ime text input dialog (0x81021538..0x81022048).
 */
#include <stddef.h>
#include <stdint.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_scene.h>
#include <widget/w_text_box.h>
#include "signup_env.h"
#include "signup_internal.h"
#include "signup_plugin.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;

#define RCO_PAGE_IME			0xEF876B83U
#define RCO_BASE			0x1405DF66U
#define RCO_TITLE			0x3C6DE1B7U
#define RCO_TEXT_BOX			0x80FA18EDU
#define RCO_TEMPLATE_INPUT_CAUTION	0x87294D51U
#define RCO_INPUT_CAUTION		0xF1A9DB9CU
#define RCO_STYLE_BUTTON_HINT		0x4B29908DU

#define SIGNUP_ERR_ALREADY_OPEN		static_cast<int32_t>(0x80AF0020U)
#define SCE_IME_LANG_JAPANESE		0x4000U

class SignupImeDialog : public PageDialogBase {
public:
	SignupImeDialog();
	virtual ~SignupImeDialog();

	virtual void Close(bool animate);

	void ConfigureIme(TextInputField *field);
	void Open(const SignupImeDialogParam *param);
	void OnEnterPressed(EventListener *listener, int32_t type, Handler *self,
			    Event *e, void *userData);
	void OnEditEnd(EventListener *listener, int32_t type, Handler *self,
		       Event *e, void *userData);
	void OnHintPressed(EventListener *listener, int32_t type, Handler *self,
			   Event *e, void *userData);
	void OnHintClosed(void *userData);

	TextBox *m_textBox;
	Callback2<Widget *, Callback0 *> *m_hintCallback;
	bool m_hintOpen;
};

class ImeHintResumeCallback : public Callback0 {
public:
	typedef void (SignupImeDialog::*Method)(void *);

	ImeHintResumeCallback(SignupImeDialog *obj, Method method, void *userData)
		: m_obj(obj), m_method(method), m_userData(userData)
	{
	}

	virtual ~ImeHintResumeCallback() {}

	virtual void Invoke()
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(m_userData);
	}

	SignupImeDialog *m_obj;
	Method m_method;
	void *m_userData;
};

static SignupImeDialog *s_imeDialog = NULL;
static Callback1<const wchar_t *> *s_imeCallback = NULL;

SignupImeDialog::SignupImeDialog()
	: m_textBox(NULL), m_hintCallback(NULL), m_hintOpen(false)
{
}

SignupImeDialog::~SignupImeDialog()
{
}

void SignupImeDialog::Close(bool animate)
{
	if (!animate)
		m_textBox->EndEdit();
	PageDialogBase::Close(animate);
}

void SignupImeDialog::ConfigureIme(TextInputField *field)
{
	TextBox::ImeParam ime;
	switch (field->m_fieldType) {
	case 1:
		ime.type = 2;
		break;
	case 2:
		ime.type = 2;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(ScePafWidget_48D5B0D2);
		break;
	case 3:
		ime.type = 1;
		break;
	case 4:
		ime.type = 1;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(ScePafWidget_48D5B0D2);
		break;
	case 5:
		ime.type = 1;
		break;
	case 6:
		ime.type = 4;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(ScePafWidget_48D5B0D2);
		break;
	case 7:
		ime.type = 1;
		break;
	case 8:
		if (g_postalCodeEnabled) {
			ime.supportedLanguages = SCE_IME_LANG_JAPANESE;
			ime.languagesForced = true;
		}
		break;
	default:
		break;
	}
	m_textBox->SetImeParam(ime);
}

static void CompleteImeDialog(const wchar_t *text)
{
	SignupImeDialog *dlg = s_imeDialog;
	if (dlg == NULL)
		return;

	if (text == NULL) {
		dlg->m_canceled = true;
		SignupPlayCommonSE(1, 1.0f);
	}

	dlg->Close(true);
	if (s_imeDialog != NULL) {
		delete s_imeDialog;
		s_imeDialog = NULL;
	}

	Callback1<const wchar_t *> *cb = s_imeCallback;
	if (cb != NULL) {
		s_imeCallback = NULL;
		cb->Invoke(text);
		delete cb;
	}
}

void SignupImeDialog::OnEnterPressed(EventListener *listener, int32_t type, Handler *self,
				     Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	m_textBox->EndEdit();
}

void SignupImeDialog::OnEditEnd(EventListener *listener, int32_t type, Handler *self,
				Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (!m_hintOpen) {
		wstring text;
		m_textBox->GetString(text);
		CompleteImeDialog(text.c_str());
	}
}

void SignupImeDialog::OnHintPressed(EventListener *listener, int32_t type, Handler *self,
				    Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	m_hintOpen = true;
	m_textBox->EndEdit();
	if (m_hintCallback != NULL) {
		m_hintCallback->Invoke(
			static_cast<Widget *>(self),
			new ImeHintResumeCallback(this, &SignupImeDialog::OnHintClosed, NULL));
	}
}

void SignupImeDialog::OnHintClosed(void *userData)
{
	(void)userData;
	m_hintOpen = false;
	m_textBox->BeginEdit();
}

void SignupImeDialog::Open(const SignupImeDialogParam *param)
{
	m_pageId.SetIDHash(RCO_PAGE_IME);
	m_fadeTarget = param->fadeTarget;
	m_fadeEnabled = true;
	m_hintCallback = SignupPlugin::HasFrontTouch() ? param->hintCallback : NULL;

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 1;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);

	Widget *title = m_scene->FindChild(IDParam(RCO_TITLE), 0);
	if (m_hintCallback != NULL) {
		math::v4 pos(5.0f, 0.0f, 0.0f, 0.0f);
		math::v4 size(64.0f, 64.0f, 0.0f, 0.0f);
		float extraWidth = pos.extract_x() + size.extract_x();
		size = *title->GetSize(0);
		size.set_x(size.extract_x() - extraWidth);
		title->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

		pos = title->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(pos.extract_x() - extraWidth * 0.5f);
		title->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		SignupSetAutoShrinkText(title, param->title, extraWidth);
	} else {
		SignupSetAutoShrinkText(title, param->title, 0.0f);
	}

	m_textBox = static_cast<TextBox *>(m_scene->FindChild(IDParam(RCO_TEXT_BOX), 0));
	m_textBox->SetMaxLength(param->field->m_maxLen);
	m_textBox->SetString(wstring(param->field->c_str()));
	ScePafWidget_3CA096AE(m_textBox, wstring(param->guideText));

	if (param->field->m_fieldType == 7)
		m_textBox->SetPasswordMode(true);

	if (param->caution != NULL) {
		math::v4 boxSize = *m_textBox->GetSize(0);
		boxSize.set_x(60.0f);
		m_textBox->SetSize(boxSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

		SignupTemplateOpen(m_panel, IDParam(RCO_TEMPLATE_INPUT_CAUTION),
				   Plugin::TemplateOpenParam());
		Text *caution = static_cast<Text *>(
			m_panel->FindChild(IDParam(RCO_INPUT_CAUTION), 0));
		caution->SetString(wstring(param->caution));
	}

	ConfigureIme(param->field);

	m_textBox->AddEventListener(
		TextBox::CB_TEXT_BOX_ENTER_PRESSED,
		new MemberEventListener<SignupImeDialog>(
			this, &SignupImeDialog::OnEnterPressed, NULL),
		false);
	m_textBox->AddEventListener(
		TextBox::CB_TEXT_BOX_EDIT_END,
		new MemberEventListener<SignupImeDialog>(
			this, &SignupImeDialog::OnEditEnd, NULL),
		false);

	if (m_hintCallback != NULL) {
		Widget *hintBtn = SignupCreateWidget(
			title, Button::TypeName(), IDParam(), IDParam(RCO_STYLE_BUTTON_HINT));
		hintBtn->SetPos(math::v4(5.0f, 0.0f, 0.0f, 0.0f),
				NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		hintBtn->SetSize(math::v4(64.0f, 64.0f, 0.0f, 0.0f),
				 NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		hintBtn->SetAlign(1, hintBtn->m_align_y, hintBtn->m_align_z, NULL);
		title->SetOrigin(2, 4, 0, NULL);
		hintBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<SignupImeDialog>(
				this, &SignupImeDialog::OnHintPressed, NULL),
			false);
	}

	SignupPlayCommonSE(4, 1.0f);
	PageDialogBase::PrepareAndShow(true);
	m_textBox->BeginEdit();
}

void SignupImeDialogInit()
{
	s_imeDialog = NULL;
	s_imeCallback = NULL;
}

void SignupImeDialogTerm()
{
	if (s_imeDialog == NULL)
		return;

	s_imeDialog->Close(false);
	delete s_imeDialog;
	s_imeDialog = NULL;

	if (s_imeCallback != NULL) {
		delete s_imeCallback;
		s_imeCallback = NULL;
	}
}

void SignupImeDialogClose()
{
	SignupImeDialogTerm();
}

int32_t SignupImeDialogOpen(const SignupImeDialogParam *param)
{
	if (s_imeDialog != NULL) {
		delete param->callback;
		return SIGNUP_ERR_ALREADY_OPEN;
	}

	s_imeCallback = param->callback;
	SignupImeDialog *dlg = new SignupImeDialog();
	s_imeDialog = dlg;
	dlg->Open(param);
	return 0;
}
