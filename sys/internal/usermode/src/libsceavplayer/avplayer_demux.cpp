#include "avplayer_internal.h"

void avLogError(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...)
{
	if (level == SCE_AVPLAYER_DBG_WARNINGS || level == SCE_AVPLAYER_DBG_ALL) {
		char buffer[256];
		va_list args;
		va_start(args, fmt);
		int32_t prefixLen = sceClibSnprintf(buffer, sizeof(buffer), "E/ %s [%u]: ", funcName, line);
		if (prefixLen < 255)
			sceClibVsnprintf(&buffer[prefixLen], sizeof(buffer) - (SceSize)prefixLen, fmt, args);
		va_end(args);
		sceClibPrintf("%s\n", buffer);
	}
}

static void avDemuxThreadEntry(void *context)
{
	((AvCoreDemux *)context)->demuxThread();
}

int32_t AvCoreDemux::getEnabledStreamCount()
{
	int32_t enabledCount = 0;
	for (uint32_t i = 0; i < trackList.count; i++) {
		if (trackList.at(i)->enabled == 1)
			enabledCount++;
	}
	return enabledCount;
}

int32_t AvCoreDemux::processEvent()
{
	if (eventQueue.count == 0)
		return -1;

	AvEvent &ev = eventQueue.at(0);
	int32_t evType = ev.type;
	int64_t evPayload = ev.payload;

	switch (evType) {
	case AV_EVENT_JUMP: {
		avLogDebug(debugLevel, "ProcessEvent", 143, "Processing JUMP event to %lld ", evPayload);
		int32_t seekRet = sourceFilter->seekToTime(evPayload);
		if (seekRet < 0)
			avLogError(debugLevel, "ProcessEvent", 146, "Jump Requested to %lld, failed (%d)", evPayload, seekRet);
		else
			avLogDebug(debugLevel, "ProcessEvent", 148, "Jump Successfull");
		stateMachine->postAckEvent(AV_SENDER_DEMUX, AV_EVENT_JUMP, evPayload, (seekRet >= 0) ? 0 : -1);
		for (uint32_t i = 0; i < trackList.count; i++) {
			if (trackList.at(i)->fifo != NULL) {
				trackList.at(i)->fifo->clearAbort();
				if (stateMachine->getPreviousState() == AV_STATE_PAUSE && trackLoopFlagList.count > i)
					trackLoopFlagList.at(i) = 2;
			}
		}
		break;
	}
	case AV_EVENT_TRICKMODE: {
		int32_t mode = (int32_t)evPayload;
		sourceFilter->playbackMode = mode;
		playbackMode = mode;
		if (mode == AV_PLAYMODE_FF || mode == AV_PLAYMODE_RW) {
			sourceFilter->suspendStreaming();
		} else if (mode == AV_PLAYMODE_NORMAL || mode == AV_PLAYMODE_SLOW) {
			sourceFilter->resumeStreaming();
		}
		avLogDebug(debugLevel, "ProcessEvent", 181, "TrickSpeed set successfull");
		stateMachine->postAckEvent(AV_SENDER_DEMUX, AV_EVENT_TRICKMODE, evPayload, 0);
		break;
	}
	default:
		avLogWarn(debugLevel, "ProcessEvent", 187, "Cannot process this event for now: %d ", evType);
		break;
	}

	eventQueue.erase(eventQueue.begin());
	return 0;
}

void AvCoreDemux::demuxThread()
{
	for (uint32_t i = 0; i < trackList.count; i++) {
		int32_t flag = 0;
		trackLoopFlagList.pushBack(flag);
	}

	demuxStatus = 2;
	avLogDebug(debugLevel, "DemuxThread", 363, " Demux Thread started ");

	int32_t readRet = 0;
	bool sendEofMarkers = true;

	while (readRet == 0 && stopFlag == 0) {
		if (eventQueue.count != 0 && processEvent() == 0)
			avLogDebug(debugLevel, "DemuxThread", 369, "Processed an Event");

		if (*stateMachine->getStatePtr() == AV_STATE_JUMP ||
		    *stateMachine->getStatePtr() == AV_STATE_TRICKMODE) {
			pausedForSeek = 1;
			sceKernelDelayThread(1000);
			continue;
		}
		pausedForSeek = 0;

		AvAccessUnit *au = (AvAccessUnit *)avMspaceAlloc(1, sizeof(AvAccessUnit));
		if (au == NULL) {
			sceKernelDelayThread(100);
			continue;
		}
		au->buffer = NULL;

		readRet = sourceFilter->getNextAuInfo(au);
		if (readRet < 0) {
			avMspaceFree(au);
			stateMachine->setState(AV_STATE_EOF);
			avLogError(debugLevel, "DemuxThread", 454,
			           " %d, Failure retrieving next AU. Mode %d ", readRet, playbackMode);
			for (uint32_t i = 0; i < trackList.count; i++) {
				if (trackList.at(i)->fifo != NULL) {
					int32_t cnt = trackList.at(i)->fifo->getCount();
					avLogDebug(debugLevel, "DemuxThread", 457, "Stream %d AUs count: %d ", i, cnt);
				}
			}
			break;
		}

		if (readRet > 0) {
			if (loopEnabled == 0) {
				avMspaceFree(au);
				if (playbackMode == AV_PLAYMODE_NORMAL) {
					demuxStatus = 5;
					if (sendEofMarkers) {
						for (uint32_t i = 0; i < trackList.count; i++) {
							if (trackList.at(i)->fifo != NULL) {
								AvAccessUnit *eofAu = (AvAccessUnit *)avMspaceAlloc(1, sizeof(AvAccessUnit));
								eofAu->buffer = NULL;
								eofAu->isEmpty = 1;
								eofAu->size = 8;
								eofAu->buffer = (uint8_t *)trackList.at(i)->fifo->allocateAu(eofAu->size);
								trackList.at(i)->fifo->pushAu(eofAu);
							}
						}
						sendEofMarkers = false;
					}
					int32_t totalQueued = 0;
					for (uint32_t j = 0; j < trackList.count; j++) {
						if (trackList.at(j)->fifo != NULL)
							totalQueued += trackList.at(j)->fifo->getCount();
					}
					if (totalQueued == 0) {
						stateMachine->setState(AV_STATE_EOF);
						avLogWarn(debugLevel, "DemuxThread", 442, " End of Stream reached ");
						break;
					}
				}
				readRet = 0;
				sceKernelDelayThread(100);
				continue;
			}

			uint32_t highCount = 0;
			for (uint32_t k = 0; k < trackList.count; k++) {
				if (trackList.at(k)->fifo != NULL) {
					if (trackList.at(k)->fifo->getCount() > 20)
						highCount++;
				}
			}
			if (highCount == trackList.count) {
				avMspaceFree(au);
				readRet = 0;
				sceKernelDelayThread(1000);
				continue;
			}

			avLogDebug(debugLevel, "DemuxThread", 395, " Looping back to start of the file");
			sourceFilter->resetCursors();
			if (sourceFilter->getNextAuInfo(au) < 0)
				avLogWarn(debugLevel, "DemuxThread", 399, " AU Info Invalid");
			for (uint32_t m = 0; m < trackLoopFlagList.count; m++)
				trackLoopFlagList.at(m) = 1;
			readRet = 0;
		}

		demuxStatus = 2;
		sendEofMarkers = true;

		uint32_t matchedIdx = 0xFFFFFFFFu;
		for (uint32_t n = 0; n < trackList.count; n++) {
			if (trackList.at(n)->trackIndex == (uint32_t)au->trackIndex)
				matchedIdx = n;
		}
		au->sampleFlags = 0;

		if (matchedIdx == 0xFFFFFFFFu) {
			avMspaceFree(au);
			continue;
		}

		if (trackLoopFlagList.count > matchedIdx && trackLoopFlagList.at(matchedIdx) != 0) {
			au->sampleFlags = (uint32_t)trackLoopFlagList.at(matchedIdx);
			trackLoopFlagList.at(matchedIdx) = 0;
		}

		if (playbackMode == AV_PLAYMODE_FF || playbackMode == AV_PLAYMODE_RW) {
			while (trackList.at(matchedIdx)->fifo->getCount() > 20 &&
			       *stateMachine->getStatePtr() != AV_STATE_TRICKMODE &&
			       *stateMachine->getStatePtr() != AV_STATE_JUMP) {
				sceKernelDelayThread(100);
			}
		} else if (sourceFilter->getSourceType() != 1 && playbackMode == AV_PLAYMODE_NORMAL) {
			while (*stateMachine->getStatePtr() == AV_STATE_PLAY) {
				uint32_t overLimit = 0;
				for (uint32_t ii = 0; ii < trackList.count; ii++) {
					if (trackList.at(ii)->fifo != NULL) {
						if (trackList.at(ii)->fifo->getCount() > 3000)
							overLimit++;
					}
				}
				uint32_t enabledTracks = 0;
				for (uint32_t jj = 0; jj < trackList.count; jj++) {
					if (trackList.at(jj)->enabled == 1)
						enabledTracks++;
				}
				if (overLimit < enabledTracks)
					break;
				sceKernelDelayThread(200);
			}
		}

		if (au->size == 0 ||
		    *stateMachine->getStatePtr() == AV_STATE_TRICKMODE ||
		    *stateMachine->getStatePtr() == AV_STATE_JUMP ||
		    *stateMachine->getStatePtr() == AV_STATE_STOP ||
		    trackList.at(matchedIdx)->fifo == NULL) {
			avMspaceFree(au);
			continue;
		}

		au->buffer = NULL;
		au->buffer = (uint8_t *)trackList.at(matchedIdx)->fifo->allocateAu(au->size);
		if (au->buffer != NULL) {
			if (sourceFilter->copySampleData(au->buffer) < 0) {
				sendEofMarkers = true;
				continue;
			}
			trackList.at(matchedIdx)->fifo->pushAu(au);
		} else {
			avLogWarn(debugLevel, "DemuxThread", 516, " SKIP DATA ");
			sourceFilter->discardSample();
			avMspaceFree(au);
		}
	}

	trackLoopFlagList.clear();
	avLogDebug(debugLevel, "DemuxThread", 537, " Demux Thread Exited ");
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
}

int32_t AvCoreDemux::init(AvSourceFilter *srcFilter, AvStateMachine *sm, SceAvPlayerEventReplacement *evtCb,
                          const char *path, void *player, int32_t priority, int32_t dbgLevel)
{
	sourceFilter = srcFilter;
	stateMachine = sm;
	debugLevel = dbgLevel;
	basePriority = priority;
	eventCb = evtCb;
	playerInstance = player;

	SceSize len = 0;
	while (path[len] != '\0')
		len++;

	char *pathCopy = (char *)avMspaceAlloc(1, len + 1);
	if (pathCopy == NULL)
		return -1;

	sceClibMemcpy_safe(pathCopy, path, len);
	pathCopy[len] = '\0';
	sourcePathList.pushBack(pathCopy);

	if (sourceFilter->verifyURI(path, priority) < 0)
		return -1;

	demuxStatus = 1;
	stateMachine->setState(AV_STATE_OPENING);
	stateMachine->postUserEvent(AV_EVENT_CHECK_SOURCE, 0);
	return 0;
}

int32_t AvCoreDemux::checkSource(int32_t isRetry)
{
	if (*stateMachine->getStatePtr() != AV_STATE_OPENING)
		return -1;

	streamCount = sourceFilter->init();
	if (isRetry == 1 && streamCount < 0) {
		if (sourcePathList.count != 0) {
			char *lastPath = sourcePathList.at(sourcePathList.count - 1);
			if (*stateMachine->getStatePtr() != AV_STATE_OPENING)
				return -1;
			if (sourceFilter->verifyURI(lastPath, basePriority) < 0)
				avLogError(debugLevel, "CheckSource", 66, "File doesnt exist");
		}
	}

	if (streamCount > 0) {
		stateMachine->setState(AV_STATE_READY);
		eventCb->eventCallback(eventCb->objectPointer, SCE_AVPLAYER_STATE_READY, (int32_t)playerInstance, NULL);
		return streamCount;
	}

	avLogError(debugLevel, "CheckSource", 71, "No Valid streams in this File");
	return -1;
}

int32_t AvCoreDemux::start()
{
	if (sourceFilter == NULL || trackList.count == 0) {
		avLogError(debugLevel, "Start", 549, " Source Filter not available for Demux to start ");
		return -1;
	}

	avAtomicStore32(&isRunning, 1);
	avAtomicStore32(&stopFlag, 0);

	for (uint32_t i = 0; i < trackList.count; i++) {
		if (trackList.at(i)->fifo != NULL)
			trackList.at(i)->fifo->clearAbort();
	}

	SceUID tid = sceKernelCreateThread("avPlayer Demux",
	                                   (SceKernelThreadEntry)avThreadTrampoline,
	                                   basePriority + 2,
	                                   0x8000u,
	                                   0,
	                                   0,
	                                   NULL);
	if (tid < 0)
		return -1;

	threadId = tid;
	AvThreadStartArg startArg;
	startArg.entry = avDemuxThreadEntry;
	startArg.context = this;
	if (sceKernelStartThread(tid, sizeof(startArg), &startArg) < 0)
		return -1;
	return 0;
}

int32_t AvCoreDemux::addNewEvent(int32_t eventType, int64_t payload)
{
	if (*stateMachine->getStatePtr() == AV_STATE_STOP ||
	    *stateMachine->getStatePtr() == AV_STATE_EOF ||
	    *stateMachine->getStatePtr() == AV_STATE_EOF_PAUSE ||
	    (int8_t)*stateMachine->getStatePtr() == AV_STATE_ERROR ||
	    *stateMachine->getStatePtr() == AV_STATE_TRANSITION ||
	    *stateMachine->getStatePtr() == AV_STATE_READY) {
		avLogError(debugLevel, "AddNewEvent", 121,
		           "Event cannot be handled in this state: %d ", (int8_t)*stateMachine->getStatePtr());
		return -1;
	}

	AvEvent ev;
	ev.type = eventType;
	ev.payload = payload;
	eventQueue.pushBack(ev);
	avLogDebug(debugLevel, "AddNewEvent", 128, " New event: %d  added to Q", eventType);
	return 0;
}

int32_t AvCoreDemux::jump(int64_t targetPts)
{
	if (stopFlag == 1) {
		avLogError(debugLevel, "Jump", 580, " Cannot start as Shutdown is already called ");
		return -1;
	}

	if (*stateMachine->getStatePtr() == AV_STATE_JUMP ||
	    *stateMachine->getStatePtr() == AV_STATE_TRICKMODE) {
		for (uint32_t i = 0; i < trackList.count; i++) {
			if (trackList.at(i)->fifo != NULL)
				trackList.at(i)->fifo->signalAbort();
		}
		avLogDebug(debugLevel, "Jump", 597, "Signalled to stop waiting");
		if (addNewEvent(AV_EVENT_JUMP, targetPts) >= 0)
			return 0;
		return -1;
	}

	avLogError(debugLevel, "Jump", 585, " Invalid state for Jump ");
	return -1;
}

int32_t AvCoreDemux::stop()
{
	if (stopFlag == 1)
		return 0;

	avAtomicStore32(&stopFlag, 1);

	for (uint32_t i = 0; i < trackList.count; i++) {
		if (trackList.at(i)->fifo != NULL)
			trackList.at(i)->fifo->signalAbort();
	}
	avLogDebug(debugLevel, "Stop", 621, " Stop signelled for Demux ");

	for (uint32_t j = 0; j < trackList.count; j++) {
		if (trackList.at(j)->fifo != NULL) {
			while (trackList.at(j)->fifo->getCount() > 0) {
				AvAccessUnit *au = trackList.at(j)->fifo->peekAu();
				if (au != NULL) {
					trackList.at(j)->fifo->popAndFreeAu(au);
					avMspaceFree(au);
				}
			}
		}
	}

	if (isRunning == 0)
		return 0;

	avAtomicStore32(&isRunning, 0);
	eventQueue.clear();
	sourceFilter->abortStreaming();

	SceUID tid = threadId;
	if (tid < 0 ||
	    sceKernelWaitThreadEnd(threadId, NULL, NULL) < 0 ||
	    sceKernelDeleteThread(tid) < 0) {
		avLogError(debugLevel, "Stop", 649, " Failed to Join Demux thread");
	}
	sourceFilter->resetCursors();
	return 0;
}

int32_t AvCoreDemux::shutdown()
{
	stop();

	for (uint32_t i = 0; i < trackList.count; i++)
		avMspaceFree(trackList.at(i));

	if (sourceFilter->shutdown() < 0) {
		avLogError(debugLevel, "Shutdown", 671, " Failed to Shutdown demux thread ");
		return -1;
	}

	trackList.clear();
	for (uint32_t i = 0; i < sourcePathList.count; i++)
		avMspaceFree(sourcePathList.at(i));
	sourcePathList.clear();
	return 0;
}

int32_t AvCoreDemux::setStreamFifo(uint32_t trackIndex, AvAuFifo *fifo)
{
	if (trackIndex >= trackList.count) {
		AvDemuxTrackEntry *entry = (AvDemuxTrackEntry *)avMspaceAlloc(1, sizeof(AvDemuxTrackEntry));
		if (entry == NULL)
			return -1;
		entry->trackIndex = trackIndex;
		entry->enabled = 0;
		entry->fifo = fifo;
		trackList.pushBack(entry);
	} else {
		trackList.at(trackIndex)->fifo = fifo;
	}

	if (fifo != NULL) {
		trackList.at(trackIndex)->enabled = 1;
		return sourceFilter->enableStream(trackIndex);
	}
	return 0;
}

int32_t AvCoreDemux::disableStream(uint32_t trackIndex)
{
	if (trackIndex < trackList.count)
		trackList.at(trackIndex)->enabled = 0;
	return sourceFilter->disableStream(trackIndex);
}

int32_t AvCoreDemux::getStreamCount()
{
	if (stopFlag == 1)
		return 0;
	return streamCount;
}

void AvCoreDemux::setLooping(uint8_t enable)
{
	loopEnabled = enable;
}

int32_t AvCoreDemux::setPlaybackMode(int32_t mode)
{
	if (isRunning == 0)
		return 0;

	if (stopFlag == 1) {
		avLogError(debugLevel, "SetPlaybackMode", 277, " Cannot start as Shutdown is already called ");
		return -1;
	}

	if (*stateMachine->getStatePtr() == AV_STATE_TRICKMODE ||
	    *stateMachine->getStatePtr() == AV_STATE_JUMP ||
	    *stateMachine->getStatePtr() == AV_STATE_PLAY ||
	    *stateMachine->getStatePtr() == AV_STATE_BUFFERING) {
		if (playbackMode == mode)
			return 0;
		if (addNewEvent(AV_EVENT_TRICKMODE, (int64_t)mode) >= 0)
			return 0;
		return -1;
	}

	return -1;
}

int32_t AvCoreDemux::getTrackOffset(uint32_t trackIndex)
{
	AvStreamDescriptor desc;
	if (sourceFilter->getStreamInfo(trackIndex, &desc) >= 0)
		return (int32_t)desc.bitRate;
	return -1;
}

int32_t AvCoreDemux::discardAu(int64_t pts)
{
	int64_t target = discardTargetPts;
	if (target == -1)
		return 0;

	int64_t diff = target - pts;
	if (diff < 0)
		diff = -diff;
	if (diff > 1000)
		return 1;

	avLogDebug(debugLevel, "DiscardAU", 333, " --------->  New PTS start:  %lld (%lld)", pts, pts / 90);
	avAtomicStoreS64(&discardTargetPts, -1);
	return 0;
}

int32_t AvCoreDemux::flushAllAUs(uint32_t trackIndex)
{
	if (trackList.at(trackIndex)->fifo != NULL) {
		AvDemuxTrackEntry *entry = trackList.at(trackIndex);
		while (entry->fifo->getCount() > 0) {
			AvAccessUnit *au = entry->fifo->peekAu();
			avLogDebug(debugLevel, "FlushAUs", 251, " : %d, Deallocate: 0x%x ", entry->fifo->getCount(), au);
			if (au == NULL)
				break;
			entry->fifo->popAndFreeAu(au);
			avMspaceFree(au);
		}
	}
	return 0;
}

int32_t AvCoreDemux::getSourceType()
{
	if (sourceFilter != NULL)
		return sourceFilter->getSourceType();
	return 0;
}
