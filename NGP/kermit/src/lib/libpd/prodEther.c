/*
 * NGP/kermit/src/lib/libpd/prodEther.c
 *
 * Production jig Ethernet (Realtek RTL8152 on Dolce) Wake-on-GPIO,
 * MAC address write/read/verify, and GPIO loopback commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODETHER_ERR_INVALID_ARG ((int)0x80EE7001)
#define PRODETHER_ERR_WAKE_GPIO   ((int)0x80EE7058)
#define PRODETHER_ERR_GPIO_HIGH   ((int)0x80EE705B)
#define PRODETHER_ERR_GPIO_LOW    ((int)0x80EE705C)
#define PRODETHER_ERR_VERIFY_FAIL ((int)0x80EE7060)
#define PRODETHER_INTERNAL_LOW    ((int)0x80EE7606)
#define PRODETHER_INTERNAL_HIGH   ((int)0x80EE7607)

int pdLibJigCmdEtherWakeOnGpioTest(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 wakeReq = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodEther.c", 99);
		return PRODETHER_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodEther.c", 107, (unsigned long)*prmLen, PRODETHER_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODETHER_ERR_INVALID_ARG;
	}

	ret = ScePdEther_95F6338D(0xDC20u, 0x104u, 0x10000u);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdEtherRtlWriteReg(), ret=0x%08x\n",
		           "prodEther.c", 118, ret);
		*prmLen = 0;
		return ret;
	}
	sceKernelDelayThread(200000u);

	ret = ScePdPower_6F214E15(&wakeReq);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdPowerGetWakeupRequest(), ret=0x%08x\n",
		           "prodEther.c", 127, ret);
		*prmLen = 0;
		return ret;
	}
	if ((wakeReq & 0x10u) == 0u) {
		pdDbgPrint("%s:%d: error: EtherWakeOnGpioTest(%d) Fail! ret=0x%08x (val:gpio)=(%08x:%08x)\n",
		           "prodEther.c", 134, 0, PRODETHER_ERR_WAKE_GPIO, wakeReq, 0x10u);
		*prmLen = 0;
		return PRODETHER_ERR_WAKE_GPIO;
	}

	ret = ScePdEther_95F6338D(0xDC20u, 0x104u, 0u);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdEtherRtlWriteReg(), ret=0x%08x\n",
		           "prodEther.c", 118, ret);
		*prmLen = 0;
		return ret;
	}
	sceKernelDelayThread(200000u);

	ret = ScePdPower_6F214E15(&wakeReq);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: scePdPowerGetWakeupRequest(), ret=0x%08x\n",
		           "prodEther.c", 127, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdEtherWriteMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 verifyMac[6];
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "prodEther.c", 160, "pdLibJigCmdEtherWriteMacAddress");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodEther.c", 163);
		return PRODETHER_ERR_INVALID_ARG;
	}
	if (*prmLen != 6u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodEther.c", 170, PRODETHER_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODETHER_ERR_INVALID_ARG;
	}

	ret = ScePdEther_78E3FC70(prmBuf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdEtherRtlSetMacAddress : 0x%08x\n",
		           "prodEther.c", 177, ret);
	} else {
		ret = pdLibIdStorageWriteEtherMacAddress(prmBuf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageWriteEtherMacAddress : 0x%08x\n",
			           "prodEther.c", 198, ret);
		} else {
			ret = pdLibIdStorageReadEtherMacAddress(verifyMac);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageReadEtherMacAddress : 0x%08x\n",
				           "prodEther.c", 205, ret);
			} else if (memcmp(prmBuf, verifyMac, 6u) != 0) {
				ret = PRODETHER_ERR_VERIFY_FAIL;
				pdDbgPrint("%s:%d: error: IdStorage Verify : 0x%08x\n",
				           "prodEther.c", 212, ret);
			}
		}
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdEtherReadMacAddress(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	char macStr[20];
	SceUInt8 mac[6];
	SceUInt8 verifyMac[6];
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "prodEther.c", 237, "pdLibJigCmdEtherReadMacAddress");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodEther.c", 240);
		return PRODETHER_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodEther.c", 248, PRODETHER_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODETHER_ERR_INVALID_ARG;
	}

	ret = pdLibNetWlanInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibNetInit : 0x%08x\n", "prodEther.c", 255, ret);
		*prmLen = 0;
		return ret;
	}

	memset(mac, 0, sizeof(mac));
	ret = pdLibNetEtherGetMacAddress(macStr, 18);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibNetEtherGetMacAddress : 0x%08x\n",
		           "prodEther.c", 263, ret);
		*prmLen = 0;
		return ret;
	}

	pdDbgPrint("%s:%d: debug: Ether mac=[%s]\n", "prodEther.c", 267, macStr);
	{
		int i, idx = 0;
		for (i = 0; i <= 17 && idx < 6; ++i) {
			if (macStr[i] != ':') {
				int hi = pdInternalHexCharToVal(macStr[i]);
				int lo = pdInternalHexCharToVal(macStr[++i]);
				mac[idx++] = (SceUInt8)((hi << 4) | lo);
			}
		}
	}

	if (mac[0] == 0u && mac[1] == 0u && mac[2] == 0u &&
	    mac[3] == 0u && mac[4] == 0u && mac[5] == 0u) {
		memcpy(prmBuf + 4, mac, 6u);
		outLen = 6;
		*prmLen = outLen;
		return 0;
	}

	{
		int wrRet = pdLibIdStorageWriteEtherMacAddress(mac);
		if (wrRet < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageWriteEtherMacAddress : 0x%08x\n",
			           "prodEther.c", 286, wrRet);
	}
	ret = pdLibIdStorageReadEtherMacAddress(verifyMac);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageReadEtherMacAddress : 0x%08x\n",
		           "prodEther.c", 292, ret);
	} else if (memcmp(mac, verifyMac, 6u) == 0) {
		memcpy(prmBuf + 4, mac, 6u);
		outLen = 6;
	} else {
		ret = PRODETHER_ERR_VERIFY_FAIL;
		pdDbgPrint("%s:%d: error: IdStorage Verify : 0x%08x\n", "prodEther.c", 299, ret);
	}

	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdEtherCheckGpio(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	static const struct {
		int setVal;
		SceUInt32 expectBit;
		int errCode;
	} s_steps[2] = {
		{ 1, 0x00u, PRODETHER_INTERNAL_HIGH },
		{ 0, 0x20u, PRODETHER_INTERNAL_LOW  },
	};
	SceUInt32 regVal = 0;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodEther.c", 546);
		return PRODETHER_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodEther.c", 554, (unsigned long)*prmLen, PRODETHER_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODETHER_ERR_INVALID_ARG;
	}

	if ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE) == 0) {
		ret = ScePdEther_1C0A3D42();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodEther.c", 648, ret);
		} else {
			int i;
			int lastVal = 0;
			for (i = 0; i < 2; ++i) {
				lastVal = s_steps[i].setVal;
				ret = ScePdEther_BBB6E7B7(lastVal);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodEther.c", 659, ret);
					break;
				}
				ret = ScePdEther_FE1CD724(0xDC04u, 0x100u, &regVal);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodEther.c", 668, ret);
					break;
				}
				if ((regVal & 0x20u) != s_steps[i].expectBit) {
					ret = s_steps[i].errCode;
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodEther.c", 673, ret);
					break;
				}
			}
			if (lastVal == 1) {
				int r2 = ScePdEther_BBB6E7B7(0);
				if (r2 < 0) {
					pdDbgPrint("%s:%d: error: res=0x%08x\n", "prodEther.c", 688, r2);
					if (ret >= 0)
						ret = r2;
				}
			}
		}
	}

	if (ret == PRODETHER_INTERNAL_LOW) {
		ret = PRODETHER_ERR_GPIO_LOW;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodEther.c", 562, ret);
	} else if (ret == PRODETHER_INTERNAL_HIGH) {
		ret = PRODETHER_ERR_GPIO_HIGH;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodEther.c", 566, ret);
	} else if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodEther.c", 569, ret);
	}
	*prmLen = 0;
	return ret;
}
