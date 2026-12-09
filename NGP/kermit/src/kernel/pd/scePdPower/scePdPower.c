#include "pd_common.h"

#define SCE_PD_POWER_SYSCON_VER_700    0x00070502U
#define SCE_PD_POWER_SYSCON_VER_807    0x000806FFU
#define SCE_PD_POWER_MEMBLOCK_TYPE     0x20100806U

typedef struct ScePdPowerKernelOpt {
	SceSize size;
	SceUInt32 field_unused;
	SceUInt32 attr;
	SceUInt32 reserved0;
	SceUInt32 paddr;
	SceUInt32 reserved1[17];
} ScePdPowerKernelOpt;

typedef struct ScePdPowerSysconPacket {
	SceUInt8 header[0x10];
	SceUInt8 tx[0x20];
	SceUInt8 rx[0x50];
} ScePdPowerSysconPacket;

typedef struct ScePdPowerMmioEntry {
	SceUID uid;
	const char *name;
	SceUInt32 paddr;
	SceSize size;
	void **basePtr;
} ScePdPowerMmioEntry;

typedef struct ScePdPowerSdifMap {
	volatile SceUInt16 *base;
	SceUID uid;
} ScePdPowerSdifMap;

typedef struct ScePdPowerMsifMap {
	volatile SceUInt32 *base;
	SceUID uid;
} ScePdPowerMsifMap;

typedef struct ScePdPowerRegOffset {
	SceUInt32 index;
	SceUInt32 offset;
} ScePdPowerRegOffset;

typedef struct ScePdPowerSocInfo {
	SceUInt32 socRev;
	SceUInt32 extraRev;
} ScePdPowerSocInfo;

/* Imported SceSysmemForDriver functions */
extern SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type, SceSize size, void *opt);
extern int sceKernelGetMemBlockBase(SceUID uid, void **basep);
extern int sceKernelFreeMemBlock(SceUID uid);

/* Imported SceClockgenForDriver functions */
extern int SceClockgenForDriver_5130682D(void);
extern int sceClockgenWlanBtClkEnable(void);
extern int SceClockgenForDriver_A2CA8B65(int param);
extern int sceClockgenWlanBtClkDisable(void);
extern int SceClockgenForDriver_F0A0242D(void);

/* Imported SceSysconForDriver functions */
extern int SceSysconForDriver_00A65FC1(int *outVal);
extern int SceSysconForDriver_03F11220(int *outVal);
extern int SceSysconForDriver_058941D7(int param);
extern int SceSysconForDriver_063425AE(int param);
extern int SceSysconForDriver_0826BA07(int *outVal);
extern int SceSysconForDriver_175CE5A1(void *outBuf);
extern int SceSysconForDriver_2A4B0437(int bus, int enable);
extern int SceSysconForDriver_3274A925(int mode);
extern int sceSysconCtrlDeviceReset(int device, int enable);
extern int SceSysconForDriver_4278E614(int val);
extern int SceSysconForDriver_4946538A(int val);
extern int SceSysconForDriver_4E55CF5E(int a0, int a1);
extern int SceSysconForDriver_596B17B7(int mode);
extern int SceSysconForDriver_5BF765BB(int reg, SceUInt16 *outVal);
extern int SceSysconForDriver_5CDDA14D(int param);
extern int SceSysconForDriver_62155962(int param);
extern int sceSysconGetBatteryVersion(int *outHw, int *outFw, int *outDf);
extern int SceSysconForDriver_701535FC(void *outBuf);
extern int sceSysconCtrlRMRPower(int enable);
extern int SceSysconForDriver_7B9B3617(int a0, int a1);
extern int sceSysconSetRailVoltage(int rail, int voltage);
extern int SceSysconForDriver_89C5CFD6(int a0, const void *buf, SceSize size);
extern int sceSysconCtrlAccPower(int enable);
extern int SceSysconForDriver_9070F139(int *outVal);
extern int SceSysconForDriver_91D3B7A3(int *outVal, int mode);
extern int SceSysconForDriver_93075DD1(int *outVal);
extern int SceSysconForDriver_95975DD1(int reg, SceUInt16 *outVal);
extern int sceSysconCmdExec(ScePdPowerSysconPacket *pkt, SceUInt32 flags);
extern int SceSysconForDriver_9B779DB0(int reg, int val);
extern int SceSysconForDriver_9BF78047(int *outVal);
extern int SceSysconForDriver_9CA6EB70(int mode);
extern int SceSysconForDriver_A039B563(int *outVal);
extern int SceSysconForDriver_A2E85DB9(int enable);
extern int SceSysconForDriver_A4968B8C(int a0, int a1);
extern int SceSysconForDriver_AD0A8275(int *outVal);
extern int SceSysconForDriver_B1F88B11(int enable);
extern int SceSysconForDriver_B841C141(int *outVal);
extern int sceSysconCtrlSdPower(int enable);
extern int SceSysconForDriver_C2FB5565(int reg, SceUInt16 *outVal);
extern int SceSysconForDriver_C562AF3A(int *outVal);
extern int SceSysconForDriver_CC6F90A8(int a0, const void *buf, SceSize size);
extern int SceSysconForDriver_CCC71C28(int reg, int val);
extern int SceSysconForDriver_CE48E8EB(void *outBuf);
extern int SceSysconForDriver_D2F456DC(int *outVal);
extern int SceSysconForDriver_DD16ABD9(int enable);
extern int SceSysconForDriver_DFB024C4(int *outVal);
extern int SceSysconForDriver_F39300D3(int reg, int val);
extern int SceSysconForDriver_FCC3E8EE(int a0, int a1);
extern SceUInt32 SceSysconForDriver_FF86F4C5(void);

/* Imported ScePervasiveForDriver functions */
extern int scePervasiveVipClockSelect(int sel);
extern int ScePervasiveForDriver_146108D4(int idx);
extern int scePervasiveCecClockOutEnable(void);
extern int ScePervasiveForDriver_2A9778CD(void);
extern int ScePervasiveForDriver_3CF7A012(int host);
extern SceUInt32 ScePervasiveForDriver_41C3C299(void);
extern int ScePervasiveForDriver_4235EB7D(int idx);
extern int ScePervasiveForDriver_47F2C35C(int idx);
extern int ScePervasiveForDriver_4E43299D(int host);
extern int ScePervasiveForDriver_51981FEE(void);
extern int scePervasiveCameraBusClockSelect(int sel);
extern int ScePervasiveForDriver_5BAFA0DC(int idx);
extern int ScePervasiveForDriver_6A2FB697(void);
extern int scePervasiveGpuClockSelect(int sel);
extern int ScePervasiveForDriver_6B5DEDA2(void);
extern SceUInt32 scePervasiveGetSocRevision(void);
extern int scePervasiveVeneziaClockSelect(int sel);
extern int ScePervasiveForDriver_7704C013(void);
extern int ScePervasiveForDriver_821AE6C7(int idx);
extern int ScePervasiveForDriver_925D9D24(int enable);
extern int ScePervasiveForDriver_A3CF9844(int idx);
extern int ScePervasiveForDriver_B8AF1249(void);
extern int scePervasiveBusClockSelect(int sel);
extern int scePervasiveCecClockOutDisable(void);
extern int scePervasiveArmClockSelect(int sel);
extern int ScePervasiveForDriver_EEE340ED(int idx);
extern int ScePervasiveForDriver_F861FEE4(int idx);

/* Imported SceGpioForDriver functions */
extern int SceGpioForDriver_129DF5AC(int bus, int port);
extern int sceGpioSetPortMode(int bus, int port, int mode);
extern int sceGpioPortSet(int bus, int port);
extern int sceGpioPortClear(int bus, int port);

/* Imported ScePowerForDriver functions */
extern int scePowerSetGpuClockFrequencyInternal(int gpuFreq, int xbarFreq);
extern int scePowerRequestStandby(void);
extern int ScePowerForDriver_621BD8FD(int freq);
extern int scePowerSetArmClockFrequencyForUser(int freq);
extern int scePowerRequestSuspend(void);
extern int scePowerSetBusClockFrequencyForUser(int freq);
extern int scePowerCancelRequest(void);
extern int ScePowerForDriver_E5573571(int freq);

/* Imported SceModulemgrForDriver & SceKernelSuspendForDriver functions */
extern int SceModulemgrForDriver_BBE1771C(const char *name);
extern int SceKernelSuspendForDriver_2BB92967(int mode);
extern int SceKernelSuspendForDriver_4DF40893(void);

static volatile SceUInt32 *g_powerMiscBase;
static ScePdPowerSdifMap g_sdifMaps[3];
static volatile SceUInt8 *g_powerVidBase;
static ScePdPowerMsifMap g_msifMap;
static int g_suspendLocked;
static volatile SceUInt32 *g_powerClkBase;

static ScePdPowerMmioEntry g_mmioEntries[3] = {
	{ -1, "ScePdPowerMisc", 0xE3100000U, 0x1000U, (void **)&g_powerMiscBase },
	{ -1, "ScePdPowerClk",  0xE3103000U, 0x1000U, (void **)&g_powerClkBase  },
	{ -1, "ScePdPowerVid",  0xE3104000U, 0x1000U, (void **)&g_powerVidBase  }
};

static const ScePdPowerRegOffset g_vidTable1[20] = {
	{  0U, 0x0000U },
	{  1U, 0x0004U },
	{  2U, 0x0008U },
	{  3U, 0x000CU },
	{  4U, 0x0010U },
	{  5U, 0x0014U },
	{  6U, 0x0040U },
	{  7U, 0xFFFFU },
	{  8U, 0x0048U },
	{  9U, 0x0060U },
	{ 10U, 0x0064U },
	{ 11U, 0x0068U },
	{ 12U, 0x006CU },
	{ 13U, 0x00A4U },
	{ 14U, 0x00A8U },
	{ 15U, 0x00ACU },
	{ 16U, 0x00B0U },
	{ 17U, 0xFFFFU },
	{ 18U, 0x00B8U },
	{ 19U, 0xFFFFU }
};

static const ScePdPowerRegOffset g_vidTable2[10] = {
	{ 0U, 0x0080U },
	{ 1U, 0x0084U },
	{ 2U, 0x0088U },
	{ 3U, 0x008CU },
	{ 4U, 0x0090U },
	{ 5U, 0x00A0U },
	{ 6U, 0x0074U },
	{ 7U, 0xFFFFU },
	{ 8U, 0x007CU },
	{ 9U, 0xFFFFU }
};

int module_start(SceSize args, const void *argp)
{
	static const char *const sdifNames[4] = {
		"ScePdSdif0", "ScePdSdif1", "ScePdSdif2", "ScePdSdif3"
	};
	ScePdPowerKernelOpt opt;
	void *base = NULL;
	SceUID uid;
	SceUInt32 paddr;
	SceUInt32 state;
	int i;
	int j;
	int ret;

	(void)args;
	(void)argp;

	for (i = 0; i < 3; i++) {
		g_sdifMaps[i].base = NULL;
		g_sdifMaps[i].uid = -1;
	}

	for (i = 0; i < 3; i++) {
		if (i == 0) {
			paddr = 0xE0B00000U;
		} else if (i == 1) {
			paddr = 0xE0C00000U;
		} else {
			paddr = 0xE0C10000U;
		}
		memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		opt.attr = 2U;
		opt.paddr = paddr;
		uid = sceKernelAllocMemBlockForKernel(sdifNames[i], SCE_PD_POWER_MEMBLOCK_TYPE, 0x1000U, &opt);
		if (uid < 0) {
			for (j = 0; j < i; j++) {
				if (g_sdifMaps[j].uid >= 0) {
					sceKernelFreeMemBlock(g_sdifMaps[j].uid);
				}
			}
			return SCE_KERNEL_START_FAILED;
		}
		sceKernelGetMemBlockBase(uid, &base);
		g_sdifMaps[i].base = (volatile SceUInt16 *)base;
		g_sdifMaps[i].uid = uid;
	}

	base = NULL;
	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = 2U;
	opt.paddr = 0xE0900000U;
	uid = sceKernelAllocMemBlockForKernel("ScePdMsif", SCE_PD_POWER_MEMBLOCK_TYPE, 0x10000U, &opt);
	if (uid < 0) {
		sceKernelFreeMemBlock(g_msifMap.uid);
		return SCE_KERNEL_START_FAILED;
	}
	sceKernelGetMemBlockBase(uid, &base);
	g_msifMap.base = (volatile SceUInt32 *)base;
	g_msifMap.uid = uid;

	for (i = 0; i < 3; i++) {
		memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		opt.attr = 2U;
		opt.paddr = g_mmioEntries[i].paddr;
		uid = sceKernelAllocMemBlockForKernel(g_mmioEntries[i].name, SCE_PD_POWER_MEMBLOCK_TYPE,
						      g_mmioEntries[i].size, &opt);
		if (uid < 0) {
			for (j = 0; j < i; j++) {
				sceKernelFreeMemBlock(g_mmioEntries[j].uid);
			}
			return SCE_KERNEL_START_FAILED;
		}
		g_mmioEntries[i].uid = uid;
		sceKernelGetMemBlockBase(uid, g_mmioEntries[i].basePtr);
	}

	state = sceSyscallEnter();
	if (g_suspendLocked == 0) {
		ret = SceKernelSuspendForDriver_4DF40893();
		if (ret < 0) {
			sceSyscallLeave(state);
			return SCE_KERNEL_START_FAILED;
		}
		g_suspendLocked = 1;
	}
	sceSyscallLeave(state);
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return SCE_KERNEL_STOP_SUCCESS;
}

int ScePdPower_88E1339B(void *userOutBuf)
{
	SceUInt8 kBuf[8];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_175CE5A1(kBuf);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, sizeof(kBuf));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_F89704F2(int param)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_62155962(param);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_D55F48E7(int param)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_063425AE(param);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_442BD560(int enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconCtrlSdPower(enable);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_76C8C9A4(int enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconCtrlAccPower(enable);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_E0ECB6EE(int enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_B1F88B11(enable);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_C121451D(int enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_A2E85DB9(enable);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_FC2E5105(int enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_DD16ABD9(enable);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_7AA95DE9(int param)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (SceSysconForDriver_FF86F4C5() <= SCE_PD_POWER_SYSCON_VER_700) {
		ret = SCE_KERNEL_ERROR_NOT_SUPPORTED;
	} else {
		ret = SceSysconForDriver_5CDDA14D(param);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_C2831B05(int enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconCtrlRMRPower(enable);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_5DE497A0(int rail, int voltage)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconSetRailVoltage(rail, voltage);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_D3A3B383(int reg, SceUInt16 *userOutVal)
{
	SceUInt16 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_5BF765BB(reg, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_9FC2C969(int reg, int val)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_CCC71C28(reg, val);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_7D02157D(int reg, SceUInt16 *userOutVal)
{
	SceUInt16 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_95975DD1(reg, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_FB528D55(int reg, int val)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_F39300D3(reg, val);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_501769CC(int reg, SceUInt16 *userOutVal)
{
	SceUInt16 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_C2FB5565(reg, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_DFB6D39A(int reg, int val)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_9B779DB0(reg, val);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_72A6E756(SceUInt32 *userOutVer)
{
	SceUInt32 kVer;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVer == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kVer = SceSysconForDriver_FF86F4C5();
		ret = sceKernelCopyToUser(userOutVer, &kVer, sizeof(kVer));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_D35E7D68(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_A039B563(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_8152065A(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_9BF78047(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_FD3CD024(int *userOutHw, int *userOutFw, int *userOutDf)
{
	int kHw;
	int kFw;
	int kDf;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutHw == NULL || userOutFw == NULL || userOutDf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceSysconGetBatteryVersion(&kHw, &kFw, &kDf);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutHw, &kHw, sizeof(kHw));
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOutFw, &kFw, sizeof(kFw));
				if (ret >= 0) {
					ret = sceKernelCopyToUser(userOutDf, &kDf, sizeof(kDf));
				}
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_99FC1CAE(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_C562AF3A(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_52B82A79(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_03F11220(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_305AD34A(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_AD0A8275(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_89B2EBBD(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_9070F139(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_BF8A0C8F(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_00A65FC1(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_6F412384(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_0826BA07(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_39E40954(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_B841C141(&kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_9CA5CDF3(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_91D3B7A3(&kVal, 0);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_F7FEB5CB(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceGpioSetPortMode(0, 5, 1);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_0507FA1E(int *userOutVal)
{
	int kVal = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal != NULL) {
		kVal = SceGpioForDriver_129DF5AC(0, 5);
		if (kVal >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
			kVal = (ret >= 0) ? 0 : ret;
		}
	}

	sceSyscallLeave(state);
	return kVal;
}

int ScePdPower_0FD018E3(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceGpioSetPortMode(0, 12, 1);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_78841223(int *userOutVal)
{
	int kVal = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal != NULL) {
		kVal = SceGpioForDriver_129DF5AC(0, 12);
		if (kVal >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
			kVal = (ret >= 0) ? 0 : ret;
		}
	}

	sceSyscallLeave(state);
	return kVal;
}

int ScePdPower_CB041127(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceGpioSetPortMode(0, 24, 0);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_2FA16A5B(int high)
{
	SceUInt32 state = sceSyscallEnter();

	if (high != 0) {
		sceGpioPortSet(0, 24);
	} else {
		sceGpioPortClear(0, 24);
	}

	sceSyscallLeave(state);
	return 0;
}

int ScePdPower_CC3028CD(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePowerRequestStandby();
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_9FEA3602(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePowerRequestSuspend();
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_8CD5A811(int sel)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePervasiveArmClockSelect(sel);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_6A5BB602(int sel)
{
	int freq;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	switch (sel) {
	case 1:
		freq = 41;
		break;
	case 3:
		freq = 83;
		break;
	case 4:
		freq = 111;
		break;
	case 5:
		freq = 166;
		break;
	case 6:
		freq = 222;
		break;
	case 7:
		freq = 333;
		break;
	case 14:
		freq = 444;
		break;
	default:
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	ret = scePowerSetArmClockFrequencyForUser(freq);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_64DEADF4(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kVal = g_powerClkBase[0] & 0xFU;
	ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_E5CF63AB(int sel)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePervasiveGpuClockSelect(sel);
	sceSyscallLeave(state);
	return ret;
}

static int pdPowerGpuSelToFreq(SceUInt32 sel)
{
	static const int gpuFreqs[8] = { 41, 55, 83, 111, 133, 166, 190, 222 };

	if (sel > 7U) {
		return -1;
	}
	return gpuFreqs[sel];
}

int ScePdPower_75B05C6C(SceUInt32 gpuSel, SceUInt32 xbarSel)
{
	int gpuFreq;
	int xbarFreq;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	gpuFreq = pdPowerGpuSelToFreq(gpuSel);
	xbarFreq = pdPowerGpuSelToFreq(xbarSel);
	if (gpuFreq < 0 || xbarFreq < 0) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = scePowerSetGpuClockFrequencyInternal(gpuFreq, xbarFreq);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_63630A40(SceUInt32 *userOutXbar, SceUInt32 *userOutGpu)
{
	SceUInt32 kXbar;
	SceUInt32 kGpu;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kGpu = g_powerClkBase[4] & 7U;
	kXbar = (g_powerClkBase[4] >> 16) & 7U;
	ret = sceKernelCopyToUser(userOutXbar, &kXbar, sizeof(kXbar));
	if (ret >= 0) {
		ret = sceKernelCopyToUser(userOutGpu, &kGpu, sizeof(kGpu));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_D1573101(int sel)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePervasiveBusClockSelect(sel);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_A9CB12D9(int sel)
{
	int freq;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	switch (sel) {
	case 2:
		freq = 55;
		break;
	case 3:
		freq = 83;
		break;
	case 4:
		freq = 111;
		break;
	case 5:
		freq = 166;
		break;
	case 6:
		freq = 222;
		break;
	default:
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	ret = scePowerSetBusClockFrequencyForUser(freq);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_AE8EF6B0(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kVal = g_powerClkBase[0x40U / 4U] & 0xFU;
	ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_82C767F1(int sel)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePervasiveVeneziaClockSelect(sel);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_3E806D31(int sel)
{
	int freq;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	switch (sel) {
	case 1:
		freq = 41;
		break;
	case 2:
		freq = 55;
		break;
	case 3:
		freq = 83;
		break;
	case 4:
		freq = 111;
		break;
	case 5:
		freq = 166;
		break;
	case 6:
		freq = 222;
		break;
	case 7:
		freq = 333;
		break;
	default:
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	ret = ScePowerForDriver_621BD8FD(freq);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_C8BEE801(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kVal = g_powerClkBase[0x20U / 4U] & 0xFU;
	ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_811C581B(int sel)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePervasiveVipClockSelect(sel);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_439AB879(int sel)
{
	int freq;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	switch (sel) {
	case 1:
		freq = 41;
		break;
	case 2:
		freq = 55;
		break;
	case 3:
		freq = 83;
		break;
	case 4:
		freq = 111;
		break;
	case 5:
		freq = 166;
		break;
	case 6:
		freq = 222;
		break;
	default:
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	ret = ScePowerForDriver_E5573571(freq);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_AB870C42(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kVal = g_powerClkBase[0x30U / 4U] & 0xFU;
	ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_48988DCD(int sel)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = scePervasiveCameraBusClockSelect(sel);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_7EE4DFE4(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kVal = g_powerClkBase[0x44U / 4U] & 0xFU;
	ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_BFA39A88(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kVal = g_powerClkBase[0x50U / 4U] & 1U;
	ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_1081BFD2(ScePdPowerSocInfo *userOutInfo)
{
	ScePdPowerSocInfo kInfo;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutInfo == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kInfo.socRev = scePervasiveGetSocRevision();
		kInfo.extraRev = ScePervasiveForDriver_41C3C299();
		ret = sceKernelCopyToUser(userOutInfo, &kInfo, sizeof(kInfo));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_0131D24B(SceUInt32 idx, SceUInt32 *userOutVal)
{
	SceUInt32 i = 0U;
	SceUInt32 off;
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (idx != 0U) {
		for (i = 1U; i < 20U; i++) {
			if (g_vidTable1[i].index > 18U) {
				break;
			}
			if (g_vidTable1[i].index == idx) {
				break;
			}
		}
	}

	off = g_vidTable1[i].offset;
	if (off == 0xFFFFU) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kVal = (SceUInt32)(g_powerVidBase[off] & 0x3FU);
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_623F1363(SceUInt32 idx, SceUInt32 *userOutVal)
{
	SceUInt32 slot;
	SceUInt32 off;
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	slot = (idx <= 8U) ? idx : 9U;
	off = g_vidTable2[slot].offset;
	if (off == 0xFFFFU) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kVal = (SceUInt32)(g_powerVidBase[off] & 0x3FU);
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_48516807(SceUInt32 host, SceUInt32 clkType, SceUInt32 enable)
{
	volatile SceUInt16 *regs;
	SceUInt16 val;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (host > 2U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (clkType == 0U) {
		if (enable == 1U) {
			ret = ScePervasiveForDriver_3CF7A012((int)host);
		} else if (enable == 0U) {
			ret = ScePervasiveForDriver_4E43299D((int)host);
		} else {
			ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
		}
	} else if (clkType == 1U || clkType == 2U) {
		regs = g_sdifMaps[host].base;
		if (regs == NULL) {
			ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
		} else if (enable == 1U) {
			val = regs[0x2CU / 2U];
			if (clkType == 1U) {
				regs[0x2CU / 2U] = (SceUInt16)(val | 1U);
				while ((regs[0x2CU / 2U] & 2U) == 0U) {
				}
			} else {
				regs[0x2CU / 2U] = (SceUInt16)(val | 4U);
			}
			ret = 0;
		} else if (enable == 0U) {
			val = regs[0x2CU / 2U];
			if (clkType == 1U) {
				regs[0x2CU / 2U] = (SceUInt16)(val & (SceUInt16)~1U);
			} else {
				regs[0x2CU / 2U] = (SceUInt16)(val & (SceUInt16)~4U);
			}
			ret = 0;
		} else {
			ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_45E29D4C(SceUInt32 enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (enable == 0U) {
		ret = ScePervasiveForDriver_2A9778CD();
	} else if (enable == 1U) {
		ret = ScePervasiveForDriver_7704C013();
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_3E75BD73(SceUInt32 enable)
{
	int i;
	int ret;
	SceUInt32 innerState;
	SceUInt32 state = sceSyscallEnter();

	if (enable == 0U) {
		for (i = 0; i < 3; i++) {
			ScePervasiveForDriver_821AE6C7(i);
			ScePervasiveForDriver_F861FEE4(i);
		}
		ScePervasiveForDriver_B8AF1249();
		ScePervasiveForDriver_51981FEE();
		ScePervasiveForDriver_146108D4(7);
		ScePervasiveForDriver_A3CF9844(7);
		ScePervasiveForDriver_146108D4(1);
		ScePervasiveForDriver_A3CF9844(1);
		ScePervasiveForDriver_925D9D24(1);
		innerState = sceSyscallEnter();
		SceClockgenForDriver_F0A0242D();
		sceSyscallLeave(innerState);
		ret = 0;
	} else if (enable == 1U) {
		innerState = sceSyscallEnter();
		SceClockgenForDriver_5130682D();
		sceSyscallLeave(innerState);
		ScePervasiveForDriver_925D9D24(0);
		ScePervasiveForDriver_4235EB7D(1);
		ScePervasiveForDriver_EEE340ED(1);
		ScePervasiveForDriver_4235EB7D(7);
		ScePervasiveForDriver_EEE340ED(7);
		ScePervasiveForDriver_6B5DEDA2();
		ScePervasiveForDriver_6A2FB697();
		for (i = 0; i < 3; i++) {
			ScePervasiveForDriver_47F2C35C(i);
			ScePervasiveForDriver_5BAFA0DC(i);
		}
		ret = 0;
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_0C0647A4(SceUInt32 enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (enable == 0U) {
		ret = SceClockgenForDriver_F0A0242D();
	} else if (enable == 1U) {
		ret = SceClockgenForDriver_5130682D();
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_D361F3B1(SceUInt32 enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (enable == 0U) {
		ret = sceClockgenWlanBtClkDisable();
	} else if (enable == 1U) {
		ret = sceClockgenWlanBtClkEnable();
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_98271275(int param)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_058941D7(param);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_E37CE968(int param)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceClockgenForDriver_A2CA8B65(param);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_2CB4D509(SceUInt32 enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (enable == 1U) {
		ret = scePervasiveCecClockOutEnable();
	} else if (enable == 0U) {
		ret = scePervasiveCecClockOutDisable();
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_C57812F9(int enable)
{
	int ret;
	SceUInt32 innerState;
	SceUInt32 state = sceSyscallEnter();

	innerState = sceSyscallEnter();
	ret = sceSysconCtrlDeviceReset(16, enable);
	sceSyscallLeave(innerState);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_5BDB1D66(SceUInt32 enable)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (enable > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_2A4B0437(0, (int)enable);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_F1C32BC9(SceUInt32 mode)
{
	SceUInt16 regVal;
	SceUInt16 bit;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (mode > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (SceSysconForDriver_FF86F4C5() > SCE_PD_POWER_SYSCON_VER_807) {
		ret = SceSysconForDriver_596B17B7((int)mode);
	} else {
		bit = (mode == 0U) ? 0x4000U : 0U;
		ret = SceSysconForDriver_95975DD1(3, &regVal);
		if (ret >= 0) {
			regVal = (SceUInt16)((regVal & (SceUInt16)~0x4000U) | bit);
			ret = SceSysconForDriver_F39300D3(3, regVal);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_99F96F37(SceUInt32 mode)
{
	ScePdPowerSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (mode > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (SceSysconForDriver_FF86F4C5() <= SCE_PD_POWER_SYSCON_VER_807) {
		ret = SCE_KERNEL_ERROR_NOT_SUPPORTED;
	} else {
		pkt.tx[0] = 0xC0U;
		pkt.tx[1] = 8U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)mode;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_A920A2DF(SceUInt32 mode)
{
	ScePdPowerSysconPacket pkt;
	SceUInt16 regVal;
	SceUInt16 bit;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (mode > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (SceSysconForDriver_FF86F4C5() > SCE_PD_POWER_SYSCON_VER_807) {
		pkt.tx[0] = 0xC1U;
		pkt.tx[1] = 8U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)mode;
		ret = sceSysconCmdExec(&pkt, 0U);
	} else {
		bit = (mode == 0U) ? 0x80U : 0U;
		ret = SceSysconForDriver_95975DD1(3, &regVal);
		if (ret >= 0) {
			regVal = (SceUInt16)((regVal & (SceUInt16)~0x80U) | bit);
			ret = SceSysconForDriver_F39300D3(3, regVal);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_FC7CCA6C(int val)
{
	ScePdPowerSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (val > 30) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (SceSysconForDriver_FF86F4C5() > SCE_PD_POWER_SYSCON_VER_807) {
		pkt.tx[0] = 0xC2U;
		pkt.tx[1] = 8U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)val;
		ret = sceSysconCmdExec(&pkt, 0U);
	} else {
		ret = SceSysconForDriver_F39300D3(4, (val << 12) & 0xF000);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_24BBB3C9(int val)
{
	ScePdPowerSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (val > 24) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (SceSysconForDriver_FF86F4C5() > SCE_PD_POWER_SYSCON_VER_807) {
		pkt.tx[0] = 0xC3U;
		pkt.tx[1] = 8U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)val;
		ret = sceSysconCmdExec(&pkt, 0U);
	} else {
		ret = SceSysconForDriver_F39300D3(5, (val << 12) & 0xF000);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_24E5F003(int val)
{
	ScePdPowerSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (val > 24) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (SceSysconForDriver_FF86F4C5() > SCE_PD_POWER_SYSCON_VER_807) {
		pkt.tx[0] = 0xC4U;
		pkt.tx[1] = 8U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)val;
		ret = sceSysconCmdExec(&pkt, 0U);
	} else {
		ret = SceSysconForDriver_F39300D3(6, (val << 12) & 0xF000);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_3CDF3B43(SceUInt32 mode)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (mode > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_3274A925((int)mode);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_565ADDDE(int *userOutVal)
{
	int kVal;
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

int ScePdPower_B0C1B6B8(SceUInt32 mode)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (mode > 2U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_9CA6EB70((int)mode);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_9A034EB1(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_4946538A(0);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_B6229656(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_4278E614(0x5A);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_0C1BD4E1(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceSysconGetHardwareInfo();
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_4F97DD38(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_D2F456DC(&kVal);
	if (ret >= 0) {
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_D7A704BE(void *userOutBuf)
{
	SceUInt8 kBuf[8];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_CE48E8EB(kBuf);
	if (ret >= 0) {
		ret = sceKernelCopyToUser(userOutBuf, kBuf, sizeof(kBuf));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_9E9BE249(void *userOutBuf)
{
	SceUInt8 kBuf[8];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_701535FC(kBuf);
	if (ret >= 0) {
		ret = sceKernelCopyToUser(userOutBuf, kBuf, sizeof(kBuf));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_A4BB2B73(int a0, int a1)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_4E55CF5E(a0, a1);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_DF81EE5F(int a0, int a1)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_A4968B8C(a0, a1);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_4DD684E2(int a0, int a1)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_FCC3E8EE(a0, a1);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_90E39937(int param, const void *userInBuf, SceSize size)
{
	SceUInt8 kBuf[32];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (size > sizeof(kBuf)) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, size);
		if (ret >= 0) {
			ret = SceSysconForDriver_89C5CFD6(param, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_98BD34F3(int a0, int a1)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_7B9B3617(a0, a1);
	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_4E08EA7A(int param, const void *userInBuf, SceSize size)
{
	SceUInt8 kBuf[32];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (size > sizeof(kBuf)) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(kBuf, userInBuf, size);
		if (ret >= 0) {
			ret = SceSysconForDriver_CC6F90A8(param, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_6F214E15(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceSysconForDriver_93075DD1(&kVal);
	if (ret >= 0) {
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_0625F8F0(int *userOutVal)
{
	int kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	kVal = SceGpioForDriver_129DF5AC(0, 31);
	if (kVal >= 0) {
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	} else {
		ret = kVal;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_8D375604(const char *userName, SceSize len)
{
	char kName[28];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userName == NULL || len > 26U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(kName, 0, sizeof(kName));
		ret = sceKernelCopyFromUser(kName, userName, len);
		if (ret >= 0) {
			ret = SceModulemgrForDriver_BBE1771C(kName);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_A105BA48(SceUInt32 idx, SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL || idx > 3U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kVal = g_powerMiscBase[(0x110U / 4U) + idx];
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_BC33B9C7(SceUInt32 idx, SceUInt32 val)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (idx > 3U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		g_powerMiscBase[(0x110U / 4U) + idx] = val;
		ret = 0;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_9BEA5B9B(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kVal = g_powerMiscBase[0x310U / 4U];
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_FBA5DFA2(SceUInt32 val)
{
	SceUInt32 state = sceSyscallEnter();

	g_powerMiscBase[0x310U / 4U] = val;
	sceSyscallLeave(state);
	return 0;
}

int ScePdPower_C8978AEB(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kVal = g_powerMiscBase[0x314U / 4U];
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_EDFB5679(SceUInt32 val)
{
	SceUInt32 state = sceSyscallEnter();

	g_powerMiscBase[0x314U / 4U] = val;
	sceSyscallLeave(state);
	return 0;
}

int ScePdPower_E577625A(SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		kVal = g_msifMap.base[0xA0U / 4U];
		ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_A4F9D2E9(SceUInt32 val)
{
	SceUInt32 state = sceSyscallEnter();

	g_msifMap.base[0xA0U / 4U] = val;
	sceSyscallLeave(state);
	return 0;
}

int ScePdPower_93B5B750(int *userOutVal)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyToUser(userOutVal, &g_suspendLocked, sizeof(g_suspendLocked));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_EE949C3B(void)
{
	int ret = 0;
	SceUInt32 state = sceSyscallEnter();

	if (g_suspendLocked == 0) {
		ret = SceKernelSuspendForDriver_4DF40893();
		if (ret >= 0) {
			g_suspendLocked = 1;
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_D30F0D03(void)
{
	int ret = 0;
	SceUInt32 state = sceSyscallEnter();

	if (g_suspendLocked == 1) {
		scePowerCancelRequest();
		ret = SceKernelSuspendForDriver_2BB92967(0);
		if (ret >= 0) {
			g_suspendLocked = 0;
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_0883C5E2(SceUInt32 val)
{
	ScePdPowerSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (val > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		pkt.tx[0] = 0xB6U;
		pkt.tx[1] = 0U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)val;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_99BAA657(void)
{
	ScePdPowerSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	pkt.tx[0] = 0xB7U;
	pkt.tx[1] = 0U;
	pkt.tx[2] = 2U;
	pkt.tx[3] = 0U;
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		ret = pkt.rx[4];
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdPower_39C43C0A(SceUInt16 *userOut0, SceUInt16 *userOut1, SceUInt16 *userOut2, SceUInt16 *userOut3)
{
	ScePdPowerSysconPacket pkt;
	SceUInt16 v0 = 0U;
	SceUInt16 v1 = 0U;
	SceUInt16 v2 = 0U;
	SceUInt16 v3 = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	pkt.tx[0] = 0x04U;
	pkt.tx[1] = 9U;
	pkt.tx[2] = 1U;
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		v0 = (SceUInt16)((SceUInt32)pkt.rx[4] | ((SceUInt32)pkt.rx[5] << 8));
		v1 = (SceUInt16)((SceUInt32)pkt.rx[6] | ((SceUInt32)pkt.rx[7] << 8));
		v2 = (SceUInt16)((SceUInt32)pkt.rx[8] | ((SceUInt32)pkt.rx[9] << 8));
		v3 = (SceUInt16)((SceUInt32)pkt.rx[10] | ((SceUInt32)pkt.rx[11] << 8));
		ret = sceKernelCopyToUser(userOut0, &v0, sizeof(v0));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut1, &v1, sizeof(v1));
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOut2, &v2, sizeof(v2));
				if (ret >= 0) {
					ret = sceKernelCopyToUser(userOut3, &v3, sizeof(v3));
				}
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}
