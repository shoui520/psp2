/*
 * wps_wlan.c - WPS WLAN/NetCtl interface, AP scan list, and IE parser
 * (0x811934bc..0x811944a0).
 */

#include "wps_internal.h"

#include <stdarg.h>
#include <kernel.h>
#include <libnetctl/netctl_inet_ext.h>
#include <net.h>

extern int sceNetCtlCheckCallback(void);
extern int SceNetInternal_235DE96C(int type, void *buf, int count);
extern int SceNetCtl_6A56FC3A(int a, int b, const void *param);
extern int SceNetCtl_A840C74C(void *bssidList, int maxCount);
extern int SceNetCtl_1A254169(const void *bssid, void *bssInfo, void *ieBuf, SceUInt32 *ioIeLen);

static SceInt32 s_wpsNetCtlState = 0;
static SceUInt32 s_wpsProbeIeLen = 0;
static SceUInt32 s_wpsAssocIeLen = 0;
static SceUInt8 s_wpsAssocIeBuf[0x400];
static SceUInt8 s_wpsProbeIeBuf[0x400];
static SceInt32 s_wpsLastNetErr = 0;

static SceInt32 wpsVitaWlanInit(WpsWlanIf *iface);
static SceInt32 wpsVitaWlanTerm(WpsWlanIf *iface);
static SceInt32 wpsVitaWlanConnect(WpsWlanIf *iface, const WpsApInfo *ap);
static SceInt32 wpsVitaWlanDisconnect(WpsWlanIf *iface);
static SceInt32 wpsVitaWlanOpenEapol(WpsWlanIf *iface);
static SceInt32 wpsVitaWlanSendEapol(WpsWlanIf *iface, const SceUInt8 *dstMac, SceUInt8 *frame, SceUInt32 len);
static SceInt32 wpsVitaWlanRecvEapol(WpsWlanIf *iface, void *buf, SceUInt32 len);
static SceInt32 wpsVitaWlanStartScan(WpsWlanIf *iface);
static SceInt32 wpsVitaWlanGetScanResults(WpsWlanIf *iface, WpsApList *list);
static SceInt32 wpsVitaWlanSetIe(WpsWlanIf *iface, SceUInt32 ieType, const void *data, SceSize len);
static SceInt32 wpsVitaWlanClearIe(WpsWlanIf *iface, SceUInt32 ieType);
static SceInt32 wpsVitaWlanWaitEvents(WpsWlanIf *iface, SceUInt32 *eventMask, SceInt32 *timeoutUsec);
static void *wpsVitaNetCtlCb(int eventType, void *arg);
static SceInt32 wpsVitaWlanScoreAp(WpsWlanIf *iface, WpsApInfo *ap);

WpsWlanIf *wpsWlanCreate(const char *ifName)
{
	WpsWlanIf *iface;
	(void)ifName;

	iface = (WpsWlanIf *)wpsOsMalloc(sizeof(WpsWlanIf));
	if (iface == NULL)
		return NULL;
	sceClibMemset(iface, 0, sizeof(WpsWlanIf));
	wpsVitaWlanSetup(iface);
	if (iface->init != NULL && iface->init(iface) != 0) {
		wpsOsFree(iface);
		return NULL;
	}
	return iface;
}

SceInt32 wpsWlanDestroy(WpsWlanIf *iface)
{
	if (iface->term != NULL)
		iface->term(iface);
	wpsOsFree(iface);
	return 0;
}

SceInt32 wpsWlanWaitEvents(WpsWlanIf *iface, SceUInt32 *eventMask, SceInt32 *timeoutUsec)
{
	if (iface->waitEvents != NULL)
		return iface->waitEvents(iface, eventMask, timeoutUsec);
	return 1;
}

SceInt32 wpsWlanConnect(WpsWlanIf *iface, const WpsApInfo *ap, SceUInt32 flags)
{
	if (iface->connect == NULL)
		return 1;
	if (iface->connect(iface, ap) != 0)
		return 1;
	if ((flags & 1u) != 0)
		return 0;
	if (iface->waitEvents != NULL) {
		SceUInt32 mask = 0x100u;
		return iface->waitEvents(iface, &mask, NULL);
	}
	return 1;
}

SceInt32 wpsWlanDisconnect(WpsWlanIf *iface, const WpsApInfo *ap, SceUInt32 flags)
{
	(void)ap;
	if (iface->disconnect == NULL)
		return 1;
	if (iface->disconnect(iface) != 0)
		return 1;
	if ((flags & 1u) != 0)
		return 0;
	if (iface->waitEvents != NULL) {
		SceUInt32 mask = 0x200u;
		return iface->waitEvents(iface, &mask, NULL);
	}
	return 1;
}

SceInt32 wpsWlanOpenEapol(WpsWlanIf *iface)
{
	if (iface->openEapol != NULL)
		return iface->openEapol(iface);
	return 1;
}

SceInt32 wpsWlanSendEapol(WpsWlanIf *iface, const SceUInt8 *dstMac, SceUInt8 *frame, SceUInt32 len)
{
	if (iface->sendEapol != NULL)
		return iface->sendEapol(iface, dstMac, frame, len);
	return 0;
}

SceInt32 wpsWlanRecvEapol(WpsWlanIf *iface, void *buf, SceUInt32 len)
{
	if (iface->recvEapol != NULL)
		return iface->recvEapol(iface, buf, len);
	return 0;
}

SceInt32 wpsWlanStartScan(WpsWlanIf *iface, SceUInt32 flags)
{
	if (iface->startScan == NULL)
		return 1;
	if (iface->startScan(iface) != 0)
		return 1;
	if ((flags & 1u) != 0)
		return 0;
	if (iface->waitEvents != NULL) {
		SceUInt32 mask = 0x80u;
		return iface->waitEvents(iface, &mask, NULL);
	}
	return 1;
}

SceInt32 wpsWlanGetScanResults(WpsWlanIf *iface, WpsApList *list, SceUInt32 *outCount)
{
	if (iface->getScanResults == NULL)
		return 1;
	if (iface->getScanResults(iface, list) != 0)
		return 1;

	if (iface->hasDisableSort != 0 && iface->disableSort == 0) {
		WpsApInfo *head = list->head;
		while (head != NULL) {
			WpsApInfo *cur = head;
			WpsApInfo *next = cur;
			while (next != NULL && next->score <= cur->score) {
				cur = next;
				next = next->next;
			}
			if (next == NULL)
				break;
			if (head == cur) {
				head = head->next;
				list->head = head;
				if (head == NULL)
					list->tail = &list->head;
			} else {
				WpsApInfo *prev = head;
				WpsApInfo *p = head->next;
				while (p != cur) {
					prev = p;
					p = p->next;
				}
				prev->next = p->next;
				if (p->next == NULL)
					list->tail = &prev->next;
			}
			cur->next = next->next;
			if (next->next == NULL)
				list->tail = &cur->next;
			next->next = cur;
		}
	}

	*outCount = list->count;
	return 0;
}

SceInt32 wpsWlanSetIe(WpsWlanIf *iface, SceUInt32 ieType, const void *data, SceSize len)
{
	if (iface->setIe == NULL)
		return 1;
	return iface->setIe(iface, ieType, data, len) != 0 ? 1 : 0;
}

SceInt32 wpsWlanSetConfig(WpsWlanIf *iface, SceUInt32 opt, ...)
{
	va_list ap;
	SceInt32 err = 0;

	va_start(ap, opt);
	while (opt != 0) {
		if (opt == 100) {
			iface->minRssi = va_arg(ap, SceInt32);
			iface->hasMinRssi = 1;
		} else if (opt == 101) {
			iface->disableSort = va_arg(ap, SceUInt32);
			iface->hasDisableSort = 1;
		} else if (opt == 102) {
			iface->prefer5Ghz = va_arg(ap, SceUInt32);
			iface->hasPrefer5Ghz = 1;
		} else {
			err = 1;
		}
		opt = va_arg(ap, SceUInt32);
	}
	va_end(ap);

	if (err == 0 && iface->applyConfig != NULL)
		return iface->applyConfig(iface);
	return err;
}

WpsApList *wpsApListCreate(SceUInt32 maxCount)
{
	WpsApList *list = (WpsApList *)wpsOsMalloc(sizeof(WpsApList));
	if (list == NULL)
		return NULL;
	sceClibMemset(list, 0, sizeof(WpsApList));
	list->maxCount = maxCount;
	list->count = 0;
	list->head = NULL;
	list->tail = &list->head;
	return list;
}

SceInt32 wpsApListDestroy(WpsApList *list)
{
	WpsApInfo *ap = list->head;
	while (ap != NULL) {
		if (ap->extra != NULL) {
			void **extraFields = (void **)ap->extra;
			if (extraFields[8] != NULL)
				wpsOsFree(extraFields[8]);
			wpsOsFree(ap->extra);
		}
		if (ap->ieData != NULL)
			wpsOsFree(ap->ieData);
		if (ap->wpsIe != NULL)
			wpsTlvNodeFree(ap->wpsIe);
		if (ap->wpsVersion != NULL)
			wpsTlvNodeFree(ap->wpsVersion);
		if (ap->selectedRegistrar != NULL)
			wpsTlvNodeFree(ap->selectedRegistrar);
		if (ap->devPasswordId != NULL)
			wpsTlvNodeFree(ap->devPasswordId);
		if (ap->configMethods != NULL)
			wpsTlvNodeFree(ap->configMethods);
		if (ap->uuidE != NULL)
			wpsTlvNodeFree(ap->uuidE);
		if (ap->version2 != NULL)
			wpsTlvNodeFree(ap->version2);
		ap = ap->next;
	}

	while (list->head != NULL) {
		WpsApInfo *node = list->head;
		list->head = node->next;
		if (list->head == NULL)
			list->tail = &list->head;
		wpsOsFree(node);
	}

	wpsOsFree(list);
	return 0;
}

SceInt32 wpsParseRsnWpaIe(const SceUInt8 *data, SceInt32 len, SceUInt32 ieTag, WpsRsnInfo *outInfo)
{
	SceUInt32 ver;
	SceInt32 rem = len;
	const SceUInt8 *p = data;
	SceUInt16 cnt;
	SceInt32 i;

	if (rem < 4)
		return 1;

	if (ieTag == 0xDDu) {
		if (wpsMatchVendorOui(p) != 0)
			return 1;
		ver = 2;
		p += 4;
		rem -= 4;
	} else if (ieTag == 0x30u) {
		ver = 1;
	} else {
		return 1;
	}

	outInfo->version = ver;
	outInfo->present = 1;

	if (((SceUInt16)p[0] | ((SceUInt16)p[1] << 8)) != 1)
		return 1;
	if (rem - 2 < 4)
		return 1;

	if (ver == 1)
		outInfo->pairwiseCipher |= (SceUInt16)wpsMatchRsnCipher(p + 2);
	else
		outInfo->pairwiseCipher |= (SceUInt16)wpsMatchWpaCipher(p + 2);

	if (rem - 6 < 2)
		return 1;

	cnt = (SceUInt16)((SceUInt16)p[6] | ((SceUInt16)p[7] << 8));
	p += 8;
	rem -= 8;
	for (i = 0; i < (SceInt32)cnt; i++) {
		SceInt32 cipher;
		if (rem < 4)
			return 1;
		cipher = (outInfo->version == 1) ? wpsMatchRsnCipher(p) : wpsMatchWpaCipher(p);
		if (cipher != 0)
			outInfo->pairwiseCipher |= (SceUInt16)cipher;
		else
			outInfo->pairwiseCipher |= outInfo->groupCipher;
		p += 4;
		rem -= 4;
	}

	if (rem < 2)
		return 1;

	cnt = (SceUInt16)((SceUInt16)p[0] | ((SceUInt16)p[1] << 8));
	p += 2;
	rem -= 2;
	for (i = 0; i < (SceInt32)cnt; i++) {
		if (rem < 4)
			return 1;
		if (outInfo->version == 1)
			outInfo->akmSuite |= (SceUInt16)wpsMatchRsnAkm(p);
		else
			outInfo->akmSuite |= (SceUInt16)wpsMatchWpaAkm(p);
		p += 4;
		rem -= 4;
	}

	return 0;
}

SceInt32 wpsApListAddOrUpdate(WpsWlanIf *iface, WpsApList *list, WpsApInfo *apInfo)
{
	WpsApInfo *node = NULL;
	SceInt32 isNew = 0;

	if (iface->hasMinRssi != 0 && apInfo->rssi < iface->minRssi)
		return 0;

	for (WpsApInfo *cur = list->head; cur != NULL; cur = cur->next) {
		if (sceClibMemcmp(cur->bssid, apInfo->bssid, 6) == 0 &&
		    cur->ssidLen == apInfo->ssidLen &&
		    sceClibMemcmp(cur->ssid, apInfo->ssid, apInfo->ssidLen) == 0) {
			node = cur;
			break;
		}
	}

	if (node == NULL) {
		node = (WpsApInfo *)wpsOsMalloc(sizeof(WpsApInfo));
		if (node == NULL)
			return 1;
		sceClibMemset(node, 0, sizeof(WpsApInfo));
		isNew = 1;
	}

	if (iface->scoreAp != NULL && iface->scoreAp(iface, apInfo) != 0) {
		if (isNew != 0)
			wpsOsFree(node);
		return 1;
	}

	sceClibMemcpy_safe(node->bssid, apInfo->bssid, 6);
	sceClibMemcpy_safe(node->ssid, apInfo->ssid, apInfo->ssidLen);
	node->ssidLen = apInfo->ssidLen;

	if (apInfo->ieData != NULL && apInfo->ieLen <= 0x800u) {
		WpsTlvBuf ieBuf;
		WpsTlvBuf wpsBuf;
		WpsTlvBuf extBuf;
		WpsTlvNode *ieNode;

		if (node->ieData != NULL)
			wpsOsFree(node->ieData);
		node->ieData = (SceUInt8 *)wpsOsMalloc(apInfo->ieLen);
		if (node->ieData == NULL) {
			if (isNew != 0)
				wpsOsFree(node);
			return 1;
		}
		sceClibMemcpy_safe(node->ieData, apInfo->ieData, apInfo->ieLen);
		node->ieLen = apInfo->ieLen;

		wpsTlvBufInitRead(&ieBuf, g_wpsIe80211Desc, node->ieData, node->ieLen);
		while ((ieNode = wpsTlvBufReadNext(&ieBuf)) != NULL) {
			if (ieNode->tag == 0xDDu) {
				if (wpsMatchVendorOui(ieNode->val.ptr) == 2) {
					WpsTlvNode *attr;
					if (node->wpsIe != NULL)
						wpsTlvNodeFree(node->wpsIe);
					node->wpsIe = ieNode;
					wpsTlvBufInitRead(&wpsBuf, g_wpsAttrDesc, ieNode->val.ptr + 4, ieNode->length - 4);
					while ((attr = wpsTlvBufReadNext(&wpsBuf)) != NULL) {
						switch (attr->tag) {
						case 0x104Au:
							if (node->wpsVersion != NULL)
								wpsTlvNodeFree(node->wpsVersion);
							node->wpsVersion = attr;
							break;
						case 0x1041u:
							if (node->selectedRegistrar != NULL)
								wpsTlvNodeFree(node->selectedRegistrar);
							node->selectedRegistrar = attr;
							break;
						case 0x1012u:
							if (node->devPasswordId != NULL)
								wpsTlvNodeFree(node->devPasswordId);
							node->devPasswordId = attr;
							break;
						case 0x1047u:
							if (node->uuidE != NULL)
								wpsTlvNodeFree(node->uuidE);
							node->uuidE = attr;
							break;
						case 0x1008u:
							if (node->configMethods != NULL)
								wpsTlvNodeFree(node->configMethods);
							node->configMethods = attr;
							break;
						case 0x1049u:
							if (wpsMatchWfaOui(attr->val.ptr) == 0) {
								WpsTlvNode *sub;
								wpsTlvBufInitRead(&extBuf, g_wpsWfaExtDesc, attr->val.ptr + 3, attr->length - 3);
								while ((sub = wpsTlvBufReadNext(&extBuf)) != NULL) {
									if (sub->tag == 0) {
										if (node->version2 != NULL)
											wpsTlvNodeFree(node->version2);
										node->version2 = sub;
									} else if (sub->tag == 1) {
										if (node->authorizedMacs != NULL)
											wpsTlvNodeFree(node->authorizedMacs);
										node->authorizedMacs = sub;
									} else {
										wpsTlvNodeFree(sub);
									}
								}
							}
							wpsTlvNodeFree(attr);
							break;
						default:
							wpsTlvNodeFree(attr);
							break;
						}
					}
				} else if (wpsMatchVendorOui(ieNode->val.ptr) == 0) {
					wpsParseRsnWpaIe(ieNode->val.ptr, (SceInt32)ieNode->length, ieNode->tag, &node->wpaInfo);
					wpsTlvNodeFree(ieNode);
				} else {
					wpsTlvNodeFree(ieNode);
				}
			} else if (ieNode->tag == 0x30u) {
				wpsParseRsnWpaIe(ieNode->val.ptr, (SceInt32)ieNode->length, 0x30u, &node->rsnInfo);
				wpsTlvNodeFree(ieNode);
			} else {
				wpsTlvNodeFree(ieNode);
			}
		}
	}

	node->capability = apInfo->capability;
	node->rssi = apInfo->rssi;
	node->channel = apInfo->channel;
	node->score = apInfo->score;

	if (isNew != 0) {
		if (list->count < list->maxCount) {
			node->next = NULL;
			*list->tail = node;
			list->tail = &node->next;
			list->count++;
		} else {
			wpsOsFree(node);
		}
	}

	return 0;
}

WpsApInfo *wpsApListFindBySsid(WpsApList *list, const void *ssid, SceSize ssidLen)
{
	for (WpsApInfo *ap = list->head; ap != NULL; ap = ap->next) {
		if (ap->ssidLen == ssidLen && sceClibMemcmp(ap->ssid, ssid, ssidLen) == 0)
			return ap;
	}
	return NULL;
}

SceInt32 wpsVitaWlanSetup(WpsWlanIf *iface)
{
	iface->term = wpsVitaWlanTerm;
	iface->connect = wpsVitaWlanConnect;
	iface->disconnect = wpsVitaWlanDisconnect;
	iface->openEapol = wpsVitaWlanOpenEapol;
	iface->sendEapol = wpsVitaWlanSendEapol;
	iface->recvEapol = wpsVitaWlanRecvEapol;
	iface->startScan = wpsVitaWlanStartScan;
	iface->getScanResults = wpsVitaWlanGetScanResults;
	iface->setIe = wpsVitaWlanSetIe;
	iface->clearIe = wpsVitaWlanClearIe;
	iface->waitEvents = wpsVitaWlanWaitEvents;
	iface->scoreAp = wpsVitaWlanScoreAp;
	iface->init = wpsVitaWlanInit;
	iface->applyConfig = NULL;
	iface->priv = NULL;
	s_wpsAssocIeLen = 0;
	s_wpsProbeIeLen = 0;
	return 0;
}

typedef struct WpsNetIfInfo {
	SceUInt8 header[0x50];
	SceUInt8 macAddr[6];
	SceUInt8 tail[0x140 - 0x56];
} WpsNetIfInfo;

static SceInt32 wpsVitaWlanInit(WpsWlanIf *iface)
{
	WpsNetIfInfo ifInfo;
	WpsWlanPrivate *priv = (WpsWlanPrivate *)wpsOsMalloc(sizeof(WpsWlanPrivate));
	if (priv == NULL)
		return 1;

	sceClibMemset(priv, 0, sizeof(WpsWlanPrivate));
	priv->netCtlCid = -1;
	SceNetCtl_AB1462C5(2);
	SceNetCtl_AB1462C5(3);
	SceNetCtl_AB1462C5(4);

	if (SceNetCtl_AC326DB7(wpsVitaNetCtlCb, NULL, &priv->netCtlCid) < 0) {
		if (priv->netCtlCid >= 0)
			SceNetCtl_229EAA64(priv->netCtlCid);
		wpsOsFree(priv);
		return 1;
	}

	iface->ifName = "Vita wlan";
	priv->eapolSock = -1;

	if (SceNetInternal_235DE96C(4, &ifInfo, 1) <= 0) {
		if (priv->netCtlCid >= 0)
			SceNetCtl_229EAA64(priv->netCtlCid);
		wpsOsFree(priv);
		return 1;
	}

	sceClibMemcpy_safe(iface->macAddr, ifInfo.macAddr, 6);
	priv->pendingEvents &= ~0x3C0u;
	iface->priv = priv;
	return 0;
}

static SceInt32 wpsVitaWlanTerm(WpsWlanIf *iface)
{
	WpsWlanPrivate *priv = iface->priv;
	if (priv != NULL) {
		if (priv->netCtlCid >= 0)
			SceNetCtl_229EAA64(priv->netCtlCid);
		wpsOsFree(priv);
		iface->priv = NULL;
	}
	return 0;
}

typedef struct WpsNetCtlTempConfig {
	char cnfName[64];
	SceUInt32 device;
	SceUInt32 mtu;
	char ssid[33];
	SceUInt8 channel;
	SceUInt8 alignChannel[2];
	SceUInt32 wifiSecurity;
	char securityKey[65];
	SceUInt8 alignKey[3];
	SceUInt32 ipConfig;
	char dhcpHostname[256];
	char pppoeAuthName[128];
	char pppoeAuthKey[128];
	char ipAddress[16];
	char netmask[16];
	char defaultRoute[16];
	SceUInt32 dnsFlag;
	char primaryDns[16];
	char secondaryDns[16];
	SceUInt32 httpProxyFlag;
	char httpProxyServer[256];
	SceUInt32 httpProxyPort;
	SceUInt32 enableAutoConnect;
	SceUInt32 reservedMiddle[98];
	SceUInt32 configId;
	SceUInt32 confSerialNo;
	SceUInt32 reservedMeta[8];
	const void *probeIe;
	SceUInt32 probeIeLen;
	const void *assocIe;
	SceUInt32 assocIeLen;
	SceUInt32 confType;
	SceUInt32 reservedTail[11];
} WpsNetCtlTempConfig; /* 0x608 bytes */

static SceInt32 wpsVitaWlanConnect(WpsWlanIf *iface, const WpsApInfo *ap)
{
	WpsNetCtlTempConfig cfg;
	WpsWlanPrivate *priv = iface->priv;

	if (ap->ssidLen >= 33)
		return 1;

	priv->pendingEvents &= ~0x100u;
	sceClibMemset(&cfg, 0, sizeof(cfg));
	cfg.device = 0;
	sceClibMemcpy_safe(cfg.ssid, ap->ssid, ap->ssidLen);
	cfg.wifiSecurity = 0;
	cfg.ipConfig = 1;
	sceClibStrncpy(cfg.ipAddress, "192.168.123.123", 16);
	sceClibStrncpy(cfg.netmask, "255.255.255.0", 16);

	if (s_wpsProbeIeLen != 0 && s_wpsProbeIeLen <= 0x400u) {
		cfg.probeIe = s_wpsProbeIeBuf;
		cfg.probeIeLen = s_wpsProbeIeLen;
	}
	if (s_wpsAssocIeLen != 0 && s_wpsAssocIeLen <= 0x400u) {
		cfg.assocIe = s_wpsAssocIeBuf;
		cfg.assocIeLen = s_wpsAssocIeLen;
	}

	s_wpsNetCtlState = 1;
	return SceNetCtl_17FB44C4((const struct NetCtlNetConfig *)&cfg) < 0 ? 1 : 0;
}

static SceInt32 wpsVitaWlanDisconnect(WpsWlanIf *iface)
{
	WpsWlanPrivate *priv = iface->priv;
	priv->pendingEvents &= ~0x200u;
	s_wpsNetCtlState = 5;
	if (SceNetCtl_DD96DA85() < 0)
		return 1;
	if (priv->eapolSock >= 0)
		sceNetSocketClose(priv->eapolSock);
	priv->eapolSock = -1;
	return 0;
}

static SceInt32 wpsVitaWlanOpenEapol(WpsWlanIf *iface)
{
	WpsWlanPrivate *priv = iface->priv;
	SceNetId sock = sceNetSocket("sceNetWps", 2, 9, 0x888E);
	if (sock < 0) {
		if (priv->eapolSock >= 0)
			sceNetSocketClose(priv->eapolSock);
		return 1;
	}
	priv->eapolSock = sock;
	return 0;
}

static SceInt32 wpsVitaWlanSendEapol(WpsWlanIf *iface, const SceUInt8 *dstMac, SceUInt8 *frame, SceUInt32 len)
{
	WpsWlanPrivate *priv = iface->priv;
	SceUInt16 ethType = sceNetHtons(0x888Eu);
	sceClibMemcpy_safe(frame, dstMac, 6);
	sceClibMemcpy_safe(frame + 6, iface->macAddr, 6);
	sceClibMemcpy_safe(frame + 12, &ethType, 2);
	return sceNetSend(priv->eapolSock, frame, len, 0);
}

static SceInt32 wpsVitaWlanRecvEapol(WpsWlanIf *iface, void *buf, SceUInt32 len)
{
	return sceNetRecv(iface->priv->eapolSock, buf, len, 0);
}

typedef struct WpsNetCtlScanParam {
	SceUInt32 size;
	SceUInt32 flags;
	SceUInt32 channelMask[6];
	SceUInt32 scanMask;
	SceUInt32 scanOption;
	const void *ieData;
	SceUInt32 ieLen;
	SceUInt32 reservedTail[2];
} WpsNetCtlScanParam; /* 0x38 bytes */

static SceInt32 wpsVitaWlanStartScan(WpsWlanIf *iface)
{
	WpsNetCtlScanParam param;
	iface->priv->pendingEvents &= ~0x80u;
	sceClibMemset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.flags |= 1u;
	param.scanMask |= 0x20000000u;
	if (s_wpsProbeIeLen != 0) {
		param.flags |= 2u;
		param.ieData = s_wpsProbeIeBuf;
		param.ieLen = s_wpsProbeIeLen;
	}
	s_wpsNetCtlState = 3;
	return SceNetCtl_6A56FC3A(0, 0, &param) < 0 ? 1 : 0;
}

typedef struct WpsNetCtlBssInfo {
	SceUInt64 reservedHead;
	SceUInt64 systemTime;
	SceUInt8 bssid[6];
	SceUInt8 alignBssid[2];
	SceUInt8 ssid[32];
	SceUInt8 alignSsid[4];
	SceUInt32 ssidLen;
	SceUInt32 security;
	SceUInt32 rssiDbm;
	SceInt32 rssi;
	SceUInt32 channel;
	SceUInt64 accumulativeTime;
	SceUInt64 reservedTail;
	SceUInt32 extraFlags;
} WpsNetCtlBssInfo; /* 0x64 bytes */

static SceInt32 wpsVitaWlanGetScanResults(WpsWlanIf *iface, WpsApList *list)
{
	SceUInt8 bssids[16][6];
	WpsNetCtlBssInfo bssInfo;
	SceUInt8 ieBuf[0x800];
	WpsApInfo apInfo;
	SceInt32 count;
	SceInt32 i;

	count = SceNetCtl_A840C74C(bssids, 16);
	if (count < 0)
		return 1;

	for (i = 0; i < count; i++) {
		SceUInt32 ieLen = sizeof(ieBuf);
		if (SceNetCtl_1A254169(bssids[i], &bssInfo, ieBuf, &ieLen) < 0)
			return 1;

		sceClibMemset(&apInfo, 0, sizeof(apInfo));
		sceClibMemcpy_safe(apInfo.bssid, bssInfo.bssid, 6);
		sceClibMemcpy_safe(apInfo.ssid, bssInfo.ssid, bssInfo.ssidLen);
		apInfo.ssidLen = bssInfo.ssidLen;
		if (ieLen != 0) {
			apInfo.ieData = ieBuf;
			apInfo.ieLen = ieLen;
		}
		apInfo.rssi = bssInfo.rssi;
		apInfo.channel = bssInfo.channel;
		wpsApListAddOrUpdate(iface, list, &apInfo);
	}

	return 0;
}

static SceInt32 wpsVitaWlanSetIe(WpsWlanIf *iface, SceUInt32 ieType, const void *data, SceSize len)
{
	(void)iface;
	if (ieType == 1) {
		if (len > 0x400u)
			return 1;
		sceClibMemcpy_safe(s_wpsProbeIeBuf, data, len);
		s_wpsProbeIeLen = (SceUInt32)len;
		return 0;
	}
	if (ieType == 2) {
		if (len > 0x400u)
			return 1;
		sceClibMemcpy_safe(s_wpsAssocIeBuf, data, len);
		s_wpsAssocIeLen = (SceUInt32)len;
		return 0;
	}
	return 1;
}

static SceInt32 wpsVitaWlanClearIe(WpsWlanIf *iface, SceUInt32 ieType)
{
	(void)iface;
	if (ieType == 1) {
		s_wpsProbeIeLen = 0;
		return 0;
	}
	if (ieType == 2) {
		s_wpsAssocIeLen = 0;
		return 0;
	}
	return 1;
}

static SceInt32 wpsVitaWlanWaitEvents(WpsWlanIf *iface, SceUInt32 *eventMask, SceInt32 *timeoutUsec)
{
	WpsWlanPrivate *priv = iface->priv;
	SceInt32 infinite = (timeoutUsec == NULL) ? 1 : 0;
	SceInt32 localTimeout;
	SceInt32 ret = 0;

	if (infinite) {
		localTimeout = 1000000;
		timeoutUsec = &localTimeout;
	}

	for (;;) {
		SceNetId eid;
		SceNetEpollEvent ev;
		SceNetEpollEvent outEv;
		SceUInt32 tStart;
		SceUInt32 tEnd;
		SceInt32 nEv;
		int errCode = 0;
		SceUInt32 matched;

		eid = sceNetEpollCreate("sceNetWps", 0);
		if (eid < 0)
			return 1;

		sceClibMemset(&ev, 0, sizeof(ev));
		ev.events = 1;
		if (priv->eapolSock != -1) {
			ev.data.fd = priv->eapolSock;
			if (sceNetEpollControl(eid, 1, priv->eapolSock, &ev) < 0) {
				ret = 1;
				sceNetEpollDestroy(eid);
				return ret;
			}
		}

		tStart = SceThreadmgr_47F6DE49();
		nEv = sceNetEpollWait(eid, &outEv, 1, *timeoutUsec);
		tEnd = SceThreadmgr_47F6DE49();

		if (nEv < 0) {
			ret = 1;
			sceNetEpollDestroy(eid);
			return ret;
		}

		if (timeoutUsec != NULL) {
			if (nEv != 0)
				*timeoutUsec -= (SceInt32)(tEnd - tStart);
			else
				*timeoutUsec = 0;
		}

		if (sceNetCtlCheckCallback() < 0) {
			ret = 1;
			sceNetEpollDestroy(eid);
			return ret;
		}

		switch (s_wpsNetCtlState) {
		case 6:
			priv->pendingEvents |= 0x200u;
			s_wpsNetCtlState = 0;
			break;
		case 4:
			if (SceNetCtl_300E8877(4, &errCode) < 0) {
				ret = 1;
				sceNetEpollDestroy(eid);
				return ret;
			}
			if (errCode < 0) {
				s_wpsLastNetErr = 2;
				ret = 1;
				sceNetEpollDestroy(eid);
				return ret;
			}
			priv->pendingEvents |= 0x80u;
			s_wpsNetCtlState = 0;
			break;
		case 2:
			if (SceNetCtl_300E8877(2, &errCode) < 0) {
				ret = 1;
				sceNetEpollDestroy(eid);
				return ret;
			}
			if (errCode < 0) {
				s_wpsLastNetErr = 2;
				ret = 1;
				sceNetEpollDestroy(eid);
				return ret;
			}
			priv->pendingEvents |= 0x100u;
			s_wpsNetCtlState = 0;
			break;
		default:
			break;
		}

		if (nEv == 0 && (*eventMask & priv->pendingEvents) == 0) {
			if (infinite) {
				localTimeout = 1000000;
				timeoutUsec = &localTimeout;
				sceNetEpollDestroy(eid);
				continue;
			}
			*eventMask = 0;
		}

		if (priv->eapolSock != -1 && nEv > 0 && outEv.data.fd == priv->eapolSock)
			priv->pendingEvents |= 0x40u;

		matched = priv->pendingEvents & *eventMask;
		if (matched != 0) {
			*eventMask = matched;
			priv->pendingEvents &= ~matched;
			sceNetEpollDestroy(eid);
			return ret;
		}

		sceNetEpollDestroy(eid);
		if (!infinite) {
			*eventMask = 0;
			return ret;
		}
	}
}

static void *wpsVitaNetCtlCb(int eventType, void *arg)
{
	(void)arg;
	if (s_wpsNetCtlState == 5) {
		if (eventType == 3)
			s_wpsNetCtlState = 6;
	} else if (s_wpsNetCtlState == 3) {
		if (eventType == 4)
			s_wpsNetCtlState = 4;
	} else if (s_wpsNetCtlState == 1 && eventType == 2) {
		s_wpsNetCtlState = 2;
	}
	return NULL;
}

static SceInt32 wpsVitaWlanScoreAp(WpsWlanIf *iface, WpsApInfo *ap)
{
	SceInt32 bonus = 0;
	if (iface->hasPrefer5Ghz != 0 && iface->prefer5Ghz != 0) {
		if (ap->channel > 14 && ap->rssi > 20)
			bonus = 100;
	} else {
		if (ap->channel <= 14 && ap->rssi > 20)
			bonus = 100;
	}
	ap->score = ap->rssi + bonus;
	return 0;
}
