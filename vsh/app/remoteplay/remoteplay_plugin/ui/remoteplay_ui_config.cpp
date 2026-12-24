/* The settings over the application's pages: the button assignment and the reset. */
#include <common/char_encoding.h>
#include <framework.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/touchscreen.h>
#include <job/job.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <widget/w_button_base.h>
#include <widget/w_radio_button.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "remoteplay_app.h"
#include "remoteplay_ui.h"
#include "resource_id.h"

using namespace paf;

#define SETTINGS_PLUGIN		"app_settings_plugin"

class Element;

/* what the settings call the application back with */
struct SettingsCallbacks {
	void (*onStartPageTransition)(const char *pageId, SceInt32 type, ui::Scene *page);
	void (*onPageActivate)(const char *pageId, SceInt32 type, ui::Scene *page);
	void (*onPageDeactivate)(const char *pageId, SceInt32 type, ui::Scene *page);
	SceInt32 (*onCheckVisible)(const char *elementId, bool *visible);
	SceInt32 (*onPreCreate)(const char *elementId, Element *element);
	SceInt32 (*onPostCreate)(const char *elementId, ui::Widget *widget);
	SceInt32 (*onPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	SceInt32 (*onPress2)(const char *elementId, const char *newValue, ui::Widget *widget);
	void (*onTerm)(SceInt32 result);
	const wchar_t *(*onGetString)(const char *elementId);
	intrusive_ptr<graph::Surface> (*onGetSurface)(const char *key);
};

/* the interface app_settings_plugin gives (its interface 1), as far as it is used here */
struct SettingsInterface {
	int (*show)(const SettingsCallbacks *callbacks);
	int (*reserved[16])();
	int (*closeAllPages)();
};

static void OnSettingsStart(const char *pageId, SceInt32 type, ui::Scene *page);
static void OnSettingsActivate(const char *pageId, SceInt32 type, ui::Scene *page);
static void OnSettingsDeactivate(const char *pageId, SceInt32 type, ui::Scene *page);
static SceInt32 OnSettingsCheckVisible(const char *elementId, bool *visible);
static SceInt32 OnSettingsPreCreate(const char *elementId, Element *element);
static SceInt32 OnSettingsPostCreate(const char *elementId, ui::Widget *widget);
static SceInt32 OnSettingsPress(const char *elementId, const char *newValue, ui::Widget *widget);
static SceInt32 OnSettingsPress2(const char *elementId, const char *newValue, ui::Widget *widget);
static void OnSettingsTerm(SceInt32 result);
static const wchar_t *OnSettingsGetString(const char *elementId);
static intrusive_ptr<graph::Surface> OnSettingsGetSurface(const char *key);

static SettingsInterface *s_settingsInterface;
static SettingsCallbacks s_settingsCallbacks = {
	OnSettingsStart, OnSettingsActivate, OnSettingsDeactivate, OnSettingsCheckVisible,
	OnSettingsPreCreate, OnSettingsPostCreate, OnSettingsPress, OnSettingsPress2,
	OnSettingsTerm, OnSettingsGetString, OnSettingsGetSurface
};
/* the reset has been done; the page's button closes it */
static bool s_restored;
/* the button assignment uses the rear touch pad */
static bool s_touchAssigned;

/* shows which of the rear touch pad's quarters is touched */
class PadTouchListener : public inputdevice::InputGestureListener {
public:
	PadTouchListener(ui::Widget *planeL2, ui::Widget *planeL3, ui::Widget *planeR2, ui::Widget *planeR3)
		: m_l2On(false), m_l3On(false), m_r2On(false), m_r3On(false), m_l2(planeL2), m_l3(planeL3),
		  m_r2(planeR2), m_r3(planeR3)
	{
	}

	virtual ~PadTouchListener()
	{
	}

	virtual void OnUpdate(const inputdevice::Data *data)
	{
		if (!s_touchAssigned)
			return;

		bool planeL2 = false;
		bool planeL3 = false;
		bool planeR2 = false;
		bool planeR3 = false;
		const inputdevice::touchscreen::Data *touch = data->m_touch_rear_data;
		for (int i = 0; i < 4; i++, touch++) {
			int32_t x = touch->x;
			int32_t y = touch->y;

			if (x >= 144 && x <= 470 && y >= 54 && y <= 200)
				planeL2 = true;
			else if (x >= 144 && x <= 470 && y >= 300 && y <= 444)
				planeL3 = true;
			else if (x >= 489 && x <= 815 && y >= 54 && y <= 200)
				planeR2 = true;
			else if (x >= 489 && x <= 815 && y >= 300 && y <= 444)
				planeR3 = true;
		}

		if (m_l2On != planeL2) {
			m_l2On = planeL2;
			SetVisible(m_l2, planeL2);
		}
		if (m_l3On != planeL3) {
			m_l3On = planeL3;
			SetVisible(m_l3, planeL3);
		}
		if (m_r2On != planeR2) {
			m_r2On = planeR2;
			SetVisible(m_r2, planeR2);
		}
		if (m_r3On != planeR3) {
			m_r3On = planeR3;
			SetVisible(m_r3, planeR3);
		}
	}

private:
	static void SetVisible(ui::Widget *widget, bool visible)
	{
		if (visible)
			widget->Show(0xff, NULL, NULL, 0.0f);
		else
			widget->Hide(0xff, NULL, NULL, 0.0f);
	}

	bool m_l2On;
	bool m_l3On;
	bool m_r2On;
	bool m_r3On;
	ui::Widget *m_l2;
	ui::Widget *m_l3;
	ui::Widget *m_r2;
	ui::Widget *m_r3;
};

static common::SharedPtr<inputdevice::InputListener> s_touchListener;

/* takes the PS3's nickname out of the LiveArea, then lets the dialog close */
class InitLiveAreaJob : public job::JobItem {
public:
	InitLiveAreaJob(int dialogId) : JobItem("RemotePlayJobInitLiveArea", NULL), m_dialogId(dialogId)
	{
	}

	virtual ~InitLiveAreaJob()
	{
	}

	virtual int Run()
	{
		return ClearLiveAreaFrame();
	}

	virtual void Finish(int result)
	{
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	}

private:
	int m_dialogId;
};

void EnableReadyButtons(bool enable)
{
	ui::Scene *page = g_app->m_plugin->PageRoot(IDParam(RID_READY_PAGE));
	if (page == NULL)
		return;

	ui::Widget *button = page->FindChild(IDParam(RID_READY_BUTTON_DIRECT), 0);
	if (button != NULL)
		button->EnableFocusEvent(enable);
	button = page->FindChild(IDParam(RID_READY_BUTTON_AP), 0);
	if (button != NULL)
		button->EnableFocusEvent(enable);
	button = page->FindChild(IDParam(RID_READY_BUTTON_OPTION), 0);
	if (button != NULL)
		button->EnableFocusEvent(enable);
}

static void OnSettingsStart(const char *pageId, SceInt32 type, ui::Scene *page)
{
	g_app->LockPad();
	EnableReadyButtons(false);
}

static void OnSettingsActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
}

static void OnSettingsDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
}

static void ShowSettingsInterface(void *arg);

int OpenSettings()
{
	g_app->m_moduleLoadThread->WaitAsync(ModuleLoadThread::MODULE_SETTINGS,
					     ShowSettingsInterface, NULL);
	return 0;
}

void CloseSettings()
{
	if (s_settingsInterface != NULL)
		s_settingsInterface->closeAllPages();
}

void ShowSettings()
{
	if (s_settingsInterface != NULL) {
		Plugin::Find(SETTINGS_PLUGIN)
			->PageRoot(IDParam("remoteplay_setting"))
			->Show(0xff, NULL, NULL, 0.0f);
		Plugin::Find(SETTINGS_PLUGIN)
			->PageRoot(IDParam("settings_bg"))
			->Show(0xff, NULL, NULL, 0.0f);
	}
}

void HideSettings()
{
	if (s_settingsInterface != NULL) {
		Plugin::Find(SETTINGS_PLUGIN)
			->PageRoot(IDParam("remoteplay_setting"))
			->Hide(0xff, NULL, NULL, 0.0f);
		Plugin::Find(SETTINGS_PLUGIN)
			->PageRoot(IDParam("settings_bg"))
			->Hide(0xff, NULL, NULL, 0.0f);
	}
}

/* 0: the pad as it is; 1: the PS3's other buttons with SELECT held; 2: on the rear touch pad */
static void SetPadType(ui::Widget *page, int padType)
{
	ui::Widget *textNormal = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_TYPE1), 0);
	ui::Widget *textCombined = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_TYPE2), 0);
	ui::Widget *textTouch = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_TYPE3), 0);
	ui::Widget *planeCombined = page->FindChild(IDParam(RID_CONFIG_PAD_PLANE_TYPE2), 0);
	ui::Widget *planeTouch = page->FindChild(IDParam(RID_CONFIG_PAD_PLANE_TYPE3), 0);
	ui::Widget *labelNormal = page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TEXT_TYPE1), 0);
	ui::Widget *labelCombined = page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TEXT_TYPE2), 0);
	ui::Widget *labelTouch = page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TEXT_TYPE3), 0);

	if (textNormal == NULL || textCombined == NULL || planeCombined == NULL ||
	    labelNormal == NULL || labelCombined == NULL || s_touchListener.get() == NULL)
		return;

	if (padType == 0) {
		textNormal->Show(0xff, NULL, NULL, 0.0f);
		textCombined->Hide(0xff, NULL, NULL, 0.0f);
		textTouch->Hide(0xff, NULL, NULL, 0.0f);
		planeCombined->Hide(0xff, NULL, NULL, 0.0f);
		planeTouch->Hide(0xff, NULL, NULL, 0.0f);
		labelNormal->SetColor(math::v4(0.0f, 0.0f, 0.0f, 1.0f));
		labelCombined->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		labelTouch->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		s_touchAssigned = false;
	} else if (padType == 1) {
		textNormal->Hide(0xff, NULL, NULL, 0.0f);
		textCombined->Show(0xff, NULL, NULL, 0.0f);
		textTouch->Hide(0xff, NULL, NULL, 0.0f);
		planeCombined->Show(0xff, NULL, NULL, 0.0f);
		planeTouch->Hide(0xff, NULL, NULL, 0.0f);
		labelNormal->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		labelCombined->SetColor(math::v4(0.0f, 0.0f, 0.0f, 1.0f));
		labelTouch->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		s_touchAssigned = false;
	} else {
		textNormal->Hide(0xff, NULL, NULL, 0.0f);
		textCombined->Hide(0xff, NULL, NULL, 0.0f);
		textTouch->Show(0xff, NULL, NULL, 0.0f);
		planeCombined->Hide(0xff, NULL, NULL, 0.0f);
		planeTouch->Show(0xff, NULL, NULL, 0.0f);
		labelNormal->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		labelCombined->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		labelTouch->SetColor(math::v4(0.0f, 0.0f, 0.0f, 1.0f));
		s_touchAssigned = true;
	}
}

static void OnConfigPadDelete(ui::Widget *widget, void *data);
static void OnConfigPadBack(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnPadTypeChanged(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnConfigPadPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	HideSettings();
	page->AddDeleteCB(OnConfigPadDelete, NULL);

	if (s_touchListener.get() == NULL) {
		ui::Widget *planeL2 = page->FindChild(IDParam(RID_CONFIG_PAD_PLANE_TOUCH_L2), 0);
		ui::Widget *planeL3 = page->FindChild(IDParam(RID_CONFIG_PAD_PLANE_TOUCH_L3), 0);
		ui::Widget *planeR2 = page->FindChild(IDParam(RID_CONFIG_PAD_PLANE_TOUCH_R2), 0);
		ui::Widget *planeR3 = page->FindChild(IDParam(RID_CONFIG_PAD_PLANE_TOUCH_R3), 0);
		if (planeL2 == NULL || planeL3 == NULL || planeR2 == NULL || planeR3 == NULL)
			return;
		planeL2->Hide(0xff, NULL, NULL, 0.0f);
		planeL3->Hide(0xff, NULL, NULL, 0.0f);
		planeR2->Hide(0xff, NULL, NULL, 0.0f);
		planeR3->Hide(0xff, NULL, NULL, 0.0f);

		s_touchListener = common::SharedPtr<inputdevice::InputListener>(
			new PadTouchListener(planeL2, planeL3, planeR2, planeR3));
		if (s_touchListener.get() == NULL)
			return;
		s_touchListener->m_type = inputdevice::DEVICE_TYPE_TOUCHSCREEN_BACK;
		inputdevice::AddInputListener(s_touchListener);
	}

	/* the PS button with a direction, in the system font's symbols */
	wchar_t l2Text[] = { 0xF88E, L' ', 0xFF0B, L' ', 0xF888, L' ', 0xFF1A, L' ', 0xF889, 0 };
	wchar_t r2Text[] = { 0xF88E, L' ', 0xFF0B, L' ', 0xF88B, L' ', 0xFF1A, L' ', 0xF88C, 0 };
	wchar_t l3Text[] = { 0xF88E, L' ', 0xFF0B, L' ', 0xF886, L' ', 0xFF1A, L' ', 0xF88A, 0 };
	wchar_t r3Text[] = { 0xF88E, L' ', 0xFF0B, L' ', 0xF887, L' ', 0xFF1A, L' ', 0xF88D, 0 };
	wchar_t selectText[] = { 0xF88E, L' ', 0xFF0B, L' ', 0xF88F, L' ', 0xFF1A, L' ', 0xF88E, 0 };
	wchar_t touchL2Text[] = { 0xF889, 0 };
	wchar_t touchL3Text[] = { 0xF88A, 0 };
	wchar_t touchR2Text[] = { 0xF88C, 0 };
	wchar_t touchR3Text[] = { 0xF88D, 0 };

	ui::Widget *text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_L2), 0);
	if (text != NULL)
		text->SetString(wstring(l2Text));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_R2), 0);
	if (text != NULL)
		text->SetString(wstring(r2Text));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_L3), 0);
	if (text != NULL)
		text->SetString(wstring(l3Text));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_R3), 0);
	if (text != NULL)
		text->SetString(wstring(r3Text));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_SELECT), 0);
	if (text != NULL)
		text->SetString(wstring(selectText));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_TOUCH_L2), 0);
	if (text != NULL)
		text->SetString(wstring(touchL2Text));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_TOUCH_L3), 0);
	if (text != NULL)
		text->SetString(wstring(touchL3Text));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_TOUCH_R2), 0);
	if (text != NULL)
		text->SetString(wstring(touchR2Text));
	text = page->FindChild(IDParam(RID_CONFIG_PAD_TEXT_TOUCH_R3), 0);
	if (text != NULL)
		text->SetString(wstring(touchR3Text));

	ui::Widget *back = page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_BACK), 0);
	if (back != NULL)
		back->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, OnConfigPadBack, NULL);

	wstring label = g_app->m_plugin->GetString(IDParam(RID_MSG_TYPE));
	wstring number;

	common::Utf8ToUtf16(" 1", &number);
	text = page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TEXT_TYPE1), 0);
	if (text != NULL)
		text->SetString(label + number);
	common::Utf8ToUtf16(" 2", &number);
	text = page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TEXT_TYPE2), 0);
	if (text != NULL)
		text->SetString(label + number);
	common::Utf8ToUtf16(" 3", &number);
	text = page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TEXT_TYPE3), 0);
	if (text != NULL)
		text->SetString(label + number);

	ui::RadioButton *button1 = static_cast<ui::RadioButton *>(
		page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TYPE1), 0));
	ui::RadioButton *button2 = static_cast<ui::RadioButton *>(
		page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TYPE2), 0));
	ui::RadioButton *button3 = static_cast<ui::RadioButton *>(
		page->FindChild(IDParam(RID_CONFIG_PAD_BUTTON_TYPE3), 0));
	if (button1 == NULL || button2 == NULL || button3 == NULL)
		return;
	button1->AddEventCallback(ui::StateButtonBase::CB_STBTN_VALUE_CHANGED, OnPadTypeChanged,
				  reinterpret_cast<void *>(0));
	button2->AddEventCallback(ui::StateButtonBase::CB_STBTN_VALUE_CHANGED, OnPadTypeChanged,
				  reinterpret_cast<void *>(1));
	button3->AddEventCallback(ui::StateButtonBase::CB_STBTN_VALUE_CHANGED, OnPadTypeChanged,
				  reinterpret_cast<void *>(2));

	int padType = g_app->m_settings->GetPadType() - 1;
	ui::RadioButton *button;
	switch (padType) {
	case 0:
		button = button1;
		break;
	case 1:
		button = button2;
		break;
	default:
		button = button3;
		break;
	}
	button->SetCheck(true);
	button->SetFocus(NULL);
	SetPadType(page, padType);
}

static void OnRestoreCancel(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);
static void OnRestoreOk(int32_t type, ui::Handler *self, ui::Event *e, void *userdata);

void OnConfigInitSettingPage(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Widget *page = static_cast<ui::Widget *>(self);

	HideSettings();
	SetButtonCallback(page, IDParam(RID_CONFIG_INIT_SETTING_BUTTON_CANCEL), OnRestoreCancel,
			  NULL);
	SetButtonCallback(page, IDParam(RID_CONFIG_INIT_SETTING_BUTTON_OK), OnRestoreOk, page);
}

static SceInt32 OnSettingsCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	return 0;
}

static SceInt32 OnSettingsPreCreate(const char *elementId, Element *element)
{
	return 0;
}

static SceInt32 OnSettingsPostCreate(const char *elementId, ui::Widget *widget)
{
	return 0;
}

static SceInt32 OnSettingsPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "list_quality") == 0) {
		g_app->SetQuality(sce_paf_strtol(newValue, NULL, 10));
	} else if (sce_paf_strcmp(elementId, "button_pad_assign") == 0) {
		IDParam pageId(RID_CONFIG_PAD_PAGE);
		Plugin::PageOpenParam openParam;

		openParam.overwrite_draw_priority = REMOTEPLAY_PAGE_PRIORITY;
		g_app->m_plugin->PageOpen(pageId, openParam);
	} else if (sce_paf_strcmp(elementId, "button_restore") == 0) {
		IDParam pageId(RID_CONFIG_INIT_SETTING_PAGE);
		Plugin::PageOpenParam openParam;

		openParam.overwrite_draw_priority = REMOTEPLAY_PAGE_PRIORITY;
		g_app->m_plugin->PageOpen(pageId, openParam);
	} else if (sce_paf_strcmp(elementId, "button_devreg") == 0) {
		g_app->ClosePages();
		g_app->PushPage(IDParam(RID_DEVREG_FROMMENU_PAGE), 0);
	}
	return 0;
}

static SceInt32 OnSettingsPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	return 0;
}

static void OnSettingsTerm(SceInt32 result)
{
	g_app->UnlockPad();
	EnableReadyButtons(true);
	if (g_app->m_plugin->PageRoot(IDParam(RID_CONNECT_PAGE)) != NULL)
		g_app->HideInfobar();

	RemotePlayApp::SettingsCallback callback = NULL;
	void *arg = NULL;
	g_app->GetSettingsCallback(&callback, &arg);
	if (callback != NULL) {
		callback(arg);
		g_app->SetSettingsCallback(NULL, NULL);
	}
	s_settingsInterface = NULL;
}

static const wchar_t *OnSettingsGetString(const char *elementId)
{
	return g_app->m_plugin->GetString(IDParam(elementId));
}

static intrusive_ptr<graph::Surface> OnSettingsGetSurface(const char *key)
{
	return g_app->m_plugin->GetTexture(IDParam(key));
}

static void ShowSettingsInterface(void *arg)
{
	if (g_app->m_plugin->PageRoot(IDParam(RID_READY_PAGE)) == NULL)
		g_app->ShowInfobar();

	s_settingsInterface = static_cast<SettingsInterface *>(
		Plugin::Find(SETTINGS_PLUGIN)->GetInterface(1));
	if (s_settingsInterface != NULL)
		s_settingsInterface->show(&s_settingsCallbacks);
}

static void OnConfigPadBack(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ui::ButtonBase *>(self)->Disable(false);
	ShowSettings();
	g_app->m_plugin->PageClose(IDParam(RID_CONFIG_PAD_PAGE), Plugin::PageCloseParam());
}

static void OnPadTypeChanged(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	int padType = reinterpret_cast<int>(userdata);

	if (padType != g_app->m_settings->GetPadType() - 1 && e->m_data[0] != 0) {
		Framework::Instance()->PlayCommonSE(1, 1.0f, false);
		g_app->m_settings->SetPadType(padType + 1);
		SetPadType(static_cast<ui::Widget *>(self)->m_scene, padType);
	}
}

static void OnConfigPadDelete(ui::Widget *widget, void *data)
{
	if (s_touchListener.get() != NULL) {
		inputdevice::DelInputListener(s_touchListener);
		s_touchListener.reset();
	}
}

static void OnRestoreCancel(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ui::ButtonBase *>(self)->Disable(false);
	ShowSettings();
	g_app->m_plugin->PageClose(IDParam(RID_CONFIG_INIT_SETTING_PAGE), Plugin::PageCloseParam());
}

/* the user has answered whether to reset the settings */
static void OnRestoreAnswer(SceInt32 value, SceInt32 button, void *arg)
{
	if (button != 2) {
		SceCommonGuiDialog_BC311DC0(value);
		return;
	}

	ui::Widget *page = static_cast<ui::Widget *>(arg);
	ui::Widget *text = page->FindChild(IDParam(RID_CONFIG_INIT_SETTING_TEXT), 0);
	ui::Widget *cancelButton =
		page->FindChild(IDParam(RID_CONFIG_INIT_SETTING_BUTTON_CANCEL), 0);
	ui::Widget *okButton = page->FindChild(IDParam(RID_CONFIG_INIT_SETTING_BUTTON_OK), 0);
	if (text == NULL || cancelButton == NULL || okButton == NULL)
		return;

	Plugin *plugin = g_app->m_plugin;
	cancelButton->Hide(0xff, NULL, NULL, 0.0f);
	okButton->SetString(wstring(plugin->GetString(IDParam(RID_MSG_OK))));
	text->SetString(wstring(plugin->GetString(IDParam(RID_MSG_RESTORED))));

	g_app->m_settings->Reset();
	static_cast<ui::ButtonBase *>(SceCommonGuiDialog_8947FC23(value, 12))->Disable(false);
	static_cast<ui::ButtonBase *>(SceCommonGuiDialog_8947FC23(value, 13))->Disable(false);

	common::SharedPtr<job::JobItem> item(new InitLiveAreaJob(value));
	job::JobQueue::default_queue->Enqueue(item);
	s_restored = true;
}

static void OnRestoreOk(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	Plugin *plugin = g_app->m_plugin;

	if (s_restored) {
		s_restored = false;
		CloseSettings();
		plugin->PageClose(IDParam(RID_CONFIG_INIT_SETTING_PAGE), Plugin::PageCloseParam());
		plugin->PageClose(IDParam(RID_CONNECT_PAGE), Plugin::PageCloseParam());
		g_app->ClosePages();
		g_app->PushPage(IDParam(RID_DEVREG_OPENING_PAGE), 0);
	} else {
		int dialogId = SceCommonGuiDialog_6CE14F66(
			plugin, wstring(),
			wstring(plugin->GetString(IDParam(RID_MSG_RESTORE_APPLICATION_SETTINGS_CONF))),
			&SceCommonGuiDialog_92752DE2, OnRestoreAnswer, userdata);
		if (dialogId >= 0) {
			math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
			SceCommonGuiDialog_206623FF(dialogId, color, color);
		}
	}
}
