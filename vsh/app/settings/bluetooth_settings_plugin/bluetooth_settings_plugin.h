/*
 * Bluetooth settings plugin (bluetooth_settings_plugin)
 */
#ifndef SETTINGS_BLUETOOTH_SETTINGS_PLUGIN_H
#define SETTINGS_BLUETOOTH_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <stdint.h>
#include <std/list>
#include <std/string>
#include <kernel/threadmgr.h>
#include <driver/bt.h>
#include <driver/bt_event.h>
#include <driver/bt_registered.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <generic_page/element.h>
#include <generic_page/element_types.h>
#include <ui_manager/ui_manager.h>
#include <data_accessor/data_accessor.h>

#define BT_FIND_CHILD(parent, type, id) \
	((parent)->FindChild(id, 0) != NULL && \
	 (parent)->FindChild(id, 0)->IsInherit(type::TypeName()) \
	 ? static_cast<type *>((parent)->FindChild(id, 0)) : NULL)

extern "C" {
int sceAVConfigChangeReg(int setting, unsigned int value);
SceUInt32 vshCtrlRegisterNotifyCallBack(SceUID cb);
SceInt32 vshCtrlUnregisterNotifyCallBack(SceUID cb);
int SceShellUtil_8B69AD27(int enable);
int *SceSystemSettingsCore_5666E5C5(void);
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
}

enum BtSettingsState {
	BT_STATE_IDLE = 0,
	BT_STATE_ENABLING = 1,
	BT_STATE_DISABLING = 2,
	BT_STATE_DELETING = 3,
	BT_STATE_MENU = 4,
	BT_STATE_CONNECTING_SAVED = 5,
	BT_STATE_DISCONNECTING_SAVED = 6,
	BT_STATE_CANCELING_PAIRING = 7,
	BT_STATE_PAIRING = 8,
	BT_STATE_PAIRING_PIN_SENT = 9,
	BT_STATE_MAX_CONNECTED = 10,
	BT_STATE_EXITING = 11
};

enum BtDeviceType {
	BT_DEV_TYPE_UNKNOWN = 0,
	BT_DEV_TYPE_PC = 1,
	BT_DEV_TYPE_PHONE = 2,
	BT_DEV_TYPE_HEADSET = 3,
	BT_DEV_TYPE_SPEAKER = 4,
	BT_DEV_TYPE_MOUSE = 5,
	BT_DEV_TYPE_KEYBOARD = 6,
	BT_DEV_TYPE_PRINTER = 7
};

enum BtDeviceCategory {
	BT_DEV_CAT_OTHER = 0,
	BT_DEV_CAT_AUDIO = 1,
	BT_DEV_CAT_HID = 2
};

enum BtControllerType {
	BT_CTRL_DS3 = 0,
	BT_CTRL_DS4 = 1,
	BT_CTRL_OTHER = 2
};

struct BtDeviceInfo {
	paf::string id;
	uint32_t cod;
	uint64_t mac;
	paf::string name;
	paf::ui::Widget *icon;
	paf::ui::Widget *item;
};

class BtDeviceList {
public:
	BtDeviceList();
	~BtDeviceList();

	void clear();
	BtDeviceInfo *findById(const char *id);
	BtDeviceInfo *findByMac(uint64_t mac);
	BtDeviceInfo *createDeviceInfo(uint32_t cod, uint64_t mac, const char *name);
	bool add(uint32_t cod, uint64_t mac, const char *name);
	bool add(const SceBtRegisteredInfo *info);
	bool add(const BtDeviceInfo *info);
	ButtonElement *createButtonElement(const char *id, const char *title);
	void removeByMac(uint64_t mac);
	int getDeviceType(uint32_t cod);
	paf::wstring getProfileString(uint32_t profiles, paf::Plugin *plugin);
	int getDeviceCategory(uint32_t cod);
	int getControllerType(const char *id);
	const char *getNameById(const char *id);

	paf::list<BtDeviceInfo *> m_list;
	const char *m_selected_id;
};

typedef void (*BtDialogButtonCallback)(int32_t button, void *userdata);
typedef void (*BtCommonDialogCallback)(int32_t button);
typedef void (*BtWidgetEventCallback)(int32_t event_id, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userdata);

struct BtLocalDialogCallbackData {
	BtDialogButtonCallback callback;
	void *userdata;
};

class BluetoothDialog {
public:
	BluetoothDialog(paf::Plugin *plugin);
	~BluetoothDialog();

	int32_t openLocalDialog(const paf::IDParam &title_id, const char *text,
				int32_t button_mode, int32_t content_type,
				BtDialogButtonCallback button_cb,
				BtWidgetEventCallback text_cb,
				BtWidgetEventCallback cancel_cb,
				void *userdata);
	int32_t openMessageDialog(const paf::IDParam &msg_id, int32_t layout_type,
				  BtCommonDialogCallback cb, void *userdata);
	int32_t openInputDialog(const paf::IDParam &msg_id,
				BtCommonDialogCallback cb, void *userdata);
	int32_t closeInputDialog();
	int32_t openErrorDialog(int32_t error_kind, int32_t error_code);
	int32_t openMaxDeviceDialog(int32_t unused);
	void closeDialog();

	static void onLocalDialogButton(int32_t event_id, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userdata);

	paf::Plugin *m_plugin;
	paf::ui::Plane *m_bg_plane;
	paf::ui::Widget *m_dialog_widget;
	int32_t m_dialog_id;
	int32_t m_max_device_dialog_id;
};

class BluetoothSettings {
public:
	BluetoothSettings(paf::Plugin *plugin);
	~BluetoothSettings();

	void onPageInit(const char *page_id, int32_t flag, paf::ui::Scene *page);
	void onPageOpen(const char *page_id, int32_t is_back, paf::ui::Scene *page);
	void onPageClose(const char *page_id, int32_t flag, paf::ui::Scene *page);
	int32_t onCheckVisible(const char *id, bool *visible);
	int32_t onInitElement(const char *id, Element *element);
	int32_t onInitWidget(const char *id, paf::ui::Widget *widget);
	int32_t onElementClick(const char *id, const char *value, paf::ui::Widget *widget);
	int32_t onValueChanged(const char *id, const char *value, paf::ui::Widget *widget);
	void onSystemEvent(const int32_t *event);
	void shutdown();

	void setupDeviceIcon(BtDeviceInfo *info, paf::ui::Widget *parent);

	static void onListViewLayout(int32_t event_id, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userdata);
	static void setInquiryEnabled(bool enable);
	static void showErrorAndReset(int32_t error_kind, int32_t error_code);
	static void reloadRegisteredDevices();
	static void updateConnectionStatus();
	static void updateStatusIcon(paf::ui::Widget *icon, int32_t conn_state);
	static void hideBusyIndicator();
	static void showBusyIndicator();
	static int btDriverCallback(int notifyId, int notifyCount, int notifyArg, void *common);
	static int dsDriverCallback(int notifyId, int notifyCount, int notifyArg, void *common);
	static void onCheckCallbackTimer(int32_t event_id, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userdata);
	static void updateAudioStreamIcon(paf::ui::Widget *item, int32_t conn_state);
	static void onStatusPollTimer(int32_t event_id, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userdata);
	static void onConnectButton(int32_t event_id, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userdata);
	static void onDisconnectButton(int32_t event_id, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userdata);
	static void onDeleteButton(int32_t event_id, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userdata);
	static void onDeviceFoundTask(void *arg);
	static void onConnectTask(void *arg);
	static void onDeleteTask(void *arg);
	static void onPinInputTask(void *arg);
	static void onSspTask(void *arg);
	static void onRegisterTask(void *arg);
	static void onStatusUpdateTask(void *arg);
	static void onCancelPairingDialog(int32_t button);
	static void onPinInputDialogResult(int32_t button);
	static void onPasskeyDisplayButton(int32_t button, void *userdata);
	static void onSspConfirmButton(int32_t button, void *userdata);
	static void onSearchInfoLayout(int32_t event_id, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userdata);
	static void onDeviceTitleLayout(int32_t event_id, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userdata);
	static void onAudioDeviceTitleLayout(int32_t event_id, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userdata);
	static void onGuideTextLayout(int32_t event_id, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userdata);
	static void onDeviceItemClick(int32_t event_id, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userdata);

	paf::Plugin *m_plugin;
	int32_t m_bt_mic;
	SceUID m_bt_cb_id;
	SceUID m_ds_cb_id;
	const char *m_current_page;
	paf::thread::Mutex *m_wait_mutex;
	paf::thread::Cond *m_wait_cond;
};

#endif /* SETTINGS_BLUETOOTH_SETTINGS_PLUGIN_H */
