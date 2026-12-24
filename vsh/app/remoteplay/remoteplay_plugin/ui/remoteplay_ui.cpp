/* The pages that lead to a session, and the session's own. */
#include <framework.h>
#include <graphics/color.h>
#include <graphics/drawobj/draw_obj.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad.h>
#include <inputdevice/touchscreen.h>
#include <kernel/processmgr.h>
#include <screenshot.h>
#include <vsh/paf/src/avout/sound.h>
#include <net/errno.h>
#include <std/string.h>
#include <widget/core/animlistener.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/shell/popup_list.h>
#include "../precli/SaWindow.h"
#include "../precli/sa.h"
#include "../remoteplay_plugin.h"
#include "remoteplay_app.h"
#include "remoteplay_shader.h"
#include "remoteplay_ui.h"
#include "resource_id.h"

using namespace paf;

#define CONNECT_PAGE_PRIORITY	153

/* Handler::m_event_enable's bit for the rear touch pad */
#define EVENT_ENABLE_TOUCH_REAR	0x40

/* how far the toolbar is below the screen's centre, hidden and shown */
#define TOOLBAR_HIDDEN_X	548.0f
#define TOOLBAR_SHOWN_X		480.0f

/* a stick is at rest within this of its centre */
#define STICK_DEAD_ZONE		37

/* the PS3's pad buttons, PrecliPadData.status and .buttons */
#define PS3_PAD_PS		0x01
#define PS3_PAD_POWER		0x04
#define PS3_PAD1_SELECT		0x01
#define PS3_PAD1_L3		0x02
#define PS3_PAD1_R3		0x04
#define PS3_PAD1_START		0x08
#define PS3_PAD1_UP		0x10
#define PS3_PAD1_RIGHT		0x20
#define PS3_PAD1_DOWN		0x40
#define PS3_PAD1_LEFT		0x80
#define PS3_PAD2_L2		0x01
#define PS3_PAD2_R2		0x02
#define PS3_PAD2_L1		0x04
#define PS3_PAD2_R1		0x08
#define PS3_PAD2_TRIANGLE	0x10
#define PS3_PAD2_CIRCLE		0x20
#define PS3_PAD2_CROSS		0x40
#define PS3_PAD2_SQUARE		0x80

extern "C" int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);

/* what the settings closed over the session leave to be shown (0 or an error), or below */
enum {
	SESSION_RESULT_NONE = 1,
	SESSION_RESULT_HELD = 2
};

static int s_sessionResult = SESSION_RESULT_NONE;
/* a page is on its way */
static bool s_busy;
/* how the session is connected (PRECLI_CONNECT_*) */
static char s_connectType;
/* the PS3 takes touches */
static char s_touchEnabled;
static ui::Plane *s_screen;
static ui::BusyIndicator *s_busyIndicator;
static bool s_sessionEnded;
/* the screen's size has to change to this */
static bool s_sizeChanged;
static int s_screenWidth;
static int s_screenHeight;
/* the PS3 runs a game of 4:3 */
static char s_standardAspect;
static char s_toolbarShown;

static uint16_t s_leftX = inputdevice::pad::Data::STICK_CENTER;
static uint16_t s_leftY = inputdevice::pad::Data::STICK_CENTER;
static uint16_t s_rightX = inputdevice::pad::Data::STICK_CENTER;
static uint16_t s_rightY = inputdevice::pad::Data::STICK_CENTER;

/* the shader the screen gets with its next frame (1: none of its own, 2: the filter) */
static int s_shaderRequest;
/* the toolbar's buttons, for the next report */
static uint8_t s_toolbarStatus;
static uint8_t s_touchButtons1;
static uint8_t s_touchButtons2;

static void ReturnToReady();

/* sends the PS3 the buttons, the sticks and the touches */
class SessionPadListener : public inputdevice::InputGestureListener {
public:
	SessionPadListener()
	{
		if (IsEnterCross()) {
			m_circle = inputdevice::pad::Data::PAD_ESCAPE;
			m_cross = inputdevice::pad::Data::PAD_ENTER;
		} else {
			m_circle = inputdevice::pad::Data::PAD_ENTER;
			m_cross = inputdevice::pad::Data::PAD_ESCAPE;
		}
	}

	virtual ~SessionPadListener()
	{
	}

	virtual void OnUpdate(const inputdevice::Data *data);

private:
	static bool IsEnterCross();

	/* the buttons that enter and cancel, by what they are on the PS3 */
	uint32_t m_circle;
	uint32_t m_cross;
};

static common::SharedPtr<inputdevice::InputListener> s_padListener;

/* after an error: back to the ready page, or on to the system's update */
class ErrorHandler : public CommonGuiDialogHandler {
public:
	ErrorHandler(int error) : m_error(error)
	{
	}

	virtual ~ErrorHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_error == PREMO_ERROR_UPDATE_REQUIRED) {
			if (button == 4)
				sceAppMgrLaunchAppByName(0x70000, "NPXS10015", "updater");
			SceCommonGuiDialog_BC311DC0(value);
		}
		ReturnToReady();
	}

private:
	int m_error;
};

/* after a hint about the buttons */
class HintHandler : public CommonGuiDialogHandler {
public:
	enum {
		HINT_PS_BUTTON,
		HINT_FIRST
	};

	HintHandler(int hint) : m_hint(hint)
	{
	}

	virtual ~HintHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button);

private:
	int m_hint;
};

/* the session's video */
class ScreenPlane : public ui::Plane {
public:
	ScreenPlane(ui::Widget *parent, ui::Widget *toolbar) : Plane(parent, NULL), m_toolbar(toolbar)
	{
	}

	virtual ~ScreenPlane()
	{
	}

	virtual int32_t HandleTouchEvent(ui::Event *e)
	{
		Handler::HandleTouchEvent(e);
		return 0;
	}

	virtual int32_t OnDraw(graph::DrawInfo &info);

private:
	ui::Widget *m_toolbar;
};

void OnFirstPageReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	g_app->m_readyShown = true;
	static_cast<ui::Widget *>(self)->Show(new Timer(200.0f, Timer::FUNC_SLOWDOWN), NULL, 0.0f);
	PageWizard::GetCurrentInstance()->GetBackgroundScene()->Show(
		new Timer(200.0f, Timer::FUNC_SLOWDOWN), NULL, 0.0f);
}

static void OnConnectButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnOptionPress(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnOptionDecide(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnReadyPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	s_busy = false;
	if (!g_app->m_readyShown) {
		page->Hide(0xff, NULL, NULL, 0.0f);
		page->AddEventCallback(EVENT_PAGE_READY, OnFirstPageReady, NULL);
	}

	SetButtonCallback(page, IDParam(RID_READY_BUTTON_DIRECT), OnConnectButton,
			  reinterpret_cast<void *>(RemotePlaySettings::CONNECT_DIRECT));
	ui::Widget *button =
		SetButtonCallback(page, IDParam(RID_READY_BUTTON_AP), OnConnectButton,
				  reinterpret_cast<void *>(RemotePlaySettings::CONNECT_INTERNET));
	if (button != NULL)
		button->GetDrawObj(0)->SetColor(math::v4(0.44f, 0.78f, 0.94f, 1.0f));

	button = page->FindChild(IDParam(RID_READY_BUTTON_OPTION), 0);
	if (button != NULL) {
		button->AddEventCallback(ui::ButtonBase::CB_BTN_PRESS, OnOptionPress, NULL);
		button->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, OnOptionDecide, NULL);
	}
}

static void OnConfirmTextLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnConfirmButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnOmitTextLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnConfirmPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);
	if (page == NULL)
		return;

	ui::Widget *text = page->FindChild(IDParam(RID_CONFIRM_TEXT), 0);
	if (text == NULL)
		return;

	int8_t connectMode = g_app->m_settings->m_connectMode;
	ui::Widget *view = page->FindChild(IDParam(RID_CONFIRM_SCROLL_VIEW), 0);
	view->Hide(0xff, NULL, NULL, 0.0f);

	Plugin *plugin = g_app->m_plugin;
	uint32_t message = RID_MSG_REMOTEPLAY_PREPARATION_INTERNET;
	if (connectMode == RemotePlaySettings::CONNECT_DIRECT)
		message = RID_MSG_REMOTEPLAY_PREPARATION_PRIVATE;
	text->SetString(wstring(plugin->GetString(IDParam(message))));
	text->AddEventCallback(EVENT_LAYOUT_DONE, OnConfirmTextLayout, view);

	SetButtonCallback(page, IDParam(RID_CONFIRM_BUTTON), OnConfirmButton, page);

	ui::Widget *omitText = page->FindChild(IDParam(RID_CONFIRM_TEXT_OMIT), 0);
	ui::Widget *omitCheck = page->FindChild(IDParam(RID_CONFIRM_CHECK_OMIT), 0);
	if (omitText != NULL && omitCheck != NULL) {
		omitCheck->Hide(0xff, NULL, NULL, 0.0f);
		omitText->AddEventCallback(EVENT_LAYOUT_DONE, OnOmitTextLayout, omitCheck);
	}
}

/* takes what the PS3 chose for the session: the nickname, and the screen's size */
static void UpdateSession(char toggleSize, char updateNickname, char limitSize)
{
	unsigned int width = 0;
	unsigned int height;
	const char *nickname;
	unsigned int screenWidth = 960;
	unsigned int screenHeight = 544;

	g_app->GetClientInfo(&width, &height, &nickname, NULL);

	if (updateNickname &&
	    sce_paf_strcmp(nickname, g_app->m_settings->m_record.ps3Nickname) != 0) {
		g_app->m_settings->AdvanceRevision();
		g_app->m_settings->SetNickname(nickname);
		g_app->UpdateLiveArea();
	}

	if (height >= 480 && !limitSize) {
		int8_t viewSize = g_app->m_settings->GetViewSize();

		if (toggleSize) {
			viewSize ^= 1;
			g_app->m_settings->SetViewSize(viewSize);
		}
		if (viewSize == 1) {
			screenWidth = width;
			screenHeight = height;
		}
	}
	if (s_standardAspect)
		screenWidth = 4 * screenHeight / 3;

	s_screenWidth = screenWidth;
	s_screenHeight = screenHeight;
	s_sizeChanged = true;
}

static void ShowError(int error)
{
	Plugin *plugin = g_app->m_plugin;
	IDParam message;
	int dialogId;

	if (error == PREMO_ERROR_UPDATE_REQUIRED) {
		wstring heading;
		wstring text(plugin->GetString(IDParam(RID_MSG_SYSTEM_SYSTEM_SOFTWARE_UPDATE_REQUIRED)));

		dialogId = SceCommonGuiDialog_FA31832E(plugin, heading, text,
						       &SceCommonGuiDialog_22B17F2B,
						       new ErrorHandler(error));
		if (dialogId >= 0) {
			ui::Widget *button = SceCommonGuiDialog_8947FC23(dialogId, 12);
			if (button != NULL)
				button->SetString(wstring(plugin->GetString(
					IDParam(RID_MSG_UPDATE_SYSTEM_SOFTWARE))));
			button = SceCommonGuiDialog_8947FC23(dialogId, 13);
			if (button != NULL)
				button->SetString(
					wstring(plugin->GetString(IDParam(RID_MSG_CANCEL_VB))));
		}
	} else {
		CommonGuiMessageDialogParam param(error);

		switch (error) {
		case 0:
		case PREMO_ERROR_TERMINATED:
			message.m_idhash = RID_MSG_ERROR_REMOTEPLAY_TERMINATED_PS3;
			param.defaultButton = 0;
			break;
		case PREMO_ERROR_STREAM_CONNECT:
			message.m_idhash = RID_MSG_ERROR_PS3_CONNECT_TIMEOUT;
			break;
		case PREMO_ERROR_PS3_IN_USE:
			message.m_idhash = RID_MSG_ERROR_CONNECTION_PS3_ANOTHER_DEVICE;
			break;
		case PREMO_ERROR_VERSION:
			message.m_idhash = RID_MSG_ERROR_UPDATE_PS3;
			break;
		case PREMO_ERROR_NOT_FOUND:
			message.m_idhash = RID_MSG_ERROR_CONNECTION_PS3_REMOTEPLAY;
			break;
		case PREMO_ERROR_NP_NO_DATA:
		case PREMO_ERROR_NOT_FOUND_INTERNET:
			message.m_idhash = RID_MSG_ERROR_CONNECTION_PS3_SIGNIN_REMOTEPLAY;
			break;
		case PREMO_ERROR_PS3_SIGNIN:
			message.m_idhash = RID_MSG_ERROR_CONNECTION_PS3_SIGNIN;
			break;
		case PREMO_ERROR_NET_CONNECTION:
			message.m_idhash = RID_MSG_ERROR_NETWORK_CONNECTION;
			break;
		case SCE_NET_ERROR_EDISABLEDIF:
			message.m_idhash = RID_MSG_WIFI_CONNECTION_REQUIRED_APPLICATION;
			break;
		case PREMO_ERROR_NOT_REGISTERED:
			message.m_idhash = RID_MSG_ERROR_PS3_NO_REGISTRATION;
			break;
		case PREMO_ERROR_NP_SERVER:
			message.m_idhash = RID_MSG_ERROR_CONNECT_SERVER;
			break;
		default:
			message.m_idhash = 0;
			break;
		}
		param.messageId = message.m_idhash;
		dialogId = SceCommonGuiDialog_A6422883(plugin, &param, new ErrorHandler(error), NULL);
	}

	if (dialogId >= 0) {
		math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
		SceCommonGuiDialog_206623FF(dialogId, color, color);
	}
	s_sessionEnded = true;
}

static void OnSignalLoop(Timer *t, ui::AnimListener *listener, void *tick_context,
			 void *user_context, void *extra_context);
static void OnConnectingDelete(ui::Widget *widget, void *data);
static void OnConnectingCancel(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnClientEvent(int event, int value, void *arg);

void OnConnectingPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	/* the signal goes from this system to the PS3, again and again */
	ui::Widget *signal = page->FindChild(IDParam(RID_CONNECTING_PLANE_SIGNAL), 0);
	if (signal != NULL) {
		math::v4 pos = signal->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		pos.set_x(-150.0f);
		signal->SetPos(pos);
		pos.set_x(170.0f);
		signal->SetPos(pos, new Timer(800.0f, Timer::FUNC_SWING),
			       ui::Widget::ANIM_MOVE | ui::Widget::ANIM_OPTION_LOOP, 0, 0.0f,
			       OnSignalLoop);
	}

	if (s_padListener.get() == NULL) {
		s_padListener = common::SharedPtr<inputdevice::InputListener>(
			new SessionPadListener());
		s_padListener->m_type = inputdevice::DEVICE_TYPE_TOUCHSCREEN_BACK;
	}
	page->AddDeleteCB(OnConnectingDelete, NULL);

	SetButtonCallback(page, IDParam(RID_CONNECTING_BUTTON_CANCEL), OnConnectingCancel, NULL);

	int ret = g_app->StartClient(OnClientEvent, page);
	if (ret < 0)
		ShowError(ret);
}

/* moves the toolbar off the screen; the pad's reports go on */
static void HideToolbar(ui::Widget *toolbar, bool animate)
{
	g_app->UnlockPad();

	math::v4 pos(TOOLBAR_HIDDEN_X, 0.0f, 0.0f, 0.0f);
	if (animate)
		toolbar->SetPos(pos, new Timer(75.0f, Timer::FUNC_SLOWDOWN));
	else
		toolbar->SetPos(pos);
	s_toolbarShown = false;
}

static inline __attribute__((always_inline)) void ShowHint(uint32_t message, int hint)
{
	CommonGuiLayoutDialogParam param;

	param.text = g_app->m_plugin->GetString(IDParam(message));
	param.handler = new HintHandler(hint);
	SceCommonGuiDialog_CCFCD9A6(&param);
}

static inline void EnableSound(bool enable)
{
	sound::Output *output = Framework::Instance()->GetSoundInstance();

	if (output != NULL)
		output->EnableSound(enable);
}

static void OnConnectDelete(ui::Widget *widget, void *data);
static void OnScreenTap(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnScreenDoubleTap(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnConfigButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnPsButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnPowerButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnConnectPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	g_app->HideInfobar();
	page->AddDeleteCB(OnConnectDelete, NULL);
	inputdevice::AddInputListener(s_padListener);
	s_busyIndicator = static_cast<ui::BusyIndicator *>(
		page->FindChild(IDParam(RID_CONNECT_BUSYINDICATOR), 0));

	ui::Widget *toolbar = page->FindChild(IDParam(RID_CONNECT_PLANE_TOOLBAR), 0);
	if (toolbar == NULL)
		return;
	HideToolbar(toolbar, false);

	ScreenPlane *screen = new ScreenPlane(page, toolbar);
	if (screen == NULL)
		return;
	s_screen = screen;
	s_sessionEnded = false;
	screen->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	screen->m_event_enable |= EVENT_ENABLE_TOUCH_REAR;
	screen->SetGestureMask(3, true);
	screen->AddEventCallback(EVENT_TAP, OnScreenTap, toolbar);
	screen->AddEventCallback(EVENT_DOUBLE_TAP, OnScreenDoubleTap, NULL);
	screen->Show(0xff, NULL, NULL, 0.0f);
	screen->SetParent(screen->m_parent, NULL, 5);
	SaWindowSetWidget(screen);

	SetButtonCallback(toolbar, IDParam(RID_CONNECT_BUTTON_CONFIG), OnConfigButton, NULL);
	if (s_connectType == PRECLI_CONNECT_INTERNET) {
		DisableButton(toolbar, IDParam(RID_CONNECT_BUTTON_PS));
		DisableButton(toolbar, IDParam(RID_CONNECT_BUTTON_POWER));
	} else {
		SetButtonCallback(toolbar, IDParam(RID_CONNECT_BUTTON_PS), OnPsButton, NULL);
		SetButtonCallback(toolbar, IDParam(RID_CONNECT_BUTTON_POWER), OnPowerButton, NULL);
	}

	if (!g_app->m_settings->GetFirstHint()) {
		g_app->m_settings->SetFirstHint(1);
		ShowHint(RID_MSG_USE_BUTTONS, HintHandler::HINT_FIRST);
	} else {
		EnableSound(false);
	}
}

/* the libraries are there: on to the next page */
static void OnConnectReady(void *arg)
{
	uint32_t pageId = RID_CONFIRM_PAGE;

	if (g_app->m_settings->GetOmit())
		pageId = RID_CONNECTING_PAGE;
	if (g_app->PushPage(IDParam(pageId), PageWizard::TRANSITION_TURN_FORWARD)) {
		s_busy = true;
		static_cast<ui::ButtonBase *>(arg)->Disable(false);
	}
}

static void OnConnectButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (!s_busy) {
		g_app->m_settings->m_connectMode = reinterpret_cast<int>(userdata);
		g_app->m_moduleLoadThread->WaitAsync(ModuleLoadThread::MODULE_SETTINGS,
						     OnConnectReady, self);
	}
}

static void OnOptionSettingsClosed(void *arg)
{
	ui::Scene *page = g_app->m_plugin->PageRoot(IDParam(RID_READY_PAGE));

	if (page != NULL) {
		ui::Widget *button = page->FindChild(IDParam(RID_READY_BUTTON_OPTION), 0);
		if (button != NULL)
			static_cast<ui::ButtonBase *>(button)->Enable(false);
	}
	s_busy = false;
}

static void OnOptionSelect(int index, const ShellPopupListItem *item, void *userContext)
{
	if (!s_busy) {
		s_busy = true;
		g_app->SetSettingsCallback(OnOptionSettingsClosed, NULL);
		if (OpenSettings() == 0)
			static_cast<ui::ButtonBase *>(userContext)->Disable(false);
	}
}

static void OnOptionPress(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	shellPopupListClose(0);
}

static void OnOptionDecide(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *button = static_cast<ui::Widget *>(self);
	ShellPopupListParam param(3, NULL);

	param.plugin = g_app->m_plugin;
	param.selected = 1;
	param.texts.resize(1, wstring());
	param.texts[0] = g_app->m_plugin->GetString(IDParam(RID_MSG_SETTINGS));
	param.anchor = button;
	param.anchorOffset[0] = button->GetSize(0)->extract_x() * 0.5f;
	param.SetSelectCallback(OnOptionSelect, button);
	shellPopupListOpen(&param, 0, 0);
}

static void OnConfirmButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::CheckBox *omit = static_cast<ui::CheckBox *>(
		static_cast<ui::Widget *>(userdata)->FindChild(IDParam(RID_CONFIRM_CHECK_OMIT), 0));

	if (omit != NULL && omit->IsChecked())
		g_app->m_settings->SetOmit(1);
	if (g_app->PushPage(IDParam(RID_CONNECTING_PAGE), PageWizard::TRANSITION_TURN_FORWARD))
		static_cast<ui::ButtonBase *>(self)->Disable(false);
}

static void OnOmitTextLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ui::Widget *>(userdata)->Show(0xff, NULL, NULL, 0.0f);
}

/* a text longer than its view starts at its top */
static void OnConfirmTextLayout(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *text = static_cast<ui::Widget *>(self);
	ui::ScrollViewBase *view = static_cast<ui::ScrollViewBase *>(userdata);

	if (text == NULL || view == NULL)
		return;

	float textHeight = text->GetSize(0)->extract_y();
	float viewHeight = view->GetSize(0)->extract_y();
	if (viewHeight < textHeight)
		view->SetViewFocus(math::v2(0.0f, (textHeight - viewHeight) * 0.5f), NULL, true,
				   true);
	view->Show(0xff, NULL, NULL, 0.0f);
}

static void OnConnectingDelete(ui::Widget *widget, void *data)
{
	g_app->AbortClient();
	g_app->JoinClient();
}

static void OnConnectDelete(ui::Widget *widget, void *data)
{
	SaWindowSetWidget(NULL);
	g_app->SetSettingsCallback(NULL, NULL);
	inputdevice::DelInputListener(s_padListener);
	g_app->AbortClient();
	g_app->JoinClient();
}

static void ReturnToReady()
{
	Plugin *plugin = g_app->m_plugin;

	s_screen = NULL;
	s_busyIndicator = NULL;
	if (plugin->PageRoot(IDParam(RID_CONNECT_PAGE)) != NULL) {
		plugin->PageClose(IDParam(RID_CONNECT_PAGE), Plugin::PageCloseParam());
		g_app->OpenWizard(IDParam(RID_READY_PAGE), PageWizard::TRANSITION_INSTANT);
	} else {
		g_app->ClosePages();
		g_app->PushPage(IDParam(RID_READY_PAGE), PageWizard::TRANSITION_TURN_FORWARD);
	}
	g_app->ShowInfobar();
	sceScreenShotEnable();
}

static inline void StartScreen()
{
	bool internet = false;

	s_touchEnabled = 0;
	if (s_connectType == PRECLI_CONNECT_INTERNET) {
		unsigned int width;
		unsigned int height;
		uint8_t touchEnabled;

		g_app->GetClientInfo(&width, &height, NULL, &touchEnabled);
		if (touchEnabled)
			s_touchEnabled = 1;
		internet = true;
	}
	UpdateSession(false, true, internet);
	SaWindowFlip(1);
	g_app->SetQuality(g_app->m_settings->GetQuality());
}

/* the session has started: the connecting page makes way for the session's */
static void OnClientConnected(void *arg)
{
	ui::Widget *page = static_cast<ui::Widget *>(arg);

	sceScreenShotDisable();
	page->RemoveDeleteCB(OnConnectingDelete, NULL);
	g_app->CloseWizard();

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = CONNECT_PAGE_PRIORITY;
	g_app->m_plugin->PageOpen(IDParam(RID_CONNECT_PAGE), openParam);
	StartScreen();
}

static inline void EndReconnect()
{
	if (s_busyIndicator != NULL)
		s_busyIndicator->Stop();
	if (s_screen != NULL)
		s_screen->SetMetaAlpha(1.0f);
}

static void OnClientFinished(void *arg)
{
	int error = reinterpret_cast<int>(arg);

	EndReconnect();
	if (error == PREMO_ERROR_ABORTED) {
		ReturnToReady();
	} else {
		/* while the settings are open, the error waits for them to close */
		if (s_sessionResult == SESSION_RESULT_HELD)
			s_sessionResult = error;
		else
			ShowError(error);
		EnableSound(true);
	}
}

static void OnClientReconnecting(void *arg)
{
	if (s_busyIndicator != NULL)
		s_busyIndicator->Start();
	if (s_screen != NULL)
		s_screen->SetMetaAlpha(0.0f);
}

static void OnClientReconnected(void *arg)
{
	EndReconnect();
	StartScreen();
}

/* called on the session's thread */
static void OnClientEvent(int event, int value, void *arg)
{
	if (IsShutdownRequested())
		return;

	switch (event) {
	case PRECLI_EVENT_CONNECTED:
		s_connectType = value;
		s_standardAspect = false;
		thread::CallQueue::main_thread_callqueue.Enqueue("", OnClientConnected, arg);
		break;
	case PRECLI_EVENT_EXEC_MODE:
		if (s_standardAspect != static_cast<char>(value)) {
			s_standardAspect = value;
			UpdateSession(false, false, false);
		}
		break;
	case PRECLI_EVENT_FINISHED:
		value = PREMO_ERROR_TERMINATED;
	case PRECLI_EVENT_NONE:
		thread::CallQueue::main_thread_callqueue.Enqueue("", OnClientFinished,
								 reinterpret_cast<void *>(value));
		break;
	case PRECLI_EVENT_RECONNECT:
		thread::CallQueue::main_thread_callqueue.Enqueue("", OnClientReconnecting,
								 reinterpret_cast<void *>(value));
		s_standardAspect = false;
		break;
	case PRECLI_EVENT_RETRY:
		s_connectType = value;
		thread::CallQueue::main_thread_callqueue.Enqueue("", OnClientReconnected,
								 reinterpret_cast<void *>(value));
		break;
	}
}

static void OnConnectingCancel(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ui::ButtonBase *>(self)->Disable(false);
	g_app->AbortClient();
}

static void OnSignalLoop(Timer *t, ui::AnimListener *listener, void *tick_context,
			 void *user_context, void *extra_context)
{
	math::v4 pos = listener->m_widget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	pos.set_x(-150.0f);
	ui::AnimListener::PropPosSet(listener, pos);
}

static void OnConfigClosed(void *arg)
{
	if (s_sessionResult <= 0)
		ShowError(s_sessionResult);
	s_sessionResult = SESSION_RESULT_NONE;
}

static void OnConfigButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	HideToolbar(static_cast<ui::Widget *>(self)->m_parent, false);
	s_sessionResult = SESSION_RESULT_HELD;
	g_app->SetSettingsCallback(OnConfigClosed, NULL);
	OpenSettings();
}

static void OnPsButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (g_app->m_settings->GetPsHint()) {
		s_toolbarStatus |= PS3_PAD_PS;
	} else {
		g_app->m_settings->SetPsHint(1);
		EnableSound(true);
		ShowHint(RID_MSG_PS_BUTTON_HINT, HintHandler::HINT_PS_BUTTON);
	}
	HideToolbar(static_cast<ui::Widget *>(self)->m_parent, false);
}

static void OnPowerButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	s_toolbarStatus |= PS3_PAD_POWER;
	HideToolbar(static_cast<ui::Widget *>(self)->m_parent, false);
}

static void OnScreenTap(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *toolbar = static_cast<ui::Widget *>(userdata);

	/* over the Internet the PS3 takes the touches */
	if (s_connectType == PRECLI_CONNECT_INTERNET)
		return;

	s_toolbarShown ^= 1;
	if (s_toolbarShown) {
		g_app->LockPad();
		toolbar->SetPos(math::v4(TOOLBAR_SHOWN_X, 0.0f, 0.0f, 0.0f),
				new Timer(75.0f, Timer::FUNC_SLOWDOWN));
		s_toolbarShown = true;
	} else {
		HideToolbar(toolbar, true);
	}
}

static void OnScreenDoubleTap(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (!s_toolbarShown && s_connectType != PRECLI_CONNECT_INTERNET)
		UpdateSession(true, false, false);
}

bool SessionPadListener::IsEnterCross()
{
	return ScePafMisc_9CB5D72E() != 0;
}

static inline uint16_t TrimStick(uint16_t value)
{
	const int center = inputdevice::pad::Data::STICK_CENTER;

	if (value - center < STICK_DEAD_ZONE && center - value < STICK_DEAD_ZONE)
		value = center;
	return value;
}

static inline bool IsTouchChanged(const inputdevice::touchscreen::Data *touch,
				  const inputdevice::touchscreen::Data *previous)
{
	int32_t changed = 0;

	for (int i = 0; i < 6; i++)
		changed |= (touch[i].state ^ previous[i].state) | (touch[i].x ^ previous[i].x) |
			   (touch[i].y ^ previous[i].y);
	return changed != 0;
}

void SessionPadListener::OnUpdate(const inputdevice::Data *data)
{
	const inputdevice::pad::Data *pad = data->m_pad_data;
	const inputdevice::touchscreen::Data *touch = data->m_touch_data;
	const inputdevice::touchscreen::Data *previousTouch = data->m_touch_data_pre;
	uint32_t buttons = pad->buttons;
	uint32_t previousButtons = data->m_pad_data_pre->buttons;

	uint16_t leftX = TrimStick(pad->lx);
	uint16_t leftY = TrimStick(pad->ly);
	uint16_t rightX = TrimStick(pad->rx);
	uint16_t rightY = TrimStick(pad->ry);
	uint16_t stickChanged = (rightY - s_rightY) | (rightX - s_rightX) | (leftX - s_leftX) |
				(leftY - s_leftY);
	s_rightX = rightX;
	s_leftX = leftX;
	s_leftY = leftY;
	s_rightY = rightY;

	int8_t padType = g_app->m_settings->GetPadType();
	uint8_t touchButtons1 = 0;
	uint8_t touchButtons2 = 0;
	bool touchChanged = false;
	if (padType == 3) {
		const inputdevice::touchscreen::Data *rear = data->m_touch_rear_data;

		for (int i = 0; i < 4; i++, rear++) {
			int32_t x = rear->x;
			int32_t y = rear->y;

			if (x >= 144 && x <= 470 && y >= 54 && y <= 200)
				touchButtons2 |= PS3_PAD2_L2;
			if (x >= 144 && x <= 470 && y >= 300 && y <= 444)
				touchButtons1 |= PS3_PAD1_L3;
			if (x >= 489 && x <= 815 && y >= 54 && y <= 200)
				touchButtons2 |= PS3_PAD2_R2;
			if (x >= 489 && x <= 815 && y >= 300 && y <= 444)
				touchButtons1 |= PS3_PAD1_R3;
		}
		if (s_touchButtons1 != touchButtons1 || s_touchButtons2 != touchButtons2)
			touchChanged = true;
		s_touchButtons1 = touchButtons1;
		s_touchButtons2 = touchButtons2;
	}

	/* with type 2, SELECT alone is half of a combination: nothing to tell yet */
	bool buttonsChanged =
		buttons != previousButtons &&
		((buttons ^ previousButtons) != inputdevice::pad::Data::PAD_SELECT || padType != 2);
	if (!buttonsChanged && stickChanged == 0 && s_toolbarStatus == 0 && !touchChanged &&
	    !(s_touchEnabled && IsTouchChanged(touch, previousTouch)))
		return;

	/* nothing pressed, the sticks in the middle */
	PrecliPadData report = {
		0, 0, { 0, 0x74 }, { { 0, 0 }, { 0, 0 } },
		{ { 0, 0x80 }, { 0, 0x80 }, { 0, 0x80 }, { 0, 0x80 } }
	};
	uint8_t buttons1 = report.buttons[0].low;
	uint8_t buttons2 = report.buttons[1].low;
	RemotePlayApp *app = g_app;

	if (s_toolbarStatus != 0) {
		report.status |= s_toolbarStatus;
		s_toolbarStatus = 0;
	}
	if (buttons & inputdevice::pad::Data::PAD_UP)
		buttons1 |= PS3_PAD1_UP;
	if (buttons & inputdevice::pad::Data::PAD_DOWN)
		buttons1 |= PS3_PAD1_DOWN;
	if (buttons & m_circle)
		buttons2 |= PS3_PAD2_CIRCLE;
	if (buttons & m_cross)
		buttons2 |= PS3_PAD2_CROSS;
	if (buttons & inputdevice::pad::Data::PAD_MENU)
		buttons2 |= PS3_PAD2_TRIANGLE;
	if (buttons & inputdevice::pad::Data::PAD_DISPLAY)
		buttons2 |= PS3_PAD2_SQUARE;

	if (padType == 2) {
		/* SELECT held down gives the others their second meaning */
		if (buttons & inputdevice::pad::Data::PAD_SELECT) {
			if (buttons & inputdevice::pad::Data::PAD_START)
				buttons1 |= PS3_PAD1_SELECT;
			if (buttons & inputdevice::pad::Data::PAD_LEFT)
				buttons1 |= PS3_PAD1_L3;
			if (buttons & inputdevice::pad::Data::PAD_RIGHT)
				buttons1 |= PS3_PAD1_R3;
			buttons1 |= touchButtons1;
			if (buttons & inputdevice::pad::Data::PAD_L)
				buttons2 |= PS3_PAD2_L2;
			if (buttons & inputdevice::pad::Data::PAD_R)
				buttons2 |= PS3_PAD2_R2;
		} else {
			if (buttons & inputdevice::pad::Data::PAD_START)
				buttons1 |= PS3_PAD1_START;
			if (buttons & inputdevice::pad::Data::PAD_LEFT)
				buttons1 |= PS3_PAD1_LEFT;
			if (buttons & inputdevice::pad::Data::PAD_RIGHT)
				buttons1 |= PS3_PAD1_RIGHT;
			buttons1 |= touchButtons1;
			if (buttons & inputdevice::pad::Data::PAD_L)
				buttons2 |= PS3_PAD2_L1;
			if (buttons & inputdevice::pad::Data::PAD_R)
				buttons2 |= PS3_PAD2_R1;
		}
	} else {
		if (buttons & inputdevice::pad::Data::PAD_SELECT)
			buttons1 |= PS3_PAD1_SELECT;
		if (buttons & inputdevice::pad::Data::PAD_START)
			buttons1 |= PS3_PAD1_START;
		if (buttons & inputdevice::pad::Data::PAD_LEFT)
			buttons1 |= PS3_PAD1_LEFT;
		if (buttons & inputdevice::pad::Data::PAD_RIGHT)
			buttons1 |= PS3_PAD1_RIGHT;
		buttons1 |= touchButtons1;
		if (buttons & inputdevice::pad::Data::PAD_L)
			buttons2 |= PS3_PAD2_L1;
		if (buttons & inputdevice::pad::Data::PAD_R)
			buttons2 |= PS3_PAD2_R1;
	}
	report.buttons[0].low = buttons1;
	report.buttons[1].low = buttons2 | touchButtons2;
	report.sticks[0].low = rightX;
	report.sticks[1].low = rightY;
	report.sticks[2].low = leftX;
	report.sticks[3].low = leftY;

	if (s_connectType == PRECLI_CONNECT_INTERNET) {
		for (int i = 0; i < 6; i++) {
			report.touches[i].state = touch[i].state;
			report.touches[i].force = touch[i].force;
			report.touches[i].x[0] = touch[i].x >> 8;
			report.touches[i].x[1] = touch[i].x;
			report.touches[i].y[0] = touch[i].y >> 8;
			report.touches[i].y[1] = touch[i].y;
		}
	}
	app->SendPad(&report);
}

int32_t ScreenPlane::OnDraw(graph::DrawInfo &info)
{
	static int s_filter;

	if (s_sizeChanged) {
		SetSize(math::v4(s_screenWidth, s_screenHeight, 0.0f, 0.0f));
		s_sizeChanged = false;
	}
	if (s_shaderRequest != 0) {
		s_filter = s_shaderRequest == 2 ? 1 : 0;
		graph::DrawObj *obj = GetDrawObj(0);
		if (obj != NULL)
			obj->SetShader(common::SharedPtr<graph::Shader>(
				new ScreenShader(s_filter)));
		s_shaderRequest = 0;
	}

	int32_t ret = Widget::OnDraw(info);
	SaWindowCountDrawn();
	if (!s_sessionEnded)
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	return ret;
}

void HintHandler::operator()(SceInt32 value, SceInt32 button)
{
	if (m_hint == HINT_PS_BUTTON)
		s_toolbarStatus |= PS3_PAD_PS;
	SceCommonGuiDialog_BC311DC0(value);
	EnableSound(false);
}
