/*
 * DialogAuthView: SceCommonGuiDialog text-input passcode prompt with 4 masked
 * dot indicators and 15-second idle timeout (0x81001A58..0x810025E4).
 */
#include <stddef.h>
#include <stdint.h>
#include <common/encoded_string.h>
#include <thread/thread.h>
#include <widget/w_scene.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "auth_plugin.h"

using namespace paf;
using namespace paf::ui;

class DialogInputHandler : public CommonGuiDialogHandler {
public:
	DialogInputHandler(DialogAuthView *view) : m_view(view)
	{
	}

	virtual ~DialogInputHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		DialogAuthView *view = m_view;
		TextBox *tb = AUTH_WIDGET_CAST(TextBox,
					       SceCommonGuiDialog_8947FC23(view->m_dialogId, 22));
		tb->DeleteEventCallback(TextBox::CB_TEXT_BOX_EDIT_END,
					DialogAuthView::OnEditEndCallback, view);
		tb->DeleteEventCallback(TextBox::CB_TEXT_BOX_STRING_CHANGED,
					DialogAuthView::OnTextChangeCallback, view);
		SceCommonGuiDialog_11D35CB5(view->m_dialogId);
		view->m_dialogId = -1;
		thread::CallQueue::main_thread_callqueue.Enqueue("AuthPluginDelayEditEnd",
								 DelayEditEndCallback, this);
	}

	static void DelayEditEndCallback(void *data)
	{
		if (data != NULL) {
			DialogInputHandler *self = static_cast<DialogInputHandler *>(data);
			self->m_view->m_listener->OnViewResult(1, string(""));
		}
	}

private:
	DialogAuthView *m_view;
};

DialogAuthView::DialogAuthView(float timeout) : AuthView(timeout), m_dialogId(-1)
{
}

DialogAuthView::~DialogAuthView()
{
}

void DialogAuthView::OpenDialog(const wstring &prompt)
{
	Plugin *plugin = Plugin::Find("auth_plugin");
	CommonGuiInputDialogParam param;

	param.wait = false;
	param.handler = NULL;
	param.outText = NULL;
	param.thirdButton = false;
	param.imeType = 0;

	param.resourcePlugin = plugin;
	param.text = prompt;
	param.maxLength = GetMaxLength();
	param.handler = new DialogInputHandler(this);
	param.imeType = 2;
	m_dialogId = SceCommonGuiDialog_7C019CF0(&param);

	TextBox *tb = AUTH_WIDGET_CAST(TextBox, SceCommonGuiDialog_8947FC23(m_dialogId, 22));

	tb->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
			     new EventCBListener(OnEditEndCallback, this), true);
	tb->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
			     new EventCBListener(OnTextChangeCallback, this), true);
	tb->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f));

	math::v4 tbSize = *tb->GetSize(0);
	Plugin::TemplateOpenParam tplParam;

	plugin->TemplateOpen(tb, IDParam((uint32_t)0x4852BD17), tplParam);
	Widget *dotBox = tb->FindChild(IDParam((uint32_t)0x6B835E44), 0);

	for (uint32_t i = 0; i < GetMaxLength(); ++i) {
		Widget *slot = dotBox->GetChild(i);
		math::v4 slotSize = *slot->GetSize(0);

		slot->SetSize(math::v4(slotSize.extract_x(), tbSize.extract_y(),
				       slotSize.extract_z(), 0.0f));
		Widget *dot = slot->GetChild(0);

		dot->Hide(0xff, NULL, NULL, 0.0f);
		m_dots.push_back(dot);
	}

	SceCommonGuiDialog_8947FC23(m_dialogId, 13)->DestroyWidget();
	SceCommonGuiDialog_8947FC23(m_dialogId, 12)->Hide(0xff, NULL, NULL, 0.0f);
}

int32_t DialogAuthView::Open(const wstring &prompt)
{
	Plugin *plugin = Plugin::Find("auth_plugin");
	Plugin::PageOpenParam openParam;

	openParam.option = 1;
	Scene *page = plugin->PageOpen(IDParam(string("auth_dialog_page")), openParam);

	OpenDialog(prompt);
	StartTimer(page);
	return 0;
}

int32_t DialogAuthView::SetPrompt(const wstring &prompt)
{
	Close(kAuthViewReopenResult);
	return Open(prompt);
}

void DialogAuthView::Close(int32_t result)
{
	Plugin *plugin = Plugin::Find("auth_plugin");

	plugin->PageClose(IDParam(string("auth_dialog_page")), Plugin::PageCloseParam());

	if (m_dialogId != -1) {
		TextBox *tb = AUTH_WIDGET_CAST(TextBox,
					       SceCommonGuiDialog_8947FC23(m_dialogId, 22));
		tb->DeleteEventCallback(TextBox::CB_TEXT_BOX_EDIT_END, OnEditEndCallback, this);
		tb->DeleteEventCallback(TextBox::CB_TEXT_BOX_STRING_CHANGED, OnTextChangeCallback,
					this);
		SceCommonGuiDialog_11D35CB5(m_dialogId);
		m_dialogId = -1;
	}

	m_dots.clear();
	if (result != kAuthViewReopenResult)
		m_listener->OnViewClosed(result);
}

void DialogAuthView::OnTextChange(int32_t type, Handler *self)
{
	uint32_t len = 0;
	uint32_t maxLen = GetMaxLength();
	Text *text = static_cast<Text *>(self);

	text->GetLength(len);
	for (uint32_t i = 0; i < maxLen; ++i) {
		if (i < len)
			m_dots.at(i)->Show(0xff, NULL, NULL, 0.0f);
		else
			m_dots.at(i)->Hide(0xff, NULL, NULL, 0.0f);
	}

	Scene *scene = text->m_scene;

	if (len == maxLen) {
		StopTimer(scene);
		string input = SceCommonGuiDialog_1D4E3C83(m_dialogId);
		TextBox *tb = AUTH_WIDGET_CAST(TextBox,
					       SceCommonGuiDialog_8947FC23(m_dialogId, 22));
		tb->DeleteEventCallback(TextBox::CB_TEXT_BOX_EDIT_END, OnEditEndCallback, this);
		tb->DeleteEventCallback(TextBox::CB_TEXT_BOX_STRING_CHANGED, OnTextChangeCallback,
					this);
		SceCommonGuiDialog_11D35CB5(m_dialogId);
		m_dialogId = -1;
		m_listener->OnViewResult(0, string(input));
	} else {
		StartTimer(scene);
	}
}

void DialogAuthView::OnTextChangeCallback(int32_t type, Handler *self, Event *e, void *data)
{
	if (data != NULL)
		static_cast<DialogAuthView *>(data)->OnTextChange(type, self);
}

void DialogAuthView::OnEditEnd(int32_t type, Handler *self, Event *e)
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
		m_listener->OnViewResult(1, string(""));
}

void DialogAuthView::OnEditEndCallback(int32_t type, Handler *self, Event *e, void *data)
{
	if (data != NULL)
		static_cast<DialogAuthView *>(data)->OnEditEnd(type, self, e);
}

void DialogAuthView::OnTimeout(int32_t type, Handler *self, Event *e)
{
	m_listener->OnViewResult(3, string(""));
}
