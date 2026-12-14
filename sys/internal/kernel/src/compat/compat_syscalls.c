/* Public PSP emulator syscalls; source filename inferred. */

#include <driver/compat.h>
#include <stddef.h>
#include <kernel/acmgr.h>
#include <sbl/npdrm.h>
#include <kernel/syscall.h>
#include <kernel/sysmem/sysmem.h>
#include <driver/rtc.h>
#include "compat_internal.h"
#include <kernel/error.h>
#include <sceerror.h>

extern unsigned char gCompatActivationReadBuffer[2048];
extern char gCompatTitleListBuffer[100];

int sceCompatCache(int mode, void *addr, SceSize size)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = sceCompatCacheInternal(mode, addr, size);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatAllocCdramWithHole(SceCompatCdram *cdram)
{
	SceCompatCdram localCdram;
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatAllocCdramWithHole(&localCdram);
		if (result >= 0)
			result = sceKernelCopyToUser(cdram, &localCdram,
				sizeof(localCdram));
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatFrameBufferInit(void *framebuffer)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatFrameBufferInit((SceUID)framebuffer);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatIdStorageLookup(short leaf, unsigned int offset, void *buffer,
	unsigned int size)
{
	unsigned char localBuffer[512];
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		if (size >= sizeof(localBuffer))
			size = sizeof(localBuffer);
		if (offset >= sizeof(localBuffer) ||
		    size + offset > sizeof(localBuffer)) {
			sceSyscallLeave(syscall);
			return SCE_KERNEL_ERROR_ILLEGAL_SIZE;
		}
		result = compatIdStorageLookup(leaf, offset, localBuffer, size);
		if (result >= 0)
			result = sceKernelCopyToUser(buffer, localBuffer, size);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatReadShared32(int location, int *value)
{
	int localValue;
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatReadShared32(location, &localValue);
		if (result >= 0)
			result = sceKernelCopyToUser(value, &localValue,
				sizeof(localValue));
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatWriteSharedCtrl(SceCtrlDataPsp *pad_data)
{
	SceCtrlDataPsp localData;
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = sceKernelCopyFromUser(&localData, pad_data,
			offsetof(SceCtrlDataPsp, Rsrv));
		if (result >= 0)
			result = compatWriteSharedCtrl(&localData);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatWriteShared32(int location, int value)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatWriteShared32(location, value);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatSetDisplayConfig(int resolution, int colorSpaceMode)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatSetDisplayConfig(resolution, colorSpaceMode);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatGetPeripheralState(int mode)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatGetPeripheralState(mode);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatDatRead(int index, unsigned int offset, void *buffer,
	unsigned int size)
{
	SceUInt32 syscall;
	int chunk;
	void *destination;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) != 1) {
		sceSyscallLeave(syscall);
		return SCE_ERROR_ERRNO_ENOSYS;
	}
	if (index != 0) {
		sceSyscallLeave(syscall);
		return SCE_ERROR_INVALID_ID;
	}
	if (size <= sizeof(SceNpDrmActivationData) &&
	    offset < sizeof(SceNpDrmActivationData) &&
	    offset + size <= sizeof(SceNpDrmActivationData)) {
		do {
			if (size >= sizeof(gCompatActivationReadBuffer))
				chunk = sizeof(gCompatActivationReadBuffer);
			else
				chunk = size;
			result = compatDatRead(0, offset, gCompatActivationReadBuffer,
				chunk);
			destination = buffer;
			offset += chunk;
			buffer = (unsigned char *)buffer + chunk;
			if (result < 0)
				break;
			result = sceKernelCopyToUser(destination,
				gCompatActivationReadBuffer, chunk);
			if (result < 0)
				break;
			size -= chunk;
		} while (size != 0);
	} else {
		sceSyscallLeave(syscall);
		return SCE_KERNEL_ERROR_ILLEGAL_SIZE;
	}
	sceSyscallLeave(syscall);
	return result;
}

int sceCompatGetPspSystemSoftwareVersion(void)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (sceSblACMgrIsSystemProgram(0) == 1) {
		result = compatGetPspSystemSoftwareVersion();
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatSuspendResume(int mode)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatSuspendResume(mode);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatGetDevInf(SceIoDevInfo *info)
{
	SceIoDevInfo localInfo;
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatGetDevInf(&localInfo);
		if (result == 0)
			result = sceKernelCopyToUser(info, &localInfo,
				sizeof(localInfo));
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatGetStatus(void)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatGetStatus();
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatSetRif(const char *rif)
{
	signed char contentId[36];
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = sceKernelCopyFromUser(contentId, rif, sizeof(contentId));
		if (result >= 0)
			result = compatSetRifPath(contentId);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatLCDCSync(void)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatLCDCSync();
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatSetSuspendSema(SceUID semaid1, SceUID semaid2)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatSetSuspendSema(semaid1, semaid2);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatGetUpdateState(void)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatGetUpdateState();
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatSetUpdateState(int state)
{
	SceUInt32 syscall;
	int result;

	(void)state;
	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatSetUpdateState(1);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatGetCurrentSecureTick(SceRtcTick *tick)
{
	SceRtcTick localTick;
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = SceRtcForDriver_401C0954(&localTick);
		if (result >= 0)
			result = sceKernelCopyToUser(tick, &localTick,
				sizeof(localTick));
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatGetTitleList(void *buf, SceSize length)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (sceSblACMgrIsSystemProgram(0) == 1) {
		if (length != sizeof(gCompatTitleListBuffer)) {
			sceSyscallLeave(syscall);
			return SCE_KERNEL_ERROR_ILLEGAL_SIZE;
		}
		result = compatGetTitleListForVsh(gCompatTitleListBuffer, length);
		if (result == 0)
			result = sceKernelCopyToUser(buf, gCompatTitleListBuffer,
				length);
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatAvailableColorSpaceSetting(void)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatAvailableColorSpaceSetting();
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}

int sceCompatCheckPocketStation(void)
{
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (SceSblACMgrForDriver_FD00C72A(0) == 1) {
		result = compatCheckPocketStationRif();
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}
