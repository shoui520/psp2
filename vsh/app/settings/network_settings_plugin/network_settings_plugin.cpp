/*
 * SceSettings network_settings_plugin (0x8105d834..0x8105e43a CEX):
 * Network settings plugin implementation.
 */
#include "network_settings_plugin.h"

#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <common/shared_ptr.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad.h>
#include <system/system.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <std/stdio.h>
#include <std/string.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include <telephony_internal.h>

extern "C" {
int32_t SceNetCtl_147B054C(int32_t *state);
uint32_t sceWlanGetConfiguration(void);
int32_t sceCoredumpRegisterCoredumpHandler(int32_t (*handler)(void *), SceSize stackSize, void *arg);
int32_t sceCoredumpUnregisterCoredumpHandler(void);
int32_t sceCoredumpWriteUserData(const void *buf, SceSize size);
int32_t sceSblQafMgrIsAllowAllDebugMenuDisplay(void);
int32_t sceSblQafMgrIsAllowLimitedDebugMenuDisplay(void);
int32_t vshSblUtMgrHasComTestFlag(void);
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
}

using namespace paf;

#define SETTINGS_ERROR_INVALID_ARG		((int32_t)0x80100801)
#define TELEPHONY_ERROR_SIM_NOT_PRESENT		((int32_t)0x801028B1)
#define TELEPHONY_ERROR_BUSY			((int32_t)0x801028B4)

namespace {

class TelephonyCsGestureListener : public inputdevice::InputGestureListener {
public:
	explicit TelephonyCsGestureListener(ui::Widget *parent)
		: m_unlocked(false), m_timerRunning(false)
	{
		m_timerWidget = new ui::Widget(parent, NULL);
	}

	virtual ~TelephonyCsGestureListener()
	{
		m_timerWidget->DestroyWidget();
	}

	virtual void OnUpdate(const inputdevice::Data *data)
	{
		if (data->m_pad_data->buttons == 0x902u) {
			if (!m_timerRunning) {
				m_timerRunning = true;
				m_timerWidget->SetTimeoutEvent(0, 5000.0f, onComboTimeout, this);
			}
		} else {
			if (m_timerWidget->m_map_t_listener.find(ui::Handler::CB_TIMEOUT) !=
			    m_timerWidget->m_map_t_listener.end()) {
				m_timerRunning = false;
				m_timerWidget->KillTimer(ui::Handler::CB_TIMEOUT);
			}
		}
	}

	static void onComboTimeout(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userdata)
	{
		(void)eventId;
		(void)handler;
		(void)event;
		if (userdata != NULL) {
			TelephonyCsGestureListener *self =
				static_cast<TelephonyCsGestureListener *>(userdata);
			self->m_unlocked = true;
			UIManager::reloadElement("telephony_settings", false);
			UIManager::reloadElement("telephony_cs", false);
		}
	}

	bool m_unlocked;
	bool m_timerRunning;
	ui::Widget *m_timerWidget;
};

struct TelephonyConditionCache {
	int32_t controlKeyState;
	int32_t conditionError;
	bool valid;
};

common::SharedPtr<inputdevice::InputListener> s_csGestureListener;
thread::Mutex s_telSysInfoEvfMutex("SceSettingsNwSettingsTelMutex", 0);
TelephonyConditionCache s_telConditionCache;

int32_t s_has3GModem = 0;
bool s_allowDebug = false;
SceUInt32 s_telSysInfoPattern = 0;

inline void pollBbmcSysInfo()
{
	SceUID evf = sceKernelOpenEventFlag("SceTelBbmcSysInfoEvf");
	if (evf >= 0) {
		s_telSysInfoEvfMutex.Lock();
		sceKernelPollEventFlag(evf, 0xFFFFFFFFu, SCE_KERNEL_EVF_WAITMODE_OR,
				       &s_telSysInfoPattern);
		s_telSysInfoEvfMutex.Unlock();
		sceKernelCloseEventFlag(evf);
	}
}

void onTelephonyGeneralEvent(const SceTelephonyInternalGeneralLogicEvent *ev, void *arg)
{
	(void)arg;
	uint32_t id = (uint32_t)ev->eventId;
	if (id == 0x404u || id == 0x405u || id == 0x43Cu) {
		UIManager::reloadElement("telephony_settings", false);
	}
}

int32_t onCoredump(void *arg)
{
	(void)arg;
	s_telSysInfoEvfMutex.Lock();
	int32_t ret = (sceCoredumpWriteUserData(&s_telSysInfoPattern, 4) == 4) ? 0 : -1;
	s_telSysInfoEvfMutex.Unlock();
	return ret;
}

__attribute__((noinline)) bool hasTelephonyStateChanged()
{
	int32_t ctrlKeyState = 0;
	pollBbmcSysInfo();
	if (sceTelephonyInternalGetControlKeyState(&ctrlKeyState) != 0)
		ctrlKeyState = -1;

	int32_t condErr = 0;
	pollBbmcSysInfo();
	if (sceTelephonyInternalGetConditionError(&condErr) != 0)
		return true;

	if (ctrlKeyState != s_telConditionCache.controlKeyState ||
	    condErr != s_telConditionCache.conditionError ||
	    s_telConditionCache.valid != true) {
		return true;
	}
	return false;
}

__attribute__((noinline)) bool isNetworkConfigured()
{
	int32_t state = 1;
	if (SceNetCtl_147B054C(&state) != 0 || state == 3)
		return false;

	bool wlanEnabled = (sceWlanGetConfiguration() & 1u) != 0;
	int32_t is3G = 0;
	sceTelephonyInternalIs3GModel(&is3G);

	if (is3G != 0) {
		int32_t wwanEnabled = 0;
		if (sceTelephonyInternalIsEnableWwan(&wwanEnabled) != 0)
			wwanEnabled = 0;

		int32_t flightMode = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/SYSTEM/flight_mode", &flightMode);
		if (flightMode == 1)
			wwanEnabled = 0;

		if (wwanEnabled == 0) {
			if (!wlanEnabled)
				return false;

			int32_t confFlag = 0;
			for (int i = 1; i < 30; ++i) {
				char key[32] = "0";
				sce_paf_snprintf(key, sizeof(key),
						 "/CONFIG/NET/%02d/COMMON/conf_flag", i);
				SceSystemSettingsCore_51A8F9FA()->getInt(key, &confFlag);
				if (confFlag == 1)
					break;
			}
			if (confFlag == 0)
				return false;
		}
	} else {
		if (ScePafMisc_B7CFFF5C()) {
			int32_t netFlag = 0;
			SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/NET/net_flag", &netFlag);
			return netFlag != 0;
		}
		if (!wlanEnabled)
			return false;

		int32_t confFlag = 0;
		for (int i = 1; i < 30; ++i) {
			char key[32] = "0";
			sce_paf_snprintf(key, sizeof(key),
					 "/CONFIG/NET/%02d/COMMON/conf_flag", i);
			SceSystemSettingsCore_51A8F9FA()->getInt(key, &confFlag);
			if (confFlag == 1)
				break;
		}
		if (confFlag == 0)
			return false;
	}
	return true;
}

__attribute__((noinline)) void updateInetButtons()
{
	if (isNetworkConfigured()) {
		UIManager::enableElement("inet_connection_status");
		UIManager::enableElement("inet_connection_test");
	} else {
		UIManager::disableElement("inet_connection_status");
		UIManager::disableElement("inet_connection_test");
	}
}

void onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)type;
	if (sce_paf_strncmp(pageId, "network_settings", sce_paf_strlen("network_settings")) != 0)
		return;

	updateInetButtons();

	if (s_allowDebug || vshSblUtMgrHasComTestFlag() != 0) {
		s_csGestureListener = common::SharedPtr<inputdevice::InputListener>(
			new TelephonyCsGestureListener(page));
		inputdevice::AddInputListener(s_csGestureListener);
	}

	if (s_has3GModem != 0 && hasTelephonyStateChanged()) {
		UIManager::reloadElement("telephony_settings", false);
		UIManager::reloadElement("telephony_cs", false);
	}
}

void onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)type;
	(void)page;
	if (sce_paf_strncmp(pageId, "network_settings", sce_paf_strlen("network_settings")) != 0)
		return;

	inputdevice::DelInputListener(s_csGestureListener);
	s_csGestureListener.reset();
}

SceInt32 onCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return SETTINGS_ERROR_INVALID_ARG;

	if (sce_paf_strcmp(elementId, "telephony_settings") == 0) {
		sce_paf_memset(&s_telConditionCache, 0, sizeof(s_telConditionCache));
		s_telConditionCache.valid = false;
		if (s_has3GModem == 0) {
			*visible = false;
			return 0;
		}
		TelephonyCsGestureListener *listener =
			static_cast<TelephonyCsGestureListener *>(s_csGestureListener.get());
		if (listener != NULL && listener->m_unlocked) {
			*visible = false;
			return 0;
		}

		int32_t ctrlKeyState = 0;
		pollBbmcSysInfo();
		if (sceTelephonyInternalGetControlKeyState(&ctrlKeyState) != 0) {
			ctrlKeyState = -1;
		} else if (ctrlKeyState == 1) {
			*visible = false;
			return 0;
		}

		int32_t condErr = 0;
		pollBbmcSysInfo();
		sceTelephonyInternalGetConditionError(&condErr);
		if (condErr == TELEPHONY_ERROR_SIM_NOT_PRESENT) {
			*visible = false;
			return 0;
		}

		s_telConditionCache.controlKeyState = ctrlKeyState;
		s_telConditionCache.conditionError = condErr;
		s_telConditionCache.valid = true;
	}

	if (sce_paf_strcmp(elementId, "telephony_cs") == 0) {
		if (s_has3GModem != 0) {
			TelephonyCsGestureListener *listener =
				static_cast<TelephonyCsGestureListener *>(s_csGestureListener.get());
			if (listener != NULL && listener->m_unlocked) {
				*visible = true;
				return 0;
			}
		}
		*visible = false;
		return 0;
	}

	if (ScePafMisc_B7CFFF5C() && sce_paf_strcmp(elementId, "wifi_settings") == 0) {
		*visible = false;
		return 0;
	}
	if (!ScePafMisc_B7CFFF5C() && sce_paf_strcmp(elementId, "wifi_settings_dolce") == 0) {
		*visible = false;
		return 0;
	}

	*visible = true;
	return 0;
}

SceInt32 onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return SETTINGS_ERROR_INVALID_ARG;

	if (sce_paf_strcmp(elementId, "telephony_settings") == 0) {
		int32_t condErr = 0;
		pollBbmcSysInfo();
		sceTelephonyInternalGetConditionError(&condErr);
		if (condErr == TELEPHONY_ERROR_BUSY) {
			UIManager::disableElement(elementId);
			s_telConditionCache.conditionError = condErr;
		} else if (condErr == 0) {
			UIManager::enableElement(elementId);
		}
	}
	return 0;
}

void onCustomEvent(SceInt32 *event)
{
	switch (*event) {
	case 0x10000001:
	case 0x10000002:
		break;
	case 0x10000003:
		if (s_has3GModem != 0 && hasTelephonyStateChanged()) {
			UIManager::reloadElement("telephony_settings", false);
			UIManager::reloadElement("telephony_cs", false);
		}
		break;
	default:
		break;
	}
}

struct NetworkSettingsPluginInterface {
	void *onStartPageTransition;
	void (*onPageActivate)(const char *pageId, SceInt32 type, ui::Scene *page);
	void (*onPageDeactivate)(const char *pageId, SceInt32 type, ui::Scene *page);
	SceInt32 (*onCheckVisible)(const char *elementId, bool *visible);
	void *onPreCreate;
	SceInt32 (*onPostCreate)(const char *elementId, ui::Widget *widget);
	void *onPress;
	void *onHold;
	void (*onCustomEvent)(SceInt32 *event);
	void *onEvent2;
	void *onEvent3;
	void *onEvent4;
};

NetworkSettingsPluginInterface s_networkSettingsInterface = {
	NULL,
	onPageActivate,
	onPageDeactivate,
	onCheckVisible,
	NULL,
	onPostCreate,
	NULL,
	NULL,
	onCustomEvent,
	NULL,
	NULL,
	NULL,
};

} /* namespace */

void networkSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_networkSettingsInterface);
	pollBbmcSysInfo();
	if (sceTelephonyInternalIs3GModel(&s_has3GModem) != 0) {
		s_has3GModem = 0;
	} else if (s_has3GModem != 0) {
		sceCoredumpRegisterCoredumpHandler(onCoredump, 0x1000, NULL);
		pollBbmcSysInfo();
		if (sceTelephonyInternalInitialize() == 0) {
			pollBbmcSysInfo();
			sceTelephonyInternalRegisterGeneralLogicCallback(onTelephonyGeneralEvent, NULL);
		}
	}
	s_allowDebug = (sceSblQafMgrIsAllowAllDebugMenuDisplay() != 0 ||
			sceSblQafMgrIsAllowLimitedDebugMenuDisplay() != 0);
	sce_paf_memset(&s_telConditionCache, 0, sizeof(s_telConditionCache));
}

void networkSettingsPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	inputdevice::DelInputListener(s_csGestureListener);
	s_csGestureListener.reset();
	if (s_has3GModem != 0) {
		pollBbmcSysInfo();
		sceTelephonyInternalTerminate();
		sceTelephonyInternalUnregisterGeneralLogicCallback(onTelephonyGeneralEvent, NULL);
		sceCoredumpUnregisterCoredumpHandler();
	}
}
