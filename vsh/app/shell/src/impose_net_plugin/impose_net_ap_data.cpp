/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * Wi-Fi access point list model and /CONFIG/NET/01..30 registry storage.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/algorithm>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/encoded_string.h>
#include <common/string_util.h>
#include "impose_net_plugin.h"

PAF_VECTOR_INLINE_DTOR(ImposeNetApEntry)
PAF_VECTOR_NOINLINE_COPY(ImposeNetApEntry)
PAF_VECTOR_NOINLINE_PUSH_BACK(ImposeNetApEntry, paf::allocator<ImposeNetApEntry>)

using namespace paf;
using namespace paf::common;

static const char *s_netConfigPaths[NETCTL_MAX_CONFIGS] = {
	"/CONFIG/NET/01", "/CONFIG/NET/02", "/CONFIG/NET/03", "/CONFIG/NET/04",
	"/CONFIG/NET/05", "/CONFIG/NET/06", "/CONFIG/NET/07", "/CONFIG/NET/08",
	"/CONFIG/NET/09", "/CONFIG/NET/10", "/CONFIG/NET/11", "/CONFIG/NET/12",
	"/CONFIG/NET/13", "/CONFIG/NET/14", "/CONFIG/NET/15", "/CONFIG/NET/16",
	"/CONFIG/NET/17", "/CONFIG/NET/18", "/CONFIG/NET/19", "/CONFIG/NET/20",
	"/CONFIG/NET/21", "/CONFIG/NET/22", "/CONFIG/NET/23", "/CONFIG/NET/24",
	"/CONFIG/NET/25", "/CONFIG/NET/26", "/CONFIG/NET/27", "/CONFIG/NET/28",
	"/CONFIG/NET/29", "/CONFIG/NET/30"
};

static bool CompareApByRssiDesc(const ImposeNetApEntry &a, const ImposeNetApEntry &b)
{
	return a.rssiPercentage > b.rssiPercentage;
}

ImposeNetApData::ImposeNetApData()
	: m_scanned(), m_registered(), m_display(), m_selected(NULL),
	  m_selectedSetupIdx(-1), m_connectedConfigId(0), m_apAutoConfig(-1),
	  m_enteredKey(), m_region(0)
{
	m_enteredKey.assign(NULL, 0);
}

ImposeNetApData::~ImposeNetApData()
{
}

int32_t ImposeNetApData::LoadRegisteredConfigs(void)
{
	char ssidBuf[33];
	char nameBuf[65];
	char keyBuf[65];
	int32_t confFlag = 0;
	int32_t security = 0;
	int32_t device = 0;
	int32_t confType = 0;
	int32_t serialNo = 0;

	sce_paf_memset(ssidBuf, 0, sizeof(ssidBuf));
	sce_paf_memset(nameBuf, 0, sizeof(nameBuf));
	sce_paf_memset(keyBuf, 0, sizeof(keyBuf));

	ImposeNetApEntry entry;

	sce_paf_memset(entry.confName, 0, 33);
	sce_paf_memset(entry.ssid, 0, sizeof(entry.ssid));
	sce_paf_memset(entry.securityKey, 0, sizeof(entry.securityKey));
	entry.regPath = NULL;
	entry.configId = 0;
	entry.rssiPercentage = 0;
	entry.security = 0;
	entry.device = 0;
	entry.isRegistered = 0;
	entry.confType = 0;
	entry.confSerialNo = 0;
	entry.isInRange = false;

	int32_t ret = 0;

	for (uint32_t i = 0; i < NETCTL_MAX_CONFIGS; ++i) {
		const char *path = s_netConfigPaths[i];

		ret = ImposeNetRegGetInt(path, "/COMMON/conf_flag", &confFlag);
		if (ret != 0)
			break;
		sce_paf_memset(&entry, 0, sizeof(entry));
		if (confFlag == 1) {
			ret = ImposeNetRegGetStr(path, "/WIFI/ssid", ssidBuf, sizeof(ssidBuf));
			if (ret != 0)
				break;
			ret = ImposeNetRegGetStr(path, "/COMMON/conf_name", nameBuf, sizeof(nameBuf));
			if (ret != 0)
				break;
			ret = ImposeNetRegGetInt(path, "/WIFI/wifi_security", &security);
			if (ret != 0)
				break;
			if (security == 1) {
				ret = ImposeNetRegGetStr(path, "/WIFI/wep_key", keyBuf, sizeof(keyBuf));
				if (ret != 0)
					break;
			} else if (security == 2) {
				ret = ImposeNetRegGetStr(path, "/WIFI/wpa_key", keyBuf, sizeof(keyBuf));
				if (ret != 0)
					break;
			}
			ret = ImposeNetRegGetInt(path, "/COMMON/device", &device);
			if (ret != 0)
				break;
			ret = ImposeNetRegGetInt(path, "/COMMON/conf_type", &confType);
			if (ret != 0)
				break;
			ret = ImposeNetRegGetInt(path, "/COMMON/conf_serial_no", &serialNo);
			if (ret != 0)
				break;

			if (device == 0) {
				sce_paf_memcpy(entry.confName, nameBuf, sizeof(entry.confName));
				sce_paf_memcpy(entry.ssid, ssidBuf, sizeof(entry.ssid));
				sce_paf_memcpy(entry.securityKey, keyBuf, sizeof(entry.securityKey));
				entry.regPath = path;
				entry.configId = i + 1;
				entry.security = (uint32_t)security;
				entry.device = (uint32_t)device;
				entry.isRegistered = 1;
				entry.confType = (uint32_t)confType;
				entry.confSerialNo = (uint32_t)serialNo;
				if (m_registered.size() < NETCTL_MAX_CONFIGS)
					m_registered.push_back(entry);
			}
		}
	}
	return ret;
}

int32_t ImposeNetApData::Init(int32_t execMode)
{
	int32_t autoCfg = 0;

	if (ImposeNetRegGetInt("/CONFIG/NET", "/ap_auto_config", &autoCfg) == 0)
		m_apAutoConfig = autoCfg;
	else
		m_apAutoConfig = 1;

	if (execMode == 0)
		LoadRegisteredConfigs();

	m_region = ImposeNetRegGetRegion();
	return 0;
}

void ImposeNetApData::ClearAll(void)
{
	m_display.clear();
	m_scanned.clear();
	m_registered.clear();
}

int32_t ImposeNetApData::FindFreeConfigSlot(uint32_t *outSlot)
{
	int32_t confFlag = 0;
	ImposeNetApEntry entry;

	sce_paf_memset(entry.confName, 0, 33);
	sce_paf_memset(entry.ssid, 0, sizeof(entry.ssid));
	sce_paf_memset(entry.securityKey, 0, sizeof(entry.securityKey));
	entry.regPath = NULL;
	entry.configId = 0;
	entry.rssiPercentage = 0;
	entry.security = 0;
	entry.device = 0;
	entry.isRegistered = 0;
	entry.confType = 0;
	entry.confSerialNo = 0;
	entry.isInRange = false;

	int32_t ret = 0;

	for (uint32_t i = 0; i < NETCTL_MAX_CONFIGS; ++i) {
		ret = ImposeNetRegGetInt(s_netConfigPaths[i], "/COMMON/conf_flag", &confFlag);
		if (ret != 0)
			break;
		if (confFlag == 0) {
			*outSlot = i;
			return 0;
		}
	}
	if (ret == 0)
		ret = IMPOSE_NET_ERR_CONFIG_FULL;
	return ret;
}

ImposeNetApEntry *ImposeNetApData::FindScannedBySsid(const char *ssid)
{
	for (vector<ImposeNetApEntry>::iterator it = m_scanned.begin();
	     it != m_scanned.end(); ++it) {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, it->ssid, EncodedString::Encoding_Utf8);
		bool match = (sce_paf_strcmp(ssid, ScePafMisc_A7C6AF5C(&enc)) == 0);

		ScePafMisc_B45A7521(&enc);
		if (match)
			return &(*it);
	}
	return NULL;
}

ImposeNetApEntry *ImposeNetApData::FindRegisteredBySsid(const char *ssid)
{
	for (vector<ImposeNetApEntry>::iterator it = m_registered.begin();
	     it != m_registered.end(); ++it) {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, it->ssid, EncodedString::Encoding_Utf8);
		bool match = (sce_paf_strcmp(ssid, ScePafMisc_A7C6AF5C(&enc)) == 0);

		ScePafMisc_B45A7521(&enc);
		if (match)
			return &(*it);
	}
	return NULL;
}

ImposeNetApEntry *ImposeNetApData::GetRegisteredAt(uint32_t index)
{
	return &m_registered.at(index);
}

ImposeNetApEntry *ImposeNetApData::GetDisplayAt(uint32_t index)
{
	return &m_display.at(index);
}

ImposeNetApEntry *ImposeNetApData::SelectDisplayAt(uint32_t index)
{
	m_selected = &m_display.at(index);
	return m_selected;
}

ImposeNetApEntry *ImposeNetApData::GetSelected(void)
{
	return m_selected;
}

bool ImposeNetApData::IsRegionJapan(void)
{
	return m_region == 1;
}

int32_t ImposeNetApData::SaveSelectedToRegistry(void)
{
	uint32_t slot = 0xFFFFFFFFU;
	wstring ssidWide;
	NetCtlRegConfig regCfg;

	sce_paf_memset(&regCfg, 0, sizeof(regCfg));
	if (m_selected == NULL)
		return IMPOSE_NET_ERR_INTERNAL;

	string ssidUtf8(m_selected->ssid);

	ssidWide.assign(NULL, 0);
	Utf8ToUtf16(ssidUtf8, &ssidWide, 0);
	wstring checkCopy = ssidWide;

	if (!ImposeNetUtilValidateString(checkCopy, 5))
		return IMPOSE_NET_ERR_INVALID_SSID;

	int32_t ret = FindFreeConfigSlot(&slot);

	if (ret < 0)
		return ret;

	const char *path = s_netConfigPaths[slot];

	m_selected->regPath = path;
	ret = ImposeNetRegResetCategory(path);
	if (ret != 0)
		return ret;

	regCfg.configId = slot + 1;
	{
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, m_selected->ssid, EncodedString::Encoding_Utf8);
		ret = ImposeNetRegSetSsid(path, "/WIFI/ssid", ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);
		if (ret != 0)
			return ret;
	}
	{
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, m_selected->ssid, EncodedString::Encoding_Utf8);
		sce_paf_memcpy(regCfg.ssid, ScePafMisc_A7C6AF5C(&enc), sizeof(regCfg.ssid));
		ScePafMisc_B45A7521(&enc);
	}

	char confName[65];

	sce_paf_memset(confName, 0, sizeof(confName));
	if (m_selected->confType == 1 && m_region == 1) {
		wstring spotName(ImposeNetUtilGetString(IDParam(IMPOSE_NET_MSG_PLAYSTATION_SPOT)));
		EncodedString enc;

		ScePafMisc_7709D1B2(&enc, spotName, EncodedString::Encoding_Utf16);
		sce_paf_memcpy(confName, ScePafMisc_A7C6AF5C(&enc), sizeof(confName));
		ScePafMisc_B45A7521(&enc);
	} else {
		sce_paf_memcpy(confName, m_selected->ssid, sce_paf_strlen(m_selected->ssid));
	}

	ret = ImposeNetRegSetStr(path, "/COMMON/conf_name", confName);
	if (ret != 0)
		return ret;

	sce_paf_memcpy(m_selected->confName, confName, sizeof(confName));
	sce_paf_memcpy(regCfg.confName, confName, sizeof(confName));

	ret = ImposeNetRegSetInt(path, "/WIFI/wifi_security", (int32_t)m_selected->security);
	if (ret != 0)
		return ret;

	regCfg.wifiSecurity = m_selected->security;
	if (regCfg.wifiSecurity == 2) {
		EncodedString enc;

		ScePafMisc_7709D1B2(&enc, m_enteredKey, EncodedString::Encoding_Utf16);
		ret = ImposeNetRegSetStr(path, "/WIFI/wpa_key", ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_7709D1B2(&enc, m_enteredKey, EncodedString::Encoding_Utf16);
		sce_paf_memcpy(regCfg.wpaKey, ScePafMisc_A7C6AF5C(&enc), sizeof(regCfg.wpaKey));
		ScePafMisc_B45A7521(&enc);
	} else if (regCfg.wifiSecurity == 1) {
		EncodedString enc;

		ScePafMisc_7709D1B2(&enc, m_enteredKey, EncodedString::Encoding_Utf16);
		ret = ImposeNetRegSetStr(path, "/WIFI/wep_key", ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_7709D1B2(&enc, m_enteredKey, EncodedString::Encoding_Utf16);
		sce_paf_memcpy(regCfg.wepKey, ScePafMisc_A7C6AF5C(&enc), sizeof(regCfg.wepKey));
		ScePafMisc_B45A7521(&enc);
	}
	if (ret != 0)
		return ret;

	ret = ImposeNetRegSetInt(path, "/COMMON/conf_type", (int32_t)m_selected->confType);
	if (ret != 0)
		return ret;

	regCfg.confType = (int32_t)m_selected->confType;
	ret = ImposeNetRegSetInt(path, "/COMMON/conf_flag", 1);
	regCfg.confFlag = 1;
	regCfg.confSerialNo = 0;
	regCfg.enableAutoConnect = 1;
	regCfg.mtu = 0;
	regCfg.ipConfig = 0;
	regCfg.dnsFlag = 0;
	if (ret == 0) {
		ImposeNetSysUpdateRegConfig(&regCfg, 1);
		m_connectedConfigId = (int32_t)(slot + 1);
	}
	return ret;
}

int32_t ImposeNetApData::IsSelectedRegistered(void)
{
	if (m_selected == NULL)
		return 0;

	ImposeNetApEntry *reg = FindRegisteredBySsid(m_selected->ssid);

	if (reg != NULL) {
		m_connectedConfigId = (int32_t)reg->configId;
		return 1;
	}
	return 0;
}

void ImposeNetApData::AddScanned(const ImposeNetApEntry &entry)
{
	if (m_scanned.size() < NETCTL_MAX_SCAN_SSIDS)
		m_scanned.push_back(entry);
}

void ImposeNetApData::UpdateScanned(const ImposeNetApEntry &entry)
{
	for (vector<ImposeNetApEntry>::iterator it = m_scanned.begin();
	     it != m_scanned.end(); ++it) {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, it->ssid, EncodedString::Encoding_Utf8);
		bool match = (sce_paf_strcmp(entry.ssid, ScePafMisc_A7C6AF5C(&enc)) == 0);

		ScePafMisc_B45A7521(&enc);
		if (match) {
			*it = entry;
			break;
		}
	}
}

void ImposeNetApData::UpdateRegistered(const ImposeNetApEntry &entry)
{
	for (vector<ImposeNetApEntry>::iterator it = m_registered.begin();
	     it != m_registered.end(); ++it) {
		EncodedString enc;

		ScePafMisc_C11CB5E4(&enc, it->ssid, EncodedString::Encoding_Utf8);
		bool match = (sce_paf_strcmp(entry.ssid, ScePafMisc_A7C6AF5C(&enc)) == 0);

		ScePafMisc_B45A7521(&enc);
		if (match) {
			*it = entry;
			break;
		}
	}
}

void ImposeNetApData::RebuildDisplayList(void)
{
	m_display.clear();
	vector<ImposeNetApEntry> copy(m_scanned);

	m_display.swap(copy);
}

void ImposeNetApData::SortScannedByRssi(void)
{
	if (!m_scanned.empty())
		sort(m_scanned.begin(), m_scanned.end(), CompareApByRssiDesc);
}

int32_t ImposeNetApData::LoadNetConfigFromRegistry(int32_t slotIndex, NetCtlNetConfig *outCfg)
{
	const char *path = s_netConfigPaths[slotIndex];
	int32_t ret;

	ret = ImposeNetRegGetInt(path, "/COMMON/mtu", (int32_t *)&outCfg->mtu);
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetInt(path, "/IP/ip_config", (int32_t *)&outCfg->ipConfig);
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/dhcp_hostname", outCfg->dhcpHostname,
				 sizeof(outCfg->dhcpHostname));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/auth_name", outCfg->pppoeAuthName,
				 sizeof(outCfg->pppoeAuthName));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/auth_key", outCfg->pppoeAuthKey,
				 sizeof(outCfg->pppoeAuthKey));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/ip_address", outCfg->ipAddress,
				 sizeof(outCfg->ipAddress));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/netmask", outCfg->netmask, sizeof(outCfg->netmask));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/default_route", outCfg->defaultRoute,
				 sizeof(outCfg->defaultRoute));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetInt(path, "/IP/dns_flag", (int32_t *)&outCfg->dnsFlag);
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/primary_dns", outCfg->primary_dns,
				 sizeof(outCfg->primary_dns));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/IP/secondary_dns", outCfg->secondary_dns,
				 sizeof(outCfg->secondary_dns));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetInt(path, "/APP/http_proxy_flag", (int32_t *)&outCfg->httpProxyFlag);
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetStr(path, "/APP/http_proxy_server", outCfg->httpProxyServer,
				 sizeof(outCfg->httpProxyServer));
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetInt(path, "/APP/http_proxy_port", (int32_t *)&outCfg->httpProxyPort);
	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetInt(path, "/COMMON/enable_auto_connect",
				 (int32_t *)&outCfg->enableAutoConnect);
	if (ret != 0)
		return ret;
	return 0;
}
