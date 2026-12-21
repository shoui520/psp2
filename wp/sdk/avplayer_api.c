#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <kernel.h>
#include <sceavplayer.h>

typedef void *SceClibMspace;

extern SceClibMspace sceClibMspaceCreate(void *memblock, SceSize size);
extern void sceClibMspaceDestroy(SceClibMspace mspace);
extern void *sceClibMspaceMalloc(SceClibMspace mspace, SceSize size);
extern void sceClibMspaceFree(SceClibMspace mspace, void *ptr);
extern int sceClibPrintf(const char *fmt, ...);
extern void *sceClibMemset(void *dst, int ch, SceSize len);
extern void *sceClibMemcpy(void *dst, const void *src, SceSize len);
extern int sceClibMemcmp(const void *lhs, const void *rhs, SceSize len);

extern int avPlayerLogInfo(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogError(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogDebug(int level, const char *fn, int line, const char *fmt, ...);

extern void *avPlayerDemuxCtor(void *obj);
extern void *avPlayerAvcDecCtor(void *obj);
extern void *avPlayerAudioDecCtor(void *obj);
extern int avPlayerCoreInit(void *core, const SceAvPlayerMemAllocator *memAlloc,
			    const SceAvPlayerEventReplacement *evtRep, int dbgLevel,
			    uint32_t vidBufSize, int32_t audBufSize, uint8_t autoStart,
			    const void *defLang);
extern int avPlayerCoreSetDemux(void *core, void *demux);
extern int avPlayerCoreAddSource(void *core, const char *uri);
extern int avPlayerCoreStreamCount(void *core);
extern int avPlayerCoreGetStreamInfo(void *core, uint32_t id, SceAvPlayerStreamInfo *info);
extern int avPlayerCoreSetVideoDecoder(void *core, void *dec);
extern int avPlayerCoreSetAudioDecoder(void *core, void *dec);
extern int avPlayerCoreEnableStream(void *core, uint32_t id);
extern int avPlayerCoreStart(void *core);
extern int avPlayerCoreStop(void *core);
extern int avPlayerCoreIsActive(void *core);
extern int avPlayerCoreIsBuffering(void *core);
extern int avPlayerCoreGetAudioData(void *core, SceAvPlayerFrameInfo *info);
extern int avPlayerCoreGetVideoData(void *core, SceAvPlayerFrameInfo *info);
extern int avPlayerCoreClose(void *core);
extern int avPlayerCoreSetLooping(void *core, uint8_t loop);
extern int avPlayerDemuxSetLooping(void *demux, uint8_t loop);

struct AvPlayerQueueNode {
	struct AvPlayerQueueNode *m_next;
	uint32_t m_data;
	struct AvPlayerQueueNode *m_prev;
};

struct AvPlayerMutexList {
	uint32_t m_externalBuf;
	void *m_head;
	void *m_tail;
	struct AvPlayerQueueNode *m_sentinel;
	SceKernelLwMutexWork m_mutex;
};

struct AvPlayerCoreLayout {
	void *m_callbacks[4];                   /* 0x00 */
	struct AvPlayerMutexList m_videoList;   /* 0x10..0x3F */
	void *m_demux;                          /* 0x40 */
	uint32_t m_demuxReserved;               /* 0x44 */
	uint32_t m_streamMasks[4];              /* 0x48 */
	struct AvPlayerMutexList m_audioList;   /* 0x58..0x87 */
	uint8_t m_playing;                      /* 0x88 */
	uint8_t m_playAlign[7];                 /* 0x89 */
	int64_t m_startPts;                     /* 0x90 */
	int64_t m_curPts;                       /* 0x98 */
	int64_t m_endPts;                       /* 0xA0 */
	int64_t m_videoPts;                     /* 0xA8 */
	int64_t m_audioPts;                     /* 0xB0 */
	int64_t m_basePts;                      /* 0xB8 */
	int64_t m_clockOffset;                  /* 0xC0 */
	uint32_t m_playbackRate;                /* 0xC8 */
	uint32_t m_loopCount;                   /* 0xCC */
	uint8_t m_loopEnabled;                  /* 0xD0 */
	uint8_t m_loopAlign[7];                 /* 0xD1 */
	uint8_t m_eosFlag;                      /* 0xD8 */
	uint8_t m_eosAlign[3];                  /* 0xD9 */
	uint32_t m_decoderState[3];             /* 0xDC */
	int32_t m_activeSource;                 /* 0xE8 */
	SceUID m_coreMutex;                     /* 0xEC */
	uint32_t m_syncWords[2];                /* 0xF0 */
	uint32_t m_pendingRate;                 /* 0xF8 */
	uint8_t m_paused;                       /* 0xFC */
	uint8_t m_pauseAlign[3];                /* 0xFD */
	uint8_t m_videoTrackInfo[20];           /* 0x100 */
	uint8_t m_timingInfo[8];                /* 0x114 */
	uint8_t m_audioTrackInfo[20];           /* 0x11C */
	uint32_t m_subState[8];                 /* 0x130 */
	struct AvPlayerMutexList m_textList;    /* 0x150..0x17F */
	uint32_t m_renderState[2];              /* 0x180 */
	uint32_t m_capabilities;                /* 0x188 */
	uint32_t m_errorCode;                   /* 0x18C */
	uint8_t m_autoSelect;                   /* 0x190 */
	uint8_t m_defaultLang[4];               /* 0x191 */
	uint8_t m_langAlign[3];                 /* 0x195 */
	uint32_t m_bufferMode;                  /* 0x198 */
	uint32_t m_tailAlign;                   /* 0x19C */
};

struct AvPlayerVtbl {
	void (*m_dtor)(void *self);
	void (*m_destroy)(void *self);
};

struct AvPlayerObjHeader {
	const struct AvPlayerVtbl *m_vtable;
	void *m_allocArg;
	int32_t m_dbgLevel;
};

struct AvPlayerDemuxHeader {
	const struct AvPlayerVtbl *m_vtable;
	void *m_fileReplacement;
	void *m_memReplacement;
	int32_t m_dbgLevel;
	void *m_heapMem;
	uint32_t m_heapSize;
};

struct AvPlayerHandleImpl {
	struct AvPlayerCoreLayout *m_core;      /* 0x00 */
	struct AvPlayerDemuxHeader *m_demux;    /* 0x04 */
	struct AvPlayerObjHeader *m_audioDec;   /* 0x08 */
	struct AvPlayerObjHeader *m_videoDec;   /* 0x0C */
	void *m_coreHeapMem;                    /* 0x10 */
	void *m_demuxHeapMem;                   /* 0x14 */
	SceAvPlayerInitData m_init;             /* 0x18..0x5B (0x44 bytes) */
	volatile int32_t m_activeState;         /* 0x5C */
};

struct AvPlayerCbPair {
	void *m_arg;
	void (*m_cb)(void *p, int32_t argEventId, int32_t argSourceId, void *argEventData);
};

static SceClibMspace g_avCoreHeap = NULL;
static int32_t g_avDbgLevel = 0;
static struct AvPlayerHandleImpl *g_avAutoPlayHandle = NULL;
static void *g_avUserEventArg = NULL;
static void (*g_avUserEventCb)(void *p, int32_t argEventId, int32_t argSourceId,
			       void *argEventData) = NULL;
static SceAvPlayerInitData *g_avActiveInit = NULL;

static void avPlayerAtomicSet(volatile int32_t *dst, int32_t val)
{
	do {
		__ldrex((volatile unsigned int *)dst);
	} while (__strex((unsigned int)val, (volatile unsigned int *)dst) != 0);
}

/* 0x810b71a4 */
int avPlayerHeapCreate(SceSize size, void *memblock)
{
	g_avCoreHeap = sceClibMspaceCreate(memblock, size);
	sceClibPrintf("memheap g_coreHEAP = 0x%x\n", (unsigned int)g_avCoreHeap);
	return (g_avCoreHeap != NULL) ? 0 : -1;
}

/* 0x810b71d8 */
int avPlayerHeapDestroy(void)
{
	sceClibMspaceDestroy(g_avCoreHeap);
	g_avCoreHeap = NULL;
	return 0;
}

/* 0x810b71ee */
__attribute__((noinline))
void *avPlayerHeapCalloc(int align, SceSize size)
{
	void *ptr = sceClibMspaceMalloc(g_avCoreHeap, size);
	(void)align;
	sceClibMemset(ptr, 0, size);
	return ptr;
}

/* 0x810b720e */
__attribute__((noinline))
void avPlayerHeapFree(void *ptr)
{
	sceClibMspaceFree(g_avCoreHeap, ptr);
}

/* 0x810b66c4 */
int sceAvPlayerStop(SceAvPlayerHandle h)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (impl == NULL)
		return -1;
	if (avPlayerCoreStop(impl->m_core) < 0)
		return -1;
	avPlayerAtomicSet(&impl->m_activeState, -1);
	return 0;
}

/* 0x810b66f8 */
int sceAvPlayerStart(SceAvPlayerHandle h)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (impl == NULL)
		return -1;
	if (avPlayerCoreStart(impl->m_core) < 0)
		return -1;
	avPlayerAtomicSet(&impl->m_activeState, 1);
	return 0;
}

/* 0x810b672a */
int sceAvPlayerEnableStream(SceAvPlayerHandle h, uint32_t argStreamId)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	SceAvPlayerStreamInfo info;
	if (impl == NULL)
		return -1;
	if (avPlayerCoreGetStreamInfo(impl->m_core, argStreamId, &info) < 0)
		return -1;

	if (info.type == SCE_AVPLAYER_VIDEO) {
		if (impl->m_videoDec == NULL) {
			void *raw = avPlayerHeapCalloc(1, 96);
			struct AvPlayerObjHeader *dec = (raw != NULL)
				? (struct AvPlayerObjHeader *)avPlayerAvcDecCtor(raw)
				: NULL;
			impl->m_videoDec = dec;
			avPlayerCoreSetVideoDecoder(impl->m_core, dec);
			impl->m_videoDec->m_allocArg = &impl->m_init;
			impl->m_videoDec->m_dbgLevel = impl->m_init.debugLevel;
		}
	} else if (info.type == SCE_AVPLAYER_AUDIO) {
		if (impl->m_audioDec == NULL) {
			void *raw = avPlayerHeapCalloc(1, 96);
			struct AvPlayerObjHeader *dec = (raw != NULL)
				? (struct AvPlayerObjHeader *)avPlayerAudioDecCtor(raw)
				: NULL;
			impl->m_audioDec = dec;
			avPlayerCoreSetAudioDecoder(impl->m_core, dec);
			impl->m_audioDec->m_allocArg = &impl->m_init;
			impl->m_audioDec->m_dbgLevel = impl->m_init.debugLevel;
		}
	} else {
		return -1;
	}
	return avPlayerCoreEnableStream(impl->m_core, argStreamId);
}

/* 0x810b67ce */
int sceAvPlayerGetStreamInfo(SceAvPlayerHandle h, uint32_t argStreamId,
			     SceAvPlayerStreamInfo *argInfo)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (argInfo == NULL)
		return -1;
	return avPlayerCoreGetStreamInfo(impl->m_core, argStreamId, argInfo);
}

/* 0x810b67ea */
int sceAvPlayerStreamCount(SceAvPlayerHandle h)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (impl == NULL)
		return -1;
	return avPlayerCoreStreamCount(impl->m_core);
}

/* 0x810b67fe */
static void avPlayerAutoPlayEventCallback(void *p, int32_t argEventId,
					  int32_t argSourceId, void *argEventData)
{
	struct AvPlayerHandleImpl *impl = g_avAutoPlayHandle;
	if (argEventId == SCE_AVPLAYER_STATE_READY) {
		int videoId = -1;
		int audioId = -1;
		int count = (impl != NULL) ? avPlayerCoreStreamCount(impl->m_core) : -1;
		avPlayerLogInfo(g_avDbgLevel, "SceAvPlayerAutoPlayEventCallback", 47,
				" Received Event SCE_AVPLAYER_STATE_READY ");
		if (count == 0) {
			sceAvPlayerStop(impl);
			avPlayerLogError(g_avDbgLevel, "SceAvPlayerAutoPlayEventCallback", 50,
					 "Number of streams available are ZERO ");
			return;
		}
		if (count > 0) {
			for (int i = 0; i < count; ++i) {
				SceAvPlayerStreamInfo info;
				int err = avPlayerCoreGetStreamInfo(impl->m_core, (uint32_t)i, &info);
				if (err != 0) {
					sceAvPlayerStop(impl);
					avPlayerLogError(g_avDbgLevel,
							 "SceAvPlayerAutoPlayEventCallback", 61,
							 "sceAvPlayerGetStreamInfo returned error 0x%x ",
							 err);
					return;
				}
				if (info.type == SCE_AVPLAYER_VIDEO) {
					avPlayerLogInfo(
						g_avDbgLevel,
						"SceAvPlayerAutoPlayEventCallback", 66,
						"Video on Stream %d - Width %d Height %d Aspect Ratio %f, Langauge %s ",
						i, info.details.video.width,
						info.details.video.height,
						(double)info.details.video.aspectRatio,
						(const char *)info.details.video.languageCode);
					if (videoId == -1)
						videoId = i;
					if (impl->m_init.defaultLanguage != NULL &&
					    sceClibMemcmp(info.details.video.languageCode,
							  impl->m_init.defaultLanguage, 3u) == 0) {
						videoId = i;
						avPlayerLogDebug(
							g_avDbgLevel,
							"SceAvPlayerAutoPlayEventCallback", 73,
							" Default language %s for Video track (%d) ",
							(const char *)info.details.video.languageCode,
							i);
					}
				} else if (info.type == SCE_AVPLAYER_AUDIO) {
					avPlayerLogInfo(
						g_avDbgLevel,
						"SceAvPlayerAutoPlayEventCallback", 77,
						"Audio on Stream %d - Channels %d, Sampling Rate %d, Language %s ",
						i, (int)info.details.audio.channelCount,
						info.details.audio.sampleRate,
						(const char *)info.details.audio.languageCode);
					if (audioId == -1)
						audioId = i;
					if (impl->m_init.defaultLanguage != NULL &&
					    sceClibMemcmp(info.details.audio.languageCode,
							  impl->m_init.defaultLanguage, 3u) == 0) {
						audioId = i;
						avPlayerLogDebug(
							g_avDbgLevel,
							"SceAvPlayerAutoPlayEventCallback", 84,
							" Default language %s for Audio track (%d) ",
							(const char *)info.details.audio.languageCode,
							i);
					}
				}
			}
			for (int i = 0; i < count; ++i) {
				if (videoId != -1 && i == videoId) {
					int err = sceAvPlayerEnableStream(impl, (uint32_t)videoId);
					if (err != 0) {
						sceAvPlayerStop(impl);
						avPlayerLogError(
							g_avDbgLevel,
							"SceAvPlayerAutoPlayEventCallback", 95,
							"Cannot enable Video stream(id: %d), 0x%x ",
							videoId, err);
						return;
					}
				}
				if (audioId != -1 && i == audioId) {
					int err = sceAvPlayerEnableStream(impl, (uint32_t)audioId);
					if (err != 0) {
						sceAvPlayerStop(impl);
						avPlayerLogError(
							g_avDbgLevel,
							"SceAvPlayerAutoPlayEventCallback", 104,
							"Cannot enable Audio stream (id: %d), 0x%x ",
							audioId, err);
						return;
					}
				}
			}
		}
		if ((videoId & audioId) == -1) {
			sceAvPlayerStop(impl);
			avPlayerLogError(g_avDbgLevel, "SceAvPlayerAutoPlayEventCallback", 118,
					 "Failed to start playback");
			return;
		}
		if (sceAvPlayerStart(impl) != 0) {
			sceAvPlayerStop(impl);
			avPlayerLogError(g_avDbgLevel, "SceAvPlayerAutoPlayEventCallback", 113,
					 "Failed to start playback");
			return;
		}
	}
	if (g_avUserEventCb != NULL)
		g_avUserEventCb(g_avUserEventArg, argEventId, argSourceId, argEventData);
	(void)p;
}

static struct AvPlayerQueueNode *avPlayerAllocSentinel(void)
{
	uint8_t zeroData[4];
	sceClibMemset(zeroData, 0, sizeof(zeroData));
	struct AvPlayerQueueNode *node =
		(struct AvPlayerQueueNode *)avPlayerHeapCalloc(8, sizeof(*node));
	if (node != NULL) {
		node->m_next = NULL;
		node->m_prev = NULL;
		sceClibMemcpy(&node->m_data, zeroData, sizeof(zeroData));
	}
	return node;
}

static void avPlayerInitList(struct AvPlayerMutexList *list)
{
	SceKernelLwMutexOptParam opt;
	sceClibMemset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	sceKernelCreateLwMutex(&list->m_mutex, "Stl Handler Mutex ", 0, 0, &opt);
	list->m_sentinel = avPlayerAllocSentinel();
}

static void avPlayerTermList(struct AvPlayerMutexList *list)
{
	if (list->m_externalBuf == 0) {
		if (list->m_head != NULL)
			avPlayerHeapFree(list->m_head);
		if (list->m_tail != NULL)
			avPlayerHeapFree(list->m_tail);
		if (list->m_sentinel != NULL)
			avPlayerHeapFree(list->m_sentinel);
	}
	sceKernelDeleteLwMutex(&list->m_mutex);
}

/* 0x810b6bae */
SceAvPlayerHandle sceAvPlayerInit(SceAvPlayerInitData *pInit)
{
	if (pInit == NULL)
		return NULL;
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)
		pInit->memoryReplacement.allocate(pInit->memoryReplacement.objectPointer, 32,
						   sizeof(*impl));
	sceClibMemset(impl, 0, sizeof(*impl));
	impl->m_demux = NULL;
	impl->m_audioDec = NULL;
	impl->m_videoDec = NULL;
	impl->m_init.reserved[0] = 0;
	sceClibMemcpy(&impl->m_init, pInit, sizeof(*pInit));
	avPlayerAtomicSet(&impl->m_activeState, 0);

	avPlayerLogInfo(impl->m_init.debugLevel, "sceAvPlayerInit", 149,
			" MVP core shared heap size: %d ", 0x00180000);
	impl->m_coreHeapMem = impl->m_init.memoryReplacement.allocate(
		impl->m_init.memoryReplacement.objectPointer, 32, 0x00180000);
	avPlayerLogInfo(impl->m_init.debugLevel, "sceAvPlayerInit", 153,
			" Demux shared heap size: %d ", 0x000C0000);
	impl->m_demuxHeapMem = impl->m_init.memoryReplacement.allocate(
		impl->m_init.memoryReplacement.objectPointer, 32, 0x000C0000);

	if (avPlayerHeapCreate(0x00180000u, impl->m_coreHeapMem) < 0)
		return NULL;

	struct AvPlayerCbPair cbPair;
	uint8_t isAuto = 0;
	if (impl->m_init.eventReplacement.eventCallback != NULL) {
		cbPair.m_arg = impl->m_init.eventReplacement.objectPointer;
		cbPair.m_cb = impl->m_init.eventReplacement.eventCallback;
	} else {
		isAuto = 1;
		g_avUserEventArg = impl->m_init.eventReplacement.objectPointer;
		g_avUserEventCb = impl->m_init.eventReplacement.eventCallback;
		cbPair.m_cb = avPlayerAutoPlayEventCallback;
		cbPair.m_arg = NULL;
	}

	struct AvPlayerCoreLayout *core = (struct AvPlayerCoreLayout *)
		avPlayerHeapCalloc(1, sizeof(*core));
	if (core != NULL) {
		avPlayerInitList(&core->m_videoList);
		avPlayerInitList(&core->m_audioList);
		core->m_startPts = -1;
		core->m_endPts = -1;
		core->m_playbackRate = 100;
		core->m_activeSource = -1;
		core->m_pendingRate = 100;
		avPlayerInitList(&core->m_textList);
		core->m_capabilities = 0x10000100u;
		core->m_autoSelect = 1;
		core->m_bufferMode = 2;
		g_avActiveInit = &impl->m_init;
		core->m_coreMutex = sceKernelCreateMutex("CoreDecoder", 0x2000u, 0, NULL);
		if (core->m_coreMutex < 0)
			core->m_coreMutex = 0;
	}
	impl->m_core = core;
	if (avPlayerCoreInit(core, &impl->m_init.memoryReplacement,
			     (const SceAvPlayerEventReplacement *)&cbPair,
			     impl->m_init.debugLevel, 0u, 0,
			     impl->m_init.autoStart ? 1u : 0u,
			     impl->m_init.defaultLanguage) >= 0) {
		if (isAuto != 0)
			g_avAutoPlayHandle = impl;
		g_avDbgLevel = impl->m_init.debugLevel;
		return impl;
	}
	pInit->memoryReplacement.deallocate(impl->m_init.memoryReplacement.objectPointer, impl);
	return NULL;
}

/* 0x810b6f92 */
int sceAvPlayerClose(SceAvPlayerHandle h)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (impl == NULL)
		return -1;
	avPlayerCoreClose(impl->m_core);
	if (impl->m_audioDec != NULL)
		impl->m_audioDec->m_vtable->m_destroy(impl->m_audioDec);
	if (impl->m_videoDec != NULL)
		impl->m_videoDec->m_vtable->m_destroy(impl->m_videoDec);
	if (impl->m_demux != NULL)
		impl->m_demux->m_vtable->m_destroy(impl->m_demux);

	struct AvPlayerCoreLayout *core = impl->m_core;
	if (core != NULL) {
		sceKernelCloseMutex(core->m_coreMutex);
		core->m_coreMutex = 0;
		avPlayerTermList(&core->m_textList);
		avPlayerTermList(&core->m_audioList);
		avPlayerTermList(&core->m_videoList);
		avPlayerHeapFree(core);
	}
	avPlayerHeapDestroy();
	impl->m_init.memoryReplacement.deallocate(impl->m_init.memoryReplacement.objectPointer,
						  impl->m_coreHeapMem);
	impl->m_init.memoryReplacement.deallocate(impl->m_init.memoryReplacement.objectPointer,
						  impl->m_demuxHeapMem);
	impl->m_init.memoryReplacement.deallocate(impl->m_init.memoryReplacement.objectPointer,
						  impl);
	return 0;
}

/* 0x810b709e */
int sceAvPlayerAddSource(SceAvPlayerHandle h, const char *argFilename)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (argFilename == NULL || impl == NULL)
		return -1;
	if (impl->m_demux == NULL) {
		void *raw = avPlayerHeapCalloc(4, 112);
		struct AvPlayerDemuxHeader *demux = (raw != NULL)
			? (struct AvPlayerDemuxHeader *)avPlayerDemuxCtor(raw)
			: NULL;
		impl->m_demux = demux;
		demux->m_fileReplacement = &impl->m_init.fileReplacement;
		demux->m_memReplacement = &impl->m_init.memoryReplacement;
		demux->m_dbgLevel = impl->m_init.debugLevel;
		demux->m_heapMem = impl->m_demuxHeapMem;
		demux->m_heapSize = 0x000C0000u;
		int err = avPlayerCoreSetDemux(impl->m_core, impl->m_demux);
		if (err < 0)
			return err;
	}
	int err = avPlayerCoreAddSource(impl->m_core, argFilename);
	return (err < 0) ? err : 0;
}

/* 0x810b710c */
int sceAvPlayerSetLooping(SceAvPlayerHandle h, bool argLooping)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	uint8_t loop = argLooping ? 1u : 0u;
	if (impl == NULL)
		return -1;
	avPlayerDemuxSetLooping(impl->m_core->m_demux, loop);
	avPlayerCoreSetLooping(impl->m_core, loop);
	return 0;
}

/* 0x810b7130 */
bool sceAvPlayerIsActive(SceAvPlayerHandle h)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (impl == NULL)
		return 0;
	if (impl->m_activeState != 0)
		return avPlayerCoreIsActive(impl->m_core) != 0;
	return avPlayerCoreIsBuffering(impl->m_core) == 0;
}

/* 0x810b7158 */
bool sceAvPlayerGetAudioData(SceAvPlayerHandle h, SceAvPlayerFrameInfo *argAudioInfo)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (argAudioInfo == NULL || impl == NULL)
		return false;
	if (impl->m_activeState > 0)
		return avPlayerCoreGetAudioData(impl->m_core, argAudioInfo) != 0;
	return false;
}

/* 0x810b717c */
bool sceAvPlayerGetVideoData(SceAvPlayerHandle h, SceAvPlayerFrameInfo *argVideoInfo)
{
	struct AvPlayerHandleImpl *impl = (struct AvPlayerHandleImpl *)h;
	if (argVideoInfo == NULL || impl == NULL)
		return false;
	if (impl->m_activeState > 0)
		return avPlayerCoreGetVideoData(impl->m_core, argVideoInfo) != 0;
	return false;
}
