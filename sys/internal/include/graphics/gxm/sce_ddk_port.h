/* SCE: ARM EABI types for the PlayStation kernel port of the IMG DDK. */
#ifndef SCE_DDK_PORT_H
#define SCE_DDK_PORT_H

#include <graphics/gxm/img_bool.h>

/* SceGpuEs4 / kernel GPU driver errors (0x804c00xx; no SDK header names them) */
#define SCE_GPU_ERROR_INVALID_PARAM		(-2142502912)	/* 0x804c0000 */
#define SCE_GPU_ERROR_OUT_OF_MEMORY		(-2142502911)	/* 0x804c0001 */
#define SCE_GPU_ERROR_MMU_RANGE			(-2142502910)	/* 0x804c0002 */
#define SCE_GPU_ERROR_MMU_PTE			(-2142502909)	/* 0x804c0003 */
#define SCE_GPU_ERROR_ALREADY_EXISTS		(-2142502908)	/* 0x804c0004 */
#define SCE_GPU_ERROR_NOT_FOUND			(-2142502907)	/* 0x804c0005 */
#define SCE_GPU_ERROR_INVALID_STATE		(-2142502906)	/* 0x804c0006 */
#define SCE_GPU_ERROR_NOT_INITIALIZED		(-2142502905)	/* 0x804c0007 */
#define SCE_GPU_ERROR_UNSORTED_REGISTERS	(-2142502902)	/* 0x804c000a */
#define SCE_GPU_ERROR_INVALID_ADDRESS		(-2142502900)	/* 0x804c000c */
#define SCE_GPU_ERROR_ALREADY_REGISTERED	(-2142502898)	/* 0x804c000e */

typedef unsigned int IMG_UINT;
typedef int IMG_INT;
typedef unsigned char IMG_UINT8;
typedef signed char IMG_INT8;
typedef unsigned short IMG_UINT16;
typedef short IMG_INT16;
typedef unsigned int IMG_UINT32;
typedef int IMG_INT32;
typedef unsigned long long IMG_UINT64;
typedef long long IMG_INT64;
typedef char IMG_CHAR;
typedef char *IMG_PCHAR;
typedef void IMG_VOID;
typedef void *IMG_HANDLE;
typedef unsigned int IMG_SIZE_T;
typedef unsigned int IMG_UINTPTR_T;
typedef unsigned int IMG_SID;
typedef struct _IMG_DEV_VIRTADDR {
	IMG_UINT32 uiAddr;
} IMG_DEV_VIRTADDR;

typedef struct _IMG_SYS_PHYADDR {
	IMG_UINT32 uiAddr;
} IMG_SYS_PHYADDR;
typedef struct _IMG_CPU_PHYADDR {
	IMG_UINT32 uiAddr;
} IMG_CPU_PHYADDR;
typedef IMG_VOID *IMG_CPU_VIRTADDR;

typedef struct _IMG_DEV_PHYADDR {
	IMG_UINT32 uiAddr;
} IMG_DEV_PHYADDR;

#define IMG_CALLCONV

#include "servicesext.h"

typedef struct PVRSRV_BRIDGE_RETURN_TAG {
	PVRSRV_ERROR eError;
	IMG_VOID *pvData;
} PVRSRV_BRIDGE_RETURN;

typedef struct _PVRSRV_PER_PROCESS_DATA_ PVRSRV_PER_PROCESS_DATA;

#endif
