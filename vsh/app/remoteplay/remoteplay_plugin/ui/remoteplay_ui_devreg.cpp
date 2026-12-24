/* The pages that register a PS3. */
#include <common/char_encoding.h>
#include <std/stdlib.h>
#include <thread/thread.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button_base.h>
#include <widget/w_camera.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text_box.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "../precli/sa.h"
#include "../remoteplay_plugin.h"
#include "remoteplay_app.h"
#include "remoteplay_ui.h"
#include "resource_id.h"

using namespace paf;

/* where Sony built this file from, for CheckMemory */
#define SOURCE_FILE	"W:\\Build\\J01509657\\vsh\\app\\remoteplay\\remoteplay_plugin\\ui\\remoteplay_ui_devreg.cpp"

/* the number's digits with the spaces the user may type */
#define PIN_LENGTH_MAX		10

/* how far the page moves while the keyboard is open */
#define INPUT_CAMERA_OFFSET	20.0f

static ui::BusyIndicator *s_busyIndicator;

/* after a registration's error: back to the number */
class RegisterErrorHandler : public CommonGuiDialogHandler {
public:
	virtual ~RegisterErrorHandler()
	{
	}

	/* back to the page the PIN is entered on */
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		g_app->PopPage(PageWizard::TRANSITION_TURN_BACKWARD);
	}
};

static void OnOpeningNext(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnOpeningViewReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnDevregOpeningPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	if (!g_app->m_readyShown) {
		page->Hide(0xff, NULL, NULL, 0.0f);
		page->AddEventCallback(EVENT_PAGE_READY, OnFirstPageReady, NULL);
	}

	SetButtonCallback(page, IDParam(RID_DEVREG_OPENING_BUTTON_NEXT), OnOpeningNext, NULL);

	ui::ScrollViewBase *view = static_cast<ui::ScrollViewBase *>(
		page->FindChild(IDParam(RID_DEVREG_OPENING_SCROLL_VIEW), 0));
	if (view != NULL) {
		view->Hide(0xff, NULL, NULL, 0.0f);
		view->SetSnapTime(0.0f);
		view->AddEventCallback(EVENT_PAGE_READY, OnOpeningViewReady, NULL);
	}
}

static void OnFromMenuNext(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnFromMenuBack(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnDevregFromMenuPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	SetButtonCallback(page, IDParam(RID_DEVREG_FROMMENU_BUTTON_NEXT), OnFromMenuNext, NULL);
	SetButtonCallback(page, IDParam(RID_DEVREG_FROMMENU_BUTTON_BACK), OnFromMenuBack, NULL);
	HideSettings();
}

static void OnInputBack(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnInputRegister(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnInputBegin(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnInputEnter(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnInputEnd(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnDevregInputPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	CheckMemory(SOURCE_FILE, 224);

	SetButtonCallback(page, IDParam(RID_DEVREG_INPUT_BUTTON_BACK), OnInputBack, NULL);
	ui::Widget *button = SetButtonCallback(page, IDParam(RID_DEVREG_INPUT_BUTTON_REGISTER),
					       OnInputRegister, NULL);
	if (button != NULL)
		static_cast<ui::ButtonBase *>(button)->Disable(false);

	ui::TextBox *textBox =
		static_cast<ui::TextBox *>(page->FindChild(IDParam(RID_DEVREG_INPUT_TEXT_BOX), 0));
	if (textBox != NULL) {
		textBox->SetSelectionMode(false);
		if (textBox->SetEditMode(true) >= 0 &&
		    textBox->SetEditAutoTransitionMode(false) >= 0)
			textBox->SetMaxLength(PIN_LENGTH_MAX);

		ui::TextBox::ImeParam imeParam;
		imeParam.supportedLanguages = 4;
		imeParam.languagesForced = false;
		imeParam.type = 2;
		textBox->SetImeParam(imeParam);
		textBox->AddEventCallback(ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, OnInputBegin, NULL);
		textBox->AddEventCallback(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, OnInputEnter,
					  NULL);
		textBox->AddEventCallback(ui::TextBox::CB_TEXT_BOX_EDIT_END, OnInputEnd, NULL);
	}
}

static void OnRegisteringDelete(ui::Widget *widget, void *data)
{
	g_app->AbortRegister();
	g_app->JoinRegister();
}

static void OnRegisteringCancel(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnRegistered(int result, const PrecliRecord *record, const uint8_t *mac);

void OnDevregRegisteringPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	page->AddDeleteCB(OnRegisteringDelete, NULL);

	SetButtonCallback(page, IDParam(RID_DEVREG_REGISTERING_BUTTON_CANCEL), OnRegisteringCancel,
			  NULL);
	s_busyIndicator = static_cast<ui::BusyIndicator *>(
		page->FindChild(IDParam(RID_DEVREG_REGISTERING_BUSYINDICATOR), 0));
	if (s_busyIndicator != NULL)
		s_busyIndicator->Start();
	g_app->StartRegister(OnRegistered);
}

static void OnRegisteredNext(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnDevregRegisteredPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	g_app->m_plugin->PageClose(IDParam(RID_CONNECT_PAGE), Plugin::PageCloseParam());
	CloseSettings();

	SetButtonCallback(page, IDParam(RID_DEVREG_REGISTERED_BUTTON_NEXT), OnRegisteredNext, NULL);
}

static void OnOpeningNext(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (g_app->PushPage(IDParam(RID_DEVREG_INPUT_PAGE), PageWizard::TRANSITION_TURN_FORWARD))
		static_cast<ui::ButtonBase *>(self)->Disable(false);
}

static void OnOpeningViewReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::ScrollViewBase *view = static_cast<ui::ScrollViewBase *>(self);

	if (view != NULL) {
		view->SetSnapTime(-1.0f);
		view->Show(0xff, NULL, NULL, 0.0f);
	}
}

static void OnFromMenuNext(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (g_app->PushPage(IDParam(RID_DEVREG_INPUT_PAGE), PageWizard::TRANSITION_TURN_FORWARD))
		static_cast<ui::ButtonBase *>(self)->Disable(false);
}

static void OnFromMenuBack(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (g_app->IsTransitioning())
		return;

	static_cast<ui::ButtonBase *>(self)->Disable(false);
	ShowSettings();
	ui::Scene *session = g_app->m_plugin->PageRoot(IDParam(RID_CONNECT_PAGE));
	if (session != NULL) {
		g_app->CloseWizard();
	} else {
		g_app->ClosePages();
		g_app->PushPage(IDParam(RID_READY_PAGE), 0);
		EnableReadyButtons(false);
	}
}

static void OnInputRegister(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self)->m_scene;
	ui::TextBox *textBox =
		static_cast<ui::TextBox *>(page->FindChild(IDParam(RID_DEVREG_INPUT_TEXT_BOX), 0));

	if (textBox != NULL && !textBox->IsEditing()) {
		g_app->AbortClient();
		if (g_app->PushPage(IDParam(RID_DEVREG_REGISTERING_PAGE),
				    PageWizard::TRANSITION_TURN_FORWARD))
			static_cast<ui::ButtonBase *>(self)->Disable(false);
	}
}

static void OnInputBack(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self)->m_scene;
	ui::TextBox *textBox =
		static_cast<ui::TextBox *>(page->FindChild(IDParam(RID_DEVREG_INPUT_TEXT_BOX), 0));

	if (textBox != NULL && !textBox->IsEditing() &&
	    g_app->PopPage(PageWizard::TRANSITION_TURN_BACKWARD))
		static_cast<ui::ButtonBase *>(self)->Disable(false);
}

static inline void MoveCamera(ui::Widget *widget, float offset)
{
	ui::Widget *camera = widget->GetCamera();
	math::v4 pos = camera->GetPos(1, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	pos.set_y(pos.extract_y() + offset);
	camera->SetPos(pos, new Timer(200.0f, Timer::FUNC_EXPONENT), ui::Widget::ANIM_MOVE, 2);
}

static void OnInputBegin(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	MoveCamera(static_cast<ui::Widget *>(self), -INPUT_CAMERA_OFFSET);
}

static void OnInputEnd(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *textBox = static_cast<ui::Widget *>(self);

	MoveCamera(textBox, INPUT_CAMERA_OFFSET);

	wstring text;
	textBox->GetString(text);
	ui::ButtonBase *button = static_cast<ui::ButtonBase *>(
		textBox->m_parent->FindChild(IDParam(RID_DEVREG_INPUT_BUTTON_REGISTER), 0));
	if (button == NULL)
		return;
	if (text.length() == 0) {
		button->Disable(false);
	} else {
		string number;

		common::Utf16ToUtf8(text, &number);
		g_app->m_pin = sce_paf_strtol(number.c_str(), NULL, 10);
		button->Enable(false);
	}
}

static void OnInputEnter(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ui::TextBox *>(self)->EndEdit();
}

static void ShowRegisterError(int error)
{
	IDParam message;
	CommonGuiMessageDialogParam param(error);

	switch (error) {
	case PREMO_ERROR_REGIST_FULL:
		message.m_idhash = RID_MSG_ERROR_REGIST_FULL;
		break;
	case PREMO_ERROR_HTTP_RESPONSE:
	case PREMO_ERROR_NOT_FOUND:
	case PREMO_ERROR_REGIST:
		message.m_idhash = RID_MSG_ERROR_REGIST;
		break;
	default:
		message.m_idhash = 0;
		break;
	}
	param.messageId = message.m_idhash;

	int dialogId = SceCommonGuiDialog_A6422883(g_app->m_plugin, &param,
						   new RegisterErrorHandler(), NULL);
	if (dialogId >= 0) {
		math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
		SceCommonGuiDialog_206623FF(dialogId, color, color);
	}
}

static void OnRegisterFinished(void *arg)
{
	int result = reinterpret_cast<int>(arg);

	if (result == 0) {
		g_app->ClosePages();
		g_app->PushPage(IDParam(RID_DEVREG_REGISTERED_PAGE),
				PageWizard::TRANSITION_TURN_FORWARD);
	} else if (result == PREMO_ERROR_ABORTED) {
		g_app->PopPage(PageWizard::TRANSITION_TURN_BACKWARD);
	} else {
		if (s_busyIndicator != NULL)
			s_busyIndicator->Stop();
		ShowRegisterError(result);
	}
	s_busyIndicator = NULL;
}

/* called on the registration's thread */
static void OnRegistered(int result, const PrecliRecord *record, const uint8_t *mac)
{
	if (IsShutdownRequested())
		return;

	if (result == 0) {
		RemotePlaySettings *settings = g_app->m_settings;

		settings->AdvanceRevision();
		settings->SetRecord(record, mac, true);
		settings->SetQuality(1);
		settings->SetPadType(1);
		settings->m_connectMode = RemotePlaySettings::CONNECT_DIRECT;
		settings->SetViewSize(0);
		UpdateLiveAreaFrame();
	}
	thread::CallQueue::main_thread_callqueue.Enqueue("", OnRegisterFinished,
							 reinterpret_cast<void *>(result));
}

static void OnRegisteringCancel(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ui::ButtonBase *>(self)->Disable(false);
	g_app->AbortRegister();
}

static void OnRegisteredNext(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (g_app->PushPage(IDParam(RID_READY_PAGE), PageWizard::TRANSITION_TURN_FORWARD))
		static_cast<ui::ButtonBase *>(self)->Disable(false);
}
