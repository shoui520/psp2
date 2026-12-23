#include "wifi_settings_internal.h"
#include <common/encoded_string.h>
#include <std/algorithm>
#include <net.h>

extern "C" {
int32_t sceRegMgrSrvGetRegion(void);
}

namespace {

static const char *const kSavedApElementIds[30] = {
	"link_saved_ap_01", "link_saved_ap_02", "link_saved_ap_03", "link_saved_ap_04", "link_saved_ap_05",
	"link_saved_ap_06", "link_saved_ap_07", "link_saved_ap_08", "link_saved_ap_09", "link_saved_ap_10",
	"link_saved_ap_11", "link_saved_ap_12", "link_saved_ap_13", "link_saved_ap_14", "link_saved_ap_15",
	"link_saved_ap_16", "link_saved_ap_17", "link_saved_ap_18", "link_saved_ap_19", "link_saved_ap_20",
	"link_saved_ap_21", "link_saved_ap_22", "link_saved_ap_23", "link_saved_ap_24", "link_saved_ap_25",
	"link_saved_ap_26", "link_saved_ap_27", "link_saved_ap_28", "link_saved_ap_29", "link_saved_ap_30"
};

static const char *const kNetRegPaths[30] = {
	"/CONFIG/NET/01", "/CONFIG/NET/02", "/CONFIG/NET/03", "/CONFIG/NET/04", "/CONFIG/NET/05",
	"/CONFIG/NET/06", "/CONFIG/NET/07", "/CONFIG/NET/08", "/CONFIG/NET/09", "/CONFIG/NET/10",
	"/CONFIG/NET/11", "/CONFIG/NET/12", "/CONFIG/NET/13", "/CONFIG/NET/14", "/CONFIG/NET/15",
	"/CONFIG/NET/16", "/CONFIG/NET/17", "/CONFIG/NET/18", "/CONFIG/NET/19", "/CONFIG/NET/20",
	"/CONFIG/NET/21", "/CONFIG/NET/22", "/CONFIG/NET/23", "/CONFIG/NET/24", "/CONFIG/NET/25",
	"/CONFIG/NET/26", "/CONFIG/NET/27", "/CONFIG/NET/28", "/CONFIG/NET/29", "/CONFIG/NET/30"
};

static const char *const kScannedApElementIds[10] = {
	"btn_scanned_ap_01", "btn_scanned_ap_02", "btn_scanned_ap_03", "btn_scanned_ap_04", "btn_scanned_ap_05",
	"btn_scanned_ap_06", "btn_scanned_ap_07", "btn_scanned_ap_08", "btn_scanned_ap_09", "btn_scanned_ap_10"
};

struct WifiScanBssInfo {
	SceNetEtherAddr bssid;       /* +0x00 */
	char padBssid[2];            /* +0x06 */
	SceUInt64 timestamp;         /* +0x08 */
	SceUInt32 channel;           /* +0x10 */
	SceUInt32 capability;        /* +0x14 */
	char ssid[33];               /* +0x18 */
	char padSsid[3];             /* +0x39 */
	SceUInt32 ssidLen;           /* +0x3c */
	SceUInt32 security;          /* +0x40 */
	SceUInt32 rssiDbm;           /* +0x44 */
	SceUInt32 rssi;              /* +0x48 */
	SceUInt32 scanExtra[5];      /* +0x4c */
};

} /* anonymous namespace */

struct WifiMatchElementId {
	const char *id;
	explicit WifiMatchElementId(const char *s) : id(s) {}
	bool operator()(WifiApInfo ap) const
	{
		return sce_paf_strcmp(id, ap.elementId) == 0;
	}
};

struct WifiMatchSsid {
	const char *ssid;
	explicit WifiMatchSsid(const char *s) : ssid(s) {}
	bool operator()(WifiApInfo ap) const
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, ap.ssid, 1);
		bool eq = (sce_paf_strcmp(ssid, ScePafMisc_A7C6AF5C(&enc)) == 0);
		ScePafMisc_B45A7521(&enc);
		return eq;
	}
};

struct WifiMatchConfName {
	const char *name;
	explicit WifiMatchConfName(const char *s) : name(s) {}
	bool operator()(WifiApInfo ap) const
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, ap.confName, 1);
		bool eq = (sce_paf_strcmp(name, ScePafMisc_A7C6AF5C(&enc)) == 0);
		ScePafMisc_B45A7521(&enc);
		return eq;
	}
};

struct WifiMatchSerialNo {
	SceInt32 serial;
	explicit WifiMatchSerialNo(SceInt32 s) : serial(s) {}
	bool operator()(WifiApInfo ap) const
	{
		return serial == ap.confSerialNo;
	}
};

struct WifiMatchDevice {
	SceInt32 device;
	explicit WifiMatchDevice(SceInt32 d) : device(d) {}
	bool operator()(WifiApInfo ap) const
	{
		return device == ap.device;
	}
};

static WifiApInfo *findApByElementId(paf::vector<WifiApInfo> *list, const char *elementId)
{
	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		list->begin(), list->end(), WifiMatchElementId(elementId));
	if (it == list->end())
		return NULL;
	return &(*it);
}

namespace {

typedef WifiMatchElementId MatchElementId;
typedef WifiMatchSsid MatchSsid;
typedef WifiMatchConfName MatchConfName;
typedef WifiMatchSerialNo MatchSerialNo;
typedef WifiMatchDevice MatchDevice;

static paf::vector<WifiApInfo> g_savedAps;
static paf::vector<WifiApInfo> g_scannedAps;

static SceInt32 g_scanPhase = 0;
static SceInt32 g_wifiFlag = 0;
static SceInt32 g_flightModeFlag = 0;
static SceInt32 g_apAutoConfig = 0;
static SceInt32 g_scanSsidCount = 0;
static SceUInt32 g_scanNextIdx = 0;
static bool g_scanRetryFresh = false;
static void (*g_onScanStart)(SceInt32, void *) = NULL;
static void (*g_onScanFinish)(SceInt32, void *) = NULL;
static void *g_scanCbUserData = NULL;
static bool g_scanPaused = false;
static SceInt32 g_selectedSavedIdx = -1;
static SceInt32 g_selectedScannedIdx = -1;
static bool g_savedDeleted = false;
static bool g_scannedDeleted = false;
static bool g_listDirty = false;
static bool g_apListUpdated = false;
static SceInt32 g_region = 11;
static bool g_wiredConnected = false;
static SceInt32 g_wiredConnState = 0;

static void setPlaneTexture(paf::ui::Widget *w, const paf::IDParam &texId)
{
	paf::Plugin *plugin = wifiGetPlugin();
	paf::intrusive_ptr<paf::graph::Surface> tex = plugin->GetTexture(texId);
	w->SetTexture(tex);
}

static const char *getRssiTextureName(SceUInt32 rssi, bool allowOff)
{
	if (rssi == 0)
		return allowOff ? "tex_rssi_off" : "tex_rssi_0";
	if (rssi <= 20)
		return "tex_rssi_0";
	if (rssi <= 40)
		return "tex_rssi_1";
	if (rssi <= 60)
		return "tex_rssi_2";
	if (rssi <= 80)
		return "tex_rssi_3";
	return "tex_rssi_4";
}

static inline SceInt32 __attribute__((always_inline)) updateConnBlinkIcon(paf::ui::Widget *parent, SceInt32 connState)
{
	paf::ui::Plane *plane = NULL;
	paf::ui::Widget *w = parent->FindChild(paf::IDParam("icon_blink_plane"), 0);
	if (w && w->IsInherit(paf::ui::Plane::TypeName()))
		plane = static_cast<paf::ui::Plane *>(w);

	if (connState == 2 || connState == 3 || connState == 5) {
		paf::ui::Widget *btnW = parent->FindChild(paf::IDParam("icon_blink_button"), 0);
		if (!btnW || !btnW->IsInherit(paf::ui::Button::TypeName())) {
			if (!plane) {
				plane = new paf::ui::Plane(parent, NULL);
				if (!plane)
					return WIFI_ERR_NO_MEMORY;
				plane->SetName("icon_blink_plane");
				plane->SetSize(paf::math::v4(27.0f, 27.0f, 0.0f, 0.0f));
				plane->SetPos(paf::math::v4(-302.0f, 0.0f, 0.0f, 0.0f));
				plane->SetAlign(0, 0, 0, NULL);
			}
			setPlaneTexture(plane, paf::IDParam(0x9718C305u)); /* tex_icon_inactive */

			paf::Plugin::TemplateOpenParam openParam;
			if (wifiGetPlugin()->TemplateOpen(parent, paf::IDParam(0xE454DF4Fu), openParam) != 0)
				return WIFI_ERR_NO_MEMORY;

			paf::ui::Widget *actW = parent->FindChild(paf::IDParam(0xC3232534u), 0); /* button_active */
			paf::ui::Button *btn = (actW && actW->IsInherit(paf::ui::Button::TypeName()))
				? static_cast<paf::ui::Button *>(actW) : NULL;
			if (!btn)
				return WIFI_ERR_NO_MEMORY;

			btn->SetName("icon_blink_button");
			btn->SetAlign(0, 0, 0, NULL);
			setPlaneTexture(btn, paf::IDParam(0xFBD879AEu)); /* tex_icon_active */
			btn->SetGlowAnim(7, true);
		}
	} else if (connState == 4) {
		paf::ui::Widget *btnW = parent->FindChild(paf::IDParam("icon_blink_button"), 0);
		if (btnW && btnW->IsInherit(paf::ui::Button::TypeName())) {
			static_cast<paf::ui::Button *>(btnW)->SetGlowAnim(1, false);
			btnW->DestroyWidget();
		}
		if (!plane) {
			plane = new paf::ui::Plane(parent, NULL);
			if (!plane)
				return WIFI_ERR_NO_MEMORY;
			plane->SetName("icon_blink_plane");
		}
		plane->SetSize(paf::math::v4(27.0f, 27.0f, 0.0f, 0.0f));
		plane->SetPos(paf::math::v4(-302.0f, 0.0f, 0.0f, 0.0f));
		plane->SetAlign(0, 0, 0, NULL);
		setPlaneTexture(plane, paf::IDParam(0xFBD879AEu)); /* tex_icon_active */
	} else {
		if (!plane) {
			plane = new paf::ui::Plane(parent, NULL);
			if (!plane)
				return WIFI_ERR_NO_MEMORY;
			plane->SetName("icon_blink_plane");
		}
		plane->SetSize(paf::math::v4(27.0f, 27.0f, 0.0f, 0.0f));
		plane->SetPos(paf::math::v4(-302.0f, 0.0f, 0.0f, 0.0f));
		plane->SetAlign(0, 0, 0, NULL);
		setPlaneTexture(plane, paf::IDParam(0x9718C305u)); /* tex_icon_inactive */

		paf::ui::Widget *btnW = parent->FindChild(paf::IDParam("icon_blink_button"), 0);
		if (btnW && btnW->IsInherit(paf::ui::Button::TypeName())) {
			static_cast<paf::ui::Button *>(btnW)->SetGlowAnim(1, false);
			btnW->DestroyWidget();
		}
	}
	return 0;
}

} /* namespace */

static void wifiSetAlignY(paf::ui::Widget *w, uint32_t ay, paf::Timer *t)
{
	w->SetAlign(w->m_align_x, ay, w->m_align_z, t);
}

static void wifiSetAlignX(paf::ui::Widget *w, uint32_t ax, paf::Timer *t)
{
	w->SetAlign(ax, w->m_align_y, w->m_align_z, t);
}

void wifiApListResetDolceState(void)
{
	g_wiredConnected = false;
	g_wiredConnState = 0;
}

SceInt32 wifiRegGetInt(const char *prefix, const char *key, SceInt32 *outVal)
{
	char path[64];
	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", prefix, key);
	return SceSystemSettingsCore_51A8F9FA()->getInt(path, outVal);
}

SceInt32 wifiRegGetStr(const char *prefix, const char *key, char *outBuf, SceInt32 bufSize)
{
	char path[64];
	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", prefix, key);
	return SceSystemSettingsCore_51A8F9FA()->getString(path, outBuf, bufSize, 1);
}

SceInt32 wifiApListLoadFromRegistry(SceInt32 mode)
{
	SceInt32 freeIdx = -1;
	SceInt32 ret = 0;

	for (SceUInt32 i = 0; i < 30; ++i) {
		SceInt32 confFlag = 0;
		ret = wifiRegGetInt(kNetRegPaths[i], "/COMMON/conf_flag", &confFlag);
		if (ret != 0)
			break;

		WifiApInfo info;
		sce_paf_memset(&info, 0, sizeof(info));

		if (mode == 1) {
			if (confFlag == 1) {
				char ssid[33];
				char confName[65];
				char key[65];
				SceInt32 sec = 0;
				SceInt32 dev = 0;
				SceInt32 confType = 0;
				SceInt32 serialNo = 0;
				SceInt32 autoConn = 0;

				sce_paf_memset(ssid, 0, sizeof(ssid));
				sce_paf_memset(confName, 0, sizeof(confName));
				sce_paf_memset(key, 0, sizeof(key));

				ret = wifiRegGetStr(kNetRegPaths[i], "/WIFI/ssid", ssid, sizeof(ssid));
				if (ret != 0)
					break;
				ret = wifiRegGetStr(kNetRegPaths[i], "/COMMON/conf_name", confName, sizeof(confName));
				if (ret != 0)
					break;
				ret = wifiRegGetInt(kNetRegPaths[i], "/WIFI/wifi_security", &sec);
				if (ret != 0)
					break;
				if (sec == 1) {
					ret = wifiRegGetStr(kNetRegPaths[i], "/WIFI/wep_key", key, sizeof(key));
					if (ret != 0)
						break;
				} else if (sec == 2) {
					ret = wifiRegGetStr(kNetRegPaths[i], "/WIFI/wpa_key", key, sizeof(key));
					if (ret != 0)
						break;
				}
				ret = wifiRegGetInt(kNetRegPaths[i], "/COMMON/device", &dev);
				if (ret != 0)
					break;
				ret = wifiRegGetInt(kNetRegPaths[i], "/COMMON/conf_type", &confType);
				if (ret != 0)
					break;
				ret = wifiRegGetInt(kNetRegPaths[i], "/COMMON/conf_serial_no", &serialNo);
				if (ret != 0)
					break;
				ret = wifiRegGetInt(kNetRegPaths[i], "/COMMON/enable_auto_connect", &autoConn);
				if (ret != 0)
					break;

				sce_paf_memcpy(info.confName, confName, sizeof(info.confName));
				sce_paf_memcpy(info.ssid, ssid, sizeof(info.ssid));
				sce_paf_memcpy(info.key, key, sizeof(info.key));
				info.regPath = kNetRegPaths[i];
				info.security = sec;
				info.device = dev;
				info.confIndex = (SceInt32)(i + 1);
				info.confType = confType;
				info.confSerialNo = serialNo;
				info.enableAutoConnect = autoConn;

				if (g_savedAps.size() < 30)
					g_savedAps.push_back(info);
			}
		} else if (confFlag == 0) {
			freeIdx = (SceInt32)i;
			break;
		}
	}

	if (mode == 0)
		return (freeIdx < 0) ? -1 : freeIdx;
	return ret;
}

void wifiApListInit(void)
{
	g_region = sceRegMgrSrvGetRegion();
	wifiApListLoadFromRegistry(1);
	wifiRegGetInt("/CONFIG/NET", "/wifi_flag", &g_wifiFlag);
	wifiRegGetInt("/CONFIG/NET", "/ap_auto_config", &g_apAutoConfig);
	if (wifiIsDolce()) {
		wifiRegGetInt("/CONFIG/NET", "/net_flag", &g_wifiFlag);
		g_wiredConnected = false;
		g_wiredConnState = 0;
	}
}

void wifiApListClearScanned(void)
{
	g_scannedAps.clear();
}

void wifiApListTerm(void)
{
	g_savedAps.clear();
	g_scannedAps.clear();
	g_scanNextIdx = 0;
	g_scanPhase = 0;
	g_onScanStart = NULL;
	g_onScanFinish = NULL;
	g_scanCbUserData = NULL;
	g_scanPaused = false;
}

void wifiApListReloadElement(SceInt32 idx)
{
	UIManager::reloadElement(kSavedApElementIds[idx], true);
}

void wifiApListReloadAll(void)
{
	if (g_selectedSavedIdx < 0) {
		for (SceUInt32 i = 0; i < g_savedAps.size(); ++i)
			UIManager::reloadElement(kSavedApElementIds[i], true);
	} else if ((g_savedDeleted && !g_savedAps.empty()) || (g_listDirty && !g_savedAps.empty())) {
		for (SceUInt32 i = (SceUInt32)g_selectedSavedIdx; i < g_savedAps.size() + 1; ++i)
			UIManager::reloadElement(kSavedApElementIds[i], true);
	} else {
		UIManager::reloadElement(kSavedApElementIds[g_selectedSavedIdx], true);
	}

	for (SceUInt32 i = 0; i < 10; ++i)
		UIManager::reloadElement(kScannedApElementIds[i], true);
	UIManager::reloadElement("id_searching", true);

	g_selectedSavedIdx = -1;
	g_selectedScannedIdx = -1;
	g_savedDeleted = false;
	g_scannedDeleted = false;
	g_listDirty = false;
}

SceInt32 wifiRegSetInt(const char *prefix, const char *key, SceInt32 val)
{
	char path[64];
	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", prefix, key);
	return SceSystemSettingsCore_51A8F9FA()->setInt(path, val);
}

SceInt32 wifiRegSetStr(const char *prefix, const char *key, const char *val)
{
	char path[64];
	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", prefix, key);
	return SceSystemSettingsCore_51A8F9FA()->setString(path, val);
}

SceInt32 wifiRegSetSsid(const char *prefix, const char *key, const char *val)
{
	char path[64];
	char buf[33];
	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s%s", prefix, key);
	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_memcpy(buf, val, sce_paf_strlen(val));
	return SceSystemSettingsCore_51A8F9FA()->setString(path, buf);
}

SceInt32 wifiSelectedApRegGetInt(const char *key, SceInt32 *outVal)
{
	SceInt32 ret = -1;
	if (g_selectedSavedIdx >= 0) {
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_savedAps.begin(), g_savedAps.end(), MatchElementId(kSavedApElementIds[g_selectedSavedIdx]));
		if (it != g_savedAps.end() && &(*it) != NULL)
			ret = wifiRegGetInt(it->regPath, key, outVal);
	}
	return ret;
}

SceInt32 wifiSelectedApRegGetStr(const char *key, char *outBuf, SceInt32 bufSize)
{
	SceInt32 ret = -1;
	if (g_selectedSavedIdx >= 0) {
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_savedAps.begin(), g_savedAps.end(), MatchElementId(kSavedApElementIds[g_selectedSavedIdx]));
		if (it != g_savedAps.end() && &(*it) != NULL)
			ret = wifiRegGetStr(it->regPath, key, outBuf, bufSize);
	}
	return ret;
}

SceInt32 wifiSelectedApRegSetInt(const char *key, SceInt32 val)
{
	SceInt32 ret = -1;
	if (g_selectedSavedIdx >= 0) {
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_savedAps.begin(), g_savedAps.end(), MatchElementId(kSavedApElementIds[g_selectedSavedIdx]));
		if (it != g_savedAps.end() && &(*it) != NULL)
			ret = wifiRegSetInt(it->regPath, key, val);
	}
	return ret;
}

SceInt32 wifiSelectedApRegSetStr(const char *key, const char *val)
{
	SceInt32 ret = -1;
	if (g_selectedSavedIdx >= 0) {
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_savedAps.begin(), g_savedAps.end(), MatchElementId(kSavedApElementIds[g_selectedSavedIdx]));
		if (it != g_savedAps.end() && &(*it) != NULL)
			ret = wifiRegSetStr(it->regPath, key, val);
	}
	return ret;
}

SceInt32 wifiRegDeleteDir(const char *path)
{
	return SceSystemSettingsCore_51A8F9FA()->remove(path);
}

SceInt32 wifiDeleteSelectedSavedAp(void)
{
	if (g_selectedSavedIdx < 0)
		return -1;
	WifiApInfo &ap = g_savedAps.at((SceUInt32)g_selectedSavedIdx);
	SceInt32 ret = SceSystemSettingsCore_51A8F9FA()->remove(ap.regPath);
	if (ret == 0) {
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_savedAps.begin(), g_savedAps.end(), MatchElementId(ap.elementId));
		if (it != g_savedAps.end())
			g_savedAps.erase(it);
		g_savedDeleted = true;
	}
	return ret;
}

SceInt32 wifiBindSavedApElement(const char *elementId, void *element)
{
	if (g_savedAps.empty())
		return -1;

	SceUInt32 idx = 0;
	for (; idx < 30; ++idx) {
		if (sce_paf_strcmp(elementId, kSavedApElementIds[idx]) == 0)
			break;
	}
	if (idx >= 30 || idx >= g_savedAps.size())
		return -1;

	WifiApInfo &ap = g_savedAps.at(idx);
	SceAppSettings_5FD4997E((Element *)element, "title", ap.confName);
	ap.elementId = elementId;
	return 0;
}

SceInt32 wifiUpdateSavedApWidget(const char *elementId, paf::ui::Widget *widget)
{
	if (g_savedAps.empty())
		return -1;

	WifiApInfo *apPtr = findApByElementId(&g_savedAps, elementId);
	if (apPtr == NULL)
		return -1;

	WifiApInfo &ap = *apPtr;
	widget->GetSize(0);

	if (ap.device == 1) {
		paf::ui::Widget *oldIcon = widget->FindChild("ICON_RSSI", 0);
		if (oldIcon && oldIcon->IsInherit(paf::ui::Plane::TypeName()))
			oldIcon->DestroyWidget();

		paf::ui::Widget *txtW = widget->FindChild("TEXT_RSSI", 0);
		paf::ui::Text *txt = (txtW && txtW->IsInherit(paf::ui::Text::TypeName()))
			? static_cast<paf::ui::Text *>(txtW) : NULL;
		if (!txt) {
			txt = new paf::ui::Text(widget, NULL);
			if (!txt)
				return WIFI_ERR_NO_MEMORY;
		}
		txt->SetName("TEXT_RSSI");
		txt->SetString(paf::wstring(L"WIRED"));
		txt->SetSize(paf::math::v4(80.0f, 0.0f, 0.0f, 0.0f));
		txt->SetStyleAttribute((paf::graph::TextStyleAttribute)1, 0, 0, (int32_t)22);
		txt->SetPos(paf::math::v4(236.0f, 0.0f, 0.0f, 0.0f));
		txt->SetAdjust(2, 2, 0);
		txt->SetAlign(0, 0, 0, NULL);
	} else {
		paf::ui::Widget *oldTxt = widget->FindChild("TEXT_RSSI", 0);
		if (oldTxt && oldTxt->IsInherit(paf::ui::Text::TypeName()))
			oldTxt->DestroyWidget();

		paf::ui::Widget *iconW = widget->FindChild("ICON_RSSI", 0);
		paf::ui::Plane *icon = (iconW && iconW->IsInherit(paf::ui::Plane::TypeName()))
			? static_cast<paf::ui::Plane *>(iconW) : NULL;
		if (!icon) {
			icon = new paf::ui::Plane(widget, NULL);
			if (!icon)
				return WIFI_ERR_NO_MEMORY;
			icon->SetName("ICON_RSSI");
			icon->SetSize(paf::math::v4(50.0f, 50.0f, 0.0f, 0.0f));
			wifiSetAlignX(icon, 0, NULL);
			wifiSetAlignY(icon, 0, NULL);
			icon->SetPos(paf::math::v4(258.0f, 0.0f, 0.0f, 0.0f));
		}
		setPlaneTexture(icon, paf::IDParam(getRssiTextureName((SceUInt32)ap.rssi, true)));
	}

	if (ap.security != 0) {
		paf::ui::Widget *lockW = widget->FindChild("ROCK_ICON", 0);
		paf::ui::Plane *lock = (lockW && lockW->IsInherit(paf::ui::Plane::TypeName()))
			? static_cast<paf::ui::Plane *>(lockW) : NULL;
		if (!lock) {
			lock = new paf::ui::Plane(widget, NULL);
			if (!lock)
				return WIFI_ERR_NO_MEMORY;
			lock->SetName("ROCK_ICON");
			lock->SetSize(paf::math::v4(50.0f, 50.0f, 0.0f, 0.0f));
			wifiSetAlignX(lock, 0, NULL);
			wifiSetAlignY(lock, 0, NULL);
			lock->SetPos(paf::math::v4(210.0f, 0.0f, 0.0f, 0.0f));
		}
		setPlaneTexture(lock, paf::IDParam("tex_secure_rock"));
	} else {
		paf::ui::Widget *lockW = widget->FindChild(paf::IDParam("ROCK_ICON"), 0);
		if (lockW && lockW->IsInherit(paf::ui::Plane::TypeName()))
			lockW->DestroyWidget();
	}

	return updateConnBlinkIcon(widget, ap.connected);
}

SceInt32 wifiCountFreeApSlots(SceInt32 *outFree)
{
	SceInt32 count = 0;
	SceInt32 ret = 0;
	for (SceUInt32 i = 0; i < 30; ++i) {
		SceInt32 flag = 0;
		ret = wifiRegGetInt(kNetRegPaths[i], "/COMMON/conf_flag", &flag);
		if (ret != 0)
			break;
		if (flag == 0)
			++count;
	}
	if (ret == 0)
		*outFree = count;
	return ret;
}

SceInt32 wifiFindFreeUsbEthIndex(void)
{
	paf::wstring base = wifiGetString(paf::IDParam(0xE464231Au)); /* msg_tool_usb_ethernet */
	paf::string utf8;
	paf::common::Utf16ToUtf8(base, &utf8);

	for (SceUInt32 i = 1; i <= 30; ++i) {
		char name[65];
		sce_paf_memset(name, 0, sizeof(name));
		sce_paf_snprintf(name, sizeof(name), "%s_%d", utf8.c_str(), i);
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_savedAps.begin(), g_savedAps.end(), MatchConfName(name));
		if (it == g_savedAps.end())
			return (SceInt32)i;
	}
	return -1;
}

SceInt32 wifiFindFreeSerialNo(void)
{
	for (SceInt32 s = 1; s <= 30; ++s) {
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_savedAps.begin(), g_savedAps.end(), MatchSerialNo(s));
		if (it == g_savedAps.end())
			return s;
	}
	return 0;
}

SceInt32 wifiHasWiredSavedAp(void)
{
	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		g_savedAps.begin(), g_savedAps.end(), MatchDevice(1));
	return (it != g_savedAps.end() && &(*it) != NULL) ? 1 : 0;
}

SceInt32 wifiCheckSavedApVisible(const char *elementId, bool *visible)
{
	SceUInt32 idx = 0;
	for (; idx < 30; ++idx) {
		if (sce_paf_strcmp(elementId, kSavedApElementIds[idx]) == 0)
			break;
	}
	if (idx >= 30)
		return -1;

	*visible = (!g_savedAps.empty() && idx < g_savedAps.size());
	return 0;
}

bool wifiHasSelectedSavedAp(void)
{
	return g_selectedSavedIdx >= 0;
}

bool wifiHasSavedAps(void)
{
	return !g_savedAps.empty();
}

WifiApInfo *wifiFindSavedApBySsid(const char *ssid)
{
	if (g_savedAps.empty())
		return NULL;
	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		g_savedAps.begin(), g_savedAps.end(), MatchSsid(ssid));
	return (it != g_savedAps.end()) ? &(*it) : NULL;
}

SceInt32 wifiCheckSavedApDuplicate(const char *ssid, SceInt32 secType, const char *key)
{
	if (g_savedAps.empty())
		return 0;
	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		g_savedAps.begin(), g_savedAps.end(), MatchSsid(ssid));
	if (it == g_savedAps.end())
		return 0;
	if (it->security != secType)
		return 1;
	if (secType == 0)
		return 2;
	return (sce_paf_strcmp(it->key, key) == 0) ? 2 : 1;
}

const char *wifiGetNetRegPath(SceUInt32 idx)
{
	return (idx < 30) ? kNetRegPaths[idx] : NULL;
}

void wifiClearUnseenSavedApRssi(void)
{
	for (SceUInt32 i = 0; i < g_savedAps.size(); ++i) {
		WifiApInfo &ap = g_savedAps.at(i);
		bool changed = false;
		if (ap.scanState != 2 && ap.rssi != 0) {
			ap.rssi = 0;
			changed = true;
		}
		ap.scanState = 0;
		if (changed && ap.elementId)
			UIManager::reloadElement(ap.elementId, true);
	}
}

void wifiClearAllSavedApConnectionState(void)
{
	for (SceUInt32 i = 0; i < g_savedAps.size(); ++i) {
		WifiApInfo &ap = g_savedAps.at(i);
		ap.connected = 0;
		ap.rssi = 0;
	}
}

void wifiSetWifiFlag(SceInt32 val)
{
	g_wifiFlag = val;
}

SceInt32 wifiGetWifiFlag(void)
{
	return g_wifiFlag;
}

void wifiSetFlightModeFlag(SceInt32 val)
{
	g_flightModeFlag = val;
}

SceInt32 wifiGetApAutoConfig(void)
{
	return g_apAutoConfig;
}

void wifiSetListDirty(bool dirty)
{
	g_listDirty = dirty;
}

void wifiUpdateConnectedApState(bool connected, bool reloadUi)
{
	if (connected) {
		char confName[256];
		sce_paf_memset(confName, 0, sizeof(confName));
		if (WifiNetCtl::GetInstance()->GetInfo(1, confName) == 0) {
			WifiApInfo *found = wifiFindSavedApByConfName(confName);
			if (found) {
				if (reloadUi && found->elementId)
					UIManager::reloadElement(found->elementId, true);
				if (g_savedAps.size() > 1) {
					for (SceUInt32 i = 0; i < g_savedAps.size(); ++i) {
						WifiApInfo &ap = g_savedAps.at(i);
						if (sce_paf_strcmp(ap.confName, confName) != 0) {
							ap.connected = 0;
							if (reloadUi && ap.elementId)
								UIManager::reloadElement(ap.elementId, true);
						}
					}
				}
			}
		}
	} else {
		for (SceUInt32 i = 0; i < g_savedAps.size(); ++i) {
			WifiApInfo &ap = g_savedAps.at(i);
			ap.connected = 0;
			if (reloadUi && ap.elementId)
				UIManager::reloadElement(ap.elementId, true);
		}
	}
}

SceInt32 wifiSelectSavedApByElementId(const char *elementId)
{
	for (SceUInt32 i = 0; i < 30; ++i) {
		if (sce_paf_strcmp(elementId, kSavedApElementIds[i]) == 0) {
			g_selectedSavedIdx = (SceInt32)i;
			return 0;
		}
	}
	return -1;
}

SceInt32 wifiSelectSavedApByIndex(SceInt32 idx)
{
	if ((SceUInt32)idx <= 30) {
		g_selectedSavedIdx = idx;
		return 0;
	}
	return -1;
}

SceInt32 wifiGetSelectedSavedApIndex(SceInt32 *outIdx)
{
	if (g_selectedSavedIdx < 0)
		return -1;
	*outIdx = g_selectedSavedIdx;
	return 0;
}

SceInt32 wifiAddSavedAp(const WifiApInfo *info)
{
	if (!info || g_savedAps.size() >= 30)
		return -1;
	WifiApInfo copy;
	copy.elementId = info->elementId;
	copy.regPath = info->regPath;
	copy.rssi = info->rssi;
	sce_paf_memcpy(copy.confName, info->confName, sizeof(copy.confName));
	sce_paf_memcpy(copy.ssid, info->ssid, sizeof(copy.ssid));
	sce_paf_memcpy(copy.key, info->key, sizeof(copy.key));
	copy.security = info->security;
	copy.device = info->device;
	copy.connected = info->connected;
	copy.confIndex = info->confIndex;
	copy.confType = info->confType;
	copy.confSerialNo = info->confSerialNo;
	copy.enableAutoConnect = info->enableAutoConnect;
	copy.scanState = info->scanState;
	if (g_savedAps.size() != 30)
		g_savedAps.push_back(copy);
	return (SceInt32)g_savedAps.size();
}

SceInt32 wifiTouchSavedApBySsid(const WifiApInfo *info)
{
	if (g_savedAps.empty())
		return -1;
	paf::find_if(g_savedAps.begin(), g_savedAps.end(), MatchSsid(info->ssid));
	return 0;
}

WifiApInfo *wifiGetSelectedSavedAp(void)
{
	if (g_selectedSavedIdx < 0)
		return NULL;
	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		g_savedAps.begin(), g_savedAps.end(), MatchElementId(kSavedApElementIds[g_selectedSavedIdx]));
	return (it != g_savedAps.end()) ? &(*it) : NULL;
}

WifiApInfo *wifiFindSavedApByConfName(const char *confName)
{
	if (g_savedAps.empty())
		return NULL;
	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		g_savedAps.begin(), g_savedAps.end(), MatchConfName(confName));
	return (it != g_savedAps.end()) ? &(*it) : NULL;
}

SceInt32 wifiSetScanCallbacks(void (*onStart)(SceInt32, void *), void (*onFinish)(SceInt32, void *), void *userData)
{
	if (onFinish)
		g_onScanFinish = onFinish;
	if (onStart)
		g_onScanStart = onStart;
	if (userData)
		g_scanCbUserData = userData;
	return 0;
}

void wifiSetScanPhase(SceInt32 phase)
{
	g_scanPhase = phase;
}

SceInt32 wifiGetScanPhase(void)
{
	return g_scanPhase;
}

SceInt32 wifiStartNextScanPhase(void)
{
	const char *ssids[10];
	SceInt32 nextPhase = 0;
	SceInt32 ret = 0;

	g_scanSsidCount = 0;

	if (g_scanPhase == 0) {
		g_scanNextIdx = 0;
		nextPhase = 1;
	} else if (g_savedAps.empty()) {
		g_scanPhase = 0;
		if (g_onScanFinish)
			g_onScanFinish(0, g_scanCbUserData);
		return 0;
	} else if (g_scanPhase == 1) {
		SceUInt32 i = 0;
		for (; i < g_savedAps.size(); ++i) {
			WifiApInfo &ap = g_savedAps.at(i);
			if (ap.rssi == 0 && ap.device == 0) {
				ssids[g_scanSsidCount++] = ap.ssid;
				ap.scanState = 1;
			}
			if (g_scanSsidCount == 10)
				break;
		}
		if (g_scanSsidCount > 0) {
			g_scanNextIdx = (g_scanSsidCount == 10 && i + 1 < g_savedAps.size()) ? (i + 1) : 0;
			nextPhase = 2;
		} else {
			g_scanNextIdx = 0;
			g_scanPhase = 0;
			if (g_onScanFinish)
				g_onScanFinish(0, g_scanCbUserData);
			return 0;
		}
	} else if (g_scanPhase == 2) {
		if (g_scanNextIdx != 0 && g_scanNextIdx < g_savedAps.size()) {
			while (g_scanNextIdx < g_savedAps.size()) {
				WifiApInfo &ap = g_savedAps.at(g_scanNextIdx);
				if (ap.rssi == 0 && ap.device == 0) {
					ssids[g_scanSsidCount++] = ap.ssid;
					ap.scanState = 1;
				}
				if (g_scanSsidCount == 10)
					break;
				++g_scanNextIdx;
			}
			if (g_scanSsidCount > 0) {
				if (g_scanSsidCount == 10 && g_scanNextIdx + 1 < g_savedAps.size()) {
					++g_scanNextIdx;
					nextPhase = 2;
				} else {
					g_scanNextIdx = 0;
					nextPhase = 3;
				}
			} else {
				g_scanNextIdx = 0;
				g_scanPhase = 0;
				if (g_onScanFinish)
					g_onScanFinish(0, g_scanCbUserData);
				return 0;
			}
		} else {
			g_scanNextIdx = 0;
			g_scanPhase = 0;
			if (g_onScanFinish)
				g_onScanFinish(0, g_scanCbUserData);
			return 0;
		}
	} else if (g_scanPhase == 3) {
		g_scanPhase = 0;
		if (g_onScanFinish)
			g_onScanFinish(0, g_scanCbUserData);
		return 0;
	} else {
		return 0;
	}

	ret = WifiNetCtl::GetInstance()->StartScan(ssids, g_scanSsidCount);
	if (ret != 0) {
		if (ret != (SceInt32)0x80412187) {
			g_scanNextIdx = 0;
			g_scanPhase = 0;
			if (g_onScanFinish)
				g_onScanFinish(ret, g_scanCbUserData);
			return ret;
		}
		g_scanRetryFresh = true;
	}
	g_scanPhase = nextPhase;
	return ret;
}

bool wifiIsRegionJapan(void)
{
	return g_region == 1;
}

void wifiHandleScanResult(void)
{
	if (g_scanPhase == 4) {
		if (g_onScanFinish)
			g_onScanFinish(0, g_scanCbUserData);
		return;
	}

	SceInt32 errCode = 0;
	SceInt32 ret = wifiNetCtlInetGetResult(4, &errCode);
	if (ret != 0) {
		g_scanPhase = 0;
		if (g_onScanFinish)
			g_onScanFinish(ret, g_scanCbUserData);
		return;
	}
	if (errCode != 0) {
		g_scanPhase = 0;
		if (g_onScanFinish)
			g_onScanFinish(ret, g_scanCbUserData);
		return;
	}

	SceNetEtherAddr bssidList[10];
	SceInt32 phase = g_scanPhase;
	SceInt32 count = 0;

	if (phase == 1) {
		count = wifiNetCtlScanGetBssList(bssidList, 10);
		if (count == (SceInt32)0x80412199)
			return;
	} else if (phase == 2 || phase == 3) {
		count = (g_scanSsidCount == 1) ? 1 : wifiNetCtlScanGetMultiResult(bssidList, 10);
	} else {
		if (g_scanNextIdx == 0) {
			g_scanPhase = 0;
			if (g_onScanFinish)
				g_onScanFinish(0, g_scanCbUserData);
			return;
		}
		wifiStartNextScanPhase();
		return;
	}

	if (count > 0) {
		if (phase == 1)
			g_scannedAps.clear();

		for (SceInt32 i = 0; i < count; ++i) {
			WifiScanBssInfo bss;
			sce_paf_memset(&bss, 0, sizeof(bss));
			if (g_scanSsidCount == 1) {
				ret = wifiNetCtlScanGetSingleResult(&bss, 0, 0);
			} else {
				SceUInt8 ieBuf[0x800];
				SceInt32 ieLen = 0;
				sce_paf_memset(ieBuf, 0, sizeof(ieBuf));
				ret = wifiNetCtlScanGetBssInfo(i, &bss);
				if (phase == 1)
					ret = wifiNetCtlScanParseBss(&bssidList[i], &bss, ieBuf, &ieLen);
				else if (phase == 2 || phase == 3)
					ret = wifiNetCtlScanParseMultiBss(&bssidList[i], &bss, ieBuf, &ieLen);
			}

			if (bss.ssid[0] != '\0' && ret == 0) {
				WifiApInfo *saved = wifiFindSavedApBySsid(bss.ssid);
				if (saved) {
					if ((SceUInt32)saved->rssi < bss.rssi)
						saved->rssi = (SceInt32)bss.rssi;
					saved->scanState = 2;
					if (saved->elementId)
						UIManager::reloadElement(saved->elementId, true);
				} else if (phase == 1) {
					if (g_scanRetryFresh) {
						g_scanRetryFresh = false;
						SceUInt32 tsSec = (SceUInt32)(bss.timestamp / 1000000ULL);
						if ((SceInt32)(wifiGetUptimeSeconds() - tsSec) > 3) {
							g_scanPhase = 0;
							break;
						}
					}

					paf::vector<WifiApInfo>::iterator sit = paf::find_if(
						g_scannedAps.begin(), g_scannedAps.end(), MatchSsid(bss.ssid));
					if (sit == g_scannedAps.end()) {
						WifiApInfo info;
						sce_paf_memset(&info, 0, sizeof(info));
						info.enableAutoConnect = 1;
						info.rssi = (SceInt32)bss.rssi;
						sce_paf_memcpy(info.ssid, bss.ssid, bss.ssidLen);

						switch (bss.security) {
						case 0:
						case 7:
							info.security = 0;
							break;
						case 1:
							info.security = 1;
							break;
						case 3:
						case 4:
						case 5:
						case 6:
							info.security = 2;
							break;
						default:
							info.security = 0;
							break;
						}

						if (g_region == 1 && sce_paf_strcmp(bss.ssid, "PLAYSTATION") == 0) {
							info.confType = 1;
							info.security = 2;
						}

						if (g_scannedAps.size() < 10)
							g_scannedAps.push_back(info);

						char bssidStr[18];
						sceNetEtherNtostr(&bss.bssid, bssidStr, sizeof(bssidStr));
					}
				}
			}
		}

		SceUInt32 infoBuf[64];
		sce_paf_memset(infoBuf, 0, sizeof(infoBuf));
		if (WifiNetCtl::GetInstance()->GetInfo(10, infoBuf) == 0 && infoBuf[0] != 0) {
			SceInt32 connRssi = (SceInt32)infoBuf[0];
			char connSsid[256];
			sce_paf_memset(connSsid, 0, sizeof(connSsid));
			if (WifiNetCtl::GetInstance()->GetInfo(7, connSsid) == 0) {
				WifiApInfo *saved = wifiFindSavedApBySsid(connSsid);
				if (saved) {
					saved->rssi = connRssi;
					saved->scanState = 2;
					if (saved->elementId)
						UIManager::reloadElement(saved->elementId, true);
				}
			}
		}

		if (ret != 0) {
			g_scanPhase = 0;
			if (g_onScanFinish)
				g_onScanFinish(ret, g_scanCbUserData);
			return;
		}
		if (phase == 1) {
			for (SceUInt32 j = 0; j < 10; ++j)
				UIManager::reloadElement(kScannedApElementIds[j], true);
			UIManager::reloadElement("id_searching", true);
		}
		wifiStartNextScanPhase();
		return;
	}

	if (g_scanNextIdx == 0) {
		g_scanPhase = 0;
		if (g_onScanFinish)
			g_onScanFinish(0, g_scanCbUserData);
		return;
	}
	wifiStartNextScanPhase();
}

bool wifiIsScanPaused(void)
{
	return g_scanPaused;
}

SceInt32 wifiKickScan(void)
{
	if (g_scanPhase == 4 || g_scanPaused)
		return 0;
	SceInt32 ret = wifiStartNextScanPhase();
	if (g_onScanStart)
		g_onScanStart(ret, g_scanCbUserData);
	return ret;
}

SceInt32 wifiBindScannedApElement(const char *elementId, void *element)
{
	if (g_scannedAps.empty())
		return -1;

	SceUInt32 idx = 0;
	for (; idx < 10; ++idx) {
		if (sce_paf_strcmp(elementId, kScannedApElementIds[idx]) == 0)
			break;
	}
	if (idx >= 10 || idx >= g_scannedAps.size())
		return -1;

	WifiApInfo &ap = g_scannedAps.at(idx);
	if (g_region == 1 && ap.confType == 1) {
		paf::wstring spot = wifiGetString(paf::IDParam(0xEC126CA9u)); /* msg_psspot */
		paf::string utf8;
		paf::common::Utf16ToUtf8(spot, &utf8);
		SceAppSettings_5FD4997E((Element *)element, "title", utf8.c_str());
	} else {
		SceAppSettings_5FD4997E((Element *)element, "title", ap.ssid);
	}
	ap.elementId = elementId;
	return 0;
}

SceInt32 wifiUpdateScannedApWidget(const char *elementId, paf::ui::Widget *widget)
{
	if (g_scannedAps.empty())
		return -1;

	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		g_scannedAps.begin(), g_scannedAps.end(), MatchElementId(elementId));
	if (it == g_scannedAps.end())
		return -1;

	WifiApInfo &ap = *it;
	widget->GetSize(0);

	paf::ui::Widget *iconW = widget->FindChild(paf::IDParam("ICON_RSSI"), 0);
	paf::ui::Plane *icon = (iconW && iconW->IsInherit(paf::ui::Plane::TypeName()))
		? static_cast<paf::ui::Plane *>(iconW) : NULL;
	if (!icon) {
		icon = new paf::ui::Plane(widget, NULL);
		if (!icon)
			return WIFI_ERR_NO_MEMORY;
		icon->SetName("ICON_RSSI");
		icon->SetAlign(0, 0, 0, NULL);
		icon->SetAlign(0, 0, 0, NULL);
		icon->SetSize(paf::math::v4(54.0f, 50.0f, 0.0f, 0.0f));
		icon->SetPos(paf::math::v4(258.0f, 0.0f, 0.0f, 0.0f));
	}
	setPlaneTexture(icon, paf::IDParam(getRssiTextureName((SceUInt32)ap.rssi, false)));

	if (ap.security != 0) {
		paf::ui::Widget *lockW = widget->FindChild(paf::IDParam("ROCK_ICON"), 0);
		paf::ui::Plane *lock = (lockW && lockW->IsInherit(paf::ui::Plane::TypeName()))
			? static_cast<paf::ui::Plane *>(lockW) : NULL;
		if (!lock) {
			lock = new paf::ui::Plane(widget, NULL);
			if (!lock)
				return WIFI_ERR_NO_MEMORY;
			lock->SetName("ROCK_ICON");
			lock->SetSize(paf::math::v4(50.0f, 50.0f, 0.0f, 0.0f));
			lock->SetPos(paf::math::v4(210.0f, 0.0f, 0.0f, 0.0f));
			lock->SetAlign(0, 0, 0, NULL);
		}
		setPlaneTexture(lock, paf::IDParam("tex_secure_rock"));
	} else {
		paf::ui::Widget *lockW = widget->FindChild(paf::IDParam("ROCK_ICON"), 0);
		if (lockW && lockW->IsInherit(paf::ui::Plane::TypeName()))
			lockW->DestroyWidget();
	}

	paf::ui::Widget *tri = widget->FindChild(paf::IDParam("menuitem_triangle"), 0);
	if (tri)
		tri->DestroyWidget();
	return -1;
}

SceInt32 wifiCheckScannedApVisible(const char *elementId, bool *visible)
{
	SceUInt32 idx = 0;
	for (; idx < 10; ++idx) {
		if (sce_paf_strcmp(elementId, kScannedApElementIds[idx]) == 0)
			break;
	}
	if (idx >= 10)
		return -1;

	*visible = (!g_scannedAps.empty() && idx < g_scannedAps.size());
	return 0;
}

bool wifiHasScannedAps(void)
{
	return !g_scannedAps.empty();
}

SceInt32 wifiRemoveSelectedScannedAp(void)
{
	if (g_selectedScannedIdx >= 0) {
		WifiApInfo &ap = g_scannedAps.at((SceUInt32)g_selectedScannedIdx);
		paf::vector<WifiApInfo>::iterator it = paf::find_if(
			g_scannedAps.begin(), g_scannedAps.end(), MatchElementId(ap.elementId));
		if (it != g_scannedAps.end())
			g_scannedAps.erase(it);
		g_scannedDeleted = true;
	}
	return -1;
}

SceInt32 wifiSelectScannedApByElementId(const char *elementId)
{
	for (SceUInt32 i = 0; i < 10; ++i) {
		if (sce_paf_strcmp(elementId, kScannedApElementIds[i]) == 0) {
			g_selectedScannedIdx = (SceInt32)i;
			return 0;
		}
	}
	return -1;
}

WifiApInfo *wifiGetSelectedScannedAp(void)
{
	if (g_selectedScannedIdx < 0)
		return NULL;
	paf::vector<WifiApInfo>::iterator it = paf::find_if(
		g_scannedAps.begin(), g_scannedAps.end(), MatchElementId(kScannedApElementIds[g_selectedScannedIdx]));
	return (it != g_scannedAps.end()) ? &(*it) : NULL;
}

SceInt32 wifiCreateAutoConfigIcon(const char *pageId, paf::ui::Widget *parent)
{
	paf::ui::Plane *plane = new paf::ui::Plane(parent, NULL);
	if (!plane)
		return -1;

	if (sce_paf_strcmp(pageId, "page_wifi_wps") == 0) {
		plane->SetSize(paf::math::v4(100.0f, 50.0f, 0.0f, 0.0f));
		setPlaneTexture(plane, paf::IDParam("tex_wps"));
	} else if (sce_paf_strcmp(pageId, "page_wifi_aoss") == 0) {
		plane->SetSize(paf::math::v4(50.0f, 50.0f, 0.0f, 0.0f));
		setPlaneTexture(plane, paf::IDParam("tex_aoss"));
	} else if (sce_paf_strcmp(pageId, "page_wifi_rakuraku") == 0) {
		plane->SetSize(paf::math::v4(50.0f, 50.0f, 0.0f, 0.0f));
		setPlaneTexture(plane, paf::IDParam("tex_rakuraku"));
	}

	plane->SetAlign(0, 0, 0, NULL);
	plane->SetAlign(0, 0, 0, NULL);
	plane->SetPos(paf::math::v4(236.0f, 0.0f, 0.0f, 0.0f));
	return 0;
}

bool wifiIsPsSpotAvailable(void)
{
	SceUInt32 info[64];
	sce_paf_memset(info, 0, sizeof(info));
	return WifiNetCtl::GetInstance()->GetNatInfo(23, info) == 0 && info[0] == 1 && g_region == 1;
}

void wifiPauseScan(void)
{
	g_scanPaused = true;
}

void wifiResumeScan(void)
{
	g_scanPaused = false;
}

void wifiSetApListUpdated(bool updated)
{
	g_apListUpdated = updated;
}

void wifiApListRefreshFromRegistry(void)
{
	SceInt32 activeIds[30];
	SceInt32 newIds[30];
	SceInt32 existingIds[30];
	SceInt32 activeCount = 0;
	SceInt32 newCount = 0;

	sce_paf_memset(activeIds, -1, sizeof(activeIds));
	sce_paf_memset(newIds, -1, sizeof(newIds));

	for (SceUInt32 i = 0; i < 30; ++i) {
		SceInt32 flag = 0;
		if (wifiRegGetInt(kNetRegPaths[i], "/COMMON/conf_flag", &flag) != 0)
			return;
		if (flag == 1)
			activeIds[activeCount++] = (SceInt32)(i + 1);
	}

	if (activeCount == 0 || (SceUInt32)activeCount == g_savedAps.size())
		return;

	g_apListUpdated = true;
	if (!g_savedAps.empty()) {
		sce_paf_memset(existingIds, -1, sizeof(existingIds));
		if (activeCount > (SceInt32)g_savedAps.size()) {
			for (SceUInt32 i = 0; i < g_savedAps.size(); ++i)
				existingIds[i] = g_savedAps.at(i).confIndex;

			for (SceInt32 i = 0; i < activeCount; ++i) {
				bool found = false;
				for (SceUInt32 j = 0; j < g_savedAps.size(); ++j) {
					if (activeIds[i] == existingIds[j]) {
						found = true;
						break;
					}
				}
				if (!found)
					newIds[newCount++] = activeIds[i];
			}
		}
	} else {
		for (SceInt32 i = 0; i < activeCount; ++i) {
			if (activeIds[i] > 0)
				newIds[newCount++] = activeIds[i];
		}
	}

	for (SceInt32 i = 0; i < newCount; ++i) {
		SceInt32 confIdx = newIds[i];
		const char *regPath = kNetRegPaths[confIdx - 1];
		char ssid[33];
		char confName[65];
		char key[65];
		SceInt32 sec = 0;
		SceInt32 dev = 0;
		SceInt32 confType = 0;
		SceInt32 serialNo = 0;
		SceInt32 autoConn = 0;

		sce_paf_memset(ssid, 0, sizeof(ssid));
		sce_paf_memset(confName, 0, sizeof(confName));
		sce_paf_memset(key, 0, sizeof(key));

		if (wifiRegGetStr(regPath, "/WIFI/ssid", ssid, sizeof(ssid)) != 0)
			break;
		if (wifiRegGetStr(regPath, "/COMMON/conf_name", confName, sizeof(confName)) != 0)
			break;
		if (wifiRegGetInt(regPath, "/WIFI/wifi_security", &sec) != 0)
			break;
		if (sec == 1 && wifiRegGetStr(regPath, "/WIFI/wep_key", key, sizeof(key)) != 0)
			break;
		if (sec == 2 && wifiRegGetStr(regPath, "/WIFI/wpa_key", key, sizeof(key)) != 0)
			break;
		if (wifiRegGetInt(regPath, "/COMMON/device", &dev) != 0)
			break;
		if (wifiRegGetInt(regPath, "/COMMON/conf_type", &confType) != 0)
			break;
		if (wifiRegGetInt(regPath, "/COMMON/conf_serial_no", &serialNo) != 0)
			break;
		if (wifiRegGetInt(regPath, "/COMMON/enable_auto_connect", &autoConn) != 0)
			break;

		WifiApInfo info;
		sce_paf_memset(&info, 0, sizeof(info));
		sce_paf_memcpy(info.confName, confName, sizeof(info.confName));
		sce_paf_memcpy(info.ssid, ssid, sizeof(info.ssid));
		sce_paf_memcpy(info.key, key, sizeof(info.key));
		info.regPath = regPath;
		info.security = sec;
		info.device = dev;
		info.confIndex = confIdx;
		info.confType = confType;
		info.confSerialNo = serialNo;
		info.enableAutoConnect = autoConn;

		SceInt32 count = wifiAddSavedAp(&info);
		if (count > 0 && count - 1 <= 30)
			g_selectedSavedIdx = count - 1;
	}
}

bool wifiIsApListUpdated(void)
{
	return g_apListUpdated;
}

void wifiSetWiredConnState(bool connected, SceInt32 state)
{
	g_wiredConnected = connected;
	g_wiredConnState = state;
}

SceInt32 wifiUpdateWiredApWidget(const char *elementId, paf::ui::Widget *widget)
{
	(void)elementId;
	paf::ui::Widget *ethW = widget->FindChild(paf::IDParam("ICON_ETHER"), 0);
	if (!ethW || !ethW->IsInherit(paf::ui::Plane::TypeName())) {
		paf::ui::Plane *eth = new paf::ui::Plane(widget, NULL);
		if (!eth)
			return -1;
		eth->SetName("ICON_ETHER");
		eth->SetSize(paf::math::v4(50.0f, 50.0f, 0.0f, 0.0f));
		eth->SetAlign(0, 0, 0, NULL);
		eth->SetAlign(0, 0, 0, NULL);
		eth->SetPos(paf::math::v4(258.0f, 0.0f, 0.0f, 0.0f));
		setPlaneTexture(eth, paf::IDParam("tex_wired_lan_on"));
	}

	return updateConnBlinkIcon(widget, g_wiredConnState);
}
