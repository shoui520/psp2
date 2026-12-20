#include "sndx_helpers.h"
#include "sndx_system.h"

#include <audioout.h>
#include <kernel.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#define SNDX_AUDIOOUT_SOURCE_FILE "c:/projects/sndx_systems/source/sndx/sndx_audioout_psp2.c"

typedef struct SndxAudioOutState {
	SceUID m_threadId;       /* 0x00 */
	int (*m_threadFn)(struct SndxAudioOutState *self); /* 0x04 */
	void *m_userArg;         /* 0x08 */
	uint8_t m_stopFlag;      /* 0x0C */
	uint8_t m_align[3];
	int m_numGrains;         /* 0x10 */
	int m_portType;          /* 0x14 */
} SndxAudioOutState;

static int g_sndxAudioOutState = 0;
static SndxAudioOutState g_sndxAudioOut;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxSnprintf(char *dst, unsigned int size, const char *fmt, ...);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern void sndxEngineRenderAudio(void *buffer, int numGrains);

static inline void sndxAudioOutTeardownThread(void)
{
	if (g_sndxAudioOut.m_threadId >= 0) {
		g_sndxAudioOut.m_stopFlag = 1;
		sceKernelWaitThreadEnd(g_sndxAudioOut.m_threadId, NULL, NULL);
		sceKernelDeleteThread(g_sndxAudioOut.m_threadId);
	}
	sndxMemZero(&g_sndxAudioOut, 16);
}

int sndxAudioOutLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static int sndxAudioOutThreadMain(SndxAudioOutState *self)
{
	int16_t buffers[2][2048] __attribute__((aligned(128)));
	int vol[2];
	int port;

	port = sceAudioOutOpenPort(g_sndxAudioOut.m_portType,
				   g_sndxAudioOut.m_numGrains, 48000,
				   SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
	if (port >= 0) {
		int idx = 0;
		vol[0] = 0x8000;
		vol[1] = 0x8000;
		sceAudioOutSetVolume(port,
				     SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH,
				     vol);
		while (self == NULL || self->m_stopFlag == 0) {
			int err;
			sndxEngineRenderAudio(buffers[idx], g_sndxAudioOut.m_numGrains);
			err = sceAudioOutOutput(port, buffers[idx]);
			if (err < 0) {
				sndxAudioOutLogLocal(-1, SNDX_AUDIOOUT_SOURCE_FILE, 93,
						     "Error: sceAudioOutOutput() %0x\n", err);
				break;
			}
			idx ^= 1;
		}
	} else {
		sndxAudioOutLogLocal(-1, SNDX_AUDIOOUT_SOURCE_FILE, 69,
				     "Error: sceAudioOutOpenPort() %0x\n", port);
	}

	sceAudioOutOutput(port, NULL);
	{
		int err = sceAudioOutReleasePort(port);
		if (err != 0)
			sndxAudioOutLogLocal(-1, SNDX_AUDIOOUT_SOURCE_FILE, 112,
					     "Error: sceAudioOutReleasePort() %0x\n", err);
	}
	return 0;
}

static int sndxAudioOutThreadEntry(SceSize args, void *argp)
{
	SndxAudioOutState *self = *(SndxAudioOutState **)argp;
	int ret = self->m_threadFn(self);
	(void)args;
	sceKernelExitThread(0);
	return ret;
}

__attribute__((noinline)) int sndxAudioOutReset(void)
{
	unsigned int prev;

	do {
		prev = __ldrex((unsigned int *)&g_sndxAudioOutState);
	} while (prev == 2u && __strex(3u, (unsigned int *)&g_sndxAudioOutState) != 0);

	if (prev != 2u) {
		if (prev == 0u)
			return 0;
		if (prev == 1u)
			return sndxAudioOutLogLocal(-6, SNDX_AUDIOOUT_SOURCE_FILE, 229,
						    "System is already starting now\n");
		if (prev == 3u)
			return sndxAudioOutLogLocal(-6, SNDX_AUDIOOUT_SOURCE_FILE, 231,
						    "System is already shutting down now\n");
		return -1;
	}

	sndxAudioOutTeardownThread();
	sndxMemZero(&g_sndxAudioOut, sizeof(g_sndxAudioOut));
	g_sndxAudioOutState = 0;
	return 0;
}

int sndxAudioOutStart(void *params)
{
	unsigned int prev;
	unsigned int numGrains;
	unsigned int portType;
	int initPriority;
	int defaultPriority;
	int stackSize;
	int defaultStack;
	int cpuMask;
	char keyBuf[256];
	char defaultCpu[4];
	char cpuStr[4];
	int err;
	unsigned int i;

	sndxAudioOutReset();
	do {
		prev = __ldrex((unsigned int *)&g_sndxAudioOutState);
	} while (prev == 0u && __strex(1u, (unsigned int *)&g_sndxAudioOutState) != 0);

	if (prev != 0u) {
		if (prev == 1u)
			return sndxAudioOutLogLocal(-6, SNDX_AUDIOOUT_SOURCE_FILE, 143,
						    "Audio out is already starting now\n");
		if (prev == 2u)
			return sndxAudioOutLogLocal(-2, SNDX_AUDIOOUT_SOURCE_FILE, 145,
						    "Audio out is already started\n");
		if (prev == 3u)
			return sndxAudioOutLogLocal(-6, SNDX_AUDIOOUT_SOURCE_FILE, 147,
						    "Audio out is already shutting down now\n");
		return -1;
	}

	sndxParamGetInt(params, "numGrains", 256, (int *)&numGrains);
	sndxParamGetInt(params, "numAudioOutGrains", (int)numGrains, (int *)&numGrains);
	sndxParamGetInt(params, "numGranularity", (int)numGrains, (int *)&numGrains);
	sndxParamGetInt(params, "portType", 0, (int *)&portType);
	sndxParamGetInt(params, "priority", 128, &defaultPriority);
	sndxSnprintf(keyBuf, sizeof(keyBuf), "%sPriority", "audioOut");
	sndxParamGetInt(params, keyBuf, defaultPriority, &initPriority);
	sndxParamGetInt(params, "stackSize", 0x10000, &defaultStack);
	sndxSnprintf(keyBuf, sizeof(keyBuf), "%sStackSize", "audioOut");
	sndxParamGetInt(params, keyBuf, defaultStack, &stackSize);
	sndxParamGetString(params, "cpuEnableFlags", "111", defaultCpu, sizeof(defaultCpu));
	sndxSnprintf(keyBuf, sizeof(keyBuf), "%sCpuEnableFlags", "audioOut");
	sndxParamGetString(params, keyBuf, defaultCpu, cpuStr, sizeof(cpuStr));

	cpuMask = 0;
	for (i = 0; cpuStr[i] != '\0'; i++) {
		if (cpuStr[i] != '0')
			cpuMask |= 1 << i;
	}
	for (; i < 3u; i++)
		cpuMask |= 1 << i;

	if (numGrains < 0x40u || numGrains > 0x800u || (numGrains & 0x3Fu) != 0) {
		err = sndxAudioOutLogLocal(-7, SNDX_AUDIOOUT_SOURCE_FILE, 165,
					   "Invalid number of granularity (%d)\n", numGrains);
	} else if (portType >= 2u) {
		err = sndxAudioOutLogLocal(-7, SNDX_AUDIOOUT_SOURCE_FILE, 172,
					   "Invalid output port type (%d)\n", portType);
	} else {
		SndxAudioOutState *argp = &g_sndxAudioOut;
		int cpuAffinityMask = 0;

		sndxMemZero(&g_sndxAudioOut, sizeof(g_sndxAudioOut));
		g_sndxAudioOut.m_portType = (int)portType;
		g_sndxAudioOut.m_numGrains = (int)numGrains;

		sndxMemZero(argp, 16);
		argp->m_threadId = -1;
		argp->m_threadFn = sndxAudioOutThreadMain;
		argp->m_userArg = NULL;
		argp->m_stopFlag = 0;

		if ((cpuMask & 1) != 0)
			cpuAffinityMask = 0x10000;
		if ((cpuMask & 2) != 0)
			cpuAffinityMask |= 0x20000;
		if ((cpuMask & 4) != 0)
			cpuAffinityMask |= 0x40000;

		err = sceKernelCreateThread("sndx_out_thread", sndxAudioOutThreadEntry,
					    initPriority, (SceSize)stackSize, 0,
					    cpuAffinityMask, NULL);
		argp->m_threadId = err;
		if (err >= 0) {
			err = sceKernelStartThread(argp->m_threadId, sizeof(argp), &argp);
			if (err >= 0) {
				g_sndxAudioOutState = 2;
				return 0;
			}
		}
		if (argp->m_threadId >= 0)
			sceKernelDeleteThread(argp->m_threadId);
		err = sndxAudioOutLogLocal(err, SNDX_AUDIOOUT_SOURCE_FILE, 192,
					   "Failed to create audio out thread\n");
	}

	sndxAudioOutTeardownThread();
	g_sndxAudioOutState = 0;
	return err;
}

int sndxAudioOutTerm(void)
{
	return sndxAudioOutReset();
}

int sndxAudioOutIsBgmAdopted(void)
{
	return (sceAudioOutGetAdopt(1) != 0) ? 1 : 0;
}
