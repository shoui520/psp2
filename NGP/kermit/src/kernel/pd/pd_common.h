/*
 * Shared self-contained kernel helpers for 3.65 NGP/kermit scePd* modules.
 */

#ifndef NGP_KERMIT_PD_COMMON_H
#define NGP_KERMIT_PD_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include "sce_kernel_driver.h"

#define SCE_KERNEL_ERROR_INVALID_ARGUMENT  ((int)0x80020005U)
#define SCE_KERNEL_ERROR_ILLEGAL_ADDR      ((int)0x80020007U)
#define SCE_KERNEL_ERROR_NO_MEMORY         ((int)0x8002000BU)
#define SCE_KERNEL_ERROR_NOT_SUPPORTED     ((int)0x80020004U)

#ifndef SCE_KERNEL_STOP_SUCCESS
#define SCE_KERNEL_STOP_SUCCESS            0
#endif
#ifndef SCE_KERNEL_STOP_CANCEL
#define SCE_KERNEL_STOP_CANCEL             1
#endif

/* Common SceSysmemForDriver user-mapping APIs used by scePd* modules */
int sceKernelUserMap(const char *name, int permission, const void *userBuf, SceSize size,
		     void **kernelBuf, SceSize *mappedSize, SceUInt32 *offset);
int sceKernelUserUnmap(SceUID uid, const void *userBuf, SceSize size);

/* Round up a byte length for sceKernelUserMap (exact Sony page-span formula) */
static inline SceSize scePdUserMapSize(int byteLen)
{
	if (byteLen <= 4096)
		return 4096U;
	return (SceSize)((((SceUInt32)(byteLen - 4097) >> 12) + 2U) << 12);
}

#endif /* NGP_KERMIT_PD_COMMON_H */
