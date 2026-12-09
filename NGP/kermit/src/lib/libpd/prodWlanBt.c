/*
 * NGP/kermit/src/lib/libpd/prodWlanBt.c
 *
 * Production jig WLAN & Bluetooth hardware revision, MAC/BD address R/W,
 * wakeup GPIO loopback check, AP channel/RSSI, and combined WLAN/BT IDStorage
 * commands for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODWLAN_ERR_INVALID_ARG  ((int)0x80EE7001)
#define PRODWLAN_ERR_GPIO4_HIGH   ((int)0x80EE7051)
#define PRODWLAN_ERR_GPIO4_LOW    ((int)0x80EE7052)
#define PRODWLAN_ERR_GPIO15_HIGH  ((int)0x80EE7053)
#define PRODWLAN_ERR_GPIO15_LOW   ((int)0x80EE7054)
#define PRODWLAN_ERR_GPIO16_HIGH  ((int)0x80EE7055)
#define PRODWLAN_ERR_GPIO16_LOW   ((int)0x80EE7056)

static void parse_mac_str(const char *macStr, SceUInt8 outMac[6])
{
	int i, idx = 0;
	for (i = 0; i <= 17 && idx < 6; ++i) {
		if (macStr[i] != ':') {
			int hi = pdInternalHexCharToVal(macStr[i]);
			int lo = pdInternalHexCharToVal(macStr[++i]);
			outMac[idx++] = (SceUInt8)((hi << 4) | lo);
		}
	}
}

static void u64_to_bdaddr_be(SceUInt64 val, SceUInt8 outAddr[6])
{
	outAddr[0] = (SceUInt8)((val >> 40) & 0xFFu);
	outAddr[1] = (SceUInt8)((val >> 32) & 0xFFu);
	outAddr[2] = (SceUInt8)((val >> 24) & 0xFFu);
	outAddr[3] = (SceUInt8)((val >> 16) & 0xFFu);
	outAddr[4] = (SceUInt8)((val >> 8) & 0xFFu);
	outAddr[5] = (SceUInt8)(val & 0xFFu);
}

int pdLibJigCmdWlanBtReadHwRevision(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 devInfo[6];
	SceUInt32 outLen = 0;
	int ret, finRet;

	memset(devInfo, 0, sizeof(devInfo));
	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 76, "pdLibJigCmdWlanBtReadHwRevision");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 79);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 87, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibNetWlanInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanInit : 0x%08x\n", "prodWlanBt.c", 94, ret);
		*prmLen = 0;
		return ret;
	}

	ret = sceNetConfigWlanDiagGetDeviceInfo(4, devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceNetConfigWlanDiagGetDeviceInfo : 0x%08x\n",
		           "prodWlanBt.c", 101, ret);
	} else {
		SceUInt32 hwRev = devInfo[2];
		pdDbgPrint("%s:%d: debug: HW Revision : 0x%08x\n", "prodWlanBt.c", 105, hwRev);
		prmBuf[4] = (SceUInt8)(hwRev & 0xFFu);
		prmBuf[5] = (SceUInt8)((hwRev >> 8) & 0xFFu);
		prmBuf[6] = (SceUInt8)((hwRev >> 16) & 0xFFu);
		prmBuf[7] = (SceUInt8)((hwRev >> 24) & 0xFFu);
		outLen = 4;
	}

	finRet = pdLibNetFinalize();
	if (finRet < 0) {
		pdDbgPrint("%s:%d: error: pdLibNetFinalize : 0x%08x\n", "prodWlanBt.c", 119, finRet);
		if (ret >= 0)
			ret = finRet;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdWlanBtWriteWlanMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	char macStr[20];
	SceUInt8 mac[6];
	int ret;

	memset(mac, 0, sizeof(mac));
	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 147,
	           "pdLibJigCmdWlanBtWriteWlanMacAddress");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 150);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 158, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibNetWlanInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanInit : 0x%08x\n", "prodWlanBt.c", 164, ret);
	} else {
		ret = pdLibNetWlanGetMacAddress(macStr, 18);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibWlanGetMacAddress : 0x%08x\n",
			           "prodWlanBt.c", 170, ret);
		} else {
			pdDbgPrint("%s:%d: debug: GetAddress %s\n", "prodWlanBt.c", 174, macStr);
			parse_mac_str(macStr, mac);
			ret = pdLibIdStorageWriteMacAddress(mac);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteMacAddress : 0x%08x\n",
				           "prodWlanBt.c", 189, ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdWlanBtReadWlanMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	char macStr[20];
	SceUInt8 mac[6];
	SceUInt32 outLen = 0;
	int ret;

	memset(mac, 0, sizeof(mac));
	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 215,
	           "pdLibJigCmdWlanBtReadWlanMacAddress");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 218);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 226, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibNetWlanInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanInit : 0x%08x\n", "prodWlanBt.c", 232, ret);
	} else {
		ret = pdLibNetWlanGetMacAddress(macStr, 18);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibWlanGetMacAddress : 0x%08x\n",
			           "prodWlanBt.c", 238, ret);
		} else {
			pdDbgPrint("%s:%d: debug: GetAddress %s\n", "prodWlanBt.c", 242, macStr);
			parse_mac_str(macStr, mac);
			memcpy(prmBuf + 4, mac, 6);
			outLen = 6;
		}
	}
	*prmLen = outLen;
	return ret;
}

static int check_wakeup_gpio_ernie(int state, SceUInt32 *outVal)
{
	int ret;
	*outVal = 255u;
	ret = ScePdSyscon_929AA97B(state);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdSysconSetWlanGpioState() : 0x%08x\n",
		           "prodWlanBt.c", 395, ret);
		return ret;
	}
	ret = sceNetConfigWlanDiagGetGpio(4, 4, outVal);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceNetConfigWlanDiagGetGpio() : 0x%08x\n",
		           "prodWlanBt.c", 402, ret);
	return ret;
}

static int check_wakeup_gpio_wlan(int pin, int level, SceUInt32 *outVal)
{
	int ret;
	ret = sceNetConfigWlanDiagSetGpio(4, pin, level);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceNetConfigWlanDiagSetGpio() : 0x%08x\n",
		           "prodWlanBt.c", 421, ret);
		return ret;
	}
	ret = ScePdSyscon_44FD71DB(outVal);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: scePdSysconGetWlanGpioState() : 0x%08x\n",
		           "prodWlanBt.c", 427, ret);
	return ret;
}

int pdLibJigCmdWlanBtCheckWakeupGpio(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 val = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 281);
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibNetWlanInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanInit : 0x%08x\n", "prodWlanBt.c", 289, ret);
		*prmLen = 0;
		return ret;
	}

	ret = check_wakeup_gpio_ernie(0, &val);
	pdDbgPrint("%s:%d: debug: GPIO #4 : %d\n", "prodWlanBt.c", 296, (int)val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdLibJigCmdCheckWakeupGPIOErnie() : 0x%08x\n",
		           "prodWlanBt.c", 298, ret);
		goto cleanup;
	}
	if (val == 1u) {
		ret = PRODWLAN_ERR_GPIO4_LOW;
		goto cleanup;
	}

	ret = check_wakeup_gpio_ernie(128, &val);
	pdDbgPrint("%s:%d: debug: GPIO #4 : %d\n", "prodWlanBt.c", 307, (int)val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdLibJigCmdCheckWakeupGPIOErnie() : 0x%08x\n",
		           "prodWlanBt.c", 309, ret);
		goto cleanup;
	}
	if (val == 0u) {
		ret = PRODWLAN_ERR_GPIO4_HIGH;
		goto cleanup;
	}

	ret = check_wakeup_gpio_wlan(15, 1, &val);
	pdDbgPrint("%s:%d: debug: GPIO #15 : %x\n", "prodWlanBt.c", 319, val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdLibJigCmdCheckWakeupGPIOWlan() : 0x%08x\n",
		           "prodWlanBt.c", 321, ret);
		goto cleanup;
	}
	if ((val & 2u) == 0u) {
		ret = PRODWLAN_ERR_GPIO15_HIGH;
		goto cleanup;
	}

	ret = check_wakeup_gpio_wlan(15, 0, &val);
	pdDbgPrint("%s:%d: debug: GPIO #15 : %x\n", "prodWlanBt.c", 330, val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdLibJigCmdCheckWakeupGPIOWlan() : 0x%08x\n",
		           "prodWlanBt.c", 332, ret);
		goto cleanup;
	}
	if ((val & 2u) != 0u) {
		ret = PRODWLAN_ERR_GPIO15_LOW;
		goto cleanup;
	}

	ret = check_wakeup_gpio_wlan(16, 1, &val);
	pdDbgPrint("%s:%d: debug: GPIO #16 : %x\n", "prodWlanBt.c", 342, val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdLibJigCmdCheckWakeupGPIOWlan() : 0x%08x\n",
		           "prodWlanBt.c", 344, ret);
		goto cleanup;
	}
	if ((val & 1u) == 0u) {
		ret = PRODWLAN_ERR_GPIO16_HIGH;
		goto cleanup;
	}

	ret = check_wakeup_gpio_wlan(16, 0, &val);
	pdDbgPrint("%s:%d: debug: GPIO #16 : %x\n", "prodWlanBt.c", 353, val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdLibJigCmdCheckWakeupGPIOWlan() : 0x%08x\n",
		           "prodWlanBt.c", 355, ret);
		goto cleanup;
	}
	if ((val & 1u) != 0u)
		ret = PRODWLAN_ERR_GPIO16_LOW;

cleanup:
	if (pdLibNetFinalize() < 0)
		pdDbgPrint("%s:%d: error: pdLibWlanFinalize : 0x%08x\n", "prodWlanBt.c", 366, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdWlanBtWriteWlanApChannel(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 445,
	           "pdLibJigCmdWlanBtWriteWlanApChannel");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 448);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 13u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 456, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageSetWlanTestApInfo(prmBuf, prmBuf[12]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetWlanTestApInfo : 0x%08x\n",
		           "prodWlanBt.c", 463, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdWlanBtReadWlanApChannel(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 essid[13];
	SceUInt8 ch = 0;
	SceUInt32 outLen = 0;
	int ret;

	memset(essid, 0, sizeof(essid));
	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 486,
	           "pdLibJigCmdWlanBtReadWlanApChannel");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 489);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 497, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetWlanTestApInfo(essid, &ch);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetWlanTestApInfo : 0x%08x\n",
		           "prodWlanBt.c", 505, ret);
	} else {
		memcpy(prmBuf + 4, essid, 12);
		prmBuf[16] = ch;
		outLen = 13;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdWlanBtReadRssi(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 rssi = 0;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 532, "pdLibJigCmdWlanBtReadRssi");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 535);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 543, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetWlanRssi(&rssi);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetWlanRssi : 0x%08x\n",
		           "prodWlanBt.c", 550, ret);
	} else {
		prmBuf[4] = (SceUInt8)(rssi & 0xFFu);
		prmBuf[5] = (SceUInt8)(rssi >> 8);
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdWlanBtWriteBtMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt64 bdVal = 1;
	SceUInt8 bdAddr[6];
	int ret;

	memset(bdAddr, 0, sizeof(bdAddr));
	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 578,
	           "pdLibJigCmdWlanBtWriteBtMacAddress");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 581);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 589, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibBluetoothOnOff(1, 2);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibBluetoothOnOff(), ret=0x%08x\n",
		           "prodWlanBt.c", 596, ret);
	} else {
		ret = pdLibBluetoothGetBdAddressTest(&bdVal);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibWlanGetMacAddress : 0x%08x\n",
			           "prodWlanBt.c", 603, ret);
		} else {
			u64_to_bdaddr_be(bdVal, bdAddr);
			ret = pdLibIdStorageSetBdAddr(bdAddr);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: pdLibIdStorageSetBdAddr : 0x%08x\n",
				           "prodWlanBt.c", 619, ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdWlanBtReadBtMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt64 bdVal = 1;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 641,
	           "pdLibJigCmdWlanBtReadBtMacAddress");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 644);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 652, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibBluetoothOnOff(1, 2);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibBluetoothOnOff(), ret=0x%08x\n",
		           "prodWlanBt.c", 659, ret);
	} else {
		ret = pdLibBluetoothGetBdAddressTest(&bdVal);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibWlanGetMacAddress : 0x%08x\n",
			           "prodWlanBt.c", 666, ret);
		} else {
			u64_to_bdaddr_be(bdVal, prmBuf + 4);
			outLen = 6;
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdWlanBtReadBdAddrIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 bdAddr[6];
	SceUInt32 outLen = 0;
	int ret;

	memset(bdAddr, 0, sizeof(bdAddr));
	pdDbgPrint("%s:%d: debug: Called %s\n", "prodWlanBt.c", 701,
	           "pdLibJigCmdWlanBtReadBdAddrIdStorage");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodWlanBt.c", 704);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodWlanBt.c", 712, PRODWLAN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetBdAddr(bdAddr);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanGetMacAddress : 0x%08x\n",
		           "prodWlanBt.c", 719, ret);
	} else {
		memcpy(prmBuf + 4, bdAddr, 6);
		outLen = 6;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdWlanBtWriteModuleInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	char macStr[20];
	SceUInt8 wlanMac[6], btMac[6];
	SceUInt64 bdVal = 1;
	SceUInt32 devInfo[6];
	int ret;

	memset(wlanMac, 0, sizeof(wlanMac));
	memset(btMac, 0, sizeof(btMac));
	memset(devInfo, 0, sizeof(devInfo));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodWlanBt.c", 759, PRODWLAN_ERR_INVALID_ARG);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodWlanBt.c", 766, (unsigned long)*prmLen, PRODWLAN_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibNetWlanInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanInit : 0x%08x\n", "prodWlanBt.c", 775, ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibNetWlanGetMacAddress(macStr, 18);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanGetMacAddress : 0x%08x\n", "prodWlanBt.c", 783, ret);
		*prmLen = 0;
		return ret;
	}
	pdDbgPrint("%s:%d: debug: WLAN Address(device) %s\n", "prodWlanBt.c", 786, macStr);
	parse_mac_str(macStr, wlanMac);

	ret = pdLibBluetoothOnOff(1, 2);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibBluetoothOnOff(), ret=0x%08x\n",
		           "prodWlanBt.c", 801, ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibBluetoothGetBdAddressTest(&bdVal);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanGetMacAddress : 0x%08x\n", "prodWlanBt.c", 808, ret);
		*prmLen = 0;
		return ret;
	}
	u64_to_bdaddr_be(bdVal, btMac);

	ret = sceNetConfigWlanDiagGetDeviceInfo(4, devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceNetConfigWlanDiagGetDeviceInfo : 0x%08x\n",
		           "prodWlanBt.c", 824, ret);
		*prmLen = 0;
		return ret;
	}
	pdDbgPrint("%s:%d: debug: Wlan/Bt HW Revision : 0x%08x\n",
	           "prodWlanBt.c", 827, devInfo[2]);

	ret = pdLibIdStorageWriteWlanBtInfo(wlanMac, btMac, devInfo[2]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodWlanBt.c", 832, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdWlanBtReadModuleInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 wlanMac[6], btMac[6];
	SceUInt32 hwRev = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodWlanBt.c", 860, PRODWLAN_ERR_INVALID_ARG);
		return PRODWLAN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodWlanBt.c", 867, (unsigned long)*prmLen, PRODWLAN_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODWLAN_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageReadWlanBtInfo(wlanMac, btMac, &hwRev);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodWlanBt.c", 875, ret);
	} else {
		memcpy(prmBuf + 4,  wlanMac, 6);
		memcpy(prmBuf + 10, btMac,   6);
		prmBuf[16] = (SceUInt8)(hwRev & 0xFFu);
		prmBuf[17] = (SceUInt8)((hwRev >> 8) & 0xFFu);
		prmBuf[18] = (SceUInt8)((hwRev >> 16) & 0xFFu);
		prmBuf[19] = (SceUInt8)((hwRev >> 24) & 0xFFu);
		outLen = 16;
	}
	*prmLen = outLen;
	return ret;
}
