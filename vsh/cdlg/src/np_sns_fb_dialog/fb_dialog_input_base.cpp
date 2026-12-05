/*
 * SceNpSnsFacebookDialogPlugin: FbInputBaseView implementation.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <common/encoded_string.h>
#include <common/string_util.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_button_base.h>
#include <widget/w_text_box.h>
#include "fb_dialog_plugin.h"
#include "fb_dialog_job.h"
#include "fb_dialog_view_mgr.h"
#include "fb_dialog_controller.h"
#include "fb_dialog_input_base.h"

using namespace paf;
using namespace paf::ui;

static const char s_inputEmpty[] = "";

FbInputBaseView::FbInputBaseView(FbEventBus *bus, Plugin *plugin)
	: FbViewBase(bus, plugin), m_altPageId(s_inputEmpty, 0x7BC96F04), m_useAltPage(0),
	  m_emailBoxId(s_inputEmpty, 0x687895D7), m_passBoxId(s_inputEmpty, 0x9559D299),
	  m_okBtnId(s_inputEmpty, 0xBA8C98A3), m_cancelBtnId(s_inputEmpty, 0x4D84F6D1),
	  m_accountParam(NULL), m_passwordParam(NULL)
{
	sce_paf_memset(&m_accountBuf, 0, sizeof(m_accountBuf));
	sce_paf_memset(m_passwordBuf, 0, sizeof(m_passwordBuf));
}

FbInputBaseView::~FbInputBaseView()
{
}

int FbInputBaseView::Open()
{
	if (m_open != 0)
		return 0;
	m_useAltPage = (m_accountParam != NULL && m_accountParam->reserved != 0) ? 1 : 0;
	Plugin::PageOpenParam opt;
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageOpen(pageId, opt);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_plugin->PageActivate(pageId);
	int ret = SetupButtons();

	if (ret < 0)
		return ret;
	ret = SetupTextBoxes();
	if (ret < 0)
		return ret;
	m_open = 1;
	return Resume();
}

int FbInputBaseView::Resume()
{
	if (m_open == 0)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_plugin->PageActivate(m_id);
	if (m_accountParam != NULL) {
		int ret = PopulateEmail();

		if (ret < 0)
			return ret;
	}
	int ret = ClearPassword();

	UpdateOkButton();
	return ret;
}

int FbInputBaseView::Close()
{
	if (m_open != 0) {
		IDParam pageId = ActivePageId();
		Plugin::PageCloseParam opt;

		m_plugin->PageClose(pageId, opt);
	}
	m_open = 0;
	m_useAltPage = 0;
	return 0;
}

void FbInputBaseView::SetAccount(const void *ptr)
{
	m_accountParam = (const FbAccountId *)ptr;
}

void FbInputBaseView::SetPassword(const void *ptr)
{
	m_passwordParam = (const char *)ptr;
}

void FbInputBaseView::OnCancelButton()
{
}

void FbInputBaseView::OnOkButton()
{
}

void FbInputBaseView::OnEmailEditEnd()
{
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page != NULL && page->FindChild(m_emailBoxId, 0) != NULL)
		UpdateOkButton();
}

void FbInputBaseView::OnEmailEnter()
{
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page == NULL)
		return;
	TextBox *emailBox = (TextBox *)page->FindChild(m_emailBoxId, 0);

	if (emailBox == NULL)
		return;
	TextBox *passBox = (TextBox *)page->FindChild(m_passBoxId, 0);

	if (passBox != NULL) {
		passBox->SetCaretIndex(0);
		passBox->BeginEdit();
		UpdateOkButton();
	} else {
		emailBox->EndEdit();
	}
}

void FbInputBaseView::OnPassEditEnd()
{
	UpdateOkButton();
}

void FbInputBaseView::OnPassEnter()
{
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page == NULL)
		return;
	TextBox *passBox = (TextBox *)page->FindChild(m_passBoxId, 0);

	if (passBox != NULL)
		passBox->EndEdit();
}

int FbInputBaseView::SetupButtons()
{
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	Widget *cancelBtn = page->FindChild(m_cancelBtnId, 0);

	if (cancelBtn == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	cancelBtn->AddEventListener(0x10000008, new EventCBListener(CancelBtnCb, this), false);
	cancelBtn->m_event_enable |= 0x10;
	ScePafWidget_21125870(cancelBtn, 32);

	Widget *okBtn = page->FindChild(m_okBtnId, 0);

	if (okBtn == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	okBtn->AddEventListener(0x10000008, new EventCBListener(OkBtnCb, this), false);
	return 0;
}

int FbInputBaseView::SetupTextBoxes()
{
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	TextBox *emailBox = (TextBox *)page->FindChild(m_emailBoxId, 0);

	if (emailBox == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;

	TextBox::ImeParam emailIme;

	emailIme.type = 4;
	emailIme.filter = (int32_t (*)(wchar_t *, uint32_t *, const wchar_t *,
				       uint32_t))ScePafWidget_48D5B0D2;
	emailBox->SetImeParam(emailIme);
	emailBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
				   new EventCBListener(EmailEditEndCb, this), false);
	emailBox->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
				   new EventCBListener(EmailEnterCb, this), false);

	TextBox *passBox = (TextBox *)page->FindChild(m_passBoxId, 0);

	if (passBox == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;

	TextBox::ImeParam passIme;

	passIme.type = 1;
	passBox->SetImeParam(passIme);
	passBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
				  new EventCBListener(PassEditEndCb, this), false);
	passBox->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
				  new EventCBListener(PassEnterCb, this), false);
	return 0;
}

void FbInputBaseView::UpdateOkButton()
{
	wstring emailStr;
	wstring passStr;
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page == NULL)
		return;
	TextBox *emailBox = (TextBox *)page->FindChild(m_emailBoxId, 0);

	if (emailBox == NULL)
		return;
	emailBox->GetString(emailStr);
	TextBox *passBox = (TextBox *)page->FindChild(m_passBoxId, 0);

	if (passBox == NULL)
		return;
	passBox->GetString(passStr);

	bool enabled = (emailStr.size() != 0 && passStr.size() != 0);
	ButtonBase *okBtn = (ButtonBase *)page->FindChild(m_okBtnId, 0);

	if (okBtn == NULL)
		return;
	okBtn->Show(0xff, NULL, NULL, 0.0f);
	if (enabled)
		okBtn->Enable(false);
	else
		okBtn->Disable(false);
}

__attribute__((noinline)) int FbInputBaseView::ClearPassword()
{
	wstring empty;
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	TextBox *passBox = (TextBox *)page->FindChild(m_passBoxId, 0);

	if (passBox == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	passBox->SetString(empty);
	return 0;
}

__attribute__((noinline)) int FbInputBaseView::PopulateEmail()
{
	if (m_accountParam == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	IDParam pageId = ActivePageId();
	Widget *page = m_plugin->PageRoot(pageId);

	if (page == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	string utf8(m_accountParam->email);
	wstring utf16;

	common::Utf8ToUtf16(utf8, &utf16, 0);
	TextBox *emailBox = (TextBox *)page->FindChild(m_emailBoxId, 0);

	if (emailBox == NULL)
		return FB_DIALOG_ERROR_INVALID_STATE;
	emailBox->SetString(utf16);
	return 0;
}

void FbInputBaseView::EmailEditEndCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbInputBaseView *)ud)->OnEmailEditEnd();
}

void FbInputBaseView::EmailEnterCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbInputBaseView *)ud)->OnEmailEnter();
}

void FbInputBaseView::PassEditEndCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbInputBaseView *)ud)->OnPassEditEnd();
}

void FbInputBaseView::PassEnterCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbInputBaseView *)ud)->OnPassEnter();
}

void FbInputBaseView::CancelBtnCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbInputBaseView *)ud)->OnCancelButton();
}

void FbInputBaseView::OkBtnCb(int32_t ev, Handler *self, Event *e, void *ud)
{
	(void)ev;
	(void)self;
	(void)e;
	((FbInputBaseView *)ud)->OnOkButton();
}
