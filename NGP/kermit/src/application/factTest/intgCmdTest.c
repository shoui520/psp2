/*
 * NGP/kermit/src/application/factTest/intgCmdTest.c
 *
 * Integrated pre-check sequence (IDStorage init, KERV diag check, process ID
 * write, I2C bus check, safe/update mode checks) and integrated multi-subsystem
 * load control command (GPU clock + VIP/VNZ + GXM + ARM core load) for Sony's
 * SDK 4.00 PlayStation Vita factory test application.
 */

#include "factTest.h"

#define INTG_ERR_INVALID_ARG    ((int)0x80EE8401)
#define INTG_ERR_KERV_DIAG_NG   ((int)0x80EE84F9)
#define INTG_ERR_SAFE_MODE_NG   ((int)0x80EE84FA)
#define INTG_ERR_UPDATE_MODE_NG ((int)0x80EE84FB)
#define INTG_ERR_TIMEOUT        ((int)0x80EE84FE)

int pdTestIntgPreCheck(void)
{
	SceUInt8 buf[16];
	SceUInt32 len;
	int ret;

	memset(buf, 0, sizeof(buf));
	len = 0;
	ret = pdLibJigCmdInitIdStorage(buf, &len);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibJigCmdInitIdStorage(), ret=0x%08x\n", "intgCmdTest.c", 45, ret);
		pdLibSetLedError(ret);
		return ret;
	}

	memset(buf, 0, sizeof(buf));
	len = 0;
	ret = pdLibJigCmdGetKervResult(buf, &len);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibJigCmdGetKervResult(), ret=0x%08x\n", "intgCmdTest.c", 54, ret);
		pdLibSetLedError(ret);
		return ret;
	}
	if ((SceInt8)buf[4] != 1) {
		ret = INTG_ERR_KERV_DIAG_NG;
		pdDbgPrint("%s:%d: error: PreCheck:KervDiagResultFlagNG!, ret=0x%08x\n", "intgCmdTest.c", 60, ret);
		pdLibSetLedError(ret);
		return ret;
	}

	memset(buf, 0, sizeof(buf));
	buf[0] = 0x01;
	buf[1] = 0x01;
	len = 2;
	ret = pdLibJigCmdWriteProcessId(buf, &len);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibJigCmdWriteProcessId(), ret=0x%08x\n", "intgCmdTest.c", 70, ret);
		pdLibSetLedError(ret);
		return ret;
	}

	memset(buf, 0, sizeof(buf));
	len = 0;
	ret = pdFactCheckI2cBus();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdFactCheckI2cBus(), ret=0x%08x\n", "intgCmdTest.c", 80, ret);
		pdLibSetLedError(ret);
		return ret;
	}

	memset(buf, 0, sizeof(buf));
	len = 0;
	ret = pdLibJigCmdIsSafeMode(buf, &len);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibJigCmdIsSafeMode(), ret=0x%08x\n", "intgCmdTest.c", 89, ret);
		pdLibSetLedError(ret);
		return ret;
	}
	if ((SceInt8)buf[4] != -1) {
		ret = INTG_ERR_SAFE_MODE_NG;
		pdDbgPrint("%s:%d: error: PreCheck:SafeModeFlagNG!, ret=0x%08x\n", "intgCmdTest.c", 95, ret);
		pdLibSetLedError(ret);
		return ret;
	}

	memset(buf, 0, sizeof(buf));
	len = 0;
	ret = pdLibJigCmdIsUpdateMode(buf, &len);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibJigCmdIsUpdateMode(), ret=0x%08x\n", "intgCmdTest.c", 105, ret);
		pdLibSetLedError(ret);
		return ret;
	}
	if ((SceInt8)buf[4] != -1) {
		ret = INTG_ERR_UPDATE_MODE_NG;
		pdDbgPrint("%s:%d: error: PreCheck:UpdateModeFlagNG!, ret=0x%08x\n", "intgCmdTest.c", 111, ret);
		pdLibSetLedError(ret);
		return ret;
	}

	pdLibSetLedError(ret);
	return ret;
}

int pdTestIntgCmdLoadControl(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 onOff;
	SceUInt8 loadMask;
	SceInt32 results[4];
	SceUInt32 armCoreStats[3];
	SceUInt8 subBuf[64];
	SceUInt32 subLen;
	int i, j, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "intgCmdTest.c", 161, INTG_ERR_INVALID_ARG);
		return INTG_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=0x%08lx\n",
		           "intgCmdTest.c", 168, INTG_ERR_INVALID_ARG, (unsigned long)*prmLen);
		*prmLen = 0;
		return INTG_ERR_INVALID_ARG;
	}

	onOff    = prmBuf[0];
	loadMask = prmBuf[1];
	memset(results, 0, sizeof(results));
	memset(armCoreStats, 0, sizeof(armCoreStats));

	if (onOff == 1u) {
		if ((loadMask & 0x01u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 1;
			subBuf[0] = 1;
			pdDbgPrint("%s:%d: debug: powerCtrlChangeGpuClockForce - 166[MHz]\n", "intgCmdTest.c", 183);
			ret = pdTestPowerCmdSetConfigMode(subBuf, &subLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: powerCtrlChangeGpuClockForce(), ret=0x%08x\n", "intgCmdTest.c", 186, ret);
			results[0] = ret;
		}
		if ((loadMask & 0x02u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 1;
			subBuf[0] = 1;
			pdDbgPrint("%s:%d: debug: powerCtrlMeasureVipVnzLoad - on\n", "intgCmdTest.c", 195);
			ret = pdTestPowerCmdVnzVipVideoCtrl(subBuf, &subLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: powerCtrlMeasureVipVnzLoad(), ret=0x%08x\n", "intgCmdTest.c", 198, ret);
			results[1] = ret;
		}
		if ((loadMask & 0x04u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 0;
			pdDbgPrint("%s:%d: debug: _cmdGxmTestStart - on\n", "intgCmdTest.c", 207);
			ret = pdTestGxmCmdStart(subBuf, &subLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: _cmdGxmTestStart(), ret=0x%08x\n", "intgCmdTest.c", 210, ret);
			results[2] = ret;
		}
		if ((loadMask & 0x08u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 1;
			subBuf[0] = 1;
			pdDbgPrint("%s:%d: debug: _cmdArmCoreLoad - on\n", "intgCmdTest.c", 219);
			ret = pdTestPowerCmdArmCoreLoadCtrl(subBuf, &subLen);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: powerCtrlMeasureArmCoreLoad(), ret=0x%08x\n", "intgCmdTest.c", 222, -1);
				results[3] = ret;
			} else {
				int tries = 500;
				results[3] = ret;
				pdDbgPrint("%s:%d: debug: powerCtrlGetArmCoredLoadStatus wait running - processing...\n",
				           "intgCmdTest.c", 230);
				for (;;) {
					memset(subBuf, 0, sizeof(subBuf));
					subLen = 0;
					ret = pdTestPowerCmdArmCoreLoadStatusEx(subBuf, &subLen, 1);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: __powerCtrlGetArmCoreLoadStatus(), ret=0x%08x\n",
						           "intgCmdTest.c", 236, ret);
						results[3] = ret;
						goto start_done;
					}
					if (subBuf[4] == 1u)
						break;
					sceKernelDelayThread(10000);
					if (--tries == 0) {
						results[3] = INTG_ERR_TIMEOUT;
						break;
					}
				}
				for (i = 0; i < 3; ++i) {
					const SceUInt8 *p = &subBuf[5 + i * 4];
					armCoreStats[i] = (SceUInt32)p[0] | ((SceUInt32)p[1] << 8) |
					                  ((SceUInt32)p[2] << 16) | ((SceUInt32)p[3] << 24);
				}
			}
		}
start_done:
		pdDbgPrint("%s:%d: debug: start process completed ...\n", "intgCmdTest.c", 255);
	} else if (onOff == 0u) {
		if ((loadMask & 0x08u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 1;
			pdDbgPrint("%s:%d: debug: _cmdArmCoreLoad - off\n", "intgCmdTest.c", 263);
			ret = pdTestPowerCmdArmCoreLoadCtrl(subBuf, &subLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: powerCtrlMeasureArmCoreLoad(), ret=0x%08x\n", "intgCmdTest.c", 266, ret);
			results[3] = ret;
		}
		if ((loadMask & 0x04u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 0;
			pdDbgPrint("%s:%d: debug: _cmdGxmTestStop - off\n", "intgCmdTest.c", 275);
			ret = pdTestGxmCmdStop(subBuf, &subLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: _cmdGxmTestStop(), ret=0x%08x\n", "intgCmdTest.c", 278, ret);
			results[2] = ret;
		}
		if ((loadMask & 0x02u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 1;
			pdDbgPrint("%s:%d: debug: powerCtrlMeasureVipVnzLoad - off\n", "intgCmdTest.c", 287);
			ret = pdTestPowerCmdVnzVipVideoCtrl(subBuf, &subLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: powerCtrlMeasureVipVnzLoad(), ret=0x%08x\n", "intgCmdTest.c", 290, ret);
			results[1] = ret;
		}
		if ((loadMask & 0x01u) != 0u) {
			memset(subBuf, 0, sizeof(subBuf));
			subLen = 1;
			pdDbgPrint("%s:%d: debug: powerCtrlChangeGpuClockForce - 111[MHz]\n", "intgCmdTest.c", 299);
			ret = pdTestPowerCmdSetConfigMode(subBuf, &subLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: powerCtrlChangeGpuClockForce(), ret=0x%08x\n", "intgCmdTest.c", 302, ret);
			results[0] = ret;
		}
		if ((loadMask & 0x08u) != 0u && results[3] >= 0) {
			int tries = 500;
			pdDbgPrint("%s:%d: debug: powerCtrlGetArmCoredLoadStatus wait stopping - processing...\n",
			           "intgCmdTest.c", 311);
			for (;;) {
				memset(subBuf, 0, sizeof(subBuf));
				subLen = 0;
				ret = pdTestPowerCmdArmCoreLoadStatusEx(subBuf, &subLen, 1);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: __powerCtrlGetArmCoreLoadStatus(), ret=0x%08x\n",
					           "intgCmdTest.c", 317, ret);
					results[3] = ret;
					goto stop_done;
				}
				if (subBuf[4] == 0u)
					break;
				sceKernelDelayThread(10000);
				if (--tries == 0) {
					results[3] = INTG_ERR_TIMEOUT;
					break;
				}
			}
			for (i = 0; i < 3; ++i) {
				const SceUInt8 *p = &subBuf[5 + i * 4];
				armCoreStats[i] = (SceUInt32)p[0] | ((SceUInt32)p[1] << 8) |
				                  ((SceUInt32)p[2] << 16) | ((SceUInt32)p[3] << 24);
			}
		}
stop_done:
		pdDbgPrint("%s:%d: debug: stop process completed ...\n", "intgCmdTest.c", 336);
	} else {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x onoff=0x%02x\n",
		           "intgCmdTest.c", 340, INTG_ERR_INVALID_ARG, onOff);
		*prmLen = 0;
		return INTG_ERR_INVALID_ARG;
	}

	prmBuf[4] = loadMask;
	for (i = 0; i < 4; ++i) {
		const SceUInt8 *src = (const SceUInt8 *)&results[i];
		for (j = 0; j < 4; ++j)
			prmBuf[5 + i * 4 + j] = src[j];
	}
	for (i = 0; i < 3; ++i) {
		const SceUInt8 *src = (const SceUInt8 *)&armCoreStats[i];
		for (j = 0; j < 4; ++j)
			prmBuf[21 + i * 4 + j] = src[j];
	}
	*prmLen = 29;
	return 0;
}
