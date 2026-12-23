/*
 * SceSettings wifi_settings_plugin — SceNetCtl / SceWlan / SceNpUtility thin wrappers
 * (0x81140158..0x8114034e CEX).
 */
#include "wifi_settings_internal.h"
#include "aoss_internal.h"
#include "rakuraku_internal.h"
#include "wps_internal.h"

extern "C" {
int32_t SceNetCtl_AC326DB7(void (*func)(SceInt32, void *), void *arg, SceInt32 *cid);
int32_t SceNetCtl_229EAA64(SceInt32 cid);
int32_t SceNetCtl_713394C0(void (*func)(SceInt32, void *), void *arg, SceInt32 *cid);
int32_t SceNetCtl_3AB4D791(SceInt32 cid);
int32_t SceNetCtl_67DE0C31(SceInt32 confIndex);
int32_t SceNetCtl_17FB44C4(const void *tempConfig);
int32_t SceNetCtl_DD96DA85(void);
int32_t sceNetCtlAdhocDisconnect(void);
int32_t SceNetCtl_300E8877(SceInt32 eventType, SceInt32 *errCode);
int32_t SceNetCtl_C33D7374(SceInt32 code, void *info);
int32_t SceNetCtl_D24E1CBB(SceInt32 code, void *info);
int32_t SceNetCtl_E8E8DF18(SceInt32 *state);
int32_t SceNetCtl_0CC36330(SceInt32 *state);
int32_t SceNetCtl_AB1462C5(SceInt32 eventType);
int32_t SceNetCtl_BC0563A0(SceInt32 eventType);
int32_t SceNetCtl_6A56FC3A(const char **ssids, SceInt32 count, SceInt32 flags);
int32_t SceNetCtl_47980B9B(void *arg);
int32_t SceNetCtl_92EB6B1A(SceInt32 idx, void *bssInfo);
int32_t SceNetCtl_A840C74C(void *list, SceInt32 maxCount);
int32_t SceNetCtl_27932A1B(void *bssInfo, SceInt32 a, SceInt32 b);
int32_t SceNetCtl_484EE0B2(void *list, SceInt32 maxCount);
int32_t SceNetCtl_1A254169(void *entry, void *bssInfo, void *ieBuf, SceInt32 *ieLen);
int32_t SceNetCtl_A59146E1(void *entry, void *bssInfo, void *ieBuf, SceInt32 *ieLen);
int32_t SceNetCtl_F30365D6(void *info);
int32_t sceWlanSetConfiguration(SceUInt32 config);
uint32_t sceWlanGetConfiguration(void);
int32_t SceNpManager_B24FC028(void *arg);
int32_t SceNpManager_5EB63590(void *arg);
int32_t SceNpUtility_D46E45DE(void *a, void *b);
int32_t SceNpUtility_B7A52202(void *a, void *b);
int32_t sceNpBandwidthTestGetStatus(void);
int32_t sceNpBandwidthTestShutdown(void *arg);
int32_t sceNpBandwidthTestAbort(void);
int32_t SceNetInternal_0DFC23D6(SceUID pid, SceInt32 a, SceInt32 b);
int32_t SceNetCtl_3C35D284(SceInt32 a, SceInt32 b);
int32_t SceNetCtl_1EA25873(SceInt32 a);
int32_t SceNetCtl_236DED99(SceInt32 a);
int32_t SceNetCtl_2F2A259D(void);
int32_t SceNetCtl_32A0BD7F(void);
int32_t SceNetCtl_AA63CAEC(void);
int32_t SceNetCtl_C2C30635(void *outRes);
int32_t SceNetCtl_56C95F8F(SceInt32 mode);
int32_t SceNetCtl_1AEEB480(SceInt32 *outErr);
int32_t SceNetCtl_2B84A67F(void);
int32_t SceNetCtl_25EE061C(void);
int32_t SceNetCtl_57CC3812(SceInt32 mode);
int32_t SceNetInternal_AA414742(SceInt32 a, SceInt32 b, SceUInt32 cmd, SceInt32 *out, SceSize size);
}

static SceInt32 netInternalGetEthLinkState(SceInt32 ifType, SceInt32 *outState)
{
	SceInt32 val = 0;
	SceInt32 ret = SceNetInternal_AA414742(ifType, 0, 0x40200001u, &val, 4);
	if (ret >= 0 && outState != NULL)
		*outState = val;
	return ret;
}

SceInt32 wifiNetCtlInetRegisterCallback(void (*func)(SceInt32, void *), void *arg, SceInt32 *cid)
{
	return SceNetCtl_AC326DB7(func, arg, cid);
}

SceInt32 wifiNetCtlInetUnregisterCallback(SceInt32 cid)
{
	return SceNetCtl_229EAA64(cid);
}

SceInt32 wifiNetCtlAdhocRegisterCallback(void (*func)(SceInt32, void *), void *arg, SceInt32 *cid)
{
	return SceNetCtl_713394C0(func, arg, cid);
}

SceInt32 wifiNetCtlAdhocUnregisterCallback(SceInt32 cid)
{
	return SceNetCtl_3AB4D791(cid);
}

SceInt32 wifiNetCtlInetConnectByIndex(SceInt32 confIndex)
{
	return SceNetCtl_67DE0C31(confIndex);
}

SceInt32 wifiNetCtlInetConnectByTempConfig(const void *tempConfig)
{
	return SceNetCtl_17FB44C4(tempConfig);
}

SceInt32 wifiNetCtlInetDisconnect(void)
{
	return SceNetCtl_DD96DA85();
}

SceInt32 wifiNetCtlAdhocDisconnect(void)
{
	return sceNetCtlAdhocDisconnect();
}

SceInt32 wifiNetCtlInetGetResult(SceInt32 eventType, SceInt32 *errCode)
{
	return SceNetCtl_300E8877(eventType, errCode);
}

SceInt32 wifiNetCtlInetGetInfo(SceInt32 code, void *info)
{
	return SceNetCtl_C33D7374(code, info);
}

SceInt32 wifiNetCtlInetGetNatInfo(SceInt32 code, void *info)
{
	return SceNetCtl_D24E1CBB(code, info);
}

SceInt32 wifiNetCtlInetGetState(SceInt32 *state)
{
	return SceNetCtl_E8E8DF18(state);
}

SceInt32 wifiNetCtlAdhocGetState(SceInt32 *state)
{
	return SceNetCtl_0CC36330(state);
}

SceInt32 wifiNetCtlSetEventEnabled(SceInt32 eventType)
{
	return SceNetCtl_AB1462C5(eventType);
}

SceInt32 wifiNetCtlSetEventDisabled(SceInt32 eventType)
{
	return SceNetCtl_BC0563A0(eventType);
}

SceInt32 wifiNetCtlScanStart(const char **ssids, SceInt32 count)
{
	return SceNetCtl_6A56FC3A(ssids, count, 0);
}

SceInt32 wifiNetCtlScanGetInfo(void *arg)
{
	return SceNetCtl_47980B9B(arg);
}

SceInt32 wifiNetCtlScanGetBssInfo(SceInt32 idx, void *bssInfo)
{
	return SceNetCtl_92EB6B1A(idx, bssInfo);
}

SceInt32 wifiNetCtlScanGetBssList(void *list, SceInt32 maxCount)
{
	return SceNetCtl_A840C74C(list, maxCount);
}

SceInt32 wifiNetCtlScanGetSingleResult(void *bssInfo, SceInt32 a, SceInt32 b)
{
	return SceNetCtl_27932A1B(bssInfo, a, b);
}

SceInt32 wifiNetCtlScanGetMultiResult(void *list, SceInt32 maxCount)
{
	return SceNetCtl_484EE0B2(list, maxCount);
}

SceInt32 wifiNetCtlScanParseBss(void *entry, void *bssInfo, void *ieBuf, SceInt32 *ieLen)
{
	return SceNetCtl_1A254169(entry, bssInfo, ieBuf, ieLen);
}

SceInt32 wifiNetCtlScanParseMultiBss(void *entry, void *bssInfo, void *ieBuf, SceInt32 *ieLen)
{
	return SceNetCtl_A59146E1(entry, bssInfo, ieBuf, ieLen);
}

SceInt32 wifiNetCtlInetGetNatTypeInfo(void *info)
{
	return SceNetCtl_F30365D6(info);
}

SceInt32 wifiWlanSetConfiguration(SceUInt32 config)
{
	return sceWlanSetConfiguration(config);
}

SceUInt32 wifiWlanGetConfiguration(void)
{
	return sceWlanGetConfiguration();
}

SceInt32 wifiNpCheckSignin(void *arg)
{
	return SceNpManager_B24FC028(arg);
}

SceInt32 wifiNpGetSigninState(void *arg)
{
	return SceNpManager_5EB63590(arg);
}

SceInt32 wifiNpBandwidthTestStart(void *a, void *b)
{
	return SceNpUtility_D46E45DE(a, b);
}

SceInt32 wifiNpBandwidthTestInit(void *a, void *b)
{
	return SceNpUtility_B7A52202(a, b);
}

SceInt32 wifiNpBandwidthTestGetStatus(void)
{
	return sceNpBandwidthTestGetStatus();
}

SceInt32 wifiNpBandwidthTestShutdown(void *arg)
{
	return sceNpBandwidthTestShutdown(arg);
}

SceInt32 wifiNpBandwidthTestAbort(void)
{
	return sceNpBandwidthTestAbort();
}

SceInt32 wifiNetInternalSetIfaceMode(SceUID pid, SceInt32 a, SceInt32 b)
{
	return SceNetInternal_0DFC23D6(pid, a, b);
}

SceInt32 wifiNetCtlNotifyConfigChanged(SceInt32 a, SceInt32 b)
{
	return SceNetCtl_3C35D284(a, b);
}

SceInt32 wifiNetCtlNotifyConfigDeleted(SceInt32 a)
{
	return SceNetCtl_1EA25873(a);
}

SceInt32 wifiNetCtlSaveConfig(SceInt32 a)
{
	return SceNetCtl_236DED99(a);
}

SceInt32 wifiNetCtlLoadConfig(void)
{
	return SceNetCtl_2F2A259D();
}

SceInt32 wifiNetCtlLock(void)
{
	return SceNetCtl_32A0BD7F();
}

SceInt32 wifiNetCtlUnlock(void)
{
	return SceNetCtl_AA63CAEC();
}

SceInt32 wifiNetCtlGetConnError(SceInt32 *outErr)
{
	return SceNetCtl_1AEEB480(outErr);
}

SceInt32 wifiNetCtlSetPowerSaveMode(SceInt32 mode)
{
	return SceNetCtl_56C95F8F(mode);
}

SceInt32 wifiNetCtlGetProxyInfo(void)
{
	return SceNetCtl_1AEEB480(NULL);
}

SceInt32 wifiNetCtlGetApConnectResult(void)
{
	return SceNetCtl_2B84A67F();
}

SceInt32 wifiNetCtlGetConnTestResult(void *outRes)
{
	return SceNetCtl_C2C30635(outRes);
}

SceInt32 wifiNetCtlGetConnTestResult(void)
{
	return SceNetCtl_25EE061C();
}

SceInt32 wifiNetCtlEthGetLinkState(SceInt32 a, SceInt32 *state)
{
	return netInternalGetEthLinkState(a, state);
}

SceInt32 wifiNetCtlSetEthIfMode(SceInt32 mode)
{
	return SceNetCtl_57CC3812(mode);
}

/* AOSS / Rakuraku / WPS thin wrappers (0x81140212..0x81140274) */
SceInt32 wifiAossLibStart(void *statusCb, void *mallocFn, void *freeFn, void *randFn, void *outResult)
{
	return aossNetCtlStart((AossStatusCallback)statusCb, (AossMallocFunc)mallocFn,
	                       (AossFreeFunc)freeFn, (AossRandFunc)randFn, (AossOutResult *)outResult);
}

SceInt32 wifiAossLibCancel(void)
{
	return aossNetCtlCancel();
}

SceInt32 wifiRakurakuLibStart(SceUInt32 stackSize, SceInt32 prio, void *allocFn, void *freeFn)
{
	return rakurakuNetCtlStart(stackSize, prio, (RakurakuMallocFunc)allocFn, (RakurakuFreeFunc)freeFn);
}

SceInt32 wifiRakurakuLibCancel(void)
{
	return rakurakuNetCtlCancel();
}

SceInt32 wifiRakurakuLibGetStatus(SceInt32 *outStatus, SceInt32 *outError)
{
	return rakurakuNetCtlGetStatus(outStatus, (SceUInt32 *)outError);
}

SceInt32 wifiRakurakuLibGetResult(void *outResult)
{
	return rakurakuNetCtlGetResult((RakurakuOutResult *)outResult);
}

SceInt32 wifiWpsLibStart(SceInt32 mode, const char *pinCode, void *statusCb,
                         void *allocFn, void *freeFn, void *reallocFn,
                         void *outResults, SceUInt32 maxResults, SceUInt32 *outCount)
{
	return wpsNetCtlStart(mode, pinCode, (WpsStatusCallback)statusCb,
	                      (WpsMallocFunc)allocFn, (WpsFreeFunc)freeFn, (WpsReallocFunc)reallocFn,
	                      (WpsOutResult *)outResults, maxResults, outCount);
}

SceInt32 wifiWpsLibCancel(void)
{
	return wpsNetCtlCancel();
}

SceInt32 wifiWpsLibGenPin(char *outPin, SceSize bufSize)
{
	return wpsNetCtlGenPin(outPin, bufSize);
}
