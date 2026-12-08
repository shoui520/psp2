#include "mp4_internal.h"

int g_mp4DebugLevel = 0;
SceClibMspace g_mp4Mspace = NULL;
SceKernelLwMutexWork g_mp4DemuxMutex;

/* Cursor list helpers */
static inline __attribute__((always_inline)) Mp4TrackCursor *mp4CursorListElem(const Mp4List<Mp4TrackCursor> *list, uint32_t index)
{
	return &list->at(index);
}

static inline __attribute__((always_inline)) Mp4Track *mp4MovieTrackElem(const Mp4List<Mp4Track *> *list, uint32_t index)
{
	return list->at(index);
}

static inline __attribute__((always_inline)) bool mp4CursorIsEof(const Mp4TrackCursor *cursor)
{
	if (cursor->track->fragmentTrack != NULL)
		return cursor->track->fragmentMgr->isEndOfFile();
	return cursor->currentSample >= cursor->track->sampleSizeTable->sampleCount;
}

static inline __attribute__((always_inline)) int64_t mp4CursorGetPts(const Mp4TrackCursor *cursor)
{
	if (cursor->track->fragmentTrack != NULL)
		return cursor->track->fragmentTrack->getCurrentPts();
	return cursor->track->timeToSampleTable->getSamplePts(cursor->currentSample);
}

static inline __attribute__((always_inline)) int64_t mp4CursorGetOffset(const Mp4TrackCursor *cursor)
{
	if (cursor->track->fragmentTrack != NULL)
		return cursor->track->fragmentTrack->getCurrentOffset();
	return cursor->track->sampleSizeTable->getSampleOffset(cursor->currentSample);
}

void mp4MspaceFree(void *ptr)
{
	sceClibMspaceFree(g_mp4Mspace, ptr);
}

void *mp4MspaceAllocZero(int alignment, SceSize size)
{
	(void)alignment;
	SceSize aligned = (size + 3u) & ~3u;
	void *mem = sceClibMspaceMalloc(g_mp4Mspace, aligned);
	if (mem != NULL)
		sceClibMemset(mem, 0, aligned);
	return mem;
}

void mp4CursorSetEnabled(Mp4TrackCursor *cursor, bool enabled)
{
	uint8_t flag = (uint8_t)enabled;
	if (flag != cursor->enabled && flag != 0) {
		Mp4StreamDescription desc;
		cursor->track->getStreamDescription(&desc, 0, 0);
		cursor->track->selectStreamDescription(&desc);
	}
	cursor->enabled = flag;
	if (cursor->track->fragmentTrack != NULL)
		cursor->track->fragmentTrack->enabled = flag;
}

int mp4CursorAdvance(Mp4TrackCursor *cursor)
{
	if (cursor->track->fragmentTrack != NULL) {
		int err = cursor->track->fragmentTrack->nextSample();
		if (err == MP4_ERR_END_OF_FRAGMENT) {
			if (cursor->track->fragmentMgr == NULL)
				return 0;
			return cursor->track->fragmentMgr->loadNextMoof();
		}
		return err;
	}
	cursor->currentSample++;
	return cursor->currentSample;
}

int mp4CursorReadSample(Mp4TrackCursor *cursor, Mp4Movie *movie, Mp4DemuxSample *outSample)
{
	if (outSample == NULL || movie == NULL)
		return MP4_ERR_INVALID_PARAM;

	outSample->size = 0;
	Mp4Track *trk = cursor->track;
	if (cursor->currentSample == 0) {
		Mp4SampleExtractor *ext = trk->getExtractor();
		if (ext != NULL)
			ext->reset();
	}

	int64_t sampleOffset;
	int32_t sampleSize;
	if (trk->fragmentTrack != NULL) {
		sampleOffset = trk->fragmentTrack->getCurrentOffset();
		sampleSize = trk->fragmentTrack->getCurrentSampleSize();
	} else {
		sampleOffset = trk->sampleSizeTable->getSampleOffset(cursor->currentSample);
		sampleSize = (int32_t)trk->sampleSizeTable->getSampleSize(cursor->currentSample);
	}

	int extractedSize = 0;
	Mp4SampleExtractor *ext = trk->getExtractor();
	int err = ext->extractSample(outSample, movie, sampleOffset, sampleSize, &extractedSize);
	if (err != MP4_OK)
		return err;

	outSample->duration = trk->timeToSampleTable->getSampleDuration(cursor->currentSample);
	int32_t prevSync = trk->syncSampleTable->findPrevSyncSample(cursor->currentSample);
	outSample->isKeyFrame = (prevSync == cursor->currentSample) ? 1 : 0;

	if (trk->fragmentTrack != NULL) {
		outSample->pts = trk->fragmentTrack->getCurrentPts();
		outSample->dts = trk->fragmentTrack->getCurrentDts();
	} else {
		outSample->pts = trk->timeToSampleTable->getSamplePts(cursor->currentSample);
		outSample->dts = trk->timeToSampleTable->getSampleDts(cursor->currentSample);
	}

	outSample->isVideo = trk->isVideo() ? 1u : 0u;
	mp4CursorAdvance(cursor);
	return MP4_OK;
}

int mp4CursorRewind(Mp4TrackCursor *cursor)
{
	if (cursor->track->fragmentTrack != NULL) {
		int err = cursor->track->fragmentTrack->prevSample();
		if (err == MP4_ERR_END_OF_FRAGMENT)
			return cursor->track->fragmentMgr->loadPrevMoof();
		return err;
	}
	cursor->currentSample--;
	return cursor->currentSample;
}

int mp4CursorSkipFragment(Mp4TrackCursor *cursor, Mp4DemuxSample *outSample)
{
	if (cursor->track->fragmentTrack == NULL)
		return MP4_ERR_GENERIC;

	if (cursor->track->fragmentTrack->nextSample() == MP4_ERR_END_OF_FRAGMENT &&
	    cursor->track->fragmentMgr != NULL) {
		cursor->track->fragmentMgr->loadNextMoof();
	}

	if (mp4CursorIsEof(cursor))
		return MP4_ERR_EOF;

	outSample->trackIndex = 0xFFFF;
	outSample->capacity = 0;
	return MP4_OK;
}

int mp4CursorSeekFragment(Mp4TrackCursor *cursor, int32_t unused, uint64_t targetTicks, int64_t *outActual)
{
	if (cursor->track->fragmentTrack == NULL)
		return -1;
	return (cursor->track->fragmentMgr->seekToTime(unused, targetTicks, outActual) == 0) ? 0 : -1;
}

static inline int mp4DemuxOpenReader(Mp4Demuxer *demux, const char *filename, SceAvPlayerFileReplacement *fileOps, int32_t basePriority, int32_t inStreamFlags)
{
	int ret = 0;
	Mp4FileStreamDataReader *rdr = new Mp4FileStreamDataReader(inStreamFlags);
	demux->dataReader = rdr;
	if (rdr == NULL || rdr->streamReader == NULL)
		return MP4_ERR_NO_MEMORY;

	int err = rdr->streamReader->openAndStart(filename, 0, fileOps, basePriority);
	if (err != 0)
		ret = err;
	return ret;
}

int Mp4Demuxer::openFile(const char *filename, SceAvPlayerFileReplacement *fileOps, SceAvPlayerMemAllocator *inAllocator, int32_t basePriority, int32_t inStreamFlags)
{
	const char *dot = sceClibStrrchr(filename, '.');
	this->streamFlags = inStreamFlags;
	this->allocator = inAllocator;

	if (dot != NULL) {
		if (sceClibStrncasecmp(dot, ".mp4", 4) == 0 ||
		    sceClibStrncasecmp(dot, ".m4v", 4) == 0 ||
		    sceClibStrncasecmp(dot, ".m4a", 4) == 0 ||
		    sceClibStrncasecmp(dot, ".m3d", 4) == 0 ||
		    sceClibStrncasecmp(dot, ".mov", 4) == 0) {
			if (sceClibStrncasecmp(dot, ".m3d", 4) == 0)
				this->isM3d = 1;
			return mp4DemuxOpenReader(this, filename, fileOps, basePriority, inStreamFlags);
		}
		if (sceClibStrncasecmp(dot, ".mpd", 4) == 0)
			return MP4_ERR_OPEN_FAILED;
	}
	return mp4DemuxOpenReader(this, filename, fileOps, basePriority, inStreamFlags);
}

int64_t Mp4Demuxer::parseMovie(int32_t *outTrackCount)
{
	int64_t fileLength = 0;
	uint32_t waitCount = 0;
	do {
		fileLength = this->dataReader->getSize();
		waitCount++;
		if (waitCount > 960) {
			if (this->dataReader != NULL) {
				delete this->dataReader;
				this->dataReader = NULL;
			}
			return -1;
		}
		if (fileLength <= 0)
			sceKernelDelayThread(900);
	} while (fileLength <= 0);

	Mp4Atom *rootAtom = new Mp4Atom(this->dataReader, 0, fileLength, 0, 0, this->allocator);
	if (rootAtom == NULL)
		return -1;

	Mp4Movie *mov = new Mp4Movie(rootAtom, this->allocator, this->streamFlags);
	this->movie = mov;
	if (mov == NULL)
		return -1;

	if (mov->tracks.count == 0) {
		if (this->dataReader != NULL) {
			delete this->dataReader;
			this->dataReader = NULL;
		}
		mov->~Mp4Movie();
		mp4MspaceFree(mov);
		this->movie = NULL;
		return -1;
	}

	for (uint32_t i = 0; i < mov->tracks.count; i++) {
		Mp4Track *trk = mp4MovieTrackElem(&mov->tracks, i);
		Mp4TrackCursor cursor;
		cursor.enabled = 0;
		cursor.track = trk;
		cursor.currentSample = 0;
		cursor.streamFlags = this->streamFlags;

		sceKernelLockLwMutex(&this->cursors.mutex, 1, NULL);
		Mp4ListNode<Mp4TrackCursor> *node = (Mp4ListNode<Mp4TrackCursor> *)mp4MspaceAllocZero(8, sizeof(Mp4ListNode<Mp4TrackCursor>));
		if (node != NULL) {
			node->prev = NULL;
			node->next = NULL;
			sceClibMemcpy_safe(&node->value, &cursor, sizeof(cursor));
		}
		if (this->cursors.tail != NULL) {
			this->cursors.tail->next = node;
			node->prev = this->cursors.tail;
		} else {
			this->cursors.head = node;
		}
		this->cursors.tail = node;
		this->cursors.count++;
		this->cursors.totalBytes += sizeof(Mp4ListNode<Mp4TrackCursor>);
		sceKernelUnlockLwMutex(&this->cursors.mutex, 1);
	}

	*outTrackCount = (int32_t)mov->tracks.count;
	return mov->movieDuration100us;
}

static inline __attribute__((always_inline)) void mp4CursorListRemoveTail(Mp4List<Mp4TrackCursor> *list)
{
	sceKernelLockLwMutex(&list->mutex, 1, NULL);
	if (list->count != 0 && list->tail != NULL) {
		Mp4ListNode<Mp4TrackCursor> *tail = list->tail;
		Mp4ListNode<Mp4TrackCursor> *prev = tail->findPrev(tail);
		if (prev != NULL)
			prev->next = NULL;
		sceClibMspaceFree(g_mp4Mspace, tail);
		list->tail = prev;
		list->count--;
		list->totalBytes -= sizeof(Mp4ListNode<Mp4TrackCursor>);
	}
	sceKernelUnlockLwMutex(&list->mutex, 1);
}

int Mp4Demuxer::closeMovie()
{
	int res = 0;

	if (this->cursors.count != 0) {
		for (uint32_t i = 0; i < this->cursors.count; i++)
			mp4CursorListRemoveTail(&this->cursors);
	}
	while (this->cursors.count != 0)
		mp4CursorListRemoveTail(&this->cursors);

	Mp4FileStreamDataReader *reader = this->dataReader;
	if (reader != NULL) {
		if (reader->streamReader == NULL) {
			res = -1;
		} else {
			reader->streamReader->stopAndClose();
			delete reader->streamReader;
			reader->streamReader = NULL;
		}
		delete this->dataReader;
		this->dataReader = NULL;
	}

	delete this->movie;
	this->movie = NULL;
	return res;
}

int Mp4Demuxer::resetCursors()
{
	int res = 0;
	for (uint32_t i = 0; i < this->cursors.count; i++) {
		if (this->cursors.at(i).enabled)
			this->cursors.at(i).currentSample = 0;
	}
	return res;
}

void Mp4Demuxer::resumeStreaming()
{
	if (this->cursors.count != 0 && this->dataReader != NULL && this->dataReader->streamReader != NULL)
		this->dataReader->streamReader->resumeStreaming();
}

void Mp4Demuxer::suspendStreaming()
{
	if (this->cursors.count != 0 && this->dataReader != NULL && this->dataReader->streamReader != NULL)
		this->dataReader->streamReader->suspendStreaming();
}

int Mp4Demuxer::abortStreaming()
{
	if (this->dataReader == NULL)
		return 0;
	if (this->dataReader->streamReader == NULL)
		return -1;
	this->dataReader->streamReader->abortStreaming();
	return 0;
}

/* how many samples of the track that is behind analyzeInterleave reads ahead */
#define MP4_INTERLEAVE_SCAN	40
/* the gap analyzeInterleave assumes where no sample of the track that is behind passes the other */
#define MP4_INTERLEAVE_NO_MATCH	0x180000

static inline __attribute__((always_inline)) int64_t mp4DemuxSampleTimestamp(Mp4Demuxer *demux, uint32_t trackIndex, uint32_t sampleIndex)
{
	Mp4Track *track = demux->movie->tracks.at(trackIndex);
	if (track->sampleDts90k == NULL)
		return 0;
	if (track->isVideo() || track->sttsEntryCount != 1)
		return track->sampleDts90k[sampleIndex];
	return track->sampleDts90k[0] * (int64_t)sampleIndex;
}

static inline __attribute__((always_inline)) uint32_t mp4DemuxSampleOffset(Mp4Demuxer *demux, uint32_t trackIndex, uint32_t sampleIndex)
{
	Mp4Track *track = demux->movie->tracks.at(trackIndex);
	if (track->sampleOffsets == NULL)
		return 0;
	return track->sampleOffsets[sampleIndex];
}

void Mp4Demuxer::analyzeInterleave()
{
	uint32_t sampleIndex[2];
	uint32_t sampleCount[2];
	int64_t timestamps[2][MP4_INTERLEAVE_SCAN];
	int64_t maxGap = 0;

	sampleCount[0] = this->movie->tracks.at(0)->sttsTotalSamples;
	sampleCount[1] = this->movie->tracks.at(1)->sttsTotalSamples;
	sampleIndex[0] = 0;
	sampleIndex[1] = 0;

	while (sampleIndex[0] < sampleCount[0] && sampleIndex[1] < sampleCount[1]) {
		int64_t gap;

		timestamps[0][0] = mp4DemuxSampleTimestamp(this, 0, sampleIndex[0]);
		timestamps[1][0] = mp4DemuxSampleTimestamp(this, 1, sampleIndex[1]);
		if (timestamps[0][0] == timestamps[1][0]) {
			uint32_t offset0 = mp4DemuxSampleOffset(this, 0, sampleIndex[0]);
			uint32_t offset1 = mp4DemuxSampleOffset(this, 1, sampleIndex[1]);
			sampleIndex[0]++;
			sampleIndex[1]++;
			gap = (int64_t)offset0 - (int64_t)offset1;
		} else {
			uint32_t ahead;
			uint32_t behind;
			bool found = false;
			uint32_t behindOffset = 0;

			if (timestamps[0][0] >= timestamps[1][0]) {
				ahead = 0;
				behind = 1;
			} else {
				ahead = 1;
				behind = 0;
			}
			uint32_t aheadOffset = mp4DemuxSampleOffset(this, ahead, sampleIndex[ahead]);
			sampleIndex[ahead]++;

			uint32_t scan = sampleIndex[behind] + 1;
			for (uint32_t step = 1; step < MP4_INTERLEAVE_SCAN; step++, scan++) {
				if (scan >= sampleCount[behind])
					break;
				timestamps[behind][step] = mp4DemuxSampleTimestamp(this, behind, scan);
				behindOffset = mp4DemuxSampleOffset(this, behind, scan);
				if (timestamps[behind][step] > timestamps[ahead][0]) {
					if (timestamps[behind][step] - timestamps[ahead][0] >= timestamps[ahead][0] - timestamps[behind][step - 1])
						behindOffset = mp4DemuxSampleOffset(this, behind, scan - 1);
					else
						behindOffset = mp4DemuxSampleOffset(this, behind, scan);
					found = true;
					break;
				}
			}
			sampleIndex[behind] = scan;
			if (found)
				gap = (int64_t)behindOffset - (int64_t)aheadOffset;
			else
				gap = MP4_INTERLEAVE_NO_MATCH;
		}

		if (gap < 0)
			gap = -gap;
		if (gap > maxGap)
			maxGap = gap;
	}

	int nonInterleaved = 0;
	if (this->dataReader->streamReader != NULL)
		nonInterleaved = this->dataReader->streamReader->configureCacheLimit(maxGap);

	this->isNonInterleaved = (uint8_t)nonInterleaved;
	this->maxInterleaveGap = maxGap;
	if (nonInterleaved != 0)
		this->maxInterleaveGap = 0x40000;
}

static inline __attribute__((always_inline)) void mp4PrepareMovieCacheAndSeekTables(Mp4Demuxer *demux)
{
	Mp4Movie *mov = demux->movie;
	uint32_t trackCount = mov->tracks.count;

	if (mov->fragmentMgr != NULL) {
		int flag = 0;
		if (demux->dataReader != NULL && demux->dataReader->streamReader != NULL)
			flag = demux->dataReader->streamReader->configureCacheLimit(-1);
		demux->isNonInterleaved = (uint8_t)flag;
		demux->maxInterleaveGap = 0x100000;
	} else if (trackCount == 1) {
		int flag = 0;
		if (demux->dataReader != NULL && demux->dataReader->streamReader != NULL)
			flag = demux->dataReader->streamReader->configureCacheLimit(0x100000);
		demux->isNonInterleaved = (uint8_t)flag;
		demux->maxInterleaveGap = 0x100000;
	} else if (trackCount == 2) {
		demux->analyzeInterleave();
	} else if (trackCount > 2) {
		int flag = 0;
		if (demux->dataReader != NULL && demux->dataReader->streamReader != NULL)
			flag = demux->dataReader->streamReader->configureCacheLimit(10485760);
		demux->isNonInterleaved = (uint8_t)flag;
		demux->maxInterleaveGap = 0x100000;
	}

	for (uint32_t i = 0; i < mov->tracks.count; i++) {
		Mp4Track *trk = mp4MovieTrackElem(&mov->tracks, i);
		trk->loadSeekTables();
	}

	for (uint32_t i = 0; i < mov->tracks.count; i++) {
		Mp4Track *trk = mp4MovieTrackElem(&mov->tracks, i);
		if (trk->sampleSizes != NULL) {
			uint8_t *raw = (uint8_t *)trk->sampleSizes - 1;
			if (raw[0] == MP4_TAG_MSPACE_DF)
				mp4MspaceFree(raw);
			else
				trk->allocator->deallocate(trk->allocator->objectPointer, raw);
			trk->sampleSizes = NULL;
		}
		if (trk->chunkOffsets != NULL) {
			uint8_t *raw = (uint8_t *)trk->chunkOffsets - 1;
			if (raw[0] == MP4_TAG_MSPACE_DF)
				mp4MspaceFree(raw);
			else
				trk->allocator->deallocate(trk->allocator->objectPointer, raw);
			trk->chunkOffsets = NULL;
		}
		if (trk->sampleOffsets != NULL) {
			uint8_t *raw = (uint8_t *)trk->sampleOffsets - 1;
			if (raw[0] == MP4_TAG_MSPACE_DF)
				mp4MspaceFree(raw);
			else
				trk->allocator->deallocate(trk->allocator->objectPointer, raw);
			trk->sampleOffsets = NULL;
		}
	}

	if (demux->maxInterleaveGap < 4096)
		demux->maxInterleaveGap = 0x100000;
}

int Mp4Demuxer::getExternalStreamInfo(uint32_t trackIndex, Mp4ExternalStreamInfo *outInfo)
{
	if ((int32_t)trackIndex < 0 || this->movie == NULL || trackIndex >= this->movie->tracks.count)
		return -1;

	mp4PrepareMovieCacheAndSeekTables(this);

	Mp4TrackCursor *cursor = mp4CursorListElem(&this->cursors, trackIndex);
	Mp4StreamDescription desc;
	if (cursor->track->getStreamDescription(&desc, 0, 0) == 0)
		return -1;

	outInfo->streamType = desc.streamType;
	outInfo->codecType = desc.codecType;
	if (desc.streamType != 0) {
		outInfo->audioSampleRate = desc.widthOrSampleRate;
		outInfo->audioBitsPerSample = desc.heightOrBitsPerSample;
		outInfo->audioBitrateMax = desc.profileOrBitrateMax;
		outInfo->audioBitrateAvg = desc.levelOrBitrateAvg;
		outInfo->audioBufferSize = desc.refFramesOrBufferSize;
		outInfo->audioChannels = desc.maxReorderOrChannels;
	} else {
		outInfo->videoWidth = desc.widthOrSampleRate;
		outInfo->videoHeight = desc.heightOrBitsPerSample;
		outInfo->videoProfile = desc.profileOrBitrateMax;
		outInfo->videoLevel = desc.levelOrBitrateAvg;
		outInfo->videoRefFrames = desc.refFramesOrBufferSize;
		outInfo->videoMaxReorder = desc.maxReorderOrChannels;
		outInfo->videoFrameDuration = desc.frameDuration;
		outInfo->videoAspectRatio = desc.aspectRatioFixed;
		outInfo->videoMaxBufferSize = (uint32_t)this->maxInterleaveGap;
		if (this->isM3d != 0)
			outInfo->videoLevel += 100;
	}

	uint8_t cfgLen = (uint8_t)desc.configSize;
	outInfo->configSize = cfgLen;
	sceClibMemcpy_safe(outInfo->configData, desc.configData, cfgLen);
	outInfo->languageCode[0] = desc.languageCode[0];
	outInfo->languageCode[1] = desc.languageCode[1];
	outInfo->languageCode[2] = desc.languageCode[2];
	outInfo->languageCode[3] = desc.languageCode[3];
	return 0;
}

int Mp4Demuxer::getStreamDescription(int32_t trackIndex, Mp4StreamDescription *outDesc)
{
	if (trackIndex < 0 || this->movie == NULL || (uint32_t)trackIndex >= this->movie->tracks.count)
		return -1;

	mp4PrepareMovieCacheAndSeekTables(this);

	Mp4TrackCursor *cursor = mp4CursorListElem(&this->cursors, (uint32_t)trackIndex);
	if (cursor->track->getStreamDescription(outDesc, 0, 0) == 0)
		return -1;

	if (outDesc->streamType == 0) {
		outDesc->maxBufferSize = (uint32_t)this->maxInterleaveGap;
		if (this->isM3d != 0)
			outDesc->levelOrBitrateAvg += 100;
	}
	return 0;
}

int Mp4Demuxer::setTrackEnabled(int32_t trackIndex, uint8_t enabled)
{
	if (trackIndex < 0 || (uint32_t)trackIndex >= this->cursors.count)
		return -1;

	Mp4TrackCursor *cursor = mp4CursorListElem(&this->cursors, (uint32_t)trackIndex);
	mp4CursorSetEnabled(cursor, enabled);
	return 0;
}

int Mp4Demuxer::findEnabledVideoTrack()
{
	int found = -1;
	for (uint32_t i = 0; i < this->cursors.count; i++) {
		if (this->cursors.at(i).enabled != 0 && this->cursors.at(i).track->isVideo())
			found = (int)i;
	}
	return found;
}

int Mp4Demuxer::seekToTime(int32_t unused, int64_t targetTicks90k)
{
	if (this->cursors.count == 0)
		return -1;

	int32_t primaryIdx = this->findEnabledVideoTrack();
	if (primaryIdx == -1) {
		for (uint32_t i = 0; i < this->cursors.count; i++) {
			if (this->cursors.at(i).enabled != 0 && !mp4CursorIsEof(&this->cursors.at(i))) {
				primaryIdx = (int32_t)i;
				break;
			}
		}
	} else {
		if (mp4CursorIsEof(&this->cursors.at((uint32_t)primaryIdx))) {
			for (uint32_t i = 0; i < this->cursors.count; i++) {
				if (this->cursors.at(i).enabled != 0)
					this->cursors.at(i).currentSample = 0;
			}
		}
	}

	if (primaryIdx < 0)
		return -3;

	int64_t actualTs = 0;
	if (this->movie->fragmentMgr != NULL) {
		if (this->cursors.at((uint32_t)primaryIdx).track->fragmentTrack == NULL)
			return -1;
		return (this->cursors.at((uint32_t)primaryIdx).track->fragmentMgr->seekToTime(unused, (uint64_t)targetTicks90k, &actualTs) == 0) ? 0 : -1;
	}

	int64_t curPts = mp4CursorGetPts(&this->cursors.at((uint32_t)primaryIdx));
	int forward = (curPts <= targetTicks90k) ? 1 : 0;
	int32_t foundSample = 0;
	if (this->cursors.at((uint32_t)primaryIdx).track->findSampleForSeek(forward, (uint64_t)targetTicks90k, &foundSample, &actualTs) == 0)
		return -2;

	if (foundSample == 0) {
		while (this->cursors.at((uint32_t)primaryIdx).currentSample != 0)
			mp4CursorRewind(&this->cursors.at((uint32_t)primaryIdx));
		for (uint32_t i = 0; i < this->cursors.count; i++) {
			if ((int32_t)i == primaryIdx)
				continue;
			while (this->cursors.at(i).currentSample != 0)
				mp4CursorRewind(&this->cursors.at(i));
		}
		return 0;
	}

	this->cursors.at((uint32_t)primaryIdx).currentSample = foundSample;
	if (this->cursors.at((uint32_t)primaryIdx).track->fragmentTrack != NULL)
		this->cursors.at((uint32_t)primaryIdx).track->fragmentTrack->isAtFirstSample();
	else
		this->cursors.at((uint32_t)primaryIdx).track->syncSampleTable->findPrevSyncSample(this->cursors.at((uint32_t)primaryIdx).currentSample);

	Mp4SampleExtractor *ext = this->cursors.at((uint32_t)primaryIdx).track->getExtractor();
	if (ext != NULL)
		ext->reset();

	actualTs = mp4CursorGetPts(&this->cursors.at((uint32_t)primaryIdx));
	for (uint32_t i = 0; i < this->cursors.count; i++) {
		if ((int32_t)i == primaryIdx)
			continue;
		int64_t otherPts = mp4CursorGetPts(&this->cursors.at(i));
		if (actualTs > otherPts || actualTs < otherPts) {
			int32_t alignedSample = this->cursors.at(i).track->timeToSampleTable->findSampleByTimestamp(actualTs);
			if (alignedSample >= 0)
				this->cursors.at(i).currentSample = alignedSample;
		}
	}

	int64_t minOff = -1;
	for (uint32_t i = 0; i < this->cursors.count; i++) {
		int64_t off = mp4CursorGetOffset(&this->cursors.at(i));
		if (minOff < 0 || off < minOff)
			minOff = off;
	}
	return 0;
}

int Mp4Demuxer::stepKeyFrameForward(Mp4DemuxSample *outSample)
{
	if (this->cursors.count == 0)
		return -1;

	int32_t videoIdx = this->findEnabledVideoTrack();
	if (videoIdx == -1)
		return -1;

	uint32_t nextKey = 0;
	int64_t keyTs = 0;
	Mp4TrackCursor *videoCursor = mp4CursorListElem(&this->cursors, (uint32_t)videoIdx);
	uint32_t current = (uint32_t)this->cursors.at((uint32_t)videoIdx).currentSample;
	if (!videoCursor->track->findKeyFrame(true, current, &nextKey, &keyTs))
		return 1;

	videoCursor = mp4CursorListElem(&this->cursors, (uint32_t)videoIdx);
	videoCursor->currentSample = (int32_t)nextKey;
	for (uint32_t i = 0; i < this->cursors.count; i++) {
		if ((int32_t)i == videoIdx)
			continue;
		Mp4TrackCursor *other = mp4CursorListElem(&this->cursors, i);
		int32_t aligned = other->track->timeToSampleTable->findSampleByTimestamp(keyTs);
		if (aligned >= 0)
			other->currentSample = aligned;
	}

	videoCursor = mp4CursorListElem(&this->cursors, (uint32_t)videoIdx);
	if (videoCursor->track->fragmentTrack != NULL)
		videoCursor->track->fragmentTrack->isAtFirstSample();
	else
		videoCursor->track->syncSampleTable->findPrevSyncSample(videoCursor->currentSample);

	outSample->trackIndex = videoIdx;
	if (mp4CursorReadSample(&this->cursors.at((uint32_t)videoIdx), this->movie, outSample) != 0)
		return -1;

	this->lastSample = outSample;
	outSample->isKeyFrame = 1;
	mp4CursorRewind(&this->cursors.at((uint32_t)videoIdx));
	return 0;
}

int Mp4Demuxer::stepKeyFrameBackward(Mp4DemuxSample *outSample)
{
	if (this->cursors.count == 0)
		return -1;

	int32_t videoIdx = this->findEnabledVideoTrack();
	if (videoIdx == -1)
		return -1;

	uint32_t prevKey = 0;
	int64_t keyTs = 0;
	Mp4TrackCursor *videoCursor = mp4CursorListElem(&this->cursors, (uint32_t)videoIdx);
	uint32_t current = (uint32_t)this->cursors.at((uint32_t)videoIdx).currentSample;
	if (!videoCursor->track->findKeyFrame(false, current, &prevKey, &keyTs))
		return 1;

	videoCursor = mp4CursorListElem(&this->cursors, (uint32_t)videoIdx);
	videoCursor->currentSample = (int32_t)prevKey;
	for (uint32_t i = 0; i < this->cursors.count; i++) {
		if ((int32_t)i == videoIdx)
			continue;
		Mp4TrackCursor *other = mp4CursorListElem(&this->cursors, i);
		int32_t aligned = other->track->timeToSampleTable->findSampleByTimestamp(keyTs);
		if (aligned >= 0)
			other->currentSample = aligned;
	}

	outSample->trackIndex = videoIdx;
	if (mp4CursorReadSample(&this->cursors.at((uint32_t)videoIdx), this->movie, outSample) != 0)
		return -1;

	this->lastSample = outSample;
	outSample->isKeyFrame = 1;
	mp4CursorRewind(&this->cursors.at((uint32_t)videoIdx));
	return 0;
}

int Mp4Demuxer::readNextSample(Mp4DemuxSample *outSample)
{
	if (this->cursors.count == 0)
		return MP4_ERR_INVALID_PARAM;

	int32_t chosenIdx = -1;
	int64_t bestKey = 0;

	if (this->isNonInterleaved != 0) {
		for (uint32_t i = 0; i < this->cursors.count; i++) {
			if (this->cursors.at(i).enabled != 0) {
				if (!mp4CursorIsEof(&this->cursors.at(i))) {
					if (chosenIdx < 0 || mp4CursorGetPts(&this->cursors.at(i)) < bestKey) {
						chosenIdx = (int32_t)i;
						bestKey = mp4CursorGetPts(&this->cursors.at(i));
					}
				}
			}
			if (bestKey == 0x7FFFFFFFFFFFFFFFLL)
				return mp4CursorSkipFragment(&this->cursors.at((uint32_t)chosenIdx), outSample);
		}
	} else {
		for (uint32_t i = 0; i < this->cursors.count; i++) {
			if (this->cursors.at(i).enabled != 0) {
				if (!mp4CursorIsEof(&this->cursors.at(i))) {
					if (chosenIdx < 0 || mp4CursorGetOffset(&this->cursors.at(i)) < bestKey) {
						chosenIdx = (int32_t)i;
						bestKey = mp4CursorGetOffset(&this->cursors.at(i));
					}
				}
			}
		}
	}

	if (chosenIdx < 0)
		return MP4_ERR_EOF;

	outSample->trackIndex = chosenIdx;
	int err = mp4CursorReadSample(&this->cursors.at((uint32_t)chosenIdx), this->movie, outSample);
	if (err == MP4_ERR_BUFFER_UNDERRUN) {
		outSample->trackIndex = 4095;
		return MP4_OK;
	}
	if (err == MP4_OK) {
		this->lastSample = outSample;
		this->cursors.at((uint32_t)chosenIdx).track->isTimedText();
	}
	return err;
}

int Mp4Demuxer::copyLastSampleData(void *dst)
{
	if (this->lastSample == NULL || this->lastSample->data == NULL || this->lastSample->size == 0)
		return -1;
	sceClibMemcpy_safe(dst, this->lastSample->data, (SceSize)this->lastSample->size);
	return 0;
}

int Mp4Demuxer::readTrackSample(uint32_t trackIndex, Mp4DemuxSample *outSample)
{
	if ((int32_t)trackIndex > (int32_t)this->cursors.count)
		return -1;

	if (this->cursors.at(trackIndex).track == NULL ||
	    this->cursors.at(trackIndex).track->getExtractor() == NULL)
		return -1;

	outSample->trackIndex = (int32_t)trackIndex;
	int err = mp4CursorReadSample(&this->cursors.at(trackIndex), this->movie, outSample);
	if (err >= 0)
		this->lastSample = outSample;
	return err;
}

int Mp4Demuxer::getUnsupportedModeA()
{
	return -1;
}

int Mp4Demuxer::getUnsupportedModeB()
{
	return -1;
}

int Mp4Demuxer::getUnsupportedModeC()
{
	return -1;
}

int Mp4Demuxer::findEnabledNonVideoTrack()
{
	int found = -1;
	for (uint32_t i = 0; i < this->cursors.count; i++) {
		if (this->cursors.at(i).enabled != 0 && !mp4CursorIsEof(&this->cursors.at(i)) &&
		    !this->cursors.at(i).track->isVideo())
			found = (int)i;
	}
	return found;
}

/* Global mspace allocator helpers */
int mp4MspaceInit(SceSize size, void *memblock)
{
	if (memblock == NULL)
		return -1;
	g_mp4Mspace = sceClibMspaceCreate(memblock, size);
	return (g_mp4Mspace != NULL) ? 0 : -1;
}

int mp4MspaceDestroy(void)
{
	sceClibMspaceDestroy(g_mp4Mspace);
	g_mp4Mspace = NULL;
	return 0;
}

extern "C" {

int mp4DefaultZeroCallback(void)
{
	return 0;
}

} /* extern "C" */

void *operator new(size_t size)
{
	return mp4MspaceAllocZero(1, (SceSize)size);
}

extern "C" {

void *mp4DefaultMspaceAlloc(void *opaque, uint32_t alignment, SceSize size)
{
	(void)opaque;
	(void)alignment;
	SceSize aligned = (size + 3u) & ~3u;
	void *mem = sceClibMspaceMalloc(g_mp4Mspace, aligned);
	if (mem != NULL)
		sceClibMemset(mem, 0, aligned);
	return mem;
}

void mp4DefaultMspaceFree(void *opaque, void *ptr)
{
	(void)opaque;
	sceClibMspaceFree(g_mp4Mspace, ptr);
}

} /* extern "C" */
