/*
 * PageAuthView: full-page screen-lock passcode view with 500ms fade-out close
 * animation (0x810025E4..0x81002E00).
 */
#include <stddef.h>
#include <stdint.h>
#include <common/encoded_string.h>
#include <inputdevice/inputdevice.h>
#include <timer/timer.h>
#include <widget/w_scene.h>
#include "auth_plugin.h"

using namespace paf;
using namespace paf::ui;

PageAuthView::PageAuthView(float timeout) : AuthView(timeout)
{
}

PageAuthView::~PageAuthView()
{
}

int32_t PageAuthView::Open(const wstring &prompt)
{
	Plugin *plugin = Plugin::Find("auth_plugin");
	Plugin::PageOpenParam openParam;
	Scene *page = plugin->PageOpen(IDParam((uint32_t)0x892604C8), openParam);

	if (page == NULL)
		return -1;

	TextBox *tb = AUTH_WIDGET_CAST(TextBox,
				       page->FindChild(IDParam((uint32_t)0xE9AD18B1), 0));

	tb->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
			     new EventCBListener(OnTextBoxCallback, this), true);
	tb->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
			     new EventCBListener(OnTextBoxCallback, this), true);
	tb->BeginEdit();
	StartTimer(page);
	return 0;
}

int32_t PageAuthView::SetPrompt(const wstring &prompt)
{
	Close(kAuthViewReopenResult);
	return Open(prompt);
}

void PageAuthView::Close(int32_t result)
{
	Plugin *plugin = Plugin::Find("auth_plugin");

	if (result == kAuthViewReopenResult) {
		plugin->PageClose(IDParam((uint32_t)0x892604C8), Plugin::PageCloseParam());
		return;
	}

	Scene *page = plugin->PageRoot(IDParam((uint32_t)0x892604C8));

	if (page != NULL) {
		ScePafMisc_CAABF0B0(0x7F, 500.0f);
		page->m_user_data[0] = (void *)result;
		page->SetTimeoutEvent(0, 500.0f, OnFadeOutCallback, this);
		page->SetMetaAlpha(0.0f, new Timer(500.0f, Timer::FUNC_QUAD_IN));
	} else {
		m_listener->OnViewClosed(result);
	}
}

void PageAuthView::OnTimeout(int32_t type, Handler *self, Event *e)
{
	m_listener->OnViewResult(3, string(""));
}

void PageAuthView::OnEditEnd(Handler *self)
{
	if (m_listener == NULL)
		return;

	common::EncodedString enc;
	wstring wstr;

	static_cast<Widget *>(self)->GetString(wstr);
	string utf8(ScePafMisc_A7C6AF5C(
		ScePafMisc_7709D1B2(&enc, wstr, common::EncodedString::Encoding_Utf16)));

	ScePafMisc_B45A7521(&enc);

	if (utf8.size() == GetMaxLength())
		m_listener->OnViewResult(0, string(utf8));
	else
		m_listener->OnViewResult(1, string(utf8));
}

void PageAuthView::OnTextBoxCallback(int32_t type, Handler *self, Event *e, void *data)
{
	if (data == NULL)
		return;

	PageAuthView *view = static_cast<PageAuthView *>(data);

	switch (type) {
	case TextBox::CB_TEXT_BOX_EDIT_END:
		view->OnEditEnd(self);
		break;
	case TextBox::CB_TEXT_BOX_STRING_CHANGED: {
		uint32_t len = 0;
		TextBox *tb = static_cast<TextBox *>(self);

		tb->GetLength(len);
		if (len == view->GetMaxLength()) {
			view->StopTimer(tb->m_scene);
			tb->EndEdit();
		} else {
			view->StartTimer(tb->m_scene);
		}
		break;
	}
	default:
		break;
	}
}

void PageAuthView::OnFadeOutFinished(Handler *self)
{
	Plugin *plugin = Plugin::Find("auth_plugin");

	plugin->PageClose(IDParam((uint32_t)0x892604C8), Plugin::PageCloseParam());
	m_listener->OnViewClosed((int32_t)(intptr_t)static_cast<Widget *>(self)->m_user_data[0]);
}

void PageAuthView::OnFadeOutCallback(int32_t type, Handler *self, Event *e, void *data)
{
	if (data != NULL && type == Handler::CB_TIMEOUT)
		static_cast<PageAuthView *>(data)->OnFadeOutFinished(self);
}
