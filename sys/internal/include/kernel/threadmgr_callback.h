/* SceKernelThreadMgr: kernel callback information (the type: threadmgr/threadmgr.h). */
#pragma once

#include <kernel/threadmgr_driver.h>

#ifdef __cplusplus
extern "C" {
#endif

int sceKernelGetCallbackInfo(SceUID callbackId, SceKernelCallbackInfo *info);

#ifdef __cplusplus
}
#endif
