/*
 * wps_internal.h - Internal definitions for PS Vita Wi-Fi Protected Setup (WPS)
 * static library (0x8117ef24..0x8117f4bc, 0x811934bc..0x8119b400).
 */

#ifndef VSH_APP_SETTINGS_WIFI_WPS_INTERNAL_H
#define VSH_APP_SETTINGS_WIFI_WPS_INTERNAL_H

#include <scetypes.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

extern SceUInt32 SceThreadmgr_47F6DE49(void);
extern void *sceClibMemcpy_safe(void *dst, const void *src, SceSize n);

typedef void (*WpsStatusCallback)(SceInt32 status);
typedef void *(*WpsMallocFunc)(SceSize size);
typedef void (*WpsFreeFunc)(void *ptr);
typedef void *(*WpsReallocFunc)(void *ptr, SceSize size);

typedef struct WpsOutResult {
	SceUInt32 securityType;
	char ssid[33];
	char key[65];
	SceUInt8 pad[2];
} WpsOutResult; /* 0x68 bytes */

typedef struct WpsTlvDesc {
	SceUInt32 tag;
	SceUInt32 valType;
	SceUInt32 maxLen;
	const char *name;
} WpsTlvDesc;

typedef struct WpsTlvNode {
	struct WpsTlvNode *next;
	SceUInt32 tag;
	SceUInt32 length;
	union {
		SceUInt8 byteVal;
		SceUInt16 halfVal;
		SceUInt32 wordVal;
		SceUInt8 *ptr;
	} val;
	SceUInt32 maxLen;
	SceUInt32 valType;
} WpsTlvNode; /* 0x18 bytes */

typedef struct WpsTlvBuf {
	SceUInt8 *data;
	SceUInt32 capacity;
	SceUInt32 length;
	const WpsTlvDesc *desc;
	SceUInt32 typeLen;
	SceUInt32 lenLen;
	SceUInt32 offset;
} WpsTlvBuf; /* 0x1C bytes */

typedef struct WpsField {
	union {
		SceUInt8 byteVal;
		SceUInt16 halfVal;
		SceUInt32 wordVal;
		void *ptr;
	} val;
	SceUInt32 len;
	SceUInt8 isSet;
	SceUInt8 alignSet[3];
} WpsField; /* 0x0C bytes */

typedef struct WpsDeviceInfo {
	WpsField fields[40];
} WpsDeviceInfo; /* 0x1E0 bytes */

typedef struct WpsKeyEntry {
	SceUInt32 keyIdx;
	SceUInt8 key[64];
	SceUInt32 keyLen;
} WpsKeyEntry; /* 0x48 bytes */

typedef struct WpsCredential {
	SceUInt32 rfBand;
	SceInt32 networkIndex;
	SceUInt8 ssid[32];
	SceUInt32 ssidLen;
	SceUInt32 authType;
	SceUInt32 encrType;
	WpsKeyEntry keys[16];
	SceUInt32 keyCount;
	SceUInt32 keyShareable;
	SceUInt32 flags;
	SceUInt32 priority;
} WpsCredential; /* 0x4C4 bytes */

typedef struct WpsRsnInfo {
	SceUInt32 present;
	SceUInt32 version;
	SceUInt16 groupCipher;
	SceUInt16 pairwiseCipher;
	SceUInt16 akmSuite;
	SceUInt16 pad;
} WpsRsnInfo; /* 0x10 bytes */

typedef struct WpsApInfo {
	struct WpsApInfo *next;
	SceUInt8 bssid[6];
	SceUInt8 ssid[32];
	SceUInt8 alignSsid[2];
	SceUInt32 ssidLen;
	SceUInt8 *ieData;
	SceUInt32 ieLen;
	SceUInt32 probeIeOffset;
	SceUInt32 assocIeOffset;
	WpsTlvNode *wpsIe;
	WpsTlvNode *wpsVersion;
	WpsTlvNode *selectedRegistrar;
	WpsTlvNode *devPasswordId;
	WpsTlvNode *uuidE;
	WpsTlvNode *configMethods;
	WpsTlvNode *version2;
	WpsTlvNode *authorizedMacs;
	WpsTlvNode *extraNodes[11];
	WpsRsnInfo rsnInfo;
	WpsRsnInfo wpaInfo;
	SceInt32 rssi;
	SceInt32 score;
	SceUInt16 capability;
	SceUInt16 alignCap;
	SceUInt32 beaconInterval;
	SceUInt32 apState;
	SceUInt32 channel;
	void *extra;
	SceUInt32 flags;
} WpsApInfo; /* 0xCC bytes */

typedef struct WpsApList {
	SceUInt32 maxCount;
	SceUInt32 count;
	WpsApInfo *head;
	WpsApInfo **tail;
} WpsApList; /* 0x10 bytes */

struct WpsWlanIf;
struct WpsEventLoop;
struct WpsContext;

typedef struct WpsWlanPrivate {
	SceInt32 netCtlCid;
	SceInt32 eapolSock;
	SceUInt32 pendingEvents;
} WpsWlanPrivate; /* 0x0C bytes */

typedef struct WpsWlanIf {
	struct WpsContext *ctx;
	const char *ifName;
	SceUInt8 macAddr[6];
	SceUInt8 alignMac[2];
	SceInt32 minRssi;
	SceUInt32 minRssiLen;
	SceUInt8 hasMinRssi;
	SceUInt8 alignMinRssi[3];
	SceUInt32 disableSort;
	SceUInt32 disableSortLen;
	SceUInt8 hasDisableSort;
	SceUInt8 alignDisableSort[3];
	SceUInt32 prefer5Ghz;
	SceUInt32 prefer5GhzLen;
	SceUInt8 hasPrefer5Ghz;
	SceUInt8 alignPrefer5Ghz[3];
	SceUInt32 extraOpts[6];
	WpsWlanPrivate *priv;
	SceInt32 (*init)(struct WpsWlanIf *iface);
	SceInt32 (*term)(struct WpsWlanIf *iface);
	SceInt32 (*connect)(struct WpsWlanIf *iface, const WpsApInfo *ap);
	SceInt32 (*disconnect)(struct WpsWlanIf *iface);
	SceInt32 (*openEapol)(struct WpsWlanIf *iface);
	SceInt32 (*sendEapol)(struct WpsWlanIf *iface, const SceUInt8 *dstMac, SceUInt8 *frame, SceUInt32 len);
	SceInt32 (*recvEapol)(struct WpsWlanIf *iface, void *buf, SceUInt32 len);
	SceInt32 (*startScan)(struct WpsWlanIf *iface);
	SceInt32 (*getScanResults)(struct WpsWlanIf *iface, WpsApList *list);
	SceInt32 (*setIe)(struct WpsWlanIf *iface, SceUInt32 ieType, const void *data, SceSize len);
	SceInt32 (*clearIe)(struct WpsWlanIf *iface, SceUInt32 ieType);
	SceInt32 (*applyConfig)(struct WpsWlanIf *iface);
	SceInt32 (*waitEvents)(struct WpsWlanIf *iface, SceUInt32 *eventMask, SceInt32 *timeoutUsec);
	SceInt32 (*scoreAp)(struct WpsWlanIf *iface, WpsApInfo *ap);
} WpsWlanIf; /* 0x88 bytes */

typedef struct WpsEventNotify {
	struct WpsEventLoop *loop;
	SceUInt32 eventBit;
	SceUInt32 currentStep;
	SceUInt32 totalSteps;
	SceUInt32 isDuplicate;
	void *userArg;
} WpsEventNotify;

typedef struct WpsEvent {
	SceUInt32 type;
	SceUInt32 param;
	SceUInt8 pad[0x1000 - 8];
} WpsEvent;

typedef struct WpsEventLoopPriv {
	struct WpsEventLoop *loop;
	SceInt32 remainUsec;
	SceUInt32 resumePoll;
	SceUInt32 tickCount;
	SceUInt32 lastTickTime;
	SceUInt32 timer0Start;
	SceUInt32 timer1Start;
} WpsEventLoopPriv; /* 0x1C bytes */

typedef struct WpsEventLoop {
	struct WpsContext *ctx;
	WpsEventLoopPriv *priv;
	SceInt32 (*init)(struct WpsEventLoop *loop);
	SceInt32 (*term)(struct WpsEventLoop *loop);
	SceUInt32 (*setTimer)(struct WpsEventLoop *loop, SceInt32 timerId, SceUInt32 ms);
	SceUInt32 (*getTimerRemain)(struct WpsEventLoop *loop, SceInt32 timerId);
	SceInt32 (*poll)(struct WpsEventLoop *loop, WpsWlanIf *iface);
	SceInt32 (*signalExt)(struct WpsEventLoop *loop, SceUInt32 sig);
	SceUInt32 eventMask;
	SceUInt32 pollIntervalMs;
	SceUInt32 timer0Ms;
	SceUInt32 timer1Ms;
	SceUInt32 progressMask;
	SceInt32 (*progressCb)(WpsEventNotify *notify);
	void *progressArg;
	SceUInt32 totalSteps;
	SceUInt32 currentStep;
	SceUInt32 pendingBits;
	SceUInt32 txProgressBit;
	SceUInt32 seenProgressBits;
	SceUInt32 lastParam;
} WpsEventLoop; /* 0x54 bytes */

typedef struct WpsContext {
	WpsApInfo *currentAp;
	SceUInt32 peerIsV2;
	WpsWlanIf *wlanIf;
	WpsEventLoop *eventLoop;
	WpsDeviceInfo *localInfo;
	WpsDeviceInfo *peerInfo;
	WpsCredential credentials[16];
	SceUInt32 credentialCount;
	SceUInt32 pinLen;
	SceUInt32 eapolRetriesLeft;
	SceUInt32 devPasswordId;
	SceUInt32 status;
	SceUInt32 errorFlags;
	WpsApList *apList;
	void *lastEvent;
} WpsContext; /* 0x4C78 bytes */

typedef struct WpsSessionBuf {
	WpsCredential credentials[16];
	SceUInt32 credentialCount;
	SceUInt8 pin[8];
	SceUInt32 pinLen;
	SceUInt8 macAddr[6];
	SceUInt8 alignMac[2];
	SceUInt32 devPasswordId;
	SceUInt8 eapId;
	SceUInt8 hasCreds;
	SceUInt8 alignFlags[2];
	SceUInt32 encrSettingsLen;
	SceUInt8 enrolleeNonce[16];
	SceUInt8 eS1[16];
	SceUInt8 eS2[16];
	SceUInt8 registrarNonce[16];
	SceUInt8 rHash1[32];
	SceUInt8 rHash2[32];
	SceUInt8 enrolleePubKey[192];
	SceUInt8 enrolleePrivKey[192];
	SceUInt8 registrarPubKey[192];
	SceUInt8 authKey[32];
	SceUInt8 keyWrapKey[16];
	SceUInt8 emsk[32];
} WpsSessionBuf; /* 0x4F74 bytes */

typedef struct WpsAttrSpec {
	SceUInt16 type;
	SceUInt16 len;
	SceUInt32 scalar;
	const void *ptr;
} WpsAttrSpec; /* 0x0C bytes */

typedef struct WpsDhParams {
	const SceUInt32 *prime;
	const SceUInt32 *q;
	const SceUInt32 *generator;
} WpsDhParams;

typedef struct WpsM1Params {
	WpsContext *ctx;
	WpsDeviceInfo *localInfo;
	const SceUInt8 *macAddr;
	const SceUInt8 *enrolleeNonce;
	const SceUInt8 *enrolleePubKey;
	SceUInt32 eapId;
	SceUInt32 devPasswordId;
} WpsM1Params; /* 0x1C bytes */

typedef struct WpsM3Params {
	WpsContext *ctx;
	WpsDeviceInfo *localInfo;
	const SceUInt8 *registrarNonce;
	const SceUInt8 *authKey;
	const SceUInt8 *eS1;
	const SceUInt8 *eS2;
	const SceUInt8 *pin;
	SceUInt32 pinLen;
	const SceUInt8 *enrolleePubKey;
	const SceUInt8 *registrarPubKey;
	SceUInt32 eapId;
} WpsM3Params; /* 0x2C bytes */

typedef struct WpsM5M7Params {
	WpsContext *ctx;
	WpsDeviceInfo *localInfo;
	const SceUInt8 *registrarNonce;
	const SceUInt8 *authKey;
	const SceUInt8 *keyWrapKey;
	const SceUInt8 *secretNonce;
	SceUInt32 eapId;
	SceUInt32 *encrSettingsLen;
} WpsM5M7Params; /* 0x20 bytes */

typedef struct WpsSimpleMsgParams {
	WpsContext *ctx;
	WpsDeviceInfo *localInfo;
	const SceUInt8 *registrarNonce;
	const SceUInt8 *enrolleeNonce;
	SceUInt32 eapId;
} WpsSimpleMsgParams; /* 0x14 bytes */

typedef struct WpsM2Params {
	const SceUInt8 *enrolleeNonce;
	const SceUInt8 *macAddr;
	const SceUInt8 *enrolleePrivKey;
	const SceUInt8 *enrolleePubKey;
	WpsDeviceInfo *peerInfo;
	SceUInt8 *registrarNonce;
	SceUInt8 *registrarPubKey;
	SceUInt8 *authKey;
	SceUInt8 *keyWrapKey;
	SceUInt8 *emsk;
	WpsContext *ctx;
} WpsM2Params; /* 0x2C bytes */

typedef struct WpsM2DParams {
	const SceUInt8 *enrolleeNonce;
	SceUInt8 *registrarNonce;
} WpsM2DParams; /* 0x08 bytes */

typedef struct WpsM4Params {
	const SceUInt8 *enrolleeNonce;
	const SceUInt8 *keyWrapKey;
	const SceUInt8 *authKey;
	const SceUInt8 *pin;
	SceUInt32 pinLen;
	const SceUInt8 *enrolleePubKey;
	const SceUInt8 *registrarPubKey;
	SceUInt8 *rHash2;
	SceUInt8 *rHash1Tmp;
	SceUInt8 *decBuf;
	SceUInt8 *rS1Tmp;
	WpsContext *ctx;
} WpsM4Params; /* 0x30 bytes */

typedef struct WpsM6Params {
	const SceUInt8 *enrolleeNonce;
	const SceUInt8 *rHash2;
	const SceUInt8 *keyWrapKey;
	const SceUInt8 *authKey;
	const SceUInt8 *pin;
	SceUInt32 pinLen;
	const SceUInt8 *enrolleePubKey;
	const SceUInt8 *registrarPubKey;
	SceUInt8 *decBuf;
	SceUInt8 *rS2Tmp;
	WpsContext *ctx;
} WpsM6Params; /* 0x2C bytes */

typedef struct WpsM8Params {
	const SceUInt8 *enrolleeNonce;
	const SceUInt8 *keyWrapKey;
	const SceUInt8 *authKey;
	WpsCredential *credentials;
	SceUInt32 credentialCount;
	SceUInt8 *decBuf;
	WpsContext *ctx;
} WpsM8Params; /* 0x1C bytes */

typedef struct WpsNackParams {
	SceUInt8 enrolleeNonce[16];
	SceUInt16 configError;
} WpsNackParams; /* 0x12 bytes */

/* Top-level NetCtl wrapper (wps_netctl.c) */
SceInt32 wpsNetCtlGenPin(char *outPin, SceSize bufSize);
SceInt32 wpsNetCtlStart(SceInt32 mode, const char *pinCode, WpsStatusCallback statusCb,
                        WpsMallocFunc mallocFn, WpsFreeFunc freeFn, WpsReallocFunc reallocFn,
                        WpsOutResult *outResults, SceUInt32 maxResults, SceUInt32 *outCount);
SceInt32 wpsNetCtlCancel(void);
void *wpsOsMalloc(SceSize size);
void wpsOsFree(void *ptr);
void *wpsOsRealloc(void *ptr, SceSize size);
SceUInt32 wpsOsRand(void);
SceInt32 wpsNetCtlDisconnect(void);
SceInt32 wpsExtractCredentials(WpsContext *ctx, WpsOutResult *outResults, SceUInt32 maxResults, SceUInt32 *outCount);

/* WLAN / NetCtl interface (wps_wlan.c) */
WpsWlanIf *wpsWlanCreate(const char *ifName);
SceInt32 wpsWlanDestroy(WpsWlanIf *iface);
SceInt32 wpsWlanWaitEvents(WpsWlanIf *iface, SceUInt32 *eventMask, SceInt32 *timeoutUsec);
SceInt32 wpsWlanConnect(WpsWlanIf *iface, const WpsApInfo *ap, SceUInt32 flags);
SceInt32 wpsWlanDisconnect(WpsWlanIf *iface, const WpsApInfo *ap, SceUInt32 flags);
SceInt32 wpsWlanOpenEapol(WpsWlanIf *iface);
SceInt32 wpsWlanSendEapol(WpsWlanIf *iface, const SceUInt8 *dstMac, SceUInt8 *frame, SceUInt32 len);
SceInt32 wpsWlanRecvEapol(WpsWlanIf *iface, void *buf, SceUInt32 len);
SceInt32 wpsWlanStartScan(WpsWlanIf *iface, SceUInt32 flags);
SceInt32 wpsWlanGetScanResults(WpsWlanIf *iface, WpsApList *list, SceUInt32 *outCount);
SceInt32 wpsWlanSetIe(WpsWlanIf *iface, SceUInt32 ieType, const void *data, SceSize len);
SceInt32 wpsWlanSetConfig(WpsWlanIf *iface, SceUInt32 opt, ...);
WpsApList *wpsApListCreate(SceUInt32 maxCount);
SceInt32 wpsApListDestroy(WpsApList *list);
SceInt32 wpsParseRsnWpaIe(const SceUInt8 *data, SceInt32 len, SceUInt32 ieTag, WpsRsnInfo *outInfo);
SceInt32 wpsApListAddOrUpdate(WpsWlanIf *iface, WpsApList *list, WpsApInfo *apInfo);
WpsApInfo *wpsApListFindBySsid(WpsApList *list, const void *ssid, SceSize ssidLen);
SceInt32 wpsVitaWlanSetup(WpsWlanIf *iface);

/* TLV, crypto, and event loop (wps_tlv.c) */
extern const WpsTlvDesc g_wpsIe80211Desc[];
extern const WpsTlvDesc g_wpsWfaExtDesc[];
extern const WpsTlvDesc g_wpsAttrDesc[];

void wpsFieldSetU8(WpsField *f, SceUInt8 val);
void wpsFieldSetU16(WpsField *f, SceUInt16 val);
void wpsFieldSetU32(WpsField *f, SceUInt32 val);
SceInt32 wpsFieldSetBytes(WpsField *f, const void *src);
void wpsFieldFree(WpsField *f);
void wpsBuildPrimaryDevType(SceUInt8 *dst, SceUInt16 category, SceUInt16 subCategory);
SceInt32 wpsMatchRsnCipher(const void *oui);
SceInt32 wpsMatchRsnAkm(const void *oui);
SceInt32 wpsMatchWpaCipher(const void *oui);
SceInt32 wpsMatchWpaAkm(const void *oui);
SceInt32 wpsMatchVendorOui(const void *oui);
SceInt32 wpsMatchWfaOui(const void *oui);
SceInt32 wpsFindMacInList(const SceUInt8 *list, SceUInt32 len, const void *mac);
WpsTlvNode *wpsTlvNodeAlloc(const WpsTlvDesc *desc, SceUInt32 tag);
void wpsTlvNodeFree(WpsTlvNode *node);
WpsTlvNode *wpsTlvNodeSetValue(WpsTlvNode *node, const void *src, SceSize len);
WpsTlvNode *wpsTlvNodeSetInt(WpsTlvNode *node, SceUInt32 val);
void *wpsTlvNodeGetData(WpsTlvNode *node);
SceUInt8 *wpsTlvBufAppend(WpsTlvBuf *buf, const void *src, SceSize len);
WpsTlvBuf *wpsTlvBufInitWrite(WpsTlvBuf *buf, const WpsTlvDesc *desc, SceUInt8 *data, SceUInt32 cap);
SceUInt8 *wpsTlvBufWriteNode(WpsTlvBuf *buf, WpsTlvNode *node);
SceUInt8 *wpsTlvBufWriteInt(WpsTlvBuf *buf, SceUInt32 tag, SceUInt32 val);
SceUInt8 *wpsTlvBufWriteBytes(WpsTlvBuf *buf, SceUInt32 tag, const void *src, SceSize len);
WpsTlvBuf *wpsTlvBufInitRead(WpsTlvBuf *buf, const WpsTlvDesc *desc, SceUInt8 *data, SceUInt32 len);
WpsTlvNode *wpsTlvBufReadNext(WpsTlvBuf *buf);

SceInt32 wpsDhGenerateKeyPair(SceUInt8 *pubOut, SceUInt32 pubLen, SceUInt8 *privOut, SceUInt32 privLen);
SceInt32 wpsDhComputeShared(const SceUInt8 *pubKey, const SceUInt8 *privKey, const SceUInt8 *peerPubKey,
                            SceUInt8 *outSecret, SceUInt32 outLen);
void wpsFillRandomBytes(SceUInt8 *dst, SceUInt32 len);
SceInt32 wpsSha256(const void *in, SceSize inLen, void *out, SceUInt32 outCap);
SceInt32 wpsHmacSha256(const void *key, const void *data, SceSize dataLen, void *out, SceUInt32 outCap);
SceSize wpsAesCbcEncrypt(const void *key, const void *plain, SceSize plainLen, SceUInt8 *out, SceUInt32 outCap);
SceSize wpsAesCbcDecrypt(const void *key, const SceUInt8 *cipher, SceInt32 cipherLen, void *out, SceUInt32 outCap);
SceUInt32 wpsKdf(const void *key, const char *personalization, SceUInt8 *out, SceUInt32 outLen);

SceInt32 wpsEventLoopDestroy(WpsEventLoop *loop);
SceInt32 wpsEventLoopSetProgressCb(WpsEventLoop *loop, SceUInt32 mask, SceInt32 (*cb)(WpsEventNotify *), void *arg);
WpsEventLoop *wpsEventLoopCreate(SceUInt32 eventMask, SceUInt32 progressMask, SceInt32 (*cb)(WpsEventNotify *), void *arg);
void wpsEventLoopSetMask(WpsEventLoop *loop, SceUInt32 mask);
SceInt32 wpsEventLoopNotifyProgress(WpsEventLoop *loop, SceUInt32 bit);
SceUInt32 wpsEventLoopSetTimer(WpsEventLoop *loop, SceInt32 timerId, SceUInt32 ms);
SceUInt32 wpsEventLoopGetTimerRemain(WpsEventLoop *loop, SceInt32 timerId);
SceUInt32 wpsEventLoopDequeue(WpsEventLoop *loop, WpsEvent *outEvt);
SceInt32 wpsEventLoopWait(WpsEventLoop *loop, WpsWlanIf *iface, WpsEvent *outEvt);
SceInt32 wpsEventLoopSignal(WpsEventLoop *loop, SceUInt32 sig);

/* Core enrollee state machine (wps_core.c) */
SceInt32 wpsContextApplyOptions(WpsContext *ctx, WpsDeviceInfo *info, const SceUInt32 *args);
SceInt32 wpsContextSetOptions(WpsContext *ctx, ...);
WpsContext *wpsContextCreate(WpsWlanIf *iface, ...);
SceInt32 wpsContextDestroy(WpsContext *ctx);
SceUInt32 wpsScanVerifyCredentials(WpsContext *ctx, SceUInt32 maxAttempts);
SceInt32 wpsUpdateProbeAssocIe(WpsContext *ctx, SceUInt32 mask);
SceInt32 wpsMapErrorStatus(WpsContext *ctx);
SceInt32 wpsRunEnrolleeOnAp(WpsContext *ctx, WpsApInfo *ap, SceUInt32 devPwId, const char *pin, SceUInt32 pinLen);
SceInt32 wpsRunPbc(WpsContext *ctx);
SceInt32 wpsRunPin(WpsContext *ctx, const char *pin, SceUInt32 pinLen);
SceInt32 wpsCancel(WpsContext *ctx);
SceInt32 wpsSetProgressCallback(WpsContext *ctx, SceUInt32 mask, SceInt32 (*cb)(WpsEventNotify *), void *arg);
void wpsSetTimeouts(WpsContext *ctx, SceInt32 walkMs, SceInt32 msgMs, SceInt32 eapolMs, SceInt32 retries);
SceInt32 wpsProcessRxMsg(WpsContext *ctx, WpsSessionBuf *sess, SceInt32 msgType,
                         const SceUInt8 *rxBuf, SceUInt32 rxLen,
                         const SceUInt8 *lastTxBuf, SceUInt32 lastTxLen, SceInt32 *outNextTx);
SceInt32 wpsClassifyEapolFrame(SceUInt32 eapolType, SceUInt32 eapCode, SceUInt32 eapType,
                               SceInt32 wscOpCode, SceInt32 wscMsgType);
SceInt32 wpsBuildTxMsg(WpsContext *ctx, WpsSessionBuf *sess, SceInt32 msgType,
                       SceUInt8 *txBuf, SceUInt32 txCap, SceUInt32 *outTxLen,
                       const SceUInt8 *lastRxBuf, SceUInt32 lastRxLen);
SceInt32 wpsParseEapHeader(const SceUInt8 *buf, SceUInt32 *ioLen, SceUInt32 *outEapCode,
                           SceUInt32 *outEapType, SceInt32 *outOpCode, SceInt32 *outMsgType);
SceInt32 wpsCopySessionCredentials(WpsContext *ctx, WpsSessionBuf *sess, WpsCredential *dst, SceUInt32 *outCount);
SceInt32 wpsEapolSession(WpsContext *ctx, const SceUInt8 *bssid, SceUInt32 devPwId, const char *pin);
SceInt32 wpsFindWscPayload(const SceUInt8 *frame, SceUInt32 frameLen, const SceUInt8 **outPayload);
SceInt32 wpsAdvanceState(SceInt32 msgType, SceUInt32 *ioState);
SceInt32 wpsIterWscAttrs(const SceUInt8 *buf, SceUInt32 len,
                         SceInt32 (*cb)(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg), void *arg);
SceInt32 wpsIterWfaSubElems(const SceUInt8 *buf, SceUInt32 len,
                            SceInt32 (*cb)(SceUInt32 id, SceUInt32 len, const SceUInt8 *val, void *arg), void *arg);
SceInt32 wpsWriteWscAttr(SceUInt8 **ioPtr, SceUInt16 type, SceSize len, const void *val);
SceInt32 wpsGeneratePin(SceSize pinLen, void *outPin);

/* Message builder/parser & EAPOL transport (wps_msg.c) */
SceInt32 wpsBuildEapolStart(void *outBuf, SceUInt32 cap, SceUInt32 *outLen);
SceInt32 wpsBuildEapIdentityResp(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, SceUInt8 eapId);
SceInt32 wpsBuildM1(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *params);
SceInt32 wpsBuildM3(const void *lastRx, SceUInt32 lastRxLen, SceUInt8 *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *params);
SceInt32 wpsBuildM5(const void *lastRx, SceUInt32 lastRxLen, SceUInt8 *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *params);
SceInt32 wpsBuildM7(const void *lastRx, SceUInt32 lastRxLen, SceUInt8 *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *params);
SceInt32 wpsBuildWscAck(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *params);
SceInt32 wpsBuildWscNack(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *params);
SceInt32 wpsBuildWscDone(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *params);
SceInt32 wpsSendEapolWithRetry(WpsWlanIf *iface, const SceUInt8 *bssid, SceUInt8 *frame, SceUInt32 len, SceInt32 waitResp);
SceInt32 wpsRecvEapolReassembled(WpsWlanIf *iface, const SceUInt8 *bssid, SceUInt8 *outBuf, SceInt32 *ioLen);
SceInt32 wpsParseM2(const SceUInt8 *rxBuf, SceUInt32 rxLen, const SceUInt8 *txBuf, SceUInt32 txLen, void *params);
SceInt32 wpsParseM2D(const SceUInt8 *rxBuf, SceUInt32 rxLen, void *params);
SceInt32 wpsParseM4(const SceUInt8 *rxBuf, SceUInt32 rxLen, const SceUInt8 *txBuf, SceUInt32 txLen, void *params);
SceInt32 wpsParseM6(const SceUInt8 *rxBuf, SceUInt32 rxLen, const SceUInt8 *txBuf, SceUInt32 txLen, void *params);
SceInt32 wpsParseM8(const SceUInt8 *rxBuf, SceUInt32 rxLen, const SceUInt8 *txBuf, SceUInt32 txLen, void *params);
SceInt32 wpsParseWscNack(const SceUInt8 *rxBuf, SceUInt32 rxLen, void *outInfo);

/* DH bignum (wps_dh.c) */
SceInt32 wpsBnFromBigEndian(SceUInt32 *dst, SceUInt32 dstWords, const SceUInt8 *src, SceUInt32 srcBytes);
SceInt32 wpsDhGenKeysBn(SceUInt32 *pubOut, SceUInt32 *privOut, const WpsDhParams *params);
SceInt32 wpsDhComputeBn(SceUInt32 *outSecret, const SceUInt32 *peerPub, const SceUInt32 *privKey, const WpsDhParams *params);
SceInt32 wpsBnToBigEndian(SceUInt8 *dst, SceUInt32 dstBytes, const SceUInt32 *src, SceUInt32 srcWords);

#ifdef __cplusplus
}
#endif

#endif /* VSH_APP_SETTINGS_WIFI_WPS_INTERNAL_H */
