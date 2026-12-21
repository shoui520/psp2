/*
 * musiccore_thread.cpp: thin thread lifecycle wrappers for musiccore_plugin
 * (3.650.011-CEX: 0x811F3BA4..0x811F3C97).
 */
#include "musiccore_thread.h"
#include <stddef.h>

extern "C" int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);

#define MUSICCORE_THR_ERR_FAIL      ((int)0x8FFF0002u)
#define MUSICCORE_THR_ERR_BAD_PARAM ((int)0x8FFF0005u)

/* 0x811F3BA4 */
int musicCoreCreateThread(const char *name, SceUID *outThid,
			  SceKernelThreadEntry entry, int initPriority,
			  SceSize stackSize)
{
	if (outThid == NULL)
		return MUSICCORE_THR_ERR_BAD_PARAM;
	SceUID thid = sceKernelCreateThread(name, entry, initPriority, stackSize, 0, 0, NULL);
	if (thid < 0)
		return MUSICCORE_THR_ERR_FAIL;
	*outThid = thid;
	return 0;
}

/* 0x811F3BDC */
int musicCoreStartThread(SceUID thid, SceSize arglen, void *argp)
{
	if (argp == NULL)
		return MUSICCORE_THR_ERR_BAD_PARAM;
	if (sceKernelStartThread(thid, arglen, argp) != 0)
		return MUSICCORE_THR_ERR_FAIL;
	return 0;
}

/* 0x811F3BFC */
int musicCoreJoinAndDeleteThread(SceUID thid)
{
	int stat = 0;
	if (sceKernelWaitThreadEnd(thid, &stat, NULL) == 0)
		sceKernelDeleteThread(thid);
	return 0;
}

/* 0x811F3C3A */
int musicCoreJoinThread(SceUID thid)
{
	int stat = 0;
	sceKernelWaitThreadEnd(thid, &stat, NULL);
	return 0;
}

/* 0x811F3C6A */
int musicCoreDeleteThread(SceUID thid)
{
	sceKernelDeleteThread(thid);
	return 0;
}

/* 0x811F3C74 */
int musicCoreExitThread()
{
	return SceThreadmgrCoredumpTime_sceKernelExitThread(1);
}

/* 0x811F3C7E */
int musicCoreDelayThread(SceUInt usec)
{
	sceKernelDelayThread(usec);
	return 0;
}

/* 0x811F3C88 */
bool musicCoreIsSuccessStatus(unsigned int value)
{
	return value < 0x80000000u;
}
