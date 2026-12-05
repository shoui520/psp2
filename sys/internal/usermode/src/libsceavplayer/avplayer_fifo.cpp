#include "avplayer_internal.h"

static inline int32_t avCreateSyncMutex(SceUID *outMutex, const char *name)
{
	if (outMutex == NULL)
		return -1;
	*outMutex = sceKernelCreateMutex(name, 0x2000u, 0, NULL);
	return (*outMutex < 0) ? -1 : 0;
}

/* AvAuFifo implementation */
int32_t AvAuFifo::init(uint32_t size, void *buffer, const char *name)
{
	SceKernelLwMutexOptParam opt;
	sceClibMemset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);

	if (sceKernelCreateLwMutex(&criticalLock, name, 0, 0, &opt) < 0) {
		avLogError(debugLevel, "Init", 16, " Cannot Create AU Critical");
		return -1;
	}

	if (avCreateSyncMutex(&condMutex, name) < 0) {
		avLogError(debugLevel, "Init", 21, " Cannot Create AU Mutex");
		return -1;
	}

	condVar = sceKernelCreateCond(name, 0x2000u, condMutex, NULL);
	if (condVar < 0) {
		avLogError(debugLevel, "Init", 26, " Cannot Create AU Mutex Condition");
		return -1;
	}

	mspace = sceClibMspaceCreate(buffer, size);
	if (mspace == NULL) {
		avLogError(debugLevel, "Init", 32, " Failed to allocate memory: 0x%x [%d] ", buffer, size);
		return -1;
	}

	avAtomicStore32(&isActive, 1u);
	return 0;
}

void *AvAuFifo::allocateAu(uint32_t size)
{
	if (isActive == 0) {
		avLogError(debugLevel, "GetBufferSpace", 43, " AU FIFO is not active");
		return NULL;
	}
	if (size == 0) {
		avLogError(debugLevel, "GetBufferSpace", 47, " Buffer req with size %d ", 0);
		return NULL;
	}

	SceSize aligned = (size + 3u) & ~3u;
	while (1) {
		void *mem = sceClibMspaceMalloc(mspace, aligned);
		if (mem != NULL)
			return mem;
		if (abortFlag == 1)
			return NULL;
		if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
			return NULL;
		isFull = 1;
		int32_t waitRet = sceKernelWaitCond(condVar, NULL);
		uint32_t active = isActive;
		isFull = 0;
		if (waitRet < 0)
			return NULL;
		if (active == 0)
			return NULL;
		if (sceKernelUnlockMutex(condMutex, 1) < 0)
			return NULL;
	}
}

int32_t AvAuFifo::pushAu(AvAccessUnit *au)
{
	if (isActive == 0)
		return 0;
	if (sceKernelLockLwMutex(&criticalLock, 1, NULL) < 0)
		return -1;
	if (isActive != 0) {
		queue.pushBack(au);
		if (sceKernelUnlockLwMutex(&criticalLock, 1) < 0)
			return -1;
	} else {
		if (sceKernelUnlockLwMutex(&criticalLock, 1) < 0)
			return -1;
	}
	return 0;
}

AvAccessUnit *AvAuFifo::peekAu()
{
	AvAccessUnit *front = NULL;
	if (isActive == 0 || queue.count < 1 || sceKernelLockLwMutex(&criticalLock, 1, NULL) < 0)
		return front;
	if (queue.count != 0)
		front = queue.at(0);
	if (sceKernelUnlockLwMutex(&criticalLock, 1) < 0)
		return NULL;
	return front;
}

int32_t AvAuFifo::popAndFreeAu(AvAccessUnit *au)
{
	if (isActive == 0)
		return 0;
	if (condMutex == 0 || au->buffer == NULL || queue.count == 0)
		return -1;
	if (sceKernelLockLwMutex(&criticalLock, 1, NULL) < 0)
		return -1;
	if (isActive != 0) {
		if (au->buffer != NULL) {
			sceClibMspaceFree(mspace, au->buffer);
			au->buffer = NULL;
		}
		queue.erase(queue.begin());
		if (sceKernelUnlockLwMutex(&criticalLock, 1) < 0)
			return -1;
		if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
			return -1;
		if (sceKernelSignalCond(condVar) < 0)
			return -1;
		if (sceKernelUnlockMutex(condMutex, 1) < 0)
			return -1;
	} else {
		if (sceKernelUnlockLwMutex(&criticalLock, 1) < 0)
			return -1;
	}
	return 0;
}

int32_t AvAuFifo::flush(void (*freeFunc)(void *))
{
	if (queue.count == 0)
		return 0;
	if (sceKernelLockLwMutex(&criticalLock, 1, NULL) < 0)
		return -1;
	while (queue.count != 0) {
		AvAccessUnit *front = queue.at(0);
		if (front->buffer != NULL) {
			sceClibMspaceFree(mspace, front->buffer);
			front->buffer = NULL;
			freeFunc(front);
		}
		queue.erase(queue.begin());
	}
	sceKernelUnlockLwMutex(&criticalLock, 1);
	return 0;
}

bool AvAuFifo::isEmptyReady()
{
	return isActive != 0 && queue.count == 0;
}

int32_t AvAuFifo::getCount()
{
	if (isActive == 0)
		return 0;
	int32_t cnt = (int32_t)queue.count;
	if (cnt != 0)
		return cnt;
	if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return -1;
	if (sceKernelSignalCond(condVar) < 0)
		return -1;
	if (sceKernelUnlockMutex(condMutex, 1) < 0)
		return -1;
	return cnt;
}

int32_t AvAuFifo::destroy()
{
	avAtomicStore32(&isActive, 0u);
	if (sceKernelDeleteLwMutex(&criticalLock) < 0) {
		avLogError(debugLevel, "Finalize", 274, " Cannot Destroy AU Critical");
		return -1;
	}
	if (sceKernelDeleteCond(condVar) < 0) {
		avLogError(debugLevel, "Finalize", 280, " Cannot Destroy AU Condition");
		return -1;
	}
	if (sceKernelDeleteMutex(condMutex) < 0) {
		avLogError(debugLevel, "Finalize", 286, " Cannot Destroy AU Mutex");
		return -1;
	}
	return 0;
}

int32_t AvAuFifo::signalAbort()
{
	avAtomicStore32(&abortFlag, 1u);
	if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return -1;
	if (sceKernelSignalCond(condVar) < 0)
		return -1;
	if (sceKernelUnlockMutex(condMutex, 1) < 0)
		return -1;
	return 0;
}

int32_t AvAuFifo::clearAbort()
{
	avAtomicStore32(&abortFlag, 0u);
	return 0;
}

int32_t AvAuFifo::isBufferFull()
{
	return (int32_t)isFull;
}

/* AvBaseClock implementation */
int32_t AvBaseClock::initBaseClock()
{
	avAtomicStore32(&clockMode, 0u);
	return 0;
}

int32_t AvBaseClock::updateVideoPts(uint64_t pts)
{
	videoSysTime = (int64_t)(sceKernelGetProcessTimeWide() / 100ULL);
	videoPts10k = (int64_t)(pts / 9ULL);
	return 0;
}

int32_t AvBaseClock::updateAudioPts(uint64_t pts)
{
	int64_t sysTime = (int64_t)(sceKernelGetProcessTimeWide() / 100ULL);
	int64_t audioPts = (int64_t)(pts / 9ULL);
	avAtomicStoreS64(&audioSysTime, sysTime);
	avAtomicStoreS64(&audioPts10k, audioPts);
	avAtomicStoreS64(&audioBaseOffset, sysTime - audioPts);
	return 0;
}

uint64_t AvBaseClock::getVideoPts()
{
	int64_t pts = videoPts10k;
	if (pts >= 0)
		return (uint64_t)(9LL * pts);
	return 0;
}

uint64_t AvBaseClock::getAudioPts()
{
	int64_t pts = audioPts10k;
	if (pts >= 0)
		return (uint64_t)(9LL * pts);
	return 0;
}

int32_t AvBaseClock::evaluateVideoSync()
{
	if (audioBaseOffset == -1 || videoPts10k == -1)
		return AV_CLOCK_NO_AUDIO;

	int64_t now10k = (int64_t)(sceKernelGetProcessTimeWide() / 100ULL);
	int32_t speed = (int32_t)playbackSpeed;
	int64_t vPts = videoPts10k;

	if (speed == 100) {
		int64_t diff = 2 * now10k - (vPts + videoSysTime + audioBaseOffset);
		if (normalResumeFlag != 0) {
			if (diff < -6900)
				return AV_CLOCK_WAIT;
			normalResumeFlag = 0;
		}
		if (diff > 2800)
			return AV_CLOCK_AUDIO_AHEAD;
		if (diff < -6900)
			return AV_CLOCK_DROP_LATE;
		return (diff < 200) ? AV_CLOCK_WAIT : AV_CLOCK_SHOW_NOW;
	} else {
		int64_t deltaPts = vPts - trickStartPts10k;
		int64_t speedFactor = (int64_t)speed / 100LL;
		int64_t diff = (now10k - trickStartSysTime) - (deltaPts / speedFactor);
		if (diff > 2800)
			return AV_CLOCK_AUDIO_AHEAD;
		if (diff < -6900)
			return AV_CLOCK_WAIT;
		return (diff < 200) ? AV_CLOCK_WAIT : AV_CLOCK_SHOW_NOW;
	}
}

int32_t AvBaseClock::setPlaybackSpeed(int32_t speed)
{
	if (speed == 0)
		return -1;
	if (speed == 100) {
		avAtomicStore32(&playbackSpeed, 100u);
		int64_t vPts = videoPts10k;
		int64_t vSys = videoSysTime;
		normalResumeFlag = 1;
		audioPts10k = vPts;
		audioSysTime = vSys;
		avAtomicStoreS64(&audioBaseOffset, vSys - vPts);
	} else {
		int64_t now10k = (int64_t)(sceKernelGetProcessTimeWide() / 100ULL);
		avAtomicStoreS64(&trickStartSysTime, now10k);
		avAtomicStoreS64(&trickStartPts10k, videoPts10k);
		avAtomicStore32(&playbackSpeed, (uint32_t)speed);
		normalResumeFlag = 0;
	}
	return 0;
}

int32_t AvBaseClock::resumeClock()
{
	int64_t sys1 = (int64_t)(sceKernelGetProcessTimeWide() / 100ULL);
	uint64_t raw2 = sceKernelGetProcessTimeWide();
	avAtomicStoreS64(&audioSysTime, sys1);
	avAtomicStoreS64(&audioBaseOffset, sys1 - audioPts10k);
	int64_t sys2 = (int64_t)(raw2 / 100ULL);
	avAtomicStoreS64(&videoSysTime, sys2);
	return 0;
}

int32_t AvBaseClock::resetClock()
{
	audioBaseOffset = -1;
	videoPts10k = -1;
	videoSysTime = 0;
	audioSysTime = 0;
	audioPts10k = 0;
	trickStartPts10k = 0;
	trickStartSysTime = 0;
	normalResumeFlag = 0;
	clockMode = 0;
	playbackSpeed = 100u;
	return 0;
}

int64_t AvBaseClock::getCurrentMediaTime90k()
{
	return 9LL * audioPts10k;
}

int32_t AvBaseClock::getPlaybackSpeed()
{
	return (int32_t)playbackSpeed;
}

int64_t AvBaseClock::getCurrentMediaTimeMs()
{
	uint64_t nowUs = sceKernelGetProcessTimeWide();
	return 9LL * (audioPts10k + (int64_t)(nowUs / 100ULL) - audioSysTime);
}

/* AvOutputFifo implementation */
int32_t AvOutputFifo::init(uint32_t totalSize, uint32_t frameSize, uint32_t maxSlots, void *buffer, const char *name, int32_t dbgLevel)
{
	debugLevel = dbgLevel;
	if (totalSize == 0 || frameSize == 0 || maxSlots == 0 || buffer == NULL || name == NULL)
		return -1;

	slotSize = frameSize;
	slotCount = totalSize / frameSize;
	poolBase = (uint8_t *)buffer;
	maxHoldCount = maxSlots;

	if (avCreateSyncMutex(&condMutex, name) < 0)
		return -1;

	condVar = sceKernelCreateCond(name, 0x2000u, condMutex, NULL);
	if (condVar < 0) {
		sceKernelDeleteMutex(condMutex);
		return -1;
	}

	avAtomicStore32(&isActive, 1u);
	slotUsedFlags = (uint8_t *)avMspaceAlloc(1, slotCount);
	sceClibMemset(slotUsedFlags, 0, slotCount);
	avLogDebug(debugLevel, "Init", 46, "Created OutputFifo with %d, framesize: %d, memBuf ", totalSize, frameSize);
	return 0;
}

uint8_t *AvOutputFifo::acquireBuffer(uint32_t *outIndex)
{
	if (isActive == 0 || sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return NULL;

	uint32_t totalQueued = readyQueue.count + freeQueue.count;
	while (totalQueued >= slotCount) {
		if (abortFlag == 1) {
			sceKernelUnlockMutex(condMutex, 1);
			return NULL;
		}
		uint32_t timeout = 1000;
		isFull = 1;
		if (sceKernelWaitCond(condVar, &timeout) < 0) {
			sceKernelUnlockMutex(condMutex, 1);
			return NULL;
		}
	}

	int32_t found = -1;
	*outIndex = 0xFFFFFFFFu;
	for (uint32_t i = 0; i < slotCount; i++) {
		if (slotUsedFlags[i] == 0) {
			*outIndex = i;
			found = (int32_t)i;
			break;
		}
	}

	if (found < 0 || (uint32_t)found >= slotCount) {
		sceKernelUnlockMutex(condMutex, 1);
		return NULL;
	}

	isFull = 0;
	if (sceKernelUnlockMutex(condMutex, 1) < 0 || abortFlag == 1)
		return NULL;

	return poolBase + (*outIndex * slotSize);
}

int32_t AvOutputFifo::pushFrame(AvDecodedFrame *frame)
{
	if (isActive == 0)
		return 0;
	if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return -1;

	uint32_t slot = frame->slotIndex;
	slotUsedFlags[slot] = 1;
	readyQueue.pushBack(frame);

	if (sceKernelUnlockMutex(condMutex, 1) < 0)
		return -1;
	if (slot >= slotCount)
		return -1;

	uint32_t nextIdx = (writeIndex + 1u) % slotCount;
	avAtomicStore32(&writeIndex, nextIdx);
	avAtomicIncS32(&inUseCount);
	return 0;
}

AvDecodedFrame *AvOutputFifo::peekOrPopReady(uint8_t popFlag)
{
	if (readyQueue.count < 1 || isActive == 0)
		return NULL;
	if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return NULL;

	AvDecodedFrame *result = NULL;
	if (popFlag == 1) {
		if (readyQueue.count != 0) {
			AvDecodedFrame *front = readyQueue.at(0);
			if (front != NULL) {
				freeQueue.pushBack(front);
				readyQueue.erase(readyQueue.begin());
			}
		}
		if (freeQueue.count != 0)
			result = freeQueue.at(freeQueue.count - 1);
	} else if (readyQueue.count != 0) {
		result = readyQueue.at(0);
	}

	if (sceKernelUnlockMutex(condMutex, 1) < 0)
		return NULL;
	return result;
}

AvDecodedFrame *AvOutputFifo::popReadyNoWait()
{
	if (isActive == 0)
		return NULL;
	if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return NULL;

	if (readyQueue.count != 0) {
		AvDecodedFrame *front = readyQueue.at(0);
		if (front != NULL) {
			freeQueue.pushBack(front);
			readyQueue.erase(readyQueue.begin());
		}
	}

	AvDecodedFrame *result = NULL;
	if (freeQueue.count != 0)
		result = freeQueue.at(freeQueue.count - 1);

	if (sceKernelUnlockMutex(condMutex, 1) < 0)
		return NULL;
	return result;
}

AvDecodedFrame *AvOutputFifo::popReady()
{
	if (readyQueue.count < 1 || isActive == 0)
		return NULL;
	if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return NULL;

	AvDecodedFrame *front = NULL;
	if (readyQueue.count != 0) {
		front = readyQueue.at(0);
		slotUsedFlags[front->slotIndex] = 0;
		readyQueue.erase(readyQueue.begin());
		avAtomicDecS32(&inUseCount);
	}

	if (sceKernelSignalCond(condVar) < 0) {
		sceKernelUnlockMutex(condMutex, 1);
		return NULL;
	}
	if (sceKernelUnlockMutex(condMutex, 1) < 0)
		return NULL;
	return front;
}

AvDecodedFrame *AvOutputFifo::releaseOldest(uint8_t forceFlag)
{
	if (isActive == 0)
		return NULL;
	if (condMutex == 0 || condVar == 0 || freeQueue.count == 0)
		return NULL;
	if (sceKernelLockMutex(condMutex, 1, NULL) < 0)
		return NULL;

	if (freeQueue.count < maxHoldCount && forceFlag == 0) {
		sceKernelUnlockMutex(condMutex, 1);
		return NULL;
	}

	AvDecodedFrame *oldest = freeQueue.at(0);
	slotUsedFlags[oldest->slotIndex] = 0;
	freeQueue.erase(freeQueue.begin());
	avAtomicDecS32(&inUseCount);

	if (sceKernelSignalCond(condVar) < 0) {
		sceKernelUnlockMutex(condMutex, 1);
		return NULL;
	}
	if (sceKernelUnlockMutex(condMutex, 1) < 0)
		return NULL;
	return oldest;
}

bool AvOutputFifo::isLow()
{
	if (isActive == 0)
		return true;
	return inUseCount < 2;
}

int32_t AvOutputFifo::getReadyCount()
{
	return (isActive != 0) ? (int32_t)inUseCount : -1;
}

int32_t AvOutputFifo::destroy()
{
	avAtomicStore32(&isActive, 0u);
	if (sceKernelDeleteCond(condVar) < 0)
		return -1;
	condVar = 0;
	if (sceKernelDeleteMutex(condMutex) < 0)
		return -1;
	if (slotUsedFlags != NULL) {
		avMspaceFree(slotUsedFlags);
		slotUsedFlags = NULL;
	}
	condMutex = 0;
	return 0;
}

int32_t AvOutputFifo::signalAbort()
{
	avLogDebug(debugLevel, "StopWaiting", 371, " Signalled...");
	avAtomicStore32(&abortFlag, 1u);
	if (sceKernelLockMutex(condMutex, 1, NULL) >= 0) {
		if (sceKernelSignalCond(condVar) < 0) {
			sceKernelUnlockMutex(condMutex, 1);
			return 0;
		}
		sceKernelUnlockMutex(condMutex, 1);
	}
	return 0;
}

int32_t AvOutputFifo::clearAbort()
{
	avLogDebug(debugLevel, "ContinueWaiting", 392, " Signalled...");
	avAtomicStore32(&abortFlag, 0u);
	return 0;
}

int32_t AvOutputFifo::isBufferFull()
{
	return (int32_t)isFull;
}
