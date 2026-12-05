#include "avplayer_internal.h"

void avLogWarn(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...)
{
	if (level == SCE_AVPLAYER_DBG_WARNINGS || level == SCE_AVPLAYER_DBG_ALL) {
		char buffer[256];
		va_list args;
		va_start(args, fmt);
		int32_t prefixLen = sceClibSnprintf(buffer, sizeof(buffer), "W/ %s [%u]: ", funcName, line);
		if (prefixLen < 255)
			sceClibVsnprintf(&buffer[prefixLen], sizeof(buffer) - (SceSize)prefixLen, fmt, args);
		va_end(args);
		sceClibPrintf("%s\n", buffer);
	}
}

static void avDecodeThreadEntry(void *context)
{
	((AvCoreDecoder *)context)->decodeThread(0);
}

void AvCoreDecoder::decodeThreadEntry(void *context)
{
	AvCoreDecoder *core = (AvCoreDecoder *)context;
	core->decodeThread(core->highFrameRateFlag);
}

int32_t AvCoreDecoder::flushInputAUs()
{
	if (inputFifo != NULL) {
		while (inputFifo->getCount() > 0) {
			AvAccessUnit *au = inputFifo->peekAu();
			if (au == NULL)
				break;
			inputFifo->popAndFreeAu(au);
			avMspaceFree(au);
		}
	}
	return 0;
}

void AvCoreDecoder::setInputAndDecoder(AvAuFifo *inFifo, AvDecoder *dec, AvOutputFifo *outFifo, AvStateMachine *sm)
{
	if (inFifo != NULL && dec != NULL && outFifo != NULL &&
	    (inputFifo != inFifo || decoder != dec || outputFifo != outFifo)) {
		if (sceKernelLockMutex(lockMutex, 1, NULL) < 0)
			avLogWarn(debugLevel, "Init", 33, "Decode Thread Mutex Lock Failed");

		if (inputFifo != NULL) {
			while (inputFifo->getCount() > 0) {
				AvAccessUnit *au = inputFifo->peekAu();
				if (au == NULL)
					break;
				inputFifo->popAndFreeAu(au);
				avMspaceFree(au);
			}
		}

		inputFifo = inFifo;
		outputFifo = outFifo;
		stateMachine = sm;
		decoder = dec;

		if (sceKernelUnlockMutex(lockMutex, 1) < 0)
			avLogWarn(debugLevel, "Init", 45, "Decode Thread Mutex Lock Failed");
	}
}

int32_t AvCoreDecoder::initDecoder(AvStreamDescriptor *desc, SceAvPlayerMemAllocator *alloc, int32_t dbgLevel)
{
	debugLevel = dbgLevel;
	if (inputFifo == NULL || decoder == NULL || outputFifo == NULL)
		return -1;
	decoder->debugLevel = dbgLevel;
	decoder->memAlloc = alloc;
	int32_t ret = decoder->init(desc);
	decoderState = 1;
	return ret;
}

int32_t AvCoreDecoder::startVideo(int32_t priority, const char *threadName, uint8_t highFps)
{
	if (decoder == NULL)
		return -1;

	avAtomicStore32(&stopFlag, 0u);
	decoder->start();

	SceUID tid = sceKernelCreateThread(threadName,
	                                   (SceKernelThreadEntry)avThreadTrampoline,
	                                   priority,
	                                   0x4000u,
	                                   0,
	                                   0,
	                                   NULL);
	if (tid < 0) {
		avLogError(debugLevel, "StartV", 494, " Failed to start Video Decoder Thread");
		return -1;
	}
	threadId = tid;

	AvThreadStartArg startArg;
	startArg.entry = AvCoreDecoder::decodeThreadEntry;
	startArg.context = this;
	if (sceKernelStartThread(tid, sizeof(startArg), &startArg) < 0) {
		avLogError(debugLevel, "StartV", 494, " Failed to start Video Decoder Thread");
		return -1;
	}
	highFrameRateFlag = highFps;
	return 0;
}

int32_t AvCoreDecoder::startAudio(int32_t priority, const char *threadName)
{
	if (decoder == NULL)
		return -1;

	avAtomicStore32(&stopFlag, 0u);
	decoder->start();

	SceUID tid = sceKernelCreateThread(threadName,
	                                   (SceKernelThreadEntry)avThreadTrampoline,
	                                   priority,
	                                   0x4000u,
	                                   0,
	                                   0,
	                                   NULL);
	if (tid < 0) {
		avLogError(debugLevel, "StartA", 519, " Failed to start Audio Decoder Thread");
		return -1;
	}
	threadId = tid;

	AvThreadStartArg startArg;
	startArg.entry = avDecodeThreadEntry;
	startArg.context = this;
	if (sceKernelStartThread(tid, sizeof(startArg), &startArg) < 0) {
		avLogError(debugLevel, "StartA", 519, " Failed to start Audio Decoder Thread");
		return -1;
	}
	return 0;
}

int32_t AvCoreDecoder::addNewEvent(int32_t eventType, int64_t payload)
{
	if (*stateMachine->getStatePtr() == AV_STATE_STOP ||
	    *stateMachine->getStatePtr() == AV_STATE_EOF ||
	    *stateMachine->getStatePtr() == AV_STATE_EOF_PAUSE ||
	    (int8_t)*stateMachine->getStatePtr() == AV_STATE_ERROR ||
	    *stateMachine->getStatePtr() == AV_STATE_TRANSITION ||
	    *stateMachine->getStatePtr() == AV_STATE_READY) {
		avLogError(debugLevel, "AddNewEvent", 78,
		           "Event cannot be handled in this state: %d ",
		           (int8_t)*stateMachine->getStatePtr());
		return -1;
	}

	AvEvent ev;
	ev.type = eventType;
	ev.payload = payload;
	eventQueue.pushBack(ev);
	avLogDebug(debugLevel, "AddNewEvent", 85, " New event: %d  added to Q", eventType);
	return 0;
}

int32_t AvCoreDecoder::processEvent()
{
	if (eventQueue.count == 0)
		return -1;

	AvEvent ev = eventQueue.at(0);
	int32_t evType = ev.type;
	if (evType == AV_EVENT_RESET || evType == AV_EVENT_JUMP) {
		avLogDebug(debugLevel, "ProcessEvent", 100, "Processing RESET event of Decoder");
		while (outputFifo->getReadyCount() > 0) {
			AvDecodedFrame *frame = outputFifo->popReady();
			if (frame == NULL)
				break;
			avLogWarn(debugLevel, "ProcessEvent", 105,
			          "Releasing OutputFrame: 0x%x, timeStamp: %lld ",
			          frame->buffer, (int64_t)(frame->pts / 90ULL));
			avMspaceFree(frame);
		}
		while (outputFifo->getReadyCount() > 1) {
			AvDecodedFrame *frame = outputFifo->releaseOldest(1);
			if (frame == NULL)
				break;
			avLogWarn(debugLevel, "ProcessEvent", 116,
			          "Releasing OutputFrame: 0x%x, timeStamp: %lld ",
			          frame->buffer, (int64_t)(frame->pts / 90ULL));
			avMspaceFree(frame);
		}

		avAtomicStore32(&eventPendingFlag, 0u);
		outputFifo->clearAbort();

		AvDecodedFrame *flushFrame = (AvDecodedFrame *)avMspaceAlloc(1, sizeof(AvDecodedFrame));
		if (flushFrame != NULL) {
			flushFrame->buffer = NULL;
			flushFrame->pts = 0;
			flushFrame->resetFlag = 0;
			uint32_t slotIdx = 0xFFFFFFFFu;
			flushFrame->buffer = outputFifo->acquireBuffer(&slotIdx);
			if (flushFrame->buffer != NULL)
				decoder->flushOutput(flushFrame);
			avMspaceFree(flushFrame);
		}

		inputFifo->flush(::operator delete);
		stateMachine->postAckEvent(AV_SENDER_DECODER, evType, ev.payload, 0);
	} else if (evType == 3) {
		avLogDebug(debugLevel, "ProcessEvent", 151, "Processing STOP event of Decoder");
	} else if (evType == AV_EVENT_TRICKMODE) {
		avLogDebug(debugLevel, "ProcessEvent", 155, "Processing TRICKSPEED event of Decoder");
	} else {
		avLogDebug(debugLevel, "ProcessEvent", 159, "Cannot process this event: %d ", evType);
	}

	eventQueue.erase(eventQueue.begin());
	return 0;
}

void AvCoreDecoder::decodeThread(uint8_t highFps)
{
	decoderState = 2;

	if (highFps == 0) {
		while (stopFlag == 0) {
			if (eventQueue.count != 0) {
				processEvent();
				continue;
			}
			if (*stateMachine->getStatePtr() == AV_STATE_JUMP ||
			    *stateMachine->getStatePtr() == AV_STATE_TRICKMODE) {
				sceKernelDelayThread(1000);
				continue;
			}

			if (sceKernelLockMutex(lockMutex, 1, NULL) < 0)
				avLogWarn(debugLevel, "DecodeThread", 359, "Decode Thread Mutex Lock Failed");

			if (inputFifo == NULL)
				break;

			if (inputFifo->getCount() <= 0 || eventPendingFlag != 0) {
				sceKernelDelayThread(30);
				if (sceKernelUnlockMutex(lockMutex, 1) < 0)
					avLogWarn(debugLevel, "DecodeThread", 468, "Decode Thread Mutex Lock Failed");
				continue;
			}

			AvDecodedFrame *frame = (AvDecodedFrame *)avMspaceAlloc(1, sizeof(AvDecodedFrame));
			if (frame == NULL) {
				if (sceKernelUnlockMutex(lockMutex, 1) < 0)
					avLogWarn(debugLevel, "DecodeThread", 369, "Decode Thread Mutex Lock Failed");
				sceKernelDelayThread(100);
				continue;
			}

			frame->buffer = NULL;
			frame->pts = 0;
			frame->resetFlag = 0;

			uint32_t slotIdx = 0xFFFFFFFFu;
			frame->buffer = outputFifo->acquireBuffer(&slotIdx);
			frame->slotIndex = (uint8_t)slotIdx;
			avAtomicStore32(&decodeMode, 1u);

			AvAccessUnit *au = inputFifo->peekAu();
			if (stopFlag == 0 && eventPendingFlag == 0 &&
			    frame->buffer != NULL && au != NULL && au->buffer != NULL) {
				int32_t framesOut = 999;
				bool skipFree = false;
				while (stopFlag == 0 && eventPendingFlag == 0 && framesOut > 1) {
					if (au->isEmpty != 0) {
						framesOut = decoder->flushFrames(frame, playbackMode);
						if (framesOut <= 0)
							au->isConsumed = 1;
						avLogDebug(debugLevel, "DecodeThread", 396,
						           " Reached: %lld , Frames: %d ",
						           (int64_t)(frame->pts / 90ULL), framesOut);
					} else if (au->sampleFlags != 0) {
						framesOut = decoder->flushFrames(frame, playbackMode);
						if (framesOut <= 0) {
							au->isConsumed = 1;
							framesOut = decoder->decode(au, frame, playbackMode);
						}
						if (frame == NULL) {
							skipFree = true;
							break;
						}
						if (frame->resetFlag != 0) {
							avLogDebug(debugLevel, "DecodeThread", 408,
							           " Reset(%d) Frame: input[%lld] output[%lld], %d, Id: %d",
							           frame->resetFlag,
							           (int64_t)(au->pts / 90ULL),
							           (int64_t)(frame->pts / 90ULL),
							           framesOut, (int32_t)frame->slotIndex);
						}
					} else {
						au->isConsumed = 1;
						framesOut = decoder->decode(au, frame, playbackMode);
					}

					if (framesOut <= 0) {
						avMspaceFree(frame);
						frame = NULL;
						if (framesOut < 0)
							stateMachine->postUserEvent(AV_EVENT_ERROR, framesOut);
					} else {
						outputFifo->pushFrame(frame);
						frame = NULL;
						if (framesOut > 1) {
							frame = (AvDecodedFrame *)avMspaceAlloc(1, sizeof(AvDecodedFrame));
							frame->buffer = NULL;
							frame->pts = 0;
							if (eventPendingFlag == 1)
								break;
							frame->buffer = outputFifo->acquireBuffer(&slotIdx);
							frame->slotIndex = (uint8_t)slotIdx;
						}
					}
				}

				if (!skipFree && frame != NULL)
					avMspaceFree(frame);
				if (stopFlag == 0 && eventPendingFlag == 0 && au->isConsumed == 1) {
					inputFifo->popAndFreeAu(au);
					avMspaceFree(au);
				}
				avAtomicStore32(&decodeMode, 0u);
			} else {
				avMspaceFree(frame);
				avAtomicStore32(&decodeMode, 0u);
			}

			if (sceKernelUnlockMutex(lockMutex, 1) < 0)
				avLogWarn(debugLevel, "DecodeThread", 468, "Decode Thread Mutex Lock Failed");
		}
	} else {
		uint8_t fieldToggle = 0;
		while (stopFlag == 0) {
			if (eventQueue.count != 0) {
				processEvent();
				continue;
			}
			if (*stateMachine->getStatePtr() == AV_STATE_JUMP ||
			    *stateMachine->getStatePtr() == AV_STATE_TRICKMODE) {
				sceKernelDelayThread(1000);
				continue;
			}

			if (sceKernelLockMutex(lockMutex, 1, NULL) < 0)
				avLogWarn(debugLevel, "DecodeThread", 245, "Decode Thread Mutex Lock Failed");

			if (inputFifo == NULL)
				break;

			if (inputFifo->getCount() <= 0 || eventPendingFlag != 0) {
				if (sceKernelUnlockMutex(lockMutex, 1) < 0)
					avLogWarn(debugLevel, "DecodeThread", 341, "Decode Thread Mutex Lock Failed");
				sceKernelDelayThread(30);
				continue;
			}

			AvDecodedFrame *frame = (AvDecodedFrame *)avMspaceAlloc(1, sizeof(AvDecodedFrame));
			frame->buffer = NULL;
			frame->resetFlag = 0;
			frame->pts = 0;

			uint32_t slotIdx = 0xFFFFFFFFu;
			frame->buffer = outputFifo->acquireBuffer(&slotIdx);
			frame->slotIndex = (uint8_t)slotIdx;
			avAtomicStore32(&decodeMode, 1u);

			AvAccessUnit *au = inputFifo->peekAu();
			if (stopFlag == 0 && eventPendingFlag == 0 &&
			    frame->buffer != NULL && au != NULL && au->buffer != NULL) {
				int32_t framesOut = 999;
				while (stopFlag == 0 && eventPendingFlag == 0 && framesOut > 1 && frame != NULL) {
					au->isConsumed = 1;
					uint8_t *baseBuf = frame->buffer;
					if (fieldToggle != 0) {
						if (frame->heightOrSize >= 1080u)
							frame->buffer = baseBuf + 8640000;
						else
							frame->buffer = baseBuf + 3840000;
					}
					framesOut = decoder->decode(au, frame, playbackMode);
					frame->buffer = baseBuf;
					if (framesOut <= 0) {
						avMspaceFree(frame);
						frame = NULL;
					} else {
						fieldToggle ^= 1u;
						if (framesOut > 1) {
							if (eventPendingFlag == 1)
								break;
							frame->buffer = outputFifo->acquireBuffer(&slotIdx);
							frame->slotIndex = (uint8_t)slotIdx;
						}
					}
				}
				if (stopFlag == 0 && eventPendingFlag == 0 && au->buffer != NULL && au->isConsumed == 1) {
					inputFifo->popAndFreeAu(au);
					avMspaceFree(au);
				}
				avAtomicStore32(&decodeMode, 0u);
			} else {
				avMspaceFree(frame);
				avAtomicStore32(&decodeMode, 0u);
			}

			if (sceKernelUnlockMutex(lockMutex, 1) < 0)
				avLogWarn(debugLevel, "DecodeThread", 337, "Decode Thread Mutex Lock Failed");
		}
	}

	avLogDebug(debugLevel, "DecodeThread", 472, " Decode Thread Closed");
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
}

int32_t AvCoreDecoder::reset()
{
	avAtomicStore32(&eventPendingFlag, 1u);
	outputFifo->signalAbort();
	avLogDebug(debugLevel, "Reset", 554, "Event added to decoder Q to process");
	if (addNewEvent(AV_EVENT_RESET, 0) < 0)
		return -1;
	avLogDebug(debugLevel, "Reset", 600, "Decoder Reset ");
	return 0;
}

int32_t AvCoreDecoder::stop()
{
	if (stopFlag == 1)
		return 0;

	avAtomicStore32(&stopFlag, 1u);
	avLogDebug(debugLevel, "Stop", 633, " Decoder Stop called ");
	outputFifo->signalAbort();

	SceUID tid = threadId;
	if (tid != 0 &&
	    (tid < 0 ||
	     sceKernelWaitThreadEnd(threadId, NULL, NULL) < 0 ||
	     sceKernelDeleteThread(tid) < 0)) {
		avLogError(debugLevel, "Stop", 642, " Cannot Join Thread ");
	}

	decoder->stop();

	while (outputFifo->getReadyCount() > 0) {
		outputFifo->peekOrPopReady(1);
		AvDecodedFrame *oldFrame = outputFifo->releaseOldest(1);
		if (oldFrame != NULL)
			avMspaceFree(oldFrame);
	}
	for (;;) {
		AvDecodedFrame *leftover = outputFifo->popReady();
		if (leftover == NULL)
			break;
		avMspaceFree(leftover);
	}

	eventQueue.clear();

	AvDecodedFrame *flushFrame = (AvDecodedFrame *)avMspaceAlloc(1, sizeof(AvDecodedFrame));
	flushFrame->buffer = NULL;
	flushFrame->resetFlag = 0;
	flushFrame->pts = 0;
	uint32_t flushSlotIndex = 0xFFFFFFFFu;
	flushFrame->buffer = outputFifo->acquireBuffer(&flushSlotIndex);
	if (decoder->flushOutput(flushFrame) < 0)
		avLogWarn(debugLevel, "Stop", 685, " Output frame flush failure");
	avMspaceFree(flushFrame);

	outputFifo->clearAbort();
	return 0;
}

int32_t AvCoreDecoder::shutdown()
{
	avLogDebug(debugLevel, "Shutdown", 699, " Decoder Shutdown called ");
	if (decoder == NULL)
		return -1;
	stop();
	if (decoder->shutdown() < 0)
		avLogError(debugLevel, "Shutdown", 708, " Cannot ShutDown decoder ");
	if (outputFifo->destroy() < 0)
		avLogError(debugLevel, "Shutdown", 713, " Failed to Finalize Target(Output) buffers ");
	return 0;
}

int32_t AvCoreDecoder::jump(int64_t targetPts)
{
	avAtomicStore32(&eventPendingFlag, 1u);
	outputFifo->signalAbort();
	avLogDebug(debugLevel, "Jump", 612, "Event added to decoder Q to process");
	return (addNewEvent(AV_EVENT_JUMP, targetPts) >= 0) ? 0 : -1;
}

int32_t AvCoreDecoder::setPlaybackMode(int32_t mode)
{
	playbackMode = mode;
	return 0;
}

int32_t AvCoreDecoder::getDiscardInformation(int64_t pts)
{
	int64_t target = (int64_t)discardUntilPts;
	if (target == -1LL)
		return 0;
	int64_t delta = target - pts;
	if (delta < 0)
		delta = pts - target;
	if (delta > 1000)
		return 1;
	avLogDebug(debugLevel, "GetDiscardInformation", 204, " --------->  New PTS start:  %lld (%lld) ", pts, pts / 90LL);
	avAtomicStore64(&discardUntilPts, 0xFFFFFFFFFFFFFFFFULL);
	return 0;
}

int32_t AvCoreDecoder::setDiscardTarget(uint64_t targetPts)
{
	if ((int64_t)discardUntilPts != -1LL)
		return 0;
	avAtomicStore64(&discardUntilPts, targetPts);
	return 1;
}

int32_t AvCoreDecoder::flushTillNextSyncSample()
{
	avLogDebug(debugLevel, "FlushTillNextSyncSample", 527, "Flushing AUs till next sync Sample");
	while (inputFifo->getCount() > 0) {
		AvAccessUnit *au = inputFifo->peekAu();
		if (au == NULL)
			break;
		if (au->isSyncSample == 1) {
			avLogWarn(debugLevel, "FlushTillNextSyncSample", 534, "Found a Sync sample to refresh");
			return 0;
		}
		inputFifo->popAndFreeAu(au);
		avMspaceFree(au);
	}
	return 0;
}
