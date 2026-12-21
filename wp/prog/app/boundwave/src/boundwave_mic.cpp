#include "sh_heap.h"
#include "wp_display_singleton.h"
#include <audioin.h>
#include <stdint.h>
#include <stdio.h>

extern "C" {
int sceDisplayWaitSetFrameBuf(void);
int sceKernelDelayThread(unsigned int usec);
}

extern volatile int g_bwMicThreadState;
extern volatile unsigned int g_bwMicFrameIndex;
extern int16_t g_bwMicRingBuffer[256 * 256];

/* 0x8101e23e */
int wpBoundWaveMicThread(unsigned int args, void *argp)
{
	(void)args;
	(void)argp;
	int port = sceAudioInOpenPort(SCE_AUDIO_IN_PORT_TYPE_VOICE, 256, 16000,
				      SCE_AUDIO_IN_PARAM_FORMAT_S16_MONO);
	if (port < 0) {
		printf("Error: sceAudioInOpenPort 0x%08x\n", port);
		return -1;
	}
	sceDisplayWaitSetFrameBuf();
	g_bwMicThreadState = 1;
	g_bwMicFrameIndex = 0;
	while (g_bwMicThreadState == 1) {
		unsigned int slot = g_bwMicFrameIndex & 0xFFu;
		int err = sceAudioInInput(port, &g_bwMicRingBuffer[slot * 256]);
		if (err < 0) {
			printf("Error: sceAudioInInput %d 0x%08x\n", err, err);
			sceKernelDelayThread(4000000);
			g_bwMicThreadState = 3;
			break;
		}
		g_bwMicFrameIndex++;
	}
	sceAudioInReleasePort(port);
	return 0;
}
