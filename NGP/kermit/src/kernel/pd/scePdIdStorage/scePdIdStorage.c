/*
 * ScePdIdStorage - Factory peripheral diagnostic IdStorage & Syscon NVS/config wrapper (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include "pd_common.h"

#define SCE_PD_IDSTORAGE_ERROR_VERIFY_FAIL  ((int)0x80EE1001U)

#define SYSCON_CONFIG_STORAGE_MAX_LEN       26U
#define IDSTORAGE_LEAF_SIZE                 512U

typedef struct SceSysconPacket {
	SceUInt32 header[4];
	SceUInt8 tx[32];
	SceUInt8 rxHeader[4];
	SceUInt8 rxData[32];
	SceUInt8 pad[44];
} SceSysconPacket;

extern SceUID sceKernelCreateMutex(const char *name, SceUInt32 attr, int initCount, void *opt);
extern int sceKernelLockMutex(SceUID uid, int lockCount, SceUInt32 *timeout);
extern int sceKernelUnlockMutex(SceUID uid, int unlockCount);

extern int sceSysconNvsReadData(SceUInt32 addr, void *buf, SceSize size);
extern int sceSysconNvsWriteData(SceUInt32 addr, const void *buf, SceSize size);
extern int sceSysconCmdExec(SceSysconPacket *packet, SceUInt32 flags);
extern int sceSblAimgrGetVisibleId(void *outId);

extern void *memset(void *dst, int val, size_t n);
extern void *memcpy(void *dst, const void *src, size_t n);
extern int memcmp(const void *s1, const void *s2, size_t n);

static SceUID g_configStorageMutex;

int module_start(SceSize argc, const void *args)
{
	g_configStorageMutex = sceKernelCreateMutex("config_storage_mutex", 0, 0, NULL);
	if (g_configStorageMutex < 0)
		return SCE_KERNEL_START_NO_RESIDENT;
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdIdStorage_1B39AAFF(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceIdStorageFlush();

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_04BA5967(SceUInt16 leaf)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceIdStorageCreateLeaf(leaf);

	sceSyscallLeave(state);
	return res;
}

static int readSysconConfigStorage(void *outBuf, SceUInt16 offset, SceUInt32 size)
{
	SceSysconPacket pkt;
	int res;

	memset(&pkt, 0, sizeof(pkt));
	if (outBuf == NULL || size > SYSCON_CONFIG_STORAGE_MAX_LEN)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	pkt.tx[0] = 0x80U;
	pkt.tx[1] = 0x13U;
	pkt.tx[2] = 4U;
	pkt.tx[3] = (SceUInt8)(offset & 0xFFU);
	pkt.tx[4] = (SceUInt8)((offset >> 8) & 0xFFU);
	pkt.tx[5] = (SceUInt8)size;

	res = sceSysconCmdExec(&pkt, 0);
	if (res >= 0)
		memcpy(outBuf, pkt.rxData, size);

	return res;
}

static int writeSysconConfigStorage(const void *inBuf, SceUInt16 offset, SceUInt32 size)
{
	SceSysconPacket pkt;
	SceUInt8 verifyBuf[SYSCON_CONFIG_STORAGE_MAX_LEN];
	int res;
	int closeRes;
	int unlockRes;

	__builtin_memset(verifyBuf, 0, sizeof(verifyBuf));
	if (inBuf == NULL || size > SYSCON_CONFIG_STORAGE_MAX_LEN)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	res = sceKernelLockMutex(g_configStorageMutex, 1, NULL);
	if (res < 0)
		return res;

	/* Open config storage write window (cmd 0x1382) */
	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = 0x82U;
	pkt.tx[1] = 0x13U;
	pkt.tx[2] = 1U;
	res = sceSysconCmdExec(&pkt, 0);
	if (res < 0) {
		sceKernelUnlockMutex(g_configStorageMutex, 1);
		return res;
	}

	/* Write data (cmd 0x1381) */
	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = 0x81U;
	pkt.tx[1] = 0x13U;
	pkt.tx[2] = (SceUInt8)(size + 4U);
	pkt.tx[3] = (SceUInt8)(offset & 0xFFU);
	pkt.tx[4] = (SceUInt8)((offset >> 8) & 0xFFU);
	pkt.tx[5] = (SceUInt8)size;
	memcpy(&pkt.tx[6], inBuf, size);
	res = sceSysconCmdExec(&pkt, 0);
	if (res >= 0) {
		/* Commit write (cmd 0x1384) */
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x84U;
		pkt.tx[1] = 0x13U;
		pkt.tx[2] = 1U;
		res = sceSysconCmdExec(&pkt, 0);
	}
	if (res >= 0) {
		/* Read back to verify (cmd 0x1380) */
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x80U;
		pkt.tx[1] = 0x13U;
		pkt.tx[2] = 4U;
		pkt.tx[3] = (SceUInt8)(offset & 0xFFU);
		pkt.tx[4] = (SceUInt8)((offset >> 8) & 0xFFU);
		pkt.tx[5] = (SceUInt8)size;
		res = sceSysconCmdExec(&pkt, 0);
		if (res >= 0) {
			memcpy(verifyBuf, pkt.rxData, size);
			if (memcmp(inBuf, verifyBuf, size) != 0)
				res = SCE_PD_IDSTORAGE_ERROR_VERIFY_FAIL;
		}
	}

	/* Close config storage write window (cmd 0x1383) */
	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = 0x83U;
	pkt.tx[1] = 0x13U;
	pkt.tx[2] = 1U;
	closeRes = sceSysconCmdExec(&pkt, 0);
	if (closeRes < 0) {
		if (res >= 0)
			res = closeRes;
		sceKernelUnlockMutex(g_configStorageMutex, 1);
		return res;
	}

	unlockRes = sceKernelUnlockMutex(g_configStorageMutex, 1);
	if (unlockRes < 0 && res >= 0)
		res = unlockRes;

	return res;
}

int ScePdIdStorage_0FC42F71(SceUInt16 leaf, SceUInt32 offset, void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[IDSTORAGE_LEAF_SIZE];
	int res;

	memset(buf, 0, sizeof(buf));
	if (userBuf == NULL || size > sizeof(buf)) {
		res = SCE_ERROR_ERRNO_EINVAL;
	} else {
		res = sceIdStorageLookup(leaf, offset, buf, size);
		if (res >= 0)
			res = sceKernelCopyToUser(userBuf, buf, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_376C8F40(SceUInt16 leaf, SceUInt32 offset, const void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[IDSTORAGE_LEAF_SIZE];
	int res;

	memset(buf, 0, sizeof(buf));
	if (userBuf == NULL || size > sizeof(buf)) {
		res = SCE_ERROR_ERRNO_EINVAL;
	} else {
		res = sceKernelCopyFromUser(buf, userBuf, size);
		if (res >= 0)
			res = sceIdStorageUpdate(leaf, offset, userBuf, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_12FF4AA4(void *userBuf)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 visibleId[32];
	int res;

	if (userBuf == NULL) {
		res = SCE_ERROR_ERRNO_EINVAL;
	} else {
		res = sceSblAimgrGetVisibleId(visibleId);
		if (res >= 0)
			res = sceKernelCopyToUser(userBuf, visibleId, sizeof(visibleId));
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_B5DE290E(SceUInt32 addr, SceUInt8 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 val;
	int res;

	if (userVal == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceSysconNvsReadData(addr, &val, sizeof(val));
		if (res >= 0)
			res = sceKernelCopyToUser(userVal, &val, sizeof(val));
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_3C50FC81(const SceUInt8 *userBuf)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[32];
	int res;

	if (userBuf == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceKernelCopyFromUser(buf, userBuf, sizeof(buf));
		if (res >= 0) {
			SceUInt32 addr;
			for (addr = 0x4E0U; addr < 0x500U; addr++) {
				res = sceSysconNvsWriteData(addr, &buf[addr - 0x4E0U], 1U);
				if (res < 0)
					break;
			}
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_531576DA(const void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[SYSCON_CONFIG_STORAGE_MAX_LEN];
	int res;

	__builtin_memset(buf, 0, sizeof(buf));
	if (userBuf == NULL || size > sizeof(buf)) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceKernelCopyFromUser(buf, userBuf, size);
		if (res >= 0)
			res = writeSysconConfigStorage(buf, 0, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_270040AE(const void *userBuf, SceUInt16 offset, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[SYSCON_CONFIG_STORAGE_MAX_LEN];
	int res;

	__builtin_memset(buf, 0, sizeof(buf));
	if (userBuf == NULL || size > sizeof(buf)) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceKernelCopyFromUser(buf, userBuf, size);
		if (res >= 0)
			res = writeSysconConfigStorage(buf, offset, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdIdStorage_B32D1392(void *userBuf, SceUInt16 offset, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[SYSCON_CONFIG_STORAGE_MAX_LEN];
	int res;

	__builtin_memset(buf, 0, sizeof(buf));
	if (userBuf == NULL || size > sizeof(buf)) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceKernelLockMutex(g_configStorageMutex, 1, NULL);
		if (res >= 0) {
			res = readSysconConfigStorage(buf, offset, size);
			if (res >= 0)
				res = sceKernelCopyToUser(userBuf, buf, size);
			res = sceKernelUnlockMutex(g_configStorageMutex, 1);
		}
	}

	sceSyscallLeave(state);
	return res;
}
