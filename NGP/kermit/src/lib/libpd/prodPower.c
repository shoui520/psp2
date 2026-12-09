/*
 * NGP/kermit/src/lib/libpd/prodPower.c
 *
 * Production jig power, suspend/standby/hibernate, charger, battery,
 * I2C bus check, Abby/Cookie register R/W, MicroUSB port, and temperature
 * commands for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODPWR_ERR_INVALID_ARG   ((int)0x80EE7001)
#define PRODPWR_ERR_UNSUPPORTED   ((int)0x80EE7002)
#define PRODPWR_ERR_POWER_LOCKED  ((int)0x80EE700E)
#define PRODPWR_ERR_POST_EXEC     ((int)0x80EE70FF)
#define PRODPWR_ERR_I2C_CODEC     ((int)0x80EE7040)
#define PRODPWR_ERR_I2C_HDMI      ((int)0x80EE7041)
#define PRODPWR_ERR_I2C_FRONT_CAM ((int)0x80EE7042)
#define PRODPWR_ERR_I2C_BACK_CAM  ((int)0x80EE7043)

static SceInt32  s_postCmdNo = 0;
static SceUInt8  s_microUsbPort = 0;
static SceInt32  s_udcdChargeParam = 0;
static SceUInt16 s_hibernateWait = 0;

static int request_power_mode_if_unlocked(SceUInt8 *prmBuf, SceUInt32 *prmLen,
                                          int mode, int lineNull, int lineLen,
                                          int lineLocked, int lineErr)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", lineNull, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodPower.c", lineLen, PRODPWR_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = pdLibCommonGetPowerlockStatus();
	if (ret == 1) {
		pdDbgPrint("%s:%d: error: power locked\n", "prodPower.c", lineLocked);
		ret = PRODPWR_ERR_POWER_LOCKED;
	} else if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCommonGetPowerlockStatus ret=%08x",
		           "prodPower.c", lineErr, ret);
	} else {
		s_postCmdNo = mode;
		ret = PRODPWR_ERR_POST_EXEC;
	}
	*prmLen = 0;
	return ret;
}

static int request_power_mode_force_unlock(SceUInt8 *prmBuf, SceUInt32 *prmLen,
                                           int mode, int lineNull, int lineLen,
                                           int lineUnlockErr, int lineLockedDbg, int lineStatusErr)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", lineNull, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodPower.c", lineLen, PRODPWR_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = pdLibCommonGetPowerlockStatus();
	if (ret == 1) {
		ret = pdLibCommonPowerUnlock();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCommonPowerUnlock() : 0x%08x\n",
			           "prodPower.c", lineUnlockErr, ret);
			*prmLen = 0;
			return ret;
		}
		pdDbgPrint("%s:%d: debug: power locked\n", "prodPower.c", lineLockedDbg);
	} else if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCommonGetPowerlockStatus() : 0x%08x\n",
		           "prodPower.c", lineStatusErr, ret);
		*prmLen = 0;
		return ret;
	}

	s_postCmdNo = mode;
	*prmLen = 0;
	return PRODPWR_ERR_POST_EXEC;
}

int pdLibJigCmdPowerSuspend(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return request_power_mode_if_unlocked(prmBuf, prmLen, 2, 111, 118, 125, 128);
}

int pdLibJigCmdPowerStandby(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return request_power_mode_if_unlocked(prmBuf, prmLen, 1, 153, 160, 167, 170);
}

int pdLibJigCmdPowerHibernate(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return request_power_mode_if_unlocked(prmBuf, prmLen, 3, 195, 202, 209, 212);
}

int pdLibJigCmdPowerSuspendForce(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return request_power_mode_force_unlock(prmBuf, prmLen, 2, 237, 244, 252, 255, 257);
}

int pdLibJigCmdPowerStandbyForce(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return request_power_mode_force_unlock(prmBuf, prmLen, 1, 282, 289, 297, 300, 302);
}

int pdLibJigCmdPowerHibernateForce(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return request_power_mode_force_unlock(prmBuf, prmLen, 3, 327, 334, 342, 345, 347);
}

int pdLibJigCmdPowerGetPowerlockStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 373, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodPower.c", 380, PRODPWR_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = pdLibCommonGetPowerlockStatus();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCommonGetPowerlockStatus() : 0x%08x\n",
		           "prodPower.c", 386, ret);
	} else {
		prmBuf[4] = (SceUInt8)ret;
		outLen = 1;
		ret = 0;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerSuspendStandbyExec(void)
{
	int ret;

	pdDbgPrint("%s:%d: debug: pdLibJigCmdPowerSuspnedStandbyExec() start, postCmdNo=%d\n",
	           "prodPower.c", 413, (int)s_postCmdNo);

	switch (s_postCmdNo) {
	case 1:
		ret = scePowerRequestStandby();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: scePowerRequestStandby ERROR! ret=0x%08x\n",
			           "prodPower.c", 420, ret);
		s_postCmdNo = 0;
		break;
	case 2:
		ret = scePowerRequestSuspend();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: scePowerRequestSuspend ERROR! ret=0x%08x\n",
			           "prodPower.c", 427, ret);
		s_postCmdNo = 0;
		break;
	case 3:
		ret = vshSysconEnableHibernateIO(0);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: vshSysconEnableHibernateIO() ERROR! ret=0x%08x\n",
			           "prodPower.c", 434, ret);
		ret = vshPowerRequestHibernate();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: vshPowerRequestHibernate() ERROR! ret=0x%08x\n",
			           "prodPower.c", 439, ret);
		s_postCmdNo = 0;
		break;
	case 4:
		ret = pdLibCommonPowerLock();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibCommonPowerLock() ERROR! ret=0x%08x\n",
			           "prodPower.c", 446, ret);
		ret = vshSysconEnableHibernateIO(0);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: vshSysconEnableHibernateIO() ERROR! ret=0x%08x\n",
			           "prodPower.c", 452, ret);
		ret = vshPowerRequestHibernate();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: vshPowerRequestHibernate() ERROR! ret=0x%08x\n",
			           "prodPower.c", 457, ret);
		sceKernelDelayThreadCB(1000u * (SceUInt32)s_hibernateWait);
		ret = pdLibCommonPowerUnlock();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibCommonPowerUnlock() ERROR! ret=0x%08x\n",
			           "prodPower.c", 466, ret);
		for (;;)
			sceKernelDelayThreadCB(100000u);
	case 5:
		ret = SceUdcd_FCD876FB(s_udcdChargeParam);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 478, ret);
		else
			s_postCmdNo = 0;
		break;
	case 6:
		ret = ScePdSyscon_A71C4DCC(s_microUsbPort);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: scePdSysconSetMicroUsbPort : 0x%08x\n",
			           "prodPower.c", 486, ret);
		else
			s_postCmdNo = 0;
		break;
	default:
		ret = PRODPWR_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: PostCmdNo = 0x%02x\n",
		           "prodPower.c", 492, (int)s_postCmdNo);
		break;
	}

	pdDbgPrint("%s:%d: debug: pdLibJigCmdPowerSuspnedStandbyExec() end, ret=0x%08x\n",
	           "prodPower.c", 499, ret);
	return ret;
}

int pdLibJigCmdGetPowerMode(void)
{
	return (int)s_postCmdNo;
}

int pdLibJigCmdPowerCtrlForceReset(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 522, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 528, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (prmBuf[0] != 0u && prmBuf[0] != 1u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 537, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_76C8C9A4(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 544, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerCtrlSysReset(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 564, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 570, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (prmBuf[0] != 0u && prmBuf[0] != 1u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 579, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_7AA95DE9(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 586, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerSetPowerLock(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 605, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 611, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	if (prmBuf[0] == 1u) {
		ret = pdLibCommonPowerLock();
	} else if (prmBuf[0] == 0u) {
		ret = pdLibCommonPowerUnlock();
	} else {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 622, prmBuf[0]);
		ret = PRODPWR_ERR_INVALID_ARG;
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerCtrlPowerLed(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 643, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 649, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (prmBuf[0] != 0u && prmBuf[0] != 1u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 658, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = vshLedSetModeWrapper(2, prmBuf[0], SCE_NULL);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "prodPower.c", 665, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerHibernateWithWait(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 687, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodPower.c", 694, PRODPWR_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	s_hibernateWait = (SceUInt16)((SceUInt16)prmBuf[0] | ((SceUInt16)prmBuf[1] << 8));
	pdDbgPrint("%s:%d: debug: s_hibernateWait = %u\n",
	           "prodPower.c", 701, (unsigned)s_hibernateWait);
	if (s_hibernateWait == 0u)
		s_hibernateWait = 1u;
	s_postCmdNo = 4;
	ret = PRODPWR_ERR_POST_EXEC;
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerSetChargeCurrent(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 725, "pdLibJigCmdPowerSetChargeCurrent");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 730, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 737, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_FC7CCA6C(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: scePdPowerCtrlChargingCurrent ERROR! ret=0x%08x\n",
		           "prodPower.c", 744, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerSetSupplyCurrentLimit(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 761, "pdLibJigCmdPowerSetSupplyCurrentLimit");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 766, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 773, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_24BBB3C9(12);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdPowerCtrlSupplyCurrentAc ERROR! ret=0x%08x\n",
		           "prodPower.c", 781, ret);
	} else {
		ret = ScePdPower_24E5F003(12);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: scePdPowerCtrlSupplyCurrentUsb ERROR! ret=0x%08x\n",
			           "prodPower.c", 789, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerGetChargeStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 regVal = 0;
	SceUInt32 cookieStatus = 0;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 813, "pdLibJigCmdPowerGetChargeStatus");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 818, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 825, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt32 hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
		SceUInt8 status = 0;
		pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodPower.c", 836, hwInfo);
		if ((hwInfo & 0x00FF0000u) < 0x00800000u) {
			ret = ScePdPower_7D02157D(1, &regVal);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: scePdPowerReadCookieReg ERROR! ret=0x%08x\n",
				           "prodPower.c", 857, ret);
				*prmLen = 0;
				return ret;
			}
			pdDbgPrint("%s:%d: debug: Status2=0x%04x\n", "prodPower.c", 860, regVal);
			status = (SceUInt8)((regVal & 0x10u) != 0u);
			pdDbgPrint("%s:%d: debug: Charge Status=%d\n", "prodPower.c", 864, status);
		} else {
			ret = ScePdPower_565ADDDE(&cookieStatus);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: scePdPowerGetPowerReadCookieStatus ERROR! ret=0x%08x\n",
				           "prodPower.c", 843, ret);
				*prmLen = 0;
				return ret;
			}
			pdDbgPrint("%s:%d: debug: scePdPowerGetPowerReadCookieStatus() = 0x%08x\n",
			           "prodPower.c", 846, cookieStatus);
			status = (SceUInt8)((cookieStatus & 2u) != 0u);
			pdDbgPrint("%s:%d: debug: Charge Status=%d\n", "prodPower.c", 851, status);
		}
		prmBuf[4] = status;
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerCtrlUSBSupply(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 886, "pdLibJigCmdPowerCtrlUSBSupply");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 891, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 898, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if ((prmBuf[0] & 0xFEu) != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 905, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt32 hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
		pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodPower.c", 916, hwInfo);
		if ((hwInfo & 0x00FF0000u) >= 0x00800000u)
			ret = ScePdSyscon_1F57B2A1(prmBuf[0]);
		else
			ret = ScePdPower_5BDB1D66(prmBuf[0]);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 926, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerGetChargeStatusManage(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 regVal = 0;
	SceUInt32 cookieStatus = 0;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 949, "pdLibJigCmdPowerGetChargeStatusManage");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 954, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 961, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt32 hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
		SceUInt8 val = 0;
		pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodPower.c", 972, hwInfo);
		if ((hwInfo & 0x00FF0000u) < 0x00800000u) {
			ret = ScePdPower_7D02157D(1, &regVal);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 993, ret);
				*prmLen = 0;
				return ret;
			}
			val = (SceUInt8)(regVal >> 13);
			pdDbgPrint("%s:%d: debug: Charge Status Management(reg Cookie1)=%d\n",
			           "prodPower.c", 998, val);
		} else {
			ret = ScePdPower_565ADDDE(&cookieStatus);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: scePdPowerGetPowerReadCookieStatus ERROR! ret=0x%08x\n",
				           "prodPower.c", 979, ret);
				*prmLen = 0;
				return ret;
			}
			pdDbgPrint("%s:%d: debug: scePdPowerGetPowerReadCookieStatus() = 0x%08x\n",
			           "prodPower.c", 982, cookieStatus);
			val = (SceUInt8)((cookieStatus >> 16) & 0x0Fu);
			pdDbgPrint("%s:%d: debug: Charge Status Management=%d\n",
			           "prodPower.c", 986, val);
		}
		prmBuf[4] = val;
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerGetCookieRegStatus3(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 regVal = 0;
	SceUInt32 outLen = 0;
	SceUInt32 hwInfo;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 1025, "pdLibJigCmdPowerGetCookieRegStatus3");
	hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
	pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodPower.c", 1033, hwInfo);

	if ((hwInfo & 0x00FF0000u) >= 0x00800000u) {
		pdDbgPrint("%s:%d: error: unsupport use 0x4019cmd\n", "prodPower.c", 1038);
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PRODPWR_ERR_UNSUPPORTED;
	}
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1045, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1052, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_7D02157D(2, &regVal);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 1059, ret);
	} else {
		prmBuf[4] = (SceUInt8)(regVal & 0xFFu);
		prmBuf[5] = (SceUInt8)((regVal >> 8) & 0xFFu);
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerCtrlBatteryCharge(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 1085, "pdLibJigCmdPowerCtrlBatteryCharge");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1089, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1095, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (prmBuf[0] != 0u && prmBuf[0] != 1u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 1104, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_A920A2DF(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: scePdPowerCtrlBatteryCharge(), ret=0x%x\n",
		           "prodPower.c", 1111, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerGetACStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 regVal = 0;
	SceUInt32 cookieStatus = 0;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 1137, "pdLibJigCmdPowerGetACStatus");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1142, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1149, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt32 hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
		SceUInt8 usbIn = 0, acIn = 0;
		pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodPower.c", 1160, hwInfo);
		if ((hwInfo & 0x00FF0000u) < 0x00800000u) {
			ret = ScePdPower_7D02157D(1, &regVal);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 1180, ret);
				*prmLen = 0;
				return ret;
			}
			usbIn = (SceUInt8)((regVal & 0x100u) != 0u);
			acIn  = (SceUInt8)((regVal & 0x20u) != 0u);
		} else {
			ret = ScePdPower_565ADDDE(&cookieStatus);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: scePdPowerGetPowerReadCookieStatus ERROR! ret=0x%08x\n",
				           "prodPower.c", 1167, ret);
				*prmLen = 0;
				return ret;
			}
			pdDbgPrint("%s:%d: debug: scePdPowerGetPowerReadCookieStatus() = 0x%08x\n",
			           "prodPower.c", 1170, cookieStatus);
			usbIn = (SceUInt8)((cookieStatus & 0x20u) != 0u);
			acIn  = (SceUInt8)((cookieStatus & 0x04u) != 0u);
		}
		prmBuf[4] = usbIn;
		prmBuf[5] = acIn;
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerGetUSBChargerDetectionResult(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 regVal = 0;
	SceUInt32 cookieStatus = 0;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 1216,
	           "pdLibJigCmdPowerGetUSBChargerDetectionResult");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1221, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1228, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt32 hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
		SceUInt8 detRes = 0, detStat = 0;
		pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodPower.c", 1239, hwInfo);
		if ((hwInfo & 0x00FF0000u) < 0x00800000u) {
			ret = ScePdPower_7D02157D(2, &regVal);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 1262, ret);
				*prmLen = 0;
				return ret;
			}
			detRes  = (SceUInt8)((regVal >> 2) & 3u);
			detStat = (SceUInt8)((regVal & 0xFFu) >> 6);
		} else {
			ret = ScePdPower_565ADDDE(&cookieStatus);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: scePdPowerGetPowerReadCookieStatus ERROR! ret=0x%08x\n",
				           "prodPower.c", 1246, ret);
				*prmLen = 0;
				return ret;
			}
			pdDbgPrint("%s:%d: debug: scePdPowerGetPowerReadCookieStatus() = 0x%08x\n",
			           "prodPower.c", 1249, cookieStatus);
			detRes  = (SceUInt8)((cookieStatus >> 8) & 0x0Fu);
			detStat = (SceUInt8)((cookieStatus >> 22) & 0x03u);
			pdDbgPrint("%s:%d: debug: det_result=0x%02x\n", "prodPower.c", 1254, detRes);
			pdDbgPrint("%s:%d: debug: det_status=0x%02x\n", "prodPower.c", 1255, detStat);
		}
		prmBuf[4] = detRes;
		prmBuf[5] = detStat;
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerCtrlUdcdChargeSetting(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 1294,
	           "pdLibJigCmdPowerCtrlUdcdChargeSetting");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1299, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1306, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if ((prmBuf[0] & 0xFEu) != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 1313, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	s_udcdChargeParam = prmBuf[0];
	s_postCmdNo = 5;
	ret = PRODPWR_ERR_POST_EXEC;
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerCtrlManualChargeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 hwInfo;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 1339,
	           "pdLibJigCmdPowerCtrlManualChargeMode");
	hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
	pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodPower.c", 1348, hwInfo);

	if ((hwInfo & 0x00FF0000u) < 0x00800000u) {
		pdDbgPrint("%s:%d: error: unsupported cmd\n", "prodPower.c", 1381);
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PRODPWR_ERR_UNSUPPORTED;
	}
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1354, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1361, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if ((prmBuf[0] & 0xFEu) != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 1368, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdSyscon_C3835745(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: scePdSysconCtrlManualChargeMode ERROR! ret=0x%08x\n",
		           "prodPower.c", 1374, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerGetManualChargeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 mode = 0;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodPower.c", 1406,
	           "pdLibJigCmdPowerGetManualChargeMode");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1411, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1418, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = vshSysconGetManualChargeModeWrapper(&mode);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshSysconGetManualChargeMode ERROR! ret=0x%08x\n",
		           "prodPower.c", 1424, ret);
	} else {
		pdDbgPrint("%s:%d: debug: vshSysconGetManualChargeMode() = 0x%08x\n",
		           "prodPower.c", 1427, mode);
		prmBuf[4] = (SceUInt8)(mode & 0xFFu);
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

static int get_battery_u32(SceUInt8 *prmBuf, SceUInt32 *prmLen,
                           int (*getter)(SceUInt32 *), const char *errMsg, const char *dbgMsg,
                           int lineNull, int lineLen, int lineErr, int lineDbg)
{
	SceUInt32 val = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", lineNull, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", lineLen, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = getter(&val);
	if (ret < 0) {
		pdDbgPrint(errMsg, "prodPower.c", lineErr, ret);
	} else {
		pdDbgPrint(dbgMsg, "prodPower.c", lineDbg, val);
		prmBuf[4] = (SceUInt8)(val & 0xFFu);
		prmBuf[5] = (SceUInt8)((val >> 8) & 0xFFu);
		prmBuf[6] = (SceUInt8)((val >> 16) & 0xFFu);
		prmBuf[7] = (SceUInt8)((val >> 24) & 0xFFu);
		outLen = 4;
	}
	*prmLen = outLen;
	return ret;
}

static int wrap_batt_volt(SceUInt32 *v) { return ScePdPower_52B82A79(v); }
static int wrap_batt_cap(SceUInt32 *v)  { return ScePdPower_99FC1CAE(v); }
static int wrap_batt_temp(SceUInt32 *v) { return ScePdPower_89B2EBBD(v); }
static int wrap_batt_curr(SceUInt32 *v) { return ScePdPower_6F412384(v); }

int pdLibJigCmdPowerGetBatteryVolt(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return get_battery_u32(prmBuf, prmLen, wrap_batt_volt,
	                       "%s:%d: error: Get Battery Volt ERROR! ret=0x%08x\n",
	                       "%s:%d: debug: Battery Volt=0x%08x\n",
	                       1453, 1460, 1466, 1470);
}

int pdLibJigCmdPowerGetBatteryRemainCap(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return get_battery_u32(prmBuf, prmLen, wrap_batt_cap,
	                       "%s:%d: error: Get Battery RemainCap ERROR! ret=0x%08x\n",
	                       "%s:%d: debug: Battery RemainCap =0x%08x\n",
	                       1499, 1506, 1512, 1516);
}

int pdLibJigCmdPowerGetBatteryTemp(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return get_battery_u32(prmBuf, prmLen, wrap_batt_temp,
	                       "%s:%d: error: Get Battery Temp ERROR! ret=0x%08x\n",
	                       "%s:%d: debug: Battery Temp=0x%08x\n",
	                       1546, 1553, 1559, 1563);
}

int pdLibJigCmdPowerGetBatteryCurrent(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return get_battery_u32(prmBuf, prmLen, wrap_batt_curr,
	                       "%s:%d: error: Get Battery Current ERROR! ret=0x%08x\n",
	                       "%s:%d: debug: Battery Current=0x%08x\n",
	                       1592, 1599, 1605, 1609);
}

int pdLibJigCmdPowerGetBatteryRelativeCap(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 cap = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1638, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1645, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_305AD34A(&cap);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdPowerGetBatteryRelativeCap() ERROR! ret=0x%08x\n",
		           "prodPower.c", 1652, ret);
	} else {
		pdDbgPrint("%s:%d: debug: Battery RelativeCap = %d\n", "prodPower.c", 1655, (int)cap);
		prmBuf[4] = (SceUInt8)(cap & 0xFFu);
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerGetBatteryLifePercent(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 1684, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodPower.c", 1690, PRODPWR_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = scePowerGetBatteryLifePercent();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Get Battery Life Percent ERROR! ret=0x%08x\n",
		           "prodPower.c", 1697, ret);
	} else {
		prmBuf[4] = (SceUInt8)ret;
		outLen = 1;
		ret = 0;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerGetBatteryCalibData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 vCalRam = 0xFFFFu, vCal = 0xFFFFu, cCalRam = 0xFFFFu, cCal = 0xFFFFu;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodPower.c", 1738);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=9x%08x\n",
		           "prodPower.c", 1745, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_39C43C0A(&vCalRam, &vCal, &cCalRam, &cCal);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdPowerGetBatteryCalibData(), ret=0x%08x\n",
		           "prodPower.c", 1753, ret);
		*prmLen = 0;
		return ret;
	}

	pdDbgPrint("%s:%d: debug: voltageCalibRam=0x%04x, voltageCalib=0x%04x, currentCalibRam=0x%04x, currentCalib=0x%04x\n",
	           "prodPower.c", 1758, vCalRam, vCal, cCalRam, cCal);

	ret = pdLibIdStorageSetBatteryCalibVerify(vCal, cCal);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetBatteryCalibVerify(), ret=0x%08x\n",
		           "prodPower.c", 1763, ret);
	} else {
		prmBuf[4]  = (SceUInt8)(vCalRam & 0xFFu);
		prmBuf[5]  = (SceUInt8)(vCalRam >> 8);
		prmBuf[6]  = (SceUInt8)(vCal & 0xFFu);
		prmBuf[7]  = (SceUInt8)(vCal >> 8);
		prmBuf[8]  = (SceUInt8)(cCalRam & 0xFFu);
		prmBuf[9]  = (SceUInt8)(cCalRam >> 8);
		prmBuf[10] = (SceUInt8)(cCal & 0xFFu);
		prmBuf[11] = (SceUInt8)(cCal >> 8);
		outLen = 8;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerGetSysconBatteryCalibData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int vCalRam = -1, vCal = -1, cCalRam = -1, cCal = -1;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodPower.c", 1810);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=9x%08x\n",
		           "prodPower.c", 1817, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = vshSysconGetBatteryCalibData(&vCalRam, &vCal, &cCalRam, &cCal);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshSysconGetBatteryCalibData(), ret=0x%08x\n",
		           "prodPower.c", 1824, ret);
		*prmLen = 0;
		return ret;
	}

	pdDbgPrint("%s:%d: debug: voltageCalibRam=0x%04x, voltageCalib=0x%04x, currentCalibRam=0x%04x, currentCalib=0x%04x\n",
	           "prodPower.c", 1835,
	           (SceUInt16)vCalRam, (SceUInt16)vCal, (SceUInt16)cCalRam, (SceUInt16)cCal);

	ret = pdLibIdStorageSetBatteryCalibVerify((SceUInt16)vCal, (SceUInt16)cCal);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetBatteryCalibVerify(), ret=0x%08x\n",
		           "prodPower.c", 1840, ret);
	} else {
		prmBuf[4]  = (SceUInt8)(vCalRam & 0xFF);
		prmBuf[5]  = (SceUInt8)((vCalRam >> 8) & 0xFF);
		prmBuf[6]  = (SceUInt8)(vCal & 0xFF);
		prmBuf[7]  = (SceUInt8)((vCal >> 8) & 0xFF);
		prmBuf[8]  = (SceUInt8)(cCalRam & 0xFF);
		prmBuf[9]  = (SceUInt8)((cCalRam >> 8) & 0xFF);
		prmBuf[10] = (SceUInt8)(cCal & 0xFF);
		prmBuf[11] = (SceUInt8)((cCal >> 8) & 0xFF);
		outLen = 8;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	(void)prmBuf;
	if (prmLen != SCE_NULL)
		*prmLen = 0;
	return PRODPWR_ERR_UNSUPPORTED;
}

int pdLibJigCmdPowerCheckI2cCodec(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 chipRev = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodPower.c", 1888);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1895, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = pdLibAudioDevGetChipRev(&chipRev);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibAudioDevGetChipRev(), ret=0x%08x\n",
		           "prodPower.c", 1902, ret);
		ret = PRODPWR_ERR_I2C_CODEC;
	} else {
		pdDbgPrint("%s:%d: debug: Codec ChipRev: %d\n", "prodPower.c", 1906, chipRev);
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerCheckI2cCodecHdmi(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 chipRev = 0;
	SceUInt8 devId[5];
	SceUInt8 status = 0;
	int ret;

	memset(devId, 0, sizeof(devId));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodPower.c", 1930);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1937, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = pdLibAudioDevGetChipRev(&chipRev);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibAudioDevGetChipRev(), ret=0x%08x\n",
		           "prodPower.c", 1944, ret);
		ret = PRODPWR_ERR_I2C_CODEC;
	} else {
		pdDbgPrint("%s:%d: debug: Codec ChipRev: %d\n", "prodPower.c", 1948, chipRev);
		ret = ScePdHdmi_4E59C99B(devId, 5, &status);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: scePdHdmiGetDeviceID() : 0x%08x\n",
			           "prodPower.c", 1953, ret);
			ret = PRODPWR_ERR_I2C_HDMI;
		} else {
			ret = 0;
		}
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerCheckI2cCamCodec(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 chipRev = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodPower.c", 1977);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 1984, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdCamera_CC73FCE5(0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Camera(front) I2C check error(%d)\n", "prodPower.c", 1991, ret);
		*prmLen = 0;
		return PRODPWR_ERR_I2C_FRONT_CAM;
	}
	ret = ScePdCamera_CC73FCE5(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Camera(back) I2C check error(%d)\n", "prodPower.c", 1999, ret);
		*prmLen = 0;
		return PRODPWR_ERR_I2C_BACK_CAM;
	}
	ret = pdLibAudioDevGetChipRev(&chipRev);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibAudioDevGetChipRev(), ret=0x%08x\n",
		           "prodPower.c", 2007, ret);
		*prmLen = 0;
		return PRODPWR_ERR_I2C_CODEC;
	}
	pdDbgPrint("%s:%d: debug: Codec ChipRev: %d\n", "prodPower.c", 2011, chipRev);
	*prmLen = 0;
	return 0;
}

int pdLibJigCmdPowerCheckI2cAll(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 chipRev = 0;
	SceUInt8 devId[5];
	SceUInt8 status = 0;
	int ret;

	memset(devId, 0, sizeof(devId));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodPower.c", 2035);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 2042, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdCamera_CC73FCE5(0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Camera(front) I2C check error(%d)\n", "prodPower.c", 2049, ret);
		*prmLen = 0;
		return PRODPWR_ERR_I2C_FRONT_CAM;
	}
	ret = ScePdCamera_CC73FCE5(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Camera(back) I2C check error(%d)\n", "prodPower.c", 2057, ret);
		*prmLen = 0;
		return PRODPWR_ERR_I2C_BACK_CAM;
	}
	ret = pdLibAudioDevGetChipRev(&chipRev);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibAudioDevGetChipRev(), ret=0x%08x\n",
		           "prodPower.c", 2065, ret);
		*prmLen = 0;
		return PRODPWR_ERR_I2C_CODEC;
	}
	pdDbgPrint("%s:%d: debug: Codec ChipRev: %d\n", "prodPower.c", 2069, chipRev);
	ret = ScePdHdmi_4E59C99B(devId, 5, &status);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdHdmiGetDeviceID() : 0x%08x\n",
		           "prodPower.c", 2074, ret);
		*prmLen = 0;
		return PRODPWR_ERR_I2C_HDMI;
	}
	*prmLen = 0;
	return 0;
}

int pdLibJigCmdPowerCheckI2cHdmi(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 devId[5];
	SceUInt8 status = 0;
	int ret;

	memset(devId, 0, sizeof(devId));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodPower.c", 2101);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 2108, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdHdmi_4E59C99B(devId, 5, &status);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdHdmiGetDeviceID() : 0x%08x\n",
		           "prodPower.c", 2115, ret);
		ret = PRODPWR_ERR_I2C_HDMI;
	} else {
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerCtrlAcSupply(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 2137, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 2143, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (prmBuf[0] != 0u && prmBuf[0] != 1u) {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodPower.c", 2152, prmBuf[0]);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_F89704F2(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 2159, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerReadAbbyReg(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 regVal = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 2186, SCE_PD_ERROR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodPower.c", 2193, (unsigned long)*prmLen, SCE_PD_ERROR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt16 addr = (SceUInt16)((SceUInt16)prmBuf[0] | ((SceUInt16)prmBuf[1] << 8));
		ret = ScePdPower_501769CC(addr, &regVal);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 2202, ret);
		} else {
			pdDbgPrint("%s:%d: debug: Abby Reg READ adrs=0x%04x data=0x%04x\n",
			           "prodPower.c", 2206, addr, regVal);
			prmBuf[4] = (SceUInt8)(regVal & 0xFFu);
			prmBuf[5] = (SceUInt8)(regVal >> 8);
			outLen = 2;
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerWriteAbbyReg(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 2237, SCE_PD_ERROR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodPower.c", 2244, (unsigned long)*prmLen, SCE_PD_ERROR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt16 addr = (SceUInt16)((SceUInt16)prmBuf[0] | ((SceUInt16)prmBuf[1] << 8));
		SceUInt16 data = (SceUInt16)((SceUInt16)prmBuf[2] | ((SceUInt16)prmBuf[3] << 8));
		pdDbgPrint("%s:%d: debug: Abby Reg WRITE adrs=0x%04x data=0x%04x\n",
		           "prodPower.c", 2252, addr, data);
		ret = ScePdPower_DFB6D39A(addr, data);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 2256, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerReadCookieReg(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 regVal = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 2284, SCE_PD_ERROR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodPower.c", 2291, (unsigned long)*prmLen, SCE_PD_ERROR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdPower_7D02157D(prmBuf[0], &regVal);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 2300, ret);
	} else {
		pdDbgPrint("%s:%d: debug: Cookie Reg READ adrs=0x%02x data=0x%04x\n",
		           "prodPower.c", 2304, prmBuf[0], regVal);
		prmBuf[4] = (SceUInt8)(regVal & 0xFFu);
		prmBuf[5] = (SceUInt8)(regVal >> 8);
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdPowerWriteCookieReg(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 2335, SCE_PD_ERROR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 3u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%lu) ret=0x%08x\n",
		           "prodPower.c", 2342, (unsigned long)*prmLen, SCE_PD_ERROR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	{
		SceUInt8 addr = prmBuf[0];
		SceUInt16 data = (SceUInt16)((SceUInt16)prmBuf[1] | ((SceUInt16)prmBuf[2] << 8));
		pdDbgPrint("%s:%d: debug: Cookie Reg WRITE adrs=0x%02x data=0x%04x\n",
		           "prodPower.c", 2350, addr, data);
		ret = ScePdPower_FB528D55(addr, data);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "prodPower.c", 2354, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerSetMicroUsbPort(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 info = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 2377, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodPower.c", 2384, PRODPWR_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	s_microUsbPort = prmBuf[0];
	switch (s_microUsbPort) {
	case 0:
	case 1:
		s_postCmdNo = 6;
		ret = PRODPWR_ERR_POST_EXEC;
		break;
	case 2:
	case 3:
		ret = ScePdSyscon_96F943D0(&info);
		pdDbgPrint("%s:%d: debug: microUsbState : 0x%08x\n", "prodPower.c", 2399, info);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: scePdSysconGetMicroUsbInfo() : 0x%08x\n",
			           "prodPower.c", 2401, ret);
		} else if ((info & 0xFF00u) == 0x400u) {
			s_postCmdNo = 6;
			ret = PRODPWR_ERR_POST_EXEC;
		} else {
			pdDbgPrint("%s:%d: error: unsupported port : 0x%02x\n",
			           "prodPower.c", 2406, s_microUsbPort);
			ret = PRODPWR_ERR_INVALID_ARG;
		}
		break;
	default:
		pdDbgPrint("%s:%d: error: Parameter error. port : 0x%02x\n",
		           "prodPower.c", 2412, s_microUsbPort);
		ret = PRODPWR_ERR_INVALID_ARG;
		break;
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdPowerGetTemperature(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 temp = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodPower.c", 2438, PRODPWR_ERR_INVALID_ARG);
		return PRODPWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodPower.c", 2445, (long)*prmLen, PRODPWR_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODPWR_ERR_INVALID_ARG;
	}

	ret = ScePdSyscon_7E6E369F(&temp);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibPowerDevGetTemperature(), ret=0x%08x\n",
		           "prodPower.c", 2452, ret);
	} else {
		prmBuf[4] = (SceUInt8)(temp & 0xFFu);
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdGetDeviceInfoHeadless(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return pdLibJigCmdPowerCheckI2cCodec(prmBuf, prmLen);
}

int pdLibJigCmdGetDeviceInfoPortable(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return pdLibJigCmdPowerCheckI2cCamCodec(prmBuf, prmLen);
}

int pdLibJigCmdGetDeviceInfoDolce(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return pdLibJigCmdPowerCheckI2cHdmi(prmBuf, prmLen);
}
