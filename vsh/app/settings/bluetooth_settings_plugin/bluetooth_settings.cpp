/*
 * Bluetooth settings plugin main controller (bluetooth_settings_plugin)
 */
#include "bluetooth_settings_plugin.h"
#include "system_settings_main.h"
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/encoded_string.h>
#include <system/system.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <locale_format/locale_format.h>
#include <data_accessor/data_accessor.h>

#define RCO_LIST_VIEW                     0x90531F74u
#define RCO_TMPL_BT_MENU_BASE             0xDFEA422Bu
#define RCO_BT_MENU_BASE                  0xD593DAACu
#define RCO_TMPL_MENUITEM_BUTTON          0x3A6BC21Fu
#define RCO_MENUITEM_BUTTON               0x224390D9u
#define RCO_MAIN_PAGE_BUTTON_BACK         0x4810335Bu
#define RCO_TMPL_BT_GUIDE_TEXT            0x661ECBA4u
#define RCO_BT_GUIDE_TEXT                 0x61CA77C1u
#define RCO_MENUITEM_CHECKBOX             0x86D6DE69u
#define RCO_MENUITEM_TITLE                0x2FBCDEAEu
#define RCO_MENUITEM_VALUE                0x4C5DFE96u
#define RCO_MENUITEM_ICON                 0x202F570Cu
#define RCO_MAIN_PAGE_TITLE_TEXT          0x857FDA14u
#define RCO_TMPL_BUSYINDICATOR            0x07DF6605u
#define RCO_BUSYINDICATOR                 0x1332D6FCu

#define RCO_MSG_CONNECTED                 0xDA7E42D0u
#define RCO_MSG_NOT_CONNECTED             0xBFDC7C76u
#define RCO_MSG_NOT_CONNECTED_NO_REG      0x3F059E52u
#define RCO_MSG_CONNECT_VB                0x663AD18Fu
#define RCO_MSG_DISCONNECT                0x8F0DAA67u
#define RCO_MSG_DELETE                    0xF1811D32u
#define RCO_MSG_OPERATE_TO_CONNECT        0x6CAFADE5u
#define RCO_MSG_WIRELESS_CONTROLLERS      0x942A6E2Du
#define RCO_MSG_BD_REMOTE                 0xDE911D67u
#define RCO_MSG_AUDIO_DEVICE              0x15A8E44Au
#define RCO_MSG_HID_DEVICE                0x034E35B9u
#define RCO_MSG_DS3_CONTROLLER            0xD2362A12u
#define RCO_MSG_DS4_CONTROLLER            0x41A5F13Fu
#define RCO_MSG_WAIT                      0x632B6733u
#define RCO_MSG_UNKNOWN                   0xB8A55B5Eu
#define RCO_MSG_ENTER_PASSKEY             0x8DE3F0DBu
#define RCO_MSG_ENTER_PASSKEY_ON_DEV      0xB4C9C269u
#define RCO_MSG_CONFIRM_PASSKEY           0x3B713172u
#define RCO_MSG_CONFIRM_REGISTER          0x6B548FCBu

#define RCO_TEX_ICON_PC                   0x46C0B5EDu
#define RCO_TEX_ICON_PHONE                0xDBA1D01Cu
#define RCO_TEX_ICON_HEADSET              0xDD569DDEu
#define RCO_TEX_ICON_SPEAKER              0x6DAAFE81u
#define RCO_TEX_ICON_MOUSE                0xE8F9533Au
#define RCO_TEX_ICON_KEYBOARD             0x124945B2u
#define RCO_TEX_ICON_PRINTER              0x5C6CBBB2u
#define RCO_TEX_ICON_CONTROLLER           0xB637AD02u
#define RCO_TEX_ICON_BD_REMOTE            0x3AEC463Eu
#define RCO_TEX_STATUS_BASE               0xA6C087BDu
#define RCO_TEX_STATUS_CONNECTED          0xA4C6091Au
#define RCO_TEX_STATUS_DISCONNECTED       0x8C05C704u
#define RCO_TEX_AUDIO_STREAM_ON           0x2B24D25Bu
#define RCO_TEX_AUDIO_STREAM_OFF          0xB03F173Cu

static BluetoothSettings *g_bt_settings = NULL;
static int32_t g_bt_enabled = 0;
static BtDeviceList g_found_devices;
static BtDeviceList g_saved_devices;
static int32_t g_bt_state = BT_STATE_IDLE;
static paf::list<SceBtEvent *> g_event_queue;
static bool g_resume_pending = false;

static BluetoothDialog *g_bt_dialog = NULL;
static paf::thread::RMutex *g_bt_mutex = NULL;
static Element *g_bt_enable_element = NULL;
static const char *g_disconnecting_id = NULL;

static void btCbPageInit(const char *page_id, SceInt32 flag, paf::ui::Scene *page)
{
	g_bt_settings->onPageInit(page_id, flag, page);
}

static void btCbPageOpen(const char *page_id, SceInt32 is_back, paf::ui::Scene *page)
{
	g_bt_settings->onPageOpen(page_id, is_back, page);
}

static void btCbPageClose(const char *page_id, SceInt32 flag, paf::ui::Scene *page)
{
	g_bt_settings->onPageClose(page_id, flag, page);
}

static SceInt32 btCbCheckVisible(const char *id, bool *visible)
{
	if (id == NULL || visible == NULL)
		return 0x80100801;
	return g_bt_settings->onCheckVisible(id, visible);
}

static SceInt32 btCbInitElement(const char *id, Element *element)
{
	if (id == NULL || element == NULL)
		return 0x80100801;
	return g_bt_settings->onInitElement(id, element);
}

static SceInt32 btCbInitWidget(const char *id, paf::ui::Widget *widget)
{
	if (id == NULL || widget == NULL)
		return 0x80100801;
	return g_bt_settings->onInitWidget(id, widget);
}

static SceInt32 btCbElementClick(const char *id, const char *value, paf::ui::Widget *widget)
{
	if (id == NULL || widget == NULL)
		return 0x80100801;
	return g_bt_settings->onElementClick(id, value, widget);
}

static SceInt32 btCbValueChanged(const char *id, const char *value, paf::ui::Widget *widget)
{
	if (id == NULL || widget == NULL)
		return 0x80100801;
	return g_bt_settings->onValueChanged(id, value, widget);
}

static void btCbSystemEvent(const int32_t *event)
{
	if (event != NULL)
		g_bt_settings->onSystemEvent(event);
}

static UIManagerCallbacks g_bt_callbacks = {
	btCbPageInit,
	btCbPageOpen,
	btCbPageClose,
	btCbCheckVisible,
	btCbInitElement,
	btCbInitWidget,
	btCbElementClick,
	btCbValueChanged,
	(void *)btCbSystemEvent,
	NULL,
	NULL,
	NULL
};

void bluetoothSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &g_bt_callbacks);
	if (g_bt_settings == NULL)
		g_bt_settings = new BluetoothSettings(plugin);
}

void bluetoothSettingsPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	g_bt_settings->shutdown();
	if (g_bt_settings != NULL) {
		delete g_bt_settings;
		g_bt_settings = NULL;
	}
}

BluetoothSettings::BluetoothSettings(paf::Plugin *plugin)
	: m_plugin(plugin), m_bt_mic(0), m_bt_cb_id(0), m_ds_cb_id(0),
	  m_current_page(NULL)
{
	if (g_bt_dialog == NULL)
		g_bt_dialog = new BluetoothDialog(m_plugin);
	if (g_bt_mutex == NULL)
		g_bt_mutex = new paf::thread::RMutex("SceBtSettingsMutex", 0);
	m_wait_mutex = new paf::thread::Mutex("SceSettingsBTWaitMutex", 0);
	m_wait_cond = new paf::thread::Cond(*m_wait_mutex, "SceSettingsBTCond", 0);
}

BluetoothSettings::~BluetoothSettings()
{
	m_plugin = NULL;
	g_found_devices.clear();
	g_saved_devices.clear();
	g_bt_enabled = 0;
	g_bt_state = BT_STATE_IDLE;

	if (g_bt_dialog != NULL) {
		delete g_bt_dialog;
		g_bt_dialog = NULL;
	}

	if (g_event_queue.size() != 0) {
		for (paf::list<SceBtEvent *>::iterator it = g_event_queue.begin();
		     it != g_event_queue.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		g_event_queue.clear();
	}

	if (g_bt_mutex != NULL) {
		delete g_bt_mutex;
		g_bt_mutex = NULL;
	}

	g_bt_enable_element = NULL;
	m_current_page = NULL;
	g_disconnecting_id = NULL;
	g_resume_pending = false;

	if (m_wait_mutex != NULL) {
		delete m_wait_mutex;
		m_wait_mutex = NULL;
	}
	if (m_wait_cond != NULL) {
		delete m_wait_cond;
		m_wait_cond = NULL;
	}
}

void BluetoothSettings::setInquiryEnabled(bool enable)
{
	if (enable)
		sceBtStartInquiry();
	else
		sceBtStopInquiry();
}

void BluetoothSettings::showErrorAndReset(int32_t error_kind, int32_t error_code)
{
	int32_t started = 0;
	g_bt_dialog->closeDialog();
	g_bt_dialog->openErrorDialog(error_kind, error_code);

	if (g_bt_state != BT_STATE_IDLE &&
	    g_bt_state != BT_STATE_MENU &&
	    g_bt_state != BT_STATE_CONNECTING_SAVED &&
	    g_bt_state != BT_STATE_DISCONNECTING_SAVED &&
	    g_bt_state != BT_STATE_MAX_CONNECTED) {
		if (g_bt_enabled == 1)
			started = sceBtStartInquiry();
		g_saved_devices.m_selected_id = NULL;
		g_found_devices.m_selected_id = NULL;
		g_bt_state = BT_STATE_IDLE;
	}

	if (g_bt_state != BT_STATE_MENU &&
	    g_bt_state != BT_STATE_CONNECTING_SAVED &&
	    g_bt_state != BT_STATE_DISCONNECTING_SAVED &&
	    g_bt_state != BT_STATE_MAX_CONNECTED &&
	    !g_resume_pending) {
		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
	}

	if (g_resume_pending) {
		g_resume_pending = false;
		if (started < 0)
			g_bt_state = BT_STATE_ENABLING;
	}
}

void BluetoothSettings::onPageInit(const char *page_id, int32_t flag, paf::ui::Scene *page)
{
	(void)page;
	if (flag == 0 && sce_paf_strcmp(page_id, "id_bluetooth_settings") == 0) {
		int32_t cfg = sceBtGetConfiguration();
		if (cfg >= 0) {
			g_bt_enabled = ((cfg & 9) != 0) ? 1 : 0;
		} else {
			showErrorAndReset(6, cfg);
		}
		DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
		da->getInt("/CONFIG/BT/bt_mic", &m_bt_mic);
	}
}

void BluetoothSettings::onListViewLayout(int32_t event_id, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)event;
	(void)userdata;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
	paf::ui::Widget *parent = w->m_parent;
	paf::ui::ListView *lv = BT_FIND_CHILD(parent, paf::ui::ListView, paf::IDParam("list_view"));
	if (lv == NULL)
		return;

	paf::math::v4 *lv_size = lv->GetSize(0);
	if (lv->m_view_size.extract_y() > lv_size->extract(1)) {
		paf::math::v2 pos(0.0f, 0.0f);
		lv->SetViewFocus(pos, NULL, true, true);

		paf::ui::Widget *lv_parent = lv->m_parent;
		paf::ui::Widget *btn;

		btn = lv_parent->FindChild(paf::IDParam("id_button_disconnect"), 0);
		if (btn != NULL)
			btn->SetFocusDirection(0, paf::IDParam("list_view"));

		btn = lv_parent->FindChild(paf::IDParam("id_button_connect"), 0);
		if (btn != NULL)
			btn->SetFocusDirection(0, paf::IDParam("list_view"));

		btn = lv_parent->FindChild(paf::IDParam("id_button_delete"), 0);
		if (btn != NULL)
			btn->SetFocusDirection(0, paf::IDParam("list_view"));
	}
}

void BluetoothSettings::reloadRegisteredDevices()
{
	if (g_saved_devices.m_list.size() != 0) {
		SceBtRegisteredInfo infos[32];
		int32_t count = sceBtGetRegisteredInfo(0, infos, 32);
		if (count >= 0) {
			paf::thread::RMutex *mtx = g_bt_mutex;
			mtx->Lock();
			g_saved_devices.clear();
			for (int32_t i = 0; i < count; ++i)
				g_saved_devices.add(&infos[i]);
			UIManager::reloadElement("id_saved_device", false);
			mtx->Unlock();
		} else {
			showErrorAndReset(6, count);
		}
	}
}

void BluetoothSettings::updateConnectionStatus()
{
	paf::Plugin *plugin = paf::Plugin::Find("bluetooth_settings_plugin");
	if (plugin == NULL)
		return;

	paf::wstring desc(L"");
	if (g_bt_enabled == 1) {
		if (g_saved_devices.m_list.size() != 0) {
			paf::wstring names(L"");
			paf::list<BtDeviceInfo *>::iterator it = g_saved_devices.m_list.begin();
			for (; it != g_saved_devices.m_list.end(); ++it) {
				BtDeviceInfo *info = *it;
				if (info != NULL) {
					int32_t state = sceBtGetConnectingInfo(info->mac);
					if (state == 2 || state == 3 || state == 5 || state == 6) {
						paf::wstring fmt(plugin->GetString(paf::IDParam(RCO_MSG_CONNECTED)));
						if (!names.empty())
							names.append(1, L',');

						paf::common::EncodedString enc;
						ScePafMisc_09BAD2FF(&enc, info->name,
								    paf::common::EncodedString::Encoding_Utf8);
						names.append(ScePafMisc_53948F03(&enc));
						ScePafMisc_B45A7521(&enc);

						ScePafMisc_7709D1B2(&enc, names,
								    paf::common::EncodedString::Encoding_Utf16);
						desc = vshFormatMessage(fmt.c_str(), ScePafMisc_53948F03(&enc));
						ScePafMisc_B45A7521(&enc);
					}
				}
			}
			if (it == g_saved_devices.m_list.end() && desc.empty()) {
				desc = plugin->GetString(paf::IDParam(RCO_MSG_NOT_CONNECTED));
			}
		} else {
			desc = plugin->GetString(paf::IDParam(RCO_MSG_NOT_CONNECTED_NO_REG));
		}
	} else {
		desc = L"";
	}

	if (paf::system::Model::GetType() != 1) {
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, desc, paf::common::EncodedString::Encoding_Utf16);
		SceAppSettings_5FD4997E(g_bt_enable_element, "description", ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);
		UIManager::reloadElement("id_bt_enable", true);
	}
}

void BluetoothSettings::onPageOpen(const char *page_id, int32_t is_back, paf::ui::Scene *scene)
{
	(void)scene;
	m_current_page = page_id;

	if (sce_paf_strcmp(page_id, "id_bluetooth_settings") == 0) {
		paf::ui::Widget *page = m_plugin->PageRoot(paf::IDParam("id_bluetooth_settings"));
		if (is_back != 0) {
			if (g_saved_devices.m_list.size() != 0)
				reloadRegisteredDevices();
			if (g_resume_pending && g_found_devices.m_list.size() != 0) {
				g_found_devices.clear();
				UIManager::reloadElement("id_found_device", false);
			}
			g_resume_pending = false;
		} else {
			SceBtRegisteredInfo infos[32];
			int32_t count = sceBtGetRegisteredInfo(0, infos, 32);
			if (count >= 0) {
				paf::thread::RMutex *mtx = g_bt_mutex;
				mtx->Lock();
				for (int32_t i = 0; i < count; ++i)
					g_saved_devices.add(&infos[i]);
				mtx->Unlock();
			} else {
				showErrorAndReset(6, count);
			}

			m_bt_cb_id = sceKernelCreateCallback(
				"SceSettingBtDriverEventCallback", 0, btDriverCallback, this);
			sceBtRegisterCallback(m_bt_cb_id, 0x2001FEULL);

			m_ds_cb_id = sceKernelCreateCallback(
				"SceSettingDsDriverEventCallback", 0, dsDriverCallback, NULL);
			vshCtrlRegisterNotifyCallBack(m_ds_cb_id);

			UIManager::reloadElement("id_searching", false);
			UIManager::reloadElement("id_saved_device", false);

			if (page != NULL) {
				page->SetTimerListener(0x02000000, 100.0f,
					new paf::ui::EventCBListener(onCheckCallbackTimer, NULL));
			}

			if (g_bt_enabled == 1)
				setInquiryEnabled(true);
			updateConnectionStatus();
		}

		if (page != NULL) {
			page->SetTimerListener(0x02000001, 16.0f,
				new paf::ui::EventCBListener(onStatusPollTimer, NULL));
		}
		return;
	}

	if (sce_paf_strcmp(page_id, "id_bluetooth_settings_menu") == 0) {
		paf::ui::Widget *page = m_plugin->PageRoot(paf::IDParam("id_bluetooth_settings_menu"));
		if (page == NULL)
			return;

		paf::ui::ListView *lv = BT_FIND_CHILD(page, paf::ui::ListView, paf::IDParam(RCO_LIST_VIEW));
		if (lv == NULL)
			return;

		lv->SetSize(paf::math::v4(960.0f, 288.0f, 0.0f, 0.0f));

		paf::Plugin::TemplateOpenParam tmpl_param;
		m_plugin->TemplateOpen(page, paf::IDParam(RCO_TMPL_BT_MENU_BASE), tmpl_param);

		paf::ui::Plane *base = BT_FIND_CHILD(page, paf::ui::Plane, paf::IDParam(RCO_BT_MENU_BASE));
		if (base == NULL)
			return;

		base->SetAlign(2, 2, 0, NULL);

		int32_t conn_state = 1;
		BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
		if (info != NULL)
			conn_state = sceBtGetConnectingInfo(info->mac);

		paf::Plugin *main_plugin = paf::Plugin::Find("system_settings_main");
		if (main_plugin == NULL)
			return;

		if (conn_state == 3 || conn_state == 5 || conn_state == 6) {
			paf::Plugin::TemplateOpenParam btn_tmpl;
			main_plugin->TemplateOpen(base, paf::IDParam(RCO_TMPL_MENUITEM_BUTTON), btn_tmpl);

			paf::ui::Button *btn = BT_FIND_CHILD(base, paf::ui::Button,
				paf::IDParam(RCO_MENUITEM_BUTTON));
			if (btn != NULL) {
				btn->SetName(paf::IDParam("id_button_disconnect"));
				btn->SetPos(paf::math::v4(0.0f, 53.0f, 0.0f, 0.0f));
				btn->SetString(paf::wstring(m_plugin->GetString(paf::IDParam(RCO_MSG_DISCONNECT))));
				btn->AddEventCallback(0x10000008, onDisconnectButton, NULL);
				btn->SetFocusDirection(0, paf::IDParam("id_button_disconnect"));
				btn->SetFocus(0);

				paf::ui::Button *back = BT_FIND_CHILD(page, paf::ui::Button,
					paf::IDParam(RCO_MAIN_PAGE_BUTTON_BACK));
				if (back != NULL) {
					back->SetFocusDirection(3, paf::IDParam(RCO_MENUITEM_BUTTON));
					back->SetFocusDirection(0, paf::IDParam(RCO_MAIN_PAGE_BUTTON_BACK));
				}
			}
		} else {
			paf::Plugin::TemplateOpenParam btn_tmpl;
			main_plugin->TemplateOpen(base, paf::IDParam(RCO_TMPL_MENUITEM_BUTTON), btn_tmpl);

			paf::ui::Button *connect_btn = BT_FIND_CHILD(base, paf::ui::Button,
				paf::IDParam(RCO_MENUITEM_BUTTON));
			if (connect_btn != NULL) {
				connect_btn->SetName(paf::IDParam("id_button_connect"));
				connect_btn->SetPos(paf::math::v4(175.0f, 53.0f, 0.0f, 0.0f));
				connect_btn->SetString(paf::wstring(
					m_plugin->GetString(paf::IDParam(RCO_MSG_CONNECT_VB))));
				connect_btn->AddEventCallback(0x10000008, onConnectButton, NULL);

				SceBtRegisteredInfo reg_info;
				if (sceBtGetRegisteredInfo(info->mac, &reg_info, 1) >= 0) {
					bool can_connect = (conn_state == 2 || conn_state == 1);
					if ((reg_info.profiles & 0xC0) != 0) {
						can_connect = ((reg_info.flags & 1) != 0);
						if (!can_connect) {
							paf::Plugin::TemplateOpenParam guide_tmpl;
							m_plugin->TemplateOpen(base,
								paf::IDParam(RCO_TMPL_BT_GUIDE_TEXT), guide_tmpl);
							paf::ui::Text *guide = BT_FIND_CHILD(base, paf::ui::Text,
								paf::IDParam(RCO_BT_GUIDE_TEXT));
							if (guide != NULL) {
								guide->SetName(paf::IDParam("id_operate_device_to_connect"));
								guide->SetPos(paf::math::v4(0.0f, 112.0f, 0.0f, 0.0f));
								guide->SetString(paf::wstring(
									m_plugin->GetString(paf::IDParam(RCO_MSG_OPERATE_TO_CONNECT))));
								guide->AddEventCallback(0x00100004, onGuideTextLayout, NULL);
							}
						}
					}

					connect_btn->SetFocusDirection(0, paf::IDParam("id_button_connect"));
					if (g_bt_enabled == 0 || !can_connect)
						connect_btn->Disable(false);
				}
			}

			main_plugin->TemplateOpen(base, paf::IDParam(RCO_TMPL_MENUITEM_BUTTON), btn_tmpl);
			paf::ui::Button *del_btn = BT_FIND_CHILD(base, paf::ui::Button,
				paf::IDParam(RCO_MENUITEM_BUTTON));
			if (del_btn != NULL) {
				del_btn->SetName(paf::IDParam("id_button_delete"));
				del_btn->SetPos(paf::math::v4(-175.0f, 53.0f, 0.0f, 0.0f));
				del_btn->SetString(paf::wstring(m_plugin->GetString(paf::IDParam(RCO_MSG_DELETE))));
				del_btn->AddEventCallback(0x10000008, onDeleteButton, NULL);
				del_btn->SetFocusDirection(0, paf::IDParam("id_button_delete"));

				if (connect_btn != NULL) {
					if (connect_btn->IsButtonEnabled())
						connect_btn->SetFocus(0);
					else
						del_btn->SetFocus(0);
				}

				paf::ui::Button *back = BT_FIND_CHILD(page, paf::ui::Button,
					paf::IDParam(RCO_MAIN_PAGE_BUTTON_BACK));
				if (back != NULL) {
					back->SetFocusDirection(3, paf::IDParam(RCO_MENUITEM_BUTTON));
					back->SetFocusDirection(0, paf::IDParam(RCO_MAIN_PAGE_BUTTON_BACK));
				}
			}

			if ((ScePafMisc_C51EF81D() & 1) != 0 && main_plugin->m_locale == 6) {
				paf::math::v4 offset(5.0f, 0.0f, 0.0f, 0.0f);
				if (connect_btn != NULL) {
					paf::math::v4 pos = connect_btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
					connect_btn->SetPos(pos + offset);
				}
				if (del_btn != NULL) {
					paf::math::v4 pos = del_btn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
					del_btn->SetPos(pos - offset);
				}
			}
		}

		onListViewLayout(0, lv, NULL, NULL);
	}
}

void BluetoothSettings::onPageClose(const char *page_id, int32_t flag, paf::ui::Scene *scene)
{
	(void)scene;
	if (flag != 1)
		return;

	if (sce_paf_strcmp(page_id, "id_bluetooth_settings") == 0) {
		if (g_bt_state != BT_STATE_MAX_CONNECTED)
			g_bt_state = BT_STATE_DISABLING;
	} else if (g_bt_state != BT_STATE_MAX_CONNECTED) {
		if (g_bt_enabled == 1)
			sceBtStartInquiry();
		if (g_bt_state != BT_STATE_DISCONNECTING_SAVED)
			g_bt_state = BT_STATE_IDLE;
	}
}

int32_t BluetoothSettings::onCheckVisible(const char *id, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(id, "id_bt_enable") == 0 && paf::system::Model::GetType() == 1)
		*visible = false;
	if (sce_paf_strcmp(id, "id_searching") == 0 &&
	    (g_bt_enabled == 0 || g_saved_devices.m_list.size() != 0 || g_found_devices.m_list.size() != 0))
		*visible = false;
	if (sce_paf_strcmp(id, "id_mic_priority_bt") == 0 && paf::system::Model::GetType() == 1)
		*visible = false;
	return 0;
}

int32_t BluetoothSettings::onInitElement(const char *id, Element *element)
{
	if (sce_paf_strcmp(id, "id_bt_enable") == 0) {
		g_bt_enable_element = element;
		return 0;
	}

	if (sce_paf_strcmp(id, "id_bt_device_type") == 0) {
		BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
		if (info == NULL)
			return 0;

		paf::wstring type_str;
		SceBtRegisteredInfo reg_info;
		if (sceBtGetRegisteredInfo(info->mac, &reg_info, 1) >= 0) {
			if (reg_info.vid == 0x054C && (reg_info.pid == 0x0268 || reg_info.pid == 0x05C4)) {
				type_str = m_plugin->GetString(paf::IDParam(RCO_MSG_WIRELESS_CONTROLLERS));
				paf::common::EncodedString enc;
				ScePafMisc_7709D1B2(&enc, type_str, paf::common::EncodedString::Encoding_Utf16);
				SceAppSettings_736A13B1(element, ScePafMisc_A7C6AF5C(&enc));
				ScePafMisc_B45A7521(&enc);
				return 0;
			}
			if (reg_info.vid == 0x054C && reg_info.pid == 0x0306) {
				type_str = m_plugin->GetString(paf::IDParam(RCO_MSG_BD_REMOTE));
				paf::common::EncodedString enc;
				ScePafMisc_7709D1B2(&enc, type_str, paf::common::EncodedString::Encoding_Utf16);
				SceAppSettings_736A13B1(element, ScePafMisc_A7C6AF5C(&enc));
				ScePafMisc_B45A7521(&enc);
				return 0;
			}
		}

		int cat = g_saved_devices.getDeviceCategory(info->cod);
		if (cat == BT_DEV_CAT_AUDIO) {
			type_str = m_plugin->GetString(paf::IDParam(RCO_MSG_AUDIO_DEVICE));
			paf::common::EncodedString enc;
			ScePafMisc_7709D1B2(&enc, type_str, paf::common::EncodedString::Encoding_Utf16);
			SceAppSettings_736A13B1(element, ScePafMisc_A7C6AF5C(&enc));
			ScePafMisc_B45A7521(&enc);
		} else if (cat == BT_DEV_CAT_HID) {
			type_str = m_plugin->GetString(paf::IDParam(RCO_MSG_HID_DEVICE));
			paf::common::EncodedString enc;
			ScePafMisc_7709D1B2(&enc, type_str, paf::common::EncodedString::Encoding_Utf16);
			SceAppSettings_736A13B1(element, ScePafMisc_A7C6AF5C(&enc));
			ScePafMisc_B45A7521(&enc);
		}
		return 0;
	}

	if (sce_paf_strcmp(id, "id_bt_profile") == 0) {
		BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
		if (info != NULL) {
			SceBtRegisteredInfo reg_info;
			if (sceBtGetRegisteredInfo(info->mac, &reg_info, 1) >= 0) {
				paf::wstring prof = g_saved_devices.getProfileString(reg_info.profiles, m_plugin);
				paf::common::EncodedString enc;
				ScePafMisc_7709D1B2(&enc, prof, paf::common::EncodedString::Encoding_Utf16);
				SceAppSettings_736A13B1(element, ScePafMisc_A7C6AF5C(&enc));
				ScePafMisc_B45A7521(&enc);
			}
		}
	}
	return 0;
}

void BluetoothSettings::setupDeviceIcon(BtDeviceInfo *info, paf::ui::Widget *parent)
{
	int dev_type = g_found_devices.getDeviceType(info->cod);
	paf::ui::Plane *plane = new paf::ui::Plane(parent, NULL);
	if (plane == NULL)
		return;

	plane->SetSize(paf::math::v4(64.0f, 64.0f, 0.0f, 0.0f));
	plane->SetPos(paf::math::v4(258.0f, 0.0f, 0.0f, 0.0f));

	uint32_t tex_id = 0;
	switch (dev_type) {
	case BT_DEV_TYPE_PC:       tex_id = RCO_TEX_ICON_PC; break;
	case BT_DEV_TYPE_PHONE:    tex_id = RCO_TEX_ICON_PHONE; break;
	case BT_DEV_TYPE_HEADSET:  tex_id = RCO_TEX_ICON_HEADSET; break;
	case BT_DEV_TYPE_SPEAKER:  tex_id = RCO_TEX_ICON_SPEAKER; break;
	case BT_DEV_TYPE_MOUSE:    tex_id = RCO_TEX_ICON_MOUSE; break;
	case BT_DEV_TYPE_KEYBOARD: tex_id = RCO_TEX_ICON_KEYBOARD; break;
	case BT_DEV_TYPE_PRINTER:  tex_id = RCO_TEX_ICON_PRINTER; break;
	default: {
		SceBtRegisteredInfo reg_info;
		sce_paf_memset(&reg_info, 0, sizeof(reg_info));
		if (sceBtGetRegisteredInfo(info->mac, &reg_info, 1) > 0) {
			if (reg_info.vid == 0x054C && (reg_info.pid == 0x0268 || reg_info.pid == 0x05C4)) {
				plane->SetTexture(m_plugin->GetTexture(paf::IDParam(RCO_TEX_ICON_CONTROLLER)));
				return;
			}
			if (reg_info.vid == 0x054C && reg_info.pid == 0x0306) {
				plane->SetTexture(m_plugin->GetTexture(paf::IDParam(RCO_TEX_ICON_BD_REMOTE)));
				return;
			}
		} else {
			paf::string name(info->name);
			if (sce_paf_strcmp(name.c_str(), "BD Remote Control") == 0 &&
			    (info->cod & 0x1F00) == 0x0500) {
				plane->SetTexture(m_plugin->GetTexture(paf::IDParam(RCO_TEX_ICON_BD_REMOTE)));
				return;
			}
		}
		plane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		return;
	}
	}
	plane->SetTexture(m_plugin->GetTexture(paf::IDParam(tex_id)));
}

void BluetoothSettings::updateStatusIcon(paf::ui::Widget *icon, int32_t conn_state)
{
	if (icon == NULL || !icon->IsInherit(paf::ui::Plane::TypeName()))
		return;

	paf::ui::Plane *plane = static_cast<paf::ui::Plane *>(icon);
	plane->SetMetaAlpha(1.0f);
	plane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	plane->SetSize(paf::math::v4(24.0f, 24.0f, 0.0f, 0.0f));

	paf::Plugin *plugin = paf::Plugin::Find("bluetooth_settings_plugin");
	paf::intrusive_ptr<paf::graph::Surface> base_tex = plugin->GetTexture(paf::IDParam(RCO_TEX_STATUS_BASE));
	plane->SetTexture(base_tex);

	paf::intrusive_ptr<paf::graph::Surface> state_tex;
	if (conn_state == 3 || conn_state == 5 || conn_state == 6) {
		state_tex = plugin->GetTexture(paf::IDParam(RCO_TEX_STATUS_CONNECTED));
	} else {
		state_tex = plugin->GetTexture(paf::IDParam(RCO_TEX_STATUS_DISCONNECTED));
	}
	plane->SetTexture(state_tex);
}

static inline void setDeviceDisplayTitle(paf::Plugin *plugin, paf::ui::Text *text, const char *dev_id)
{
	paf::wstring title;
	int ctrl = g_saved_devices.getControllerType(dev_id);
	if (ctrl == BT_CTRL_DS3) {
		title = plugin->GetString(paf::IDParam(RCO_MSG_DS3_CONTROLLER));
	} else if (ctrl == BT_CTRL_DS4) {
		title = plugin->GetString(paf::IDParam(RCO_MSG_DS4_CONTROLLER));
	} else {
		const char *name = g_saved_devices.getNameById(dev_id);
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, name, paf::common::EncodedString::Encoding_Utf8);
		title = ScePafMisc_1BE491D4(&enc);
		ScePafMisc_B45A7521(&enc);
	}
	text->SetString(title);
}

int32_t BluetoothSettings::onInitWidget(const char *id, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(id, "id_bt_enable") == 0) {
		paf::ui::CheckBox *cb = BT_FIND_CHILD(widget, paf::ui::CheckBox,
			paf::IDParam(RCO_MENUITEM_CHECKBOX));
		if (cb != NULL)
			cb->SetCheck(g_bt_enabled == 1, -0.1f, false);
		return 0;
	}

	if (sce_paf_strcmp(id, "id_saved_device") == 0) {
		if (g_saved_devices.m_list.size() != 0) {
			for (paf::list<BtDeviceInfo *>::iterator it = g_saved_devices.m_list.begin();
			     it != g_saved_devices.m_list.end(); ++it) {
				ButtonElement *btn = g_saved_devices.createButtonElement(
					(*it)->id.c_str(), (*it)->name.c_str());
				UIManager::addElement(id, btn);
			}
		}
		return 0;
	}

	if (sce_paf_strcmp(id, "id_found_device") == 0)
		return 0;

	if (sce_paf_strcmp(id, "id_search_info") == 0) {
		paf::ui::Text *text = BT_FIND_CHILD(widget, paf::ui::Text, paf::IDParam(RCO_MENUITEM_TITLE));
		if (text != NULL) {
			scePafWidgetSetFontSize(text, 20.0f, paf::graph::TextStyleAttribute_Point, 0, 0);
			text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount, 3);
			text->AddEventCallback(0x00100004, onSearchInfoLayout, NULL, true);
		}
		return 0;
	}

	if (sce_paf_strcmp(id, "id_mic_priority_bt") == 0)
		return 0;

	if (sce_paf_strcmp(id, "id_bt_device_type") == 0) {
		paf::ui::Widget *parent = widget->m_parent;
		if (parent != NULL) {
			paf::ui::Text *title = BT_FIND_CHILD(parent, paf::ui::Text,
				paf::IDParam(RCO_MAIN_PAGE_TITLE_TEXT));
			if (title != NULL)
				setDeviceDisplayTitle(m_plugin, title, g_saved_devices.m_selected_id);
		}
		return 0;
	}

	if (sce_paf_strcmp(id, "id_bt_device_name") == 0) {
		paf::ui::Text *val = BT_FIND_CHILD(widget, paf::ui::Text, paf::IDParam(RCO_MENUITEM_VALUE));
		if (val != NULL)
			setDeviceDisplayTitle(m_plugin, val, g_saved_devices.m_selected_id);
		return 0;
	}

	if (sce_paf_strcmp(id, "id_bt_profile") == 0) {
		paf::ui::Widget *child = widget->GetChild(0);
		child->AddEventCallback(0x00100004, onListViewLayout, NULL);
		return 0;
	}

	if (g_saved_devices.findById(id) != NULL) {
		BtDeviceInfo *info = g_saved_devices.findById(id);
		if (info != NULL) {
			paf::ui::Text *title = BT_FIND_CHILD(widget, paf::ui::Text,
				paf::IDParam(RCO_MENUITEM_TITLE));
			if (title != NULL) {
				title->AddEventCallback(0x00020004, onDeviceItemClick, this, true);
				info->icon = BT_FIND_CHILD(widget, paf::ui::Plane, paf::IDParam(RCO_MENUITEM_ICON));
				updateStatusIcon(info->icon, 1);

				if (g_saved_devices.getDeviceCategory(info->cod) == BT_DEV_CAT_AUDIO) {
					info->item = widget;
					title->AddEventCallback(0x00100004, onAudioDeviceTitleLayout, NULL, true);
					title->Hide(0xff, NULL, NULL, 0.0f);
					ScePafWidget_4588699E(title, NULL, 2, 0.0f, NULL);
				} else {
					setDeviceDisplayTitle(m_plugin, title, id);
					title->AddEventCallback(0x00100004, onDeviceTitleLayout, NULL, true);
				}
			}
			setupDeviceIcon(info, widget);
		}
		return 0;
	}

	if (g_found_devices.findById(id) != NULL) {
		BtDeviceInfo *info = g_found_devices.findById(id);
		if (info == NULL)
			return -1;

		setupDeviceIcon(info, widget);
		paf::ui::Text *title = BT_FIND_CHILD(widget, paf::ui::Text, paf::IDParam(RCO_MENUITEM_TITLE));
		if (title != NULL) {
			title->AddEventCallback(0x00100004, onDeviceTitleLayout, NULL, true);
			title->AddEventCallback(0x00020004, onDeviceItemClick, this, true);
		}
	}

	return 0;
}

int32_t BluetoothSettings::onElementClick(const char *id, const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();

	if (sce_paf_strcmp(id, "id_bt_enable") != 0 &&
	    sce_paf_strcmp(id, "id_mic_priority_bt") != 0) {
		if (g_saved_devices.findById(id) != NULL) {
			if (g_bt_state != BT_STATE_MAX_CONNECTED)
				g_bt_state = BT_STATE_MENU;
			g_saved_devices.m_selected_id = id;

			paf::ui::Widget *page = m_plugin->PageRoot(paf::IDParam("id_bluetooth_settings"));
			if (page != NULL && page->m_map_t_listener.find(0x02000001) != page->m_map_t_listener.end())
				page->KillTimer(0x02000001);

			UIManager::open("bluetooth_settings_menu.xml", "id_bluetooth_settings_menu", 0);
		} else if (g_found_devices.findById(id) != NULL) {
			if (g_bt_state == BT_STATE_MAX_CONNECTED) {
				g_bt_dialog->openMaxDeviceDialog(0);
				mtx->Unlock();
				return 0;
			}
			g_found_devices.m_selected_id = id;
			g_bt_state = BT_STATE_PAIRING;
			sceBtStopInquiry();
			g_bt_dialog->openMessageDialog(paf::IDParam(RCO_MSG_WAIT), 2,
						       onCancelPairingDialog, NULL);
		}
	}

	mtx->Unlock();
	return 0;
}

void BluetoothSettings::hideBusyIndicator()
{
	paf::Plugin *plugin = paf::Plugin::Find("bluetooth_settings_plugin");
	if (plugin == NULL)
		return;

	paf::ui::Widget *page = plugin->PageRoot(paf::IDParam("id_bluetooth_settings"));
	if (page == NULL)
		return;

	paf::ui::BusyIndicator *busy = BT_FIND_CHILD(page, paf::ui::BusyIndicator,
		paf::IDParam(RCO_BUSYINDICATOR));
	if (busy != NULL) {
		busy->Hide(0xff, NULL, NULL, 0.0f);
		ScePafWidget_4588699E(busy, NULL, 2, 0.0f, NULL);
		unlockInput(SceSystemSettingsCore_5666E5C5());
	}
}

void BluetoothSettings::showBusyIndicator()
{
	paf::Plugin *plugin = paf::Plugin::Find("bluetooth_settings_plugin");
	if (plugin == NULL)
		return;

	paf::ui::Widget *page = plugin->PageRoot(paf::IDParam("id_bluetooth_settings"));
	if (page == NULL)
		return;

	paf::ui::Widget *dev_settings = page->FindChild(paf::IDParam("id_bt_device_settings"), 0);
	if (dev_settings == NULL)
		return;

	paf::ui::BusyIndicator *busy = BT_FIND_CHILD(dev_settings, paf::ui::BusyIndicator,
		paf::IDParam(RCO_BUSYINDICATOR));
	if (busy == NULL) {
		paf::Plugin *main_plugin = paf::Plugin::Find("system_settings_main");
		if (main_plugin != NULL) {
			paf::Plugin::TemplateOpenParam tmpl_param;
			if (main_plugin->TemplateOpen(dev_settings, paf::IDParam(RCO_TMPL_BUSYINDICATOR),
						      tmpl_param) == 0) {
				busy = BT_FIND_CHILD(dev_settings, paf::ui::BusyIndicator,
					paf::IDParam(RCO_BUSYINDICATOR));
				busy->SetPos(paf::math::v4(307.0f, 0.0f, 0.0f, 0.0f));
			}
		}
	}

	if (busy != NULL) {
		busy->Show(0xff, NULL, NULL, 0.0f);
		ScePafWidget_FF5BC957(busy, NULL, 2, 0.0f, NULL);
		busy->Start();
		lockInput(SceSystemSettingsCore_5666E5C5());
	}
}

int32_t BluetoothSettings::onValueChanged(const char *id, const char *value, paf::ui::Widget *widget)
{
	(void)widget;
	int32_t ret = 0;

	if (sce_paf_strcmp(id, "id_bt_enable") == 0) {
		int32_t val = sce_paf_atoi(value);
		g_bt_enabled = val;
		if (val == 0) {
			int32_t cfg = sceBtGetConfiguration();
			if (cfg < 0) {
				showErrorAndReset(6, cfg);
				return 0;
			}
			if ((cfg & 9) != 0) {
				g_bt_state = BT_STATE_DISABLING;
				sceBtStopInquiry();
				UIManager::reloadElement("id_searching", false);
				if (g_found_devices.m_list.size() != 0) {
					g_found_devices.clear();
					ret = UIManager::reloadElement("id_found_device", false);
					if (ret != 0)
						return ret;
				}
				ret = sceBtSetConfiguration(0);
				if (ret < 0) {
					showErrorAndReset(6, ret);
					return 0;
				}
			}
		} else if (val == 1) {
			int32_t cfg = sceBtGetConfiguration();
			if (cfg < 0) {
				showErrorAndReset(6, cfg);
				return 0;
			}
			ret = sceBtSetConfiguration(1);
			if (ret < 0) {
				showErrorAndReset(6, ret);
				return 0;
			}
			showBusyIndicator();
			g_bt_state = BT_STATE_ENABLING;
			if (g_found_devices.m_list.size() == 0) {
				ret = UIManager::reloadElement("id_searching", false);
				if (ret != 0) {
					hideBusyIndicator();
					return ret;
				}
			}
		}
	} else if (sce_paf_strcmp(id, "id_mic_priority_bt") == 0) {
		int32_t val = sce_paf_atoi(value);
		ret = sceAVConfigChangeReg(0, val != 0 ? 1 : 0);
		if (ret == 0)
			m_bt_mic = val;
	}

	return ret;
}

void BluetoothSettings::onSystemEvent(const int32_t *event)
{
	if (*event != 0x10000003)
		return;

	if (sce_paf_strcmp(m_current_page, "id_bluetooth_settings") != 0) {
		g_resume_pending = true;
		if (g_disconnecting_id != NULL) {
			g_disconnecting_id = NULL;
			g_bt_state = BT_STATE_MENU;
		}
		return;
	}

	if (g_bt_state == BT_STATE_PAIRING || g_bt_state == BT_STATE_PAIRING_PIN_SENT) {
		BtDeviceInfo *info = g_found_devices.findById(g_found_devices.m_selected_id);
		if (info != NULL) {
			int32_t st = sceBtGetConnectingInfo(info->mac);
			if (st != 1 && st != 4)
				sceBtStartDisconnect((unsigned int)info->mac,
						     (unsigned int)(info->mac >> 32));
		}
	}

	while (paf::thread::CallQueue::main_thread_callqueue.NumItems() != 0)
		paf::thread::CallQueue::main_thread_callqueue.Check();

	if (g_event_queue.size() != 0) {
		for (paf::list<SceBtEvent *>::iterator it = g_event_queue.begin();
		     it != g_event_queue.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		g_event_queue.clear();
	}

	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
	UIManager::reloadElement("id_searching", false);

	if (g_saved_devices.m_list.size() != 0) {
		SceBtRegisteredInfo infos[32];
		int32_t count = sceBtGetRegisteredInfo(0, infos, 32);
		if (count >= 0) {
			paf::thread::RMutex *mtx = g_bt_mutex;
			mtx->Lock();
			g_saved_devices.clear();
			for (int32_t i = 0; i < count; ++i)
				g_saved_devices.add(&infos[i]);
			UIManager::reloadElement("id_saved_device", false);
			mtx->Unlock();
		} else {
			showErrorAndReset(6, count);
		}
	}

	if (g_found_devices.m_list.size() != 0) {
		g_found_devices.clear();
		UIManager::reloadElement("id_found_device", false);
		UIManager::reloadElement("id_searching", false);
	}

	int32_t cfg = sceBtGetConfiguration();
	if (cfg < 0) {
		showErrorAndReset(6, cfg);
		return;
	}

	g_bt_enabled = ((cfg & 1) != 0) ? 1 : 0;
	if (g_bt_enabled == 1 && g_bt_state == BT_STATE_IDLE) {
		if ((cfg & 9) == 0 || (cfg & 0x10) != 0) {
			g_bt_state = BT_STATE_ENABLING;
			return;
		}
		sceBtStartInquiry();
	}

	if (g_bt_state == BT_STATE_PAIRING || g_bt_state == BT_STATE_PAIRING_PIN_SENT) {
		g_resume_pending = true;
		showErrorAndReset(6, 0);
	}
}

void BluetoothSettings::shutdown()
{
	paf::thread::Mutex *mtx = m_wait_mutex;
	mtx->Lock();

	if (g_bt_state != BT_STATE_MAX_CONNECTED) {
		g_bt_state = BT_STATE_EXITING;
		sceBtStopInquiry();
		if (g_bt_enabled == 1)
			m_wait_cond->Wait(0);
	}

	g_bt_state = BT_STATE_EXITING;
	sceBtUnregisterCallback(m_bt_cb_id);
	vshCtrlUnregisterNotifyCallBack(m_ds_cb_id);
	sceKernelDeleteCallback(m_bt_cb_id);
	sceKernelDeleteCallback(m_ds_cb_id);

	paf::thread::CallQueue::main_thread_callqueue.WaitEmpty();

	paf::ui::Widget *page = m_plugin->PageRoot(paf::IDParam("id_bluetooth_settings"));
	if (page != NULL) {
		if (page->m_map_t_listener.find(0x02000000) != page->m_map_t_listener.end())
			page->KillTimer(0x02000000);
		if (page->m_map_t_listener.find(0x02000001) != page->m_map_t_listener.end())
			page->KillTimer(0x02000001);
	}

	mtx->Unlock();
}

static void enqueueEventCopy(const SceBtEvent *ev)
{
	if (ev != NULL) {
		SceBtEvent *copy = new SceBtEvent();
		if (copy != NULL) {
			sce_paf_memcpy(copy, ev, sizeof(SceBtEvent));
			g_event_queue.push_back(copy);
		}
	}
}

static void popFrontEvent()
{
	if (g_event_queue.size() != 0) {
		SceBtEvent *ev = g_event_queue.front();
		if (ev != NULL) {
			g_event_queue.pop_front();
			delete ev;
		}
	}
}

int BluetoothSettings::btDriverCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	BluetoothSettings *self = static_cast<BluetoothSettings *>(common);
	int32_t ret;

	do {
		SceBtEvent events[2];
		ret = sceBtReadEvent(events, 2);
		if (ret <= 0)
			break;

		bool stop_batch = false;
		for (int32_t i = 0; i < ret && !stop_batch; ++i) {
			SceBtEvent *ev = &events[i];
			uint64_t mac = ((uint64_t)ev->mac1 << 32) | ev->mac0;

			switch (ev->id) {
			case 1:
				if (g_bt_state != BT_STATE_MENU) {
					paf::thread::RMutex *mtx = g_bt_mutex;
					mtx->Lock();
					if (g_found_devices.findByMac(mac) == NULL) {
						enqueueEventCopy(ev);
						paf::thread::CallQueue::main_thread_callqueue.Enqueue(
							"BtSettingsAdd", onDeviceFoundTask, NULL);
					}
					mtx->Unlock();
				}
				break;

			case 2:
				if (g_bt_state == BT_STATE_PAIRING) {
					BtDeviceInfo *info = g_found_devices.findById(g_found_devices.m_selected_id);
					paf::thread::CallQueue::main_thread_callqueue.Enqueue(
						"BtSettingsConnect", onConnectTask, info);
				} else if (g_bt_state == BT_STATE_CONNECTING_SAVED) {
					BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
					paf::thread::CallQueue::main_thread_callqueue.Enqueue(
						"BtSettingsConnect", onConnectTask, info);
				} else if (g_bt_state == BT_STATE_EXITING) {
					self->m_wait_cond->Notify();
				}
				break;

			case 3:
				if (g_bt_state == BT_STATE_PAIRING) {
					enqueueEventCopy(ev);
					paf::thread::CallQueue::main_thread_callqueue.Enqueue(
						"BtSettingsInput", onPinInputTask, NULL);
				} else {
					ret = sceBtReplyPinCode(ev->mac0, ev->mac1, NULL, 0);
				}
				break;

			case 4:
				enqueueEventCopy(ev);
				paf::thread::CallQueue::main_thread_callqueue.Enqueue(
					"BtSettingsSsp", onSspTask, NULL);
				break;

			case 5:
				switch (g_bt_state) {
				case BT_STATE_MENU:
				case BT_STATE_CONNECTING_SAVED:
					if (ev->status == 4) {
						showErrorAndReset(1, 0);
						g_bt_state = BT_STATE_MENU;
						stop_batch = true;
						break;
					}
					if (ev->status != 15) {
						if (ev->status != 0) {
							showErrorAndReset(3, 0);
							stop_batch = true;
							break;
						}
						g_bt_dialog->closeDialog();
						UIManager::backToPage(NULL, false);
						paf::thread::CallQueue::main_thread_callqueue.Enqueue(
							"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
						g_bt_state = BT_STATE_IDLE;
						g_saved_devices.m_selected_id = NULL;
					}
					break;

				case BT_STATE_CANCELING_PAIRING: {
					int32_t st = sceBtGetConnectingInfo(mac);
					if (st == 1 || st == 4) {
						if (g_found_devices.findByMac(mac) != NULL) {
							sceBtStartInquiry();
							g_found_devices.m_selected_id = NULL;
							g_bt_state = BT_STATE_IDLE;
						}
					}
					break;
				}

				case BT_STATE_PAIRING:
				case BT_STATE_PAIRING_PIN_SENT:
					if (ev->status == 5 || ev->status == 6 || ev->status == 8) {
						showErrorAndReset(2, 0);
						stop_batch = true;
						break;
					}
					if (ev->status == 4) {
						showErrorAndReset(1, 0);
						stop_batch = true;
						break;
					}
					if (ev->status != 0) {
						showErrorAndReset(g_bt_state == BT_STATE_PAIRING_PIN_SENT ? 2 : 6, 0);
						stop_batch = true;
						break;
					}
					if (ev->argument == 0) {
						showErrorAndReset(0, 0);
						stop_batch = true;
						break;
					}
					{
						int32_t st = sceBtGetConnectingInfo(mac);
						if (st == 3 || st == 5 || st == 6) {
							BtDeviceInfo *info = g_found_devices.findByMac(mac);
							if (info != NULL) {
								paf::thread::CallQueue::main_thread_callqueue.Enqueue(
									"BtSettingsRegist", onRegisterTask, info);
							}
						}
					}
					break;

				case BT_STATE_MAX_CONNECTED:
					g_bt_dialog->openMaxDeviceDialog(0);
					break;

				default:
					break;
				}
				break;

			case 6:
				if (g_bt_state == BT_STATE_IDLE) {
					g_disconnecting_id = NULL;
					paf::thread::CallQueue::main_thread_callqueue.Enqueue(
						"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
					break;
				}
				if (g_bt_state == BT_STATE_DISABLING)
					break;

				switch (g_bt_state) {
				case BT_STATE_DELETING:
					if (g_disconnecting_id != NULL) {
						g_bt_dialog->closeDialog();
						BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
						paf::thread::CallQueue::main_thread_callqueue.Enqueue(
							"BtSettingsDelete", onDeleteTask, info);
						g_saved_devices.m_selected_id = NULL;
						g_disconnecting_id = NULL;
						UIManager::backToPage(NULL, false);
					}
					stop_batch = true;
					break;

				case BT_STATE_MENU:
					g_saved_devices.m_selected_id = NULL;
					UIManager::backToPage(NULL, false);
					paf::thread::CallQueue::main_thread_callqueue.Enqueue(
						"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
					stop_batch = true;
					break;

				case BT_STATE_CONNECTING_SAVED:
					if (g_disconnecting_id != NULL) {
						g_disconnecting_id = NULL;
						BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
						paf::thread::CallQueue::main_thread_callqueue.Enqueue(
							"BtSettingsConnect", onConnectTask, info);
					} else if (ev->status != 0) {
						showErrorAndReset(3, 0);
						g_bt_state = BT_STATE_MENU;
						sceBtStartInquiry();
					}
					stop_batch = true;
					break;

				case BT_STATE_DISCONNECTING_SAVED:
					g_disconnecting_id = NULL;
					g_bt_state = BT_STATE_IDLE;
					g_saved_devices.m_selected_id = NULL;
					paf::thread::CallQueue::main_thread_callqueue.Enqueue(
						"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
					break;

				case BT_STATE_CANCELING_PAIRING:
					g_bt_state = BT_STATE_IDLE;
					g_found_devices.m_selected_id = NULL;
					sceBtStartInquiry();
					stop_batch = true;
					break;

				case BT_STATE_PAIRING:
					showErrorAndReset(6, 0);
					stop_batch = true;
					break;

				case BT_STATE_PAIRING_PIN_SENT:
					showErrorAndReset(2, 0);
					stop_batch = true;
					break;

				default:
					paf::thread::CallQueue::main_thread_callqueue.Enqueue(
						"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
					break;
				}
				break;

			case 7: {
				int32_t cfg = sceBtGetConfiguration();
				if (cfg >= 0) {
					if ((cfg & 0x40) != 0) {
						int32_t err = sceBtGetLastError();
						showErrorAndReset(6, err);
					}
				} else {
					showErrorAndReset(6, cfg);
				}

				if (g_bt_state == BT_STATE_IDLE &&
				    paf::system::Model::GetType() == 1 &&
				    g_saved_devices.m_list.size() != 0) {
					SceBtRegisteredInfo infos[32];
					int32_t count = sceBtGetRegisteredInfo(0, infos, 32);
					if (count >= 0) {
						paf::thread::RMutex *mtx = g_bt_mutex;
						mtx->Lock();
						g_saved_devices.clear();
						for (int32_t j = 0; j < count; ++j)
							g_saved_devices.add(&infos[j]);
						UIManager::reloadElement("id_saved_device", false);
						mtx->Unlock();
					} else {
						showErrorAndReset(6, count);
					}
				}
				break;
			}

			case 8:
				paf::thread::CallQueue::main_thread_callqueue.Enqueue(
					"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
				break;

			case 21:
				if ((ev->argument & 0x40) != 0) {
					hideBusyIndicator();
					int32_t err = sceBtGetLastError();
					showErrorAndReset(6, err);
				} else {
					switch (g_bt_state) {
					case BT_STATE_ENABLING:
						if ((ev->argument & 9) != 0 && (ev->argument & 0x10) == 0) {
							hideBusyIndicator();
							if (sceBtStartInquiry() >= 0) {
								SceShellUtil_8B69AD27(1);
								g_bt_state = BT_STATE_IDLE;
								paf::thread::CallQueue::main_thread_callqueue.Enqueue(
									"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
							}
						}
						break;

					case BT_STATE_DISABLING:
						if ((ev->argument & 0x29) == 0) {
							SceShellUtil_8B69AD27(0);
							g_bt_state = BT_STATE_IDLE;
							paf::thread::CallQueue::main_thread_callqueue.Enqueue(
								"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
						}
						break;

					case BT_STATE_DELETING:
					case BT_STATE_CONNECTING_SAVED:
						g_bt_dialog->closeDialog();
						g_bt_state = BT_STATE_MENU;
						paf::thread::CallQueue::main_thread_callqueue.Enqueue(
							"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
						break;

					default:
						break;
					}
				}
				break;

			default:
				break;
			}
		}
	} while (ret >= 2 || ret == SCE_BT_ERROR_CB_OVERFLOW);

	return 0;
}

int BluetoothSettings::dsDriverCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	(void)common;
	g_bt_dialog->openMaxDeviceDialog(0);
	return 0;
}

void BluetoothSettings::onCheckCallbackTimer(int32_t event_id, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)handler;
	(void)event;
	(void)userdata;
	sceKernelCheckCallback();
}

void BluetoothSettings::updateAudioStreamIcon(paf::ui::Widget *item, int32_t conn_state)
{
	paf::ui::Plane *icon = BT_FIND_CHILD(item, paf::ui::Plane, paf::IDParam("icon_audio_stream"));
	if (icon == NULL) {
		paf::ui::Text *title = BT_FIND_CHILD(item, paf::ui::Text, paf::IDParam(RCO_MENUITEM_TITLE));
		if (title != NULL) {
			icon = new paf::ui::Plane(title, NULL);
			if (icon != NULL) {
				icon->SetName(paf::IDParam("icon_audio_stream"));
				icon->SetAlign(1, 0, 0, NULL);
				icon->SetAnchor(2, 0, 0, NULL);
				icon->SetSize(paf::math::v4(46.0f, 46.0f, 0.0f, 0.0f));
				icon->SetPos(paf::math::v4(7.0f, 0.0f, 0.0f, 0.0f));

				title->SetAdjust(2, title->m_adjust_y, title->m_adjust_z);
				paf::math::v4 icon_pos = icon->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				paf::math::v4 *icon_size = icon->GetSize(0);
				paf::math::v4 *title_size = title->GetSize(0);
				paf::math::v4 delta(icon_pos.extract(3) + icon_size->extract(0),
						    0.0f, 0.0f, 0.0f);
				title->SetSize(*title_size - delta);
			}
		}
	}

	paf::Plugin *plugin = paf::Plugin::Find("bluetooth_settings_plugin");
	if (plugin != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex;
		if (conn_state == 5)
			tex = plugin->GetTexture(paf::IDParam(RCO_TEX_AUDIO_STREAM_ON));
		else
			tex = plugin->GetTexture(paf::IDParam(RCO_TEX_AUDIO_STREAM_OFF));
		if (tex.get() != NULL && icon != NULL)
			icon->SetTexture(tex);
	}
}

void BluetoothSettings::onStatusPollTimer(int32_t event_id, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)handler;
	(void)event;
	(void)userdata;

	if (!((g_bt_state == BT_STATE_IDLE && g_saved_devices.m_list.size() != 0) ||
	      g_bt_state == BT_STATE_MAX_CONNECTED))
		return;

	int32_t audio_count = 0;
	int32_t hid_count = 0;
	int32_t ctrl_count = 0;

	for (paf::list<BtDeviceInfo *>::iterator it = g_saved_devices.m_list.begin();
	     it != g_saved_devices.m_list.end(); ++it) {
		if (*it != NULL) {
			paf::thread::RMutex *mtx = g_bt_mutex;
			mtx->Lock();

			int32_t st = sceBtGetConnectingInfo((*it)->mac);
			if (st != 1 && st != 2) {
				SceBtRegisteredInfo reg_info;
				sce_paf_memset(&reg_info, 0, sizeof(reg_info));
				if (sceBtGetRegisteredInfo((*it)->mac, &reg_info, 1) > 0 &&
				    !(reg_info.vid == 0x054C && reg_info.pid == 0x0306)) {
					if (reg_info.vid == 0x054C &&
					    (reg_info.pid == 0x0268 || reg_info.pid == 0x05C4)) {
						++ctrl_count;
					} else {
						int dev_type = g_saved_devices.getDeviceType(reg_info.bt_class);
						if (dev_type == BT_DEV_TYPE_HEADSET ||
						    dev_type == BT_DEV_TYPE_SPEAKER) {
							++audio_count;
						} else if (dev_type == BT_DEV_TYPE_KEYBOARD ||
							   dev_type == BT_DEV_TYPE_MOUSE) {
							++hid_count;
						}
					}
				}
			}

			BtDeviceInfo *info = *it;
			if (info->icon != NULL)
				updateStatusIcon(info->icon, st);

			if (g_saved_devices.getDeviceCategory(info->cod) == BT_DEV_CAT_AUDIO &&
			    info->item != NULL)
				updateAudioStreamIcon(info->item, st);

			mtx->Unlock();
		}
	}

	if (g_bt_enabled == 1) {
		bool at_limit = false;
		if (paf::system::Model::GetType() == 1) {
			int32_t total = ctrl_count + hid_count;
			if (audio_count > 0)
				at_limit = (total >= 3);
			else
				at_limit = (total >= 4);
		} else {
			at_limit = (ctrl_count + audio_count + hid_count >= 7);
		}

		if (at_limit) {
			if (g_bt_state != BT_STATE_MAX_CONNECTED) {
				sceBtStopInquiry();
				g_bt_state = BT_STATE_MAX_CONNECTED;
			}
		} else if (g_bt_state == BT_STATE_MAX_CONNECTED) {
			sceBtStartInquiry();
			g_bt_state = BT_STATE_IDLE;
		}
	}
}

void BluetoothSettings::onConnectButton(int32_t event_id, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)handler;
	(void)event;
	(void)userdata;

	BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
	int dev_type = g_saved_devices.getDeviceType(info->cod);
	if (g_bt_state == BT_STATE_MAX_CONNECTED && dev_type != BT_DEV_TYPE_HEADSET) {
		showErrorAndReset(5, 0);
		return;
	}

	int32_t st = sceBtGetConnectingInfo(info->mac);
	if (g_disconnecting_id == NULL && st == 1) {
		int32_t ret = sceBtStopInquiry();
		if (ret < 0) {
			showErrorAndReset(6, ret);
			return;
		}
	}

	if (g_bt_state == BT_STATE_MAX_CONNECTED) {
		BtDeviceInfo *target = g_saved_devices.findById(g_saved_devices.m_selected_id);
		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			"BtSettingsConnect", onConnectTask, target);
	}

	g_bt_state = BT_STATE_CONNECTING_SAVED;
	g_bt_dialog->openMessageDialog(paf::IDParam(RCO_MSG_WAIT), 3, NULL, NULL);
}

void BluetoothSettings::onDisconnectButton(int32_t event_id, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)handler;
	(void)event;
	(void)userdata;

	lockInput(SceSystemSettingsCore_5666E5C5());
	if (g_bt_state == BT_STATE_MENU || g_bt_state == BT_STATE_MAX_CONNECTED) {
		g_bt_state = BT_STATE_DISCONNECTING_SAVED;
		BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
		if (info != NULL && g_bt_enabled != 0) {
			g_disconnecting_id = NULL;
			int32_t ret = sceBtStartDisconnect((unsigned int)info->mac,
							   (unsigned int)(info->mac >> 32));
			if (ret >= 0) {
				g_disconnecting_id = info->id.c_str();
				UIManager::backToPage(NULL, false);
			} else {
				showErrorAndReset(6, ret);
				g_bt_state = BT_STATE_MENU;
			}
		}
	}
	unlockInput(SceSystemSettingsCore_5666E5C5());
}

void BluetoothSettings::onDeleteButton(int32_t event_id, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)handler;
	(void)event;
	(void)userdata;

	lockInput(SceSystemSettingsCore_5666E5C5());
	if (g_bt_state == BT_STATE_MENU || g_bt_state == BT_STATE_MAX_CONNECTED) {
		BtDeviceInfo *info = g_saved_devices.findById(g_saved_devices.m_selected_id);
		g_bt_state = BT_STATE_DELETING;
		if (g_disconnecting_id != NULL) {
			g_bt_dialog->openMessageDialog(paf::IDParam(RCO_MSG_WAIT), 3, NULL, NULL);
		} else {
			paf::thread::CallQueue::main_thread_callqueue.Enqueue(
				"BtSettingsDelete", onDeleteTask, info);
			g_saved_devices.m_selected_id = NULL;
			UIManager::backToPage(NULL, false);
		}
	}
	unlockInput(SceSystemSettingsCore_5666E5C5());
}

void BluetoothSettings::onDeviceFoundTask(void *arg)
{
	(void)arg;
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();
	lockInput(SceSystemSettingsCore_5666E5C5());

	SceBtEvent *ev = g_event_queue.front();
	if (ev == NULL) {
		unlockInput(SceSystemSettingsCore_5666E5C5());
		mtx->Unlock();
		return;
	}

	if (g_bt_state != BT_STATE_IDLE || g_bt_enabled == 0) {
		popFrontEvent();
		unlockInput(SceSystemSettingsCore_5666E5C5());
		mtx->Unlock();
		return;
	}

	uint64_t mac = ((uint64_t)ev->mac1 << 32) | ev->mac0;
	char name_buf[121];
	name_buf[0] = '\0';
	sce_paf_memset(&name_buf[1], 0, 120);

	if (sceBtGetDeviceName(mac, name_buf) < 0) {
		paf::Plugin *plugin = paf::Plugin::Find("bluetooth_settings_plugin");
		paf::wstring unknown_name(plugin->GetString(paf::IDParam(RCO_MSG_UNKNOWN)));
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, unknown_name, paf::common::EncodedString::Encoding_Utf16);
		sce_paf_strncpy(name_buf, ScePafMisc_A7C6AF5C(&enc), sizeof(name_buf));
		ScePafMisc_B45A7521(&enc);
	}

	if (g_found_devices.findByMac(mac) != NULL) {
		popFrontEvent();
		unlockInput(SceSystemSettingsCore_5666E5C5());
		mtx->Unlock();
		return;
	}

	paf::common::EncodedString enc;
	ScePafMisc_E13019F7(&enc, name_buf, paf::common::EncodedString::Encoding_Utf8);
	bool added = g_found_devices.add(ev->argument, mac, ScePafMisc_A7C6AF5C(&enc));
	ScePafMisc_B45A7521(&enc);

	if (added) {
		UIManager::reloadElement("id_searching", false);
		BtDeviceInfo *info = g_found_devices.findByMac(mac);
		if (info != NULL) {
			ButtonElement *btn = g_found_devices.createButtonElement(
				info->id.c_str(), info->name.c_str());
			int32_t ret = UIManager::addElement("id_found_device", btn);
			if (ret < 0)
				g_bt_dialog->openErrorDialog(6, ret);
		}
	}

	popFrontEvent();
	unlockInput(SceSystemSettingsCore_5666E5C5());
	mtx->Unlock();
}

void BluetoothSettings::onConnectTask(void *arg)
{
	BtDeviceInfo *info = static_cast<BtDeviceInfo *>(arg);
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();

	if (info != NULL && g_bt_enabled != 0) {
		int32_t ret = sceBtStartConnect((unsigned int)info->mac,
						(unsigned int)(info->mac >> 32));
		if (ret < 0) {
			int32_t err_kind = 6;
			if (g_bt_state == BT_STATE_PAIRING) {
				err_kind = (ret == SCE_BT_ERROR_CONNECT_START_REG_FULL) ? 4 : 2;
			}
			showErrorAndReset(err_kind, ret);
		}

		if (g_bt_state != BT_STATE_MENU &&
		    g_bt_state != BT_STATE_CONNECTING_SAVED &&
		    g_bt_state != BT_STATE_PAIRING) {
			g_bt_state = BT_STATE_IDLE;
		}
	}

	mtx->Unlock();
}

void BluetoothSettings::onDeleteTask(void *arg)
{
	BtDeviceInfo *info = static_cast<BtDeviceInfo *>(arg);
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();

	if (info == NULL) {
		showErrorAndReset(6, 0);
		mtx->Unlock();
		return;
	}

	int32_t ret = sceBtDeleteRegisteredInfo(info->mac);
	if (ret < 0) {
		showErrorAndReset(6, ret);
		mtx->Unlock();
		return;
	}

	if (UIManager::removeElement(info->id.c_str()) == 0) {
		uint64_t mac = info->mac;
		g_saved_devices.removeByMac(mac);
		if (g_saved_devices.findByMac(mac) == NULL) {
			paf::thread::CallQueue::main_thread_callqueue.Enqueue(
				"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
			UIManager::reloadElement("id_searching", false);
		}
	}

	mtx->Unlock();
}

void BluetoothSettings::onPinInputTask(void *arg)
{
	(void)arg;
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();

	SceBtEvent *ev = g_event_queue.front();
	g_bt_dialog->closeDialog();

	uint64_t mac = ((uint64_t)ev->mac1 << 32) | ev->mac0;
	if (mac != 0) {
		if (ev->argument == 0) {
			g_bt_dialog->openInputDialog(paf::IDParam(RCO_MSG_ENTER_PASSKEY),
						     onPinInputDialogResult, NULL);
		} else {
			char pin[7] = "000000";
			uint32_t code = (uint32_t)(sceKernelGetSystemTimeWide() % 1000000ULL);
			sce_paf_snprintf(pin, sizeof(pin), "%06d", code);

			int32_t ret = sceBtReplyPinCode(ev->mac0, ev->mac1,
							(unsigned char *)pin, sce_paf_strlen(pin));
			if (ret < 0) {
				showErrorAndReset(6, ret);
				popFrontEvent();
			} else {
				g_bt_dialog->openLocalDialog(
					paf::IDParam(RCO_MSG_ENTER_PASSKEY_ON_DEV), pin,
					3, 2, onPasskeyDisplayButton, NULL, NULL, ev);
			}
		}
	}

	popFrontEvent();
	mtx->Unlock();
}

void BluetoothSettings::onSspTask(void *arg)
{
	(void)arg;
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();

	SceBtEvent *ev = g_event_queue.front();
	g_bt_dialog->closeDialog();

	paf::IDParam title_id;
	char passkey[17] = "0000";
	sce_paf_snprintf(passkey, sizeof(passkey), "%06d", ev->argument);

	switch (ev->status) {
	case 0:
	case 1:
		title_id.SetIDHash(RCO_MSG_CONFIRM_PASSKEY);
		g_bt_dialog->openLocalDialog(title_id, passkey, 0, 2,
					     onSspConfirmButton, NULL, NULL, ev);
		break;

	case 2: {
		int32_t ret = sceBtReplyUserConfirmation(ev->mac0, ev->mac1, 1);
		if (ret < 0) {
			showErrorAndReset(6, ret);
		} else {
			title_id.SetIDHash(RCO_MSG_ENTER_PASSKEY_ON_DEV);
			g_bt_dialog->openLocalDialog(title_id, passkey, 3, 2,
						     onPasskeyDisplayButton, NULL, NULL, ev);
		}
		break;
	}

	case 3: {
		title_id.SetIDHash(RCO_MSG_CONFIRM_REGISTER);
		const char *name = g_found_devices.getNameById(g_found_devices.m_selected_id);
		g_bt_dialog->openLocalDialog(title_id, name, 0, 3,
					     onSspConfirmButton, NULL, NULL, ev);
		break;
	}

	default:
		showErrorAndReset(6, 0);
		break;
	}

	popFrontEvent();
	mtx->Unlock();
}

void BluetoothSettings::onRegisterTask(void *arg)
{
	BtDeviceInfo *info = static_cast<BtDeviceInfo *>(arg);
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();

	if (info == NULL) {
		popFrontEvent();
		showErrorAndReset(6, 0);
		mtx->Unlock();
		return;
	}

	if (!g_saved_devices.add(info)) {
		popFrontEvent();
		showErrorAndReset(4, 0);
		mtx->Unlock();
		return;
	}

	int32_t ret = UIManager::removeElement(info->id.c_str());
	if (ret != 0) {
		popFrontEvent();
		showErrorAndReset(6, ret);
		mtx->Unlock();
		return;
	}

	uint64_t mac = info->mac;
	g_found_devices.removeByMac(mac);

	if (g_saved_devices.m_list.size() == 1) {
		ret = UIManager::reloadElement("id_saved_device", false);
		if (ret != 0) {
			popFrontEvent();
			showErrorAndReset(6, ret);
			mtx->Unlock();
			return;
		}
	} else if (g_saved_devices.m_list.size() > 1) {
		BtDeviceInfo *saved = g_saved_devices.findByMac(mac);
		if (saved != NULL) {
			ButtonElement *btn = g_saved_devices.createButtonElement(
				saved->id.c_str(), saved->name.c_str());
			if (btn != NULL) {
				ret = UIManager::addElement("id_saved_device", btn);
				if (ret != 0) {
					popFrontEvent();
					showErrorAndReset(6, ret);
					mtx->Unlock();
					return;
				}
			}
		}
	}

	g_found_devices.m_selected_id = NULL;
	g_bt_dialog->closeDialog();
	sceBtStartInquiry();
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"BtSettingsStatusUpdate", onStatusUpdateTask, NULL);
	g_bt_state = BT_STATE_IDLE;
	popFrontEvent();
	mtx->Unlock();
}

void BluetoothSettings::onStatusUpdateTask(void *arg)
{
	(void)arg;
	paf::thread::RMutex *mtx = g_bt_mutex;
	mtx->Lock();
	updateConnectionStatus();
	mtx->Unlock();
}

void BluetoothSettings::onCancelPairingDialog(int32_t button)
{
	(void)button;
	g_bt_dialog->closeDialog();
	if (g_bt_state != BT_STATE_PAIRING)
		return;

	BtDeviceInfo *info = g_found_devices.findById(g_found_devices.m_selected_id);
	if (info == NULL) {
		showErrorAndReset(6, 0);
		return;
	}

	int32_t ret = sceBtStartDisconnect((unsigned int)info->mac,
					   (unsigned int)(info->mac >> 32));
	if (ret == SCE_BT_ERROR_DISCONNECT_START_NOT_CONNECTED) {
		sceBtStartInquiry();
		g_bt_state = BT_STATE_IDLE;
	} else if (ret >= 0) {
		g_bt_state = BT_STATE_CANCELING_PAIRING;
	} else {
		showErrorAndReset(6, ret);
	}
}

void BluetoothSettings::onPinInputDialogResult(int32_t button)
{
	if (g_found_devices.m_selected_id == NULL) {
		g_bt_dialog->closeInputDialog();
		showErrorAndReset(6, 0);
		return;
	}

	BtDeviceInfo *info = g_found_devices.findById(g_found_devices.m_selected_id);
	if (info == NULL) {
		g_bt_dialog->closeInputDialog();
		showErrorAndReset(6, 0);
		return;
	}

	if (button == 2) {
		paf::string pin("");
		pin = SceCommonGuiDialog_1D4E3C83(g_bt_dialog->m_dialog_id);
		g_bt_state = BT_STATE_PAIRING_PIN_SENT;
		g_bt_dialog->closeInputDialog();
		g_bt_dialog->openMessageDialog(paf::IDParam(RCO_MSG_WAIT), 2,
					       onCancelPairingDialog, NULL);

		paf::common::EncodedString enc_str;
		paf::common::EncodedString enc_len;
		ScePafMisc_09BAD2FF(&enc_str, pin, paf::common::EncodedString::Encoding_Utf8);
		const char *pin_cstr = ScePafMisc_A7C6AF5C(&enc_str);
		ScePafMisc_09BAD2FF(&enc_len, pin, paf::common::EncodedString::Encoding_Utf8);
		size_t pin_len = ScePafMisc_40753A45(&enc_len);

		int32_t ret = sceBtReplyPinCode((unsigned int)info->mac,
						(unsigned int)(info->mac >> 32),
						(unsigned char *)pin_cstr, pin_len);
		ScePafMisc_B45A7521(&enc_len);
		ScePafMisc_B45A7521(&enc_str);
		if (ret < 0)
			showErrorAndReset(6, ret);
	} else {
		g_bt_dialog->closeInputDialog();
		g_bt_state = BT_STATE_CANCELING_PAIRING;
		int32_t ret = sceBtReplyPinCode((unsigned int)info->mac,
						(unsigned int)(info->mac >> 32), NULL, 0);
		if (ret < 0)
			showErrorAndReset(6, ret);
	}
}

void BluetoothSettings::onPasskeyDisplayButton(int32_t button, void *userdata)
{
	(void)button;
	(void)userdata;
	if (g_found_devices.m_selected_id == NULL ||
	    g_found_devices.findById(g_found_devices.m_selected_id) == NULL) {
		g_bt_dialog->closeDialog();
		showErrorAndReset(6, 0);
	}
}

void BluetoothSettings::onSspConfirmButton(int32_t button, void *userdata)
{
	(void)userdata;
	g_bt_dialog->closeDialog();

	int32_t accept;
	if (button == 0) {
		accept = 1;
		g_bt_dialog->openMessageDialog(paf::IDParam(RCO_MSG_WAIT), 2,
					       onCancelPairingDialog, NULL);
	} else {
		g_bt_state = BT_STATE_CANCELING_PAIRING;
		accept = 0;
	}

	BtDeviceInfo *info = g_found_devices.findById(g_found_devices.m_selected_id);
	if (info == NULL) {
		showErrorAndReset(6, 0);
		return;
	}

	int32_t ret = sceBtReplyUserConfirmation((unsigned int)info->mac,
						 (unsigned int)(info->mac >> 32), accept);
	if (ret < 0) {
		if (accept == 1)
			showErrorAndReset(2, 0);
		else
			showErrorAndReset(6, ret);
	}
}

void BluetoothSettings::onSearchInfoLayout(int32_t event_id, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)event;
	(void)userdata;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	uint32_t lines = 0;
	text->GetLineCount(lines);
	if (lines > 2) {
		text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, false);
		float extra_h = 0.0f;
		text->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LineSpace, extra_h);
		paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(text);
		if (item != NULL) {
			paf::ui::ListView *lv = item->GetListView();
			if (lv != NULL) {
				int32_t seg = item->GetSegmentIndex();
				int32_t cell = item->GetCellIndex();
				paf::math::v4 sz = *item->GetSize(0);
				sz = sz + paf::math::v4(0.0f, extra_h, 0.0f, 0.0f);
				lv->SetCellSize(seg, cell, sz);
			}
		}
	}
	text->DeleteEventCallback(0x00100004, onSearchInfoLayout, NULL);
	text->SetMetaAlpha(1.0f);
}

void BluetoothSettings::onDeviceTitleLayout(int32_t event_id, paf::ui::Handler *handler,
					    paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)event;
	(void)userdata;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	paf::math::v4 sz = *text->GetSize(0);
	sz.set_x(492.0f);
	text->SetSize(sz);
	text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
	text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
	text->SetMetaAlpha(1.0f);
	text->DeleteEventCallback(0x00100004, onDeviceTitleLayout, NULL);
	ScePafWidget_B93118F3(text, true);

	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(text);
	if (item != NULL)
		item->SetTextAutoScrollTarget(paf::IDParam(RCO_MENUITEM_TITLE));
}

void BluetoothSettings::onAudioDeviceTitleLayout(int32_t event_id, paf::ui::Handler *handler,
						 paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)event;
	(void)userdata;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	if (text == NULL)
		return;

	paf::math::v4 sz = *text->GetSize(0);
	uint32_t lines = 0;
	text->GetLineCount(lines);
	if (sz.extract(0) > 442.0f || lines > 1) {
		sz.set_x(442.0f);
		text->SetSize(sz);
		text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
		text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
		text->SetAdjust(0, text->m_adjust_y, text->m_adjust_z);
	}

	text->SetAlign(text->m_align_x, 0, text->m_align_z, NULL);
	text->Show(0xff, NULL, NULL, 0.0f);
	ScePafWidget_FF5BC957(text, NULL, 2, 0.0f, NULL);
	text->SetMetaAlpha(1.0f);
	text->DeleteEventCallback(0x00100004, onAudioDeviceTitleLayout, NULL);
}

void BluetoothSettings::onGuideTextLayout(int32_t event_id, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)event;
	(void)userdata;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
	if (w == NULL || !w->IsInherit(paf::ui::Text::TypeName()))
		return;

	paf::ui::Text *text = static_cast<paf::ui::Text *>(w);
	uint32_t lines = 0;
	text->GetLineCount(lines);
	if (lines > 1) {
		float font_size = 0.0f;
		text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, font_size);
		paf::math::v4 pos = text->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos = pos + paf::math::v4(0.0f, font_size * 0.5f, 0.0f, 0.0f);
		text->SetPos(pos);
	}
}

void BluetoothSettings::onDeviceItemClick(int32_t event_id, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)event;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
	if (w == NULL)
		return;

	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(w);
	if (item == NULL)
		return;

	const char *id = item->m_name.GetID().c_str();
	if ((g_saved_devices.findById(id) != NULL || g_found_devices.findById(id) != NULL) &&
	    userdata != NULL) {
		static_cast<BluetoothSettings *>(userdata)->onElementClick(id, 0, NULL);
	}
}
