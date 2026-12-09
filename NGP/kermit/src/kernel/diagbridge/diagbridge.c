/*
 * SceDiagBridge (FW 2.600.011): kernel syscall bridge for factory diagnostic
 * applications, exposing SceIdStorageForDriver operations and
 * SceSysconForDriver::sceSysconGetHardwareInfo to system programs.
 */

#include "diagbridge.h"

#define DIAG_BRIDGE(call_expr) do { \
	SceUInt32 state = sceSyscallEnter(); \
	int ret; \
	if (!sceSblACMgrIsSystemProgram(0)) { \
		sceSyscallLeave(state); \
		return SCE_ERROR_ERRNO_ENOSYS; \
	} \
	ret = (call_expr); \
	sceSyscallLeave(state); \
	return ret; \
} while (0)

int module_start(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	return SCE_KERNEL_START_SUCCESS;
}

int diagIdStorageGetLeafSize(void)
{
	DIAG_BRIDGE(sceIdStorageGetLeafSize());
}

int diagIdStorageIsFormatted(void)
{
	DIAG_BRIDGE(sceIdStorageIsFormatted());
}

int diagIdStorageIsReadOnly(void)
{
	DIAG_BRIDGE(sceIdStorageIsReadOnly());
}

int diagIdStorageIsDirty(void)
{
	DIAG_BRIDGE(sceIdStorageIsDirty());
}

int diagIdStorageFormat(void)
{
	DIAG_BRIDGE(sceIdStorageFormat());
}

int diagIdStorageUnformat(void)
{
	DIAG_BRIDGE(sceIdStorageUnformat());
}

int diagIdStorageReadLeaf(SceSize leaf, void *buf)
{
	SceUInt8 data[DIAG_IDSTORAGE_LEAF_SIZE];
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_ENOSYS;
	}
	ret = sceIdStorageReadLeaf(leaf, data);
	if (ret == 0)
		ret = sceKernelCopyToUser(buf, data, sizeof(data));
	sceSyscallLeave(state);
	return ret;
}

int diagIdStorageWriteLeaf(SceSize leaf, const void *buf)
{
	SceUInt8 data[DIAG_IDSTORAGE_LEAF_SIZE];
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_ENOSYS;
	}
	ret = sceKernelCopyFromUser(data, buf, sizeof(data));
	if (ret >= 0)
		ret = sceIdStorageWriteLeaf(leaf, data);
	sceSyscallLeave(state);
	return ret;
}

int diagIdStorageCreateLeaf(SceSize leaf)
{
	DIAG_BRIDGE(sceIdStorageCreateLeaf(leaf));
}

int diagIdStorageCreateAtomicLeaves(const SceUInt16 *leaves, int num)
{
	SceUInt16 buf[DIAG_IDSTORAGE_MAX_ATOMIC_NUM];
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_ENOSYS;
	} else if (num <= DIAG_IDSTORAGE_MAX_ATOMIC_NUM) {
		ret = sceKernelCopyFromUser(buf, leaves, (SceSize)(num * 2));
		if (ret >= 0)
			ret = sceIdStorageCreateAtomicLeaves(buf, num);
		sceSyscallLeave(state);
		return ret;
	} else {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_EINVAL;
	}
}

int diagIdStorageDeleteLeaf(SceSize leaf)
{
	DIAG_BRIDGE(sceIdStorageDeleteLeaf(leaf));
}

int diagIdStorageGetFreeLeaves(void)
{
	DIAG_BRIDGE(sceIdStorageGetFreeLeaves());
}

int diagIdStorageLookup(SceSize key, SceSize offset, void *buf, SceSize len)
{
	SceUInt8 data[DIAG_IDSTORAGE_LEAF_SIZE];
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_ENOSYS;
	} else if (len <= DIAG_IDSTORAGE_LEAF_SIZE && offset < DIAG_IDSTORAGE_LEAF_SIZE) {
		ret = sceIdStorageLookup(key, offset, data, len);
		if (ret == 0)
			ret = sceKernelCopyToUser(buf, data, len);
		sceSyscallLeave(state);
		return ret;
	} else {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_EINVAL;
	}
}

int diagIdStorageUpdate(SceSize key, SceSize offset, const void *buf, SceSize len)
{
	SceUInt8 data[DIAG_IDSTORAGE_LEAF_SIZE];
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_ENOSYS;
	} else if (len <= DIAG_IDSTORAGE_LEAF_SIZE && offset < DIAG_IDSTORAGE_LEAF_SIZE) {
		ret = sceKernelCopyFromUser(data, buf, len);
		if (ret >= 0)
			ret = sceIdStorageUpdate(key, offset, data, len);
		sceSyscallLeave(state);
		return ret;
	} else {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_EINVAL;
	}
}

int diagIdStorageFlush(void)
{
	DIAG_BRIDGE(sceIdStorageFlush());
}

int diagIdStorageRestart(int opt)
{
	DIAG_BRIDGE(sceIdStorageRestart(opt));
}

int diagSysconGetHardwareInfo(SceUInt32 *info)
{
	SceUInt32 state = sceSyscallEnter();

	if (!sceSblACMgrIsSystemProgram(0)) {
		sceSyscallLeave(state);
		return SCE_ERROR_ERRNO_ENOSYS;
	}
	*info = sceSysconGetHardwareInfo();
	sceSyscallLeave(state);
	return SCE_OK;
}
