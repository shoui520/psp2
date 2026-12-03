/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * SceNetCtl / SceShell wireless scan, wired Ethernet, and connection driver.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <net.h>
#include <std/string.h>
#include <std/string>
#include <common/encoded_string.h>
#include <common/main_thread_call_list.h>
#include "impose_net_plugin.h"

using namespace paf;
using namespace paf::common;

ImposeNetNetwork::ImposeNetNetwork(ImposeNetApData *apData)
	: m_apData(apData), m_adhocCbId(-1), m_inetCbId(-1), m_hiddenScanCursor(0),
	  m_adhocDoneCb(NULL), m_connectCb(NULL), m_scanDoneCb(NULL), m_ethLinkCb(NULL),
	  m_adhocUserdata(NULL), m_connectUserdata(NULL), m_scanUserdata(NULL),
	  m_ethUserdata(NULL), m_scanPhase(0), m_pendingEvents(0), m_hiddenScanCount(0),
	  m_scanWasBusy(false), m_pollRegistered(false),
	  m_evPrevState(-1), m_evNewState(-1), m_evCode(-1), m_evError(0), m_evReserved(-1),
	  m_isConnectingWifi(false), m_isConnectingEth(false)
{
}

ImposeNetNetwork::~ImposeNetNetwork()
{
}

void ImposeNetNetwork::StartPolling(void)
{
	if (!m_pollRegistered) {
		MainThreadCallList::Register(OnPollTick, this);
		m_pollRegistered = true;
	}
}

int32_t ImposeNetNetwork::RegisterCallbacks(void)
{
	int32_t ret = ImposeNetSysRegisterInetCallback(OnInetCallback, this, &m_inetCbId);

	if (ret == 0) {
		ret = ImposeNetSysRegisterAdhocCallback(OnAdhocCallback, this, &m_adhocCbId);
		if (ret == 0 && !m_pollRegistered) {
			MainThreadCallList::Register(OnPollTick, this);
			m_pollRegistered = true;
		}
	}
	return ret;
}

void ImposeNetNetwork::StopEthLinkWatch(void)
{
	if (m_ethLinkCb != NULL)
		MainThreadCallList::Unregister(OnEthWatchTick, this);
}

void ImposeNetNetwork::StopPolling(void)
{
	if (m_pollRegistered) {
		MainThreadCallList::Unregister(OnPollTick, this);
		m_pollRegistered = false;
	}
}

void ImposeNetNetwork::UnregisterAll(void)
{
	if (m_pollRegistered) {
		MainThreadCallList::Unregister(OnPollTick, this);
		m_pollRegistered = false;
	}
	if (m_adhocCbId >= 0) {
		ImposeNetSysUnregisterAdhocCallback(m_adhocCbId);
		m_adhocCbId = -1;
	}
	if (m_inetCbId >= 0) {
		ImposeNetSysUnregisterInetCallback(m_inetCbId);
		m_inetCbId = -1;
	}
	if (m_ethLinkCb != NULL)
		MainThreadCallList::Unregister(OnEthWatchTick, this);
}

int32_t ImposeNetNetwork::GetMode(void)
{
	int32_t mode = 0;
	int32_t ret = ImposeNetSysGetMode(&mode);

	return (ret == 0) ? mode : ret;
}

int32_t ImposeNetNetwork::SetWifiEnabled(int32_t enable)
{
	return ImposeNetSysSetWifiEnabled(enable);
}

int32_t ImposeNetNetwork::GetWifiEnabled(int32_t *outEnabled)
{
	return ImposeNetSysGetWifiEnabled(outEnabled);
}

int32_t ImposeNetNetwork::DisconnectAdhoc(ImposeNetAdhocDoneCb cb, void *userdata)
{
	if (cb == NULL)
		return IMPOSE_NET_ERR_INTERNAL;

	m_adhocDoneCb = cb;
	m_adhocUserdata = userdata;
	return ImposeNetSysDisconnectAdhoc();
}

int32_t ImposeNetNetwork::ConnectEthernet(void)
{
	NetCtlNetConfig cfg;

	sce_paf_memset(&cfg, 0, sizeof(cfg));
	cfg.device = 1;

	int32_t ret = ImposeNetRegGetInt("/CONFIG/NET/ETH", "/COMMON/mtu", (int32_t *)&cfg.mtu);

	if (ret != 0)
		return ret;
	ret = ImposeNetRegGetInt("/CONFIG/NET/ETH", "/IP/ip_config", (int32_t *)&cfg.ipConfig);
	if (ret != 0)
		return ret;

	if (cfg.ipConfig == 0) {
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/dhcp_hostname",
					 cfg.dhcpHostname, sizeof(cfg.dhcpHostname));
		if (ret != 0)
			return ret;
	} else if (cfg.ipConfig == 1) {
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/ip_address",
					 cfg.ipAddress, sizeof(cfg.ipAddress));
		if (ret != 0)
			return ret;
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/netmask",
					 cfg.netmask, sizeof(cfg.netmask));
		if (ret != 0)
			return ret;
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/default_route",
					 cfg.defaultRoute, sizeof(cfg.defaultRoute));
		if (ret != 0)
			return ret;
	} else if (cfg.ipConfig == 2) {
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/auth_name",
					 cfg.pppoeAuthName, sizeof(cfg.pppoeAuthName));
		if (ret != 0)
			return ret;
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/auth_key",
					 cfg.pppoeAuthKey, sizeof(cfg.pppoeAuthKey));
		if (ret != 0)
			return ret;
	}

	ret = ImposeNetRegGetInt("/CONFIG/NET/ETH", "/IP/dns_flag", (int32_t *)&cfg.dnsFlag);
	if (ret != 0)
		return ret;
	if (cfg.dnsFlag != 0 || cfg.ipConfig == 1) {
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/primary_dns",
					 cfg.primary_dns, sizeof(cfg.primary_dns));
		if (ret != 0)
			return ret;
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/IP/secondary_dns",
					 cfg.secondary_dns, sizeof(cfg.secondary_dns));
		if (ret != 0)
			return ret;
	}

	ret = ImposeNetRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_flag",
				 (int32_t *)&cfg.httpProxyFlag);
	if (ret != 0)
		return ret;
	if (cfg.httpProxyFlag != 0) {
		ret = ImposeNetRegGetStr("/CONFIG/NET/ETH", "/APP/http_proxy_server",
					 cfg.httpProxyServer, sizeof(cfg.httpProxyServer));
		if (ret != 0)
			return ret;
		ret = ImposeNetRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_port",
					 (int32_t *)&cfg.httpProxyPort);
		if (ret != 0)
			return ret;
	}
	return ImposeNetSysConnect(&cfg);
}

int32_t ImposeNetNetwork::ConnectSelected(ImposeNetConnectStateCb cb, void *userdata)
{
	int32_t ret = IMPOSE_NET_ERR_INTERNAL;

	if (cb != NULL) {
		m_connectCb = cb;
		m_connectUserdata = userdata;
		ret = 0;
	}
	if (ret != 0)
		return ret;

	if (m_isConnectingEth)
		return ConnectEthernet();

	ImposeNetApEntry *ap = m_apData->GetSelected();

	if (ap == NULL)
		return ret;

	NetCtlNetConfig cfg;

	sce_paf_memset(&cfg, 0, sizeof(cfg));
	wstring keyBuf;

	keyBuf.assign(NULL, 0);
	cfg.device = ap->device;
	cfg.confType = ap->confType;
	sce_paf_strncpy(cfg.cnfName, ap->ssid, sizeof(ap->ssid));
	sce_paf_strncpy(cfg.ssid, ap->ssid, sizeof(ap->ssid));
	cfg.wifiSecurity = ap->security;

	if (ap->isRegistered == 1) {
		sce_paf_strncpy(cfg.securityKey, ap->securityKey, sizeof(ap->securityKey));
		sce_paf_strncpy(cfg.cnfName, ap->confName, sizeof(ap->confName));
		ret = m_apData->LoadNetConfigFromRegistry((int32_t)(ap->configId - 1), &cfg);
	} else {
		cfg.ipConfig = 0;
		cfg.dnsFlag = 0;
		cfg.enableAutoConnect = 1;
		if (ap->security != 0) {
			wstring keyCopy = m_apData->m_enteredKey;

			keyBuf = keyCopy;
			EncodedString enc;

			ScePafMisc_7709D1B2(&enc, keyBuf, EncodedString::Encoding_Utf16);
			sce_paf_strncpy(cfg.securityKey, ScePafMisc_A7C6AF5C(&enc),
					sizeof(cfg.securityKey));
			ScePafMisc_B45A7521(&enc);
		}
	}
	if (ret == 0)
		ret = ImposeNetSysConnect(&cfg);
	return ret;
}

int32_t ImposeNetNetwork::ClearConnectCallback(void)
{
	m_connectUserdata = NULL;
	m_connectCb = NULL;
	return 0;
}

int32_t ImposeNetNetwork::DisconnectInet(void)
{
	return ImposeNetSysDisconnect();
}

int32_t ImposeNetNetwork::SetScanCallback(ImposeNetScanDoneCb cb, void *userdata)
{
	if (cb == NULL)
		return IMPOSE_NET_ERR_INTERNAL;

	m_scanDoneCb = cb;
	m_scanUserdata = userdata;
	return 0;
}

int32_t ImposeNetNetwork::StartNextScanStep(void)
{
	const char *hiddenSsids[16];
	int32_t nextPhase = 0;
	int32_t ret = 0;

	m_hiddenScanCount = 0;

	if (m_scanPhase == 0) {
		m_hiddenScanCursor = 0;
		nextPhase = 1;
	} else {
		uint32_t regCount = m_apData->m_registered.size();

		if (regCount == 0) {
			m_apData->SortScannedByRssi();
			m_scanDoneCb(0, m_scanUserdata);
			m_scanPhase = 0;
			return 0;
		}

		bool foundAny = false;

		switch (m_scanPhase) {
		case 1: {
			uint32_t i;

			for (i = 0; i < regCount; ++i) {
				ImposeNetApEntry *reg = m_apData->GetRegisteredAt(i);

				if (reg != NULL) {
					EncodedString enc;

					ScePafMisc_C11CB5E4(&enc, reg->ssid,
							    EncodedString::Encoding_Utf8);
					ImposeNetApEntry *scanned =
						m_apData->FindScannedBySsid(
							ScePafMisc_A7C6AF5C(&enc));
					ScePafMisc_B45A7521(&enc);

					if (scanned != NULL) {
						reg->isInRange = true;
						reg->rssiPercentage = scanned->rssiPercentage;
						m_apData->UpdateScanned(*reg);
						foundAny = true;
					} else if (reg->device == 0) {
						reg->isInRange = false;
						m_apData->UpdateRegistered(*reg);
						hiddenSsids[m_hiddenScanCount++] = reg->ssid;
					}
				}
				if (m_hiddenScanCount == NETCTL_MAX_SCAN_SSIDS)
					break;
			}
			if (m_hiddenScanCount != 0) {
				if (m_hiddenScanCount == NETCTL_MAX_SCAN_SSIDS &&
				    i + 1 < regCount)
					m_hiddenScanCursor = i + 1;
				else
					m_hiddenScanCursor = 0;
				nextPhase = 2;
				if (foundAny)
					m_apData->SortScannedByRssi();
			} else {
				m_hiddenScanCursor = 0;
				nextPhase = 0;
				m_apData->SortScannedByRssi();
				m_scanDoneCb(0, m_scanUserdata);
			}
			break;
		}

		case 2:
			if (m_hiddenScanCursor != 0) {
				while (m_hiddenScanCursor < regCount) {
					ImposeNetApEntry *reg =
						m_apData->GetRegisteredAt(m_hiddenScanCursor);

					if (reg != NULL) {
						EncodedString enc;

						ScePafMisc_C11CB5E4(&enc, reg->ssid,
								    EncodedString::Encoding_Utf8);
						ImposeNetApEntry *scanned =
							m_apData->FindScannedBySsid(
								ScePafMisc_A7C6AF5C(&enc));
						ScePafMisc_B45A7521(&enc);

						if (scanned != NULL) {
							reg->isInRange = true;
							reg->rssiPercentage =
								scanned->rssiPercentage;
							m_apData->UpdateScanned(*reg);
							foundAny = true;
						} else if (reg->device == 0) {
							reg->isInRange = false;
							m_apData->UpdateRegistered(*reg);
							hiddenSsids[m_hiddenScanCount++] =
								reg->ssid;
						}
					}
					if (m_hiddenScanCount == NETCTL_MAX_SCAN_SSIDS)
						break;
					++m_hiddenScanCursor;
				}
				if (m_hiddenScanCount != 0) {
					if (m_hiddenScanCount == NETCTL_MAX_SCAN_SSIDS &&
					    m_hiddenScanCursor + 1 < regCount) {
						++m_hiddenScanCursor;
						nextPhase = 2;
					} else {
						m_hiddenScanCursor = 0;
						nextPhase = 3;
					}
					if (foundAny)
						m_apData->SortScannedByRssi();
				} else {
					m_hiddenScanCursor = 0;
					nextPhase = 0;
					m_apData->SortScannedByRssi();
					m_scanDoneCb(0, m_scanUserdata);
				}
			} else {
				m_apData->SortScannedByRssi();
				m_scanDoneCb(0, m_scanUserdata);
			}
			break;

		case 3:
			nextPhase = 0;
			m_apData->SortScannedByRssi();
			m_scanDoneCb(0, m_scanUserdata);
			break;

		default:
			return 0;
		}

		if (nextPhase == 0) {
			m_scanPhase = 0;
			return 0;
		}
	}

	ret = ImposeNetSysStartScan(hiddenSsids, (uint32_t)m_hiddenScanCount);
	if (ret != 0) {
		if (ret != IMPOSE_NET_ERR_NETCTL_BUSY) {
			m_hiddenScanCursor = 0;
			m_scanPhase = 0;
			m_scanDoneCb(ret, m_scanUserdata);
			return ret;
		}
		ret = 0;
		m_scanWasBusy = true;
	}
	m_scanPhase = nextPhase;
	return ret;
}

void ImposeNetNetwork::ProcessScanResult(void)
{
	int32_t phase = m_scanPhase;

	if (m_scanWasBusy && phase != 1) {
		m_scanPhase = phase - 1;
		return;
	}

	SceNetEtherAddr bssidList[NETCTL_MAX_SCAN_SSIDS];
	int32_t count = 0;

	if (phase == 1) {
		count = ImposeNetSysGetScanBssidList(bssidList, NETCTL_MAX_SCAN_SSIDS);
		if (count == IMPOSE_NET_ERR_NETCTL_SCAN_IN_PROGRESS)
			return;
	} else if (phase == 2 || phase == 3) {
		count = (m_hiddenScanCount == 1)
				? 1
				: ImposeNetSysGetHiddenScanBssidList(bssidList,
								     NETCTL_MAX_SCAN_SSIDS);
	} else {
		if ((int32_t)m_hiddenScanCursor <= 0) {
			m_scanPhase = 0;
			m_scanDoneCb(0, m_scanUserdata);
		} else {
			StartNextScanStep();
		}
		return;
	}

	if (count <= 0) {
		if ((int32_t)m_hiddenScanCursor <= 0) {
			m_scanPhase = 0;
			m_scanDoneCb(0, m_scanUserdata);
		} else {
			StartNextScanStep();
		}
		return;
	}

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

	if (phase == 1)
		m_apData->m_scanned.clear();

	int32_t lastErr = 0;
	uint8_t ieBuf[2048];
	SceSize ieSize;
	NetCtlScanInfo info;
	char macStr[20];

	for (uint32_t i = 0; i < (uint32_t)count; ++i) {
		sce_paf_memset(&info, 0, sizeof(info));
		if (m_hiddenScanCount == 1)
			lastErr = ImposeNetSysGetSingleSsidScanInfo(&info, NULL, NULL);
		else if (phase == 1)
			lastErr = ImposeNetSysGetScanInfoByBssid(&bssidList[i], &info,
								 ieBuf, &ieSize);
		else
			lastErr = ImposeNetSysGetHiddenScanInfoByBssid(&bssidList[i], &info,
								       ieBuf, &ieSize);
		if (lastErr != 0)
			continue;

		if (phase == 1) {
			if (m_scanWasBusy) {
				m_scanWasBusy = false;
				uint32_t scanSec = (uint32_t)(info.systemTime / 1000000ULL);

				if (ImposeNetUtilGetProcessTimeSec() - scanSec > 3) {
					m_scanPhase = 0;
					break;
				}
			}

			EncodedString enc;

			ScePafMisc_C11CB5E4(&enc, info.ssid, EncodedString::Encoding_Utf8);
			ImposeNetApEntry *existing =
				m_apData->FindScannedBySsid(ScePafMisc_A7C6AF5C(&enc));
			ScePafMisc_B45A7521(&enc);

			bool isUpdate = false;

			if (existing != NULL) {
				if (existing->rssiPercentage >= info.rssiPercentage)
					continue;
				isUpdate = true;
			}

			sce_paf_memset(&entry, 0, sizeof(entry));
			entry.rssiPercentage = info.rssiPercentage;
			sce_paf_memcpy(entry.ssid, info.ssid, info.ssidLen);

			uint32_t sec = 0;

			switch (info.security) {
			case 0:
			case 7:
				sec = 0;
				break;
			case 1:
				sec = 1;
				break;
			case 3:
			case 4:
			case 5:
			case 6:
				sec = 2;
				break;
			default:
				break;
			}
			entry.security = sec;

			bool nonEmptySsid = false;

			ScePafMisc_C11CB5E4(&enc, info.ssid, EncodedString::Encoding_Utf8);
			if (sce_paf_strlen(ScePafMisc_A7C6AF5C(&enc)) != 0)
				nonEmptySsid = true;
			ScePafMisc_B45A7521(&enc);

			if (nonEmptySsid) {
				EncodedString enc2;

				ScePafMisc_C11CB5E4(&enc2, info.ssid, EncodedString::Encoding_Utf8);
				if (m_apData->FindRegisteredBySsid(ScePafMisc_A7C6AF5C(&enc2)) !=
				    NULL)
					entry.isRegistered = 1;
				ScePafMisc_B45A7521(&enc2);
			}

			if (m_apData->IsRegionJapan() &&
			    sce_paf_strcmp(info.ssid, IMPOSE_NET_PS_SPOT_SSID) == 0) {
				entry.confType = 1;
				entry.security = 2;
				EncodedString keyEnc;

				ScePafMisc_C11CB5E4(&keyEnc, IMPOSE_NET_PS_SPOT_WPA_KEY,
						    EncodedString::Encoding_Utf8);
				m_apData->m_enteredKey = wstring(ScePafMisc_53948F03(&keyEnc));
				ScePafMisc_B45A7521(&keyEnc);
			}

			if (isUpdate)
				m_apData->UpdateScanned(entry);
			else
				m_apData->AddScanned(entry);

			sceNetEtherNtostr(&info.bssid, macStr, 18);
		} else {
			if (m_scanWasBusy) {
				m_scanWasBusy = false;
				m_scanPhase = phase - 1;
				break;
			}

			EncodedString enc;

			ScePafMisc_C11CB5E4(&enc, info.ssid, EncodedString::Encoding_Utf8);
			ImposeNetApEntry *reg =
				m_apData->FindRegisteredBySsid(ScePafMisc_A7C6AF5C(&enc));
			ScePafMisc_B45A7521(&enc);

			if (reg != NULL) {
				if (reg->rssiPercentage < info.rssiPercentage) {
					reg->rssiPercentage = info.rssiPercentage;
					m_apData->AddScanned(*reg);
				}
			} else {
				sce_paf_memset(&entry, 0, sizeof(entry));
				entry.rssiPercentage = info.rssiPercentage;
				sce_paf_memcpy(entry.ssid, info.ssid, info.ssidLen);

				uint32_t sec = 0;

				if (info.security == 1)
					sec = 1;
				else if (info.security == 2)
					sec = 2;
				entry.security = sec;

				if (m_apData->IsRegionJapan() &&
				    sce_paf_strcmp(info.ssid, IMPOSE_NET_PS_SPOT_SSID) == 0) {
					entry.confType = 1;
					entry.security = 2;
					EncodedString keyEnc;

					ScePafMisc_C11CB5E4(&keyEnc, IMPOSE_NET_PS_SPOT_WPA_KEY,
							    EncodedString::Encoding_Utf8);
					m_apData->m_enteredKey =
						wstring(ScePafMisc_53948F03(&keyEnc));
					ScePafMisc_B45A7521(&keyEnc);
				}
				m_apData->AddScanned(entry);
			}
			sceNetEtherNtostr(&info.bssid, macStr, 18);
		}
	}

	if (lastErr != 0) {
		m_scanPhase = 0;
		m_scanDoneCb(lastErr, m_scanUserdata);
		return;
	}
	StartNextScanStep();
}

int32_t ImposeNetNetwork::CheckEthLink(bool *outLinked)
{
	int32_t status = 0;
	int32_t ret = ImposeNetSysGetEthLinkStatus(1, &status);

	*outLinked = (ret >= 0 && (status & 1) != 0);
	return ret;
}

int32_t ImposeNetNetwork::StartEthLinkWatch(ImposeNetEthLinkCb cb, void *userdata)
{
	if (cb == NULL)
		return -1;

	m_ethLinkCb = cb;
	if (userdata != NULL)
		m_ethUserdata = userdata;
	MainThreadCallList::Register(OnEthWatchTick, this);
	return 0;
}

void ImposeNetNetwork::OnEthWatchTick(void *userdata)
{
	ImposeNetNetwork *self = static_cast<ImposeNetNetwork *>(userdata);
	int32_t status = 0;
	int32_t ret = ImposeNetSysGetEthLinkStatus(1, &status);
	bool linked = (ret >= 0 && (status & 1) != 0);

	if (ret < 0) {
		if (self->m_ethLinkCb != NULL) {
			MainThreadCallList::Unregister(OnEthWatchTick, self);
			if (self->m_ethLinkCb != NULL) {
				self->m_ethLinkCb(ret, self->m_ethUserdata);
				self->m_ethLinkCb = NULL;
			}
		}
	} else if (linked && self->m_ethLinkCb != NULL) {
		MainThreadCallList::Unregister(OnEthWatchTick, self);
		if (self->m_ethLinkCb != NULL) {
			self->m_ethLinkCb(0, self->m_ethUserdata);
			self->m_ethLinkCb = NULL;
		}
	}
}

void ImposeNetNetwork::OnAdhocCallback(int32_t prevState, int32_t newState, int32_t eventCode,
				       int32_t errorCode, int32_t reserved, void *userdata)
{
	(void)prevState;
	(void)errorCode;
	(void)reserved;
	ImposeNetNetwork *self = static_cast<ImposeNetNetwork *>(userdata);

	if (self != NULL && eventCode == 7 && newState == 0)
		self->m_pendingEvents |= 0x10U;
}

bool ImposeNetNetwork::IsScanning(void)
{
	return (m_scanPhase == 1 || m_scanPhase == 2 || m_scanPhase == 3);
}

void ImposeNetNetwork::OnInetEvent(int32_t prevState, int32_t newState, int32_t eventCode,
				   int32_t errorCode, int32_t reserved)
{
	if (eventCode == 0) {
		if (m_scanPhase == 1 || m_scanPhase == 2 || m_scanPhase == 3)
			m_pendingEvents |= 0x01U;
	} else if ((m_isConnectingWifi || m_isConnectingEth) &&
		   (errorCode < 0 || (newState == 4 && eventCode == 6) || newState == 0)) {
		m_evPrevState = prevState;
		m_evNewState = newState;
		m_evCode = eventCode;
		m_evError = errorCode;
		m_evReserved = reserved;
		m_pendingEvents |= 0x100U;
	}
}

void ImposeNetNetwork::OnInetCallback(int32_t prevState, int32_t newState, int32_t eventCode,
				      int32_t errorCode, int32_t reserved, void *userdata)
{
	ImposeNetNetwork *self = static_cast<ImposeNetNetwork *>(userdata);

	if (self != NULL)
		self->OnInetEvent(prevState, newState, eventCode, errorCode, reserved);
}

void ImposeNetNetwork::OnPollTick(void *userdata)
{
	ImposeNetNetwork *self = static_cast<ImposeNetNetwork *>(userdata);

	if (self == NULL)
		return;

	if ((self->m_pendingEvents & 0x01U) != 0) {
		self->m_pendingEvents ^= 0x01U;
		self->ProcessScanResult();
	} else if ((self->m_pendingEvents & 0x10U) != 0) {
		self->m_pendingEvents ^= 0x10U;
		if (self->m_adhocDoneCb != NULL)
			self->m_adhocDoneCb(self->m_adhocUserdata);
	} else if ((self->m_pendingEvents & 0x100U) != 0) {
		self->m_pendingEvents ^= 0x100U;
		if (self->m_connectCb != NULL) {
			self->m_connectCb(self->m_evPrevState, self->m_evNewState,
					  self->m_evCode, self->m_evError,
					  self->m_evReserved, self->m_connectUserdata);
		}
		self->m_evPrevState = -1;
		self->m_evNewState = -1;
		self->m_evCode = -1;
		self->m_evError = 0;
		self->m_evReserved = -1;
	}
}
