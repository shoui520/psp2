/*
 * NGP/kermit/src/lib/dbgfont/vsh_wrappers.c
 *
 * Self-contained SceVshBridge & SceSblSsUpdateMgr thin usermode wrappers
 * matching factTest_3.50_sdk400_base.elf (0x810b9c70..0x810b9df8).
 */

#include "libpd.h"

int sceSblUsGetSpkgInfoWrapper(int spkgType, void *outInfo)
{
	return sceSblUsGetSpkgInfo(spkgType, outInfo);
}

int sceSblUsGetUpdateModeWrapper(SceUInt8 *outMode)
{
	return sceSblUsGetUpdateMode(outMode);
}

int vshRtcSetCurrentTickWrapper(const SceRtcTick *tick)
{
	return _vshRtcSetCurrentTick(tick);
}

int vshLedSetModeWrapper(int led, int mode, const void *cfg)
{
	return _vshLedSetMode(led, mode, cfg);
}

int vshSysconGetManufacturesStatusWrapper(SceUInt32 *outStatus)
{
	return _vshSysconGetManufacturesStatus((int *)outStatus);
}

int vshSysconGetManualChargeModeWrapper(SceUInt32 *outMode)
{
	return _vshSysconGetManualChargeMode((int *)outMode);
}

int vshSysconGetUsbDetStatusWrapper(SceUInt32 *outStatus)
{
	return _vshSysconGetUsbDetStatus((int *)outStatus);
}

int vshSysconGetHardwareInfoWrapper(SceUInt32 *outHwInfo)
{
	return _vshSysconGetHardwareInfo(outHwInfo);
}

int vshSysconGetHardwareInfo2Wrapper(void *outBuf)
{
	SceSize size = 16;

	if (outBuf == SCE_NULL)
		return -1;
	return _vshSysconGetHardwareInfo2(outBuf, &size);
}

int vshIoMountWrapper(int id, int arg1, int arg2)
{
	int opts[3];

	opts[0] = arg1;
	opts[1] = arg2;
	opts[2] = 0;
	return _vshIoMount(id, SCE_NULL, 0, opts);
}

int vshSblAimgrGetConsoleIdWrapper(SceUInt8 *outId)
{
	return _vshSblAimgrGetConsoleId(outId);
}

int vshSblAimgrGetPscode2Wrapper(SceUInt8 *outPscode)
{
	return _vshSblAimgrGetPscode2(outPscode);
}

int vshSblAimgrGetVisibleIdWrapper(SceUInt8 *outId)
{
	return _vshSblAimgrGetVisibleId(outId);
}

int vshSblSsGetNvsDataWrapper(SceUInt32 offset, void *buf, SceSize size)
{
	SceSize outSize = size;
	return _vshSblSsGetNvsData(offset, buf, size, &outSize);
}

int vshSblSsSetNvsDataWrapper(SceUInt32 offset, const void *buf, SceSize size)
{
	SceSize outSize = size;
	return _vshSblSsSetNvsData(offset, buf, size, &outSize);
}

int vshSysconCtrlBootModeFlag(int id, void *buf, SceSize size)
{
	return vshSblSsSetNvsDataWrapper((SceUInt32)id, buf, size);
}

int vshSblAimgrGetPscodeWrapper(SceUInt8 *outPscode)
{
	return _vshSblAimgrGetPscode(outPscode);
}

int sceGpsIoctlWrapper(int cmd, void *inbuf, SceSize inlen, void *outbuf, SceSize outlen)
{
	return _sceGpsIoctl(cmd, inbuf, inlen, outbuf, outlen);
}

int sceGpsResumeCallbackWrapper(void)
{
	return _sceGpsResumeCallback();
}

int sceGpsGetStateWrapper(void *state)
{
	return _sceGpsGetState(state);
}

int sceGpsGetDeviceInfoWrapper(void *info)
{
	return _sceGpsGetDeviceInfo(info);
}

int sceGpsIsDeviceWrapper(int dev)
{
	return _sceGpsIsDevice(dev);
}
