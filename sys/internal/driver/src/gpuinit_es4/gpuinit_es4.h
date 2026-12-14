/* SceGpuEs4Init (the SGX init server): the SceGpuEs4 interfaces it uses. */
#pragma once

#include <scetypes.h>
#include <graphics/gxm/sgxmkif_sce.h>
#include <graphics/gxm/sgxutils_sce.h>
#include <graphics/gxm/perproc_sce.h>
#include <graphics/gxm/power_sce.h>
#include <graphics/gxm/gpu-mmu.h>
#include <graphics/gxm/osfunc_sce.h>
#include <graphics/gxm/memory_sce.h>
#include <graphics/gxm/device_sce.h>
#include <graphics/gxm/sgxinit_sce.h>
#include <driver/pervasive.h>
#include <kernel/modulemgr_driver.h>

/* the module's own name, for messages (common/srvinit.c) */
extern SceKernelModuleInfo moduleInfo;

/* devices/sgx/sgxinit.c */
PVRSRV_ERROR SGXInitialisePart2KM(PVRSRV_PER_PROCESS_DATA *process,
				  const PVRSRV_DEVICE_IDENTIFIER *devId);
