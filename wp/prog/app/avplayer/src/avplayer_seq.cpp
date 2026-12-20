#include <kernel.h>
#include <stdint.h>
#include <sceavplayer.h>
#include <string.h>

#include "sh_heap.h"
#include "sh_log.h"

#define AVPLAYER_SEQ_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/app/avplayer/src/avplayer_seq.cpp"

extern SceUID g_charaOpenedFileHandle;
extern SceAvPlayerHandle g_avPlayerHandle;
extern int wpCharaOutputBgm(const void *buf, uint32_t sampleRate, uint16_t channelCount);

int wpAvPlayerReadFile(void *arg, uint8_t *buffer, uint64_t offset, uint32_t length)
{
	(void)arg;
	SceOff seekRet = sceIoLseek(g_charaOpenedFileHandle, static_cast<SceOff>(offset), SCE_SEEK_SET);
	if (seekRet < 0)
		return -1;
	SceOff readRet = static_cast<SceOff>(sceIoRead(g_charaOpenedFileHandle, buffer, length));
	if (readRet < 0)
		return -1;
	if (readRet == static_cast<SceOff>(length))
		return static_cast<int>(readRet);
	return 0;
}

uint64_t wpAvPlayerFileSize(void *arg)
{
	(void)arg;
	if (sceIoLseek(g_charaOpenedFileHandle, 0, SCE_SEEK_SET) < 0)
		return 0;
	SceOff endPos = sceIoLseek(g_charaOpenedFileHandle, 0, SCE_SEEK_END);
	if (endPos < 0)
		return 0;
	if (sceIoLseek(g_charaOpenedFileHandle, 0, SCE_SEEK_SET) < 0)
		return 0;
	return static_cast<uint64_t>(endPos);
}

void wpAvPlayerEventCallback(void *userData, int32_t eventId, int32_t sourceId, void *eventData)
{
	(void)userData;
	(void)sourceId;
	(void)eventData;
	switch (eventId) {
	case SCE_AVPLAYER_STATE_STOP:
		break;
	case SCE_AVPLAYER_STATE_READY: {
		int32_t streamCount = sceAvPlayerStreamCount(g_avPlayerHandle);
		if (streamCount > 0) {
			for (int32_t i = 0; i < streamCount; ++i) {
				SceAvPlayerStreamInfo info;
				if (sceAvPlayerGetStreamInfo(g_avPlayerHandle, static_cast<uint32_t>(i), &info) != 0)
					wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 59);
				if (info.type == SCE_AVPLAYER_VIDEO) {
					if (sceAvPlayerEnableStream(g_avPlayerHandle, static_cast<uint32_t>(i)) != 0)
						wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 69);
				} else if (info.type == SCE_AVPLAYER_AUDIO) {
					if (sceAvPlayerEnableStream(g_avPlayerHandle, static_cast<uint32_t>(i)) != 0)
						wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 80);
				}
			}
			sceAvPlayerStart(g_avPlayerHandle);
		}
		break;
	}
	case SCE_AVPLAYER_STATE_PLAY:
		break;
	case SCE_AVPLAYER_STATE_PAUSE:
		break;
	case SCE_AVPLAYER_STATE_BUFFERING:
		break;
	default:
		break;
	}
}

int wpAvPlayerAudioThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	void *silenceBuf = g_wpHeaps[4].mHeap.allocateAligned(0x20u, 0x4000u);
	memset(silenceBuf, 0, 0x4000u);
	SceAvPlayerFrameInfo audioInfo;
	memset(&audioInfo, 0, sizeof(audioInfo));
	while (sceAvPlayerIsActive(g_avPlayerHandle)) {
		if (sceAvPlayerGetAudioData(g_avPlayerHandle, &audioInfo)) {
			if (wpCharaOutputBgm(audioInfo.pData, audioInfo.details.audio.sampleRate,
					     audioInfo.details.audio.channelCount) != 0)
				wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 129);
		} else {
			if (wpCharaOutputBgm(silenceBuf, 48000u, 2u) != 0)
				wpHeapAssert("ret == 0", AVPLAYER_SEQ_SOURCE_FILE, 135);
		}
	}
	void *ptr = silenceBuf;
	if (ptr != NULL) {
		ShHeap *heap = ShHeap::getMyHeap(ptr);
		heap->free(ptr);
	}
	return sceKernelExitThread(0);
}
