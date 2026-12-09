/*
 * ScePdCamera - Factory peripheral diagnostic Camera kernel wrapper (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include "pd_common.h"

#define SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_IO 0x20100806U

typedef struct SceKernelAllocMemBlockKernelOpt {
	SceSize size;
	SceUInt32 flags;
	SceUInt32 attr;
	SceUInt32 vaddr;
	SceUInt32 paddr;
	SceSize alignment;
	SceUInt32 extraLow;
	SceUInt32 extraHigh;
	SceUInt32 mirrorBlockid;
	SceUID pid;
	SceUInt32 reserved[12];
} SceKernelAllocMemBlockKernelOpt;

typedef struct SceCameraCsiRegs {
	SceUInt32 reserved[6];
	volatile SceUInt32 status;
} SceCameraCsiRegs;

typedef struct ScePdCameraCsiMap {
	SceUID uid;
	const char *name;
	SceUInt32 paddr;
	SceSize size;
	SceCameraCsiRegs *regs;
} ScePdCameraCsiMap;

extern SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type,
					      SceSize size, SceKernelAllocMemBlockKernelOpt *opt);
extern int sceKernelGetMemBlockBase(SceUID uid, void **base);
extern int sceKernelFreeMemBlock(SceUID uid);
extern void *memset(void *dst, int val, size_t n);

extern int SceCameraForDriver_22D51107(int mode);
extern int SceCameraForDriver_6443EEDB(SceUInt32 dev);
extern int SceCameraForDriver_93477709(SceUInt32 dev, int arg1, int arg2, int arg3);
extern int SceCameraForDriver_96C63737(SceUInt32 dev, SceUInt32 mode);
extern int SceCameraForDriver_B241F11F(SceUInt32 dev, SceUInt32 reg, SceUInt8 *val);
extern int SceCameraForDriver_D0810455(SceUInt32 dev, int sensorId, SceUInt16 outVals[3]);
extern int SceCameraForDriver_DFBBA264(SceUInt32 dev, SceUInt32 *outVal);
extern int SceCameraForDriver_E81EADE1(int arg0);

extern int sceGpioSetPortMode(int bus, int port, int mode);
extern int sceGpioPortSet(int bus, int port);
extern int sceGpioPortClear(int bus, int port);

static ScePdCameraCsiMap g_csiMap[2] = {
	{ -1, "ScePdCameraCsi0", 0xE3050000U, 0x1000U, NULL },
	{ -1, "ScePdCameraCsi1", 0xE3060000U, 0x1000U, NULL },
};

int module_start(SceSize argc, const void *args)
{
	SceKernelAllocMemBlockKernelOpt opt;
	void *base = NULL;
	SceUInt32 state;
	int i;

	for (i = 0; i < 2; i++) {
		memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		opt.attr = 2U;
		opt.paddr = g_csiMap[i].paddr;
		g_csiMap[i].uid = sceKernelAllocMemBlockForKernel(
			g_csiMap[i].name,
			SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_IO,
			g_csiMap[i].size,
			&opt);
		if (g_csiMap[i].uid < 0) {
			if (i != 0)
				sceKernelFreeMemBlock(g_csiMap[0].uid);
			return SCE_KERNEL_START_NO_RESIDENT;
		}
		sceKernelGetMemBlockBase(g_csiMap[i].uid, &base);
		g_csiMap[i].regs = (SceCameraCsiRegs *)base;
	}

	state = sceSyscallEnter();
	SceCameraForDriver_22D51107(1);
	sceSyscallLeave(state);
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize argc, const void *args)
{
	return SCE_KERNEL_STOP_SUCCESS;
}

int ScePdCamera_CC73FCE5(SceUInt32 dev)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (dev > 1U)
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		res = SceCameraForDriver_6443EEDB(dev);

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_4323AC5A(SceUInt32 dev, SceUInt32 reg, SceUInt8 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 val;
	int res;

	if (userVal == NULL || dev > 1U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = SceCameraForDriver_B241F11F(dev, reg, &val);
		if (res >= 0)
			res = sceKernelCopyToUser(userVal, &val, sizeof(val));
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_8F100E52(SceUInt32 dev, int arg1, int arg2, int arg3)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (dev > 1U)
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		res = SceCameraForDriver_93477709(dev, arg1, arg2, arg3);

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_BA14D88E(SceUInt32 dev, SceUInt32 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 val;
	int res;

	if (userVal == NULL || dev > 1U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = SceCameraForDriver_DFBBA264(dev, &val);
		if (res >= 0)
			res = sceKernelCopyToUser(userVal, &val, sizeof(val));
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_E0D6424E(SceUInt32 dev, SceUInt32 *userStatus)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 status;
	int res;

	if (userStatus == NULL || dev > 1U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		status = g_csiMap[dev].regs->status;
		res = sceKernelCopyToUser(userStatus, &status, sizeof(status));
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_3A94C23E(int clearPin)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceGpioSetPortMode(0, 9, 0);

	if (res >= 0) {
		if (clearPin == 1)
			sceGpioPortClear(0, 9);
		else
			sceGpioPortSet(0, 9);
		res = 0;
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_E9D6E598(SceUInt32 dev, int setPin)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (dev > 1U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		int port = (dev == 1U) ? 11 : 10;
		res = sceGpioSetPortMode(0, port, 0);
		if (res >= 0) {
			if (setPin == 1)
				res = sceGpioPortSet(0, port);
			else
				res = sceGpioPortClear(0, port);
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_3D4ADCD9(int mode)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceCameraForDriver_22D51107(mode);

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_3B81EEF5(SceUInt32 dev, SceUInt32 mode)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (dev > 1U || (mode - 1U) > 2U)
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		res = SceCameraForDriver_96C63737(dev, mode);

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_72E42086(int arg0)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (arg0 < 0)
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		res = SceCameraForDriver_E81EADE1(arg0);

	sceSyscallLeave(state);
	return res;
}

int ScePdCamera_78904431(SceUInt32 dev, SceUInt16 *userVal0, SceUInt16 *userVal1, SceUInt16 *userVal2)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt16 vals[3];
	int res;

	if (dev > 1U || userVal0 == NULL || userVal1 == NULL || userVal2 == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = SceCameraForDriver_6443EEDB(dev);
		if (res >= 0) {
			res = SceCameraForDriver_D0810455(dev, res, vals);
			if (res >= 0)
				res = sceKernelCopyToUser(userVal0, &vals[0], sizeof(vals[0]));
			if (res >= 0)
				res = sceKernelCopyToUser(userVal1, &vals[1], sizeof(vals[1]));
			if (res >= 0)
				res = sceKernelCopyToUser(userVal2, &vals[2], sizeof(vals[2]));
		}
	}

	sceSyscallLeave(state);
	return res;
}
