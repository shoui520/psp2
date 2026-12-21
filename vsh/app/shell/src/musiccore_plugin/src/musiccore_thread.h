/*
 * musiccore_thread.h: thin thread lifecycle wrappers for musiccore_plugin
 * (3.650.011-CEX: 0x811F3BA4..0x811F3C97).
 */
#ifndef MUSICCORE_THREAD_H
#define MUSICCORE_THREAD_H

#include <scetypes.h>
#include <kernel/threadmgr.h>

int musicCoreCreateThread(const char *name, SceUID *outThid,
			  SceKernelThreadEntry entry, int initPriority,
			  SceSize stackSize);
int musicCoreStartThread(SceUID thid, SceSize arglen, void *argp);
int musicCoreJoinAndDeleteThread(SceUID thid);
int musicCoreJoinThread(SceUID thid);
int musicCoreDeleteThread(SceUID thid);
int musicCoreExitThread();
int musicCoreDelayThread(SceUInt usec);
bool musicCoreIsSuccessStatus(unsigned int value);

#endif /* MUSICCORE_THREAD_H */
