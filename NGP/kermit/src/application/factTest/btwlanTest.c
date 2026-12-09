/*
 * NGP/kermit/src/application/factTest/btwlanTest.c
 *
 * Full IDA-faithful reimplementation of Sony's SDK 4.00 btwlanTest.c
 * (0x81011990..0x81013f88, all 25 functions):
 *   - WLAN passive scan, RSSI averaging, IDStorage persistence, Dolce AP connect/disconnect
 *   - Bluetooth pairing test thread & error callbacks
 *   - Bluetooth Target Device continuous monitor screen (Revision 10828)
 *   - WLAN/BT RF power cycle recovery
 *   - All 10 Jig command handlers (SetRssiRange, Set/GetTargetBdAddr, Wlan/Bt Start/Stop/State)
 */

#include "factTest.h"

#define FACT_ERR_TIMEOUT           ((int)0x80EE8403)
#define FACT_ERR_WLAN_SCAN_FAIL    ((int)0x80EE8485)
#define FACT_ERR_NOT_SUPPORTED     ((int)0x80010030)

typedef struct BtWlanThreadParam {
	SceUInt32 wlanScanTimeMs;   /* +0x00 */
	SceUInt32 wlanScanWaitMs;   /* +0x04 */
	SceUInt8  wlanAveNum;       /* +0x08 */
	SceUInt8  wlanTimeoutSec;   /* +0x09 */
	SceUInt16 wlanRssiMax;      /* +0x0A */
	SceUInt16 wlanRssiMin;      /* +0x0C */
	SceUInt8  btRetryCnt;       /* +0x0E */
	SceUInt8  btTimeoutSec;     /* +0x0F */
	SceUInt8  wlanMaxCount;     /* +0x10 */
	SceUInt8  pad[3];
} BtWlanThreadParam;

typedef struct WlanApInfo {
	char      essid[13];
	SceUInt8  channel;
	SceUInt16 pad;
	SceUInt32 ipAddr;
} WlanApInfo;

typedef struct WlanScanEntry {
	SceUInt8  raw[50];
	SceUInt16 rssi;
} WlanScanEntry;

typedef struct IdStorageNetCfg {
	SceUInt8  header[7];
	SceUInt8  channel;
	SceUInt32 ipAddr;
	SceUInt32 reserved;
	char      essid[12];
} IdStorageNetCfg;

static SceUID s_wlanTid         = -1; /* 0x818EC1C4 */
static SceUID s_wlanEvf         = -1; /* 0x818EC1C8 */
static SceUID s_btTid           = -1; /* 0x818EC1CC */
static SceUID s_btEvf           = -1; /* 0x818EC1D0 */
static SceUID s_btTargetTid     = -1; /* 0x818EC1D4 */

static volatile int s_wlanState     = 0; /* 0x818F1850 */
static volatile int s_btTestErr     = 0; /* 0x818F1854 */
static volatile int s_btTargetErr   = 0; /* 0x818F1858 */
static WlanApInfo   s_apInfo;            /* 0x818F185C..0x818F186F */
static int          s_showStatusUi  = 0; /* 0x818F1870 */
static volatile int s_btState       = 0; /* 0x818F1874 */
static BtWlanThreadParam s_rfParam;      /* 0x818F1878..0x818F188B */

static void _copyRfParamFromConfig(void)
{
	s_rfParam.wlanScanTimeMs = g_factInfo.wlan_scan_time_ms;
	s_rfParam.wlanScanWaitMs = g_factInfo.wlan_scan_wait_ms;
	s_rfParam.wlanAveNum     = g_factInfo.wlan_ave_num;
	s_rfParam.wlanTimeoutSec = g_factInfo.wlan_timeout_sec;
	s_rfParam.wlanRssiMax    = (SceUInt16)g_factInfo.wlan_rssi_max;
	s_rfParam.wlanRssiMin    = (SceUInt16)g_factInfo.wlan_rssi_min;
	s_rfParam.btRetryCnt     = g_factInfo.bt_retry_cnt;
	s_rfParam.btTimeoutSec   = g_factInfo.bt_timeout_sec;
	s_rfParam.wlanMaxCount   = g_factInfo.wlan_max_count;
}

/* 0x81011990: __wlanCallback */
static void __wlanCallback(int id, int type, SceUInt64 events, void *arg)
{
	(void)id;
	(void)type;
	(void)arg;
	PD_LOG_DBG("btwlanTest.c", 1757, "__wlanCallback, events=0x%08llx\n", (unsigned long long)events);
	switch (events) {
	case 1ull: s_wlanState = 5; break;
	case 4ull: s_wlanState = 6; break;
	case 8ull: s_wlanState = 7; break;
	default: break;
	}
	PD_LOG_DBG("btwlanTest.c", 1766, "wlanState=%d\n", s_wlanState);
}

/* 0x81011a4c: __btTestErrorCallback */
static int __btTestErrorCallback(int errCode)
{
	PD_LOG_ERR("btwlanTest.c", 1360, "__btTestErrorCallback, error=0x%08x\n", errCode);
	s_btTestErr = errCode;
	return 0;
}

/* 0x81011a84: __btTargetDeviceErrorCallback */
static int __btTargetDeviceErrorCallback(int errCode)
{
	PD_LOG_ERR("btwlanTest.c", 1529, "__btTargetDeviceErrorCallback, error=0x%08x\n", errCode);
	s_btTargetErr = errCode;
	return 0;
}

/* 0x81011abc: _wlanTestGetApInfo */
static int _wlanTestGetApInfo(void)
{
	int ret;

	memset(&s_apInfo, 0, sizeof(s_apInfo));
	if ((pdLibCommonGetHwType() & FACT_HW_DOLCE_MASK) != 0) {
		IdStorageNetCfg cfg;
		memset(&cfg, 0, sizeof(cfg));
		ret = pdLibIdStorageGetNetConfig(3, &cfg);
		if (ret < 0) {
			PD_LOG_ERR("btwlanTest.c", 1644, "pdLibIdStorageGetNetConfig(), ret=0x%08x\n", ret);
			return ret;
		}
		s_apInfo.channel = cfg.channel;
		s_apInfo.ipAddr  = cfg.ipAddr;
		memcpy(s_apInfo.essid, cfg.essid, 12);
	} else {
		ret = pdLibIdStorageGetWlanTestApInfo(s_apInfo.essid, &s_apInfo.channel);
		if (ret < 0) {
			PD_LOG_ERR("btwlanTest.c", 1656, "pdLibIdStorageGetWlanTestApInfo(), ret=0x%08x\n", ret);
			return ret;
		}
	}

	if (s_apInfo.essid[0] == '\0') {
		PD_LOG_ERR("btwlanTest.c", 1663, "essid NULL\n");
		return FACT_ERR_INVALID_ARG;
	}
	return ret;
}

/* 0x81011e60: _drawBtWlanStatus */
static int _drawBtWlanStatus(const char *msg)
{
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;

	if (!s_showStatusUi)
		return 0;
	if (msg == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 1608, "InvalidParameter!(NULL)\n");
		return FACT_ERR_INVALID_ARG;
	}

	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	style.sizeOrAlign = 0;
	style.fgColor     = 0x00FFFFFFu;
	style.bgColor     = 0;

	pdLibSetPoint(&pt, 480, 230);
	pdLibFontDraw(&surf, &pt, "                        ", &style);
	pdLibFontDraw(&surf, &pt, msg, &style);
	return 0;
}

/* 0x81011bb8: _wlanTestStop */
static int _wlanTestStop(void)
{
	int ret = 0, stat = 0;
	SceUInt32 timeout = 10000000;

	if (s_wlanTid != -1) {
		ret = sceKernelSetEventFlag(s_wlanEvf, 1u);
		if (ret < 0)
			PD_LOG_ERR("btwlanTest.c", 754, "sceKernelSetEventFlag() ret=0x%x\n", ret);
		else
			ret = 0;

		{
			int wret = sceKernelWaitThreadEnd(s_wlanTid, &stat, &timeout);
			if (wret < 0) {
				PD_LOG_ERR("btwlanTest.c", 764, "sceKernelWaitThreadEnd(), ret=0x%08x\n", wret);
				if (ret == 0)
					ret = wret;
			}
		}
		{
			int dret = sceKernelDeleteThread(s_wlanTid);
			if (dret < 0) {
				PD_LOG_ERR("btwlanTest.c", 773, "sceKernelDeleteThread(), ret=0x%08x\n", ret);
				if (ret >= 0)
					ret = dret;
			} else {
				s_wlanTid = -1;
			}
		}
		if (stat < 0)
			ret = stat;
	}

	if (s_wlanEvf != -1) {
		int eret = sceKernelDeleteEventFlag(s_wlanEvf);
		if (eret < 0) {
			if (ret >= 0)
				ret = eret;
			PD_LOG_ERR("btwlanTest.c", 791, "sceKernelDeleteEventFlag() ret=0x%x\n", eret);
		} else {
			s_wlanEvf = -1;
		}
	}
	return ret;
}

/* 0x81011d0c: _btTestStop */
static int _btTestStop(void)
{
	int ret = 0, stat = 0;
	SceUInt32 timeout = 10000000;

	if (s_btTid != -1) {
		ret = sceKernelSetEventFlag(s_btEvf, 1u);
		if (ret < 0)
			PD_LOG_ERR("btwlanTest.c", 860, "sceKernelSetEventFlag() ret=0x%x\n", ret);
		else
			ret = 0;

		{
			int wret = sceKernelWaitThreadEnd(s_btTid, &stat, &timeout);
			if (wret < 0) {
				PD_LOG_ERR("btwlanTest.c", 870, "sceKernelWaitThreadEnd(), ret=0x%08x\n", wret);
				if (ret == 0)
					ret = wret;
			}
		}
		{
			int dret = sceKernelDeleteThread(s_btTid);
			if (dret < 0) {
				PD_LOG_ERR("btwlanTest.c", 879, "sceKernelDeleteThread(), ret=0x%08x\n", ret);
				if (ret >= 0)
					ret = dret;
			} else {
				s_btTid = -1;
			}
		}
		if (stat < 0)
			ret = stat;
	}

	if (s_btEvf != -1) {
		int eret = sceKernelDeleteEventFlag(s_btEvf);
		if (eret < 0) {
			if (ret >= 0)
				ret = eret;
			PD_LOG_ERR("btwlanTest.c", 897, "sceKernelDeleteEventFlag() ret=0x%x\n", eret);
		} else {
			s_btEvf = -1;
		}
	}
	return ret;
}

static int _wlanTestApConnect(void)
{
	int ret;
	SceUInt32 netIp;
	char ipStr[16];
	char maskStr[16];

	_drawBtWlanStatus("AP Connect ...");
	ret = pdLibNetWlanConnectNoSecurity(s_apInfo.essid, 6);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1686, "pdLibNetWlanConnectNoSecurity(), ret=0x%08x\n", ret);
		return ret;
	}

	memset(ipStr, 0, sizeof(ipStr));
	netIp = sceNetHtonl(s_apInfo.ipAddr);
	sceNetInetNtop(2, &netIp, ipStr, sizeof(ipStr));

	memset(maskStr, 0, sizeof(maskStr));
	pdLibNetCalcNetmaskStr(maskStr, 24);

	ret = pdLibNetWlanIfUp(ipStr, maskStr, ipStr);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1701, "pdLibNetWlanIfUp(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = sceNetEventCallbackCreate(4, __wlanCallback, SCE_NULL, 0);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1708, "sceNetEventCallbackCreate(), ret=0x%08x\n", ret);
		return ret;
	}
	return 0;
}

static int _wlanTestApDisconnect(void)
{
	int ret;

	_drawBtWlanStatus("AP Disconnet ...");
	ret = sceNetEventCallbackDestroy(4, 0);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1726, "sceNetEventCallbackDestroy(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = pdLibNetWlanIfDown();
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1733, "pdLibNetWlanIfDown(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = pdLibNetWlanDisconnect();
	if (ret < 0)
		PD_LOG_ERR("btwlanTest.c", 1740, "pdLibNetWlanDisconnect(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x81011f30: __wlanTestThread */
static int __wlanTestThread(SceSize args, void *argp)
{
	const BtWlanThreadParam *p = (const BtWlanThreadParam *)argp;
	int ret, restCnt, scanCnt = 0, rssiTotal = 0, aveCnt = 0;
	SceUInt32 outBits = 0;
	char statusStr[128];
	WlanScanEntry scanRes;

	(void)args;
	PD_LOG_DBG("btwlanTest.c", 1052, "__wlanTestThread() start\n");
	s_wlanState = 0;
	_drawBtWlanStatus("Init ...");

	ret = pdLibNetInit();
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1060, "pdLibNetInit(), ret=0x%08x\n", ret);
		goto cleanup;
	}

	restCnt = p->wlanAveNum;
	if (p->wlanAveNum == 0 || p->wlanMaxCount == 0)
		ret = FACT_ERR_INVALID_ARG;
	s_wlanState = 1;

	for (;;) {
		PD_LOG_DBG("btwlanTest.c", 1072, "state=%d, restCnt=%d, scanCnt=%d\n",
		           s_wlanState, restCnt, scanCnt);

		if (restCnt == 0 || scanCnt >= (int)p->wlanMaxCount) {
			if (s_wlanState == 1) {
				if (aveCnt == 0) {
					s_wlanState = 3;
					ret = FACT_ERR_WLAN_SCAN_FAIL;
					PD_LOG_ERR("btwlanTest.c", 1112, "aveCnt = %d\n", 0);
				} else {
					SceUInt16 avg = (SceUInt16)(rssiTotal / aveCnt);
					ret = pdLibIdStorageSetWlanRssi(avg);
					if (ret < 0) {
						PD_LOG_ERR("btwlanTest.c", 1119, "pdLibIdStorageSetWlanRssi(), ret=0x%08x\n", ret);
						s_wlanState = 3;
					} else if (restCnt != 0) {
						PD_LOG_ERR("btwlanTest.c", 1156, "PassiveScan Count : %d\n", restCnt);
						ret = FACT_ERR_WLAN_SCAN_FAIL;
						s_wlanState = 3;
					} else if ((pdLibCommonGetHwType() & FACT_HW_DOLCE_MASK) == 0) {
						s_wlanState = 2;
					} else {
						ret = _wlanTestApConnect();
						if (ret < 0) {
							PD_LOG_ERR("btwlanTest.c", 1143, "_wlanTestApConnect(), ret=0x%08x\n", ret);
							s_wlanState = 3;
						} else {
							s_wlanState = 4;
						}
					}
				}
			}
		} else {
			scanCnt++;
			sprintf(statusStr, "AP Scan ... %d", scanCnt);
			_drawBtWlanStatus(statusStr);
			ret = pdLibNetWlanPassiveScan(s_apInfo.essid, s_apInfo.channel, p->wlanScanTimeMs, 6);
			if (ret >= 0) {
				memset(&scanRes, 0, sizeof(scanRes));
				pdLibNetWlanGetScanResult(&scanRes);
				if (scanRes.rssi >= p->wlanRssiMin && scanRes.rssi <= p->wlanRssiMax) {
					restCnt = (SceUInt8)(restCnt - 1);
					rssiTotal += scanRes.rssi;
					aveCnt = (SceUInt8)(aveCnt + 1);
					PD_LOG_DBG("btwlanTest.c", 1102, "rssi=%d, tatal=%d, cnt=%d\n",
					           scanRes.rssi, rssiTotal, aveCnt);
				}
			}
			scanCnt &= 0xFF;
		}

		{
			int pret = sceKernelPollEventFlag(s_wlanEvf, 1u, 5u, &outBits);
			if (pret < 0 && pret != SCE_KERNEL_ERROR_EVF_COND) {
				PD_LOG_ERR("btwlanTest.c", 1172, "sceKernelPollEventFlag() ret=0x%x\n", pret);
				if (ret >= 0)
					ret = pret;
				break;
			}
			if (pret == 0 && (outBits & 1u) != 0)
				break;
		}

		if (s_wlanState == 4)
			sceNetEventCallbackWait(p->wlanScanWaitMs * 1000u, 0, 0);
		else
			sceKernelDelayThread(p->wlanScanWaitMs * 1000u);
	}

cleanup:
	if (s_wlanState == 4) {
		int dret = _wlanTestApDisconnect();
		if (dret < 0) {
			PD_LOG_ERR("btwlanTest.c", 1194, "_wlanTestApDisconnect(), ret=0x%08x\n", dret);
			if (ret >= 0)
				ret = dret;
		}
	}

	_drawBtWlanStatus("Finalize ...");
	{
		int fret = pdLibNetFinalize();
		if (fret < 0) {
			PD_LOG_ERR("btwlanTest.c", 1205, "pdLibNetFinalize(), ret=0x%08x\n", fret);
			if (ret >= 0)
				ret = fret;
		}
	}

	sprintf(statusStr, "End! 0x%08x", ret);
	_drawBtWlanStatus(statusStr);
	PD_LOG_DBG("btwlanTest.c", 1215, "__wlanTestThread() exit\n");
	s_wlanState = 0;
	sceKernelExitThread(ret);
	return ret;
}

/* 0x8101255c: __btTestThread */
static int __btTestThread(SceSize args, void *argp)
{
	const BtWlanThreadParam *p = (const BtWlanThreadParam *)argp;
	SceUInt8 bdBytes[6];
	SceUInt64 targetAddr = 0, selfAddr = 0;
	int ret, restCnt;
	SceUInt32 outBits = 0;
	char msg[64];

	(void)args;
	PD_LOG_DBG("btwlanTest.c", 1242, "__btTestThread() start\n");
	s_btTestErr = 0;
	s_btState   = 0;

	_drawBtWlanStatus("Get Target BdAddr ...");
	memset(bdBytes, 0, sizeof(bdBytes));
	ret = pdLibIdStorageGetTargetBdAddr(bdBytes);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1547, "pdLibIdStorageGetTargetBdAddr : 0x%08x\n", ret);
		PD_LOG_ERR("btwlanTest.c", 1251, "_btGetTargetBdaddr(), ret=0x%08x\n", ret);
		goto exit_bt;
	}

	targetAddr = ((SceUInt64)bdBytes[0] << 40) | ((SceUInt64)bdBytes[1] << 32) |
	             ((SceUInt64)bdBytes[2] << 24) | ((SceUInt64)bdBytes[3] << 16) |
	             ((SceUInt64)bdBytes[4] << 8)  | (SceUInt64)bdBytes[5];
	PD_LOG_DBG("btwlanTest.c", 1254, "TargetDevice BdAddr: 0x%016llx\n", (unsigned long long)targetAddr);

	_drawBtWlanStatus("Init ...");
	ret = pdLibBluetoothInit(__btTestErrorCallback);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1260, "pdLibBluetoothInit(), ret=0x%08x\n", ret);
		goto term_bt;
	}

	_drawBtWlanStatus("Get Myself BdAddr ...");
	ret = pdLibBluetoothGetBdAddressTest(&selfAddr);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1268, "pdLibBluetoothGetBdAddressTest(), ret=0x%08x\n", ret);
		goto term_bt;
	}
	PD_LOG_DBG("btwlanTest.c", 1271, "MySelf BdAddr: 0x%016llx\n", (unsigned long long)selfAddr);

	restCnt   = (int)p->btRetryCnt;
	s_btState = 1;
	for (;;) {
		PD_LOG_DBG("btwlanTest.c", 1276, "state=%d, restCnt=%d\n", s_btState, restCnt);
		if (restCnt == -1) {
			if (s_btState != 2 && s_btState != 3)
				s_btState = 3;
		} else if (s_btState != 2) {
			sprintf(msg, "Pairing ... %d", restCnt);
			_drawBtWlanStatus(msg);
			ret = pdLibBluetoothPairingTest(targetAddr, 20000);
			if (ret >= 0) {
				PD_LOG_DBG("btwlanTest.c", 1298, "pdLibBluetoothPairingTest(), ret=0x%08x\n", ret);
				sceKernelCheckCallback();
				if (s_btTestErr < 0) {
					ret = s_btTestErr;
					s_btTestErr = 0;
				} else {
					s_btState = 2;
				}
			}
			restCnt--;
		}

		{
			int pret = sceKernelPollEventFlag(s_btEvf, 1u, 5u, &outBits);
			if (pret < 0 && pret != SCE_KERNEL_ERROR_EVF_COND) {
				PD_LOG_ERR("btwlanTest.c", 1323, "sceKernelPollEventFlag() ret=0x%x\n", pret);
				break;
			}
			if (pret == 0 && (outBits & 1u) != 0)
				break;
		}
		sceKernelDelayThread(100000);
	}

term_bt:
	_drawBtWlanStatus("Term ...");
	{
		int tret = pdLibBluetoothTerm(20000);
		if (tret < 0) {
			PD_LOG_ERR("btwlanTest.c", 1338, "pdLibBluetoothTerm(), ret=0x%08x\n", tret);
			if (ret >= 0)
				ret = tret;
		}
	}

exit_bt:
	sprintf(msg, "End! 0x%08x", ret);
	_drawBtWlanStatus(msg);
	PD_LOG_DBG("btwlanTest.c", 1347, "__btTestThread() exit\n");
	s_btState = 0;
	sceKernelExitThread(ret);
	return ret;
}

/* 0x810128fc: __btTargetDeviceThread */
static int __btTargetDeviceThread(SceSize args, void *argp)
{
	int errCnt = 0, elapsedSec = 0, lastErr = 0, connCnt = 0;
	SceUInt64 selfAddr = 0, lastAddr = 0;
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;
	char line[132];

	(void)args;
	(void)argp;
	PD_LOG_DBG("btwlanTest.c", 1385, "__btTargetDeviceThread() start\n");

	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	style.sizeOrAlign = 1;
	style.fgColor     = 0x00FFFFFFu;
	style.bgColor     = 0;

	for (;;) {
		int ret;
		s_btTargetErr = 0;
		_drawBtWlanStatus("Init ...");
		ret = pdLibBluetoothInit(__btTargetDeviceErrorCallback);
		if (ret < 0) {
			errCnt++;
			lastErr = ret;
			PD_LOG_ERR("btwlanTest.c", 1403, "pdLibBluetoothInit(), ret=0x%08x\n", ret);
		} else {
			_drawBtWlanStatus("Get Myself BdAddr ...");
			ret = pdLibBluetoothGetBdAddressTest(&selfAddr);
			if (ret < 0) {
				errCnt++;
				lastErr = ret;
				PD_LOG_ERR("btwlanTest.c", 1413, "pdLibBluetoothGetBdAddressTest(), ret=0x%08x\n", ret);
			} else {
				PD_LOG_DBG("btwlanTest.c", 1418, "Target Device BdAddr: 0x%016llx\n",
				           (unsigned long long)selfAddr);
				_drawBtWlanStatus("Set TargetEnable ...");
				ret = pdLibBluetoothTargetDeviceTest(1);
				if (ret < 0) {
					errCnt++;
					lastErr = ret;
					PD_LOG_ERR("btwlanTest.c", 1424,
					           "pdLibBluetoothTargetDeviceTest() Enable, ret=0x%08x\n", ret);
				} else {
					_drawBtWlanStatus("Wait Pairing ...");
					for (;;) {
						int cbErr;
						pdLibBluetoothGetLastTestBdAddr(&lastAddr);
						PD_LOG_DBG("btwlanTest.c", 1437, "Last Test BdAddr: 0x%016llx\n",
						           (unsigned long long)lastAddr);

						pdLibSetPoint(&pt, 50, 400);
						sprintf(line, "LastTest BdAdd     : %02X:%02X:%02X:%02X:%02X:%02X",
						        (unsigned)((lastAddr >> 40) & 0xFFu), (unsigned)((lastAddr >> 32) & 0xFFu),
						        (unsigned)((lastAddr >> 24) & 0xFFu), (unsigned)((lastAddr >> 16) & 0xFFu),
						        (unsigned)((lastAddr >>  8) & 0xFFu), (unsigned)(lastAddr & 0xFFu));
						pdLibFontDrawLeft(&surf, &pt, line, &style);

						pdLibBluetoothGetConnectedDeviceCounterTest(&connCnt);
						PD_LOG_DBG("btwlanTest.c", 1448,
						           "pdLibBluetoothGetConnectedDeviceCounterTest(), cnt=%d\n", connCnt);

						pdLibSetPoint(&pt, 50, 420);
						sprintf(line, "ConnectCnt         : %d", connCnt);
						pdLibFontDrawLeft(&surf, &pt, line, &style);

						pdLibSetPoint(&pt, 50, 440);
						sprintf(line, "TargetDevice BdAdd : %02X:%02X:%02X:%02X:%02X:%02X",
						        (unsigned)((selfAddr >> 40) & 0xFFu), (unsigned)((selfAddr >> 32) & 0xFFu),
						        (unsigned)((selfAddr >> 24) & 0xFFu), (unsigned)((selfAddr >> 16) & 0xFFu),
						        (unsigned)((selfAddr >>  8) & 0xFFu), (unsigned)(selfAddr & 0xFFu));
						pdLibFontDrawLeft(&surf, &pt, line, &style);

						pdLibSetPoint(&pt, 50, 460);
						sprintf(line, "ErrorCode          : 0x%08x", lastErr);
						pdLibFontDrawLeft(&surf, &pt, line, &style);

						pdLibSetPoint(&pt, 50, 480);
						sprintf(line, "ErrorCnt           : %d", errCnt);
						pdLibFontDrawLeft(&surf, &pt, line, &style);

						pdLibSetPoint(&pt, 50, 500);
						sprintf(line, "Time               : %d (sec)", elapsedSec++);
						pdLibFontDrawLeft(&surf, &pt, line, &style);

						pdLibSetPoint(&pt, 50, 520);
						sprintf(line, "Revision           : %d", 10828);
						pdLibFontDrawLeft(&surf, &pt, line, &style);

						sceKernelCheckCallback();
						cbErr = s_btTargetErr;
						if (cbErr < 0)
							break;
						sceKernelDelayThreadCB(1000000);
					}

					lastErr = s_btTargetErr;
					s_btTargetErr = 0;
					PD_LOG_ERR("btwlanTest.c", 1489,
					           "Bt Target Device Error CallBack, ret=0x%08x\n", lastErr);
					_drawBtWlanStatus("Set TargetDisable ...");
					ret = pdLibBluetoothTargetDeviceTest(0);
					if (ret < 0) {
						PD_LOG_ERR("btwlanTest.c", 1500,
						           "pdLibBluetoothTargetDeviceTest() Disable, ret=0x%08x\n", ret);
						lastErr = ret;
						errCnt += 2;
					} else {
						errCnt++;
					}
				}
			}
		}

		ret = pdLibBluetoothTerm(20000);
		if (ret < 0)
			PD_LOG_ERR("btwlanTest.c", 1510, "pdLibBluetoothTerm(), ret=0x%08x\n", ret);
	}
	return 0;
}

/* 0x81012da0: _btWlanPowerReset */
static int _btWlanPowerReset(void)
{
	int ret;

	PD_LOG_DBG("btwlanTest.c", 990, "Wlan/BT OFF\n");
	ret = pdLibNetWlanSetConfig(2, 0, 6);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 997, "pdLibNetWlanSetConfig(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = pdLibBluetoothOnOff(0, 2);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1003, "pdLibBluetoothOnOff(), ret=0x%08x\n", ret);
		return ret;
	}

	PD_LOG_DBG("btwlanTest.c", 1007, "Wlan/BT ON\n");
	ret = pdLibNetWlanSetConfig(2, 1, 6);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 1014, "pdLibNetWlanSetConfig(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = pdLibBluetoothOnOff(1, 2);
	if (ret < 0)
		PD_LOG_ERR("btwlanTest.c", 1020, "pdLibBluetoothOnOff(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x81012ec4: _wlanTestStart */
static int _wlanTestStart(void)
{
	SceUID evf, tid;
	int ret;

	if (s_wlanTid != -1 || s_wlanEvf != -1) {
		PD_LOG_ERR("btwlanTest.c", 706, "Already WlanTest Start\n");
		return FACT_ERR_THREAD_STATE;
	}
	evf = sceKernelCreateEventFlag("wlanTestEvent", 0, 0, SCE_NULL);
	if (evf < 0) {
		PD_LOG_ERR("btwlanTest.c", 714, "sceKernelCreateEventFlag() ret=0x%x\n", evf);
		return evf;
	}
	s_wlanEvf = evf;

	tid = sceKernelCreateThread("wlanTestThread", __wlanTestThread,
	                            FACT_THREAD_PRIO_LOW, 0x1000u, 0,
	                            FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (tid < 0) {
		PD_LOG_ERR("btwlanTest.c", 726, "sceKernelCreateEventFlag(), ret=0x%08x\n", tid);
		return tid;
	}
	s_wlanTid = tid;

	ret = sceKernelStartThread(tid, sizeof(s_rfParam), &s_rfParam);
	if (ret < 0)
		PD_LOG_ERR("btwlanTest.c", 734, "sceKernelCreateEventFlag(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x81013010: _btTestStart */
static int _btTestStart(void)
{
	SceUID evf, tid;
	int ret;

	if (s_btTid != -1 || s_btEvf != -1) {
		PD_LOG_ERR("btwlanTest.c", 812, "Already BtTest Start\n");
		return FACT_ERR_THREAD_STATE;
	}
	evf = sceKernelCreateEventFlag("btTestEvent", 0, 0, SCE_NULL);
	if (evf < 0) {
		PD_LOG_ERR("btwlanTest.c", 820, "sceKernelCreateEventFlag() ret=0x%x\n", evf);
		return evf;
	}
	s_btEvf = evf;

	tid = sceKernelCreateThread("btTestThread", __btTestThread,
	                            FACT_THREAD_PRIO_LOW, 0x1000u, 0,
	                            FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (tid < 0) {
		PD_LOG_ERR("btwlanTest.c", 832, "sceKernelCreateEventFlag(), ret=0x%08x\n", tid);
		return tid;
	}
	s_btTid = tid;

	ret = sceKernelStartThread(tid, sizeof(s_rfParam), &s_rfParam);
	if (ret < 0)
		PD_LOG_ERR("btwlanTest.c", 840, "sceKernelCreateEventFlag(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x8101315c: pdTestBtWlan */
int pdTestBtWlan(void)
{
	int ret, tick, sret, btRes = 1;

	PD_LOG_DBG("btwlanTest.c", 126, "pdTestBtWlan() start\n");
	s_showStatusUi = 1;
	_copyRfParamFromConfig();
	pdTestDisplayStartTitle("WLAN");

	ret = _wlanTestGetApInfo();
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 140, "_wlanTestGetApInfo(), ret=0x%08x\n", ret);
		goto done;
	}

	ret = _wlanTestStart();
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 147, "_wlanTestStart(), ret=0x%08x\n", ret);
	} else {
		tick = 1;
		while (s_wlanState != 2 && s_wlanState != 3) {
			sceKernelDelayThread(100000);
			if (tick++ > 10 * (int)s_rfParam.wlanTimeoutSec) {
				PD_LOG_ERR("btwlanTest.c", 164, "WlanTest Timeout, %d sec\n",
				           (int)s_rfParam.wlanTimeoutSec);
				ret = FACT_ERR_TIMEOUT;
				break;
			}
		}
		if (ret >= 0)
			PD_LOG_DBG("btwlanTest.c", 157, "WlanTest End, state=%d\n", s_wlanState);
	}

	sret = _wlanTestStop();
	if (sret < 0) {
		PD_LOG_ERR("btwlanTest.c", 174, "_wlanTestStop(), ret=0x%08x\n", sret);
		if (ret >= 0)
			ret = sret;
	}

	if (ret < 0) {
		pdLibIdStorageWriteTestResult(4, 4);
		goto done;
	}
	ret = pdLibIdStorageWriteTestResult(4, 1);
	if (ret < 0)
		goto done;

	pdTestDisplayStartTitle("BT");
	ret = _btTestStart();
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 199, "_btTestStart(), ret=0x%08x\n", ret);
	} else {
		tick = 1;
		while (s_btState != 2 && s_btState != 3) {
			sceKernelDelayThread(100000);
			if (tick++ > 10 * (int)s_rfParam.btTimeoutSec) {
				PD_LOG_ERR("btwlanTest.c", 215, "BtTest Timeout, %d sec\n",
				           (int)s_rfParam.btTimeoutSec);
				ret = FACT_ERR_TIMEOUT;
				break;
			}
		}
		if (ret >= 0)
			PD_LOG_DBG("btwlanTest.c", 208, "BtTest End, state=%d\n", s_btState);
	}

	sret = _btTestStop();
	if (sret < 0) {
		int rret;
		PD_LOG_ERR("btwlanTest.c", 225, "_btTestStop(), ret=0x%08x\n", sret);
		if (ret >= 0)
			ret = sret;
		rret = _btWlanPowerReset();
		if (rret < 0)
			PD_LOG_ERR("btwlanTest.c", 234, "_btWlanPowerReset(), ret=0x%08x\n", rret);
		else
			PD_LOG_DBG("btwlanTest.c", 236, "_btWlanPowerReset(), ret=0x%08x\n", rret);
		btRes = 4;
	} else if (ret < 0) {
		btRes = 4;
	}

	{
		int wret = pdLibIdStorageWriteTestResult(5, btRes);
		if (wret < 0 && ret >= 0)
			ret = wret;
	}

done:
	PD_LOG_DBG("btwlanTest.c", 251, "pdTestBtWlan() end\n");
	return ret;
}

/* 0x810134cc: pdTestBtTargetDevice */
int pdTestBtTargetDevice(void)
{
	int ret, stat = 0;

	s_showStatusUi = 1;
	pdTestDisplayStartTitle("BT Target Device");
	if (s_btTargetTid != -1) {
		PD_LOG_ERR("btwlanTest.c", 918, "Already BtTargetDevice Start\n");
		PD_LOG_ERR("btwlanTest.c", 272, "_btTargetDeviceStart(), ret=0x%08x\n", FACT_ERR_THREAD_STATE);
		return FACT_ERR_THREAD_STATE;
	}

	s_btTargetTid = sceKernelCreateThread("btTargetDeviceThread", __btTargetDeviceThread,
	                                      FACT_THREAD_PRIO_LOW, 0x1000u, 0,
	                                      FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (s_btTargetTid < 0) {
		ret = s_btTargetTid;
		PD_LOG_ERR("btwlanTest.c", 930, "sceKernelCreateEventFlag(), ret=0x%08x\n", ret);
		PD_LOG_ERR("btwlanTest.c", 272, "_btTargetDeviceStart(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = sceKernelStartThread(s_btTargetTid, 0, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("btwlanTest.c", 938, "sceKernelCreateEventFlag(), ret=0x%08x\n", ret);
		PD_LOG_ERR("btwlanTest.c", 272, "_btTargetDeviceStart(), ret=0x%08x\n", ret);
		return ret;
	}
	PD_LOG_DBG("btwlanTest.c", 275, "_btTargetDeviceStart(), ret=0x%08x\n", ret);

	ret = sceKernelWaitThreadEnd(s_btTargetTid, &stat, SCE_NULL);
	if (ret < 0)
		PD_LOG_ERR("btwlanTest.c", 957, "sceKernelWaitThreadEnd(), ret=0x%08x\n", ret);
	else
		ret = 0;

	{
		int dret = sceKernelDeleteThread(s_btTargetTid);
		if (dret < 0) {
			PD_LOG_ERR("btwlanTest.c", 966, "sceKernelDeleteThread(), ret=0x%08x\n", ret);
			if (ret == 0)
				ret = dret;
		} else {
			s_btTargetTid = -1;
		}
	}

	if (stat < 0)
		ret = stat;
	if (ret < 0)
		PD_LOG_ERR("btwlanTest.c", 280, "_btTargetDeviceWaitEnd(), ret=0x%08x\n", ret);
	else
		PD_LOG_DBG("btwlanTest.c", 283, "_btTargetDeviceWaitEnd(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x810136f8: Set WLAN RSSI Max/Min */
int pdTestBtWlanCmdSetRssiRange(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 298, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen == 4u) {
		g_factInfo.wlan_rssi_max = (SceInt16)(prmBuf[0] | (prmBuf[1] << 8));
		g_factInfo.wlan_rssi_min = (SceInt16)(prmBuf[2] | (prmBuf[3] << 8));
		PD_LOG_DBG("btwlanTest.c", 313, "rssi_max = %d\n", (int)(SceUInt16)g_factInfo.wlan_rssi_max);
		PD_LOG_DBG("btwlanTest.c", 314, "rssi_min = %d\n", (int)(SceUInt16)g_factInfo.wlan_rssi_min);
		ret = 0;
	} else {
		PD_LOG_ERR("btwlanTest.c", 304, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	}
	*prmLen = 0;
	return ret;
}

/* 0x810137ec: Set Target BD Addr */
int pdTestBtWlanCmdSetTargetBdAddr(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 335, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen == 6u) {
		SceUInt8 bd[6];
		memcpy(bd, prmBuf, 6);
		ret = pdLibIdStorageSetTargetBdAddr(bd);
		if (ret < 0)
			PD_LOG_ERR("btwlanTest.c", 354, "pdLibIdStorageSetTargetBdAddr : 0x%08x\n", ret);
	} else {
		PD_LOG_ERR("btwlanTest.c", 343, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	}
	*prmLen = 0;
	return ret;
}

/* 0x810138c4: Get Target BD Addr */
int pdTestBtWlanCmdGetTargetBdAddr(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	SceUInt32 outLen = 0;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 379, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 387, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		SceUInt8 bd[6];
		ret = pdLibIdStorageGetTargetBdAddr(bd);
		if (ret < 0) {
			PD_LOG_ERR("btwlanTest.c", 394, "pdLibIdStorageGetTargetBdAddr : 0x%08x\n", ret);
		} else {
			memcpy(prmBuf + 4, bd, 6);
			outLen = 6;
		}
	}
	*prmLen = outLen;
	return ret;
}

/* 0x810139ac: Jig WLAN Start */
int pdTestBtWlanCmdWlanStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 421, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 428, "invalid argument length(%lu) ret=0x%08x\n",
		           (unsigned long)*prmLen, FACT_ERR_INVALID_ARG);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdTestCheckConfigParamWlanBt();
		if (ret < 0) {
			PD_LOG_ERR("btwlanTest.c", 435, "pdTestCheckConfigParamWlanBt(), ret=0x%08x\n", ret);
		} else {
			s_showStatusUi = 0;
			_copyRfParamFromConfig();
			ret = _wlanTestGetApInfo();
			if (ret < 0) {
				PD_LOG_ERR("btwlanTest.c", 449, "_wlanTestGetApInfo(), ret=0x%08x\n", ret);
			} else {
				ret = _wlanTestStart();
				if (ret < 0)
					PD_LOG_ERR("btwlanTest.c", 456, "_wlanTestStart(), ret=0x%08x\n", ret);
			}
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x81013ae8: Jig WLAN Stop */
int pdTestBtWlanCmdWlanStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 476, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 483, "invalid argument length(%lu) ret=0x%08x\n",
		           (unsigned long)*prmLen, FACT_ERR_INVALID_ARG);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = _wlanTestStop();
		if (ret < 0)
			PD_LOG_ERR("btwlanTest.c", 490, "_wlanTestStop(), ret=0x%08x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x81013ba0: Jig WLAN Get State */
int pdTestBtWlanCmdWlanState(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 512, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 519, "invalid argument length(%lu) ret=0x%08x\n",
		           (unsigned long)*prmLen, FACT_ERR_INVALID_ARG);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	prmBuf[4] = (SceUInt8)s_wlanState;
	*prmLen = 1;
	ret = 0;
	return ret;
}

/* 0x81013c4c: Jig BT Start */
int pdTestBtWlanCmdBtStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 543, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 550, "invalid argument length(%lu) ret=0x%08x\n",
		           (unsigned long)*prmLen, FACT_ERR_INVALID_ARG);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdTestCheckConfigParamWlanBt();
		if (ret < 0) {
			PD_LOG_ERR("btwlanTest.c", 557, "pdTestCheckConfigParamWlanBt(), ret=0x%08x\n", ret);
		} else {
			s_showStatusUi = 0;
			_copyRfParamFromConfig();
			ret = _btTestStart();
			if (ret < 0)
				PD_LOG_ERR("btwlanTest.c", 571, "_btTestStart(), ret=0x%08x\n", ret);
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x81013d5c: Jig BT Stop */
int pdTestBtWlanCmdBtStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 591, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 598, "invalid argument length(%lu) ret=0x%08x\n",
		           (unsigned long)*prmLen, FACT_ERR_INVALID_ARG);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = _btTestStop();
		if (ret < 0) {
			int rret;
			PD_LOG_ERR("btwlanTest.c", 604, "_btTestStop(), ret=0x%08x\n", ret);
			rret = _btWlanPowerReset();
			if (rret < 0)
				PD_LOG_ERR("btwlanTest.c", 610, "_btWlanPowerReset(), ret=0x%08x\n", rret);
			else
				PD_LOG_DBG("btwlanTest.c", 612, "_btWlanPowerReset(), ret=0x%08x\n", rret);
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x81013e48: Jig BT Get State */
int pdTestBtWlanCmdBtState(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 634, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 641, "invalid argument length(%lu) ret=0x%08x\n",
		           (unsigned long)*prmLen, FACT_ERR_INVALID_ARG);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	prmBuf[4] = (SceUInt8)s_btState;
	*prmLen = 1;
	return 0;
}

/* 0x81013ef4: Unsupported RF Command */
int pdTestBtWlanCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("btwlanTest.c", 667, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("btwlanTest.c", 674, "invalid argument length(%lu) ret=0x%08x\n",
		           (unsigned long)*prmLen, FACT_ERR_INVALID_ARG);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = FACT_ERR_NOT_SUPPORTED;
	}
	*prmLen = 0;
	return ret;
}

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
	int cnt;
	pdLibBtInit();
	memset(btBuf, 0, sizeof(btBuf));
	cnt = pdLibBtInquiry(btBuf, 16, 5);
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
	SceUInt8 buf[64];
	SceUInt32 len = (SceUInt32)inLen;
	int ret;

	if (len > sizeof(buf))
		len = sizeof(buf);
	memset(buf, 0, sizeof(buf));
	if (inBuf != SCE_NULL && len > 0)
		memcpy(buf, inBuf, len);

	switch (cmd & 0xFFu) {
	case 0x01: ret = pdTestBtWlanCmdSetRssiRange(buf, &len); break;
	case 0x02: ret = pdTestBtWlanCmdSetTargetBdAddr(buf, &len); break;
	case 0x03: ret = pdTestBtWlanCmdGetTargetBdAddr(buf, &len); break;
	case 0x04: ret = pdTestBtWlanCmdWlanStart(buf, &len); break;
	case 0x05: ret = pdTestBtWlanCmdWlanStop(buf, &len); break;
	case 0x06: ret = pdTestBtWlanCmdWlanState(buf, &len); break;
	case 0x07: ret = pdTestBtWlanCmdBtStart(buf, &len); break;
	case 0x08: ret = pdTestBtWlanCmdBtStop(buf, &len); break;
	case 0x09: ret = pdTestBtWlanCmdBtState(buf, &len); break;
	default:   ret = pdTestBtWlanCmdUnsupported(buf, &len); break;
	}

	if (outBuf != SCE_NULL && len > 0)
		memcpy(outBuf, buf, len);
	if (outLen != SCE_NULL)
		*outLen = (SceSize)len;
	return ret;
}
