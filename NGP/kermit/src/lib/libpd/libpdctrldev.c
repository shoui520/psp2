/*
 * NGP/kermit/src/lib/libpd/libpdctrldev.c
 *
 * Factory controller device & analog pad (AP) NVS calibration library
 * wrapping ScePdCtrl syscalls.
 */

#include "libpd.h"

#define PD_CTRL_ERR_PARAM           ((int)0x80EE4C01)
#define PD_CTRL_ERR_VERIFY_MISMATCH ((int)0x80EE4C02)
#define PD_CTRL_ERR_CAL_RANGE       ((int)0x80EE4C03)
#define PD_CTRL_ERR_BUF_TOO_SMALL   ((int)0x80EE4C04)

int pdLibCtrlInit(void);
int pdLibCtrlTerm(void);
int pdLibCtrlDevSetSamplingMode(int mode);
int pdLibCtrlGetBuffer(int type, int port, SceCtrlData *padData, int count);

static SceUInt32 s_prevButtons = 0;

int pdLibCtrlDevInit(void)
{
	return pdLibCtrlInit();
}

int pdLibCtrlDevTerm(void)
{
	return pdLibCtrlTerm();
}

int pdLibCtrlDevReadPositive(int type, int port, SceCtrlData *pad, int count)
{
	int ret = pdLibCtrlGetBuffer(type, port, pad, count);
	if (ret < 0)
		PD_LOG_ERR("libpdctrldev.c", 64, "pdLibCtrlGetBuffer(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibCtrlDevCheckMaskOff(SceUInt32 mask)
{
	SceCtrlData pad;
	int ret = pdLibCtrlGetBuffer(0, 0, &pad, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 85, "pdLibCtrlGetBuffer(), ret=0x%08x\n", ret);
		return ret;
	}
	return (pad.buttons & mask) == 0;
}

int pdLibCtrlDevWaitNewPress(SceUInt32 *outNewButtons)
{
	SceCtrlData pad;
	int ret;

	do {
		ret = pdLibCtrlGetBuffer(0, 0, &pad, 1);
		if (ret < 0) {
			PD_LOG_ERR("libpdctrldev.c", 113, "sceCtrlReadBufferPositive = 0x%08x\n", ret);
			return ret;
		}
	} while (pad.buttons == s_prevButtons);

	*outNewButtons = pad.buttons & ~s_prevButtons;
	s_prevButtons = pad.buttons;
	return ret;
}

int pdLibCtrlDevApReset(void)
{
	return ScePdCtrl_CF104E1E();
}

int pdLibCtrlDevApGetParam(void *param, SceSize size)
{
	(void)size;
	return ScePdCtrl_06F2E393(param);
}

int pdLibCtrlWriteApParam(const SceUInt8 param[16])
{
	SceUInt8 readBack[16];
	int i, ret;

	ret = ScePdCtrl_6ABEDAF6(param, 16);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 254, "scePdCtrlAPWriteParamNVS : 0x%08x\n", ret);
		return ret;
	}

	ret = ScePdCtrl_D088EF39(readBack, 16);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 261, "scePdCtrlAPReadParamNVS : 0x%08x\n", ret);
		return ret;
	}

	PD_LOG_DBG("libpdctrldev.c", 265, "readValue = ");
	for (i = 0; i < 16; ++i)
		PD_LOG_DBG("libpdctrldev.c", 267, "%02x", readBack[i]);
	PD_LOG_DBG("libpdctrldev.c", 269, "\n");

	return (memcmp(param, readBack, 16) == 0) ? SCE_OK : PD_CTRL_ERR_VERIFY_MISMATCH;
}

int pdLibCtrlDevCalibrateAp(SceUInt8 param[16])
{
	SceUInt32 lxMin, lxMax, lyMin, lyMax;
	SceUInt32 rxMin, rxMax, ryMin, ryMax;
	int ret;
	int flags = 0;

	ret = ScePdCtrl_06F2E393(param);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 163, "scePdCtrlApGetParam : 0x%08x\n", ret);
		return ret;
	}

	lxMin = (SceUInt32)param[0]  | ((SceUInt32)param[1]  << 8);
	lxMax = (SceUInt32)param[2]  | ((SceUInt32)param[3]  << 8);
	lyMin = (SceUInt32)param[4]  | ((SceUInt32)param[5]  << 8);
	lyMax = (SceUInt32)param[6]  | ((SceUInt32)param[7]  << 8);
	rxMin = (SceUInt32)param[8]  | ((SceUInt32)param[9]  << 8);
	rxMax = (SceUInt32)param[10] | ((SceUInt32)param[11] << 8);
	ryMin = (SceUInt32)param[12] | ((SceUInt32)param[13] << 8);
	ryMax = (SceUInt32)param[14] | ((SceUInt32)param[15] << 8);

	if (lxMin > 0x7FFFu || lyMin > 0x7FFFu || rxMin > 0x7FFFu || ryMin > 0x7FFFu) {
		PD_LOG_ERR("libpdctrldev.c", 179, "MIN > 0x8000\n");
		return PD_CTRL_ERR_CAL_RANGE;
	}
	if (lxMax <= 0x8000u || lyMax <= 0x8000u || rxMax <= 0x8000u || ryMax <= 0x8000u) {
		PD_LOG_ERR("libpdctrldev.c", 185, "MAX < 0x8000\n");
		return PD_CTRL_ERR_CAL_RANGE;
	}
	if ((lxMax - lxMin) <= 0x6400u || (lyMax - lyMin) <= 0x6400u ||
	    (rxMax - rxMin) <= 0x6400u || (ryMax - ryMin) <= 0x6400u) {
		PD_LOG_ERR("libpdctrldev.c", 191, "MAX - MIN < 0x6400\n");
		return PD_CTRL_ERR_CAL_RANGE;
	}

	ret = pdLibCtrlDevSetSamplingMode(0);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 199, "pdLibCtrlDevSetSamplingMode() : 0x%08x\n", ret);
		return ret;
	}

	ret = pdLibCtrlWriteApParam(param);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 206, "pdLibCtrlWriteApParam : 0x%08x\n", ret);
		return ret;
	}

	if (lxMax > 0xFFBFu) flags |= 0x01;
	if (lxMin == 0u)     flags |= 0x02;
	if (lyMax > 0xFFBFu) flags |= 0x04;
	if (lyMin == 0u)     flags |= 0x08;
	if (rxMax > 0xFFBFu) flags |= 0x10;
	if (rxMin == 0u)     flags |= 0x20;
	if (ryMax > 0xFFBFu) flags |= 0x40;
	if (ryMin == 0u)     flags |= 0x80;
	return flags;
}

int pdLibCtrlDevApReadParamNvs(void *buf, SceSize size)
{
	SceUInt8 tmp[16];
	int ret;

	if (buf == SCE_NULL) {
		PD_LOG_ERR("libpdctrldev.c", 291, "Parameter Error\n");
		return PD_CTRL_ERR_PARAM;
	}
	if (size < 16)
		return PD_CTRL_ERR_BUF_TOO_SMALL;

	memset(tmp, 0, sizeof(tmp));
	ret = ScePdCtrl_D088EF39(tmp, 16);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 305, "scePdCtrlAPReadParamNVS : 0x%08x\n", ret);
		return ret;
	}
	memcpy(buf, tmp, 16);
	return (int)(size - 16);
}

int pdLibCtrlDevGetIfConnect(int *connected)
{
	return ScePdCtrl_29483FED(connected);
}

int pdLibCtrlDevGetStatus(void)
{
	return ScePdCtrl_31E63B75();
}

int pdLibCtrlDevApGetDeviceInfo(void *info)
{
	SceUInt8 tmp[12];
	int ret;

	if (info == SCE_NULL) {
		PD_LOG_ERR("libpdctrldev.c", 334, "Parameter Error!(NULL)\n");
		return PD_CTRL_ERR_PARAM;
	}

	memset(tmp, 0, sizeof(tmp));
	ret = ScePdCtrl_30ACF1F3(tmp, 12);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrldev.c", 342, "scePdCtrlAPGetDeviceInfo(), ret=0x%08x\n", ret);
		return ret;
	}
	memcpy(info, tmp, 9);
	return ret;
}

int pdLibCtrlDevReadBufferPositive(int type, int port, SceCtrlData *pad, int count)
{
	return pdLibCtrlDevReadPositive(type, port, pad, count);
}

int pdLibCtrlDevReadBuffer(int port, int mode, SceCtrlData *pad, int count)
{
	return pdLibCtrlDevReadPositive(mode, port, pad, count);
}

int pdLibCtrlDevReadMulti(int port, int mode, SceCtrlData *pad, int count)
{
	return pdLibCtrlDevReadPositive(mode, port, pad, count);
}

int pdLibCtrlDevIsKeyReleased(void)
{
	return pdLibCtrlDevCheckMaskOff(0xFFFFFFFFu);
}

int pdLibCtrlDevWaitInputKey(SceUInt32 *outNewButtons)
{
	return pdLibCtrlDevWaitNewPress(outNewButtons);
}

int pdLibCtrlDevApInitParam(int mode)
{
	(void)mode;
	return pdLibCtrlDevApReset();
}

int pdLibCtrlDevApParamCheck(void *param, SceSize size)
{
	(void)size;
	return pdLibCtrlDevCalibrateAp((SceUInt8 *)param);
}

int pdLibCtrlDevWriteApParam(const void *param)
{
	return pdLibCtrlWriteApParam((const SceUInt8 *)param);
}

int pdLibCtrlDevReadApParam(void *buf)
{
	return pdLibCtrlDevApReadParamNvs(buf, 16);
}

int pdLibCtrlDevGetApDataRaw(void *buf, SceSize size)
{
	(void)size;
	return ScePdCtrl_06F2E393(buf);
}

int pdLibCtrlDevGetApDeviceInfo(void *info)
{
	return pdLibCtrlDevApGetDeviceInfo(info);
}
