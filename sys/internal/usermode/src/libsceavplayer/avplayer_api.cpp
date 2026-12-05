#include "avplayer_internal.h"

SceClibMspace g_avCoreMspace = NULL;
uint8_t g_avMp4Preloaded = 0;

static SceUID g_avFileIoMutex = 0;
static SceKernelLwMutexWork g_avFileIoLwMutex;
static SceAvPlayerFileReplacement g_avUserFileOps;
static SceAvPlayerInstance *g_avActivePlayer = NULL;
static int32_t g_avGlobalDebugLevel = 0;

int32_t avMspaceInit(SceSize size, void *memblock)
{
	if (memblock == NULL)
		return -1;
	g_avCoreMspace = sceClibMspaceCreate(memblock, size);
	return (g_avCoreMspace != NULL) ? 0 : -1;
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

void *avMspaceAlloc(uint32_t alignment, SceSize size)
{
	(void)alignment;
	if (g_avCoreMspace == NULL || size == 0)
		return NULL;
	SceSize alignedSize = (size + 3u) & ~3u;
	void *mem = sceClibMspaceMalloc(g_avCoreMspace, alignedSize);
	if (mem != NULL)
		sceClibMemset(mem, 0, alignedSize);
	return mem;
}

void avMspaceFree(void *ptr)
{
	if (g_avCoreMspace != NULL && ptr != NULL)
		sceClibMspaceFree(g_avCoreMspace, ptr);
}

void *operator new(size_t size)
{
	return avMspaceAlloc(8, (SceSize)size);
}

void *operator new(size_t size, void *placement)
{
	(void)size;
	return placement;
}

void operator delete(void *ptr) throw()
{
	avMspaceFree(ptr);
}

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

static void avAutoPlayEventCallback(void *userPtr, int32_t eventId, int32_t sourceId, void *eventData)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)userPtr;
	if (player == NULL)
		return;

	if (eventId != SCE_AVPLAYER_STATE_READY || !player->autoStart) {
		if (player->userEventCb.eventCallback != NULL)
			player->userEventCb.eventCallback(player->userEventCb.objectPointer, eventId, sourceId, eventData);
		return;
	}

	int32_t count = player->controller->getStreamCount();
	avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 126,
	           " Received Event SCE_AVPLAYER_STATE_READY ");
	if (count == 0) {
		player->controller->stop();
		avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 129,
		           "Number of streams available are ZERO ");
		return;
	}
	if (count < 0)
		return;

	int32_t selectedVideo = -1;
	int32_t selectedAudio = -1;
	int32_t selectedText = -1;

	for (int32_t i = 0; i < count; i++) {
		SceAvPlayerStreamInfo info;
		if (player->controller->getStreamInfo((uint32_t)i, &info) < 0) {
			player->controller->stop();
			avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 140,
			           "sceAvPlayerGetStreamInfo returned error 0x%x ", SCE_AVPLAYER_ERR_OPERATION_FAILED);
			return;
		}
		if (info.type == SCE_AVPLAYER_VIDEO) {
			avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 146,
			           "Video on Stream %d - Width %d Height %d Aspect Ratio %f, Langauge %s ",
			           i, info.details.video.width, info.details.video.height,
			           (double)info.details.video.aspectRatio, info.details.video.languageCode);
			if (selectedVideo < 0)
				selectedVideo = i;
			if (player->defaultLanguage != NULL &&
			    sceClibMemcmp(info.details.video.languageCode, player->defaultLanguage, 3) == 0) {
				selectedVideo = i;
				avLogInfo(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 152,
				          " Default language %s for Video track (%d) ",
				          info.details.video.languageCode, i);
			}
		} else if (info.type == SCE_AVPLAYER_AUDIO) {
			avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 157,
			           "Audio on Stream %d - Channels %d, Sampling Rate %d, Language %s ",
			           i, info.details.audio.channelCount, info.details.audio.sampleRate,
			           info.details.audio.languageCode);
			if (selectedAudio < 0)
				selectedAudio = i;
			if (player->defaultLanguage != NULL &&
			    sceClibMemcmp(info.details.audio.languageCode, player->defaultLanguage, 3) == 0) {
				selectedAudio = i;
				avLogInfo(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 163,
				          " Default language %s for Audio track (%d) ",
				          info.details.audio.languageCode, i);
			}
		} else if (info.type == SCE_AVPLAYER_TIMEDTEXT) {
			avLogDebug(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 167,
			           "Timed Text on Stream %d - Language %s ",
			           i, info.details.subs.languageCode);
			if (selectedText < 0)
				selectedText = i;
			if (player->defaultLanguage != NULL &&
			    sceClibMemcmp(info.details.subs.languageCode, player->defaultLanguage, 3) == 0) {
				selectedText = i;
				avLogInfo(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 173,
				          " Default language %s for TimedText track (%d) ",
				          info.details.subs.languageCode, i);
			}
		}
	}

	for (int32_t i = 0; i < count; i++) {
		if (selectedVideo >= 0 && i == selectedVideo) {
			int32_t err = sceAvPlayerEnableStream((SceAvPlayerHandle)player, (uint32_t)selectedVideo);
			if (err != 0) {
				player->controller->stop();
				avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 184,
				           "Cannot enable Video stream(id: %d), 0x%x ", selectedVideo, err);
				return;
			}
		}
		if (selectedAudio >= 0 && i == selectedAudio) {
			int32_t err = sceAvPlayerEnableStream((SceAvPlayerHandle)player, (uint32_t)selectedAudio);
			if (err != 0) {
				player->controller->stop();
				avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 193,
				           "Cannot enable Audio stream (id: %d), 0x%x ", selectedAudio, err);
				return;
			}
		}
		if (selectedText >= 0 && i == selectedText) {
			int32_t err = sceAvPlayerEnableStream((SceAvPlayerHandle)player, (uint32_t)selectedText);
			if (err != 0) {
				player->controller->stop();
				avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 201,
				           "Cannot enable TimedText stream (id: %d), 0x%x ", selectedText, err);
				return;
			}
		}
	}

	if (selectedVideo < 0 && selectedAudio < 0) {
		player->controller->stop();
		avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 215,
		           "Failed to start playback");
		return;
	}
	if (player->controller->start() < 0) {
		player->controller->stop();
		avLogError(g_avGlobalDebugLevel, "SceAvPlayerAutoPlayEventCallback", 210,
		           "Failed to start playback");
	}
}

static void *avDefaultAllocate(void *argP, uint32_t alignment, uint32_t size)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)argP;
	if (player != NULL && player->userMemAlloc.allocate != NULL)
		return player->userMemAlloc.allocate(player->userMemAlloc.objectPointer, alignment, size);
	return NULL;
}

static void avDefaultDeallocate(void *argP, void *mem)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)argP;
	if (player != NULL && player->userMemAlloc.deallocate != NULL)
		player->userMemAlloc.deallocate(player->userMemAlloc.objectPointer, mem);
}

static void *avDefaultAllocateTexture(void *argP, uint32_t alignment, uint32_t size)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)argP;
	if (player != NULL && player->userMemAlloc.allocateTexture != NULL)
		return player->userMemAlloc.allocateTexture(player->userMemAlloc.objectPointer, alignment, size);
	return NULL;
}

static void avDefaultDeallocateTexture(void *argP, void *mem)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)argP;
	if (player != NULL && player->userMemAlloc.deallocateTexture != NULL)
		player->userMemAlloc.deallocateTexture(player->userMemAlloc.objectPointer, mem);
}

extern "C" {

int32_t module_start(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	g_avFileIoMutex = sceKernelCreateMutex("FileIOLock", 0x2000u, 0, NULL);
	return 0;
}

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

	SceKernelLwMutexOptParam lwOpt;
	sceClibMemset(&lwOpt, 0, sizeof(lwOpt));
	lwOpt.size = sizeof(lwOpt);
	sceKernelCreateLwMutex(&g_avFileIoLwMutex, "FileIOLock", 0, 0, &lwOpt);
	sceClibMemset(&g_avUserFileOps, 0, sizeof(g_avUserFileOps));

	const SceSize coreHeapSize = 0x180000u;
	avLogDebug(pInit->debugLevel, "sceAvPlayerInit", 279,
	           " MVP core shared heap size: %d ", (int32_t)coreHeapSize);
	void *coreHeap = pInit->memoryReplacement.allocate(pInit->memoryReplacement.objectPointer, 32, coreHeapSize);
	if (coreHeap == NULL)
		return NULL;

	sceClibMemset(coreHeap, 0, coreHeapSize);
	if (avMspaceInit(coreHeapSize, coreHeap) < 0) {
		pInit->memoryReplacement.deallocate(pInit->memoryReplacement.objectPointer, coreHeap);
		return NULL;
	}

	SceAvPlayerInstance *player = (SceAvPlayerInstance *)avMspaceAlloc(8, sizeof(SceAvPlayerInstance));
	if (player == NULL) {
		sceClibMspaceDestroy(g_avCoreMspace);
		g_avCoreMspace = NULL;
		pInit->memoryReplacement.deallocate(pInit->memoryReplacement.objectPointer, coreHeap);
		return NULL;
	}

	player->sourceFilter = NULL;
	player->decoderList.init();
	player->demuxHeapMem = NULL;
	player->coreHeapMem = coreHeap;
	player->userMemAlloc = pInit->memoryReplacement;
	player->userFileOps = pInit->fileReplacement;
	player->userEventCb = pInit->eventReplacement;
	player->debugLevel = pInit->debugLevel;
	player->basePriority = pInit->basePriority;
	player->numOutputVideoFrameBuffers = pInit->numOutputVideoFrameBuffers;
	player->autoStart = pInit->autoStart;
	player->defaultLanguage = pInit->defaultLanguage;
	player->apiMutex = sceKernelCreateMutex("SceAvPlayerMutex", 0x2000u, 0, NULL);
	player->sourceAdded = 0;
	player->sourceCount = 0;
	player->activeFlag = 1;

	SceAvPlayerInitData controllerInit;
	sceClibMemcpy_safe(&controllerInit, pInit, sizeof(controllerInit));
	controllerInit.memoryReplacement.objectPointer = player;
	controllerInit.memoryReplacement.allocate = avDefaultAllocate;
	controllerInit.memoryReplacement.deallocate = avDefaultDeallocate;
	controllerInit.memoryReplacement.allocateTexture = avDefaultAllocateTexture;
	controllerInit.memoryReplacement.deallocateTexture = avDefaultDeallocateTexture;
	if (pInit->fileReplacement.open != NULL && pInit->fileReplacement.close != NULL &&
	    pInit->fileReplacement.readOffset != NULL && pInit->fileReplacement.size != NULL) {
		g_avUserFileOps = pInit->fileReplacement;
		controllerInit.fileReplacement.open = avLockedFileOpen;
		controllerInit.fileReplacement.close = avLockedFileClose;
		controllerInit.fileReplacement.readOffset = avLockedFileReadOffset;
		controllerInit.fileReplacement.size = avLockedFileSize;
	}
	controllerInit.eventReplacement.objectPointer = player;
	controllerInit.eventReplacement.eventCallback = avAutoPlayEventCallback;

	AvController *controller = (AvController *)avMspaceAlloc(8, sizeof(AvController));
	if (controller == NULL ||
	    controller->init(&controllerInit, player) < 0 ||
	    controller->supplyReplacements(&controllerInit.memoryReplacement, &controllerInit.eventReplacement,
	                                   pInit->debugLevel, pInit->basePriority, pInit->numOutputVideoFrameBuffers,
	                                   (uint8_t)pInit->autoStart, pInit->defaultLanguage) < 0) {
		if (controller != NULL)
			avMspaceFree(controller);
		if (player->apiMutex >= 0)
			sceKernelDeleteMutex(player->apiMutex);
		avMspaceFree(player);
		sceClibMspaceDestroy(g_avCoreMspace);
		g_avCoreMspace = NULL;
		pInit->memoryReplacement.deallocate(pInit->memoryReplacement.objectPointer, coreHeap);
		return NULL;
	}

	player->controller = controller;
	g_avActivePlayer = player;
	g_avGlobalDebugLevel = pInit->debugLevel;
	return (SceAvPlayerHandle)player;
}

int32_t sceAvPlayerPostInit(SceAvPlayerHandle h, SceAvPlayerPostInitData *pPostInit)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL || pPostInit == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->setDemuxVideoBufferSize(pPostInit->demuxVideoBufferSize);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerClose(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	if (player->controller != NULL) {
		player->controller->finalize();
		avMspaceFree(player->controller);
		player->controller = NULL;
	}
	SceAvPlayerMemAllocator allocCopy = player->userMemAlloc;
	void *heapCopy = player->coreHeapMem;
	SceUID mutexId = player->apiMutex;
	player->activeFlag = 0;
	sceKernelUnlockMutex(mutexId, 1);
	sceKernelDeleteMutex(mutexId);

	avMspaceFree(player);
	if (g_avCoreMspace != NULL) {
		sceClibMspaceDestroy(g_avCoreMspace);
		g_avCoreMspace = NULL;
	}
	if (heapCopy != NULL && allocCopy.deallocate != NULL)
		allocCopy.deallocate(allocCopy.objectPointer, heapCopy);

	if (g_avActivePlayer == player)
		g_avActivePlayer = NULL;
	return SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerAddSource(SceAvPlayerHandle h, const char *argFilename)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL || argFilename == NULL)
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
		avLogDebug(player->debugLevel, "sceAvPlayerAddSource", 392,
		           " Demux shared heap size: %d ", (int32_t)heapSize);
		player->demuxHeapMem = player->userMemAlloc.allocate(player->userMemAlloc.objectPointer, 32, heapSize);
		if (!isMp4)
			return SCE_AVPLAYER_ERR_OPERATION_FAILED;

		AvMp4SourceFilter *srcFilter = new AvMp4SourceFilter();
		player->sourceFilter = srcFilter;
		if (srcFilter == NULL)
			return SCE_AVPLAYER_ERR_NO_MEMORY;

		srcFilter->fileOps = player->userFileOps;
		srcFilter->debugLevel = player->debugLevel;
		if (player->controller->setSourceFilter(srcFilter) < 0)
			return SCE_AVPLAYER_ERR_OPERATION_FAILED;
	}

	if (player->controller->addSource(argFilename) < 0)
		return SCE_AVPLAYER_ERR_OPERATION_FAILED;
	avAtomicStore32(&player->sourceAdded, 1);
	player->sourceCount++;
	return SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerStreamCount(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t count = player->controller->getStreamCount();
	sceKernelUnlockMutex(player->apiMutex, 1);
	return count;
}

int32_t sceAvPlayerGetStreamInfo(SceAvPlayerHandle h, uint32_t argStreamID, SceAvPlayerStreamInfo *argInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL || argInfo == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->getStreamInfo(argStreamID, argInfo);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerEnableStream(SceAvPlayerHandle h, uint32_t argStreamID)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	if (player->controller->isStreamEnabled(argStreamID) != 0)
		return SCE_AVPLAYER_ERR_OPERATION_FAILED;

	SceAvPlayerStreamInfo info;
	if (player->controller->getStreamInfo(argStreamID, &info) < 0)
		return SCE_AVPLAYER_ERR_OPERATION_FAILED;

	if ((int32_t)player->decoderList.count < player->controller->getStreamCount()) {
		if (info.type == SCE_AVPLAYER_VIDEO) {
			AvAvcDecoder *dec = new AvAvcDecoder();
			if (dec == NULL)
				return SCE_AVPLAYER_ERR_NO_MEMORY;
			AvDecoder *baseDec = dec;
			player->decoderList.pushBack(baseDec);
			player->controller->registerVideoDecoder(dec);
			dec->memAlloc = &player->userMemAlloc;
			dec->debugLevel = player->debugLevel;
		} else if (info.type == SCE_AVPLAYER_AUDIO) {
			AvAacDecoder *audioDec = NULL;
			if (player->controller->hasDecoderForType(SCE_AVPLAYER_AUDIO) != 0)
				audioDec = static_cast<AvAacDecoder *>(player->controller->findDecoderForType(SCE_AVPLAYER_AUDIO));
			if (audioDec == NULL) {
				audioDec = new AvAacDecoder();
				if (audioDec == NULL)
					return SCE_AVPLAYER_ERR_NO_MEMORY;
				AvDecoder *baseDec = audioDec;
				player->decoderList.pushBack(baseDec);
				player->controller->registerAudioDecoder(audioDec);
			}
			audioDec->memAlloc = &player->userMemAlloc;
			audioDec->debugLevel = player->debugLevel;
		}
	}

	int32_t ret = player->controller->enableStream(argStreamID);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerDisableStream(SceAvPlayerHandle h, uint32_t argStreamID)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->disableStream(argStreamID);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerStart(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->start();
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerStop(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->stop();
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerPause(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->pause();
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerResume(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->resume();
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerSetLooping(SceAvPlayerHandle h, bool loopFlag)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	player->controller->setLooping(loopFlag ? 1u : 0u);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return SCE_AVPLAYER_NO_ERR;
}

bool sceAvPlayerIsActive(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return false;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t active = player->controller->isActive();
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (active != 0);
}

bool sceAvPlayerGetAudioData(SceAvPlayerHandle h, SceAvPlayerFrameInfo *audioInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL || audioInfo == NULL)
		return false;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t got = player->controller->getAudioData(audioInfo);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (got != 0);
}

bool sceAvPlayerGetVideoData(SceAvPlayerHandle h, SceAvPlayerFrameInfo *videoInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL || videoInfo == NULL)
		return false;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t got = player->controller->getVideoData(videoInfo);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (got != 0);
}

bool sceAvPlayerGetVideoDataEx(SceAvPlayerHandle h, SceAvPlayerFrameInfoEx *videoInfo)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL || videoInfo == NULL)
		return false;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t got = player->controller->getVideoDataEx(videoInfo);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (got != 0);
}

uint64_t sceAvPlayerCurrentTime(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return 0;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	uint64_t nowMs = player->controller->getCurrentTime();
	sceKernelUnlockMutex(player->apiMutex, 1);
	return nowMs;
}

int32_t sceAvPlayerJumpToTime(SceAvPlayerHandle h, uint64_t argJumpTimeMsec)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->jumpToTime((int64_t)argJumpTimeMsec);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t sceAvPlayerSetTrickSpeed(SceAvPlayerHandle h, int32_t argTrickSpeed)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL || player->controller == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;

	sceKernelLockMutex(player->apiMutex, 1, NULL);
	int32_t ret = player->controller->setTrickSpeed(argTrickSpeed);
	sceKernelUnlockMutex(player->apiMutex, 1);
	return (ret < 0) ? SCE_AVPLAYER_ERR_OPERATION_FAILED : SCE_AVPLAYER_NO_ERR;
}

int32_t avPlayerResetController(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->isEof() >= 0) ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t avPlayerSourceOpA(SceAvPlayerHandle h)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->stop() >= 0) ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t avPlayerSourceOpB(SceAvPlayerHandle h, void *arg)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	if (arg == NULL || player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->start() >= 0) ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

int32_t avPlayerSourceOpC(SceAvPlayerHandle h, int32_t idx, void *arg)
{
	SceAvPlayerInstance *player = (SceAvPlayerInstance *)h;
	(void)idx;
	if (arg == NULL || player == NULL)
		return SCE_AVPLAYER_ERR_INVALID_PARAMS;
	return (player->controller->pause() >= 0) ? SCE_AVPLAYER_NO_ERR : SCE_AVPLAYER_ERR_OPERATION_FAILED;
}

} /* extern "C" */
