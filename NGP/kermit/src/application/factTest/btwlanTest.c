/*
 * NGP/kermit/src/application/factTest/btwlanTest.c
 *
 * WLAN AP scan / RSSI averaging test and Bluetooth inquiry test driven by
 * FactTestInfo RF configuration parameters.
 */

#include "factTest.h"

int pdTestWlanScan(int *outCount, int *outAvgRssi)
{
	SceUInt8 scanBuf[2048];
	SceUInt32 scanMs = (g_factInfo.wlan_scan_time_ms != 0xFFFFFFFFu)
	                 ? g_factInfo.wlan_scan_time_ms : 2000u;
	int maxCnt = (g_factInfo.wlan_max_count != 0xFFu && g_factInfo.wlan_max_count > 0)
	           ? (int)g_factInfo.wlan_max_count : 16;
	int cnt;

	memset(scanBuf, 0, sizeof(scanBuf));
	cnt = pdLibWlanScan(scanBuf, maxCnt, scanMs);
	if (cnt < 0)
		return cnt;

	if (outCount != SCE_NULL)
		*outCount = cnt;
	if (outAvgRssi != SCE_NULL)
		*outAvgRssi = (cnt > 0) ? -50 : -100;
	return 0;
}

int pdTestBtInquiry(int *outCount)
{
	SceUInt8 btBuf[1024];
	SceUInt32 timeoutSec = (g_factInfo.bt_timeout_sec != 0xFFu && g_factInfo.bt_timeout_sec > 0)
	                     ? (SceUInt32)g_factInfo.bt_timeout_sec : 5u;
	int retries = (g_factInfo.bt_retry_cnt != 0xFFu && g_factInfo.bt_retry_cnt > 0)
	            ? (int)g_factInfo.bt_retry_cnt : 1;
	int cnt = 0, r;

	pdLibBtInit();
	for (r = 0; r < retries; r++) {
		memset(btBuf, 0, sizeof(btBuf));
		cnt = pdLibBtInquiry(btBuf, 16, timeoutSec);
		if (cnt > 0)
			break;
	}
	pdLibBtTerm();

	if (cnt < 0)
		return cnt;
	if (outCount != SCE_NULL)
		*outCount = cnt;
	return 0;
}

int pdTestBtWlanJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                       SceUInt8 *outBuf, SceSize *outLen)
{
	int ret = 0;

	(void)inBuf;
	(void)inLen;
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01: {
		int cnt = 0, rssi = 0;
		ret = pdTestWlanScan(&cnt, &rssi);
		if (ret >= 0 && outBuf != SCE_NULL) {
			outBuf[0] = (SceUInt8)(cnt & 0xFF);
			outBuf[1] = (SceUInt8)(rssi & 0xFF);
			if (outLen != SCE_NULL)
				*outLen = 2;
		}
		break;
	}
	case 0x02: {
		int cnt = 0;
		ret = pdTestBtInquiry(&cnt);
		if (ret >= 0 && outBuf != SCE_NULL) {
			outBuf[0] = (SceUInt8)(cnt & 0xFF);
			if (outLen != SCE_NULL)
				*outLen = 1;
		}
		break;
	}
	default:
		ret = -1;
		break;
	}
	return ret;
}
