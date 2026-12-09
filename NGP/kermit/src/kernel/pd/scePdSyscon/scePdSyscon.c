#include "pd_common.h"

typedef struct ScePdSysconPacket {
	SceUInt8 header[0x10];
	SceUInt8 tx[0x20];
	SceUInt8 rx[0x24];
	void *extraBuf;
	SceSize extraSize;
	SceUInt8 reserved[0x24];
} ScePdSysconPacket;

typedef struct ScePdSysconTouchPoint {
	SceUInt16 x;
	SceUInt16 y;
	SceUInt8 forceX;
	SceUInt8 forceY;
	SceUInt8 info;
	SceUInt8 id;
} ScePdSysconTouchPoint;

typedef struct ScePdSysconTouchReport {
	ScePdSysconTouchPoint points[8];
	SceUInt16 auxX;
	SceUInt16 auxY;
	SceUInt16 timestamp;
	SceUInt8 raw[60];
	SceUInt8 checksum;
	SceUInt8 statusFlags;
	SceUInt8 vendorByte0;
	SceUInt8 vendorByte1;
} ScePdSysconTouchReport;

typedef struct ScePdSysconCmd04Info {
	SceUInt32 status;
	SceUInt16 values[3];
	SceUInt16 pad;
} ScePdSysconCmd04Info;

typedef struct ScePdSysconTouchVendorHalf {
	SceUInt16 w0;
	SceUInt16 w1;
	SceUInt16 w2;
	SceUInt8 b6;
	SceUInt8 b7;
	SceUInt16 pad;
} ScePdSysconTouchVendorHalf;

typedef struct ScePdSysconTouchVendorInfo {
	ScePdSysconTouchVendorHalf front;
	ScePdSysconTouchVendorHalf back;
} ScePdSysconTouchVendorInfo;

/* Imported SceSysmemForDriver helpers */
extern void sceKernelApiDeclareTypeUInt64(void);
extern void sceKernelApiDeclareTypeUInt32(void);

/* Imported ScePowerForDriver */
extern int ScePowerForDriver_ACC857A4(int a0, int a1, int a2, int a3);

/* Imported SceSysconForDriver functions */
extern int SceSysconForDriver_00AE3AEB(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_012B57B3(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_02350352(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_030D447F(void *outRaw);
extern int SceSysconForDriver_08A561C7(void *outBuf);
extern int SceSysconForDriver_0D0B6D25(int a0, int a1, int a2, int a3);
extern int sceSysconNvsWriteData(SceUInt32 addr, const void *buf, SceSize size);
extern int SceSysconForDriver_145F59A4(SceUInt32 *outVal);
extern int SceSysconForDriver_14B99945(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_1546A141(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_1C29C00E(SceUInt32 *outVal);
extern int SceSysconForDriver_240A604E(int param);
extern int SceSysconForDriver_253CC522(SceUInt16 *outVal);
extern int SceSysconForDriver_2659535C(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_26E36625(int a0, SceSize size, const void *buf);
extern int SceSysconForDriver_27758A64(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_285594F8(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_299B1CE7(SceUInt32 addr, void *buf, SceSize size);
extern int SceSysconForDriver_29CF4335(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_2A61ACE1(SceUInt32 *outVal);
extern int SceSysconForDriver_2E6D97CD(SceUInt32 *outVal);
extern int SceSysconForDriver_2EC6D55D(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_3168F3AF(SceUInt32 *out0, SceUInt32 *out1);
extern int SceSysconForDriver_32B2DB3D(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_33B5CDB3(SceUInt32 *outVal);
extern int SceSysconForDriver_34574496(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_351946B0(SceUInt32 *outVal);
extern int SceSysconForDriver_357CC9D9(int a0, int a1);
extern int SceSysconForDriver_3664E2C0(SceUInt32 *outVal);
extern int SceSysconForDriver_36AC812B(int a0, SceSize size, void *buf);
extern int SceSysconForDriver_373ECF8A(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_3843D657(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_3B354824(void *outBuf);
extern int SceSysconForDriver_3B57B777(void *outBuf);
extern int SceSysconForDriver_3C3B949C(SceUInt32 *outVal);
extern int SceSysconForDriver_3C80B529(int a0, SceSize size, void *buf);
extern int SceSysconForDriver_3E09A1F4(SceUInt32 *outVal);
extern int SceSysconForDriver_3FDD29D6(int a0, int a1, int a2, int a3);
extern int sceSysconCtrlDeviceReset(int device, int enable);
extern int SceSysconForDriver_41942B50(SceUInt32 *outVal);
extern int SceSysconForDriver_4295D497(int a0, int a1, int a2, int a3);
extern int sceSysconJigOpenPort(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_451C1662(int a0, int a1, int a2, int a3);
extern int sceSysconJigClosePort(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_487D97F3(int a0, void *buf, SceSize size);
extern int SceSysconForDriver_490C5548(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_4A184B7C(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_4BC63A40(int a0, int a1, int a2, int a3);
extern SceUInt64 SceSysconForDriver_4D588A0A(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_4E0EB57B(int a0, const void *buf, SceSize size);
extern int SceSysconForDriver_4FEC564C(SceUInt32 *outVal);
extern int SceSysconForDriver_51164951(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_59DC5938(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_5A614349(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_6A093056(SceUInt32 *outVal);
extern int SceSysconForDriver_6D65B70F(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_727F985A(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_730E4725(SceUInt32 *outVal);
extern int SceSysconForDriver_76506A57(int a0, int a1, void *buf, SceSize size);
extern int SceSysconForDriver_769F9AC4(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_79074DE4(SceUInt32 *outVal);
extern int SceSysconForDriver_79E6DD8B(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_7BAFE083(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_7BFA95DA(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_7BFBA09E(int a0, int a1, SceSize size, const void *buf);
extern int SceSysconForDriver_7D25F6D2(int a0, SceUInt8 *outVal);
extern int SceSysconForDriver_7DE84CE3(int a0, int a1, int a2, int a3);
extern int sceSysconNvsSetRunMode(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_86BAAF7D(int a0, int a1, int a2, int a3);
extern int sceSysconBatterySWReset(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_87FF8041(int a0, int a1, int a2, int a3);
extern int sceSysconSetPowerMode(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_8D7724C0(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_92D2C6A4(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_933D813F(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_93FE51F5(SceUInt32 *outVal);
extern int sceSysconErnieShutdown(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_956D07CB(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_95C16911(SceUInt32 addr, const void *buf, SceSize size);
extern int SceSysconForDriver_965C68C3(void *outBuf);
extern int SceSysconForDriver_99A254A9(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_9A4F4B7C(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_9ADD60D2(int a0, int a1, int a2, int a3);
extern int sceSysconCmdExec(ScePdSysconPacket *pkt, SceUInt32 flags);
extern int SceSysconForDriver_9B6A6F64(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_9B6B8BB9(SceUInt32 *outVal);
extern int SceSysconForDriver_9CA6EB70(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_9DA2A5AB(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_9F9156BE(const void *inBuf, void *outBuf);
extern int SceSysconForDriver_A1F1B973(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_A2FE9BF9(SceUInt32 *outVal);
extern int SceSysconForDriver_A5AB19B1(int a0, SceUInt16 *outVal);
extern int SceSysconForDriver_A6F05153(int a0, void *buf, SceSize size);
extern int sceSysconNvsReadData(SceUInt32 addr, void *buf, SceSize size);
extern SceUInt32 SceSysconForDriver_B7BCC638(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_B7E294AF(SceUInt16 *outVals);
extern int SceSysconForDriver_B832B72C(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_B872E904(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_B8F4F4E3(int param);
extern int SceSysconForDriver_B9EA2FA8(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_BA09F171(SceUInt32 *out0, SceUInt32 *out1);
extern int SceSysconForDriver_BF5CDB61(int a0, void *buf, SceSize size);
extern int SceSysconForDriver_C0F215B7(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_C314B64B(SceUInt8 *outBuf);
extern int SceSysconForDriver_C3504ADE(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_C4A61241(SceUInt32 *outVal);
extern int SceSysconForDriver_C51B4E6F(void *outBuf);
extern int SceSysconForDriver_C6A2C9EF(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_CB41B531(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_CCA56A16(int a0, int a1);
extern int SceSysconForDriver_CD73079D(SceUInt32 *outVal);
extern int SceSysconForDriver_CE346793(SceSize size, const void *buf);
extern int SceSysconForDriver_CF5B2F2F(SceUInt32 *outVal);
extern int sceSysconJigSetConfig(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_D2ADABCA(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_D6F6D472(SceUInt32 *outVal);
extern int SceSysconForDriver_D7BEFF8B(SceUInt32 *outVal);
extern int SceSysconForDriver_D7F5A797(int a0, int a1, int a2, int a3);
extern int sceSysconCtrlHostOutputViaDongle(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_DFB024C4(SceUInt32 *outVal);
extern int SceSysconForDriver_E1885F68(SceUInt32 *outVal);
extern int SceSysconForDriver_E26488B9(SceUInt32 addr, const void *buf, SceSize size);
extern int SceSysconForDriver_E7893732(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_E7F5D3DC(SceUInt32 *outVal);
extern int SceSysconForDriver_EBE3262C(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_EF810687(SceUInt32 *outVal);
extern int SceSysconForDriver_F648BE61(const void *inBuf, void *outBuf);
extern int SceSysconForDriver_F6D4DDC4(SceUInt32 *outVal);
extern int SceSysconForDriver_F87679EE(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_F93CF833(SceUInt32 *outVal);
extern int SceSysconForDriver_F9584DC9(int a0, int a1, const void *buf, SceSize size);
extern int SceSysconForDriver_F99BC858(SceUInt32 *outVal);
extern int SceSysconForDriver_FD65FFCB(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_FDB3AE9D(SceUInt16 *outVals);

static void pdSysconParseTouchReport(ScePdSysconTouchReport *out, const SceUInt8 *raw)
{
	SceUInt32 sum = 0U;
	int i;

	for (i = 0; i < 8; i++) {
		const SceUInt8 *p = &raw[i * 6];
		out->points[i].id = p[0];
		out->points[i].x = (SceUInt16)((SceUInt32)p[1] | (((SceUInt32)p[2] & 7U) << 8));
		out->points[i].y = (SceUInt16)((SceUInt32)p[3] | (((SceUInt32)p[4] & 7U) << 8));
		out->points[i].forceX = (SceUInt8)(p[2] >> 3);
		out->points[i].forceY = (SceUInt8)(p[4] >> 3);
		out->points[i].info = p[5];
	}

	out->auxY = (SceUInt16)(((SceUInt32)raw[49] >> 4) | ((SceUInt32)raw[50] << 4));
	out->auxX = (SceUInt16)((SceUInt32)raw[48] | (((SceUInt32)raw[49] & 0x0FU) << 8));
	out->statusFlags = raw[51];
	out->timestamp = (SceUInt16)((SceUInt32)raw[52] | ((SceUInt32)raw[53] << 8));
	out->vendorByte0 = raw[54];
	out->vendorByte1 = raw[55];

	for (i = 0; i < 51; i++) {
		sum += raw[i];
	}
	out->checksum = (SceUInt8)sum;

	for (i = 0; i < 60; i++) {
		out->raw[i] = raw[i];
	}
}

int module_start(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return SCE_KERNEL_STOP_SUCCESS;
}

int ScePdSyscon_C9933F7D(void)
{
	SceUInt32 state = sceSyscallEnter();

	sceSyscallLeave(state);
	return (int)0x80020002U;
}

int ScePdSyscon_BF1187D5(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_0D0B6D25(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

SceUInt32 ScePdSyscon_B70F0487(void)
{
	SceUInt32 ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconGetHardwareInfo();
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F128AA49(void *userOutBuf)
{
	SceUInt8 kBuf[16];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_965C68C3(kBuf);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, sizeof(kBuf));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

SceUInt64 ScePdSyscon_F4199D56(int a0, int a1, int a2, int a3)
{
	SceUInt64 ret;
	SceUInt32 state = sceSyscallEnter();

	sceKernelApiDeclareTypeUInt64();
	ret = SceSysconForDriver_4D588A0A(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

SceUInt32 ScePdSyscon_D4D4067A(int a0, int a1, int a2, int a3)
{
	SceUInt32 ret;
	SceUInt32 state = sceSyscallEnter();

	sceKernelApiDeclareTypeUInt32();
	ret = SceSysconForDriver_B7BCC638(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_25FDF55E(ScePdSysconCmd04Info *userOutInfo)
{
	ScePdSysconPacket pkt;
	ScePdSysconCmd04Info kInfo;
	SceUInt32 count;
	SceUInt32 i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutInfo == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 4U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			kInfo.status = (SceUInt32)pkt.rx[4] |
				       ((SceUInt32)pkt.rx[5] << 8) |
				       ((SceUInt32)pkt.rx[6] << 16) |
				       ((SceUInt32)pkt.rx[7] << 24);
			count = ((SceUInt32)pkt.rx[2] - 6U) >> 1;
			if (count > 3U) {
				count = 3U;
			}
			for (i = 0U; i < count; i++) {
				kInfo.values[i] = (SceUInt16)((SceUInt32)pkt.rx[8U + (i * 2U)] |
							      ((SceUInt32)pkt.rx[9U + (i * 2U)] << 8));
			}
			ret = sceKernelCopyToUser(userOutInfo, &kInfo, sizeof(kInfo));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_FDFDFFAF(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_CF5B2F2F(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A1FF08E8(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_D7BEFF8B(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_0B9F93FE(SceUInt32 *userOut0, SceUInt32 *userOut1)
{
	SceUInt32 k0 = 0U;
	SceUInt32 k1 = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut0 == NULL || userOut1 == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_3168F3AF(&k0, &k1);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut0, &k0, sizeof(k0));
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOut1, &k1, sizeof(k1));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_CE14DD94(SceUInt32 *userOut0, SceUInt32 *userOut1)
{
	SceUInt32 k0 = 0U;
	SceUInt32 k1 = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut0 == NULL || userOut1 == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_BA09F171(&k0, &k1);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut0, &k0, sizeof(k0));
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOut1, &k1, sizeof(k1));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_5F4218A5(SceUInt16 param)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	pkt.tx[0] = 0x80U;
	pkt.tx[1] = 0U;
	pkt.tx[2] = 3U;
	pkt.tx[3] = (SceUInt8)(param & 0xFFU);
	pkt.tx[4] = (SceUInt8)(param >> 8);
	pkt.extraBuf = NULL;
	pkt.extraSize = 0U;
	ret = sceSysconCmdExec(&pkt, 0U);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_E8DDC272(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_9B6A6F64(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_B2310EC7(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_51164951(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_CCCDBB16(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_373ECF8A(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_BA27EEFB(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_2659535C(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_1DC76008(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_4295D497(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_DF03B815(int param, void *userOutBuf, SceSize size)
{
	SceUInt8 kBuf[24];
	int ret;
	int cpy;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		if (size > sizeof(kBuf)) {
			size = sizeof(kBuf);
		}
		ret = SceSysconForDriver_487D97F3(param, kBuf, size);
		if (ret >= 0) {
			cpy = sceKernelCopyToUser(userOutBuf, kBuf, (SceSize)ret);
			if (cpy < 0) {
				ret = cpy;
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_3DDEF599(SceUInt32 addr, void *userOutBuf, SceSize size)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if ((addr - 0xE0U) > 31U || (addr + size) > 0x100U || userOutBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_299B1CE7(addr, kBuf, size);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_9D4B56BE(SceUInt32 addr, const void *userInBuf, SceSize size)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if ((addr - 0xE0U) > 31U || (addr + size) > 0x100U || userInBuf == NULL || (size - 1U) > 23U) {
		ret = 0;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, size);
		if (ret >= 0) {
			ret = SceSysconForDriver_E26488B9(addr, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_16F181FE(int param, void *userOutBuf, SceSize size)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_BF5CDB61(param, kBuf, size);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_9721FEFB(int param, const void *userInBuf, SceSize size)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, sizeof(kBuf));
		if (ret >= 0) {
			ret = SceSysconForDriver_4E0EB57B(param, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A7287919(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconCtrlHostOutputViaDongle(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F275309E(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_33B5CDB3(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_8D99E4E3(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconSetPowerMode(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_5F12C722(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconErnieShutdown(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F8F42F3D(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_3E09A1F4(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_44FD71DB(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_F6D4DDC4(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_929AA97B(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_00AE3AEB(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_80B9A91B(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_145F59A4(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_3DE3FB5B(void *userOutBuf)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 1U;
		pkt.tx[1] = 1U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, &pkt.rx[4], 8U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_8203355C(void *userOutBuf)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 2U;
		pkt.tx[1] = 1U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, &pkt.rx[4], 12U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_DAFD4442(void *userOutBuf)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 4U;
		pkt.tx[1] = 1U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, &pkt.rx[4], 12U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_BFBF828F(void *userOutBuf)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x11U;
		pkt.tx[1] = 1U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, &pkt.rx[4], 4U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_2657D9AC(void *userOutBuf)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x12U;
		pkt.tx[1] = 1U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, &pkt.rx[4], 8U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_5381346D(void *userOutBuf)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x13U;
		pkt.tx[1] = 1U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, &pkt.rx[4], 8U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_3E89FBB0(SceUInt8 val)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = 0x80U;
	pkt.tx[1] = 1U;
	pkt.tx[2] = 2U;
	pkt.tx[3] = val;
	ret = sceSysconCmdExec(&pkt, 0U);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_519F2517(SceUInt16 *userOutBuf)
{
	SceUInt16 kRaw[8];
	SceUInt16 kOut[8];
	int i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_B7E294AF(kRaw);
		if (ret >= 0) {
			for (i = 0; i < 8; i++) {
				kOut[i] = kRaw[i];
			}
			ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_80C93B62(SceUInt16 *userOutBuf)
{
	SceUInt16 kRaw[8];
	SceUInt16 kOut[8];
	int i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_FDB3AE9D(kRaw);
		if (ret >= 0) {
			for (i = 0; i < 8; i++) {
				kOut[i] = kRaw[i];
			}
			ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_99E885C2(void *userOutBuf)
{
	SceUInt8 kRaw[12];
	SceUInt8 kOut[12];
	int i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_C314B64B(kRaw);
		if (ret >= 0) {
			memset(kOut, 0, sizeof(kOut));
			for (i = 0; i < 9; i++) {
				kOut[i] = kRaw[i];
			}
			ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_96F943D0(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret = 0;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal != NULL) {
		ret = SceSysconForDriver_D6F6D472(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_B6D802E0(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0xFFFFFFFFU;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_F99BC858(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A71C4DCC(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_E7893732(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_1B83D870(ScePdSysconTouchReport *userOutReports)
{
	ScePdSysconPacket pkt;
	ScePdSysconTouchReport reports[2];
	SceUInt8 raw[128];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutReports == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		memset(reports, 0, sizeof(reports));
		memset(raw, 0, sizeof(raw));
		pkt.tx[0] = 0U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 1U;
		pkt.extraBuf = raw;
		pkt.extraSize = sizeof(raw);
		ret = sceSysconCmdExec(&pkt, 0x400U);
		if (ret >= 0) {
			pdSysconParseTouchReport(&reports[0], &raw[0]);
			pdSysconParseTouchReport(&reports[1], &raw[60]);
			ret = sceKernelCopyToUser(userOutReports, reports, sizeof(reports));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A3CFEF9F(ScePdSysconTouchReport *userOutReport)
{
	ScePdSysconPacket pkt;
	ScePdSysconTouchReport report;
	SceUInt8 raw[128];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutReport == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		memset(&report, 0, sizeof(report));
		memset(raw, 0, sizeof(raw));
		pkt.tx[0] = 1U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 1U;
		pkt.extraBuf = raw;
		pkt.extraSize = sizeof(raw);
		ret = sceSysconCmdExec(&pkt, 0x400U);
		if (ret >= 0) {
			pdSysconParseTouchReport(&report, raw);
			ret = sceKernelCopyToUser(userOutReport, &report, sizeof(report));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_9D936B4D(ScePdSysconTouchReport *userOutReport)
{
	ScePdSysconPacket pkt;
	ScePdSysconTouchReport report;
	SceUInt8 raw[128];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutReport == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		memset(&report, 0, sizeof(report));
		memset(raw, 0, sizeof(raw));
		pkt.tx[0] = 2U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 1U;
		pkt.extraBuf = raw;
		pkt.extraSize = sizeof(raw);
		ret = sceSysconCmdExec(&pkt, 0x400U);
		if (ret >= 0) {
			pdSysconParseTouchReport(&report, raw);
			ret = sceKernelCopyToUser(userOutReport, &report, sizeof(report));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_974234E9(SceUInt8 p0, SceUInt8 p1, SceUInt8 p2, SceUInt8 p3)
{
	ScePdSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = 0x81U;
	pkt.tx[1] = 3U;
	pkt.tx[2] = 5U;
	pkt.tx[3] = p0;
	pkt.tx[4] = p1;
	pkt.tx[5] = p2;
	pkt.tx[6] = p3;
	ret = sceSysconCmdExec(&pkt, 0U);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_D0D1B3AE(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_1546A141(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_4A5546D8(SceUInt32 *userOutVal, SceUInt32 port)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_41942B50(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else if (port == 1U) {
		ret = SceSysconForDriver_2A61ACE1(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6EB62CFD(SceUInt32 *userOutVal, SceUInt32 port)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_9B6B8BB9(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else if (port == 1U) {
		ret = SceSysconForDriver_C4A61241(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_0EECB390(void *userOutBuf, SceUInt32 port)
{
	SceUInt32 kRaw[2];
	SceUInt32 kOut[2];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_3B57B777(kRaw);
		if (ret >= 0) {
			kOut[0] = kRaw[0];
			kOut[1] = kRaw[1];
			ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
		}
	} else if (port == 1U) {
		ret = SceSysconForDriver_08A561C7(kRaw);
		if (ret >= 0) {
			kOut[0] = kRaw[0];
			kOut[1] = kRaw[1];
			ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_162C2D85(const void *userInBuf, void *userOutBuf, SceUInt32 port)
{
	SceUInt8 kIn[6];
	SceUInt8 kOut[8];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kIn, userInBuf, sizeof(kIn));
		if (ret >= 0) {
			if (port == 0U) {
				ret = SceSysconForDriver_9F9156BE(kIn, kOut);
			} else if (port == 1U) {
				ret = SceSysconForDriver_F648BE61(kIn, kOut);
			}
			if (ret >= 0 && userOutBuf != NULL) {
				ret = sceKernelCopyToUser(userOutBuf, kOut, 7U);
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A235D17B(SceUInt32 *userOutVal, SceUInt32 port)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_93FE51F5(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else if (port == 1U) {
		ret = SceSysconForDriver_6A093056(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_C3085AEE(int param, SceUInt32 port)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port == 0U) {
		ret = SceSysconForDriver_B8F4F4E3(param);
	} else if (port == 1U) {
		ret = SceSysconForDriver_240A604E(param);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_3D0C4FCA(int a0, int a1, SceUInt32 port)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port == 0U) {
		ret = SceSysconForDriver_357CC9D9(a0, a1);
	} else if (port == 1U) {
		ret = SceSysconForDriver_CCA56A16(a0, a1);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_3469FB35(SceUInt32 *userOutVal, SceUInt32 port)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_3664E2C0(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else if (port == 1U) {
		ret = SceSysconForDriver_2E6D97CD(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_10EA7661(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_A1F1B973(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_18420CC1(ScePdSysconTouchVendorInfo *userOutInfo)
{
	ScePdSysconTouchVendorInfo kRaw;
	ScePdSysconTouchVendorInfo kOut;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutInfo == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_030D447F(&kRaw);
		if (ret >= 0) {
			memset(&kOut, 0, sizeof(kOut));
			kOut.front.w0 = kRaw.front.w0;
			kOut.front.w1 = kRaw.front.w1;
			kOut.front.w2 = kRaw.front.w2;
			kOut.front.b6 = kRaw.front.b6;
			kOut.front.b7 = kRaw.front.b7;
			kOut.back.w0 = kRaw.back.w0;
			kOut.back.w1 = kRaw.back.w1;
			kOut.back.w2 = kRaw.back.w2;
			kOut.back.b6 = kRaw.back.b6;
			kOut.back.b7 = kRaw.back.b7;
			ret = sceKernelCopyToUser(userOutInfo, &kOut, sizeof(kOut));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_DD72AEB1(void *userOutBuf)
{
	ScePdSysconPacket pkt;
	SceUInt8 kOut[8];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x91U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			memset(kOut, 0, sizeof(kOut));
			kOut[0] = pkt.rx[4];
			kOut[1] = pkt.rx[5];
			kOut[4] = pkt.rx[8];
			kOut[5] = pkt.rx[9];
			ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_EACDF34E(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_A2FE9BF9(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6E354A9D(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_14B99945(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_BB3D391A(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = ScePowerForDriver_ACC857A4(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_8C11CEE7(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_727F985A(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_1FE18055(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_4FEC564C(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_487E398B(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_3C3B949C(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_49C434BB(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_1C29C00E(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_4FC48804(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_730E4725(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6E27AB77(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_EF810687(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_56D09D48(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_E7F5D3DC(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_4CF7D52B(SceUInt16 *userOutVal)
{
	SceUInt16 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_253CC522(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A897A16F(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_3FDD29D6(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_DD156AA1(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_79E6DD8B(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6094307D(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_5A614349(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_D2ED5C20(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_B872E904(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_513592F8(int device, int enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconCtrlDeviceReset(device, enable);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A620CF44(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_285594F8(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_106DCF18(const void *userInBuf)
{
	SceUInt8 kIn[9];
	ScePdSysconPacket pkt;
	int i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kIn, userInBuf, sizeof(kIn));
		if (ret >= 0) {
			memset(&pkt, 0, sizeof(pkt));
			pkt.tx[0] = 0x94U;
			pkt.tx[1] = 8U;
			pkt.tx[2] = 10U;
			pkt.tx[3] = kIn[8];
			for (i = 0; i < 8; i++) {
				pkt.tx[4 + i] = kIn[i];
			}
			ret = sceSysconCmdExec(&pkt, 0U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_ED629A07(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_59DC5938(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_14BB38BE(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_9CA6EB70(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_38961951(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_CB41B531(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_C3835745(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_C6A2C9EF(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F82D3E66(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_DFB024C4(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_B089AE15(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_87FF8041(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_1F57B2A1(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_7BFA95DA(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F1798C27(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_451C1662(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_7E6E369F(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_79074DE4(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_92FC16F7(int param, SceUInt8 *userOutVal)
{
	SceUInt8 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_7D25F6D2(param, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_95CD65EF(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_D2ADABCA(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_C6A0A05B(void *userOutBuf)
{
	SceUInt8 kBuf[16];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_3B354824(kBuf);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, sizeof(kBuf));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_1E4B13D9(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_3843D657(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_7D2BE0FA(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_F87679EE(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_0DBB2B2E(SceUInt32 *userOutVal)
{
	ScePdSysconPacket pkt;
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 2U;
		pkt.tx[1] = 9U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			kVal = (SceUInt32)pkt.rx[4] | ((SceUInt32)pkt.rx[5] << 8);
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F4FD8636(int param, SceUInt16 *userOutVal)
{
	SceUInt16 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_A5AB19B1(param, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_9B75FA97(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconBatterySWReset(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_418817FC(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_F93CF833(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_5DA177FC(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_E1885F68(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_41D26CB3(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_CD73079D(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_79BC7B7A(void *userOutBuf)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_C51B4E6F(kBuf);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, sizeof(kBuf));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_2F9EF093(int param, SceSize size, void *userOutBuf)
{
	SceUInt8 kBuf[28];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL || (size - 1U) > 27U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_36AC812B(param, size, kBuf);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_80DC9EE5(int param, SceSize size, const void *userInBuf)
{
	SceUInt8 kBuf[28];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL || (size - 1U) > 27U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, sizeof(kBuf));
		if (ret >= 0) {
			ret = SceSysconForDriver_26E36625(param, size, kBuf);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_328A1367(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_7BAFE083(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_47B60088(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconNvsSetRunMode(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_E05D4340(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_2EC6D55D(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_E04B6F45(SceUInt32 addr, void *userOutBuf, SceSize size)
{
	SceUInt8 kBuf[16];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if ((addr - 0xAA0U) > 0xBFU || (addr + size) > 0xB60U || userOutBuf == NULL || (size - 1U) > 15U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceSysconNvsReadData(addr, kBuf, size);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F0FEFDE4(SceUInt32 addr, const void *userInBuf, SceSize size)
{
	SceUInt8 kBuf[16];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if ((addr - 0xAA0U) > 0xBFU || (addr + size) > 0xB60U || userInBuf == NULL || (size - 1U) > 15U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, sizeof(kBuf));
		if (ret >= 0) {
			ret = sceSysconNvsWriteData(addr, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_09A27B05(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconJigOpenPort(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_9B9A7FD8(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconJigClosePort(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6FDDA4D4(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconJigSetConfig(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_CCC91F76(int param, SceSize size, void *userOutBuf)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_3C80B529(param, size, kBuf);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_5D89436B(SceSize size, const void *userInBuf)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, sizeof(kBuf));
		if (ret >= 0) {
			ret = SceSysconForDriver_CE346793(size, kBuf);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A6101DC3(int a0, int a1, SceSize size, const void *userInBuf)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, sizeof(kBuf));
		if (ret >= 0) {
			ret = SceSysconForDriver_7BFBA09E(a0, a1, size, kBuf);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_0F1AC37A(int param, void *userOutBuf, SceSize size)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_A6F05153(param, kBuf, size);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_02A66E30(SceUInt32 addr, const void *userInBuf, SceSize size)
{
	SceUInt8 kBuf[24];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if ((addr - 0x380U) > 0x5FU || (addr + size) > 0x3E0U || userInBuf == NULL || (size - 1U) > 23U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, sizeof(kBuf));
		if (ret >= 0) {
			ret = SceSysconForDriver_95C16911(addr, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_3BF67833(SceUInt32 *userOutVal)
{
	SceUInt32 kVal = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_351946B0(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_2369583B(int a0, int a1, void *userOutBuf, SceSize size)
{
	SceUInt8 kBuf[64];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL || (size - 1U) > 63U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_76506A57(a0, a1, kBuf, size);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_43EC7DAE(int a0, int a1, const void *userInBuf, SceSize size)
{
	SceUInt8 kBuf[64];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL || (size - 1U) > 63U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, size);
		if (ret >= 0) {
			ret = SceSysconForDriver_F9584DC9(a0, a1, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_66ADFC44(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_FD65FFCB(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_D866B12E(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_02350352(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_994EA7C2(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_7DE84CE3(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_8B704238(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_EBE3262C(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_731E2815(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_9DA2A5AB(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_20AD0B51(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_86BAAF7D(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F1142467(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_012B57B3(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_78B42E4F(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_32B2DB3D(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_82D04DC6(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_769F9AC4(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_F639EAE5(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_490C5548(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_19A147F0(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_C0F215B7(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6F792999(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_C3504ADE(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_724A157C(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_B832B72C(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_5FF67820(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_4BC63A40(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A2F1064D(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_99A254A9(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_887827D2(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_9A4F4B7C(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_09B2D171(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_B9EA2FA8(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_42BBB8D2(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_4A184B7C(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_ED1E77BC(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_27758A64(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_707DEAE0(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_D7F5A797(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6599B78D(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_29CF4335(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_31BAE70D(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_9ADD60D2(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_8CA89BA8(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_933D813F(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_9C4B3E8B(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_956D07CB(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_6421CF55(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_34574496(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_A99AF564(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_6D65B70F(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_14D24C51(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_8D7724C0(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}

int ScePdSyscon_22E37C43(int a0, int a1, int a2, int a3)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_92D2C6A4(a0, a1, a2, a3);
	sceSyscallLeave(state);
	return ret;
}
