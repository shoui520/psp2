#ifndef WIFI_SETTINGS_INTERNAL_H
#define WIFI_SETTINGS_INTERNAL_H

#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/vector>
#include <std/algorithm>
#include <common/encoded_string.h>
#include <common/string_util.h>
#include <common/char_encoding.h>
#include <common/main_thread_call_list.h>
#include <thread/thread.h>
#include <net/net.h>
#include <net/socket.h>
#include <net/ether.h>
#include <plugin.h>
#include <job/job.h>
#include <widget/core/widget.h>
#include <widget/w_busyindicator.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_plane.h>
#include <widget/w_dialog.h>
#include <widget/w_box.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scene.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <versatileparam/idparam.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>

/* RAII wrapper over ScePafMisc EncodedString exports used throughout wifi_settings_plugin */
class WifiEncodedStr {
public:
	explicit WifiEncodedStr(const char *utf8) { ScePafMisc_C11CB5E4(&m_enc, utf8, 1); }
	explicit WifiEncodedStr(const wchar_t *utf16) { ScePafMisc_DCBA2BD4(&m_enc, utf16, 2); }
	explicit WifiEncodedStr(const paf::wstring &utf16) { ScePafMisc_7709D1B2(&m_enc, utf16, 2); }
	~WifiEncodedStr() { ScePafMisc_B45A7521(&m_enc); }

	paf::string GetString() const { return paf::string(ScePafMisc_A7C6AF5C(&m_enc)); }
	paf::wstring GetWString() const { return ScePafMisc_1BE491D4(&m_enc); }
	const char *c_str() const { return ScePafMisc_A7C6AF5C(&m_enc); }
	const wchar_t *wc_str() const { return ScePafMisc_53948F03(&m_enc); }

	static inline void AssignFromUtf8(paf::wstring &dst, const char *utf8)
	{
		paf::common::EncodedString enc;
		dst = ScePafMisc_53948F03(ScePafMisc_C11CB5E4(&enc, utf8, 1));
		ScePafMisc_B45A7521(&enc);
	}

	static inline SceInt32 AtoiFromWstring(const paf::wstring &utf16)
	{
		paf::common::EncodedString enc;
		SceInt32 val = sce_paf_atoi(ScePafMisc_A7C6AF5C(ScePafMisc_7709D1B2(&enc, utf16, 2)));
		ScePafMisc_B45A7521(&enc);
		return val;
	}

private:
	mutable paf::common::EncodedString m_enc;
};

extern "C" {
extern const char *s_okButtonId;
extern const char *s_cancelButtonId;
}

/* Exported by SceSystemSettingsCore (vsh/app/settings/core/generic_page/settings_dialog_page.cpp) */
struct SettingsDialogOpenParam {
	SettingsDialogOpenParam() : pageName(NULL), targetPlugin(NULL), animFlags(0) {}
	SettingsDialogOpenParam(const char *name, const paf::wstring &t,
				paf::Plugin *plugin, SceUInt32 flags)
		: pageName(name), title(t), targetPlugin(plugin), animFlags(flags) {}
	const char *pageName;
	paf::wstring title;
	paf::Plugin *targetPlugin;
	SceUInt32 animFlags;
};

struct SettingsDialogButtonParam {
	SettingsDialogButtonParam(paf::ui::HandlerCB cb = NULL)
		: label(paf::wstring((const wchar_t *)NULL, 0)), callback(cb) {}
	paf::wstring label;
	paf::ui::HandlerCB callback;
};

class SettingsDialogPage {
public:
	SettingsDialogPage()
		: m_scene(NULL), m_targetPlugin(NULL), m_mainPlugin(NULL),
		  m_animFlags(0), m_closing(0) {}
	SceInt32 open(const SettingsDialogOpenParam *param);
	void close(SceInt32 animFlags);
	paf::ui::Box *getContainerBox();
	paf::ui::Text *addText(const char *id, const paf::wstring &text, paf::ui::Widget *parent);
	paf::ui::ProgressBar *addProgressBar(const char *id, paf::ui::Widget *parent);
	SceInt32 setupButton(const SettingsDialogButtonParam &param, const char *buttonId,
			     paf::ui::Widget *parent, void *userData);

	paf::string m_pageName;
	paf::ui::Scene *m_scene;
	paf::Plugin *m_targetPlugin;
	paf::Plugin *m_mainPlugin;
	SceUInt32 m_animFlags;
	volatile SceInt32 m_closing;
};

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
}

#define WIFI_ERR_INVALID_ARG    ((SceInt32)0x80100801)
#define WIFI_ERR_NOT_READY      ((SceInt32)0x801008A1)
#define WIFI_ERR_NO_MEMORY      ((SceInt32)0x80102302)
#define WIFI_ERR_PAF_ALLOC      ((SceInt32)0x80AF0022)
#define WIFI_ERR_PAF_NOT_FOUND  ((SceInt32)0x80AF0025)

enum WifiPageId {
	WIFI_PAGE_MAIN = 0,
	WIFI_PAGE_START_SAVE = 1,
	WIFI_PAGE_SAVE_MANUALLY = 2,
	WIFI_PAGE_SAVED_AP_MENU = 3,
	WIFI_PAGE_AP_EDIT = 4,
	WIFI_PAGE_AP_CONN_STATE = 5,
	WIFI_PAGE_AP_CONN_TEST = 6,
	WIFI_PAGE_WPS = 7,
	WIFI_PAGE_WPS_PIN = 8,
	WIFI_PAGE_AOSS = 9,
	WIFI_PAGE_RAKURAKU = 10,
	WIFI_PAGE_EASY_PPPOE = 11,
	WIFI_PAGE_EASY_PROXY = 12,
	WIFI_PAGE_EASY_COMPLETE = 13,
	WIFI_PAGE_COUNT = 14
};

struct WifiApInfo {
	const char *elementId;        /* +0x00 */
	const char *regPath;          /* +0x04 */
	char confName[65];            /* +0x08 */
	char ssid[33];                /* +0x49 */
	char key[65];                 /* +0x6a */
	char padKey;                  /* +0xab */
	SceInt32 rssi;                /* +0xac */
	SceInt32 security;            /* +0xb0 (0=none, 1=WEP, 2=WPA) */
	SceInt32 device;              /* +0xb4 (0=wifi, 1=wired) */
	SceInt32 connected;           /* +0xb8 */
	SceInt32 confIndex;           /* +0xbc (1..30) */
	SceInt32 confType;            /* +0xc0 (1=PS Spot) */
	SceInt32 confSerialNo;        /* +0xc4 */
	SceInt32 enableAutoConnect;   /* +0xc8 */
	SceInt32 scanState;           /* +0xcc (0=unseen, 1=scanning, 2=seen) */
};

/* Registry config entry passed to SceNetCtl_3C35D284 / SceNetCtl_236DED99 (0x478 bytes) */
struct WifiNetRegConfig {
	SceUInt32 configId;           /* +0x000 */
	SceInt32 confFlag;            /* +0x004 */
	SceInt32 confType;            /* +0x008 */
	char confName[65];            /* +0x00C */
	char padConfName[3];          /* +0x04D */
	SceUInt32 confSerialNo;       /* +0x050 */
	SceInt32 enableAutoConnect;   /* +0x054 */
	SceUInt32 mtu;                /* +0x058 */
	SceUInt32 device;             /* +0x05C */
	char ssid[33];                /* +0x060 */
	char padSsid[3];              /* +0x081 */
	SceUInt32 wifiSecurity;       /* +0x084 */
	char wepKey[27];              /* +0x088 */
	char padWepKey;               /* +0x0A3 */
	char wpaKey[65];              /* +0x0A4 */
	char padWpaKey[3];            /* +0x0E5 */
	SceUInt32 ipConfig;           /* +0x0E8 */
	char dhcpHostname[256];       /* +0x0EC */
	char authName[128];           /* +0x1EC */
	char authKey[128];            /* +0x26C */
	char ipAddress[16];           /* +0x2EC */
	char netmask[16];             /* +0x2FC */
	char defaultRoute[16];        /* +0x30C */
	SceUInt32 dnsFlag;            /* +0x31C */
	char primaryDns[16];          /* +0x320 */
	char secondaryDns[16];        /* +0x330 */
	SceUInt32 httpProxyFlag;      /* +0x340 */
	char httpProxyServer[256];    /* +0x344 */
	SceUInt32 httpProxyPort;      /* +0x444 */
	SceUInt32 reservedTail[12];   /* +0x448..+0x477 */
};

/* Active temporary network config passed to SceNetCtl_17FB44C4 (0x608 bytes) */
struct WifiNetActiveConfig {
	SceUInt32 configId;           /* +0x000 */
	SceInt32 confFlag;            /* +0x004 */
	SceInt32 confType;            /* +0x008 */
	char confName[65];            /* +0x00C */
	char padConfName[3];          /* +0x04D */
	SceUInt32 device;             /* +0x050 */
	SceInt32 enableAutoConnect;   /* +0x054 */
	SceUInt32 mtu;                /* +0x058 */
	SceUInt32 channel;            /* +0x05C */
	char ssid[33];                /* +0x060 */
	char padSsid[3];              /* +0x081 */
	SceUInt32 wifiSecurity;       /* +0x084 */
	char securityKey[65];         /* +0x088 */
	char padSecurityKey[3];       /* +0x0C9 */
	SceUInt32 eapType;            /* +0x0CC */
	char eapIdentity[56];         /* +0x0D0 */
	SceUInt32 ipConfig;           /* +0x108 */
	char dhcpHostname[256];       /* +0x10C */
	char authName[128];           /* +0x20C */
	char authKey[128];            /* +0x28C */
	char ipAddress[16];           /* +0x30C */
	char netmask[16];             /* +0x31C */
	char defaultRoute[16];        /* +0x32C */
	SceUInt32 dnsFlag;            /* +0x33C */
	char primaryDns[16];          /* +0x340 */
	char secondaryDns[16];        /* +0x350 */
	SceUInt32 httpProxyFlag;      /* +0x360 */
	char httpProxyServer[256];    /* +0x364 */
	SceUInt32 httpProxyPort;      /* +0x464 */
	SceUInt32 reservedTail[104];  /* +0x468..+0x607 */
};

class WifiJobQueueMgr {
public:
	WifiJobQueueMgr()
	{
		m_queues[0] = NULL;
		m_queues[1] = NULL;
		m_queues[2] = NULL;
	}
	virtual ~WifiJobQueueMgr();

	static void Create(void);
	static void Destroy(void);
	static WifiJobQueueMgr *GetInstance(void);

	void Init(void);
	paf::job::JobQueue *GetQueue(int idx) const { return m_queues[idx]; }

private:
	paf::job::JobQueue *m_queues[3];
};

/* Callback base classes used by WifiNetCtl */
class WifiNetCtlEventHandler {
public:
	virtual ~WifiNetCtlEventHandler() {}
	virtual void OnEvent(SceInt32 eventType, SceInt32 arg) = 0;
};

class WifiNetCtlLinkHandler {
public:
	virtual ~WifiNetCtlLinkHandler() {}
	virtual void OnLink(SceInt32 result, void *userData) = 0;
};

class WifiNetCtl;
extern WifiNetCtl *g_wifiNetCtl;

class WifiNetCtl {
public:
	WifiNetCtl();
	virtual ~WifiNetCtl();

	static SceInt32 Create(void);
	static void Destroy(void);
	static inline WifiNetCtl *GetInstance(void) { return g_wifiNetCtl; }

	SceInt32 ClearEventHandler(void);
	SceInt32 ClearInetHandler(void);
	SceInt32 Term(void);
	SceInt32 SetInetHandler(WifiNetCtlEventHandler *handler);
	SceInt32 SetEventHandler(WifiNetCtlEventHandler *handler);
	SceInt32 ConnectByIndex(SceInt32 confIndex);
	SceInt32 AdhocDisconnect(void);
	SceInt32 ConnectByTempConfig(const void *tempConfig);
	SceInt32 RunIcmCheck(void);
	SceInt32 StartScan(const char **ssids, SceInt32 count);
	SceInt32 AdhocGetState(SceInt32 *state);
	SceInt32 InetDisconnect(void);
	SceInt32 GetResult(SceInt32 eventType, SceInt32 *errCode);
	SceInt32 GetInfo(SceInt32 code, void *info);
	SceInt32 GetNatInfo(SceInt32 code, void *info);
	SceInt32 GetNatTypeInfo(void *info);
	SceInt32 SetWlanConfig(SceUInt32 config);
	SceInt32 GetWlanConfig(void);
	SceInt32 CheckNpSignin(void *arg);
	SceInt32 StartBandwidthTest(void *a, void *b);
	SceInt32 InitBandwidthTest(void *a, void *b);
	SceInt32 GetBandwidthTestStatus(void);
	SceInt32 ShutdownBandwidthTest(void *arg);
	SceInt32 AbortBandwidthTest(void);
	SceInt32 SetNetIfaceMode(SceInt32 a, SceInt32 b);
	SceInt32 IsInetConnectedOrConnecting(void);
	SceInt32 IsAdhocConnectedOrConnecting(void);
	bool IsAnyConnectedOrConnecting(void);
	SceInt32 IsInetIpObtained(void);
	SceInt32 DisconnectActive(void);
	SceInt32 LockNetCtl(void);
	SceInt32 UnlockNetCtl(void);
	SceInt32 SetAllEventsEnabled(void);
	SceInt32 SetAllEventsDisabled(void);
	SceInt32 SetPowerSaveMode(SceInt32 mode);
	SceInt32 GetApConnectResult(void);
	SceInt32 GetConnTestResult(void);
	bool IsLinkFlagSet(void) const;
	bool IsScanning(void) const;
	SceInt32 CheckEthLink(bool *linked);
	SceInt32 StartEthLinkWatch(paf::ui::Handler *handler, WifiNetCtlLinkHandler *cb, void *userData, float timeoutMs);
	void StopEthLinkTimer(SceInt32 timerId);
	void StopEthLinkWatch(void);
	SceInt32 SetEthIfMode(SceInt32 mode);
	SceInt32 AcquireEthLock(void);
	SceInt32 ReleaseEthLock(void);

	static void OnMainThreadCheck(void *arg);
	static void OnAdhocCallback(SceInt32 eventType, SceInt32 arg);
	static void OnInetCallback(SceInt32 eventType, SceInt32 arg);
	static void OnEthLinkPoll(void *arg);
	static void OnEthLinkTimeout(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev, void *userData);

	SceInt32 m_adhocCid;                /* +0x04 */
	SceInt32 m_inetCid;                 /* +0x08 */
	SceInt32 m_adhocState;              /* +0x0c */
	SceInt32 m_inetState;               /* +0x10 */
	SceInt32 m_connectState;            /* +0x14 */
	SceInt32 m_pendingConfIndex;        /* +0x18 */
	SceInt32 m_disconnectWaitCount;     /* +0x1c */
	SceInt32 m_icmSock;                 /* +0x20 */
	bool m_scanning;                    /* +0x24 */
	SceInt32 m_flags;                   /* +0x28 */
	SceInt32 m_ethTimerActive;          /* +0x2c */
	paf::ui::Handler *m_ethTimerTarget; /* +0x30 */
	void *m_ethLinkUserData;            /* +0x34 */
	bool m_ethLocked;                   /* +0x38 */
	WifiNetCtlEventHandler *m_adhocCb;  /* +0x3c */
	WifiNetCtlEventHandler *m_inetCb;   /* +0x40 */
	WifiNetCtlLinkHandler *m_ethLinkCb; /* +0x44 */
};

class WifiPageHandlerBase {
public:
	virtual ~WifiPageHandlerBase() {}
	virtual SceInt32 onPageOpen(const char *pageId);
	virtual void onPageClose(const char *pageId) { (void)pageId; }
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, void *value)
	{
		(void)elementId;
		(void)value;
		return 0;
	}
	virtual SceInt32 onElementCreated(const char *elementId, void *element)
	{
		(void)elementId;
		(void)element;
		return 0;
	}
	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg)
	{
		(void)elementId;
		(void)value;
		(void)arg;
		return 0;
	}
	virtual SceInt32 onSetValue(const char *elementId, const char *value, void *arg)
	{
		(void)elementId;
		(void)value;
		(void)arg;
		return 0;
	}
	virtual void onEvent(void *event) { (void)event; }
	virtual void onInit(void) {}
};

/* wifi_util.cpp */
void wifiContextInit(paf::Plugin *plugin);
void wifiContextTerm(void);
paf::Plugin *wifiGetPlugin(void);
bool wifiIsFromSubPage(void);
void wifiSetFromSubPage(bool flag);
bool wifiIsDolceSubMode(void);
void wifiSetDolceSubMode(bool flag);
void wifiSetCurrentPage(paf::ui::Widget *page);
paf::ui::Widget *wifiGetCurrentPage(void);
const wchar_t *wifiGetString(const paf::IDParam &id);

bool wifiValidateText(paf::wstring text, SceInt32 mode);
SceInt32 wifiIsValidWepKey(paf::wstring key);
SceInt32 wifiIsValidWpaKey(paf::wstring key);

SceInt32 wifiOpenMessageDialog(const CommonGuiMessageDialogParam *param, CommonGuiDialogHandler *handler, CommonGuiMessageDialogOpenHandler *openHandler);
void wifiGetErrorDialogText(const CommonGuiMessageDialogParam *param, paf::wstring *text, paf::wstring *code);
void wifiCloseDialog(SceInt32 dialogId);
void wifiRegisterDialogOpenCallback(SceInt32 dialogId, SceInt32 (*callback)(SceInt32, void *), void *userData);
inline void wifiCloseCommonDialog(SceInt32 dialogId = -1)
{
	wifiCloseDialog(dialogId);
}
SceInt32 wifiShowConfirmDialog(const paf::IDParam &msgId, CommonGuiDialogFunction func, void *userData);
SceInt32 wifiShowOkCancelDialog(const paf::IDParam &msgId, CommonGuiDialogFunction func, bool isYesNo, void *userData);
paf::IDParam wifiResolveErrorMessage(SceInt32 errCode, bool *found);
SceInt32 wifiShowErrorDialog(const paf::IDParam &msgId, SceInt32 errCode, CommonGuiDialogHandler *handler, CommonGuiMessageDialogOpenHandler *openHandler);
SceInt32 wifiOpenPasswordDialog(
	const paf::IDParam &titleId, const paf::IDParam &secId,
	const char *ssid, const paf::wstring *initialText,
	SceInt32 imeType, SceUInt32 maxLen, bool passwordMode,
	paf::ui::HandlerCB onTextChange,
	paf::ui::HandlerCB onBeginEdit,
	paf::ui::HandlerCB onEndEdit,
	paf::ui::HandlerCB onEnter,
	paf::ui::HandlerCB onOk,
	paf::ui::HandlerCB onCancel,
	paf::ui::HandlerCB onCheckBox,
	void *userData);
void wifiClosePasswordDialog(void);
SceInt32 wifiShowProgressDialog(const paf::IDParam &msgId, CommonGuiDialogFunction func, void *userData);
SceInt32 wifiShowProgressDialogWithTemplate(const paf::IDParam &msgId, CommonGuiDialogHandler *handler);
SceUInt32 wifiGetUptimeSeconds(void);
bool wifiIsDolce(void);
#if FW_TYPE_TOOL
bool wifiIsNotDevelopmentMode(void);
#endif
SceInt32 wifiCheckEthLinkState(void);
void wifiSetEasySetupMode(bool mode);
bool wifiIsEasySetupMode(void);
void wifiResetDolceMenuAction(void);
void wifiSetDolceMenuAction(const char *elementId);
SceInt32 wifiGetDolceMenuAction(void);
bool wifiIsWiredConnected(void);
const char *wifiGetPageNameVita(SceInt32 pageId);
const char *wifiGetPageNameDolce(SceInt32 pageId);
const char *wifiGetPageName(SceInt32 pageId);
SceInt32 wifiBackToMainPage(void);
paf::ui::BusyIndicator *wifiAttachBusyIndicator(paf::ui::Widget *parent);
paf::ui::BusyIndicator *wifiAttachSmallBusyIndicator(paf::ui::Widget *parent);
void wifiStartBusyIndicator(paf::ui::BusyIndicator *busy);
void wifiStopBusyIndicator(paf::ui::BusyIndicator *busy);
SceInt32 wifiEndPasswordDialogEdit(void);
SceInt32 wifiCheckPasswordString(const paf::wstring &text, SceInt32 secType);
SceInt32 wifiReadAndValidateDialogPassword(paf::wstring &outText, SceInt32 secType);
SceInt32 wifiSetPasswordDialogOkEnabled(bool enable);
SceInt32 wifiTruncateUtf8(char *str, SceInt32 maxBytes);
SceInt32 wifiSetPasswordDialogImeOffset(paf::ui::Widget *widget, bool raised);

/* wifi_ap_list.cpp */
void wifiApListInit(void);
void wifiApListTerm(void);
void wifiApListResetDolceState(void);
SceInt32 wifiRegGetInt(const char *prefix, const char *key, SceInt32 *outVal);
SceInt32 wifiRegGetStr(const char *prefix, const char *key, char *outBuf, SceInt32 bufSize);
SceInt32 wifiRegSetInt(const char *prefix, const char *key, SceInt32 val);
SceInt32 wifiRegSetStr(const char *prefix, const char *key, const char *val);
SceInt32 wifiRegSetSsid(const char *prefix, const char *key, const char *val);
SceInt32 wifiApListLoadFromRegistry(SceInt32 mode);
void wifiApListClearScanned(void);
void wifiApListReloadElement(SceInt32 idx);
void wifiApListReloadAll(void);
SceInt32 wifiSelectedApRegGetInt(const char *key, SceInt32 *outVal);
SceInt32 wifiSelectedApRegGetStr(const char *key, char *outBuf, SceInt32 bufSize);
SceInt32 wifiSelectedApRegSetInt(const char *key, SceInt32 val);
SceInt32 wifiSelectedApRegSetStr(const char *key, const char *val);
SceInt32 wifiRegDeleteDir(const char *path);
SceInt32 wifiDeleteSelectedSavedAp(void);
SceInt32 wifiBindSavedApElement(const char *elementId, void *element);
SceInt32 wifiUpdateSavedApWidget(const char *elementId, paf::ui::Widget *widget);
SceInt32 wifiCountFreeApSlots(SceInt32 *outFree);
SceInt32 wifiFindFreeUsbEthIndex(void);
SceInt32 wifiFindFreeSerialNo(void);
SceInt32 wifiHasWiredSavedAp(void);
SceInt32 wifiCheckSavedApVisible(const char *elementId, bool *visible);
bool wifiHasSelectedSavedAp(void);
bool wifiHasSavedAps(void);
WifiApInfo *wifiFindSavedApBySsid(const char *ssid);
SceInt32 wifiCheckSavedApDuplicate(const char *ssid, SceInt32 secType, const char *key);
const char *wifiGetNetRegPath(SceUInt32 idx);
void wifiClearUnseenSavedApRssi(void);
void wifiClearAllSavedApConnectionState(void);
void wifiSetWifiFlag(SceInt32 val);
SceInt32 wifiGetWifiFlag(void);
void wifiSetFlightModeFlag(SceInt32 val);
SceInt32 wifiGetApAutoConfig(void);
void wifiSetListDirty(bool dirty);
void wifiUpdateConnectedApState(bool connected, bool reloadUi);
SceInt32 wifiSelectSavedApByElementId(const char *elementId);
SceInt32 wifiSelectSavedApByIndex(SceInt32 idx);
SceInt32 wifiGetSelectedSavedApIndex(SceInt32 *outIdx);
SceInt32 wifiAddSavedAp(const WifiApInfo *info);
SceInt32 wifiTouchSavedApBySsid(const WifiApInfo *info);
WifiApInfo *wifiGetSelectedSavedAp(void);
WifiApInfo *wifiFindSavedApByConfName(const char *confName);
SceInt32 wifiSetScanCallbacks(void (*onStart)(SceInt32, void *), void (*onFinish)(SceInt32, void *), void *userData);
void wifiSetScanPhase(SceInt32 phase);
SceInt32 wifiGetScanPhase(void);
SceInt32 wifiStartNextScanPhase(void);
bool wifiIsRegionJapan(void);
void wifiHandleScanResult(void);
bool wifiIsScanPaused(void);
SceInt32 wifiKickScan(void);
SceInt32 wifiBindScannedApElement(const char *elementId, void *element);
SceInt32 wifiUpdateScannedApWidget(const char *elementId, paf::ui::Widget *widget);
SceInt32 wifiCheckScannedApVisible(const char *elementId, bool *visible);
bool wifiHasScannedAps(void);
SceInt32 wifiRemoveSelectedScannedAp(void);
SceInt32 wifiSelectScannedApByElementId(const char *elementId);
WifiApInfo *wifiGetSelectedScannedAp(void);
SceInt32 wifiCreateAutoConfigIcon(const char *pageId, paf::ui::Widget *parent);
bool wifiIsPsSpotAvailable(void);
void wifiPauseScan(void);
void wifiResumeScan(void);
void wifiSetApListUpdated(bool updated);
void wifiApListRefreshFromRegistry(void);
bool wifiIsApListUpdated(void);
void wifiSetWiredConnState(bool connected, SceInt32 state);
SceInt32 wifiUpdateWiredApWidget(const char *elementId, paf::ui::Widget *widget);

/* Page handler factories */
WifiPageHandlerBase *wifiCreateMainPageHandler(void);
WifiPageHandlerBase *wifiCreateStartSavePageHandler(void);
WifiPageHandlerBase *wifiCreateSaveManuallyPageHandler(void);
WifiPageHandlerBase *wifiCreateSavedApMenuPageHandler(void);
WifiPageHandlerBase *wifiCreateApEditPageHandler(void);
WifiPageHandlerBase *wifiCreateApConnStatePageHandler(void);
WifiPageHandlerBase *wifiCreateApConnTestPageHandler(void);
WifiPageHandlerBase *wifiCreateAutoConfigPageHandler(void);
WifiPageHandlerBase *wifiCreateEasyPppoePageHandler(void);
WifiPageHandlerBase *wifiCreateEasyProxyPageHandler(void);
WifiPageHandlerBase *wifiCreateEasyCompletePageHandler(void);

/* Auto-config controllers (wifi_auto_config.cpp, wifi_aoss.cpp, wifi_rakuraku.cpp, wifi_wps.cpp) */
class WifiAutoConfigController;
WifiAutoConfigController *wifiAutoConfigCreate(void);
SceInt32 wifiAutoConfigStart(WifiAutoConfigController *ctrl, SceInt32 mode, void (*onFinish)(SceInt32));
void wifiAutoConfigStop(WifiAutoConfigController *ctrl);

class WifiAossController;
WifiAossController *wifiAossCreate(void);
void wifiAossStart(WifiAossController *ctrl, void (*onFinish)(SceInt32, void *), void *userData);
void wifiAossDestroy(WifiAossController *ctrl);

class WifiRakurakuController;
WifiRakurakuController *wifiRakurakuCreate(void);
void wifiRakurakuStart(WifiRakurakuController *ctrl, void (*onFinish)(SceInt32, void *), void *userData);
void wifiRakurakuDestroy(WifiRakurakuController *ctrl);
SceInt32 wifiValidateAutoConfigUtf8(const void *self, const char *str, SceInt32 mode);

class WifiWpsController;
WifiWpsController *wifiWpsCreate(void);
void wifiWpsStart(WifiWpsController *ctrl, SceInt32 mode, void (*onFinish)(SceInt32, void *), void *userData);
void wifiWpsDestroy(WifiWpsController *ctrl);

/* wifi_easy_setup.cpp */
SceInt32 wifiEasySetupInit(void);
void wifiEasySetupTerm(void);
SceInt32 wifiEasySetupStart(void);
SceInt32 wifiEasySetupCancel(void);
void wifiEasySetupSetPppoe(const paf::wstring &user, const paf::wstring &pass);
void wifiEasySetupSetProxy(const paf::wstring &server, SceInt32 port);
bool wifiEasySetupConsumeOpenEditFlag(void);

/* wifi_page_manager.cpp */
void wifiPageMgrInit(void);
void wifiPageMgrStart(void);
void wifiPageMgrTerm(void);
void wifiPageMgrOnPageOpen(const char *pageId);
SceInt32 wifiPageMgrCheckVisible(const char *elementId, bool *visible);
SceInt32 wifiPageMgrElementCreated(const char *elementId, void *element);
SceInt32 wifiPageMgrGetValue(const char *elementId, void *value);
SceInt32 wifiPageMgrSetValue(const char *elementId, const char *value, void *arg);
SceInt32 wifiPageMgrElementSelect(const char *elementId, const char *value, void *arg);
void wifiPageMgrOnEvent(void *event);
void wifiPageMgrOnPageClose(const char *pageId, void *arg);
void wifiPageMgrOnPageBack(const char *pageId, void *arg);
void wifiPageMgrCloseOrBack(void);

/* wifi_netctl_if.cpp */
SceInt32 wifiNetCtlInetRegisterCallback(void (*func)(SceInt32, void *), void *arg, SceInt32 *cid);
SceInt32 wifiNetCtlInetUnregisterCallback(SceInt32 cid);
SceInt32 wifiNetCtlAdhocRegisterCallback(void (*func)(SceInt32, void *), void *arg, SceInt32 *cid);
SceInt32 wifiNetCtlAdhocUnregisterCallback(SceInt32 cid);
SceInt32 wifiNetCtlInetConnectByIndex(SceInt32 confIndex);
SceInt32 wifiNetCtlInetConnectByTempConfig(const void *tempConfig);
SceInt32 wifiNetCtlInetDisconnect(void);
SceInt32 wifiNetCtlAdhocDisconnect(void);
SceInt32 wifiNetCtlInetGetResult(SceInt32 eventType, SceInt32 *errCode);
SceInt32 wifiNetCtlInetGetInfo(SceInt32 code, void *info);
SceInt32 wifiNetCtlInetGetNatInfo(SceInt32 code, void *info);
SceInt32 wifiNetCtlInetGetState(SceInt32 *state);
SceInt32 wifiNetCtlAdhocGetState(SceInt32 *state);
SceInt32 wifiNetCtlSetEventEnabled(SceInt32 eventType);
SceInt32 wifiNetCtlSetEventDisabled(SceInt32 eventType);
SceInt32 wifiNetCtlScanStart(const char **ssids, SceInt32 count);
SceInt32 wifiNetCtlScanGetInfo(void *arg);
SceInt32 wifiNetCtlScanGetBssInfo(SceInt32 idx, void *bssInfo);
SceInt32 wifiNetCtlScanGetBssList(void *list, SceInt32 maxCount);
SceInt32 wifiNetCtlScanGetSingleResult(void *bssInfo, SceInt32 a, SceInt32 b);
SceInt32 wifiNetCtlScanGetMultiResult(void *list, SceInt32 maxCount);
SceInt32 wifiNetCtlScanParseBss(void *entry, void *bssInfo, void *ieBuf, SceInt32 *ieLen);
SceInt32 wifiNetCtlScanParseMultiBss(void *entry, void *bssInfo, void *ieBuf, SceInt32 *ieLen);
SceInt32 wifiNetCtlInetGetNatTypeInfo(void *info);
SceInt32 wifiWlanSetConfiguration(SceUInt32 config);
SceUInt32 wifiWlanGetConfiguration(void);
SceInt32 wifiNpCheckSignin(void *arg);
SceInt32 wifiNpGetSigninState(void *arg);
SceInt32 wifiNpBandwidthTestStart(void *a, void *b);
SceInt32 wifiNpBandwidthTestInit(void *a, void *b);
SceInt32 wifiNpBandwidthTestGetStatus(void);
SceInt32 wifiNpBandwidthTestShutdown(void *arg);
SceInt32 wifiNpBandwidthTestAbort(void);
SceInt32 wifiNetInternalSetIfaceMode(SceUID pid, SceInt32 a, SceInt32 b);
SceInt32 wifiNetCtlNotifyConfigChanged(SceInt32 a, SceInt32 b);
SceInt32 wifiNetCtlNotifyConfigDeleted(SceInt32 a);
SceInt32 wifiNetCtlSaveConfig(SceInt32 a);
SceInt32 wifiNetCtlLoadConfig(void);
SceInt32 wifiNetCtlLock(void);
SceInt32 wifiNetCtlUnlock(void);
SceInt32 wifiNetCtlGetConnError(SceInt32 *outErr = NULL);
SceInt32 wifiNetCtlSetPowerSaveMode(SceInt32 mode);
SceInt32 wifiNetCtlGetProxyInfo(void);
SceInt32 wifiNetCtlGetApConnectResult(void);
SceInt32 wifiNetCtlGetConnTestResult(void *outRes);
SceInt32 wifiNetCtlGetConnTestResult(void);
SceInt32 wifiNetCtlEthGetLinkState(SceInt32 a, SceInt32 *state);
SceInt32 wifiNetCtlSetEthIfMode(SceInt32 mode);

/* AOSS / Rakuraku / WPS thin wrappers (wifi_netctl_if.cpp, 0x81140212..0x81140274) */
SceInt32 wifiAossLibStart(void *statusCb, void *mallocFn, void *freeFn, void *randFn, void *outResult);
SceInt32 wifiAossLibCancel(void);
SceInt32 wifiRakurakuLibStart(SceUInt32 stackSize, SceInt32 prio, void *allocFn, void *freeFn);
SceInt32 wifiRakurakuLibCancel(void);
SceInt32 wifiRakurakuLibGetStatus(SceInt32 *outStatus, SceInt32 *outError);
SceInt32 wifiRakurakuLibGetResult(void *outResult);
SceInt32 wifiWpsLibStart(SceInt32 mode, const char *pinCode, void *statusCb,
                         void *allocFn, void *freeFn, void *reallocFn,
                         void *outResults, SceUInt32 maxResults, SceUInt32 *outCount);
SceInt32 wifiWpsLibCancel(void);
SceInt32 wifiWpsLibGenPin(char *outPin, SceSize bufSize);

#endif
