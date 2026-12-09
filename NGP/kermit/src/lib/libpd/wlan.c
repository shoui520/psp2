/*
 * NGP/kermit/src/lib/libpd/wlan.c
 *
 * Factory Wi-Fi AP scan, RSSI averaging, and WLAN control over SceWlan & SceNetCtl.
 */

#include "libpd.h"

typedef struct PdWlanScanResult {
	char      ssid[33];
	SceUInt8  bssid[6];
	SceInt8   rssi;
	SceUInt8  channel;
	SceUInt8  security;
} PdWlanScanResult;

int pdLibWlanSetPower(int on)
{
	int cfg = on ? 1 : 0;
	return sceWlanSetConfiguration(&cfg);
}

int pdLibWlanScan(void *outList, int maxCount, SceUInt32 scanTimeMs)
{
	int ret;
	SceUInt8 ifList[256];

	if (outList == SCE_NULL || maxCount <= 0)
		return SCE_PD_ERROR_INVALID_ARG;

	memset(outList, 0, (size_t)maxCount * sizeof(PdWlanScanResult));
	memset(ifList, 0, sizeof(ifList));

	ret = sceNetSyscallGetIfList(ifList, sizeof(ifList));
	if (ret < 0)
		PD_LOG_ERR("wlan.c", 180, "sceNetSyscallGetIfList() failed: 0x%08x\n", ret);

	if (scanTimeMs > 0)
		sceKernelDelayThread(scanTimeMs * 1000u);
	return SCE_OK;
}
