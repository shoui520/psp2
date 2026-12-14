/* SceDbgSdio and dependency declarations absent from the SDK headers. */
#pragma once
#include <scetypes.h>
#include <kernel/dmacmgr.h>
#include <kernel/threadmgr_driver.h>
#include <driver/pervasive.h>
#include <kernel/sysmem/sysmem.h>

/* Original names unknown: SDIO function clock/reset setup. */

int sceDbgSdioInit(void);
int _sceDbgSdioModuleStart(SceSize args, void *argp);
/* Original names unknown: attach/detach a channel's mailbox interrupt. */
int sceDbgSdioOpen(SceUInt32 index, SceUID notify);
int sceDbgSdioClose(SceUInt32 index);
int receiveData(SceUInt32 index, void *buffer, SceSize size);
int sceDbgSdioWrite(SceUInt32 index, const void *buffer, SceSize size);
