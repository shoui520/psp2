/*
 * SceSettings system_settings_plugin (0x810c1cba..0x810c2f80 CEX):
 * Top-level Settings menu visibility, Flight Mode async toggle (BT/WLAN/WWAN),
 * Parental Controls / Security auth gate, and CEX debug-menu unlock gesture.
 */
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <plugin.h>
#include <system/system.h>
#include <common/shared_ptr.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad.h>
#include <job/job.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include <widget/w_scene.h>
#include <element_types.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <telephony_internal.h>
#include <vsh/app/settings/telephony_settings_plugin/src/common/tel_settings_ipc_ext.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <shell_util.h>
#include <driver/bt.h>
#include <driver/bt_event.h>
#include "system_settings_plugin.h"

using namespace paf;

extern "C" {
int32_t sceSblQafMgrIsAllowMinimumDebugMenuDisplay(void);
int32_t vshSblUtMgrHasComTestFlag(void);
int32_t vshSblUtMgrHasStoreFlag(void);
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
int32_t vshSysconIsIduMode(void);
int32_t scePowerCancelRequest(void);
int32_t SceShellUtil_8B69AD27(int32_t state);
int32_t SceShellUtil_8F2F143D(int32_t flag);
int32_t SceShellUtil_96BBF91B(int32_t flightMode);
int32_t sceWlanRegisterCallback(SceUID cbId, int32_t flags);
int32_t sceWlanUnregisterCallback(SceUID cbId);
int32_t sceWlanSetConfiguration(int32_t mode);
int32_t sceWlanGetConfiguration(void);
int32_t *SceSystemSettingsCore_5666E5C5(void);
}

void lockInput(int32_t *lockState);
void unlockInput(int32_t *lockState);
void AuthPluginPreInit(Plugin::InitParam2 *param);
void AuthPluginInit(Plugin *plugin);
void AuthPluginStart(Plugin *plugin);
void AuthPluginStop(Plugin *plugin);
void AuthPluginTerm(Plugin *plugin);

namespace {

typedef void (*AuthInterfaceStartFn)(SceInt32 type, SceInt32 mode,
				     void (*cb)(SceInt32, void *), void *userData);

static ui::Widget *s_errorWidget = NULL;
static SceInt32 s_errorDialogId = -1;

#if FW_TYPE_CEX
static bool s_allowDebug = false;
/* 0x812854e8 */
class DebugMenuGestureListener : public inputdevice::InputGestureListener {
public:
	DebugMenuGestureListener()
		: m_unlocked(false)
	{
	}

	virtual ~DebugMenuGestureListener() {}

	virtual void OnUpdate(const inputdevice::Data *data)
	{
		if (data == NULL || data->m_pad_data == NULL)
			return;
		if (data->m_pad_data->buttons == 0x0300u)
			m_unlocked = true;
	}

	bool m_unlocked;
};

static common::SharedPtr<inputdevice::InputListener> s_debugGestureListener;
#endif

/* 0x810c2678 */
__attribute__((noinline)) void finishFlightModeError()
{
	if (s_errorWidget != NULL)
		s_errorWidget->KillTimer(0x02000001);
	SceShellUtil_8F2F143D(0);
	scePowerCancelRequest();
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

/* 0x810c2ef4 */
void onFlightModeErrorTimer(SceInt32 eventId, ui::Handler *widget, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)widget;
	(void)event;
	(void)userData;
	SceCommonGuiDialog_BC311DC0(s_errorDialogId);
	s_errorDialogId = -1;
	finishFlightModeError();
}

/* 0x8128555c */
class FlightModeErrorDialogHandler : public CommonGuiDialogHandler {
public:
	explicit FlightModeErrorDialogHandler(void *owner)
		: m_owner(owner)
	{
	}

	virtual ~FlightModeErrorDialogHandler() {}

	/* 0x810c2f10 */
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		finishFlightModeError();
	}

	void *m_owner;
};

/* 0x810c2d0e */
class FlightModeErrorPresenter {
public:
	__attribute__((noinline)) FlightModeErrorPresenter(ui::Widget *widget, SceInt32 errorCode)
	{
		s_errorWidget = widget;
		s_errorDialogId = -1;

		CommonGuiMessageDialogParam param(errorCode);
		param.resourcePlugin = Plugin::Find("system_settings_plugin");
		param.buttonCount = 1;
		param.defaultButton = 1;
		param.cancelButton = 2;
		param.messageId = 0x2F35EFB3u;
		param.useLayout = true;
		param.handler = new FlightModeErrorDialogHandler(this);
		s_errorDialogId = SceCommonGuiDialog_20B141F1(&param);

		if (s_errorWidget != NULL) {
			s_errorWidget->SetTimerListener(0x02000001, 5000.0f,
							new ui::EventCBListener(onFlightModeErrorTimer, NULL));
		}
	}
};

/* 0x8128552c */
class FlightModeCond : public thread::Cond {
public:
	FlightModeCond(thread::Mutex &mutex, const char *name)
		: thread::Cond(mutex, name, 0),
		  m_result(0)
	{
	}

	virtual ~FlightModeCond() { m_result = 0; }

	virtual void Notify(SceInt32 result)
	{
		m_result = result;
		thread::Cond::Notify();
	}

	SceInt32 m_result;
};

/* 0x81285570 */
class FlightModeErrorJob : public job::JobItem {
public:
	/* 0x810c2cbe */
	static void onShellUtilEvent(int result, int mode, int type, void *userData)
	{
		(void)type;
		if (mode == 1) {
			FlightModeErrorJob *job = static_cast<FlightModeErrorJob *>(userData);
			job->m_cond.m_result = result;
			job->m_cond.thread::Cond::Notify();
		}
	}

	FlightModeErrorJob(ui::Widget *widget, SceInt32 errorCode)
		: job::JobItem("SceSettingsflightModeErrorJob", NULL),
		  m_widget(widget),
		  m_errorCode(errorCode),
		  m_mutex("SceSettingsFlightModeError", 0),
		  m_cond(m_mutex, "SceSettingsFlightModeError")
	{
	}

	virtual ~FlightModeErrorJob() {}

	/* 0x810c2cd0 */
	virtual int Run()
	{
		m_mutex.Lock();
		sceShellUtilRegisterEventHandler(onShellUtilEvent, this);
		sceShellUtilLock(0x17u);
		m_cond.Wait(0);
		sceShellUtilRegisterEventHandler(NULL, NULL);
		m_mutex.Unlock();
		return 0;
	}

	/* 0x810c2edc */
	virtual void Finish(int result)
	{
		(void)result;
		new FlightModeErrorPresenter(m_widget, m_errorCode);
	}

	ui::Widget *m_widget;
	SceInt32 m_errorCode;
	thread::Mutex m_mutex;
	FlightModeCond m_cond;
};

/* 0x810c2f20..0x810c2f4c */
class FlightModeWwanHelper {
public:
	FlightModeWwanHelper()
		: m_enabled(0)
	{
		if (sceTelephonyInternalIsEnableWwan(&m_enabled) != 0)
			m_enabled = 0;
	}

	SceInt32 init()
	{
		if (m_enabled == 0)
			return 0;
		return sceTelephonyInternalInitialize();
	}

	SceInt32 term()
	{
		if (m_enabled == 0)
			return 0;
		return sceTelephonyInternalTerminate();
	}

	SceInt32 m_enabled;
};

/* 0x810c26de..0x810c2b68 */
class FlightModeJob : public job::JobItem {
public:
	static void onCheckCallbackTimer(SceInt32 eventId, ui::Handler *widget,
					 ui::Event *event, void *userData)
	{
		(void)eventId;
		(void)widget;
		(void)event;
		(void)userData;
		sceKernelCheckCallback();
	}

	/* 0x810c28c8 */
	static SceInt32 btCallback(SceUID notifyId, SceInt32 notifyCount,
				   SceInt32 notifyArg, void *common)
	{
		(void)notifyId;
		(void)notifyCount;
		(void)notifyArg;
		FlightModeJob *self = (FlightModeJob *)common;
		SceBtEvent events[2];
		SceInt32 count;
		do {
			self->m_mutex.Lock();
			count = sceBtReadEvent(events, 2);
			for (SceInt32 i = 0; i < count; ++i) {
				SceUInt8 id = events[i].id;
				if (id == 21) {
					SceUInt32 flags = events[i].argument;
					if ((flags & 0x40u) != 0) {
						self->m_cond.Notify(sceBtGetLastError());
						break;
					}
					if ((flags & 2u) != 0 && (flags & 0x20u) == 0) {
						self->m_cond.Notify(0);
						SceShellUtil_8B69AD27(0);
						break;
					}
					if ((flags & 0x12u) == 0) {
						self->m_cond.Notify(0);
						SceShellUtil_8B69AD27(1);
						break;
					}
				} else if (id == 7) {
					SceInt32 cfg = sceBtGetConfiguration();
					if (cfg < 0) {
						self->m_cond.Notify(cfg);
						break;
					}
					if ((cfg & 1) != 0) {
						self->m_cond.Notify(sceBtGetLastError());
						break;
					}
				}
			}
			self->m_mutex.Unlock();
		} while (count >= 2 || count == (SceInt32)0x802F0C04u);
		return 0;
	}

	/* 0x810c29c0 */
	static SceInt32 wlanCallback(SceUID notifyId, SceInt32 notifyCount,
				     SceInt32 notifyArg, void *common)
	{
		(void)notifyId;
		(void)notifyCount;
		FlightModeJob *self = (FlightModeJob *)common;
		self->m_mutex.Lock();
		self->m_cond.Notify(notifyArg);
		self->m_mutex.Unlock();
		return 0;
	}

	/* 0x810c26de */
	FlightModeJob(ui::Widget *widget, const char *newValue, SceInt32 dialogId)
		: job::JobItem("SceSettingsFlightModeJob", NULL),
		  m_widget(widget),
		  m_newValue(newValue),
		  m_dialogId(dialogId),
		  m_btCbId(0),
		  m_wlanCbId(0),
		  m_mutex("SceSettingsFlightModeWait", 0),
		  m_cond(m_mutex, "SceSettingsFlightModeWait"),
		  m_wwan(NULL)
	{
		if (m_widget != NULL) {
			m_widget->SetTimerListener(0x02000000, 100.0f,
						   new ui::EventCBListener(onCheckCallbackTimer, NULL));
		}
		m_btCbId = sceKernelCreateCallback("SceSettingBtDriverEventCallback", 0,
						   btCallback, this);
		sceBtRegisterCallback(m_btCbId, 0x200080ULL);
		m_wlanCbId = sceKernelCreateCallback("SceSettingWlanDriverEventCallback", 0,
						     wlanCallback, this);
		sceWlanRegisterCallback(m_wlanCbId, 0);
		if (m_wwan == NULL) {
			m_wwan = new FlightModeWwanHelper();
			m_wwan->init();
		}
	}

	/* 0x810c2800 */
	virtual ~FlightModeJob()
	{
		if (m_widget != NULL)
			m_widget->KillTimer(0x02000000);
		if (m_btCbId > 0) {
			sceBtUnregisterCallback(m_btCbId);
			sceKernelDeleteCallback(m_btCbId);
		}
		if (m_wlanCbId > 0) {
			sceWlanUnregisterCallback(m_wlanCbId);
			sceKernelDeleteCallback(m_wlanCbId);
		}
		if (m_wwan != NULL) {
			m_wwan->term();
			delete m_wwan;
			m_wwan = NULL;
		}
	}

	/* 0x810c2a1c */
	virtual int Run()
	{
		m_mutex.Lock();
		SceInt32 cfg = sceBtGetConfiguration();
		if (cfg < 0) {
			m_mutex.Unlock();
			return cfg;
		}
		SceInt32 mode = (m_newValue[0] == '1') ? 3 : 2;
		SceInt32 ret = sceBtSetConfiguration(mode);
		if (ret < 0) {
			m_mutex.Unlock();
			return ret;
		}
		bool waitBt = (mode == 3) ? ((cfg & 9) != 0) : ((cfg & 0x80) != 0);
		if (waitBt) {
			if (m_cond.Wait(20000) != 0) {
				m_mutex.Unlock();
				return (SceInt32)0x801008E0u;
			}
			if (m_cond.m_result < 0) {
				SceInt32 err = m_cond.m_result;
				m_mutex.Unlock();
				return err;
			}
		}
		m_mutex.Unlock();

		m_mutex.Lock();
		mode = (m_newValue[0] == '1') ? 3 : 2;
		ret = sceWlanSetConfiguration(mode);
		if (ret != 0) {
			m_mutex.Unlock();
			return ret;
		}
		if (m_cond.Wait(80000) != 0) {
			sceWlanGetConfiguration();
			m_mutex.Unlock();
			return (SceInt32)0x801008E0u;
		}
		if (m_cond.m_result != 0) {
			m_mutex.Unlock();
			return (SceInt32)0x801008E2u;
		}
		m_mutex.Unlock();

		int isFlight = (m_newValue[0] == '1') ? 1 : 0;
		if (m_wwan != NULL && m_wwan->m_enabled != 0) {
			ret = sceTelephonyInternalSetFlightMode(isFlight);
			if (ret != 0)
				return ret;
		}
		return SceShellUtil_96BBF91B(isFlight);
	}

	/* 0x810c2b68 */
	virtual void Finish(int result)
	{
		if (m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_dialogId);
			m_dialogId = -1;
		}
		unlockInput(SceSystemSettingsCore_5666E5C5());
		if (result == 0) {
			scePowerCancelRequest();
			sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
			return;
		}
		common::SharedPtr<job::JobItem> errJob(new FlightModeErrorJob(m_widget, result));
		job::JobQueue::default_queue->Enqueue(errJob);
	}

	ui::Widget *m_widget;
	const char *m_newValue;
	SceInt32 m_dialogId;
	SceUID m_btCbId;
	SceUID m_wlanCbId;
	thread::Mutex m_mutex;
	FlightModeCond m_cond;
	FlightModeWwanHelper *m_wwan;
};

/* 0x810c25a4 */
void onDatetimeAuthDone(SceInt32 result)
{
	if (result == 0)
		UIManager::open("datetime_settings.xml", NULL, 0);
}

/* 0x810c2630 */
void onSystemAuthComplete(SceInt32 result, void *userData)
{
	Plugin::UnloadAsync("auth_plugin", NULL, 0);
	void (*cb)(SceInt32) = (void (*)(SceInt32))userData;
	if (cb != NULL)
		cb(result);
}

/* 0x810c25ba */
void onSystemAuthPluginLoaded(Plugin *plugin)
{
	Plugin::Argument arg = plugin->GetArg("type", NULL);
	SceInt32 type = (SceInt32)arg;
	AuthInterfaceStartFn *iface = (AuthInterfaceStartFn *)plugin->GetInterface(1);
	(*iface)(type, 2, onSystemAuthComplete, plugin->m_param);
}

/* 0x810c1f9c */
SceInt32 onSystemSettingsCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return (SceInt32)0x80100801u;

	if (UIManager::isStandaloneMode()) {
		*visible = (sce_paf_strcmp(elementId, "psn_settings") == 0 ||
			    sce_paf_strcmp(elementId, "debug_settings") == 0);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "framework_test") == 0 ||
	    sce_paf_strcmp(elementId, "sandbox_settings") == 0 ||
	    sce_paf_strcmp(elementId, "spacer0") == 0) {
		*visible = false;
		return 0;
	}

	if (sce_paf_strcmp(elementId, "flight_mode") == 0 && system::Model::GetType() == 1) {
		*visible = false;
		return 0;
	}

	if (sce_paf_strcmp(elementId, "location_settings") == 0 && system::Model::GetType() == 1) {
		*visible = false;
		return 0;
	}

	if (sce_paf_strcmp(elementId, "security_settings") == 0) {
		*visible = (system::Model::GetType() != 1);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "debug_settings") == 0) {
		if (vshSblUtMgrHasComTestFlag() != 0 || vshSblUtMgrHasStoreFlag() != 0) {
			*visible = true;
		} else {
#if FW_TYPE_CEX
			DebugMenuGestureListener *gl =
				(DebugMenuGestureListener *)s_debugGestureListener.get();
			*visible = (s_allowDebug && gl != NULL && gl->m_unlocked);
#else
			*visible = true;
#endif
		}
		return 0;
	}

	if (sce_paf_strncmp(elementId, "idu_settings", sce_paf_strlen("idu_settings")) == 0) {
		*visible = (vshSysconIsIduMode() != 0);
		return 0;
	}

	*visible = true;
	return 0;
}

/* 0x810c2162 */
SceInt32 onSystemSettingsPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801u;

	if (sce_paf_strncmp(elementId, "flight_mode", sce_paf_strlen("flight_mode")) == 0) {
		sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
		lockInput(SceSystemSettingsCore_5666E5C5());
		Plugin *plugin = Plugin::Find("system_settings_plugin");
		if (plugin == NULL)
			return 0;

		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = plugin;
		param.text = plugin->GetString(IDParam("", 0x632B6733u));
		param.layout = SceCommonGuiDialog_2A68B4A4;
		SceInt32 dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

		common::SharedPtr<job::JobItem> job(
			new FlightModeJob(widget->m_parent, newValue, dialogId));
		job::JobQueue::default_queue->Enqueue(job);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "datetime_settings") == 0) {
		SceInt32 restrictMode = 0;
		SceInt32 ret = SceSystemSettingsCore_51A8F9FA()->getInt(
			"/CONFIG/SECURITY/PARENTAL/restrict_mode", &restrictMode);
		if (ret != 0)
			return ret;
		if (restrictMode > 0) {
			Plugin::InitParam param;
			param.name = "auth_plugin";
			param.caller_name = "system_settings_plugin";
			param.set_param_func = AuthPluginPreInit;
			param.init_func = AuthPluginInit;
			param.start_func = AuthPluginStart;
			param.stop_func = AuthPluginStop;
			param.exit_func = AuthPluginTerm;
			param.resource_file = "vs0:vsh/common/auth_plugin.rco";
			param.draw_priority = 100;
			param.param = (void *)onDatetimeAuthDone;
			param.arguments["type"] = Plugin::Argument(0);
			Plugin::LoadAsync(param, onSystemAuthPluginLoaded, 0);
			return (SceInt32)0x8010084Cu;
		}
		return 0;
	}

	if (sce_paf_strcmp(elementId, "security_settings") == 0 ||
	    sce_paf_strcmp(elementId, "parental_controls") == 0) {
		if (Plugin::Find("auth_plugin") == NULL) {
			Plugin::InitParam param;
			param.name = "auth_plugin";
			param.caller_name = "system_settings_plugin";
			param.set_param_func = AuthPluginPreInit;
			param.init_func = AuthPluginInit;
			param.start_func = AuthPluginStart;
			param.stop_func = AuthPluginStop;
			param.exit_func = AuthPluginTerm;
			param.resource_file = "vs0:vsh/common/auth_plugin.rco";
			param.draw_priority = 100;
			Plugin::LoadAsync(param, onSystemAuthPluginLoaded, 0);
		}
		return (SceInt32)0x8010084Cu;
	}

	return 0;
}

#if FW_TYPE_CEX
/* 0x810c212a */
void onSystemSettingsPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	if (s_allowDebug)
		inputdevice::AddInputListener(s_debugGestureListener);
}

/* 0x810c2146 */
void onSystemSettingsPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	if (s_allowDebug)
		inputdevice::DelInputListener(s_debugGestureListener);
}
#endif

static UIManagerCallbacks s_callbacks = {
	NULL,
#if FW_TYPE_CEX
	onSystemSettingsPageActivate,
	onSystemSettingsPageDeactivate,
#else
	NULL,
	NULL,
#endif
	onSystemSettingsCheckVisible,
	NULL,
	NULL,
	onSystemSettingsPress,
	NULL,
	NULL
};

} /* anonymous namespace */

/* 0x810c1cba */
void systemSettingsPluginInit(Plugin *plugin)
{
	plugin->SetInterface(1, &s_callbacks);
#if FW_TYPE_CEX
	s_allowDebug = (sceSblQafMgrIsAllowMinimumDebugMenuDisplay() != 0);
#endif
}

#if FW_TYPE_CEX
/* 0x810c1ce2 */
void systemSettingsPluginStart(Plugin *plugin)
{
	(void)plugin;
	s_debugGestureListener = common::SharedPtr<inputdevice::InputListener>(
		new DebugMenuGestureListener());
}

/* 0x810c1f1a */
void systemSettingsPluginStop(Plugin *plugin)
{
	(void)plugin;
	s_debugGestureListener.reset();
}
#endif

void systemSettingsPluginExit(Plugin *plugin)
{
	(void)plugin;
}
