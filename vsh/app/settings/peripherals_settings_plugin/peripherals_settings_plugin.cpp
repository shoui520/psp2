/*
 * SceSettings peripherals_settings_plugin (0x810617c6..0x810639d6 CEX):
 * Peripherals settings (wireless controller port assign, vibration,
 * BD remote control registration, external keyboard settings).
 */
#include "peripherals_settings_plugin.h"

#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <appmgr.h>
#include <driver/bt.h>
#include <driver/bt_event.h>
#include <driver/bt_registered.h>
#include <vshbridge.h>
#include <ime/ime.h>
#include <inputdevice/pad.h>
#include <system/system.h>
#include <common/encoded_string.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_plane.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <common_gui_dialog/common_gui_dialog.h>
#include <ui_manager/ui_manager.h>
#include <element_types.h>

extern "C" {
int32_t _sceAppMgrGetAppState(SceAppMgrAppState *appState, SceSize len, uint32_t version);
const char *SceSystemSettingsCore_0277BC7A(void);
int32_t *SceSystemSettingsCore_5666E5C5(void);
}

using namespace paf;

#define RCO_ID_MENUITEM_VALUE                  0x4C5DFE96u
#define RCO_TEX_DS4_COLOR_BASE                 0x08B70932u
#define RCO_TEX_DS4_COLOR                      0x46757D64u
#define RCO_MSG_WAIT                           0x632B6733u
#define RCO_MSG_BD_REMOCON_PAIR_GUIDE          0xCD9DDA5Cu
#define RCO_MSG_BD_REMOCON_REGISTERED          0xBE4F2280u
#define RCO_MSG_ERR_BT_CONNECT                 0x165439C8u
#define RCO_MSG_ERR_BT_DEVICE_OVER             0x240A5F0Au
#define RCO_MSG_ERR_BT_CONNECT_TIMEOUT         0x2643FD75u
#define RCO_MSG_ERR_BT_NO_SUPPORTED_PROFILE    0x6D350B5Eu
#define RCO_MSG_ERR_BT_WRONG_PASSKEY_CANCELLED 0xEC65CF7Eu

#define BD_REMOCON_VID 0x054Cu
#define BD_REMOCON_PID 0x0306u

namespace {

class ControllerOverlayWatcher;
class BdRemoconRegister;

int32_t s_selectedPort = -1;
BdRemoconRegister *s_bdRemoconRegister = NULL;
ControllerOverlayWatcher *s_overlayWatcher = NULL;
BdRemoconRegister *s_activeBdRemocon = NULL;
int32_t s_bdRemoconState = 0;

/* 0x81062730..0x810627f8 */
class ControllerOverlayWatcher {
public:
	__attribute__((noinline)) ControllerOverlayWatcher()
		: m_isSystemUiOverlaid(false)
	{
	}

	__attribute__((noinline)) void start(ui::Scene *scene)
	{
		scene->SetTimerListener(0x02000000, 100.0f,
					new ui::EventCBListener(onTimer, this));
	}

	static void onTimer(int32_t eventId, ui::Handler *handler,
			    ui::Event *event, void *userdata)
	{
		(void)eventId;
		(void)handler;
		(void)event;
		ControllerOverlayWatcher *self =
			static_cast<ControllerOverlayWatcher *>(userdata);
		SceAppMgrAppState state;
		sce_paf_memset(&state, 0, sizeof(state));
		if (_sceAppMgrGetAppState(&state, sizeof(state), 0x03650000) == 0) {
			bool overlaid = (state.isSystemUiOverlaid == 1);
			if (self->m_isSystemUiOverlaid != overlaid) {
				self->m_isSystemUiOverlaid = overlaid;
				if (!overlaid) {
					ScePafMisc_57080F75(0);
					UIManager::backToPage(NULL, false);
				}
			}
		}
	}

	bool m_isSystemUiOverlaid;
};

/* 0x810627f8..0x810639d4 */
class BdRemoconRegister {
public:
	__attribute__((noinline)) explicit BdRemoconRegister(Plugin *plugin)
		: m_plugin(plugin)
		, m_callbackId(0)
		, m_dialogId(0)
		, m_targetMac(0)
	{
	}

	__attribute__((noinline)) ~BdRemoconRegister()
	{
		if (s_activeBdRemocon != NULL)
			s_activeBdRemocon = NULL;
	}

	__attribute__((noinline)) void cleanup()
	{
		ui::Scene *scene = m_plugin->PageRoot(IDParam(string("peripherals_settings")));
		if (scene != NULL) {
			if (scene->m_map_t_listener.find(0x02000000) !=
			    scene->m_map_t_listener.end()) {
				scene->KillTimer(0x02000000);
			}
			if (scene->m_map_t_listener.find(0x02000001) !=
			    scene->m_map_t_listener.end()) {
				scene->KillTimer(0x02000001);
			}
		}
		sceBtUnregisterCallback(m_callbackId);
		sceKernelDeleteCallback(m_callbackId);
		m_targetMac = 0;
		s_bdRemoconState = 0;
	}

	__attribute__((noinline)) void showErrorCode(SceInt32 errorCode);
	__attribute__((noinline)) void startInquiry();
	__attribute__((noinline)) void showErrorMessage(const IDParam &msgId);
	__attribute__((noinline)) void start();
	__attribute__((noinline)) void showRegisteredDialog();
	__attribute__((noinline)) void startConnect();

	static void onCheckCallbackTimer(int32_t eventId, ui::Handler *handler,
					 ui::Event *event, void *userdata)
	{
		(void)eventId;
		(void)handler;
		(void)event;
		(void)userdata;
		sceKernelCheckCallback();
	}

	static void onRegisteredTimer(int32_t eventId, ui::Handler *handler,
				      ui::Event *event, void *userdata)
	{
		(void)eventId;
		(void)handler;
		(void)event;
		(void)userdata;
		SceCommonGuiDialog_BC311DC0(s_activeBdRemocon->m_dialogId);
		s_activeBdRemocon->cleanup();
	}

	static int onBtDriverEvent(int notifyId, int notifyCount, int notifyArg, void *common);

	Plugin *m_plugin;
	SceUID m_callbackId;
	SceInt32 m_dialogId;
	uint64_t m_targetMac;
};

/* 0x81280e7c */
class BdRemoconErrorCodeDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
	}
};

/* 0x81280e90 */
class BdRemoconErrorMsgDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
	}
};

/* 0x81280e54 */
class BdRemoconInquiryCancelHandler : public CommonGuiDialogHandler {
public:
	explicit BdRemoconInquiryCancelHandler(BdRemoconRegister *owner)
		: m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceInt32 ret = sceBtStopInquiry();
		if (ret < 0) {
			m_owner->showErrorCode(ret);
			return;
		}
		s_bdRemoconState = 4;
		SceCommonGuiDialog_BC311DC0(value);

		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = m_owner->m_plugin;
		param.text = m_owner->m_plugin->GetString(IDParam(RCO_MSG_WAIT));
		param.layout = SceCommonGuiDialog_2A68B4A4;
		m_owner->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	}

	BdRemoconRegister *m_owner;
};

/* 0x81280e68 */
class BdRemoconConnectCancelHandler : public CommonGuiDialogHandler {
public:
	BdRemoconConnectCancelHandler(uint64_t mac, BdRemoconRegister *owner)
		: m_mac(mac)
		, m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		SceInt32 ret = sceBtStartDisconnect((uint32_t)(m_mac & 0xFFFFFFFFu),
						    (uint32_t)(m_mac >> 32));
		if (ret < 0) {
			m_owner->showErrorCode(ret);
		} else {
			s_bdRemoconState = 4;
		}
	}

	uint64_t m_mac;
	BdRemoconRegister *m_owner;
};

/* 0x81280ea4 */
class BdRemoconRegisteredDialogHandler : public CommonGuiDialogHandler {
public:
	explicit BdRemoconRegisteredDialogHandler(BdRemoconRegister *owner)
		: m_owner(owner)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		m_owner->cleanup();
	}

	BdRemoconRegister *m_owner;
};

void BdRemoconRegister::showErrorCode(SceInt32 errorCode)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	CommonGuiMessageDialogParam param(errorCode);
	param.resourcePlugin = m_plugin;
	param.buttonCount = 1;
	param.defaultButton = 1;
	param.handler = new BdRemoconErrorCodeDialogHandler();
	SceCommonGuiDialog_20B141F1(&param);
	cleanup();
}

void BdRemoconRegister::startInquiry()
{
	SceInt32 ret = sceBtStartInquiry();
	if (ret < 0) {
		showErrorCode(ret);
		return;
	}

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(RCO_MSG_BD_REMOCON_PAIR_GUIDE));
	param.layout = SceCommonGuiDialog_EF7F04DD;
	param.handler = new BdRemoconInquiryCancelHandler(this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	s_bdRemoconState = 1;
}

void BdRemoconRegister::showErrorMessage(const IDParam &msgId)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = m_plugin;
	param.title.format = m_plugin->GetString(msgId);
	if (msgId.GetIDHash() == IDParam(RCO_MSG_ERR_BT_DEVICE_OVER).GetIDHash())
		param.title.args.push_back(wstring(L"32"));
	param.buttonCount = 0;
	param.defaultButton = 0;
	param.handler = new BdRemoconErrorMsgDialogHandler();
	SceCommonGuiDialog_20B141F1(&param);
	cleanup();
}

void BdRemoconRegister::start()
{
	s_activeBdRemocon = this;
	m_targetMac = 0;
	s_bdRemoconState = 0;
	m_callbackId = sceKernelCreateCallback("SceSettingBtDriverEvent", 0,
					       onBtDriverEvent, NULL);

	ui::Scene *scene = m_plugin->PageRoot(IDParam(string("peripherals_settings")));
	if (scene != NULL) {
		scene->SetTimerListener(0x02000000, 100.0f,
					new ui::EventCBListener(onCheckCallbackTimer, NULL));
	}

	SceInt32 ret = sceBtRegisterCallback(m_callbackId, 0x66ULL);
	if (ret < 0) {
		showErrorCode(ret);
		return;
	}

	SceBtRegisteredInfo regList[32];
	SceInt32 count = sceBtGetRegisteredInfo(0, regList, 32);
	if (count < 0) {
		showErrorCode(count);
		return;
	}

	if (count == 32) {
		showErrorMessage(IDParam(RCO_MSG_ERR_BT_DEVICE_OVER));
		return;
	}

	for (SceInt32 i = 0; i < count; ++i) {
		if (regList[i].vid == BD_REMOCON_VID && regList[i].pid == BD_REMOCON_PID) {
			uint64_t mac;
			sce_paf_memcpy(&mac, regList[i].mac, sizeof(mac));
			if (sceBtGetConnectingInfo(mac) != 1) {
				ret = sceBtStartDisconnect((uint32_t)(mac & 0xFFFFFFFFu),
							   (uint32_t)(mac >> 32));
				if (ret < 0) {
					showErrorCode(ret);
					return;
				}
				lockInput(SceSystemSettingsCore_5666E5C5());
				m_targetMac = mac;
				s_bdRemoconState = 3;
				return;
			}
		}
	}

	startInquiry();
}

void BdRemoconRegister::showRegisteredDialog()
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(RCO_MSG_BD_REMOCON_REGISTERED));
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new BdRemoconRegisteredDialogHandler(this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	ui::Scene *scene = m_plugin->PageRoot(IDParam(string("peripherals_settings")));
	if (scene != NULL) {
		scene->SetTimerListener(0x02000001, 3000.0f,
					new ui::EventCBListener(onRegisteredTimer, NULL));
	}
}

void BdRemoconRegister::startConnect()
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	param.text = m_plugin->GetString(IDParam(RCO_MSG_WAIT));
	param.layout = SceCommonGuiDialog_F8B2D7E1;
	param.handler = new BdRemoconConnectCancelHandler(m_targetMac, this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	SceInt32 ret = sceBtStartConnect((uint32_t)(m_targetMac & 0xFFFFFFFFu),
					 (uint32_t)(m_targetMac >> 32));
	if (ret < 0)
		showErrorCode(ret);
}

int BdRemoconRegister::onBtDriverEvent(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	(void)common;

	SceBtEvent events[2];
	SceInt32 numEvents;
	do {
		numEvents = sceBtReadEvent(events, 2);
		for (SceInt32 i = 0; i < numEvents; ++i) {
			uint8_t evId = events[i].id;
			if (evId == 1) {
				char nameBuf[121];
				nameBuf[0] = '\0';
				sce_paf_memset(nameBuf + 1, 0, sizeof(nameBuf) - 1);
				uint64_t evMac =
					((uint64_t)events[i].mac1 << 32) | events[i].mac0;
				numEvents = sceBtGetDeviceName(evMac, nameBuf);
				uint32_t cod = events[i].argument;

				common::EncodedString enc;
				ScePafMisc_E13019F7(&enc, nameBuf, common::EncodedString::Encoding_Utf8);
				bool isBdRemote =
					(sce_paf_strcmp(ScePafMisc_A7C6AF5C(&enc), "BD Remote Control") == 0);
				ScePafMisc_B45A7521(&enc);

				if (isBdRemote && (cod & 0x1F00u) == 0x0500u) {
					numEvents = sceBtStopInquiry();
					if (numEvents < 0) {
						s_activeBdRemocon->showErrorCode(numEvents);
						break;
					}
					s_activeBdRemocon->m_targetMac =
						((uint64_t)events[i].mac1 << 32) | events[i].mac0;
					s_bdRemoconState = 2;
				}
			} else if (evId == 2) {
				if (s_bdRemoconState == 2)
					s_activeBdRemocon->startConnect();
				if (s_bdRemoconState == 4) {
					s_activeBdRemocon->cleanup();
					SceCommonGuiDialog_BC311DC0(s_activeBdRemocon->m_dialogId);
					break;
				}
			} else if (evId == 5) {
				uint64_t mac = ((uint64_t)events[i].mac1 << 32) | events[i].mac0;
				if (mac == s_activeBdRemocon->m_targetMac) {
					SceCommonGuiDialog_BC311DC0(s_activeBdRemocon->m_dialogId);
					uint8_t result = events[i].status;
					switch (result) {
					case 5:
					case 6:
					case 8:
						s_activeBdRemocon->showErrorMessage(
							IDParam(RCO_MSG_ERR_BT_WRONG_PASSKEY_CANCELLED));
						break;
					case 4:
						s_activeBdRemocon->showErrorMessage(
							IDParam(RCO_MSG_ERR_BT_CONNECT_TIMEOUT));
						break;
					case 15:
						s_activeBdRemocon->showRegisteredDialog();
						break;
					default:
						if (result == 0) {
							if (events[i].argument == 0) {
								s_activeBdRemocon->showErrorMessage(
									IDParam(RCO_MSG_ERR_BT_NO_SUPPORTED_PROFILE));
							} else {
								s_activeBdRemocon->showRegisteredDialog();
							}
						} else {
							s_activeBdRemocon->showErrorMessage(
								IDParam(RCO_MSG_ERR_BT_CONNECT));
						}
						break;
					}
					break;
				}
			} else if (evId == 6) {
				uint64_t mac = ((uint64_t)events[i].mac1 << 32) | events[i].mac0;
				if (mac == s_activeBdRemocon->m_targetMac) {
					if (s_bdRemoconState == 3) {
						unlockInput(SceSystemSettingsCore_5666E5C5());
						s_bdRemoconState = 0;
						s_activeBdRemocon->m_targetMac = 0;
						s_activeBdRemocon->startInquiry();
						break;
					}
					if (s_bdRemoconState == 4) {
						s_activeBdRemocon->cleanup();
						SceCommonGuiDialog_BC311DC0(s_activeBdRemocon->m_dialogId);
						break;
					}
				}
			}
		}
	} while (numEvents >= 2 || numEvents == (SceInt32)0x802F0C04);
	return 0;
}

void onEmptyPageEvent(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
}

void onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	if (sce_paf_strcmp(SceSystemSettingsCore_0277BC7A(), "controller_settings") == 0) {
		if (s_overlayWatcher == NULL)
			s_overlayWatcher = new ControllerOverlayWatcher();
		s_overlayWatcher->start(page);
	}
}

void onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)type;
	(void)page;
	if (sce_paf_strcmp(pageId, "controller_settings") == 0)
		ScePafMisc_57080F75(0);
}

SceInt32 onCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return (SceInt32)0x80100801;

	if (sce_paf_strcmp(elementId, "wireless_controller") == 0) {
		if (system::Model::GetType() == 0) {
			*visible = false;
			return 0;
		}
	}

	if (sce_paf_strcmp(elementId, "id_controller_assign") == 0) {
		if (system::Model::GetType() == 1 && s_selectedPort > 0) {
			ScePafMisc_57080F75(s_selectedPort);
			*visible = true;
		} else {
			*visible = false;
		}
		return 0;
	}

	if (sce_paf_strcmp(elementId, "bd_remocon_register") == 0) {
		if (system::Model::GetType() != 1) {
			*visible = false;
			return 0;
		}
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_input_mode1") == 0) {
		int32_t kbType = 0;
		sceImeConfigGet(0, 5, &kbType);
		if (kbType != 23) {
			*visible = false;
			return 0;
		}
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_input_mode2") == 0) {
		int32_t kbType = 0;
		sceImeConfigGet(0, 5, &kbType);
		if (kbType != 20) {
			*visible = false;
			return 0;
		}
	}

	*visible = true;
	return 0;
}

SceInt32 onPreCreate(const char *elementId, Element *element)
{
	if (elementId == NULL || element == NULL)
		return (SceInt32)0x80100801;

	if (sce_paf_strcmp(elementId, "id_controller_assign") == 0) {
		char buf[2];
		buf[0] = '\0';
		buf[1] = '\0';
		sce_paf_snprintf(buf, sizeof(buf), "%d", s_selectedPort);
		SceAppSettings_736A13B1(element, buf);
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_type") == 0) {
		int32_t val = 0;
		sceImeConfigGet(0, 5, &val);
		char buf[3];
		buf[0] = '\0';
		buf[1] = '\0';
		buf[2] = '\0';
		sce_paf_snprintf(buf, sizeof(buf), "%d", val);
		SceAppSettings_736A13B1(element, buf);
		if ((ScePafMisc_C51EF81D() & 1) != 0)
			SceAppSettings_5FD4997E(element, "min_width", "775");
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_input_mode1") == 0) {
		int32_t val = 0;
		sceImeConfigGet(0, 6, &val);
		char buf[2];
		buf[0] = '\0';
		buf[1] = '\0';
		sce_paf_snprintf(buf, sizeof(buf), "%d", val);
		SceAppSettings_736A13B1(element, buf);
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_input_mode2") == 0) {
		int32_t val = 0;
		sceImeConfigGet(0, 7, &val);
		char buf[2];
		buf[0] = '\0';
		buf[1] = '\0';
		sce_paf_snprintf(buf, sizeof(buf), "%d", val);
		SceAppSettings_736A13B1(element, buf);
	}

	if (sce_paf_strcmp(elementId, "id_keyrepeat_delay") == 0) {
		int32_t val = 0;
		sceImeConfigGet(0, 8, &val);
		char buf[2];
		buf[0] = '\0';
		buf[1] = '\0';
		sce_paf_snprintf(buf, sizeof(buf), "%d", val);
		SceAppSettings_736A13B1(element, buf);
	}

	if (sce_paf_strcmp(elementId, "id_keyrepeat_rate") == 0) {
		int32_t val = 0;
		sceImeConfigGet(0, 9, &val);
		char buf[2];
		buf[0] = '\0';
		buf[1] = '\0';
		sce_paf_snprintf(buf, sizeof(buf), "%d", val);
		SceAppSettings_736A13B1(element, buf);
	}

	return 0;
}

SceInt32 onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801;

	if (sce_paf_strcmp(elementId, "id_controller_assign") == 0 &&
	    inputdevice::pad::GetPortType(s_selectedPort) == 2) {
		ui::Widget *valWidget = widget->FindChild(IDParam(RCO_ID_MENUITEM_VALUE), 0);
		if (valWidget != NULL) {
			math::v4 valPos(499.0f, 0.0f, 0.0f, 0.0f);
			valWidget->SetPos(valPos);

			ui::Plane *basePlane = new ui::Plane(widget, NULL);
			if (basePlane != NULL) {
				basePlane->SetName(string("DS4ColorBase"));
				math::v4 size(106.0f, 42.0f, 0.0f, 0.0f);
				math::v4 pos(288.0f, 0.0f, 0.0f, 0.0f);
				basePlane->SetSize(size);
				basePlane->SetPos(pos);

				intrusive_ptr<graph::Surface> baseTex =
					Plugin::Find("peripherals_settings_plugin")
						->GetTexture(IDParam(RCO_TEX_DS4_COLOR_BASE));
				if (baseTex.get() != NULL) {
					basePlane->SetTexture(baseTex);
					ui::Plane *colorPlane = new ui::Plane(widget, NULL);
					if (colorPlane != NULL) {
						colorPlane->SetName(string("DS4Color"));
						colorPlane->SetSize(size);
						colorPlane->SetPos(pos);

						intrusive_ptr<graph::Surface> colorTex =
							Plugin::Find("peripherals_settings_plugin")
								->GetTexture(IDParam(RCO_TEX_DS4_COLOR));
						if (colorTex.get() != NULL) {
							switch (s_selectedPort) {
							case 1: {
								math::v4 c(51.0f / 255.0f,
									   117.0f / 255.0f,
									   214.0f / 255.0f, 1.0f);
								colorPlane->SetColor(c);
								break;
							}
							case 2: {
								math::v4 c(227.0f / 255.0f,
									   74.0f / 255.0f,
									   50.0f / 255.0f, 1.0f);
								colorPlane->SetColor(c);
								break;
							}
							case 3: {
								math::v4 c(44.0f / 255.0f,
									   168.0f / 255.0f,
									   82.0f / 255.0f, 1.0f);
								colorPlane->SetColor(c);
								break;
							}
							case 4: {
								math::v4 c(191.0f / 255.0f,
									   69.0f / 255.0f,
									   195.0f / 255.0f, 1.0f);
								colorPlane->SetColor(c);
								break;
							}
							default:
								break;
							}
							colorPlane->SetTexture(colorTex);
						}
					}
				}
			}
		}
	}

	if (sce_paf_strcmp(elementId, "list_item_value_1") == 0 ||
	    sce_paf_strcmp(elementId, "list_item_value_2") == 0 ||
	    sce_paf_strcmp(elementId, "list_item_value_3") == 0 ||
	    sce_paf_strcmp(elementId, "list_item_value_4") == 0) {
		int32_t port = 0;
		if (sce_paf_strcmp(elementId, "list_item_value_1") == 0)
			port = 1;
		if (sce_paf_strcmp(elementId, "list_item_value_2") == 0)
			port = 2;
		if (sce_paf_strcmp(elementId, "list_item_value_3") == 0)
			port = 3;
		if (sce_paf_strcmp(elementId, "list_item_value_4") == 0)
			port = 4;

		if (inputdevice::pad::GetPortType(port) == 2) {
			ui::Plane *basePlane = new ui::Plane(widget->m_parent, NULL);
			if (basePlane != NULL) {
				basePlane->SetName(string("DS4ColorBase"));
				math::v4 size(106.0f, 42.0f, 0.0f, 0.0f);
				math::v4 pos(0.0f, 0.0f, 0.0f, 0.0f);
				basePlane->SetSize(size);
				basePlane->SetPos(pos);

				intrusive_ptr<graph::Surface> baseTex =
					Plugin::Find("peripherals_settings_plugin")
						->GetTexture(IDParam(RCO_TEX_DS4_COLOR_BASE));
				if (baseTex.get() != NULL) {
					basePlane->SetTexture(baseTex);
					ui::Plane *colorPlane =
						new ui::Plane(widget->m_parent, NULL);
					if (colorPlane != NULL) {
						colorPlane->SetName(string("DS4Color"));
						colorPlane->SetSize(size);
						colorPlane->SetPos(pos);

						intrusive_ptr<graph::Surface> colorTex =
							Plugin::Find("peripherals_settings_plugin")
								->GetTexture(IDParam(RCO_TEX_DS4_COLOR));
						if (colorTex.get() != NULL) {
							if (sce_paf_strcmp(elementId, "list_item_value_1") == 0) {
								math::v4 c(54.0f / 255.0f,
									   148.0f / 255.0f,
									   1.0f, 1.0f);
								colorPlane->SetColor(c);
							} else if (sce_paf_strcmp(elementId, "list_item_value_2") == 0) {
								math::v4 c(227.0f / 255.0f,
									   74.0f / 255.0f,
									   50.0f / 255.0f, 1.0f);
								colorPlane->SetColor(c);
							} else if (sce_paf_strcmp(elementId, "list_item_value_3") == 0) {
								math::v4 c(44.0f / 255.0f,
									   168.0f / 255.0f,
									   82.0f / 255.0f, 1.0f);
								colorPlane->SetColor(c);
							} else if (sce_paf_strcmp(elementId, "list_item_value_4") == 0) {
								math::v4 c(191.0f / 255.0f,
									   69.0f / 255.0f,
									   195.0f / 255.0f, 1.0f);
								colorPlane->SetColor(c);
							}
							colorPlane->SetTexture(colorTex);
						}
					}
				}
			}
		}
	}

	return 0;
}

SceInt32 onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801;

	if (sce_paf_strcmp(elementId, "wireless_controller") == 0) {
		s_selectedPort = inputdevice::pad::GetCurrPort();
		UIManager::open("peripherals_settings.xml", "controller_settings", 0);
	}

	if (sce_paf_strcmp(elementId, "id_controller_assign") == 0) {
		SceUInt8 newPort = (SceUInt8)sce_paf_atoi(newValue);
		SceInt32 ret = vshCtrlChangePortAssign((SceInt8)s_selectedPort, (SceInt8)newPort);
		if (ret < 0)
			return ret;
		ScePafMisc_57080F75(newPort);
		s_selectedPort = newPort;
		ret = UIManager::reloadElement("id_controller_assign", true);
		if (ret < 0)
			return ret;
	}

	if (sce_paf_strcmp(elementId, "id_controller_vibration_func") == 0) {
		SceInt32 val = sce_paf_atoi(newValue);
		SceInt32 ret = vshCtrlSetVibrationSetting(val);
		if (ret < 0)
			return ret;
	}

	if (sce_paf_strcmp(elementId, "bd_remocon_register") == 0) {
		if (s_bdRemoconRegister == NULL) {
			s_bdRemoconRegister =
				new BdRemoconRegister(Plugin::Find("peripherals_settings_plugin"));
		}
		s_bdRemoconRegister->start();
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_type") == 0) {
		SceInt32 val = sce_paf_atoi(newValue);
		sceImeConfigSet(0, 5, val);
		UIManager::reloadElement("id_keyboard_input_mode1", false);
		UIManager::reloadElement("id_keyboard_input_mode2", false);
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_input_mode1") == 0) {
		SceInt32 val = sce_paf_atoi(newValue);
		sceImeConfigSet(0, 6, val);
	}

	if (sce_paf_strcmp(elementId, "id_keyboard_input_mode2") == 0) {
		SceInt32 val = sce_paf_atoi(newValue);
		sceImeConfigSet(0, 7, val);
	}

	if (sce_paf_strcmp(elementId, "id_keyrepeat_delay") == 0) {
		SceInt32 val = sce_paf_atoi(newValue);
		sceImeConfigSet(0, 8, val);
	}

	if (sce_paf_strcmp(elementId, "id_keyrepeat_rate") == 0) {
		SceInt32 val = sce_paf_atoi(newValue);
		sceImeConfigSet(0, 9, val);
	}

	return 0;
}

SceInt32 onPostPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)newValue;
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801;
	return 0;
}

void onCustomEvent(SceAppMgrAppEvent *event)
{
	if (event->eventId == 0x10000003) {
		if (sce_paf_strcmp(SceSystemSettingsCore_0277BC7A(), "controller_settings") == 0) {
			ScePafMisc_57080F75(0);
			UIManager::backToPage(NULL, false);
		}
	}
}

struct PeripheralsSettingsPluginInterface {
	void (*onStartPageTransition)(const char *pageId, SceInt32 type, ui::Scene *page);
	void (*onPageActivate)(const char *pageId, SceInt32 type, ui::Scene *page);
	void (*onPageDeactivate)(const char *pageId, SceInt32 type, ui::Scene *page);
	SceInt32 (*onCheckVisible)(const char *elementId, bool *visible);
	SceInt32 (*onPreCreate)(const char *elementId, Element *element);
	SceInt32 (*onPostCreate)(const char *elementId, ui::Widget *widget);
	SceInt32 (*onPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	SceInt32 (*onPostPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	void (*onCustomEvent)(SceAppMgrAppEvent *event);
	void *onEvent2;
	void *onEvent3;
	void *onEvent4;
};

PeripheralsSettingsPluginInterface s_peripheralsSettingsInterface = {
	onEmptyPageEvent,
	onPageActivate,
	onPageDeactivate,
	onCheckVisible,
	onPreCreate,
	onPostCreate,
	onPress,
	onPostPress,
	onCustomEvent,
	NULL,
	NULL,
	NULL,
};

} /* namespace */

void peripheralsSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_peripheralsSettingsInterface);
}

void peripheralsSettingsPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_bdRemoconRegister != NULL) {
		delete s_bdRemoconRegister;
		s_bdRemoconRegister = NULL;
	}
}
