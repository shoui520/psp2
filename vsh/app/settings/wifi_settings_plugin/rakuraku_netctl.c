/*
 * SceSettings wifi_settings_plugin — NEC Rakuraku Vita NetCtl / Thread wrapper
 * (0x8117ec78..0x8117ef24 CEX).
 */
#include "rakuraku_internal.h"
#include <stddef.h>

extern void *sceClibMemset(void *dst, int c, SceSize n);
extern void *sceClibMemcpy_safe(void *dst, const void *src, SceSize n);
extern char *sceClibStrncpy(char *dst, const char *src, SceSize n);

extern SceInt32 SceNetCtl_AB1462C5(SceInt32 eventType);
extern SceInt32 SceNetCtl_6A56FC3A(const void *ssids, SceInt32 count, const void *opt);
extern SceInt32 SceNetCtl_E8E8DF18(SceInt32 *state);
extern SceInt32 SceThreadmgrCoredumpTime_sceKernelExitThread(SceInt32 status);

/* 0x8117ec78 */
SceInt32 rakurakuNetCtlStart(SceUInt32 stackSize, SceInt32 prio,
                             RakurakuMallocFunc allocFn, RakurakuFreeFunc freeFn)
{
	SceInt32 ret = rakurakuNetCtlInitEvents();
	if (ret >= 0)
		return rakurakuCoreStart(prio, 16, allocFn, freeFn, "SceNetRakuraku", stackSize, 247);
	return ret;
}

/* 0x8117ecac */
SceInt32 rakurakuNetCtlCancel(void)
{
	return rakurakuCoreStop();
}

/* 0x8117ecb4 */
SceInt32 rakurakuNetCtlGetStatus(SceInt32 *outState, SceUInt32 *outError)
{
	RakurakuStatusInfo info;
	SceInt32 ret;

	*outState = 0;
	*outError = 0;
	ret = rakurakuCoreGetStatus(&info);
	if (ret >= 0) {
		switch (info.state) {
		case 0:
		case 1:
			*outState = 0;
			break;
		case 2:
			*outState = 1;
			break;
		case 3:
			*outState = 2;
			break;
		case 4:
			*outState = 3;
			break;
		case 5:
			*outState = 4;
			break;
		case 6:
			*outState = 5;
			break;
		case 7:
			*outState = 6;
			break;
		default:
			return (SceInt32)0x80412622u;
		}
		if (info.errCode < 0) {
			if (info.errCode >= -30)
				*outError = (SceUInt32)(-info.errCode) | 0x80412600u;
			else
				ret = (SceInt32)0x80412623u;
		}
	}
	return ret;
}

/* 0x8117ed58 */
SceInt32 rakurakuNetCtlGetResult(RakurakuOutResult *outResult)
{
	RakurakuCoreResult coreRes;
	SceInt32 ret;

	sceClibMemset(outResult, 0, sizeof(*outResult));
	ret = rakurakuCoreGetResult(&coreRes);
	if (ret >= 0) {
		sceClibMemcpy_safe(outResult->ssid, coreRes.ssid, 33);
		switch (coreRes.secType) {
		case 0:
			outResult->secType = 0;
			break;
		case 1:
			outResult->secType = 1;
			sceClibMemcpy_safe(outResult->key, coreRes.wepKey, 65);
			break;
		case 2:
		case 3:
		case 4:
		case 5:
			outResult->secType = 2;
			sceClibMemcpy_safe(outResult->key, coreRes.wpaKey, 65);
			break;
		default:
			ret = (SceInt32)0x80412624u;
			break;
		}
	}
	return ret;
}

/* 0x8117ede0 */
SceInt32 rakurakuNetCtlInitEvents(void)
{
	SceNetCtl_AB1462C5(1);
	SceNetCtl_AB1462C5(2);
	SceNetCtl_AB1462C5(3);
	SceNetCtl_AB1462C5(4);
	SceNetCtl_AB1462C5(5);
	SceNetCtl_AB1462C5(6);
	return 0;
}

/* 0x8117ee0a */
char *rakurakuOsStrncpy(char *dst, const char *src, SceSize n)
{
	return sceClibStrncpy(dst, src, n);
}

/* 0x8117ee12 */
SceInt32 rakurakuOsSocket(const char *name, SceInt32 domain, SceInt32 type, SceInt32 protocol)
{
	return sceNetSocket(name, domain, type, protocol);
}

/* 0x8117ee1a */
SceInt32 rakurakuOsSocketClose(SceInt32 sock)
{
	return sceNetSocketClose(sock);
}

/* 0x8117ee22 */
SceInt32 rakurakuOsSetsockopt(SceInt32 sock, SceInt32 level, SceInt32 optname,
                              const void *optval, SceUInt32 optlen)
{
	return sceNetSetsockopt(sock, level, optname, optval, optlen);
}

/* 0x8117ee3e */
SceInt32 rakurakuOsScanStart(const void *ssids, SceInt32 count)
{
	SceUInt32 opt[14];
	sceClibMemset(opt, 0, sizeof(opt));
	opt[0] = sizeof(opt);
	return SceNetCtl_6A56FC3A(ssids, count, opt);
}

/* 0x8117ee7e */
SceInt32 rakurakuOsExitThread(SceInt32 status)
{
	return SceThreadmgrCoredumpTime_sceKernelExitThread(status);
}

/* 0x8117ee86 */
SceInt32 rakurakuOsWaitThreadEnd(SceUID thid, SceUInt *timeout)
{
	SceInt32 stat;
	return sceKernelWaitThreadEnd(thid, &stat, timeout);
}

/* 0x8117eeb0 */
SceInt32 rakurakuOsDelayThread(SceUInt delayUs)
{
	return sceKernelDelayThread(delayUs);
}

/* 0x8117eeb8 */
SceInt32 rakurakuOsStartThread(SceUID thid, SceSize arglen, void *argp)
{
	return sceKernelStartThread(thid, arglen, argp);
}

/* 0x8117eec0 */
SceUID rakurakuOsCreateThread(const char *name, SceKernelThreadEntry entry,
                              SceInt32 initPriority, SceSize stackSize,
                              SceUInt attr, SceInt32 cpuAffinityMask,
                              const SceKernelThreadOptParam *option)
{
	(void)name;
	(void)cpuAffinityMask;
	return sceKernelCreateThread("SceNetRakuraku", entry, initPriority, stackSize, attr, 0, option);
}

/* 0x8117eee0 */
SceInt64 rakurakuOsGetSystemTime(void)
{
	return (SceInt64)(SceInt32)sceKernelGetSystemTimeWide();
}

/* 0x8117eeea */
SceInt32 rakurakuOsCheckConnected(void)
{
	SceInt32 state;
	SceInt32 ret = SceNetCtl_E8E8DF18(&state);
	if (ret >= 0)
		return (state == 4) ? 0 : -1;
	return ret;
}
