/*
 * SceSettings sound_settings_plugin (0x810c0152..0x810c1cb8 CEX):
 * Sound & Display settings plugin implementation.
 */
#include "sound_settings_plugin.h"

#include <appmgr.h>
#include <kernel/processmgr.h>
#include <shell_util.h>
#include <driver/av_config.h>
#include <system/system.h>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/common/src/locale_format/locale_format.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include "initialsetup_plugin/initialsetup_plugin.h"

extern "C" {
bool ScePafMisc_7ED8F03C(void);
bool ScePafMisc_183E674B(void);
int32_t SceShellUtil_B65B60CA(int32_t enable);
int32_t sceAVConfigChangeReg(int32_t regId, int32_t value);
int32_t sceAVConfigSetAutoDisplayDimming(int32_t interval);
int32_t sceAVConfigHdmiSetRgbRangeMode(int32_t mode);
int32_t sceAVConfigHdmiSetResolution(uint32_t resolution, int32_t fixed, int32_t force);
int32_t vshIdStorageLookup(uint16_t leaf, uint32_t offset, void *buf, uint32_t size);
int32_t scePowerCancelRequest(void);
int32_t _sceAppMgrGetAppState(SceAppMgrAppState *appState, SceSize len, uint32_t version);
int32_t sceAppMgrDestroyOtherApp(void);
int32_t sceAppMgrSetInfobarState(int32_t visibility, int32_t color, int32_t transparency);
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
Element *SceSystemSettingsCore_15E54A2D(const char *elementId);
const char *SceSystemSettingsCore_0277BC7A(void);
}

using namespace paf;

#define SETTINGS_ERROR_INVALID_ARG	((int32_t)0x80100801)
#define SETTINGS_ERROR_DEFERRED		((int32_t)0x8010084C)

#define SHELL_LOCK_PS_BTN		1
#define SHELL_LOCK_PS_AND_QUICK_MENU	3

#define RCO_ID_AFTER_N_MINUTES		0x190A08ACu
#define RCO_ID_MENUITEM_VALUE		0x4C5DFE96u
#define RCO_ID_AVLS_WARNING		0x081156BEu
#define RCO_ID_RESOLUTION_CONFIRM	0xD9C87BDDu
#define RCO_ID_MSG_WAIT			0x632B6733u
#define RCO_ID_TEMPLATE_BRIGHTNESS	0xD885F234u
#define RCO_ID_BRIGHTNESS_SLIDER	0xF6367B8Fu
#define RCO_ID_MAIN_PAGE_BUTTON_BACK	0x4810335Bu

namespace {

typedef int32_t (*AvlsApplyFn)(Element *elem, const char *value, bool writeRegAndReload);

class AvlsDialogHandler : public CommonGuiDialogHandler {
public:
	AvlsDialogHandler(Element *elem, const char *value, AvlsApplyFn fn)
		: m_elem(elem), m_value(value), m_fn(fn)
	{
	}
	virtual ~AvlsDialogHandler() {}
	virtual void operator()(int32_t dialogId, int32_t buttonId)
	{
		(void)buttonId;
		if (m_fn != NULL)
			m_fn(m_elem, m_value, true);
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	Element *m_elem;
	const char *m_value;
	AvlsApplyFn m_fn;
};

BrightnessController *s_brightnessCtrl = NULL;
HdmiResolutionController *s_hdmiResolution = NULL;
DisplayAreaSetting *s_displayArea = NULL;
int32_t s_waitDialogId = -1;

__attribute__((noinline)) void resetWaitDialogId()
{
	s_waitDialogId = -1;
}

__attribute__((noinline)) void showWaitDialog()
{
	if (s_waitDialogId >= 0)
		return;

	Plugin *plugin = Plugin::Find("sound_settings_plugin");
	const wchar_t *msgStr = plugin->GetString(IDParam("", RCO_ID_MSG_WAIT));
	wstring msg(msgStr);
	wstring emptyTitle;
	s_waitDialogId = SceCommonGuiDialog_6CE14F66(
		plugin, emptyTitle, msg, &SceCommonGuiDialog_2A68B4A4, NULL, NULL);
}

__attribute__((noinline)) void closeWaitDialog()
{
	if (s_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_waitDialogId);
		s_waitDialogId = -1;
	}
}

void onResolutionDone(int32_t result)
{
	(void)result;
	UIManager::reloadElement("resolution", true);
	closeWaitDialog();
}

void onResolutionConfirm(int32_t dialogId, int32_t buttonId, void *userdata)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);

	if (buttonId == 4) {
		showWaitDialog();
		s_hdmiResolution->startChange((int32_t)(intptr_t)userdata, onResolutionDone);
	}
}

void onDisplayAreaDone(int32_t ratio, void *userdata)
{
	(void)userdata;
	if (ratio >= 0) {
		SceSystemSettingsCore_51A8F9FA()->setInt(
			"/CONFIG/DISPLAY/hdmi_out_scaling_ratio", ratio);
	}
	sceShellUtilUnlock(SHELL_LOCK_PS_AND_QUICK_MENU);
	sceAppMgrSetInfobarState(1, 0, 0);
}

void openDisplayArea(void *userdata)
{
	(void)userdata;
	int32_t ratio = 0;
	SceSystemSettingsCore_51A8F9FA()->getInt(
		"/CONFIG/DISPLAY/hdmi_out_scaling_ratio", &ratio);
	sceAppMgrSetInfobarState(0, 0, 0);
	s_displayArea->Open(ratio, true, onDisplayAreaDone, NULL);
}

void onShellUtilLockForDisplayArea(int result, int mode, int type, void *userdata)
{
	(void)type;
	if (mode == 1) {
		sceShellUtilRegisterEventHandler(NULL, NULL);
		if (result == 0) {
			thread::CallQueue::main_thread_callqueue.Enqueue(
				"ShellUtilEventHandler",
				(void (*)(void *))userdata, NULL);
		}
	}
}

void onAvlsTimer(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;

	int32_t avlsReg = 0;
	Element *elem = SceSystemSettingsCore_15E54A2D("avls");
	if (elem == NULL)
		return;

	if (SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/SOUND/avls", &avlsReg) != 0)
		return;

	const string *curVal = SceAppSettings_DDFAF536(elem);
	if (curVal->c_str()[0] == '0' && sce_paf_strcmp("0", curVal->c_str()) == 0 && avlsReg == 1) {
		UIManager::reloadElement("avls", false);
	}
}

int32_t applyAvlsValue(Element *elem, const char *value, bool writeRegAndReload)
{
	int32_t ret = 0;
	if (elem == NULL || value == NULL)
		return SETTINGS_ERROR_INVALID_ARG;

	if (sce_paf_strcmp(value, "0") == 0) {
		ret = sceAVConfigChangeReg(1, 0);
	} else if (sce_paf_strcmp(value, "1") == 0) {
		ret = sceAVConfigChangeReg(1, 1);
	}

	if (ret == 0 && writeRegAndReload) {
		SceSystemSettingsCore_51A8F9FA()->setString("/CONFIG/SOUND/avls", value);
		UIManager::reloadElement(SceAppSettings_EECA5057(elem, "id")->c_str(), false);
	}
	return ret;
}

void onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)page;
	if (s_brightnessCtrl->m_debugAcEnabled) {
		if (sce_paf_strcmp(pageId, "sound_settings") == 0 && type == 1) {
			UIManager::reloadElement("debug_ac_status1", false);
		}
	}
}

SceInt32 onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "display_brightness") == 0) {
		*visible = ScePafMisc_7ED8F03C();
	} else if (sce_paf_strcmp(elementId, "resolution") == 0 ||
		   sce_paf_strcmp(elementId, "rgb_range") == 0 ||
		   sce_paf_strcmp(elementId, "display_area") == 0 ||
		   sce_paf_strcmp(elementId, "screensaver") == 0) {
		*visible = system::Capability::HasHDMI();
	} else if (sce_paf_strcmp(elementId, "avls") == 0 ||
		   sce_paf_strcmp(elementId, "mute_automatically") == 0) {
		*visible = ScePafMisc_183E674B();
	}
	return 0;
}

SceInt32 onPreCreate(const char *elementId, Element *element)
{
	if (sce_paf_strncmp(elementId, "debug_ac_status", 15) == 0) {
		s_brightnessCtrl->m_debugAcEnabled = true;
		SceAppSettings_736A13B1(element, s_brightnessCtrl->m_debugAcOn ? "1" : "0");
		return 0;
	}

	if (sce_paf_strcmp(elementId, "screensaver") != 0)
		return 0;

	Plugin *plugin = Plugin::Find("sound_settings_plugin");
	ListElement *listElem = static_cast<ListElement *>(element);
	for (vector<ListItemElement *>::iterator it = listElem->m_items.begin();
	     it != listElem->m_items.end(); ++it) {
		ListItemElement *child = *it;
		string id = *SceAppSettings_EECA5057(child, "id");
		if (id.substr(0, sce_paf_strlen("screensaver_0")) == string("screensaver_0"))
			continue;

		int64_t minutes = (int64_t)sce_paf_atoi(
			SceAppSettings_EECA5057(child, "value")->c_str()) / 60;
		wstring formatted;
		const wchar_t *fmt = plugin->GetString(IDParam("", RCO_ID_AFTER_N_MINUTES));

		char numBuf[64];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)minutes);
		string numUtf8(numBuf);
		wstring numUtf16;
		common::Utf8ToUtf16(numUtf8, &numUtf16, 0);

		formatted = vshFormatMessage(fmt, numUtf16.c_str());

		string titleUtf8;
		common::Utf16ToUtf8(formatted, &titleUtf8);
		SceAppSettings_5FD4997E(child, "title", titleUtf8.c_str());
	}
	return 0;
}

SceInt32 onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "display_brightness_setting") == 0) {
		ui::Widget *listView = widget->m_scene->FindChild(IDParam("list_view"), 0);
		if (listView != NULL)
			listView->m_event_enable &= ~0x40u;
		s_brightnessCtrl->attach(widget);
	} else if (sce_paf_strcmp(elementId, "avls") == 0) {
		uint8_t avlsForce = 0;
		if (vshIdStorageLookup(0x118, 0, &avlsForce, 1) >= 0 &&
		    avlsForce != 0 && widget != NULL) {
			widget->SetIntervalEvent(0, 500.0f, onAvlsTimer, NULL);
		}
	} else if (sce_paf_strncmp(elementId, "resolution_", 11) == 0) {
		int32_t mode = sce_paf_atoi(elementId + 11);
		if (!s_hdmiResolution->isResolutionSupported(mode)) {
			static_cast<ui::ButtonBase *>(widget)->Disable(false);
		}
	} else if (sce_paf_strcmp(elementId, "rgb_range") == 0 &&
		   (ScePafMisc_C51EF81D() & 1) == 0) {
		int32_t lang = -1;
		SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/SYSTEM/language", &lang);
		if (lang == 8) {
			ui::Widget *valWidget =
				widget->FindChild(IDParam("", RCO_ID_MENUITEM_VALUE), 0);
			if (valWidget != NULL) {
				valWidget->SetAdjust(0);
				math::v4 size = *valWidget->GetSize(0);
				size.set_x(180.0f);
				valWidget->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
				ui::Text *valText = static_cast<ui::Text *>(valWidget);
				valText->SetLayoutAttribute((graph::TextLayoutAttribute)3, (int32_t)2);
				valText->SetLayoutAttribute((graph::TextLayoutAttribute)13, true);
			}
		}
	}
	return 0;
}

SceInt32 onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return SETTINGS_ERROR_INVALID_ARG;

	if (sce_paf_strcmp(elementId, "avls") == 0) {
		Element *elem = SceSystemSettingsCore_15E54A2D("avls");
		uint8_t avlsForce = 0;
		if (sce_paf_strcmp(newValue, "0") == 0 &&
		    vshIdStorageLookup(0x118, 0, &avlsForce, 1) >= 0 && avlsForce != 0) {
			Plugin *plugin = Plugin::Find("sound_settings_plugin");
			const wchar_t *fmt = plugin->GetString(IDParam("", RCO_ID_AVLS_WARNING));

			char numBuf[64];
			sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", 20LL);
			string numUtf8(numBuf);
			wstring numUtf16;
			common::Utf8ToUtf16(numUtf8, &numUtf16, 0);

			wstring msg = vshFormatMessage(fmt, numUtf16.c_str());

			CommonGuiLayoutDialogParam param;
			param.resourcePlugin = plugin;
			param.text = msg;
			param.layout = SceCommonGuiDialog_AF75CA6D;
			param.handler = new AvlsDialogHandler(elem, newValue, applyAvlsValue);
			SceCommonGuiDialog_CCFCD9A6(&param);
			return SETTINGS_ERROR_DEFERRED;
		}
		return applyAvlsValue(elem, newValue, false);
	}

	if (sce_paf_strcmp(elementId, "bgm") == 0) {
		if (sce_paf_strcmp(newValue, "0") == 0) {
			int32_t ret = SceShellUtil_B65B60CA(0);
			if (ret != 0)
				return ret;
		} else if (sce_paf_strcmp(newValue, "1") == 0) {
			int32_t ret = SceShellUtil_B65B60CA(1);
			if (ret != 0)
				return ret;
		}
		return 0;
	}

	if (sce_paf_strcmp(elementId, "mute_automatically") == 0) {
		if (sce_paf_strcmp(newValue, "0") == 0) {
			sceAVConfigChangeReg(4, 0);
		} else if (sce_paf_strcmp(newValue, "1") == 0) {
			sceAVConfigChangeReg(4, 1);
		}
		return 0;
	}

	if (sce_paf_strcmp(elementId, "resolution") == 0) {
		Plugin *plugin = Plugin::Find("sound_settings_plugin");
		const wchar_t *msgStr =
			plugin->GetString(IDParam("", RCO_ID_RESOLUTION_CONFIRM));
		wstring msg(msgStr);
		int32_t mode = sce_paf_atoi(newValue);
		wstring emptyTitle;
		SceCommonGuiDialog_6CE14F66(plugin, emptyTitle, msg,
					    &SceCommonGuiDialog_6CD802FC,
					    onResolutionConfirm, (void *)(intptr_t)mode);
		return SETTINGS_ERROR_DEFERRED;
	}

	if (sce_paf_strcmp(elementId, "rgb_range") == 0) {
		int32_t val = sce_paf_atoi(newValue);
		int32_t mode = 0;
		if (val == 1)
			mode = 1;
		else if (val == 2)
			mode = 2;
		return sceAVConfigHdmiSetRgbRangeMode(mode);
	}

	if (sce_paf_strncmp(elementId, "debug_ac_status", 15) == 0) {
		s_brightnessCtrl->m_debugAcOn = (sce_paf_strcmp(newValue, "1") == 0);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "display_area") == 0) {
		sceShellUtilRegisterEventHandler(onShellUtilLockForDisplayArea,
						 (void *)openDisplayArea);
		sceShellUtilLock(SHELL_LOCK_PS_AND_QUICK_MENU);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "screensaver") == 0) {
		return sceAVConfigSetAutoDisplayDimming(sce_paf_atoi(newValue));
	}

	return 0;
}

void onCustomEvent(SceInt32 *event)
{
	if (*event != 0x10000003)
		return;

	if (sce_paf_strcmp(SceSystemSettingsCore_0277BC7A(), "display_brightness") == 0) {
		s_brightnessCtrl->reset();
	} else if (sce_paf_strcmp(SceSystemSettingsCore_0277BC7A(), "sound_settings") == 0) {
		if (system::Capability::HasHDMI()) {
			UIManager::reloadElement("resolution", true);
		}
	}
}

struct SoundSettingsPluginInterface {
	void (*onPageActivate)(const char *pageId, SceInt32 type, ui::Scene *page);
	void *onPageDeactivate;
	void *onStartPageTransition;
	SceInt32 (*onCheckVisible)(const char *elementId, bool *visible);
	SceInt32 (*onPreCreate)(const char *elementId, Element *element);
	SceInt32 (*onPostCreate)(const char *elementId, ui::Widget *widget);
	SceInt32 (*onPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	void *onHold;
	void (*onCustomEvent)(SceInt32 *event);
	void *onEvent2;
	void *onEvent3;
	void *onEvent4;
};

SoundSettingsPluginInterface s_soundSettingsInterface = {
	onPageActivate,
	NULL,
	NULL,
	onCheckVisible,
	onPreCreate,
	onPostCreate,
	onPress,
	NULL,
	onCustomEvent,
	NULL,
	NULL,
	NULL,
};

} /* namespace */

/* ---- SoundSettingsJob ---- */

SoundSettingsJob::SoundSettingsJob(SoundJobTargetBase *target)
	: paf::job::JobItem("SoundSettingsJob", NULL),
	  m_target(target)
{
}

SoundSettingsJob::~SoundSettingsJob()
{
}

int32_t SoundSettingsJob::Run()
{
	return m_target->run();
}

void SoundSettingsJob::Finish(int32_t result)
{
	if (!IsCanceled())
		m_target->finish(result);
}

/* ---- BrightnessController ---- */

BrightnessController::BrightnessController()
	: m_appliedBrightness(-1),
	  m_regBrightness(-1),
	  m_sliderBrightness(-1),
	  m_slider(NULL),
	  m_dragging(false),
	  m_systemUiOverlaid(false),
	  m_debugAcEnabled(false),
	  m_debugAcOn(false)
{
}

BrightnessController::~BrightnessController()
{
}

void BrightnessController::reset()
{
	m_sliderBrightness = -1;
	m_regBrightness = -1;
	sceShellUtilUnlock(SHELL_LOCK_PS_AND_QUICK_MENU);
}

void BrightnessController::attach(ui::Widget *widget)
{
	Plugin *plugin = Plugin::Find("sound_settings_plugin");
	Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(widget, IDParam("", RCO_ID_TEMPLATE_BRIGHTNESS), openParam);

	ui::SlideBar *slider = NULL;
	if (widget->FindChild(IDParam("", RCO_ID_BRIGHTNESS_SLIDER), 0) != NULL &&
	    widget->FindChild(IDParam("", RCO_ID_BRIGHTNESS_SLIDER), 0)
		    ->IsInherit(ui::SlideBar::TypeName())) {
		slider = static_cast<ui::SlideBar *>(
			widget->FindChild(IDParam("", RCO_ID_BRIGHTNESS_SLIDER), 0));
	}
	m_slider = slider;
	m_slider->SetMaxValue(0xFFFF);
	m_slider->m_key_step = 0xFFF;
	m_slider->SetIntervalEvent(0, 100.0f, onTimerEvent, this);
	m_slider->AddEventCallback(0, onSliderEvent, this);
	m_slider->AddEventCallback(2, onSliderEvent, this);
	m_slider->AddEventCallback(0x100002, onSliderEvent, this);
	m_slider->SetFocusDirection(1, IDParam("", RCO_ID_MAIN_PAGE_BUTTON_BACK));
	m_dragging = false;
	m_regBrightness = -1;
	m_sliderBrightness = -1;
	sceShellUtilUnlock(SHELL_LOCK_PS_AND_QUICK_MENU);
}

void BrightnessController::syncBrightness()
{
	if (m_dragging || m_systemUiOverlaid)
		return;

	int32_t brightness = m_regBrightness;
	if (brightness < 0) {
		SceSystemSettingsCore_51A8F9FA()->getInt(
			"/CONFIG/DISPLAY/brightness", &m_regBrightness);
		brightness = m_regBrightness;
	}

	uint32_t maxBrightness = 0x10000;
	if (sceAVConfigGetDisplayMaxBrightness(&maxBrightness) != 0)
		maxBrightness = 0x10000;

	if (m_debugAcEnabled) {
		if (m_debugAcOn == 1)
			maxBrightness = 0x10000;
		else
			maxBrightness = 0xC000;
	}

	if ((int32_t)maxBrightness < brightness)
		brightness = (int32_t)maxBrightness;

	if (m_appliedBrightness != brightness) {
		if (sceAVConfigSetDisplayBrightness((uint32_t)brightness) == 0)
			m_appliedBrightness = brightness;
	}

	if (m_regBrightness != brightness) {
		if (SceSystemSettingsCore_51A8F9FA()->setInt(
			    "/CONFIG/DISPLAY/brightness", brightness) == 0)
			m_regBrightness = brightness;
	}

	if (brightness != m_sliderBrightness) {
		bool anim = (m_sliderBrightness != -1);
		m_sliderBrightness = brightness;
		int32_t sliderVal = (brightness <= 21) ? 1 : brightness;
		m_slider->SetValue(sliderVal - 1, anim);
	}
}

void BrightnessController::onSliderDragMove()
{
	if (!m_dragging)
		sceShellUtilLock(SHELL_LOCK_PS_AND_QUICK_MENU);

	int32_t brightness = m_slider->m_value + 1;
	m_dragging = true;
	if (brightness < 21)
		brightness = 21;
	m_sliderBrightness = brightness;

	uint32_t maxBrightness = 0x10000;
	if (sceAVConfigGetDisplayMaxBrightness(&maxBrightness) != 0)
		maxBrightness = 0x10000;

	if (m_debugAcEnabled) {
		if (m_debugAcOn == 1)
			maxBrightness = 0x10000;
		else
			maxBrightness = 0xC000;
	}

	if ((int32_t)maxBrightness < brightness)
		brightness = (int32_t)maxBrightness;

	if (m_appliedBrightness != brightness) {
		if (sceAVConfigSetDisplayBrightness((uint32_t)brightness) == 0)
			m_appliedBrightness = brightness;
	}
}

void BrightnessController::onSliderDragEnd()
{
	int32_t brightness = m_slider->m_value + 1;
	m_dragging = false;
	if (brightness < 21)
		brightness = 21;
	m_sliderBrightness = brightness;

	uint32_t maxBrightness = 0x10000;
	if (sceAVConfigGetDisplayMaxBrightness(&maxBrightness) != 0)
		maxBrightness = 0x10000;

	if (m_debugAcEnabled) {
		if (m_debugAcOn == 1)
			maxBrightness = 0x10000;
		else
			maxBrightness = 0xC000;
	}

	if ((int32_t)maxBrightness < brightness)
		brightness = (int32_t)maxBrightness;

	if (m_appliedBrightness != brightness) {
		if (sceAVConfigSetDisplayBrightness((uint32_t)brightness) == 0)
			m_appliedBrightness = brightness;
	}

	if (m_regBrightness != brightness) {
		if (SceSystemSettingsCore_51A8F9FA()->setInt(
			    "/CONFIG/DISPLAY/brightness", brightness) == 0)
			m_regBrightness = brightness;
	}

	if (brightness != m_sliderBrightness) {
		bool anim = (m_sliderBrightness != -1);
		m_sliderBrightness = brightness;
		int32_t sliderVal = (brightness <= 21) ? 1 : brightness;
		m_slider->SetValue(sliderVal - 1, anim);
	}

	sceShellUtilUnlock(SHELL_LOCK_PS_AND_QUICK_MENU);
}

void BrightnessController::onTimerEvent(int32_t eventId, ui::Handler *handler,
					ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;

	BrightnessController *self = static_cast<BrightnessController *>(userdata);
	SceAppMgrAppState appState;
	sce_paf_memset(&appState, 0, sizeof(appState));
	if (_sceAppMgrGetAppState(&appState, sizeof(appState), 0x03650000u) == 0) {
		bool overlaid = (appState.isSystemUiOverlaid == 1);
		if (self->m_systemUiOverlaid != overlaid) {
			self->m_systemUiOverlaid = overlaid;
			if (!overlaid) {
				self->m_regBrightness = -1;
				self->m_sliderBrightness = -1;
				sceShellUtilUnlock(SHELL_LOCK_PS_AND_QUICK_MENU);
			}
			return;
		}
	}
	self->syncBrightness();
}

void BrightnessController::onSliderEvent(int32_t eventId, ui::Handler *handler,
					 ui::Event *event, void *userdata)
{
	(void)handler;
	(void)event;
	BrightnessController *self = static_cast<BrightnessController *>(userdata);
	switch (eventId) {
	case 0:
		self->onSliderDragMove();
		break;
	case 2:
		self->onSliderDragEnd();
		break;
	case 0x100002:
		self->m_slider = NULL;
		break;
	default:
		break;
	}
}

/* ---- HdmiResolutionController ---- */

HdmiResolutionController::HdmiResolutionController()
	: m_supportedMask(0),
	  m_targetMode(0),
	  m_doneCb(NULL)
{
	m_mutex = new thread::Mutex("SceSoundSettingsWaitShellUtil", 0);
	m_cond = new thread::Cond(*m_mutex, "SceSoundSettingsWaitShellUtil", 0);
}

HdmiResolutionController::~HdmiResolutionController()
{
	if (m_cond != NULL)
		delete m_cond;
	if (m_mutex != NULL)
		delete m_mutex;
}

bool HdmiResolutionController::isResolutionSupported(int32_t mode) const
{
	switch (mode) {
	case 1:
		return (m_supportedMask & 8u) != 0;
	case 2:
		return (m_supportedMask & 4u) != 0;
	case 3:
		return (m_supportedMask & 1u) != 0;
	default:
		return true;
	}
}

void HdmiResolutionController::refreshMonitorInfo()
{
	m_supportedMask = 0;
	AvConfigMonitorInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	if (sceAVConfigHdmiGetMonitorInfo(&info) >= 0) {
		m_supportedMask = info.videoFormats[0].supported;
	}
	m_supportedMask |= 1u;
}

void HdmiResolutionController::startChange(int32_t mode, DoneCallback cb)
{
	m_targetMode = mode;
	m_doneCb = cb;
	common::SharedPtr<job::JobItem> jobItem(new SoundSettingsJob(this));
	job::JobQueue::default_queue->Enqueue(jobItem);
}

int32_t HdmiResolutionController::applyResolution()
{
	uint32_t resolution = 0x10000000u;
	int32_t fixed = 0;
	switch (m_targetMode) {
	case 1:
		resolution = 0x8500u;
		fixed = 1;
		break;
	case 2:
		resolution = 0x8600u;
		fixed = 1;
		break;
	case 3:
		resolution = 0x8300u;
		fixed = 1;
		break;
	default:
		break;
	}

	int32_t ret = sceAVConfigHdmiSetResolution(resolution, fixed, 1);
	if (ret == 0) {
		SceSystemSettingsCore_51A8F9FA()->setInt(
			"/CONFIG/DISPLAY/hdmi_resolution_mode", m_targetMode);
	}
	return ret;
}

int32_t HdmiResolutionController::run()
{
	thread::Sleep(500);
	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	m_lockResult = 0;
	m_mutex->Lock();
	sceShellUtilRegisterEventHandler(onShellUtilEvent, this);
	sceShellUtilLock(SHELL_LOCK_PS_BTN);
	m_cond->Wait(0);
	sceShellUtilRegisterEventHandler(NULL, NULL);
	m_mutex->Unlock();

	if (m_lockResult != 0) {
		scePowerCancelRequest();
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		return m_lockResult;
	}

	sceAppMgrDestroyOtherApp();
	int32_t ret = applyResolution();
	sceShellUtilUnlock(SHELL_LOCK_PS_BTN);
	scePowerCancelRequest();
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	thread::Sleep(500);
	return ret;
}

void HdmiResolutionController::finish(int32_t result)
{
	if (m_doneCb != NULL)
		m_doneCb(result);
}

void HdmiResolutionController::onShellUtilEvent(int result, int mode,
						int type, void *userdata)
{
	(void)type;
	if (mode == 1) {
		HdmiResolutionController *self =
			static_cast<HdmiResolutionController *>(userdata);
		self->m_lockResult = result;
		self->m_cond->NotifyAll();
	}
}

/* ---- Plugin Entry Points ---- */

void soundSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_soundSettingsInterface);
	resetWaitDialogId();
	s_brightnessCtrl = new BrightnessController();
	s_displayArea = new DisplayAreaSetting(plugin);
	s_hdmiResolution = new HdmiResolutionController();
	s_hdmiResolution->refreshMonitorInfo();
}

void soundSettingsPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_hdmiResolution != NULL) {
		delete s_hdmiResolution;
		s_hdmiResolution = NULL;
	}
	if (s_displayArea != NULL) {
		delete s_displayArea;
		s_displayArea = NULL;
	}
	if (s_brightnessCtrl != NULL) {
		delete s_brightnessCtrl;
		s_brightnessCtrl = NULL;
	}
}
