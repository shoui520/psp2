#include "avplayer_internal.h"

void avLogInfo(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...)
{
	(void)funcName;
	(void)line;
	if (level == SCE_AVPLAYER_DBG_INFO || level == SCE_AVPLAYER_DBG_ALL) {
		char buffer[256];
		va_list args;
		va_start(args, fmt);
		sceClibVsnprintf(buffer, sizeof(buffer), fmt, args);
		va_end(args);
		sceClibPrintf("%s\n", buffer);
	}
}

/* Base AvSourceFilter out-of-line virtual definitions (single vtable TU) */
AvSourceFilter::~AvSourceFilter()
{
}

int32_t AvSourceFilter::verifyURI(const char *uri, int32_t priority)
{
	(void)uri;
	(void)priority;
	return -1;
}

int32_t AvSourceFilter::init()
{
	return -1;
}

int32_t AvSourceFilter::shutdown()
{
	return -1;
}

int32_t AvSourceFilter::getStreamInfo(uint32_t trackIndex, AvStreamDescriptor *outDesc)
{
	(void)trackIndex;
	(void)outDesc;
	return -1;
}

int32_t AvSourceFilter::enableStream(uint32_t trackIndex)
{
	(void)trackIndex;
	return -1;
}

int32_t AvSourceFilter::disableStream(uint32_t trackIndex)
{
	(void)trackIndex;
	return -1;
}

int32_t AvSourceFilter::resetCursors()
{
	return -1;
}

int32_t AvSourceFilter::getNextAuInfo(AvAccessUnit *outAu)
{
	(void)outAu;
	return -1;
}

int32_t AvSourceFilter::copySampleData(void *dst)
{
	(void)dst;
	return -1;
}

int32_t AvSourceFilter::discardSample()
{
	return -1;
}

int32_t AvSourceFilter::seekToTime(int64_t targetTicks90k)
{
	(void)targetTicks90k;
	return -1;
}

int64_t AvSourceFilter::convertTicksToSec(uint64_t ticks90k)
{
	(void)ticks90k;
	return -1;
}

int64_t AvSourceFilter::convertTime100usToTicks(uint64_t time100us)
{
	(void)time100us;
	return -1;
}

void AvSourceFilter::suspendStreaming()
{
}

void AvSourceFilter::resumeStreaming()
{
}

void AvSourceFilter::abortStreaming()
{
}

int32_t AvSourceFilter::sourceOpA()
{
	return -1;
}

int32_t AvSourceFilter::sourceOpB(void *arg)
{
	(void)arg;
	return -1;
}

int32_t AvSourceFilter::sourceOpC(int32_t idx, void *arg)
{
	(void)idx;
	(void)arg;
	return -1;
}

int32_t AvSourceFilter::getSourceType()
{
	return 0;
}

/* Global default file descriptor for sceIo fallback callbacks */
static SceUID g_avDefaultFileFd = 0;

static int avDefaultFileClose(void *argP)
{
	(void)argP;
	if (sceIoClose(g_avDefaultFileFd) < 0)
		return -1;
	return 0;
}

static int avDefaultFileOpen(void *argP, const char *filename)
{
	(void)argP;
	int32_t ret = 0;
	g_avDefaultFileFd = 0;
	g_avDefaultFileFd = sceIoOpen(filename, SCE_O_RDONLY, 0);
	if (g_avDefaultFileFd < 0)
		ret = -1;
	return ret;
}

static int avDefaultFileReadOffset(void *argP, uint8_t *buffer, uint64_t position, uint32_t length)
{
	(void)argP;
	int ret = sceIoPread(g_avDefaultFileFd, buffer, length, (SceOff)position);
	if (ret != (int)length && ret != 0)
		return -1;
	return ret;
}

static uint64_t avDefaultFileSize(void *argP)
{
	(void)argP;
	SceUID fd = g_avDefaultFileFd;
	if (sceIoLseek(fd, 0, SCE_SEEK_SET) < 0)
		return 0;
	SceOff size = sceIoLseek(fd, 0, SCE_SEEK_END);
	if (size < 0)
		return 0;
	if (sceIoLseek(fd, 0, SCE_SEEK_SET) < 0)
		return 0;
	return (uint64_t)size;
}

/* AvMp4SourceFilter implementation */
AvMp4SourceFilter::AvMp4SourceFilter()
{
	memAllocPtr = NULL;
	debugLevel = SCE_AVPLAYER_DBG_WARNINGS;
	demuxHeapMem = NULL;
	demuxHeapSize = 0;
	playbackMode = AV_PLAYMODE_NORMAL;
	fileOpsPtr = NULL;
	state = 0;
	mp4Demux = NULL;
	streamCount = 0;
	duration100us = 0;
	sourceType = 0;
	sceClibMemset(&currentSample, 0, sizeof(currentSample));
}

AvMp4SourceFilter::~AvMp4SourceFilter()
{
}

int32_t AvMp4SourceFilter::verifyURI(const char *uri, int32_t priority)
{
	if (uri == NULL)
		return -1;

	const char *ext = sceClibStrrchr(uri, '.');
	int32_t extType;
	if (ext != NULL) {
		if (sceClibStrncasecmp(ext, ".mp4", 4) == 0 ||
		    sceClibStrncasecmp(ext, ".m4v", 4) == 0 ||
		    sceClibStrncasecmp(ext, ".m3d", 4) == 0 ||
		    sceClibStrncasecmp(ext, ".m4a", 4) == 0 ||
		    sceClibStrncasecmp(ext, ".mov", 4) == 0) {
			extType = 1;
		} else if (sceClibStrncasecmp(ext, ".m3d", 4) == 0) {
			extType = 1;
		} else {
			extType = 0;
		}
	} else {
		extType = 0;
	}

	switch (extType) {
	case 1:
		sourceType = 1;
		break;
	case 2:
		sourceType = 2;
		break;
	case 3:
		sourceType = 3;
		break;
	case 4:
		sourceType = 4;
		break;
	case 5:
		sourceType = 5;
		break;
	case 6:
		sourceType = 6;
		break;
	case 8:
		sourceType = 8;
		break;
	case 9:
		sourceType = 9;
		break;
	default:
		sourceType = 0;
		break;
	}

	fileOpsCopy = (SceAvPlayerFileReplacement *)avMspaceAlloc(4, sizeof(SceAvPlayerFileReplacement));
	if (fileOpsCopy == NULL)
		return -1;

	fileOpsCopy->objectPointer = fileOpsPtr->objectPointer;
	fileOpsCopy->close = (fileOpsPtr->close != NULL) ? fileOpsPtr->close : avDefaultFileClose;
	fileOpsCopy->open = (fileOpsPtr->open != NULL) ? fileOpsPtr->open : avDefaultFileOpen;
	fileOpsCopy->readOffset = (fileOpsPtr->readOffset != NULL) ? fileOpsPtr->readOffset : avDefaultFileReadOffset;
	fileOpsCopy->size = (fileOpsPtr->size != NULL) ? fileOpsPtr->size : avDefaultFileSize;

	memAllocCopy = (AvMp4MemReplacement *)avMspaceAlloc(4, sizeof(AvMp4MemReplacement));
	if (memAllocCopy == NULL) {
		avLogError(debugLevel, "VerifyURI", 90, " Cannot allocate memory for memory replacement %d ", 12);
		return -1;
	}

	memAllocCopy->allocate = memAllocPtr->allocate;
	memAllocCopy->deallocate = memAllocPtr->deallocate;
	memAllocCopy->objectPointer = memAllocPtr->objectPointer;

	int32_t mp4DbgLevel;
	switch (debugLevel) {
	case 1:
		mp4DbgLevel = 3;
		break;
	case 2:
		mp4DbgLevel = 2;
		break;
	case 3:
		mp4DbgLevel = 4;
		break;
	default:
		mp4DbgLevel = 0;
		break;
	}

	state = 1;
	mp4Demux = SceMp4_05474AF0(uri, fileOpsCopy, memAllocCopy, demuxHeapMem, demuxHeapSize, priority + 10, mp4DbgLevel);
	if (mp4Demux == NULL) {
		avLogError(debugLevel, "VerifyURI", 183, " Failed to Open File (%s) ", uri);
		state = 7;
		return -1;
	}
	return 0;
}

int32_t AvMp4SourceFilter::init()
{
	if (state != 1) {
		avLogWarn(debugLevel, "Init", 194, "Invalid state for Starting File streaming: %d ", state);
		return -1;
	}
	if (SceMp4_30E49E4D(mp4Demux, &streamCount, &duration100us) < 0) {
		avLogError(debugLevel, "Init", 199, " Failed to start File ");
		state = 7;
		return -1;
	}
	state = 2;
	avLogDebug(debugLevel, "Init", 205, " Streams count: %d ", streamCount);
	return streamCount;
}

int32_t AvMp4SourceFilter::shutdown()
{
	if (mp4Demux == NULL)
		return -1;
	state = 4;
	if (SceMp4_920623C8(mp4Demux) < 0)
		avLogError(debugLevel, "Shutdown", 216, "Failed to Close file");
	SceMp4_7B4832FE(mp4Demux, &currentSample);
	avMspaceFree(fileOpsCopy);
	avMspaceFree(memAllocCopy);
	fileOpsCopy = NULL;
	memAllocCopy = NULL;
	state = 5;
	mp4Demux = NULL;
	return 0;
}

struct AvMp4RawStreamDesc {
	int32_t streamType;
	uint32_t codecType;
	uint32_t widthOrSampleRate;
	uint32_t heightOrBitsPerSample;
	uint32_t profileOrBitrateMax;
	uint32_t levelOrBitrateAvg;
	uint32_t refFramesOrBufferSize;
	uint32_t maxReorderOrChannels;
	uint32_t maxBufferSize;
	uint32_t reservedWord;
	int64_t frameDuration;
	int64_t aspectRatioScaled;
	uint8_t languageCode[4];
	uint8_t extraConfig[260];
};

int32_t AvMp4SourceFilter::getStreamInfo(uint32_t trackIndex, AvStreamDescriptor *outDesc)
{
	AvMp4RawStreamDesc raw;
	sceClibMemset(&raw, 0, sizeof(raw));
	int32_t ret = SceMp4_D5B26179(mp4Demux, trackIndex, &raw);
	switch (raw.streamType) {
	case 0:
		if (raw.codecType != 1) {
			outDesc->trackId = 4;
			avLogDebug(debugLevel, "GetStreamInfo", 327, "GetStreamInfo: Unsupported Codec type ");
			return -1;
		}
		outDesc->streamType = 0;
		outDesc->trackId = 0;
		outDesc->width = raw.widthOrSampleRate;
		outDesc->height = raw.heightOrBitsPerSample;
		outDesc->aspectRatioScaled = raw.aspectRatioScaled;
		outDesc->avcProfile = (uint16_t)raw.profileOrBitrateMax;
		outDesc->frameRateNum = (uint16_t)raw.levelOrBitrateAvg;
		outDesc->maxRefFrames = (uint8_t)raw.refFramesOrBufferSize;
		outDesc->maxDecFrames = (uint8_t)raw.maxReorderOrChannels;
		outDesc->bitRate = raw.maxBufferSize;
		break;
	case 1:
		switch (raw.codecType) {
		case 2:
		case 4:
			outDesc->trackId = 2;
			outDesc->streamType = 1;
			outDesc->channelCount = (uint16_t)raw.maxReorderOrChannels;
			outDesc->sampleRate = raw.widthOrSampleRate;
			break;
		default:
			outDesc->trackId = 4;
			avLogError(debugLevel, "GetStreamInfo", 351, "GetStreamInfo: Unsupported Codec type ");
			return -1;
		}
		break;
	case 2:
		outDesc->streamType = 2;
		outDesc->trackId = 4;
		outDesc->fontSize = (uint8_t)raw.heightOrBitsPerSample;
		break;
	default:
		return -1;
	}

	outDesc->languageCode[0] = raw.languageCode[0];
	outDesc->languageCode[1] = raw.languageCode[1];
	outDesc->languageCode[2] = raw.languageCode[2];
	outDesc->languageCode[3] = raw.languageCode[3];
	outDesc->duration = (uint64_t)duration100us;
	outDesc->startTime = 0;
	return ret;
}

int32_t AvMp4SourceFilter::enableStream(uint32_t trackIndex)
{
	if (state != 2)
		return -1;
	return SceMp4_609E57AD(mp4Demux, trackIndex, 1);
}

int32_t AvMp4SourceFilter::disableStream(uint32_t trackIndex)
{
	if (state != 2)
		return -1;
	return SceMp4_609E57AD(mp4Demux, trackIndex, 0);
}

int32_t AvMp4SourceFilter::resetCursors()
{
	if (state != 2)
		return -1;
	return SceMp4_40351E1A(mp4Demux);
}

int32_t AvMp4SourceFilter::getNextAuInfo(AvAccessUnit *outAu)
{
	if (outAu == NULL)
		return -1;
	if (state != 2)
		return -1;

	int32_t ret;
	if (playbackMode == AV_PLAYMODE_FF) {
		ret = SceMp4_32A15788(mp4Demux, &currentSample);
	} else if (playbackMode == AV_PLAYMODE_RW) {
		ret = SceMp4_40C64DC0(mp4Demux, &currentSample);
	} else {
		ret = SceMp4_20A01112(mp4Demux, &currentSample);
	}

	if (ret < 0) {
		avLogError(debugLevel, "GetNextAUInfo", 451, "Error in GetNextAU");
		return -1;
	}

	int32_t isKey = currentSample.isKeyFrame;
	int32_t trkIdx = currentSample.trackIndex;
	outAu->dts = (uint64_t)currentSample.dts;
	int32_t sz = currentSample.size;
	outAu->pts = (uint64_t)currentSample.pts;
	outAu->size = (uint32_t)sz;
	outAu->trackIndex = (uint8_t)trkIdx;
	outAu->isSyncSample = (isKey != 0) ? 1 : 0;
	outAu->isVideo = currentSample.isVideo;
	return ret;
}

int32_t AvMp4SourceFilter::copySampleData(void *dst)
{
	return SceMp4_D092A066(mp4Demux, dst);
}

int32_t AvMp4SourceFilter::discardSample()
{
	return 0;
}

int32_t AvMp4SourceFilter::seekToTime(int64_t targetTicks90k)
{
	if (state != 2)
		return -1;
	return SceMp4_96676BA0(mp4Demux, targetTicks90k);
}

int64_t AvMp4SourceFilter::convertTicksToSec(uint64_t ticks90k)
{
	return (int64_t)SceMp4_A7C09746(ticks90k);
}

int64_t AvMp4SourceFilter::convertTime100usToTicks(uint64_t time100us)
{
	return (int64_t)SceMp4_6B69F900(time100us);
}

int32_t AvMp4SourceFilter::sourceOpA()
{
	return SceMp4_94E1305D(mp4Demux);
}

int32_t AvMp4SourceFilter::sourceOpB(void *arg)
{
	return SceMp4_EFE299C9(mp4Demux, arg);
}

int32_t AvMp4SourceFilter::sourceOpC(int32_t idx, void *arg)
{
	return SceMp4_A870587F(mp4Demux, idx, arg);
}

void AvMp4SourceFilter::suspendStreaming()
{
	SceMp4_D2871F1C(mp4Demux);
}

void AvMp4SourceFilter::resumeStreaming()
{
	if (state == 2)
		SceMp4_CB91CEBC(mp4Demux);
}

void AvMp4SourceFilter::abortStreaming()
{
	if (state == 2)
		SceMp4_C05DFF01(mp4Demux);
}

int32_t AvMp4SourceFilter::getSourceType()
{
	return sourceType;
}
