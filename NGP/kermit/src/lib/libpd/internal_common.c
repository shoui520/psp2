/*
 * NGP/kermit/src/lib/libpd/internal_common.c
 *
 * Shared internal helpers for jig commands: software version state,
 * motion device readiness polling, hex parsing, and CRC helpers.
 */

#include "libpd.h"

#define PD_ERR_MOTION_NOT_READY ((int)0x80EE7005)

int sceMotionDevIsReady(void);
int sceMotionDevGetDeviceInfo(void *deviceInfo);

static SceUInt32 s_softVer = 0;

int jigCmdGetSoftVer(SceUInt32 *outVer)
{
	*outVer = s_softVer;
	PD_LOG_DBG("internal_common.c", 37, "jigCmdGetSoftVer, ver=0x%08x\n", s_softVer);
	return SCE_OK;
}

int jigCmdSetSoftVer(SceUInt32 ver)
{
	s_softVer = ver;
	PD_LOG_DBG("internal_common.c", 47, "jigCmdSetSoftVer, s_softVer=0x%08x\n", ver);
	return SCE_OK;
}

int pdInternalGetMotionDeviceInfo(SceUInt32 outInfo[11])
{
	SceUInt32 devInfo[11];
	int tries = 100;
	int ret = 0;

	memset(devInfo, 0xFF, sizeof(devInfo));
	PD_LOG_DBG("internal_common.c", 61, "sizeof(SceMotionDevDeviceInfo) = %d\n", (int)sizeof(devInfo));

	while (tries-- > 0) {
		ret = sceMotionDevIsReady();
		if (ret > 0) {
			ret = sceMotionDevGetDeviceInfo(devInfo);
			if (ret < 0)
				PD_LOG_ERR("internal_common.c", 80, "Get MotionDeviceInfo = 0x%08x\n", ret);
			else
				memcpy(outInfo, devInfo, sizeof(devInfo));
			return ret;
		}
		sceKernelDelayThread(35000);
	}

	if (ret != 0) {
		PD_LOG_ERR("internal_common.c", 70, "sceMotionDevIsReady = 0x%08x\n", ret);
	} else {
		ret = PD_ERR_MOTION_NOT_READY;
		PD_LOG_ERR("internal_common.c", 73, "sceMotionDevIsReadyTimeOut = 0x%08x\n", 0);
	}
	return ret;
}

int pdInternalHexCharToVal(int ch)
{
	if (ch >= 'a' && ch <= 'f')
		return ch - 'a' + 10;
	if (ch >= 'A' && ch <= 'F')
		return ch - 'A' + 10;
	if (ch >= '0' && ch <= '9')
		return ch - '0';
	return -1;
}

int pdInternalCommonCalcCrc16(const SceUInt8 *data, SceSize len)
{
	SceUInt16 crc = 0xFFFFu;
	SceSize i;

	for (i = 0; i < len; ++i) {
		int bit;
		crc ^= (SceUInt16)data[i];
		for (bit = 0; bit < 8; ++bit) {
			if (crc & 1u)
				crc = (SceUInt16)((crc >> 1) ^ 0xA001u);
			else
				crc >>= 1;
		}
	}
	return (int)crc;
}

SceUInt32 pdInternalCommonCalcCrc32(const SceUInt8 *data, SceSize len)
{
	SceUInt32 crc = 0xFFFFFFFFu;
	SceSize i;

	for (i = 0; i < len; ++i) {
		int bit;
		crc ^= (SceUInt32)data[i];
		for (bit = 0; bit < 8; ++bit) {
			if (crc & 1u)
				crc = (crc >> 1) ^ 0xEDB88320u;
			else
				crc >>= 1;
		}
	}
	return ~crc;
}
