/*
 * SceTwLoginDialogPlugin: TwLoginPage UI controller and textbox listeners.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <std/string.h>
#include <std/string>
#include <math/using_vectormath/v4.h>
#include <common/string_util.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_style.h>
#include <widget/core/widget.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include <widget/core/event.h>
#include "tw_login_page.h"

using namespace paf;

static math::v4 s_headerDimColor(0.0f, 173.0f / 255.0f, 238.0f / 255.0f, 1.0f);

/* TextBox change event listeners */
class TwTextBoxNoopListener : public ui::EventListener {
public:
	TwTextBoxNoopListener() {}
	virtual ~TwTextBoxNoopListener() {}
	virtual int32_t Do(int32_t event, ui::Handler *handler, ui::Event *ev)
	{
		(void)event;
		(void)handler;
		(void)ev;
		return 0;
	}
};

class TwUsernameChangeListener : public ui::EventListener {
public:
	explicit TwUsernameChangeListener(TwLoginPage *page) : m_page(page) {}
	virtual ~TwUsernameChangeListener() {}
	virtual int32_t Do(int32_t event, ui::Handler *handler, ui::Event *ev)
	{
		(void)event;
		(void)handler;
		(void)ev;
		m_page->OnUsernameChanged();
		return 0;
	}

	TwLoginPage *m_page;
};

class TwPasswordChangeListener : public ui::EventListener {
public:
	explicit TwPasswordChangeListener(TwLoginPage *page) : m_page(page) {}
	virtual ~TwPasswordChangeListener() {}
	virtual int32_t Do(int32_t event, ui::Handler *handler, ui::Event *ev)
	{
		(void)event;
		(void)handler;
		(void)ev;
		m_page->OnPasswordChanged();
		return 0;
	}

	TwLoginPage *m_page;
};

/* Helpers for finding typed child widgets */
static inline ui::TextBox *FindTextBox(ui::Widget *root, uint32_t idHash)
{
	if (root->FindChild(IDParam("", idHash), 0) != NULL &&
	    root->FindChild(IDParam("", idHash), 0)->IsInherit(ui::Widget::TypeName()))
		return (ui::TextBox *)root->FindChild(IDParam("", idHash), 0);
	return NULL;
}

static inline ui::Button *FindButton(ui::Widget *root, uint32_t idHash)
{
	if (root->FindChild(IDParam("", idHash), 0) != NULL &&
	    root->FindChild(IDParam("", idHash), 0)->IsInherit(ui::Button::TypeName()))
		return (ui::Button *)root->FindChild(IDParam("", idHash), 0);
	return NULL;
}

static inline ui::Text *FindText(ui::Widget *root, uint32_t idHash)
{
	if (root->FindChild(IDParam("", idHash), 0) != NULL &&
	    root->FindChild(IDParam("", idHash), 0)->IsInherit(ui::Text::TypeName()))
		return (ui::Text *)root->FindChild(IDParam("", idHash), 0);
	return NULL;
}

/* TwLoginPage */
TwLoginPage::TwLoginPage()
	: m_app(NULL), m_pageWidget(NULL), m_username(), m_password(), m_appBackRef(NULL),
	  m_mode(0), m_bgTextureId(0), m_dimHeader(0), m_colorFlag(0)
{
	sce_paf_memset(&m_bgColor, 0, sizeof(m_bgColor));
	sce_paf_memset(&m_textColor, 0, sizeof(m_textColor));
}

TwLoginPage::~TwLoginPage()
{
}

void TwLoginPage::OnPageInit(ui::Widget *pageWidget)
{
	math::v4 textColor((float)m_textColor.r / 255.0f, (float)m_textColor.g / 255.0f,
			   (float)m_textColor.b / 255.0f, (float)m_textColor.a / 255.0f);
	math::v4 bgColor((float)m_bgColor.r / 255.0f, (float)m_bgColor.g / 255.0f,
			 (float)m_bgColor.b / 255.0f, (float)m_bgColor.a / 255.0f);

	m_pageWidget = pageWidget;

	ui::TextBox *userBox = FindTextBox(pageWidget, TW_WIDGET_USERNAME_BOX_ID);

	if (userBox != NULL) {
		userBox->AddEventListener(TW_EV_TEXTBOX_CHANGE, new TwUsernameChangeListener(this),
					  false);
		userBox->AddEventListener(TW_EV_BUTTON_DECIDE, new TwTextBoxNoopListener(), false);
		userBox->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0, textColor);
		userBox->SetCaretIndex(0);
	}

	ui::TextBox *passBox = FindTextBox(pageWidget, TW_WIDGET_PASSWORD_BOX_ID);

	if (passBox != NULL) {
		passBox->AddEventListener(TW_EV_TEXTBOX_CHANGE, new TwPasswordChangeListener(this),
					  false);
		passBox->AddEventListener(TW_EV_BUTTON_DECIDE, new TwTextBoxNoopListener(), false);
		passBox->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0, textColor);
	}

	ui::Button *cancelBtn = FindButton(pageWidget, TW_WIDGET_CANCEL_BTN_ID);

	if (cancelBtn != NULL) {
		cancelBtn->m_event_enable |= 0xFFF0;
		cancelBtn->AddEventListener(TW_EV_BUTTON_DECIDE,
					    new ui::EventCBListener(OnCancelClick, this), true);
		ScePafWidget_21125870(cancelBtn, 32);
		if (m_mode != 2 && m_colorFlag != 0) {
			graph::DrawObj *drawObj = cancelBtn->GetDrawObj(0);

			if (drawObj != NULL)
				drawObj->SetColor(textColor);
		}
	}

	ui::Button *loginBtn = FindButton(pageWidget, TW_WIDGET_LOGIN_BTN_ID);

	if (loginBtn != NULL) {
		loginBtn->m_event_enable |= 0xFFF0;
		loginBtn->AddEventListener(TW_EV_BUTTON_DECIDE,
					   new ui::EventCBListener(OnLoginClick, this), true);
		loginBtn->Disable(false);
		if (m_mode != 2 && m_colorFlag != 0) {
			graph::DrawObj *drawObj = loginBtn->GetDrawObj(0);

			if (drawObj != NULL)
				drawObj->SetColor(textColor);
		}
	}

	if (m_mode != 2) {
		static const uint32_t labelIds[4] = {
			TW_WIDGET_LABEL_TITLE_ID,
			TW_WIDGET_LABEL_USER_ID,
			TW_WIDGET_LABEL_PASS_ID,
			TW_WIDGET_LABEL_DESC_ID,
		};

		for (int i = 0; i < 4; ++i) {
			ui::Text *label = FindText(pageWidget, labelIds[i]);

			if (label != NULL)
				label->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0,
							 textColor);
		}
	}

	ui::Widget *bgPlane = pageWidget->FindChild(IDParam("", TW_WIDGET_BG_PLANE_ID), 0);

	if (bgPlane != NULL) {
		if (m_bgTextureId != 0) {
			intrusive_ptr<graph::Surface> surf = m_app->GetTexture(m_bgTextureId);

			bgPlane->SetTexture(surf);
		}
		if (m_mode != 2)
			bgPlane->SetColor(bgColor, NULL, 0, 0x10001, 0.0f, NULL, NULL);
	}

	if (m_mode != 2) {
		ui::Widget *headerPlane =
			pageWidget->FindChild(IDParam("", TW_WIDGET_HEADER_PLANE_ID), 0);

		if (headerPlane != NULL && m_dimHeader == 1)
			headerPlane->SetColor(s_headerDimColor, NULL, 0, 0x10001, 0.0f, NULL,
					      NULL);
	}

	TwInfobar infobar;

	infobar.Show();
}

void TwLoginPage::OnUsernameChanged()
{
	wstring text;
	ui::TextBox *userBox = FindTextBox(m_pageWidget, TW_WIDGET_USERNAME_BOX_ID);
	ui::TextBox *passBox = FindTextBox(m_pageWidget, TW_WIDGET_PASSWORD_BOX_ID);
	ui::Button *loginBtn = FindButton(m_pageWidget, TW_WIDGET_LOGIN_BTN_ID);

	if (userBox != NULL) {
		userBox->GetString(text);
		common::Utf16ToUtf8(text, &m_username);
	}
	if (passBox != NULL) {
		passBox->GetString(text);
		common::Utf16ToUtf8(text, &m_password);
	}
	if (loginBtn != NULL) {
		loginBtn->Disable(false);
		if (!m_username.empty() && !m_password.empty())
			loginBtn->Enable(false);
	}
	if (passBox != NULL)
		passBox->BeginEdit();
}

void TwLoginPage::OnPasswordChanged()
{
	wstring text;
	ui::TextBox *userBox = FindTextBox(m_pageWidget, TW_WIDGET_USERNAME_BOX_ID);
	ui::TextBox *passBox = FindTextBox(m_pageWidget, TW_WIDGET_PASSWORD_BOX_ID);
	ui::Button *loginBtn = FindButton(m_pageWidget, TW_WIDGET_LOGIN_BTN_ID);

	if (userBox != NULL) {
		userBox->GetString(text);
		common::Utf16ToUtf8(text, &m_username);
	}
	if (passBox != NULL) {
		passBox->GetString(text);
		common::Utf16ToUtf8(text, &m_password);
	}
	if (loginBtn != NULL) {
		loginBtn->Disable(false);
		if (!m_username.empty() && !m_password.empty())
			loginBtn->Enable(false);
	}
	if (passBox != NULL)
		passBox->EndEdit();
}

void TwLoginPage::ResetPassword()
{
	wstring empty;
	ui::Widget *passBox = m_pageWidget->FindChild(IDParam("", TW_WIDGET_PASSWORD_BOX_ID), 0);

	if (passBox != NULL)
		passBox->SetString(empty);
	m_password.clear();

	ui::Button *loginBtn = FindButton(m_pageWidget, TW_WIDGET_LOGIN_BTN_ID);

	if (loginBtn != NULL)
		loginBtn->Disable(false);
}

void TwLoginPage::OnCancelClick(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TwLoginPage *self = (TwLoginPage *)userData;

	TwInfobar infobar;

	infobar.Hide();
	self->m_app->ClosePage(self->m_pageWidget->m_name.GetIDHash());
	self->m_app->FinishDialog(SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
}

void TwLoginPage::OnLoginClick(int event, ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)event;
	(void)handler;
	(void)ev;
	TwLoginPage *self = (TwLoginPage *)userData;

	new TwJobItem(self->m_appBackRef, self, self, "TwitterLoginJob");
}
