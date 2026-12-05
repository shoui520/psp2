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
	AvCoreDemux *demux = (AvCoreDemux *)context;
	if (demux != NULL)
		demux->demuxThread();
}

int32_t AvCoreDemux::init(AvStateMachine *sm, AvController *ctrl, int32_t priority, int32_t dbgLevel)
{
	stopFlag = 0;
	eventPendingFlag = 0;
	threadId = -1;
	sourceFilter = NULL;
	debugLevel = dbgLevel;
	basePriority = (priority != 0) ? priority : 140;
	stateMachine = sm;
	controller = ctrl;
	playbackMode = AV_PLAYMODE_NORMAL;
	sourceStatus = 0;
	eofReached = 0;
	loopEnabled = 0;

	eventQueue.init();
	auFifoList.init();
	trackEnableList.init();
	sourcePathList.init();
	streamCount = 0;
	return 0;
}

int32_t AvCoreDemux::checkSource(const char *path, SceAvPlayerFileReplacement *fileOps, int32_t isRetry)
{
	(void)isRetry;
	if (path == NULL)
		return -1;

	const char *ext = sceClibStrrchr(path, '.');
	if (ext != NULL &&
	    sceClibStrncasecmp(ext, ".mp4", 4) != 0 &&
	    sceClibStrncasecmp(ext, ".m4v", 4) != 0 &&
	    sceClibStrncasecmp(ext, ".m4a", 4) != 0) {
		avLogWarn(debugLevel, "CheckSource", 164, "Non-standard file extension: %s", ext);
	}

	if (sourceFilter == NULL) {
		if (sceSysmoduleIsLoaded(SCE_SYSMODULE_MP4) != 0) {
			if (sceSysmoduleLoadModule(SCE_SYSMODULE_MP4) < 0) {
				avLogError(debugLevel, "CheckSource", 172, "Failed to load SceMp4 module");
				return -1;
			}
			g_avMp4Preloaded = 0;
		} else {
			g_avMp4Preloaded = 1;
		}

		void *mem = avMspaceAlloc(4, sizeof(AvMp4SourceFilter));
		sourceFilter = (mem != NULL) ? new (mem) AvMp4SourceFilter() : NULL;
		if (sourceFilter == NULL) {
			avLogError(debugLevel, "CheckSource", 180, "Failed to allocate AvMp4SourceFilter");
			return -1;
		}
	}

	if (sourceFilter->init(path, fileOps, debugLevel) < 0) {
		avLogError(debugLevel, "CheckSource", 188, "Failed to init source filter");
		return -1;
	}

	if (sourceFilter->open() < 0) {
		avLogError(debugLevel, "CheckSource", 194, "Failed to open source");
		return -1;
	}

	int32_t trackCount = sourceFilter->getStreamCount();
	if (trackCount <= 0) {
		avLogError(debugLevel, "CheckSource", 202, "No valid streams found in source");
		return -1;
	}

	streamCount = trackCount;
	char *pathBuf = (char *)avMspaceAlloc(1, 512);
	if (pathBuf != NULL) {
		sceClibSnprintf(pathBuf, 512, "%s", path);
		sourcePathList.pushBack(pathBuf);
	}
	if (isRetry == 1 && sourcePathList.count != 0) {
		char *lastPath = sourcePathList.at(sourcePathList.count - 1);
		if (sourceFilter->init(lastPath, fileOps, debugLevel) < 0)
			avLogError(debugLevel, "CheckSource", 66, "File doesnt exist");
	}

	for (int32_t i = 0; i < trackCount; i++) {
		AvAuFifo *nullFifo = NULL;
		auFifoList.pushBack(nullFifo);
		int32_t disabled = 0;
		trackEnableList.pushBack(disabled);
	}

	sourceStatus = 1;
	if (controller != NULL)
		controller->changeFlowState(AV_STATE_READY);
	return 0;
}

int32_t AvCoreDemux::start()
{
	avAtomicStore32(&stopFlag, 0);
	eofReached = 0;

	threadId = sceKernelCreateThread("avPlayer Demux",
	                                 (SceKernelThreadEntry)avThreadTrampoline,
	                                 basePriority + 7,
	                                 0x4000u,
	                                 0,
	                                 0,
	                                 NULL);
	if (threadId < 0) {
		avLogError(debugLevel, "Start", 242, "Failed to create Demux thread");
		return -1;
	}

	AvThreadStartArg startArg;
	startArg.entry = avDemuxThreadEntry;
	startArg.context = this;
	if (sceKernelStartThread(threadId, sizeof(startArg), &startArg) < 0) {
		sceKernelDeleteThread(threadId);
		threadId = -1;
		return -1;
	}
	return 0;
}

int32_t AvCoreDemux::addNewEvent(int32_t eventType, int64_t payload)
{
	AvEvent ev;
	ev.type = eventType;
	ev.reserved = 0;
	ev.payload = payload;
	eventQueue.pushBack(ev);
	avAtomicStore32(&eventPendingFlag, 1);
	return 0;
}

int32_t AvCoreDemux::processEvent()
{
	if (eventQueue.count == 0) {
		avAtomicStore32(&eventPendingFlag, 0);
		return 0;
	}

	AvEvent ev = eventQueue.at(0);
	eventQueue.eraseAt(0);
	if (eventQueue.count == 0)
		avAtomicStore32(&eventPendingFlag, 0);

	if (ev.type == AV_EVENT_JUMP) {
		flushAllAUs();
		int32_t seekResult = 0;
		uint64_t timeMs = (uint64_t)ev.payload / 90u;
		for (uint32_t i = 0; i < trackEnableList.count; i++) {
			if (trackEnableList.at(i) != 0 && sourceFilter != NULL) {
				if (sourceFilter->seekToTime(i, timeMs, (uint32_t)playbackMode) < 0)
					seekResult = -1;
			}
		}
		eofReached = 0;
		if (stateMachine != NULL)
			stateMachine->postAckEvent(AV_SENDER_DEMUX, AV_EVENT_JUMP, ev.payload, seekResult);
		return seekResult;
	}

	if (ev.type == AV_EVENT_TRICKMODE) {
		playbackMode = (int32_t)ev.payload;
		if (stateMachine != NULL)
			stateMachine->postAckEvent(AV_SENDER_DEMUX, AV_EVENT_TRICKMODE, ev.payload, 0);
		return 0;
	}

	return 0;
}

void AvCoreDemux::demuxThread()
{
	for (uint32_t i = 0; i < auFifoList.count; i++) {
		int32_t disabled = 0;
		trackEnableList.pushBack(disabled);
	}

	sourceStatus = 2;
	avLogDebug(debugLevel, "DemuxThread", 363, " Demux Thread started ");

	bool sentEofFlush = false;
	while (stopFlag == 0) {
		if (eventPendingFlag != 0 || eventQueue.count != 0) {
			if (processEvent() == 0)
				avLogDebug(debugLevel, "DemuxThread", 369, "Processed an Event");
			continue;
		}

		if (stateMachine != NULL) {
			uint8_t curState = *stateMachine->getStatePtr();
			if (curState == AV_STATE_JUMP || curState == AV_STATE_TRICKMODE) {
				sceKernelDelayThread(1000);
				continue;
			}
		}

		if (sourceFilter == NULL || eofReached != 0) {
			sceKernelDelayThread(5000);
			continue;
		}

		AvAccessUnit *au = (AvAccessUnit *)avMspaceAlloc(1, sizeof(AvAccessUnit));
		if (au == NULL) {
			sceKernelDelayThread(100);
			continue;
		}

		int32_t readRet = sourceFilter->readAccessUnit(0, au);
		if (readRet < 0) {
			avMspaceFree(au);
			if (stateMachine != NULL)
				stateMachine->setState(AV_STATE_EOF);
			avLogError(debugLevel, "DemuxThread", 454,
			           " %d, Failure retrieving next AU. Mode %d ", readRet, playbackMode);
			for (uint32_t i = 0; i < auFifoList.count; i++) {
				if (auFifoList.at(i) != NULL) {
					int32_t auCnt = auFifoList.at(i)->getCount();
					avLogDebug(debugLevel, "DemuxThread", 457,
					           "Stream %d AUs count: %d ", i, auCnt);
				}
			}
			break;
		}

		if (readRet > 0 || au->isEof != 0) {
			avMspaceFree(au);
			if (loopEnabled != 0 || (controller != NULL && controller->loopingEnabled != 0)) {
				for (uint32_t i = 0; i < trackEnableList.count; i++) {
					if (trackEnableList.at(i) != 0 && sourceFilter != NULL)
						sourceFilter->seekToTime(i, 0, AV_PLAYMODE_NORMAL);
				}
				for (uint32_t i = 0; i < auFifoList.count; i++) {
					if (auFifoList.at(i) != NULL) {
						AvAccessUnit *marker = (AvAccessUnit *)avMspaceAlloc(1, sizeof(AvAccessUnit));
						if (marker != NULL) {
							marker->isLoopBoundary = 1;
							marker->size = 8;
							marker->buffer = (uint8_t *)auFifoList.at(i)->allocateAu(marker->size);
							if (marker->buffer != NULL)
								auFifoList.at(i)->pushAu(marker);
							else
								avMspaceFree(marker);
						}
					}
				}
				continue;
			}

			if (playbackMode == AV_PLAYMODE_NORMAL) {
				sourceStatus = 5;
				if (!sentEofFlush) {
					for (uint32_t i = 0; i < auFifoList.count; i++) {
						if (auFifoList.at(i) != NULL) {
							AvAccessUnit *eofAu = (AvAccessUnit *)avMspaceAlloc(1, sizeof(AvAccessUnit));
							if (eofAu != NULL) {
								eofAu->isEof = 1;
								eofAu->size = 8;
								eofAu->buffer = (uint8_t *)auFifoList.at(i)->allocateAu(eofAu->size);
								if (eofAu->buffer != NULL)
									auFifoList.at(i)->pushAu(eofAu);
								else
									avMspaceFree(eofAu);
							}
						}
					}
					sentEofFlush = true;
				}
				int32_t remainingAus = 0;
				for (uint32_t i = 0; i < auFifoList.count; i++) {
					if (auFifoList.at(i) != NULL)
						remainingAus += auFifoList.at(i)->getCount();
				}
				if (remainingAus == 0) {
					eofReached = 1;
					if (controller != NULL)
						controller->changeFlowState(AV_STATE_EOF);
				}
				sceKernelDelayThread(1000);
				continue;
			}
		}

		uint32_t track = au->trackIndex;
		if (track < auFifoList.count && trackEnableList.at(track) != 0 && auFifoList.at(track) != NULL) {
			while (stopFlag == 0 && auFifoList.at(track)->isBufferFull())
				sceKernelDelayThread(1000);
			if (stopFlag == 0 && au->size > 0) {
				au->buffer = (uint8_t *)auFifoList.at(track)->allocateAu(au->size);
				if (au->buffer != NULL)
					auFifoList.at(track)->pushAu(au);
				else
					avMspaceFree(au);
			} else {
				avMspaceFree(au);
			}
		} else {
			avMspaceFree(au);
		}
		sceKernelDelayThread(100);
	}

	avLogDebug(debugLevel, "DemuxThread", 390, "Demux thread exiting");
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
}

int32_t AvCoreDemux::jump(int64_t targetPts)
{
	if (stateMachine == NULL)
		return -1;

	int8_t curState = (int8_t)*stateMachine->getStatePtr();
	if (curState != AV_STATE_JUMP && curState != AV_STATE_TRICKMODE) {
		avLogError(debugLevel, "Jump", 585, " Invalid state for Jump ");
		return -1;
	}

	for (uint32_t i = 0; i < auFifoList.count; i++) {
		if (auFifoList.at(i) != NULL)
			auFifoList.at(i)->signalAbort();
	}
	avLogDebug(debugLevel, "Jump", 597, "Signalled to stop waiting");
	return (addNewEvent(AV_EVENT_JUMP, targetPts) >= 0) ? 0 : -1;
}

int32_t AvCoreDemux::stop()
{
	if (stopFlag == 1)
		return 0;

	avAtomicStore32(&stopFlag, 1);
	for (uint32_t i = 0; i < auFifoList.count; i++) {
		if (auFifoList.at(i) != NULL)
			auFifoList.at(i)->signalAbort();
	}
	avLogDebug(debugLevel, "Stop", 621, " Stop signelled for Demux ");

	for (uint32_t i = 0; i < auFifoList.count; i++) {
		if (auFifoList.at(i) != NULL) {
			while (auFifoList.at(i)->getCount() > 0) {
				AvAccessUnit *au = auFifoList.at(i)->peekAu();
				if (au != NULL) {
					auFifoList.at(i)->popAndFreeAu(au);
					avMspaceFree(au);
				}
			}
		}
	}

	eventQueue.clear();
	if (sourceFilter != NULL)
		sourceFilter->resetState();
	if (threadId < 0 ||
	    sceKernelWaitThreadEnd(threadId, NULL, NULL) < 0 ||
	    sceKernelDeleteThread(threadId) < 0) {
		avLogError(debugLevel, "Stop", 649, " Failed to Join Demux thread");
	}
	threadId = -1;
	if (sourceFilter != NULL)
		sourceFilter->close();
	return 0;
}

int32_t AvCoreDemux::shutdown()
{
	stop();
	for (uint32_t i = 0; i < auFifoList.count; i++) {
		AvAuFifo *fifo = auFifoList.at(i);
		avMspaceFree(fifo);
	}
	if (sourceFilter != NULL && sourceFilter->shutdown() >= 0) {
		auFifoList.clear();
		for (uint32_t i = 0; i < sourcePathList.count; i++) {
			char *pathBuf = sourcePathList.at(i);
			avMspaceFree(pathBuf);
		}
		sourcePathList.clear();
		trackEnableList.clear();
		delete sourceFilter;
		sourceFilter = NULL;
	}
	return 0;
}

int32_t AvCoreDemux::getStreamCount()
{
	if (sourceStatus == 1)
		return 0;
	return streamCount;
}

void AvCoreDemux::setLooping(uint8_t enable)
{
	loopEnabled = enable;
}

int32_t AvCoreDemux::setStreamFifo(uint32_t trackIndex, AvAuFifo *fifo)
{
	if (trackIndex >= auFifoList.count)
		return -1;
	auFifoList.at(trackIndex) = fifo;
	trackEnableList.at(trackIndex) = (fifo != NULL) ? 1 : 0;
	if (sourceFilter != NULL)
		sourceFilter->enableStream(trackIndex, (fifo != NULL) ? 1 : 0);
	return 0;
}

int32_t AvCoreDemux::disableStream(uint32_t trackIndex)
{
	if (trackIndex >= trackEnableList.count)
		return -1;
	trackEnableList.at(trackIndex) = 0;
	if (sourceFilter != NULL)
		sourceFilter->enableStream(trackIndex, 0);
	return 0;
}

int32_t AvCoreDemux::setPlaybackMode(int32_t mode)
{
	return addNewEvent(AV_EVENT_TRICKMODE, (int64_t)mode);
}

int32_t AvCoreDemux::getTrackOffset(uint32_t trackIndex)
{
	uint32_t offset = 0;
	if (sourceFilter != NULL && sourceFilter->getTrackOffset(trackIndex, &offset) >= 0)
		return (int32_t)offset;
	return 0;
}

int32_t AvCoreDemux::getSourceType()
{
	if (sourceFilter == NULL)
		return -1;
	return sourceFilter->getSourceType();
}

int32_t AvCoreDemux::discardAu(uint32_t trackIndex)
{
	if (trackIndex >= auFifoList.count)
		return -1;
	AvAuFifo *fifo = auFifoList.at(trackIndex);
	if (fifo == NULL)
		return -1;
	AvAccessUnit *au = fifo->peekAu();
	if (au != NULL) {
		fifo->popAndFreeAu(au);
		avMspaceFree(au);
	}
	return 0;
}

int32_t AvCoreDemux::flushAllAUs()
{
	for (uint32_t i = 0; i < auFifoList.count; i++) {
		AvAuFifo *fifo = auFifoList.at(i);
		if (fifo != NULL)
			fifo->flush(::operator delete);
	}
	return 0;
}

int32_t AvCoreDemux::getEnabledStreamCount()
{
	int32_t enabledCount = 0;
	for (uint32_t i = 0; i < auFifoList.count; i++) {
		if (auFifoList.at(i) != NULL)
			enabledCount++;
	}
	return enabledCount;
}
