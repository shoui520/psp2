#include "avplayer_internal.h"

static SceAvPlayerInstance *g_avActivePlayer = NULL;
static int32_t g_avGlobalDebugLevel = 0;
SceClibMspace g_avCoreMspace = NULL;
static SceAvPlayerMemAllocator g_avUserMemAlloc;
static SceAvPlayerFileReplacement g_avUserFileOps;
static SceKernelLwMutexWork g_avFileIoLwMutex;
SceAvPlayerMemAllocator *g_avActiveMemAlloc = NULL;
static SceAvPlayerEventReplacement g_avUserEventCb;
uint8_t g_avMp4Preloaded = 0;

void avLogDebug(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...)
{
	if (level == SCE_AVPLAYER_DBG_ALL) {
		char buffer[256];
		va_list args;
		va_start(args, fmt);
		int32_t prefixLen = sceClibSnprintf(buffer, sizeof(buffer), "D/ %s [%u]: ", funcName, line);
		if (prefixLen < 255)
			sceClibVsnprintf(&buffer[prefixLen], sizeof(buffer) - (SceSize)prefixLen, fmt, args);
		va_end(args);
		sceClibPrintf("%s\n", buffer);
	}
}

int32_t avThreadTrampoline(SceSize argSize, void *argBlock)
{
	(void)argSize;
	AvThreadStartArg *startArg = (AvThreadStartArg *)argBlock;
	startArg->entry(startArg->context);
	return 0;
}

static void *avDefaultAllocate(void *argP, uint32_t alignment, uint32_t size)
{
	(void)argP;
	return g_avUserMemAlloc.allocate(g_avUserMemAlloc.objectPointer, alignment, size);
}

static void avDefaultDeallocate(void *argP, void *mem)
{
	(void)argP;
	g_avUserMemAlloc.deallocate(g_avUserMemAlloc.objectPointer, mem);
}

static void *avDefaultAllocateTexture(void *argP, uint32_t alignment, uint32_t size)
{
	(void)argP;
	return g_avUserMemAlloc.allocateTexture(g_avUserMemAlloc.objectPointer, alignment, size);
}

static void avDefaultDeallocateTexture(void *argP, void *mem)
{
	(void)argP;
	g_avUserMemAlloc.deallocateTexture(g_avUserMemAlloc.objectPointer, mem);
}

int avLockedFileOpen(void *argP, const char *filename)
{
	if (filename == NULL)
		return -1;
	sceKernelLockLwMutex(&g_avFileIoLwMutex, 1, NULL);
	int ret = g_avUserFileOps.open(argP, filename);
	sceKernelUnlockLwMutex(&g_avFileIoLwMutex, 1);
	return ret;
}

int avLockedFileClose(void *argP)
{
	sceKernelLockLwMutex(&g_avFileIoLwMutex, 1, NULL);
	int ret = g_avUserFileOps.close(argP);
	sceKernelUnlockLwMutex(&g_avFileIoLwMutex, 1);
	return ret;
}

int avLockedFileReadOffset(void *argP, uint8_t *buffer, uint64_t position, uint32_t length)
{
	sceKernelLockLwMutex(&g_avFileIoLwMutex, 1, NULL);
	int ret = g_avUserFileOps.readOffset(argP, buffer, position, length);
	sceKernelUnlockLwMutex(&g_avFileIoLwMutex, 1);
	return ret;
}

uint64_t avLockedFileSize(void *argP)
{
	sceKernelLockLwMutex(&g_avFileIoLwMutex, 1, NULL);
	uint64_t ret = g_avUserFileOps.size(argP);
	sceKernelUnlockLwMutex(&g_avFileIoLwMutex, 1);
	return ret;
}

static void avAutoPlayEventCallback(void *userPtr, int32_t eventId, int32_t sourceId, void *eventData)
{
	(void)userPtr;
	SceAvPlayerInstance *player = g_avActivePlayer;
	if (eventId != SCE_AVPLAYER_STATE_READY) {
		if (g_avUserEventCb.eventCallback != NULL)
			g_avUserEventCb.eventCallback(g_avUserEventCb.objectPointer, eventId, sourceId, eventData);
		return;
	}

	int32_t count = sceAvPlayerStreamCount((SceAvPlayerHandle)g_avActivePlayer);
	avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 126,
	           " Received Event SCE_AVPLAYER_STATE_READY ");
	if (count == 0) {
		sceAvPlayerStop((SceAvPlayerHandle)g_avActivePlayer);
		avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 129,
		           "Number of streams available are ZERO ");
		return;
	}
	if (count <= 0)
		return;

	int32_t selectedVideo = -1;
	int32_t selectedAudio = -1;
	int32_t selectedText = -1;

	for (int32_t i = 0; i < count; i++) {
		SceAvPlayerStreamInfo info;
		int32_t infoErr = sceAvPlayerGetStreamInfo((SceAvPlayerHandle)g_avActivePlayer, (uint32_t)i, &info);
		if (infoErr != 0) {
			sceAvPlayerStop((SceAvPlayerHandle)g_avActivePlayer);
			avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 140,
			           "sceAvPlayerGetStreamInfo returned error 0x%x ", infoErr);
			return;
		}
		if (info.type == SCE_AVPLAYER_VIDEO) {
			avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 146,
			           "Video on Stream %d - Width %d Height %d Aspect Ratio %f, Langauge %s ",
			           i, info.details.video.width, info.details.video.height,
			           (double)info.details.video.aspectRatio, info.details.video.languageCode);
			if (selectedVideo == -1)
				selectedVideo = i;
			if (player->initData.defaultLanguage != NULL &&
			    sceClibMemcmp(info.details.video.languageCode, player->initData.defaultLanguage, 3u) == 0) {
				selectedVideo = i;
				avLogInfo(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 152,
				          " Default language %s for Video track (%d) ",
				          info.details.video.languageCode, i);
			}
		} else if (info.type == SCE_AVPLAYER_AUDIO) {
			avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 157,
			           "Audio on Stream %d - Channels %d, Sampling Rate %d, Language %s ",
			           i, (uint32_t)info.details.audio.channelCount, info.details.audio.sampleRate,
			           info.details.audio.languageCode);
			if (selectedAudio == -1)
				selectedAudio = i;
			if (player->initData.defaultLanguage != NULL &&
			    sceClibMemcmp(info.details.audio.languageCode, player->initData.defaultLanguage, 3u) == 0) {
				selectedAudio = i;
				avLogInfo(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 163,
				          " Default language %s for Audio track (%d) ",
				          info.details.audio.languageCode, i);
			}
		} else if (info.type == SCE_AVPLAYER_TIMEDTEXT) {
			avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 167,
			           "Timed Text on Stream %d - Language %s ",
			           i, info.details.subs.languageCode);
			if (selectedText == -1)
				selectedText = i;
			if (player->initData.defaultLanguage != NULL &&
			    sceClibMemcmp(info.details.subs.languageCode, player->initData.defaultLanguage, 3u) == 0) {
				selectedText = i;
				avLogInfo(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 173,
				          " Default language %s for TimedText track (%d) ",
				          info.details.subs.languageCode, i);
			}
		}
	}

	for (int32_t i = 0; i < count; i++) {
		if (selectedVideo != -1 && i == selectedVideo) {
			int32_t err = sceAvPlayerEnableStream((SceAvPlayerHandle)g_avActivePlayer, (uint32_t)selectedVideo);
			if (err != 0) {
				sceAvPlayerStop((SceAvPlayerHandle)g_avActivePlayer);
				avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 184,
				           "Cannot enable Video stream(id: %d), 0x%x ", selectedVideo, err);
				return;
			}
		}
		if (selectedAudio != -1 && i == selectedAudio) {
			int32_t err = sceAvPlayerEnableStream((SceAvPlayerHandle)g_avActivePlayer, (uint32_t)selectedAudio);
			if (err != 0) {
				sceAvPlayerStop((SceAvPlayerHandle)g_avActivePlayer);
				avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 193,
				           "Cannot enable Audio stream (id: %d), 0x%x ", selectedAudio, err);
				return;
			}
		}
		if (selectedText != -1 && i == selectedText) {
			int32_t err = sceAvPlayerEnableStream((SceAvPlayerHandle)g_avActivePlayer, (uint32_t)selectedText);
			if (err != 0) {
				sceAvPlayerStop((SceAvPlayerHandle)g_avActivePlayer);
				avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 201,
				           "Cannot enable TimedText stream (id: %d), 0x%x ", selectedText, err);
				return;
			}
		}
	}

	if (selectedVideo == -1 && selectedAudio == -1) {
		sceAvPlayerStop((SceAvPlayerHandle)g_avActivePlayer);
		avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 215,
		           "Failed to start playback");
		return;
	}
	if (sceAvPlayerStart((SceAvPlayerHandle)g_avActivePlayer) < 0) {
		sceAvPlayerStop((SceAvPlayerHandle)g_avActivePlayer);
		avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 210,
		           "Failed to start playback");
	}
}

extern "C" {

#ifndef AVPLAYER_STATIC
int32_t module_start(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	g_avMp4Preloaded = 1;
	return 0;
}
#endif

SceAvPlayerHandle sceAvPlayerInit(SceAvPlayerInitData *pInit)
{
	if (pInit == NULL)
		return NULL;

	if (pInit->memoryReplacement.allocate == NULL ||
	    pInit->memoryReplacement.allocateTexture == NULL ||
	    pInit->memoryReplacement.deallocate == NULL ||
	    pInit->memoryReplacement.deallocateTexture == NULL) {
		avLogError(pInit->debugLevel, "sceAvPlayerInit", 237,
		           "All allocators are required for AVPlayer Initialisation.");
		return NULL;
	}

	g_avUserMemAlloc = pInit->memoryReplacement;

	SceAvPlayerInstance *player = (SceAvPlayerInstance *)pInit->memoryReplacement.allocate(
	    pInit->memoryReplacement.objectPointer, 32, sizeof(SceAvPlayerInstance));
	if (player == NULL)
		return NULL;

	sceClibMemset(player, 0, sizeof(SceAvPlayerInstance));
	sceClibMemset(&g_avUserFileOps, 0, sizeof(g_avUserFileOps));

	SceKernelLwMutexOptParam lwOpt;
	sceClibMemset(&lwOpt, 0, sizeof(lwOpt));
	lwOpt.size = sizeof(lwOpt);
	sceKernelCreateLwMutex(&g_avFileIoLwMutex, "FileIOLock", 0, 0, &lwOpt);

	sceClibMemcpy_safe(&player->initData, pInit, sizeof(SceAvPlayerInitData));
	player->initData.memoryReplacement.allocate = avDefaultAllocate;
	player->initData.memoryReplacement.deallocate = avDefaultDeallocate;
	player->initData.memoryReplacement.allocateTexture = avDefaultAllocateTexture;
	player->initData.memoryReplacement.deallocateTexture = avDefaultDeallocateTexture;

	if (player->initData.fileReplacement.open != NULL &&
	    player->initData.fileReplacement.close != NULL &&
	    player->initData.fileReplacement.readOffset != NULL &&
	    player->initData.fileReplacement.size != NULL) {
		g_avUserFileOps = player->initData.fileReplacement;
		player->initData.fileReplacement.open = avLockedFileOpen;
		player->initData.fileReplacement.close = avLockedFileClose;
		player->initData.fileReplacement.readOffset = avLockedFileReadOffset;
		player->initData.fileReplacement.size = avLockedFileSize;
	} else {
		player->initData.fileReplacement.open = NULL;
		player->initData.fileReplacement.close = NULL;
		player->initData.fileReplacement.readOffset = NULL;
		player->initData.fileReplacement.size = NULL;
	}

	const SceSize coreHeapSize = 0x180000u;
	avLogDebug(pInit->debugLevel, "sceAvPlayerInit", 279,
	           " MVP core shared heap size: %d ", (int32_t)coreHeapSize);
	void *coreHeap = pInit->memoryReplacement.allocate(pInit->memoryReplacement.objectPointer, 32, coreHeapSize);
	if (coreHeap == NULL)
		return NULL;

	if (avMspaceInit(coreHeapSize, coreHeap) < 0) {
		pInit->memoryReplacement.deallocate(pInit->memoryReplacement.objectPointer, coreHeap);
		return NULL;
	}

	SceAvPlayerInstance *placed = (SceAvPlayerInstance *)::operator new(sizeof(SceAvPlayerInstance), player);
	if (placed != NULL) {
		placed->controller = NULL;
		placed->sourceFilter = NULL;
		placed->decoderList.init();
		placed->coreHeapMem = coreHeap;
		placed->demuxHeapMem = NULL;
		placed->sourceAdded = 0;
	}

	if (player->initData.eventReplacement.eventCallback == NULL)
		player->initData.autoStart = true;

	SceAvPlayerEventReplacement ctrlEventCb;
	if (player->initData.autoStart) {
		g_avUserEventCb = player->initData.eventReplacement;
		ctrlEventCb.objectPointer = NULL;
		ctrlEventCb.eventCallback = avAutoPlayEventCallback;
	} else {
		ctrlEventCb = player->initData.eventReplacement;
	}

	AvController *controller = (AvController *)avMspaceAlloc(1, sizeof(AvController));
	if (controller != NULL) {
		controller->streamList.init();
		controller->demux = NULL;
		controller->streamDescList.init();
		controller->loopFlagPending = 0;
		controller->clockSynced = 0;
		controller->loopingEnabled = 0;
		controller->videoLoopPending = 0;
		controller->audioLoopPending = 0;
		controller->loopBothReady = 0;
		controller->activeAudioStream = -1;
		controller->streamMutex = 0;
		controller->playbackMode = AV_PLAYMODE_NORMAL;
		controller->trickSpeed = 100;
		controller->jumpCompletePending = 0;
		controller->stateMachine = NULL;
		controller->sourceFilter = NULL;
		controller->audioDecoder = NULL;
		controller->videoDecoder = NULL;
		controller->sourceList.init();
		controller->sourceId = 0;
		controller->activeSourceId = 0;
		controller->basePriority = 0x10000100;
		controller->numOutputVideoBuffers = 0;
		controller->autoStartFlag = 1;
		controller->decoderList.init();
		controller->debugLevel = 2;
		controller->highFrameRateFlag = 0;
		controller->timedTextAuBufSize = 0x80000u;
		controller->audioAuBufSize = 0x20000u;
		controller->videoAuBufSize = 0x40000u;
		g_avActiveMemAlloc = &player->initData.memoryReplacement;
		sceClibMemset(&controller->memAlloc, 0, sizeof(controller->memAlloc));
		sceClibMemset(&controller->eventCb, 0, sizeof(controller->eventCb));
		sceClibMemset(&controller->fileOps, 0, sizeof(controller->fileOps));
		sceClibMemset(controller->defaultLanguage, 0, sizeof(controller->defaultLanguage));
		controller->streamMutex = sceKernelCreateMutex("CoreDecoder", 0x2000u, 0, NULL);
		if (controller->streamMutex < 0)
			controller->streamMutex = 0;
	}
	player->controller = controller;

	if (player->controller->init() < 0 ||
	    player->controller->supplyReplacements(&player->initData.memoryReplacement, &ctrlEventCb,
	                                           player->initData.debugLevel,
	                                           player->initData.basePriority,
	                                           player->initData.numOutputVideoFrameBuffers,
	                                           (uint8_t)player->initData.autoStart,
	                                           player->initData.defaultLanguage) < 0) {
		player->initData.memoryReplacement.deallocate(player->initData.memoryReplacement.objectPointer, player);
		return NULL;
	}

	if (player->initData.autoStart)
		g_avActivePlayer = player;
	g_avGlobalDebugLevel = player->initData.debugLevel;
	return (SceAvPlayerHandle)player;
}

int32_t sceAvPlayerPostInit(SceAvPlayerHandle h, SceAvPlayerPostInitData *pPostInit)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (pPostInit == NULL || player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return player->controller->setDemuxVideoBufferSize(pPostInit->demuxVideoBufferSize);
}

#ifdef AVPLAYER_STATIC
__attribute__((noinline)) void avMspaceDelete(void *ptr);
#endif

int32_t sceAvPlayerClose(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	void *coreHeap = player->coreHeapMem;
	void *objPtr = player->initData.memoryReplacement.objectPointer;
	void (*deallocFn)(void *, void *) = player->initData.memoryReplacement.deallocate;

	player->controller->finalize();
	avAtomicStore32(&player->sourceAdded, 0xFFFFFFFFu);

	for (uint32_t i = 0; i < player->decoderList.count; i++) {
		AvDecoder *dec = player->decoderList.at(i);
		if (dec != NULL)
			delete dec;
	}
	player->decoderList.clear();

	if (player->sourceFilter != NULL)
		delete player->sourceFilter;

	if (player->controller != NULL) {
#ifdef AVPLAYER_STATIC
		player->controller->~AvController();
		avMspaceDelete(player->controller);
#else
		delete player->controller;
#endif
	}

	player->initData.memoryReplacement.deallocate(
	    player->initData.memoryReplacement.objectPointer, player->demuxHeapMem);

	player->decoderList.destroyMembers();
	avMspaceDestroy();
	sceKernelDeleteLwMutex(&g_avFileIoLwMutex);

	if (deallocFn != NULL) {
		deallocFn(objPtr, coreHeap);
		deallocFn(objPtr, player);
	}
	return SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerAddSource(SceAvPlayerHandle h, const char *argFilename)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (argFilename == NULL || player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	if (player->sourceFilter == NULL) {
		const char *ext = sceClibStrrchr(argFilename, '.');
		bool isMp4 = false;
		if (ext != NULL) {
			isMp4 = (sceClibStrncasecmp(ext, ".mp4", 4u) == 0 ||
			         sceClibStrncasecmp(ext, ".m4v", 4u) == 0 ||
			         sceClibStrncasecmp(ext, ".m3d", 4u) == 0 ||
			         sceClibStrncasecmp(ext, ".m4a", 4u) == 0 ||
			         sceClibStrncasecmp(ext, ".mov", 4u) == 0 ||
			         sceClibStrncasecmp(ext, ".m3d", 4u) == 0);
		}
		uint32_t heapSize = isMp4 ? 786432u : 18612224u;
		avLogDebug(player->initData.debugLevel, "sceAvPlayerAddSource", 392,
		           " Demux shared heap size: %d ", (int32_t)heapSize);
		player->demuxHeapMem = player->initData.memoryReplacement.allocate(
		    player->initData.memoryReplacement.objectPointer, 32, heapSize);
		if (!isMp4)
			return SCE_AVPLAYER_ERR_OPERATION_FAILED;

		void *mem = avMspaceAlloc(4, sizeof(AvMp4SourceFilter));
		AvMp4SourceFilter *srcFilter = (mem != NULL) ? new (mem) AvMp4SourceFilter() : NULL;
		player->sourceFilter = srcFilter;
		if (srcFilter == NULL)
			return SCE_AVPLAYER_ERR_NO_MEMORY;

		srcFilter->fileOpsPtr = &player->initData.fileReplacement;
		srcFilter->memAllocPtr = &player->initData.memoryReplacement;
		srcFilter->debugLevel = player->initData.debugLevel;
		srcFilter->demuxHeapMem = player->demuxHeapMem;
		srcFilter->demuxHeapSize = heapSize;
		if (player->controller->setSourceFilter(player->sourceFilter) < 0)
			return SCE_AVPLAYER_ERR_OPERATION_FAILED;
	}

	if (player->controller->addSource(argFilename) < 0)
		return SCE_AVPLAYER_ERR_OPERATION_FAILED;
	avAtomicStore32(&player->sourceAdded, 1u);
	return SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerStreamCount(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return player->controller->getStreamCount();
}

int32_t sceAvPlayerGetStreamInfo(SceAvPlayerHandle h, uint32_t argStreamID, SceAvPlayerStreamInfo *argInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (argInfo == NULL || player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->getStreamInfo(argStreamID, argInfo) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerEnableStream(SceAvPlayerHandle h, uint32_t argStreamID)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	if (player->controller->isStreamEnabled(argStreamID) != 0)
		return SCE_AVPLAYER_ERR_OPERATION_FAILED;

	SceAvPlayerStreamInfo info;
	if (player->controller->getStreamInfo(argStreamID, &info) < 0)
		return SCE_AVPLAYER_ERR_OPERATION_FAILED;

	if (player->decoderList.count < (uint32_t)player->controller->getStreamCount()) {
		switch (info.type) {
		case SCE_AVPLAYER_VIDEO: {
			void *mem = avMspaceAlloc(1, sizeof(AvAvcDecoder));
			AvAvcDecoder *dec = (mem != NULL) ? new (mem) AvAvcDecoder() : NULL;
			if (dec == NULL)
				return SCE_AVPLAYER_ERR_NO_MEMORY;
			AvDecoder *baseDec = dec;
			player->decoderList.pushBack(baseDec);
			player->controller->registerVideoDecoder(dec);
			dec->debugLevel = player->initData.debugLevel;
			dec->memAlloc = &player->initData.memoryReplacement;
			break;
		}
		case SCE_AVPLAYER_AUDIO: {
			AvDecoder *audioDec = NULL;
			if (player->controller->hasDecoderForType(SCE_AVPLAYER_AUDIO) == 0) {
				void *mem = avMspaceAlloc(1, sizeof(AvAacDecoder));
				audioDec = (mem != NULL) ? new (mem) AvAacDecoder() : NULL;
				if (audioDec == NULL)
					return SCE_AVPLAYER_ERR_NO_MEMORY;
				player->decoderList.pushBack(audioDec);
				player->controller->registerAudioDecoder(audioDec);
			} else {
				audioDec = player->controller->findDecoderForType(SCE_AVPLAYER_AUDIO);
				if (audioDec == NULL) {
					void *mem = avMspaceAlloc(1, sizeof(AvAacDecoder));
					audioDec = (mem != NULL) ? new (mem) AvAacDecoder() : NULL;
					if (audioDec == NULL)
						return SCE_AVPLAYER_ERR_NO_MEMORY;
					player->decoderList.pushBack(audioDec);
					player->controller->registerAudioDecoder(audioDec);
				}
			}
			audioDec->memAlloc = &player->initData.memoryReplacement;
			audioDec->debugLevel = player->initData.debugLevel;
			break;
		}
		case SCE_AVPLAYER_TIMEDTEXT:
			break;
		default:
			return SCE_AVPLAYER_ERR_OPERATION_FAILED;
		}
	}

	return (player->controller->enableStream(argStreamID) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerDisableStream(SceAvPlayerHandle h, uint32_t argStreamID)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->disableStream(argStreamID) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerStart(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->start() >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerStop(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->stop() >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerPause(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	if (player->sourceAdded == 0 &&
	    (player->controller->isEof() != 0 || player->controller->isActive() == 0)) {
		return SCE_AVPLAYER_NO_ERR;
	}
	return (player->controller->pause() >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerResume(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	if (player->sourceAdded == 0 &&
	    (player->controller->isEof() != 0 || player->controller->isActive() == 0)) {
		return SCE_AVPLAYER_NO_ERR;
	}
	return (player->controller->resume() >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerSetLooping(SceAvPlayerHandle h, bool loopFlag)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	if (player->sourceAdded != 1)
		return SCE_AVPLAYER_ERR_OPERATION_FAILED;
	uint8_t flag = (uint8_t)loopFlag;
	player->controller->demux->setLooping(flag);
	player->controller->setLooping(flag);
	return SCE_AVPLAYER_NO_ERR;
}

bool sceAvPlayerIsActive(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return false;
	if (player->sourceAdded != 0)
		return player->controller->isActive();
	return (player->controller->isEof() == 0);
}

bool sceAvPlayerGetAudioData(SceAvPlayerHandle h, SceAvPlayerFrameInfo *audioInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (audioInfo == NULL || player == NULL)
		return false;
	if ((int32_t)player->sourceAdded > 0)
		return player->controller->getAudioData(audioInfo);
	return false;
}

bool sceAvPlayerGetVideoData(SceAvPlayerHandle h, SceAvPlayerFrameInfo *videoInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (videoInfo == NULL || player == NULL || (int32_t)player->sourceAdded <= 0)
		return false;

	SceAvPlayerFrameInfo tmp;
	sceClibMemset(&tmp, 0, sizeof(tmp));
	bool got = false;
	int32_t attempt = 0;
	do {
		if (attempt > 0)
			break;
		got = player->controller->getVideoData(&tmp);
		attempt++;
	} while (!got);

	if (got)
		sceClibMemcpy_safe(videoInfo, &tmp, sizeof(tmp));
	return got;
}

bool sceAvPlayerGetVideoDataEx(SceAvPlayerHandle h, SceAvPlayerFrameInfoEx *videoInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (videoInfo == NULL || player == NULL || (int32_t)player->sourceAdded <= 0)
		return false;
	for (int32_t i = 0; i < 20; i++) {
		if (player->controller->getVideoDataEx(videoInfo) != 0)
			return true;
	}
	return false;
}

uint64_t sceAvPlayerCurrentTime(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || (int32_t)player->sourceAdded <= 0)
		return 0;
	return player->controller->getCurrentTime();
}

int32_t sceAvPlayerJumpToTime(SceAvPlayerHandle h, uint64_t argJumpTimeMsec)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->jumpToTime((int64_t)argJumpTimeMsec) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t sceAvPlayerSetTrickSpeed(SceAvPlayerHandle h, int32_t argTrickSpeed)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->setTrickSpeed(argTrickSpeed) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t avPlayerResetController(SceAvPlayerHandle h, int64_t offsetMs)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->jumpTimeOffset(offsetMs) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t avPlayerSourceOpA(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->sourceFilter->sourceOpA() >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t avPlayerSourceOpB(SceAvPlayerHandle h, void *arg)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (arg == NULL || player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->sourceFilter->sourceOpB(arg) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t avPlayerSourceOpC(SceAvPlayerHandle h, int32_t idx, void *arg)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (arg == NULL || player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->sourceFilter->sourceOpC(idx, arg) >= 0)
	       ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

} /* extern "C" */

#ifdef AVPLAYER_STATIC
__attribute__((noinline))
#endif
int32_t avMspaceInit(SceSize size, void *memblock)
{
	if (memblock == NULL)
		return -1;
	g_avCoreMspace = sceClibMspaceCreate(memblock, size);
	return (g_avCoreMspace != NULL) ? 0 : -1;
}

#ifdef AVPLAYER_STATIC
__attribute__((noinline))
#endif
void avMspaceDestroy()
{
	sceClibMspaceDestroy(g_avCoreMspace);
	g_avCoreMspace = NULL;
}

void *avMspaceAlloc(uint32_t alignment, SceSize size)
{
	(void)alignment;
	void *mem = sceClibMspaceMalloc(g_avCoreMspace, size);
	if (mem != NULL)
		sceClibMemset(mem, 0, size);
	return mem;
}

#ifndef AVPLAYER_STATIC
void *operator new(size_t size, void *placement)
{
	(void)size;
	return placement;
}

void operator delete(void *ptr) throw()
{
	if (ptr != NULL)
		sceClibMspaceFree(g_avCoreMspace, ptr);
}
#else
__attribute__((noinline)) void avMspaceDelete(void *ptr)
{
	if (ptr != NULL)
		sceClibMspaceFree(g_avCoreMspace, ptr);
}
#endif
