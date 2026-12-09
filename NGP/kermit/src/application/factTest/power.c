/*
 * NGP/kermit/src/application/factTest/power.c
 *
 * ARM multi-core CPU thermal/power load controller and memory-resident
 * video stress stream loader.
 */

#include "factTest.h"

#define POWER_MAX_CORES 4

static SceUID s_loadThreads[POWER_MAX_CORES] = { -1, -1, -1, -1 };
static volatile int s_loadRunning = 0;
static volatile int s_loadLevel   = 100;
static SceUID s_loadMutex         = -1;
static void  *s_videoStreamBuf    = SCE_NULL;
static SceSize s_videoStreamSize  = 0;

static int _armCoreLoadWorker(SceSize args, void *argp)
{
	volatile SceUInt32 acc = 0x12345678u;
	int i;

	(void)args;
	(void)argp;

	while (s_loadRunning) {
		int iters = s_loadLevel * 1024;
		for (i = 0; i < iters; i++) {
			acc = (acc * 1664525u) + 1013904223u;
		}
		if (s_loadLevel < 100)
			sceKernelDelayThread((SceUInt32)(100 - s_loadLevel) * 100u);
	}
	return (int)(acc & 0x7FFFFFFFu);
}

int pdTestPowerInitArmCoreLoad(void)
{
	s_loadRunning = 0;
	s_loadMutex = sceKernelCreateMutex("powerArmCoreLoadMutex", 0, 0, SCE_NULL);
	if (s_loadMutex < 0) {
		PD_LOG_ERR("power.c", 64, "sceKernelCreateMutex(), ret=0x%08x\n", s_loadMutex);
		return s_loadMutex;
	}
	return 0;
}

int pdTestPowerStartArmCoreLoad(int coreMask, int level)
{
	int i;
	char name[32];

	if (s_loadMutex >= 0)
		sceKernelLockMutex(s_loadMutex, 1, SCE_NULL);

	s_loadLevel = (level > 0 && level <= 100) ? level : 100;
	s_loadRunning = 1;

	for (i = 0; i < POWER_MAX_CORES; i++) {
		if ((coreMask & (1 << i)) != 0 && s_loadThreads[i] < 0) {
			snprintf(name, sizeof(name), "armCoreLoad_%d", i);
			s_loadThreads[i] = sceKernelCreateThread(name, _armCoreLoadWorker,
			                                         0x80, 0x4000, 0,
			                                         (1 << (16 + i)), SCE_NULL);
			if (s_loadThreads[i] >= 0)
				sceKernelStartThread(s_loadThreads[i], 0, SCE_NULL);
		}
	}

	if (s_loadMutex >= 0)
		sceKernelUnlockMutex(s_loadMutex, 1);
	return 0;
}

int pdTestPowerStopArmCoreLoad(void)
{
	int i;

	if (s_loadMutex >= 0)
		sceKernelLockMutex(s_loadMutex, 1, SCE_NULL);

	s_loadRunning = 0;
	for (i = 0; i < POWER_MAX_CORES; i++) {
		if (s_loadThreads[i] >= 0) {
			sceKernelWaitThreadEnd(s_loadThreads[i], SCE_NULL, SCE_NULL);
			sceKernelDeleteThread(s_loadThreads[i]);
			s_loadThreads[i] = -1;
		}
	}

	if (s_loadMutex >= 0)
		sceKernelUnlockMutex(s_loadMutex, 1);
	return 0;
}

int pdTestPowerGetArmCoreLoadStatus(int *outActive)
{
	if (outActive == SCE_NULL)
		return -1;
	*outActive = s_loadRunning ? 1 : 0;
	return 0;
}

int powerGetVideoStreamOnMemory(void)
{
	char path[128];
	SceIoStat st;
	SceUID fd;
	int nread;

	snprintf(path, sizeof(path), "%spower_test.mp4", pdFactGetMediaRoot());
	if (sceIoGetstat(path, &st) < 0 || st.st_size <= 0 || st.st_size > (8 * 1024 * 1024))
		return 0; /* Optional stress video file */

	s_videoStreamBuf = malloc((SceSize)st.st_size);
	if (s_videoStreamBuf == SCE_NULL)
		return -1;

	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		free(s_videoStreamBuf);
		s_videoStreamBuf = SCE_NULL;
		return fd;
	}

	nread = sceIoRead(fd, s_videoStreamBuf, (SceSize)st.st_size);
	sceIoClose(fd);
	if (nread != (int)st.st_size) {
		free(s_videoStreamBuf);
		s_videoStreamBuf = SCE_NULL;
		return -2;
	}
	s_videoStreamSize = (SceSize)nread;
	PD_LOG_DBG("power.c", 220, "loaded video stream %u bytes\n", (unsigned)s_videoStreamSize);
	return 0;
}

int pdTestPowerPlayVideoStream(void)
{
	char path[128];
	snprintf(path, sizeof(path), "%spower_test.mp4", pdFactGetMediaRoot());
	if (pdLibVnzVipInit() < 0)
		return -1;
	pdLibVnzVipStartDecode(path, 0);
	sceKernelDelayThread(1000000);
	pdLibVnzVipStopDecode();
	pdLibVnzVipTerm();
	return 0;
}
