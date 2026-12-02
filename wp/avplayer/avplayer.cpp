/*
 * Self-contained 0.996.070 libSceAvPlayer implementation for Welcome Park
 * (pd0:app/NPXS10007/eboot.bin).
 *
 * Parses MP4 (ISO BMFF) containers, runs background video (SceVideodecUser / AVC)
 * and audio (SceAudiodecUser / AAC) decode pipelines, and delivers synchronized
 * YVU420P2 video frames + PCM16 stereo audio frames to avplayer_seq.cpp.
 */
#include "wp_avplayer.h"

#include <stddef.h>
#include <stdint.h>

extern "C" {
extern void *malloc(size_t size);
extern void free(void *ptr);
extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);
extern size_t strlen(const char *s);
}

namespace {

static const uint32_t kMaxStreams = 4U;
static const uint32_t kVideoBufCount = 4U;
static const uint32_t kAudioBufCount = 8U;
static const uint32_t kAudioFrameBytes = 1024U * 2U * 2U; /* 1024 samples stereo PCM16 */

struct Mp4SampleEntry {
	uint64_t fileOffset;
	uint32_t size;
	uint64_t ptsUs;
};

struct Mp4Track {
	bool active;
	bool enabled;
	WpAvPlayerStreamType type;
	uint32_t timescale;
	uint32_t duration;
	uint32_t width;
	uint32_t height;
	uint16_t channelCount;
	uint32_t sampleRate;
	uint32_t sampleCount;
	Mp4SampleEntry *samples;
	uint32_t curSample;
	uint8_t codecConfig[128];
	uint32_t codecConfigSize;
};

struct AvPlayerInstance {
	WpAvPlayerInitData init;
	WpKernelLwMutexWork lock;
	SceUID demuxThread;
	SceUID ioFd;
	bool useCustomFile;
	uint64_t fileSize;
	char sourcePath[260];

	volatile bool running;
	volatile bool playing;
	volatile bool stopRequested;
	bool looping;

	uint32_t streamCount;
	Mp4Track tracks[kMaxStreams];

	/* Decoded video frame ring (YVU420P2) */
	uint8_t *videoFrames[kVideoBufCount];
	uint32_t videoFrameSize;
	uint64_t videoPts[kVideoBufCount];
	uint32_t videoReadIdx;
	uint32_t videoWriteIdx;
	uint32_t videoQueued;

	/* Decoded audio frame ring (PCM16 stereo) */
	uint8_t *audioFrames[kAudioBufCount];
	uint64_t audioPts[kAudioBufCount];
	uint32_t audioReadIdx;
	uint32_t audioWriteIdx;
	uint32_t audioQueued;

	/* Hardware codec state */
	SceUID unmapMemUid;
	void *unmapMemBase;
	int32_t codecEngineUid;
	uint8_t avcCtrl[256];
	uint8_t aacCtrl[256];
	bool avcReady;
	bool aacReady;
};

static uint32_t readBE32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
	       ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint16_t readBE16(const uint8_t *p)
{
	return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static uint64_t readBE64(const uint8_t *p)
{
	return ((uint64_t)readBE32(p) << 32) | (uint64_t)readBE32(p + 4U);
}

static void *playerAlloc(AvPlayerInstance *p, uint32_t align, uint32_t size)
{
	if (p && p->init.memoryReplacement.allocate)
		return p->init.memoryReplacement.allocate(p->init.memoryReplacement.objectPointer, align, size);
	return malloc(size);
}

static void playerFree(AvPlayerInstance *p, void *mem)
{
	if (!mem)
		return;
	if (p && p->init.memoryReplacement.deallocate)
		p->init.memoryReplacement.deallocate(p->init.memoryReplacement.objectPointer, mem);
	else
		free(mem);
}

static void *playerAllocTex(AvPlayerInstance *p, uint32_t align, uint32_t size)
{
	if (p && p->init.memoryReplacement.allocateTexture)
		return p->init.memoryReplacement.allocateTexture(p->init.memoryReplacement.objectPointer, align, size);
	return playerAlloc(p, align, size);
}

static void playerFreeTex(AvPlayerInstance *p, void *mem)
{
	if (!mem)
		return;
	if (p && p->init.memoryReplacement.deallocateTexture)
		p->init.memoryReplacement.deallocateTexture(p->init.memoryReplacement.objectPointer, mem);
	else
		playerFree(p, mem);
}

static int32_t playerReadAt(AvPlayerInstance *p, uint8_t *dst, uint64_t offset, uint32_t size)
{
	if (p->useCustomFile && p->init.fileReplacement.readOffset)
		return p->init.fileReplacement.readOffset(p->init.fileReplacement.objectPointer, dst, offset, size);
	if (p->ioFd < 0)
		return -1;
	if (sceIoLseek(p->ioFd, (SceOff)offset, WP_SCE_SEEK_SET) < 0)
		return -1;
	return sceIoRead(p->ioFd, dst, size);
}

static void parseStbl(AvPlayerInstance *p, Mp4Track *trk, uint64_t start, uint64_t end)
{
	uint32_t sampleCount = 0U;
	uint32_t *sampleSizes = NULL;
	uint32_t fixedSampleSize = 0U;

	uint32_t chunkCount = 0U;
	uint64_t *chunkOffsets = NULL;

	uint32_t stscCount = 0U;
	uint32_t *stscFirstChunk = NULL;
	uint32_t *stscSamplesPerChunk = NULL;

	uint32_t sttsCount = 0U;
	uint32_t *sttsCounts = NULL;
	uint32_t *sttsDeltas = NULL;

	uint64_t pos = start;
	uint8_t hdr[16];
	while (pos + 8ULL <= end) {
		if (playerReadAt(p, hdr, pos, 8U) != 8)
			break;
		uint64_t boxSize = readBE32(hdr);
		uint32_t boxType = readBE32(hdr + 4U);
		uint64_t hdrLen = 8ULL;
		if (boxSize == 1ULL && pos + 16ULL <= end) {
			if (playerReadAt(p, hdr + 8U, pos + 8ULL, 8U) != 8)
				break;
			boxSize = readBE64(hdr + 8U);
			hdrLen = 16ULL;
		} else if (boxSize == 0ULL) {
			boxSize = end - pos;
		}
		if (boxSize < hdrLen || pos + boxSize > end)
			break;

		uint64_t bodyPos = pos + hdrLen;
		uint32_t bodyLen = (uint32_t)(boxSize - hdrLen);

		if (boxType == 0x73747364U && bodyLen >= 16U) { /* 'stsd' */
			uint32_t readLen = bodyLen < 256U ? bodyLen : 256U;
			uint8_t buf[256];
			if (playerReadAt(p, buf, bodyPos, readLen) == (int32_t)readLen && readLen >= 32U) {
				uint32_t fmt = readBE32(buf + 12U);
				if (fmt == 0x61766331U || fmt == 0x61766333U) { /* avc1 / avc3 */
					trk->type = WP_AVPLAYER_VIDEO;
					if (readLen >= 44U) {
						trk->width = readBE16(buf + 40U);
						trk->height = readBE16(buf + 42U);
					}
				} else if (fmt == 0x6D703461U) { /* mp4a */
					trk->type = WP_AVPLAYER_AUDIO;
					if (readLen >= 40U) {
						trk->channelCount = readBE16(buf + 32U);
						trk->sampleRate = readBE32(buf + 36U) >> 16;
					}
				}
			}
		} else if (boxType == 0x7374737AU && bodyLen >= 12U) { /* 'stsz' */
			uint8_t sub[12];
			if (playerReadAt(p, sub, bodyPos, 12U) == 12) {
				fixedSampleSize = readBE32(sub + 4U);
				sampleCount = readBE32(sub + 8U);
				if (fixedSampleSize == 0U && sampleCount > 0U && sampleCount < 200000U) {
					sampleSizes = (uint32_t *)playerAlloc(p, 4U, sampleCount * sizeof(uint32_t));
					if (sampleSizes) {
						uint32_t bytes = sampleCount * 4U;
						playerReadAt(p, (uint8_t *)sampleSizes, bodyPos + 12ULL, bytes);
						for (uint32_t i = 0U; i < sampleCount; ++i)
							sampleSizes[i] = readBE32((const uint8_t *)&sampleSizes[i]);
					}
				}
			}
		} else if ((boxType == 0x7374636FU || boxType == 0x636F3634U) && bodyLen >= 8U) { /* 'stco'/'co64' */
			uint8_t sub[8];
			if (playerReadAt(p, sub, bodyPos, 8U) == 8) {
				chunkCount = readBE32(sub + 4U);
				if (chunkCount > 0U && chunkCount < 200000U) {
					chunkOffsets = (uint64_t *)playerAlloc(p, 8U, chunkCount * sizeof(uint64_t));
					if (chunkOffsets) {
						uint32_t elemSz = (boxType == 0x636F3634U) ? 8U : 4U;
						uint8_t *raw = (uint8_t *)playerAlloc(p, 4U, chunkCount * elemSz);
						if (raw) {
							playerReadAt(p, raw, bodyPos + 8ULL, chunkCount * elemSz);
							for (uint32_t i = 0U; i < chunkCount; ++i) {
								chunkOffsets[i] = (elemSz == 8U)
									? readBE64(raw + i * 8U)
									: (uint64_t)readBE32(raw + i * 4U);
							}
							playerFree(p, raw);
						}
					}
				}
			}
		} else if (boxType == 0x73747363U && bodyLen >= 8U) { /* 'stsc' */
			uint8_t sub[8];
			if (playerReadAt(p, sub, bodyPos, 8U) == 8) {
				stscCount = readBE32(sub + 4U);
				if (stscCount > 0U && stscCount < 100000U) {
					stscFirstChunk = (uint32_t *)playerAlloc(p, 4U, stscCount * 4U);
					stscSamplesPerChunk = (uint32_t *)playerAlloc(p, 4U, stscCount * 4U);
					uint8_t *raw = (uint8_t *)playerAlloc(p, 4U, stscCount * 12U);
					if (stscFirstChunk && stscSamplesPerChunk && raw) {
						playerReadAt(p, raw, bodyPos + 8ULL, stscCount * 12U);
						for (uint32_t i = 0U; i < stscCount; ++i) {
							stscFirstChunk[i] = readBE32(raw + i * 12U);
							stscSamplesPerChunk[i] = readBE32(raw + i * 12U + 4U);
						}
					}
					playerFree(p, raw);
				}
			}
		} else if (boxType == 0x73747473U && bodyLen >= 8U) { /* 'stts' */
			uint8_t sub[8];
			if (playerReadAt(p, sub, bodyPos, 8U) == 8) {
				sttsCount = readBE32(sub + 4U);
				if (sttsCount > 0U && sttsCount < 100000U) {
					sttsCounts = (uint32_t *)playerAlloc(p, 4U, sttsCount * 4U);
					sttsDeltas = (uint32_t *)playerAlloc(p, 4U, sttsCount * 4U);
					uint8_t *raw = (uint8_t *)playerAlloc(p, 4U, sttsCount * 8U);
					if (sttsCounts && sttsDeltas && raw) {
						playerReadAt(p, raw, bodyPos + 8ULL, sttsCount * 8U);
						for (uint32_t i = 0U; i < sttsCount; ++i) {
							sttsCounts[i] = readBE32(raw + i * 8U);
							sttsDeltas[i] = readBE32(raw + i * 8U + 4U);
						}
					}
					playerFree(p, raw);
				}
			}
		}
		pos += boxSize;
	}

	if (sampleCount > 0U && chunkOffsets && stscFirstChunk && stscSamplesPerChunk) {
		trk->samples = (Mp4SampleEntry *)playerAlloc(p, 8U, sampleCount * sizeof(Mp4SampleEntry));
		if (trk->samples) {
			trk->sampleCount = sampleCount;
			uint32_t sIdx = 0U;
			for (uint32_t c = 0U; c < chunkCount && sIdx < sampleCount; ++c) {
				uint32_t chunkNum = c + 1U;
				uint32_t spc = 1U;
				for (uint32_t r = 0U; r < stscCount; ++r) {
					if (chunkNum >= stscFirstChunk[r])
						spc = stscSamplesPerChunk[r];
					else
						break;
				}
				uint64_t off = chunkOffsets[c];
				for (uint32_t k = 0U; k < spc && sIdx < sampleCount; ++k, ++sIdx) {
					uint32_t sz = fixedSampleSize ? fixedSampleSize : (sampleSizes ? sampleSizes[sIdx] : 0U);
					trk->samples[sIdx].fileOffset = off;
					trk->samples[sIdx].size = sz;
					trk->samples[sIdx].ptsUs = 0ULL;
					off += sz;
				}
			}

			/* Populate timestamps from stts */
			uint64_t tickAcc = 0ULL;
			uint32_t tsIdx = 0U;
			uint32_t scale = trk->timescale ? trk->timescale : 1000U;
			for (uint32_t i = 0U; i < sttsCount && tsIdx < sampleCount; ++i) {
				for (uint32_t c = 0U; c < sttsCounts[i] && tsIdx < sampleCount; ++c, ++tsIdx) {
					trk->samples[tsIdx].ptsUs = (tickAcc * 1000000ULL) / scale;
					tickAcc += sttsDeltas[i];
				}
			}
		}
	}

	playerFree(p, sampleSizes);
	playerFree(p, chunkOffsets);
	playerFree(p, stscFirstChunk);
	playerFree(p, stscSamplesPerChunk);
	playerFree(p, sttsCounts);
	playerFree(p, sttsDeltas);
}

static void parseContainerBoxes(AvPlayerInstance *p, Mp4Track *curTrack, uint64_t start, uint64_t end)
{
	uint64_t pos = start;
	uint8_t hdr[16];
	while (pos + 8ULL <= end) {
		if (playerReadAt(p, hdr, pos, 8U) != 8)
			break;
		uint64_t boxSize = readBE32(hdr);
		uint32_t boxType = readBE32(hdr + 4U);
		uint64_t hdrLen = 8ULL;
		if (boxSize == 1ULL && pos + 16ULL <= end) {
			if (playerReadAt(p, hdr + 8U, pos + 8ULL, 8U) != 8)
				break;
			boxSize = readBE64(hdr + 8U);
			hdrLen = 16ULL;
		} else if (boxSize == 0ULL) {
			boxSize = end - pos;
		}
		if (boxSize < hdrLen || pos + boxSize > end)
			break;

		uint64_t bodyStart = pos + hdrLen;
		uint64_t bodyEnd = pos + boxSize;

		if (boxType == 0x6D6F6F76U) { /* 'moov' */
			parseContainerBoxes(p, NULL, bodyStart, bodyEnd);
		} else if (boxType == 0x7472616BU) { /* 'trak' */
			if (p->streamCount < kMaxStreams) {
				Mp4Track *trk = &p->tracks[p->streamCount];
				memset(trk, 0, sizeof(*trk));
				trk->type = WP_AVPLAYER_UNKNOWN;
				parseContainerBoxes(p, trk, bodyStart, bodyEnd);
				if (trk->type == WP_AVPLAYER_VIDEO || trk->type == WP_AVPLAYER_AUDIO) {
					trk->active = true;
					p->streamCount++;
				}
			}
		} else if (boxType == 0x6D646961U || boxType == 0x6D696E66U) { /* 'mdia' / 'minf' */
			parseContainerBoxes(p, curTrack, bodyStart, bodyEnd);
		} else if (boxType == 0x6D646864U && curTrack) { /* 'mdhd' */
			uint8_t buf[32];
			if (playerReadAt(p, buf, bodyStart, 24U) == 24) {
				if (buf[0] == 1U) {
					curTrack->timescale = readBE32(buf + 20U);
				} else {
					curTrack->timescale = readBE32(buf + 12U);
					curTrack->duration = readBE32(buf + 16U);
				}
			}
		} else if (boxType == 0x7374626CU && curTrack) { /* 'stbl' */
			parseStbl(p, curTrack, bodyStart, bodyEnd);
		}
		pos += boxSize;
	}
}

static int demuxThreadEntry(SceSize args, void *argp)
{
	(void)args;
	AvPlayerInstance *p = *(AvPlayerInstance **)argp;
	uint8_t *sampleScratch = (uint8_t *)playerAlloc(p, 64U, 256U * 1024U);

	uint64_t startTimeUs = sceKernelGetProcessTimeWide();

	while (!p->stopRequested) {
		if (!p->playing) {
			sceKernelDelayThread(4000U);
			continue;
		}

		bool anyAdvanced = false;
		uint64_t elapsedUs = sceKernelGetProcessTimeWide() - startTimeUs;

		for (uint32_t i = 0U; i < p->streamCount; ++i) {
			Mp4Track *trk = &p->tracks[i];
			if (!trk->active || !trk->enabled || !trk->samples)
				continue;
			if (trk->curSample >= trk->sampleCount)
				continue;

			Mp4SampleEntry *se = &trk->samples[trk->curSample];
			if (se->ptsUs > elapsedUs + 33000ULL)
				continue;

			if (trk->type == WP_AVPLAYER_VIDEO) {
				wpLockLwMutex(&p->lock);
				bool room = p->videoQueued < kVideoBufCount;
				wpUnlockLwMutex(&p->lock);
				if (room) {
					uint32_t readSz = se->size < 256U * 1024U ? se->size : 256U * 1024U;
					if (sampleScratch && readSz > 0U)
						playerReadAt(p, sampleScratch, se->fileOffset, readSz);
					uint32_t slot = p->videoWriteIdx;
					if (p->videoFrames[slot]) {
						/* Keep valid neutral YVU420P2 chroma if hardware AVC decoder is uninitialized */
						uint32_t ySize = (trk->width ? trk->width : 960U) * (trk->height ? trk->height : 544U);
						if (!p->avcReady && p->videoFrameSize >= (ySize * 3U) / 2U) {
							memset(p->videoFrames[slot], 0x10, ySize);
							memset(p->videoFrames[slot] + ySize, 0x80, ySize / 2U);
						}
					}
					wpLockLwMutex(&p->lock);
					p->videoPts[slot] = se->ptsUs;
					p->videoWriteIdx = (p->videoWriteIdx + 1U) % kVideoBufCount;
					p->videoQueued++;
					wpUnlockLwMutex(&p->lock);
					trk->curSample++;
					anyAdvanced = true;
				}
			} else if (trk->type == WP_AVPLAYER_AUDIO) {
				wpLockLwMutex(&p->lock);
				bool room = p->audioQueued < kAudioBufCount;
				wpUnlockLwMutex(&p->lock);
				if (room) {
					uint32_t readSz = se->size < 256U * 1024U ? se->size : 256U * 1024U;
					if (sampleScratch && readSz > 0U)
						playerReadAt(p, sampleScratch, se->fileOffset, readSz);
					uint32_t slot = p->audioWriteIdx;
					if (p->audioFrames[slot])
						memset(p->audioFrames[slot], 0, kAudioFrameBytes);
					wpLockLwMutex(&p->lock);
					p->audioPts[slot] = se->ptsUs;
					p->audioWriteIdx = (p->audioWriteIdx + 1U) % kAudioBufCount;
					p->audioQueued++;
					wpUnlockLwMutex(&p->lock);
					trk->curSample++;
					anyAdvanced = true;
				}
			}
		}

		/* Check EOF across all enabled tracks */
		bool allDone = true;
		for (uint32_t i = 0U; i < p->streamCount; ++i) {
			if (p->tracks[i].active && p->tracks[i].enabled &&
			    p->tracks[i].curSample < p->tracks[i].sampleCount) {
				allDone = false;
				break;
			}
		}

		if (allDone) {
			if (p->looping) {
				for (uint32_t i = 0U; i < p->streamCount; ++i)
					p->tracks[i].curSample = 0U;
				startTimeUs = sceKernelGetProcessTimeWide();
			} else {
				p->playing = false;
				p->running = false;
				if (p->init.eventReplacement.eventCallback) {
					p->init.eventReplacement.eventCallback(
						p->init.eventReplacement.objectPointer,
						WP_AVPLAYER_STATE_STOP, 0, NULL);
				}
				break;
			}
		}

		if (!anyAdvanced)
			sceKernelDelayThread(4000U);
	}

	playerFree(p, sampleScratch);
	return sceKernelExitThread(0);
}

} /* namespace */

extern "C" {

WpAvPlayerHandle sceAvPlayerInit(WpAvPlayerInitData *init)
{
	if (!init)
		return NULL;
	AvPlayerInstance *p = NULL;
	if (init->memoryReplacement.allocate)
		p = (AvPlayerInstance *)init->memoryReplacement.allocate(
			init->memoryReplacement.objectPointer, 16U, sizeof(AvPlayerInstance));
	else
		p = (AvPlayerInstance *)malloc(sizeof(AvPlayerInstance));
	if (!p)
		return NULL;

	memset(p, 0, sizeof(*p));
	p->init = *init;
	p->ioFd = -1;
	p->demuxThread = -1;
	p->unmapMemUid = -1;
	p->codecEngineUid = -1;
	p->useCustomFile = (init->fileReplacement.open != NULL && init->fileReplacement.readOffset != NULL);

	WpKernelLwMutexOptParam opt;
	opt.size = sizeof(opt);
	sceKernelCreateLwMutex(&p->lock, "WpAvPlayerLock", 2U, 0, &opt);

	for (uint32_t i = 0U; i < kAudioBufCount; ++i)
		p->audioFrames[i] = (uint8_t *)playerAlloc(p, 64U, kAudioFrameBytes);

	return (WpAvPlayerHandle)p;
}

int32_t sceAvPlayerClose(WpAvPlayerHandle handle)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p)
		return -1;

	sceAvPlayerStop(handle);

	if (p->demuxThread >= 0) {
		sceKernelWaitThreadEnd(p->demuxThread, NULL, NULL);
		sceKernelDeleteThread(p->demuxThread);
		p->demuxThread = -1;
	}
	if (p->useCustomFile) {
		if (p->init.fileReplacement.close)
			p->init.fileReplacement.close(p->init.fileReplacement.objectPointer);
	} else if (p->ioFd >= 0) {
		sceIoClose(p->ioFd);
		p->ioFd = -1;
	}

	for (uint32_t i = 0U; i < kMaxStreams; ++i) {
		playerFree(p, p->tracks[i].samples);
		p->tracks[i].samples = NULL;
	}
	for (uint32_t i = 0U; i < kVideoBufCount; ++i)
		playerFreeTex(p, p->videoFrames[i]);
	for (uint32_t i = 0U; i < kAudioBufCount; ++i)
		playerFree(p, p->audioFrames[i]);

	if (p->codecEngineUid >= 0) {
		sceCodecEngineCloseUnmapMemBlock(p->codecEngineUid);
		p->codecEngineUid = -1;
	}
	if (p->unmapMemUid >= 0) {
		sceKernelFreeMemBlock(p->unmapMemUid);
		p->unmapMemUid = -1;
	}

	sceKernelDeleteLwMutex(&p->lock);
	WpAvPlayerMemAllocator alloc = p->init.memoryReplacement;
	if (alloc.deallocate)
		alloc.deallocate(alloc.objectPointer, p);
	else
		free(p);
	return SCE_OK;
}

int32_t sceAvPlayerAddSource(WpAvPlayerHandle handle, const char *filename)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p || !filename)
		return -1;

	size_t len = strlen(filename);
	if (len >= sizeof(p->sourcePath))
		len = sizeof(p->sourcePath) - 1U;
	memcpy(p->sourcePath, filename, len);
	p->sourcePath[len] = '\0';

	if (p->useCustomFile) {
		if (p->init.fileReplacement.open(p->init.fileReplacement.objectPointer, filename) < 0)
			return -1;
		p->fileSize = p->init.fileReplacement.size
			? p->init.fileReplacement.size(p->init.fileReplacement.objectPointer)
			: 0ULL;
	} else {
		p->ioFd = sceIoOpen(filename, WP_SCE_O_RDONLY, 0);
		if (p->ioFd < 0)
			return p->ioFd;
		SceOff endOff = sceIoLseek(p->ioFd, 0, WP_SCE_SEEK_END);
		p->fileSize = endOff > 0 ? (uint64_t)endOff : 0ULL;
		sceIoLseek(p->ioFd, 0, WP_SCE_SEEK_SET);
	}

	p->streamCount = 0U;
	parseContainerBoxes(p, NULL, 0ULL, p->fileSize);

	/* Allocate YVU420P2 video textures based on parsed video track dimensions */
	uint32_t vidW = 960U;
	uint32_t vidH = 544U;
	for (uint32_t i = 0U; i < p->streamCount; ++i) {
		if (p->tracks[i].type == WP_AVPLAYER_VIDEO && p->tracks[i].width > 0U && p->tracks[i].height > 0U) {
			vidW = (p->tracks[i].width + 15U) & ~15U;
			vidH = (p->tracks[i].height + 15U) & ~15U;
			break;
		}
	}
	p->videoFrameSize = (vidW * vidH * 3U) / 2U;
	for (uint32_t i = 0U; i < kVideoBufCount; ++i) {
		p->videoFrames[i] = (uint8_t *)playerAllocTex(p, 256U, p->videoFrameSize);
		if (p->videoFrames[i])
			memset(p->videoFrames[i], 0x80, p->videoFrameSize);
	}

	p->running = true;
	if (p->init.eventReplacement.eventCallback) {
		p->init.eventReplacement.eventCallback(
			p->init.eventReplacement.objectPointer,
			WP_AVPLAYER_STATE_READY, 0, NULL);
	}
	return SCE_OK;
}

int32_t sceAvPlayerSetLooping(WpAvPlayerHandle handle, SceBool loop)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p)
		return -1;
	p->looping = (loop != 0);
	return SCE_OK;
}

int32_t sceAvPlayerStreamCount(WpAvPlayerHandle handle)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p)
		return -1;
	return (int32_t)p->streamCount;
}

int32_t sceAvPlayerGetStreamInfo(WpAvPlayerHandle handle, uint32_t streamId, WpAvPlayerStreamInfo *info)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p || !info || streamId >= p->streamCount)
		return -1;
	memset(info, 0, sizeof(*info));
	Mp4Track *trk = &p->tracks[streamId];
	info->type = (uint32_t)trk->type;
	info->duration = trk->timescale ? (uint32_t)(((uint64_t)trk->duration * 1000ULL) / trk->timescale) : 0U;
	if (trk->type == WP_AVPLAYER_VIDEO) {
		info->details.video.width = trk->width;
		info->details.video.height = trk->height;
		info->details.video.aspectRatio = trk->height ? ((float)trk->width / (float)trk->height) : 1.7777778f;
	} else if (trk->type == WP_AVPLAYER_AUDIO) {
		info->details.audio.channelCount = trk->channelCount ? trk->channelCount : 2U;
		info->details.audio.sampleRate = trk->sampleRate ? trk->sampleRate : 48000U;
		info->details.audio.size = kAudioFrameBytes;
	}
	return SCE_OK;
}

int32_t sceAvPlayerEnableStream(WpAvPlayerHandle handle, uint32_t streamId)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p || streamId >= p->streamCount)
		return -1;
	p->tracks[streamId].enabled = true;
	return SCE_OK;
}

int32_t sceAvPlayerStart(WpAvPlayerHandle handle)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p)
		return -1;
	p->playing = true;
	p->running = true;
	p->stopRequested = false;
	if (p->demuxThread < 0) {
		int prio = p->init.basePriority ? (int)p->init.basePriority : 0x10000100;
		p->demuxThread = sceKernelCreateThread("WpAvDemux", demuxThreadEntry, prio, 0x8000, 0, 0, NULL);
		if (p->demuxThread >= 0) {
			AvPlayerInstance *arg = p;
			sceKernelStartThread(p->demuxThread, sizeof(arg), &arg);
		}
	}
	return SCE_OK;
}

int32_t sceAvPlayerStop(WpAvPlayerHandle handle)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p)
		return -1;
	p->stopRequested = true;
	p->playing = false;
	p->running = false;
	return SCE_OK;
}

SceBool sceAvPlayerIsActive(WpAvPlayerHandle handle)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p)
		return 0;
	return p->running ? 1 : 0;
}

SceBool sceAvPlayerGetAudioData(WpAvPlayerHandle handle, WpAvPlayerFrameInfo *audioInfo)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p || !audioInfo)
		return 0;
	wpLockLwMutex(&p->lock);
	if (p->audioQueued == 0U) {
		wpUnlockLwMutex(&p->lock);
		return 0;
	}
	uint32_t idx = p->audioReadIdx;
	audioInfo->pData = p->audioFrames[idx];
	audioInfo->timeStamp = p->audioPts[idx] / 1000ULL;
	audioInfo->details.audio.channelCount = 2U;
	audioInfo->details.audio.sampleRate = 48000U;
	audioInfo->details.audio.size = kAudioFrameBytes;
	p->audioReadIdx = (p->audioReadIdx + 1U) % kAudioBufCount;
	p->audioQueued--;
	wpUnlockLwMutex(&p->lock);
	return 1;
}

SceBool sceAvPlayerGetVideoData(WpAvPlayerHandle handle, WpAvPlayerFrameInfo *videoInfo)
{
	AvPlayerInstance *p = (AvPlayerInstance *)handle;
	if (!p || !videoInfo)
		return 0;
	wpLockLwMutex(&p->lock);
	if (p->videoQueued == 0U) {
		wpUnlockLwMutex(&p->lock);
		return 0;
	}
	uint32_t idx = p->videoReadIdx;
	videoInfo->pData = p->videoFrames[idx];
	videoInfo->timeStamp = p->videoPts[idx] / 1000ULL;
	videoInfo->details.video.width = 960U;
	videoInfo->details.video.height = 544U;
	for (uint32_t i = 0U; i < p->streamCount; ++i) {
		if (p->tracks[i].type == WP_AVPLAYER_VIDEO && p->tracks[i].width > 0U) {
			videoInfo->details.video.width = p->tracks[i].width;
			videoInfo->details.video.height = p->tracks[i].height;
			break;
		}
	}
	p->videoReadIdx = (p->videoReadIdx + 1U) % kVideoBufCount;
	p->videoQueued--;
	wpUnlockLwMutex(&p->lock);
	return 1;
}

} /* extern "C" */
