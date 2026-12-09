#ifndef NGP_KERMIT_SCE_KERNEL_DRIVER_H
#define NGP_KERMIT_SCE_KERNEL_DRIVER_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Kernel module start return codes */
#define SCE_KERNEL_START_SUCCESS      0
#define SCE_KERNEL_START_RESIDENT     0
#define SCE_KERNEL_START_NO_RESIDENT  1
#define SCE_KERNEL_START_FAILED       2

/* Kernel errno codes */
#define SCE_ERROR_ERRNO_EINVAL        ((int)0x80010016u)
#define SCE_ERROR_ERRNO_ENOSYS        ((int)0x80010058u)

/*
 * Kernel syscall entry/exit privilege state convention:
 * Save TPIDRURO, shift left by 16 for kernel-mode execution on behalf of the
 * calling user thread, and restore the saved TPIDRURO on return.
 */
static inline SceUInt32 sceSyscallEnter(void)
{
	SceUInt32 state;

	__asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(state) : : "memory");
	__asm__ volatile("mcr p15, 0, %0, c13, c0, 3" : : "r"(state << 16) : "memory");
	return state;
}

static inline void sceSyscallLeave(SceUInt32 state)
{
	__asm__ volatile("mcr p15, 0, %0, c13, c0, 3" : : "r"(state) : "memory");
}

/* SceSysmemForDriver */
int sceKernelCopyToUser(void *dst, const void *src, SceSize len);
int sceKernelCopyFromUser(void *dst, const void *src, SceSize len);

/* SceSblACMgrForDriver */
int sceSblACMgrIsSystemProgram(SceUID pid);

/* SceIdStorageForDriver */
int sceIdStorageCreateLeaf(SceSize leaf);
int sceIdStorageWriteLeaf(SceSize leaf, const void *buf);
int sceIdStorageDeleteLeaf(SceSize leaf);
int sceIdStorageIsReadOnly(void);
int sceIdStorageGetFreeLeaves(void);
int sceIdStorageFlush(void);
int sceIdStorageRestart(int opt);
int sceIdStorageUpdate(SceSize key, SceSize offset, const void *buf, SceSize len);
int sceIdStorageLookup(SceSize key, SceSize offset, void *buf, SceSize len);
int sceIdStorageFormat(void);
int sceIdStorageCreateAtomicLeaves(const SceUInt16 *leaves, int num);
int sceIdStorageIsDirty(void);
int sceIdStorageReadLeaf(SceSize leaf, void *buf);
int sceIdStorageGetLeafSize(void);
int sceIdStorageUnformat(void);
int sceIdStorageIsFormatted(void);

/* SceSysconForDriver */
SceUInt32 sceSysconGetHardwareInfo(void);

/* User-boundary syscall copy result helper */
static inline int sceSyscallCopyResult(int ret, int copyRet)
{
	return copyRet < 0 ? copyRet : ret;
}

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_KERNEL_DRIVER_H */
