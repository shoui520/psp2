/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * Internal types, constants, RCO resource IDs, error codes, and module interfaces.
 */
#ifndef _SHELL_IMPOSE_NET_PLUGIN_H
#define _SHELL_IMPOSE_NET_PLUGIN_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_list_view.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <netctl/netctl_internal.h>

/* Sony inlines vector<unsigned int>'s destructor everywhere in this module */
PAF_VECTOR_INLINE_DTOR(unsigned int)

/* SceImposeNet error codes (0x801024xx) */
#define IMPOSE_NET_ERR_NO_MEMORY		((int32_t)0x80102400)
#define IMPOSE_NET_ERR_CANCELED			((int32_t)0x80102401)
#define IMPOSE_NET_ERR_ABORTED			((int32_t)0x80102402)
#define IMPOSE_NET_ERR_INVALID_PARAM		((int32_t)0x80102403)
#define IMPOSE_NET_ERR_INTERNAL			((int32_t)0x80102404)
#define IMPOSE_NET_ERR_SCAN_FAILED		((int32_t)0x80102405)
#define IMPOSE_NET_ERR_CONNECT_FAILED		((int32_t)0x80102406)
#define IMPOSE_NET_ERR_CONNECT_TIMEOUT		((int32_t)0x80102407)
#define IMPOSE_NET_ERR_CONFIG_FULL		((int32_t)0x80102409)
#define IMPOSE_NET_ERR_INVALID_SSID		((int32_t)0x8010240A)

/* SceNet / SceNetCtl error codes checked by ImposeNet */
#define IMPOSE_NET_ERR_NET_80411412		((int32_t)0x80411412)
#define IMPOSE_NET_ERR_WLAN_80411600		((int32_t)0x80411600)
#define IMPOSE_NET_ERR_WLAN_80411601		((int32_t)0x80411601)
#define IMPOSE_NET_ERR_WLAN_80411602		((int32_t)0x80411602)
#define IMPOSE_NET_ERR_WLAN_80411603		((int32_t)0x80411603)
#define IMPOSE_NET_ERR_WLAN_80411604		((int32_t)0x80411604)
#define IMPOSE_NET_ERR_WLAN_80411605		((int32_t)0x80411605)
#define IMPOSE_NET_ERR_WLAN_80411606		((int32_t)0x80411606)
#define IMPOSE_NET_ERR_WLAN_80411607		((int32_t)0x80411607)
#define IMPOSE_NET_ERR_WLAN_80411608		((int32_t)0x80411608)
#define IMPOSE_NET_ERR_NETCTL_BUSY		((int32_t)0x80412187)
#define IMPOSE_NET_ERR_NETCTL_SCAN_IN_PROGRESS	((int32_t)0x80412199)
#define IMPOSE_NET_ERR_PAF_NOT_FOUND		((int32_t)0x80AF0025)

/* RCO template, widget, texture, and message ID hashes (computed from binary) */
#define IMPOSE_NET_ID_BUSY_TMPL			0x07DF6605U
#define IMPOSE_NET_ID_BUSY_INDICATOR		0x1332D6FCU
#define IMPOSE_NET_ID_LIST_ITEM_TMPL		0x5E6986B7U
#define IMPOSE_NET_ID_LIST_ITEM_ROOT		0x63678FEEU
#define IMPOSE_NET_ID_ITEM_BUTTON		0x224390D9U
#define IMPOSE_NET_ID_ITEM_TITLE_TEXT		0x2FBCDEAEU
#define IMPOSE_NET_ID_ITEM_SIGNAL_ICON		0x82B1F430U
#define IMPOSE_NET_ID_ITEM_LOCK_ICON		0x35937C17U
#define IMPOSE_NET_ID_ITEM_SAVED_ICON		0x79E00D5CU
#define IMPOSE_NET_ID_ITEM_SETUP_ICON		0x202F570CU
#define IMPOSE_NET_ID_ITEM_SUB_ICON		0xDD31503BU

#define IMPOSE_NET_ID_KEY_DLG_BASE_TMPL		0x3A918C2CU
#define IMPOSE_NET_ID_KEY_DLG_WIDGET		0x438C7285U
#define IMPOSE_NET_ID_KEY_DLG_CONTENT_TMPL	0x63AFEDA2U
#define IMPOSE_NET_ID_KEY_TITLE_TEXT		0x34B37956U
#define IMPOSE_NET_ID_KEY_SSID_TEXT		0xBD330F62U
#define IMPOSE_NET_ID_KEY_SECURITY_TEXT		0x1CD88BDAU
#define IMPOSE_NET_ID_KEY_TEXT_BOX		0xDABA4EE5U
#define IMPOSE_NET_ID_KEY_SHOW_CHECKBOX		0x8F6754C3U
#define IMPOSE_NET_ID_KEY_CANCEL_BTN		0x7BA0DBA0U
#define IMPOSE_NET_ID_KEY_OK_BTN		0xF0449DC8U
#define IMPOSE_NET_ID_KEY_TEXT_BOX_TEX		0x35E0295DU
#define IMPOSE_NET_ID_ETH_WAIT_TMPL		0x5B9AE8B8U

/* RCO signal & setup icon textures */
#define IMPOSE_NET_TEX_SIGNAL_1			0xF933CF36U
#define IMPOSE_NET_TEX_SIGNAL_2			0xF5B0408BU
#define IMPOSE_NET_TEX_SIGNAL_3			0x03180661U
#define IMPOSE_NET_TEX_SIGNAL_4			0x1934A97AU
#define IMPOSE_NET_TEX_SIGNAL_5			0x5E85B495U
#define IMPOSE_NET_TEX_WIRED			0x5D0AF519U
#define IMPOSE_NET_TEX_WPS			0x1761F83DU
#define IMPOSE_NET_TEX_AOSS			0x46F9796BU
#define IMPOSE_NET_TEX_RAKURAKU			0xE4482118U

/* RCO localized message strings */
#define IMPOSE_NET_MSG_TITLE_SELECT_AP		0xF5D2E340U
#define IMPOSE_NET_MSG_CONNECTING_FMT		0x500E7607U
#define IMPOSE_NET_MSG_WIRED			0xAA4C3F7EU
#define IMPOSE_NET_MSG_PLAYSTATION_SPOT		0xEC126CA9U
#define IMPOSE_NET_MSG_CONFIRM_WIFI_ON		0xDB05B3A9U
#define IMPOSE_NET_MSG_CONFIRM_DISCONNECT_ADHOC	0xC42F213AU
#define IMPOSE_NET_MSG_WAIT_ETH_CABLE		0x25D12C74U
#define IMPOSE_NET_MSG_KEY_PROMPT_TITLE		0x8C361518U
#define IMPOSE_NET_MSG_KEY_SSID_PREFIX		0x36BBC887U
#define IMPOSE_NET_MSG_KEY_SEC_PREFIX		0x0B265DA0U
#define IMPOSE_NET_MSG_KEY_SEC_WEP		0x6A8F019FU
#define IMPOSE_NET_MSG_KEY_SEC_WPA		0xD693B4EEU
#define IMPOSE_NET_MSG_SETUP_MANUAL		0x8BB27DD5U
#define IMPOSE_NET_MSG_SETUP_RAKURAKU		0x1B44C32BU
#define IMPOSE_NET_MSG_SETUP_AOSS		0xFB59EC87U
#define IMPOSE_NET_MSG_SETUP_WPS		0xE1E33705U
#define IMPOSE_NET_MSG_CONFIG_FULL_FMT		0x86672A8DU
#define IMPOSE_NET_MSG_INVALID_SSID		0x97B84973U
#define IMPOSE_NET_MSG_INVALID_WEP_KEY		0xEB96F41CU
#define IMPOSE_NET_MSG_INVALID_WPA_KEY		0xC3E0306AU
#define IMPOSE_NET_MSG_ERR_AUTO_RESOLVE		0xC51AA4A4U
#define IMPOSE_NET_MSG_ERR_TIMEOUT		0x27E1BF18U
#define IMPOSE_NET_MSG_ERR_80411412		0x3B7051CDU
#define IMPOSE_NET_MSG_ERR_80411601		0x10F96F60U
#define IMPOSE_NET_MSG_ERR_80411602_03		0xB653A742U
#define IMPOSE_NET_MSG_ERR_80411604_05		0x5D325893U
#define IMPOSE_NET_MSG_ERR_80411607		0x52D3CD67U
#define IMPOSE_NET_MSG_ERR_804114XX		0x50C42E45U
#define IMPOSE_NET_MSG_ERR_804115XX		0x52FBEA92U

/* Timer & event IDs */
#define IMPOSE_NET_TIMER_RESCAN			0x01000001
#define IMPOSE_NET_TIMER_CONNECT_TIMEOUT	0x01000002
#define IMPOSE_NET_EVENT_SCROLL			0x00100008

/* Preset PlayStation Spot WPA key (Japan region) */
#define IMPOSE_NET_PS_SPOT_SSID			"PLAYSTATION"
#define IMPOSE_NET_PS_SPOT_WPA_KEY		"3da3c1c0eaf40bb509317fb58f54c461b67928808bf2d596af8a7a85649f5b08"

/* Dialog / UI states of ImposeNetController */
enum ImposeNetState {
	IMPOSE_NET_STATE_NONE = 0,
	IMPOSE_NET_STATE_CONFIRM_WIFI = 1,
	IMPOSE_NET_STATE_CONFIRM_ADHOC = 2,
	IMPOSE_NET_STATE_AP_LIST = 3,
	IMPOSE_NET_STATE_KEY_INPUT = 4,
	IMPOSE_NET_STATE_CONNECTING = 6,
	IMPOSE_NET_STATE_ERROR = 7,
	IMPOSE_NET_STATE_WAIT_ETH = 9,
	IMPOSE_NET_STATE_AUTO_EXIT = 10
};

/* UI actions delivered from ImposeNetUi to ImposeNetController */
enum ImposeNetUiAction {
	IMPOSE_NET_ACTION_OK = 0,
	IMPOSE_NET_ACTION_CANCEL = 1,
	IMPOSE_NET_ACTION_LIST_CLOSE = 2,
	IMPOSE_NET_ACTION_CONNECT_SHOWN = 3,
	IMPOSE_NET_ACTION_SELECT_AP = 4,
	IMPOSE_NET_ACTION_SELECT_WIRED = 5,
	IMPOSE_NET_ACTION_SELECT_SETUP = 6
};

/* Settings app Wi-Fi setup modes */
enum ImposeNetSettingsMode {
	IMPOSE_NET_SETTINGS_WPS = 0,
	IMPOSE_NET_SETTINGS_AOSS = 1,
	IMPOSE_NET_SETTINGS_RAKURAKU = 2,
	IMPOSE_NET_SETTINGS_MANUAL = 3
};

/* Result returned via the plugin's completion callback */
struct ImposeNetResult {
	int32_t configId;
	int32_t launchedAppPid;
	int32_t launchedSettings;
};

typedef void (*ImposeNetDoneCallback)(ImposeNetResult result, int32_t resultCode,
				      void *userdata);

/* 200-byte Wi-Fi access point entry (scanned / registered / display) */
struct ImposeNetApEntry {
	ImposeNetApEntry()
	{
	}

	/* a copy leaves regPath behind: SaveSelectedToRegistry sets it on the selected entry only */
	ImposeNetApEntry(const ImposeNetApEntry &other)
		: configId(other.configId), rssiPercentage(other.rssiPercentage),
		  security(other.security), device(other.device), isRegistered(other.isRegistered),
		  confType(other.confType), confSerialNo(other.confSerialNo), isInRange(other.isInRange)
	{
		sce_paf_memcpy(confName, other.confName, sizeof(confName));
		sce_paf_memcpy(ssid, other.ssid, sizeof(ssid));
		sce_paf_memcpy(securityKey, other.securityKey, sizeof(securityKey));
	}

	char confName[65];		/* +0x00 */
	char ssid[33];			/* +0x41 */
	char securityKey[65];		/* +0x62 */
	char padKey;			/* +0xA3 */
	const char *regPath;		/* +0xA4 */
	uint32_t configId;		/* +0xA8 */
	uint32_t rssiPercentage;	/* +0xAC */
	uint32_t security;		/* +0xB0: 0=none, 1=WEP, 2=WPA */
	uint32_t device;		/* +0xB4: 0=Wi-Fi */
	uint32_t isRegistered;		/* +0xB8 */
	uint32_t confType;		/* +0xBC */
	uint32_t confSerialNo;		/* +0xC0 */
	bool isInRange;			/* +0xC4 */
	char padEnd[3];			/* +0xC5..+0xC7 */
};

typedef char ImposeNetApEntrySizeCheck[sizeof(ImposeNetApEntry) == 200 ? 1 : -1];

/* Forward declarations */
class ImposeNetUi;
class ImposeNetApData;
class ImposeNetNetwork;
class ImposeNetAppLauncher;
class ImposeNetController;

/* ========================================================================= */
/* impose_net_util.cpp                                                       */
/* ========================================================================= */

void ImposeNetUtilSetPlugin(paf::Plugin *plugin);
void ImposeNetUtilClearPlugin(void);
paf::Plugin *ImposeNetUtilGetPlugin(void);
const wchar_t *ImposeNetUtilGetString(const paf::IDParam &id);
bool ImposeNetUtilValidateString(const paf::wstring &str, int32_t mode);
int32_t ImposeNetUtilValidateWepKey(const paf::wstring &key);
int32_t ImposeNetUtilValidateWpaKey(const paf::wstring &key);
int32_t ImposeNetUtilOpenTemplate(paf::ui::Widget *parent, const paf::IDParam &tmplId);
int32_t ImposeNetUtilShowLayoutDialog(const paf::wstring &text,
				      const CommonGuiDialogLayout *layout,
				      CommonGuiDialogHandler *handler);
void ImposeNetUtilReleaseDialog(int32_t dialogId);
int32_t ImposeNetUtilShowErrorParamDialog(const CommonGuiMessageDialogParam *param,
					  CommonGuiDialogHandler *handler,
					  CommonGuiMessageDialogOpenHandler *openHandler);
int32_t ImposeNetUtilShowConfirmDialog(const paf::IDParam &msgId,
				       CommonGuiDialogHandler *handler);
paf::IDParam ImposeNetUtilResolveNetErrorId(int32_t errorCode, bool *outFound);
int32_t ImposeNetUtilShowErrorDialog(const paf::IDParam &msgId, int32_t errorCode,
				     CommonGuiDialogHandler *handler,
				     CommonGuiMessageDialogOpenHandler *openHandler);
int32_t ImposeNetUtilSetDialogOpenCallback(int32_t dialogId,
					   CommonGuiDialogOpenFunction func, void *arg);
paf::ui::Scene *ImposeNetUtilOpenKeyInputPage(
	const paf::IDParam &titleId, const paf::IDParam &secId,
	const char *ssid, const paf::wstring *initialKey,
	int32_t imeType, uint32_t maxLen, bool passwordMode,
	paf::ui::HandlerCB onEditBegin, paf::ui::HandlerCB onEditEnd,
	paf::ui::HandlerCB onEnter, paf::ui::HandlerCB onTextChanged,
	paf::ui::HandlerCB onOk, paf::ui::HandlerCB onCancel,
	paf::ui::HandlerCB onShowKeyToggle, void *userdata);
void ImposeNetUtilCloseKeyInputPage(void);
int32_t ImposeNetUtilShowEthWaitDialog(const paf::IDParam &msgId,
				       CommonGuiDialogHandler *handler);
uint32_t ImposeNetUtilGetProcessTimeSec(void);
bool ImposeNetUtilIsUsingMobileData(void);
int32_t ImposeNetUtilCheckKeyValid(const paf::wstring &key, int32_t security);
int32_t ImposeNetUtilReadAndCheckKey(paf::wstring *outKey, int32_t security);
int32_t ImposeNetUtilSetKeyOkEnabled(bool enabled);
int32_t ImposeNetUtilShiftDialogForIme(paf::ui::Widget *textBox, bool imeOpen);
void ImposeNetUtilAcquireInputOwnership(void);
void ImposeNetUtilReleaseInputOwnership(void);
bool ImposeNetUtilSupportsWired(void);

/* ========================================================================= */
/* impose_net_job_queue.cpp                                                  */
/* ========================================================================= */

namespace paf {
namespace job {
class JobQueue;
}
}

class ImposeNetJobQueueManager {
public:
	enum QueueIndex {
		QUEUE_ROOT = 0,
		QUEUE_DEFAULT = 1,
		QUEUE_APP_LAUNCH = 2,
		QUEUE_WAIT_CONN = 3,
		QUEUE_COUNT = 4
	};

	static void Create(void);
	static void Destroy(void);
	static ImposeNetJobQueueManager *GetInstance(void);

	paf::job::JobQueue *GetQueue(int32_t index);
	void InitQueues(void);

	virtual ~ImposeNetJobQueueManager();

	paf::job::JobQueue *m_queues[QUEUE_COUNT];
};

/* ========================================================================= */
/* impose_net_ap_data.cpp                                                    */
/* ========================================================================= */

class ImposeNetApData {
public:
	ImposeNetApData();
	~ImposeNetApData();

	int32_t LoadRegisteredConfigs(void);
	int32_t Init(int32_t execMode);
	void ClearAll(void);
	int32_t FindFreeConfigSlot(uint32_t *outSlot);
	ImposeNetApEntry *FindScannedBySsid(const char *ssid);
	ImposeNetApEntry *FindRegisteredBySsid(const char *ssid);
	ImposeNetApEntry *GetRegisteredAt(uint32_t index);
	ImposeNetApEntry *GetDisplayAt(uint32_t index);
	ImposeNetApEntry *SelectDisplayAt(uint32_t index);
	ImposeNetApEntry *GetSelected(void);
	bool IsRegionJapan(void);
	int32_t SaveSelectedToRegistry(void);
	int32_t IsSelectedRegistered(void);
	void AddScanned(const ImposeNetApEntry &entry);
	void UpdateScanned(const ImposeNetApEntry &entry);
	void UpdateRegistered(const ImposeNetApEntry &entry);
	void RebuildDisplayList(void);
	void SortScannedByRssi(void);
	int32_t LoadNetConfigFromRegistry(int32_t slotIndex, NetCtlNetConfig *outCfg);

	paf::vector<ImposeNetApEntry> m_scanned;	/* +0x00 */
	paf::vector<ImposeNetApEntry> m_registered;	/* +0x10 */
	paf::vector<ImposeNetApEntry> m_display;	/* +0x20 */
	ImposeNetApEntry *m_selected;			/* +0x30 */
	int32_t m_selectedSetupIdx;			/* +0x34 */
	int32_t m_connectedConfigId;			/* +0x38 */
	int32_t m_apAutoConfig;				/* +0x3C */
	paf::wstring m_enteredKey;			/* +0x40 */
	int32_t m_region;				/* +0x4C */
};

/* ========================================================================= */
/* impose_net_network.cpp                                                    */
/* ========================================================================= */

typedef void (*ImposeNetAdhocDoneCb)(void *userdata);
typedef void (*ImposeNetConnectStateCb)(int32_t prevState, int32_t newState,
					int32_t eventCode, int32_t errorCode,
					int32_t reserved, void *userdata);
typedef void (*ImposeNetScanDoneCb)(int32_t errorCode, void *userdata);
typedef void (*ImposeNetEthLinkCb)(int32_t errorCode, void *userdata);

class ImposeNetNetwork {
public:
	ImposeNetNetwork(ImposeNetApData *apData);
	~ImposeNetNetwork();

	void StartPolling(void);
	int32_t RegisterCallbacks(void);
	void StopEthLinkWatch(void);
	void StopPolling(void);
	void UnregisterAll(void);
	int32_t GetMode(void);
	int32_t SetWifiEnabled(int32_t enable);
	int32_t GetWifiEnabled(int32_t *outEnabled);
	int32_t DisconnectAdhoc(ImposeNetAdhocDoneCb cb, void *userdata);
	int32_t ConnectEthernet(void);
	int32_t ConnectSelected(ImposeNetConnectStateCb cb, void *userdata);
	int32_t ClearConnectCallback(void);
	int32_t DisconnectInet(void);
	int32_t SetScanCallback(ImposeNetScanDoneCb cb, void *userdata);
	int32_t StartNextScanStep(void);
	void ProcessScanResult(void);
	int32_t CheckEthLink(bool *outLinked);
	int32_t StartEthLinkWatch(ImposeNetEthLinkCb cb, void *userdata);
	bool IsScanning(void);
	void OnInetEvent(int32_t prevState, int32_t newState, int32_t eventCode,
			 int32_t errorCode, int32_t reserved);

	static void OnEthWatchTick(void *userdata);
	static void OnAdhocCallback(int32_t prevState, int32_t newState, int32_t eventCode,
				    int32_t errorCode, int32_t reserved, void *userdata);
	static void OnInetCallback(int32_t prevState, int32_t newState, int32_t eventCode,
				   int32_t errorCode, int32_t reserved, void *userdata);
	static void OnPollTick(void *userdata);

	ImposeNetApData *m_apData;			/* +0x00 */
	int32_t m_adhocCbId;				/* +0x04 */
	int32_t m_inetCbId;				/* +0x08 */
	uint32_t m_hiddenScanCursor;			/* +0x0C */
	ImposeNetAdhocDoneCb m_adhocDoneCb;		/* +0x10 */
	ImposeNetConnectStateCb m_connectCb;		/* +0x14 */
	ImposeNetScanDoneCb m_scanDoneCb;		/* +0x18 */
	ImposeNetEthLinkCb m_ethLinkCb;			/* +0x1C */
	void *m_adhocUserdata;				/* +0x20 */
	void *m_connectUserdata;			/* +0x24 */
	void *m_scanUserdata;				/* +0x28 */
	void *m_ethUserdata;				/* +0x2C */
	int32_t m_scanPhase;				/* +0x30 */
	uint32_t m_pendingEvents;			/* +0x34 */
	int32_t m_hiddenScanCount;			/* +0x38 */
	int32_t m_unused3C;				/* +0x3C */
	bool m_scanWasBusy;				/* +0x40 */
	bool m_pollRegistered;				/* +0x41 */
	char m_scanAlign[2];				/* +0x42 */
	int32_t m_evPrevState;				/* +0x44 */
	int32_t m_evNewState;				/* +0x48 */
	int32_t m_evCode;				/* +0x4C */
	int32_t m_evError;				/* +0x50 */
	int32_t m_evReserved;				/* +0x54 */
	bool m_isConnectingWifi;			/* +0x58 */
	bool m_isConnectingEth;				/* +0x59 */
	char m_connectAlign[2];				/* +0x5A */
};

/* ========================================================================= */
/* impose_net_ui.cpp                                                         */
/* ========================================================================= */

typedef void (*ImposeNetUiActionCb)(int32_t action, void *userdata);

class ImposeNetUi {
public:
	ImposeNetUi(ImposeNetApData *apData);
	~ImposeNetUi();

	void SetupBusyIndicator(void);
	void ShowApList(void);
	void CloseApList(void);
	void ShowApListScene(void);
	void HideApListScene(void);
	void ShowConfirmWifiDialog(void);
	void CloseConfirmWifiDialog(void);
	void ShowConfirmAdhocDialog(void);
	void CloseConfirmAdhocDialog(void);
	void ShowKeyInputDialog(void);
	void CloseKeyInputDialog(void);
	void ShowConnectingDialog(const paf::wstring &message);
	void CloseConnectingDialog(void);
	void ShowEthWaitDialog(void);
	void CloseEthWaitDialog(void);
	void ShowErrorDialog(const paf::IDParam &msgId, int32_t errorCode);
	void ShowErrorParamDialog(const CommonGuiMessageDialogParam &param);
	void CloseErrorDialog(void);
	void SetActionCallback(ImposeNetUiActionCb cb, void *userdata);
	void SetApButtonsEnabled(bool enabled);
	void UpdateApItemWidget(paf::ui::Widget *item, uint32_t apIndex);
	void StartBusyIndicator(void);
	void RefreshApList(void);

	void SetupManualRow(paf::ui::Widget *titleText);
	void SetupRakurakuRow(paf::ui::Widget *titleText, paf::ui::Widget *iconPlane);
	void SetupAossRow(paf::ui::Widget *titleText, paf::ui::Widget *iconPlane);
	void SetupWpsRow(paf::ui::Widget *titleText, paf::ui::Widget *iconPlane);
	void BindSetupItem(paf::ui::Widget *item, int32_t setupIdx);
	void BindApItem(paf::ui::Widget *item, int32_t cellIdx);
	void BindWiredItem(paf::ui::Widget *item);

	void SetKeyPageWidgetsFocusable(bool focusable);
	void HandleKeyEditEnd(int32_t type, paf::ui::Handler *widget);
	void HandleKeySubmit(int32_t type, paf::ui::Handler *widget, paf::ui::Event *ev, bool fromEnter);
	void HandleShowKeyToggle(int32_t type, paf::ui::Handler *widget);
	void KillBusyTimer(void);

	static void OnListItemCreate(paf::ui::Widget *item, int32_t seg, int32_t cell, void *userdata);
	static void OnListItemDispose(paf::ui::Widget *item, int32_t seg, int32_t cell, void *userdata);
	static void OnPopupClose(int32_t selectedIdx, void *userdata);
	static int32_t OnConnectDialogOpen(int32_t dialogId, void *userdata);
	static void OnSetupItemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnApItemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnWiredItemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnKeyEditBegin(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnKeyEditEnd(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnKeyEnter(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnKeyTextChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnKeyOk(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnKeyCancel(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnShowKeyToggle(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);
	static void OnShowErrorDeferred(void *userdata);
	static void OnShowErrorParamDeferred(void *userdata);
	static void OnBusyTimerTick(int32_t type, paf::ui::Handler *self, paf::ui::Event *ev, void *userdata);

	ImposeNetApData *m_apData;			/* +0x00 */
	ImposeNetUiActionCb m_actionCb;			/* +0x04 */
	paf::ui::Widget *m_apListScene;			/* +0x08 */
	paf::ui::Scene *m_keyInputScene;		/* +0x0C */
	int32_t m_unused10;				/* +0x10 */
	paf::ui::Widget *m_busyIndicator;		/* +0x14 */
	void *m_actionUserdata;				/* +0x18 */
	int32_t m_unused1C;				/* +0x1C */
	int32_t m_confirmWifiDlgId;			/* +0x20 */
	int32_t m_confirmAdhocDlgId;			/* +0x24 */
	int32_t m_connectingDlgId;			/* +0x28 */
	int32_t m_errorDlgId;				/* +0x2C */
	int32_t m_ethWaitDlgId;				/* +0x30 */
	int32_t m_displayedApCount;			/* +0x34 */
	bool m_connectingCanceled;			/* +0x38 */
	char m_cancelAlign[3];				/* +0x39 */
	int32_t m_keyEditState;				/* +0x3C */
	paf::IDParam m_pendingErrorMsgId;		/* +0x40 */
	int32_t m_pendingErrorCode;			/* +0x50 */
	int32_t m_errorParamAlign;			/* +0x54 */
	CommonGuiMessageDialogParam m_pendingErrorParam; /* +0x58 (align 8, size 192 -> 0x118) */
};

/* ========================================================================= */
/* impose_net_app_launch.cpp                                                 */
/* ========================================================================= */

typedef void (*ImposeNetAppLaunchCb)(int32_t status, void *userdata);

class ImposeNetAppLauncher {
public:
	ImposeNetAppLauncher();
	~ImposeNetAppLauncher();

	int32_t LaunchSettings(int32_t mode, ImposeNetAppLaunchCb cb, void *userdata);
	static void OnJobFinished(int32_t jobResult, ImposeNetAppLauncher *launcher);
	void UnregisterAppEvent(void);
	void RegisterAppEvent(void);

	static void OnShellAppActivated(int32_t eventCode, const void *eventData,
					SceSize dataSize, void *userdata);

	int32_t m_status;				/* +0x00 */
	uint8_t m_phase;				/* +0x04 */
	char m_phaseAlign[3];				/* +0x05 */
	int32_t m_settingsPid;				/* +0x08 */
	bool m_eventRegistered;				/* +0x0C */
	char m_eventAlign[3];				/* +0x0D */
	ImposeNetAppLaunchCb m_callback;		/* +0x10 */
	void *m_userdata;				/* +0x14 */
};

/* ========================================================================= */
/* impose_net_controller.cpp                                                 */
/* ========================================================================= */

class ImposeNetController {
public:
	ImposeNetController();
	~ImposeNetController();

	void Init(paf::Plugin *plugin);
	void Start(paf::Plugin *plugin);
	void Stop(paf::Plugin *plugin);
	void Exit(paf::Plugin *plugin);
	int32_t CreateSubModules(ImposeNetDoneCallback doneCb, void *userdata);
	int32_t MapSetupOption(int32_t setupIdx);
	void FinishOrLaunchSettings(void);
	void CloseCurrentDialogs(void);
	void BeginClose(void);
	void CheckWifiState(void);
	int32_t PrepareConnectionFlow(void);
	void StartFlow(ImposeNetDoneCallback doneCb, void *userdata);
	void OnImeLoadedInternal(void);
	void StartConnect(int32_t result, void *userdata);
	int32_t EnqueueWaitPrepareConnect(void);
	void KillRescanTimer(void);
	void KillConnectTimer(void);
	int32_t StartEthConnect(void);
	void ReturnToApListOrKeyInput(void);
	void HandleUiOk(void);
	void HandleUiAction(int32_t action);
	void HandleAppLaunchResult(int32_t status);
	void HandleAdhocDisconnected(void);
	void LoadImePlugin(void);
	void HandleScanComplete(int32_t errorCode);
	void HandleConnectState(int32_t prevState, int32_t newState,
				int32_t eventCode, int32_t errorCode);
	void HandleRescanTimer(void);

	static void OnImePluginLoaded(paf::Plugin *plugin);
	static void OnImePluginUnloaded(const char *name);
	static void OnUnloadImeTick(void *userdata);
	static void OnUiActionCallback(int32_t action, void *userdata);
	static void OnAppLaunchCallback(int32_t status, void *userdata);
	static void OnAdhocDoneCallback(void *userdata);
	static void OnScanDoneCallback(int32_t errorCode, void *userdata);
	static void OnConnectStateCallback(int32_t prevState, int32_t newState,
					   int32_t eventCode, int32_t errorCode,
					   int32_t reserved, void *userdata);
	static void OnRescanTimerCallback(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *ev, void *userdata);
	static void OnConnectTimeoutCallback(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *ev, void *userdata);
	static void OnEthLinkReadyCallback(int32_t errorCode, void *userdata);

	ImposeNetUi *m_ui;				/* +0x00 */
	ImposeNetApData *m_apData;			/* +0x04 */
	ImposeNetNetwork *m_network;			/* +0x08 */
	ImposeNetAppLauncher *m_launcher;		/* +0x0C */
	ImposeNetDoneCallback m_doneCb;			/* +0x10 */
	void *m_doneUserdata;				/* +0x14 */
	uint32_t m_execMode;				/* +0x18 */
	int32_t m_state;				/* +0x1C */
	int32_t m_resultCode;				/* +0x20 */
	paf::graph::SurfacePool *m_imeSurfacePool;	/* +0x24 */
	paf::memory::HeapAllocator *m_imeHeap;		/* +0x28 */
	void *m_memblockAddr;				/* +0x2C */
	bool m_initialScanDone;				/* +0x30 */
	bool m_closing;					/* +0x31 */
	bool m_launchingSettings;			/* +0x32 */
	bool m_connectDialogShown;			/* +0x33 */
	bool m_prepareReady;				/* +0x34 */
	bool m_waitingConnect;				/* +0x35 */
	char m_flagsAlign[2];				/* +0x36 */
	ImposeNetResult m_result;			/* +0x38..+0x43 */
	int32_t m_imeLoadState;				/* +0x44: 0=none, 1=loading, 2=loaded, 3=pending_unload */
	bool m_pendingSettingsLaunch;			/* +0x48 */
	char m_launchAlign[3];				/* +0x49 */
};

/* ========================================================================= */
/* impose_net_sys.cpp (SceShell NetCtl wrappers + Registry helpers)          */
/* ========================================================================= */

int32_t ImposeNetSysRegisterInetCallback(NetCtlEventCallback cb, void *arg, int32_t *outId);
int32_t ImposeNetSysUnregisterInetCallback(int32_t cid);
int32_t ImposeNetSysRegisterAdhocCallback(NetCtlEventCallback cb, void *arg, int32_t *outId);
int32_t ImposeNetSysUnregisterAdhocCallback(int32_t cid);
int32_t ImposeNetSysConnect(const NetCtlNetConfig *cfg);
int32_t ImposeNetSysDisconnect(void);
int32_t ImposeNetSysDisconnectAdhoc(void);
int32_t ImposeNetSysGetMode(int32_t *outMode);
int32_t ImposeNetSysSetWifiEnabled(int32_t enable);
int32_t ImposeNetSysGetWifiEnabled(int32_t *outEnabled);
int32_t ImposeNetSysUpdateRegConfig(const NetCtlRegConfig *entries, uint32_t count);
int32_t ImposeNetSysStartScan(const char **ssids, uint32_t count);
int32_t ImposeNetSysGetScanBssidList(SceNetEtherAddr *outList, uint32_t maxCount);
int32_t ImposeNetSysGetSingleSsidScanInfo(NetCtlScanInfo *outInfo, void *outIe, SceSize *ioIeSize);
int32_t ImposeNetSysGetHiddenScanBssidList(SceNetEtherAddr *outList, uint32_t maxCount);
int32_t ImposeNetSysGetScanInfoByBssid(const SceNetEtherAddr *bssid, NetCtlScanInfo *outInfo,
				       void *outIe, SceSize *ioIeSize);
int32_t ImposeNetSysGetHiddenScanInfoByBssid(const SceNetEtherAddr *bssid, NetCtlScanInfo *outInfo,
					     void *outIe, SceSize *ioIeSize);
int32_t ImposeNetSysGetEthLinkStatus(int32_t ifId, int32_t *outStatus);

int32_t ImposeNetRegSetValueByStr(const char *fullPath, const char *valueStr);
int32_t ImposeNetRegGetValueAsStr(const char *fullPath, char *outBuf, uint32_t bufSize);
int32_t ImposeNetRegSetValueByInt(const char *fullPath, int32_t value);
int32_t ImposeNetRegGetValueAsInt(const char *fullPath, int32_t *outValue);
int32_t ImposeNetRegSetStr(const char *dir, const char *key, const char *val);
int32_t ImposeNetRegGetStr(const char *dir, const char *key, char *outBuf, uint32_t bufSize);
int32_t ImposeNetRegSetInt(const char *dir, const char *key, int32_t val);
int32_t ImposeNetRegGetInt(const char *dir, const char *key, int32_t *outVal);
int32_t ImposeNetRegResetCategory(const char *dir);
int32_t ImposeNetRegGetRegion(void);
int32_t ImposeNetRegSetSsid(const char *dir, const char *key, const char *ssid);

/* ========================================================================= */
/* impose_net_tel_client.cpp                                                 */
/* ========================================================================= */

int32_t ImposeNetTelGetGeneralLogicState(int32_t *outState);
int32_t ImposeNetTelGetEnableWwan(int32_t *outEnabled);

/* Locale formatter (vsh/app/common/src/locale_format/locale_format.cpp) */
#include <locale_format/locale_format.h>

/* Shell & AppMgr & RegMgr externs */
extern "C" {
int SceShell_E3D3A162(int eventCode, void (*cb)(int, const void *, SceSize, void *), void *arg);
int SceShell_83D16CA8(int eventCode, void (*cb)(int, const void *, SceSize, void *), void *arg);
int SceShell_99893E59(const char *titleId, const char *param, const void *option);
int sceAppMgrGetStatusByName(const char *name, void *status);
int sceAppMgrGetStatusByAppId(int appId, void *status);
int sceAppMgrGetAppIdByAppId(int appId);
int sceRegMgrGetKeysInfo(const char *category, void *keysInfo, int count);
int sceRegMgrSetKeyStr(const char *category, const char *name, const char *buf, SceSize size);
int sceRegMgrGetKeyStr(const char *category, const char *name, char *buf, SceSize size);
int sceRegMgrSetKeyInt(const char *category, const char *name, int val);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *val);
int sceRegMgrResetRegistryLv(const char *category, int level);
int sceRegMgrSrvGetRegion(void);
int sceNetEthGetLinkStatus(int ifId, int *outStatus);
int sceClibPrintf(const char *fmt, ...);
unsigned int sceClibLookCtypeTable(unsigned int c);
SceUInt64 sceKernelGetProcessTimeWide(void);
int sceKernelGetProcessTime(SceKernelSysClock *pSysClock);
}

#endif /* _SHELL_IMPOSE_NET_PLUGIN_H */
