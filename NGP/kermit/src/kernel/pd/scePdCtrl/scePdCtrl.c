/*
 * ScePdCtrl - Factory peripheral diagnostic Controller / Analog Pad Syscon kernel wrapper (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include "pd_common.h"

#define SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW 0x1020D006U

typedef struct ScePdCtrlSysconReq {
	SceUInt8 tx[32];
	SceUInt8 rx[36];
	SceUInt32 pad[2];
} ScePdCtrlSysconReq;

typedef struct SceSysconPacket {
	SceUInt32 header[4];
	SceUInt8 tx[32];
	SceUInt8 rx[36];
	SceUInt8 pad[44];
} SceSysconPacket;

extern SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type, SceSize size, void *opt);
extern int sceKernelGetMemBlockBase(SceUID uid, void **base);
extern int sceKernelFreeMemBlock(SceUID uid);
extern void *memset(void *dst, int val, size_t n);
extern void *memcpy(void *dst, const void *src, size_t n);

extern int SceSysconForDriver_A57B5433(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_142D5E82(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_ACC7F71E(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_423D0C58(int a0, int a1);
extern int sceSysconCmdExec(SceSysconPacket *packet, SceUInt32 flags);

int ScePdCtrlForDriver_DB69DDEA(int a0, int a1, int a2, int a3)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_A57B5433(a0, a1, a2, a3);

	sceSyscallLeave(state);
	return res;
}

int ScePdCtrl_24951A17(int a0, int a1, int a2, int a3)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_142D5E82(a0, a1, a2, a3);

	sceSyscallLeave(state);
	return res;
}

int ScePdCtrl_29483FED(int a0, int a1, int a2, int a3)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_ACC7F71E(a0, a1, a2, a3);

	sceSyscallLeave(state);
	return res;
}

int ScePdCtrl_9D7317FA(int enable)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdCtrlSysconReq req;
	SceSysconPacket pkt;
	int res;

	memset(&req, 0, sizeof(req));
	req.tx[0] = 0x80U;
	req.tx[1] = 0x01U;
	req.tx[2] = 2U;
	req.tx[3] = (enable != 0) ? 1U : 0U;

	memset(&pkt, 0, sizeof(pkt));
	memcpy(pkt.tx, req.tx, sizeof(req.tx));
	res = sceSysconCmdExec(&pkt, 0);

	sceSyscallLeave(state);
	return res;
}

int ScePdCtrl_CF104E1E(SceUInt32 mode)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdCtrlSysconReq req;
	SceSysconPacket pkt;
	int res;

	if (mode > 3U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&req, 0, sizeof(req));
		req.tx[0] = 0x81U;
		req.tx[1] = 0x01U;
		req.tx[2] = 2U;
		req.tx[3] = (SceUInt8)mode;

		memset(&pkt, 0, sizeof(pkt));
		memcpy(pkt.tx, req.tx, sizeof(req.tx));
		res = sceSysconCmdExec(&pkt, 0);
	}

	sceSyscallLeave(state);
	return res;
}

static int execCtrlSysconRead(SceUInt8 cmdLo, void *outBuf, SceUInt32 size)
{
	ScePdCtrlSysconReq req;
	SceSysconPacket pkt;
	int res;

	memset(&req, 0, sizeof(req));
	req.tx[0] = cmdLo;
	req.tx[1] = 0x01U;
	req.tx[2] = 1U;

	memset(&pkt, 0, sizeof(pkt));
	memcpy(pkt.tx, req.tx, sizeof(req.tx));
	res = sceSysconCmdExec(&pkt, 0);
	if (res >= 0) {
		int avail;
		SceUInt32 copyLen;

		memcpy(req.rx, pkt.rx, sizeof(req.rx));
		avail = (int)req.rx[2] - 2;
		if (avail < 0) {
			copyLen = 0;
		} else {
			copyLen = (SceUInt32)avail;
			if (size < copyLen)
				copyLen = size;
			if (copyLen > 128U)
				copyLen = 128U;
		}
		memcpy(outBuf, &req.rx[4], copyLen);
	}
	return res;
}

static int execCtrlApWriteParamNvs(const void *inBuf, SceUInt32 size)
{
	ScePdCtrlSysconReq req;
	SceSysconPacket pkt;

	if (size < 16U)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	memset(&req, 0, sizeof(req));
	req.tx[0] = 0x84U;
	req.tx[1] = 0x01U;
	req.tx[2] = 17U;
	memcpy(&req.tx[3], inBuf, 16U);

	memset(&pkt, 0, sizeof(pkt));
	memcpy(pkt.tx, req.tx, sizeof(req.tx));
	return sceSysconCmdExec(&pkt, 0);
}

static int execCtrlApGetDeviceInfo(void *outBuf, SceUInt32 size)
{
	ScePdCtrlSysconReq req;
	SceSysconPacket pkt;
	int res;

	if (outBuf == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	memset(&req, 0, sizeof(req));
	req.tx[0] = 0x85U;
	req.tx[1] = 0x01U;
	req.tx[2] = 1U;

	memset(&pkt, 0, sizeof(pkt));
	memcpy(pkt.tx, req.tx, sizeof(req.tx));
	res = sceSysconCmdExec(&pkt, 0);
	if (res >= 0) {
		int avail;

		memcpy(req.rx, pkt.rx, sizeof(req.rx));
		avail = (int)req.rx[2] - 2;
		if (avail >= 0) {
			SceUInt32 copyLen = (size < 128U) ? size : 128U;
			if (copyLen > (SceUInt32)avail)
				copyLen = (SceUInt32)avail;
			if (copyLen != 0U)
				memcpy(outBuf, &req.rx[4], copyLen);
		}
	}
	return res;
}

int ScePdCtrl_F2E6A117(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_423D0C58(0, 0);

	sceSyscallLeave(state);
	return res;
}

int module_start(SceSize argc, const void *args)
{
	return SCE_KERNEL_START_SUCCESS;
}

static int ctrlUserReadWrapper(const char *memName, SceUInt8 cmdLo, void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUID uid;
	void *kbuf = NULL;
	int res;

	if (userBuf == NULL) {
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	uid = sceKernelAllocMemBlockForKernel(
		memName, SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
		(size + 0xFFFU) & ~0xFFFU, NULL);
	if (uid < 0) {
		sceSyscallLeave(state);
		return uid;
	}

	sceKernelGetMemBlockBase(uid, &kbuf);
	if (cmdLo == 0x85U)
		res = execCtrlApGetDeviceInfo(kbuf, size);
	else
		res = execCtrlSysconRead(cmdLo, kbuf, size);
	if (res >= 0)
		res = sceKernelCopyToUser(userBuf, kbuf, size);

	sceKernelFreeMemBlock(uid);
	sceSyscallLeave(state);
	return res;
}

int ScePdCtrl_06F2E393(void *userBuf, SceUInt32 size)
{
	return ctrlUserReadWrapper("CtrlApParam", 0x82U, userBuf, size);
}

int ScePdCtrl_D088EF39(void *userBuf, SceUInt32 size)
{
	return ctrlUserReadWrapper("CtrlApParam", 0x83U, userBuf, size);
}

int ScePdCtrl_6ABEDAF6(const void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUID uid;
	void *kbuf = NULL;
	int res;

	if (userBuf == NULL) {
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	uid = sceKernelAllocMemBlockForKernel(
		"CtrlApWriteParamNVS", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
		(size + 0xFFFU) & ~0xFFFU, NULL);
	if (uid < 0) {
		sceSyscallLeave(state);
		return uid;
	}

	sceKernelGetMemBlockBase(uid, &kbuf);
	res = sceKernelCopyFromUser(kbuf, userBuf, size);
	if (res >= 0)
		res = execCtrlApWriteParamNvs(kbuf, size);

	sceKernelFreeMemBlock(uid);
	sceSyscallLeave(state);
	return res;
}

int ScePdCtrl_31E63B75(void *userBuf, SceUInt32 size)
{
	return ctrlUserReadWrapper("CtrlApParam", 0x12U, userBuf, size);
}

int ScePdCtrl_30ACF1F3(void *userBuf, SceUInt32 size)
{
	return ctrlUserReadWrapper("CtrlAPDeviceInfo", 0x85U, userBuf, size);
}
