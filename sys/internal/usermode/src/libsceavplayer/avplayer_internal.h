#ifndef SCE_AVPLAYER_INTERNAL_H
#define SCE_AVPLAYER_INTERNAL_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceavplayer.h>
#include <videodec.h>
#include <avcdec.h>
#include <audiodec.h>
#include <kernel/threadmgr.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *SceClibMspace;

SceClibMspace sceClibMspaceCreate(void *memblock, SceSize size);
void sceClibMspaceDestroy(SceClibMspace mspace);
void *sceClibMspaceMalloc(SceClibMspace mspace, SceSize size);
void sceClibMspaceFree(SceClibMspace mspace, void *ptr);

void *sceClibMemcpy_safe(void *dst, const void *src, SceSize len);
void *sceClibMemset(void *dst, int ch, SceSize len);
int sceClibMemcmp(const void *lhs, const void *rhs, SceSize len);
int sceClibStrncasecmp(const char *lhs, const char *rhs, SceSize len);
char *sceClibStrrchr(const char *src, int ch);
int sceClibSnprintf(char *dst, SceSize maxLen, const char *fmt, ...);
int sceClibVsnprintf(char *dst, SceSize maxLen, const char *fmt, va_list args);
int sceClibPrintf(const char *fmt, ...);

#define SCE_O_RDONLY  0x0001
#define SCE_SEEK_SET  0
#define SCE_SEEK_END  2

SceUID sceIoOpen(const char *file, int flags, SceMode mode);
int sceIoClose(SceUID fd);
int sceIoPread(SceUID fd, void *data, SceSize size, SceOff offset);
SceOff sceIoLseek(SceUID fd, SceOff offset, int whence);

SceUInt64 sceKernelGetProcessTimeWide(void);

#define SCE_SYSMODULE_MP4 0x002D

typedef struct SceAvPlayerFrameInfoEx {
	uint8_t *pData;
	uint8_t reserved[4];
	uint64_t timeStamp;
	SceAvPlayerStreamDetails details;
	uint32_t unused;
	uint32_t cropLeftOffset;
	uint32_t cropRightOffset;
	uint32_t cropTopOffset;
	uint32_t cropBottomOffset;
} SceAvPlayerFrameInfoEx;

bool sceAvPlayerGetVideoDataEx(SceAvPlayerHandle h, SceAvPlayerFrameInfoEx *videoInfo);

/* Imported SceSysmodule functions */
int32_t sceSysmoduleLoadModule(uint16_t id);
int32_t sceSysmoduleUnloadModule(uint16_t id);
int32_t sceSysmoduleIsLoaded(uint16_t id);

/* Imported SceCodecEngineUser functions */
SceUID sceCodecEngineOpenUnmapMemBlock(void *memBlock, SceSize size);
int32_t sceCodecEngineCloseUnmapMemBlock(SceUID uid);
SceUIntVAddr sceCodecEngineAllocMemoryFromUnmapMemBlock(SceUID uid, SceSize size, SceSize align);
int32_t sceCodecEngineFreeMemoryFromUnmapMemBlock(SceUID uid, SceUIntVAddr addr);

/* Imported SceThreadmgr / SceThreadmgrCoredumpTime functions */
int32_t SceThreadmgrCoredumpTime_sceKernelExitThread(int32_t status);

/* Imported SceMp4 functions */
void *SceMp4_05474AF0(const char *uri, void *fileOps, void *memAlloc, void *demuxMem, uint32_t demuxMemSize, int32_t priority, int32_t debugLevel);
int32_t SceMp4_30E49E4D(void *demux, int32_t *outStreamCount, int64_t *outDuration100us);
int32_t SceMp4_920623C8(void *demux);
int32_t SceMp4_7B4832FE(void *demux, void *sampleBuf);
int32_t SceMp4_D5B26179(void *demux, uint32_t trackIndex, void *streamDesc);
int32_t SceMp4_609E57AD(void *demux, uint32_t trackIndex, int32_t enable);
int32_t SceMp4_40351E1A(void *demux);
int32_t SceMp4_20A01112(void *demux, void *sampleOut);
int32_t SceMp4_32A15788(void *demux, void *sampleOut);
int32_t SceMp4_40C64DC0(void *demux, void *sampleOut);
int32_t SceMp4_D092A066(void *demux, void *dst);
int32_t SceMp4_96676BA0(void *demux, int64_t targetTicks90k);
uint64_t SceMp4_A7C09746(uint64_t ticks90k);
uint64_t SceMp4_6B69F900(uint64_t time100us);
int32_t SceMp4_94E1305D(void *demux);
int32_t SceMp4_EFE299C9(void *demux, void *arg);
int32_t SceMp4_A870587F(void *demux, int32_t idx, void *arg);
void SceMp4_D2871F1C(void *demux);
void SceMp4_CB91CEBC(void *demux);
void SceMp4_C05DFF01(void *demux);

#ifdef __cplusplus
}
#endif

/* Internal core states (SCE_MVPCORE_STATE_*) */
enum AvCoreState {
	AV_STATE_ERROR        = -1,
	AV_STATE_UNINIT       = 0,
	AV_STATE_INIT         = 1,
	AV_STATE_OPENING      = 2,
	AV_STATE_READY        = 3,
	AV_STATE_PLAY         = 4,
	AV_STATE_STOP         = 5,
	AV_STATE_EOF          = 6,
	AV_STATE_PAUSE        = 7,
	AV_STATE_EOF_PAUSE    = 8,
	AV_STATE_JUMP         = 9,
	AV_STATE_TRICKMODE    = 10,
	AV_STATE_SEEK_DONE    = 11,
	AV_STATE_BUFFERING    = 12,
	AV_STATE_TRANSITION   = 13,
	AV_STATE_JUMP_PAUSE   = 16
};

/* Internal playback modes */
enum AvPlaybackMode {
	AV_PLAYMODE_NORMAL    = 1,
	AV_PLAYMODE_SLOW      = 2,
	AV_PLAYMODE_FF        = 3,
	AV_PLAYMODE_RW        = 4
};

/* Internal event types */
enum AvInternalEventType {
	AV_EVENT_RESET            = 4,
	AV_EVENT_JUMP             = 5,
	AV_EVENT_TRICKMODE        = 6,
	AV_EVENT_JUMP_DONE_WARN   = 7,
	AV_EVENT_GET_VIDEO_PTS    = 10,
	AV_EVENT_GET_AUDIO_PTS    = 11,
	AV_EVENT_DROP_VIDEO_FRAME = 14,
	AV_EVENT_CHECK_BUFFERING  = 20,
	AV_EVENT_CHANGE_STATE     = 21,
	AV_EVENT_SEND_WARNING     = 22,
	AV_EVENT_THUMBNAIL_DONE   = 30,
	AV_EVENT_CHECK_SOURCE     = 40,
	AV_EVENT_ERROR            = 255
};

/* Event sender / routing phase */
enum AvEventSender {
	AV_SENDER_DEMUX   = 1,
	AV_SENDER_DECODER = 2,
	AV_SENDER_MONITOR = 3
};

/* Base clock sync decision */
enum AvClockSyncResult {
	AV_CLOCK_SHOW_NOW     = 0,
	AV_CLOCK_WAIT         = 1,
	AV_CLOCK_DROP_LATE    = 2,
	AV_CLOCK_AUDIO_AHEAD  = 3,
	AV_CLOCK_NO_AUDIO     = 4
};

/* Atomic store helpers using SNC ARMv7 LDREX/STREX intrinsics */
static inline void avAtomicStore32(volatile uint32_t *target, uint32_t value)
{
	do {
		(void)__builtin_ldrex((volatile unsigned int *)target);
	} while (__builtin_strex(value, (volatile unsigned int *)target) != 0);
}

static inline void avAtomicStore8(volatile uint8_t *target, uint8_t value)
{
	do {
		(void)__builtin_ldrex((volatile unsigned char *)target);
	} while (__builtin_strex(value, (volatile unsigned char *)target) != 0);
}

static inline void avAtomicStore64(volatile uint64_t *target, uint64_t value)
{
	do {
		(void)__builtin_ldrexd((volatile unsigned long long *)target);
	} while (__builtin_strexd(value, (volatile unsigned long long *)target) != 0);
}

static inline void avAtomicStoreS64(volatile int64_t *target, int64_t value)
{
	do {
		(void)__builtin_ldrexd((volatile unsigned long long *)target);
	} while (__builtin_strexd((unsigned long long)value, (volatile unsigned long long *)target) != 0);
}

static inline int32_t avAtomicIncS32(volatile int32_t *target)
{
	int32_t val;
	do {
		val = (int32_t)__builtin_ldrex((volatile unsigned int *)target);
	} while (__builtin_strex((unsigned int)(val + 1), (volatile unsigned int *)target) != 0);
	return val;
}

static inline int32_t avAtomicDecS32(volatile int32_t *target)
{
	int32_t val;
	do {
		val = (int32_t)__builtin_ldrex((volatile unsigned int *)target);
	} while (__builtin_strex((unsigned int)(val - 1), (volatile unsigned int *)target) != 0);
	return val;
}

/* Global mspace allocator and logging (avplayer_api.cpp) */
extern SceClibMspace g_avCoreMspace;
extern SceAvPlayerMemAllocator *g_avActiveMemAlloc;
extern uint8_t g_avMp4Preloaded;

int32_t avMspaceInit(SceSize size, void *memblock);
void avMspaceDestroy();
void *avMspaceAlloc(uint32_t alignment, SceSize size);
void *operator new(size_t size, void *placement);
void operator delete(void *ptr) throw();

static inline void avMspaceFree(void *ptr)
{
	::operator delete(ptr);
}

void avLogDebug(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...);
void avLogError(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...);
void avLogInfo(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...);
void avLogWarn(int32_t level, const char *funcName, uint32_t line, const char *fmt, ...);

/* Thread trampoline */
struct AvThreadStartArg {
	void (*entry)(void *context);
	void *context;
};

int32_t avThreadTrampoline(SceSize argSize, void *argBlock);

/* Generic doubly-linked list matching Sony's 0Stl_Handler_Mutex container */
template <typename T>
struct AvListNode {
	AvListNode<T> *prev;
	T value;
	AvListNode<T> *next;

	T &getValueAt(uint32_t curIdx, uint32_t targetIdx)
	{
		if (curIdx != targetIdx)
			return next->getValueAt(curIdx + 1, targetIdx);
		return value;
	}

	AvListNode<T> *findPrev(AvListNode<T> *target)
	{
		if (target == this)
			return prev;
		return next->findPrev(target);
	}

	AvListNode<T> *findNode(T *valPtr)
	{
		if (&value == valPtr)
			return this;
		AvListNode<T> *found = next->findNode(valPtr);
		if (found == next)
			next = NULL;
		return found;
	}
};

template <typename T>
struct AvList;

template <typename T>
struct AvListIterator {
	AvList<T> *owner;
	AvListNode<T> *node;
	uint32_t index;
};

template <typename T>
struct AvList {
	AvListNode<T> *head;
	AvListNode<T> *tail;
	uint32_t count;
	uint32_t byteSize;
	uint32_t ownIterators;
	AvListIterator<T> *beginIter;
	AvListIterator<T> *endIter;
	AvListNode<T> *sentinel;
	SceKernelLwMutexWork mutex;

	void init()
	{
		head = NULL;
		tail = NULL;
		count = 0;
		byteSize = 0;
		ownIterators = 0;
		beginIter = NULL;
		endIter = NULL;
		SceKernelLwMutexOptParam opt;
		sceClibMemset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		sceKernelCreateLwMutex(&mutex, "0Stl_Handler_Mutex ", 0, 0, &opt);
		T emptyValue;
		sceClibMemset(&emptyValue, 0, sizeof(emptyValue));
		AvListNode<T> *node = (AvListNode<T> *)avMspaceAlloc(8, sizeof(AvListNode<T>));
		if (node != NULL) {
			node->prev = NULL;
			node->next = NULL;
			sceClibMemcpy_safe(&node->value, &emptyValue, sizeof(T));
		}
		sentinel = node;
	}

	void destroyMembers()
	{
		if (ownIterators == 0) {
			if (beginIter != NULL)
				avMspaceFree(beginIter);
			if (endIter != NULL)
				avMspaceFree(endIter);
			if (sentinel != NULL)
				avMspaceFree(sentinel);
		}
		sceKernelDeleteLwMutex(&mutex);
	}

	void destroy()
	{
		clear();
		destroyMembers();
	}

	void pushBack(const T &item)
	{
		sceKernelLockLwMutex(&mutex, 1, NULL);
		AvListNode<T> *node = (AvListNode<T> *)avMspaceAlloc(8, sizeof(AvListNode<T>));
		if (node != NULL) {
			node->prev = NULL;
			node->next = NULL;
			sceClibMemcpy_safe(&node->value, &item, sizeof(T));
		}
		if (tail != NULL) {
			tail->next = node;
			node->prev = tail;
		} else {
			head = node;
		}
		tail = node;
		count++;
		byteSize += sizeof(AvListNode<T>);
		sceKernelUnlockLwMutex(&mutex, 1);
	}

	void popBack()
	{
		sceKernelLockLwMutex(&mutex, 1, NULL);
		if (count != 0 && tail != NULL) {
			AvListNode<T> *victim = tail;
			AvListNode<T> *prevNode = victim->findPrev(victim);
			if (prevNode != NULL)
				prevNode->next = NULL;
			avMspaceFree(victim);
			tail = prevNode;
			count--;
			byteSize -= sizeof(AvListNode<T>);
		}
		sceKernelUnlockLwMutex(&mutex, 1);
	}

	AvListIterator<T> *begin()
	{
		if (beginIter == NULL) {
			AvListIterator<T> *it = (AvListIterator<T> *)avMspaceAlloc(8, sizeof(AvListIterator<T>));
			if (it != NULL) {
				it->owner = NULL;
				it->node = NULL;
				it->index = 0;
			}
			beginIter = it;
		}
		beginIter->owner = this;
		beginIter->node = head;
		beginIter->index = 0;
		return beginIter;
	}

	void erase(AvListIterator<T> *iter)
	{
		sceKernelLockLwMutex(&mutex, 1, NULL);
		T *valPtr;
		if (iter->owner != NULL && iter->index < iter->owner->count)
			valPtr = &iter->owner->at(iter->index);
		else
			valPtr = &iter->owner->sentinel->getValueAt(0, 0);
		if (count != 0 && head != NULL) {
			AvListNode<T> *cur = head->findNode(valPtr);
			if (cur != NULL) {
				AvListNode<T> *nextNode = cur->next;
				AvListNode<T> *prevNode = cur->findPrev(cur);
				if (cur == head) {
					head = nextNode;
					if (nextNode != NULL)
						nextNode->prev = NULL;
					if (count == 2)
						tail = nextNode;
				} else if (prevNode != NULL) {
					prevNode->next = nextNode;
				}
				if (nextNode == NULL)
					tail = prevNode;
				avMspaceFree(cur);
				count--;
				byteSize -= sizeof(AvListNode<T>);
			}
		}
		sceKernelUnlockLwMutex(&mutex, 1);
	}

	void eraseAt(uint32_t index)
	{
		sceKernelLockLwMutex(&mutex, 1, NULL);
		if (count != 0 && head != NULL && index < count) {
			T *valPtr = &at(index);
			AvListNode<T> *cur = head->findNode(valPtr);
			if (cur != NULL) {
				AvListNode<T> *prevNode = head->findPrev(cur);
				AvListNode<T> *nextNode = cur->next;
				if (cur == head) {
					head = nextNode;
					if (nextNode != NULL)
						nextNode->prev = NULL;
					if (count == 2)
						tail = nextNode;
				} else if (prevNode != NULL) {
					prevNode->next = nextNode;
				}
				if (nextNode != NULL)
					nextNode->prev = prevNode;
				else
					tail = prevNode;
				avMspaceFree(cur);
				count--;
				byteSize -= sizeof(AvListNode<T>);
			}
		}
		sceKernelUnlockLwMutex(&mutex, 1);
	}

	void clear()
	{
		while (count != 0)
			popBack();
	}

	T &at(uint32_t index) const
	{
		if (index >= count)
			return sentinel->getValueAt(0, 0);
		return head->getValueAt(0, index);
	}
};

/* Core event structures */
struct AvEvent {
	int32_t type;
	uint32_t reserved;
	int64_t payload;
};

struct AvAckEvent {
	int32_t sender;
	uint32_t reserved;
	int32_t eventType;
	uint32_t reservedEvent;
	int64_t timeStamp;
	int32_t status;
	uint32_t reservedStatus;
};

/* Stream descriptor (136 bytes, matches SceMp4 stream info) */
struct AvStreamDescriptor {
	int32_t streamType;
	uint32_t trackId;
	uint32_t codecFourcc;
	uint32_t codecProfile;
	uint64_t duration;
	uint64_t startTime;
	uint32_t bitRate;
	uint32_t maxBitRate;
	uint32_t timeScale;
	uint32_t sampleCount;
	uint32_t maxAuSize;
	uint32_t avgAuSize;
	uint32_t flags;
	uint32_t encryptionType;
	uint8_t extraConfig[8];
	uint8_t languageCode[4];
	uint16_t channelCount;
	uint16_t bitsPerSample;
	uint32_t sampleRate;
	uint32_t samplesPerFrame;
	uint32_t audioObjectType;
	uint32_t audioReserved;
	uint32_t width;
	uint32_t height;
	uint32_t cropLeft;
	uint8_t maxRefFrames;
	uint8_t maxDecFrames;
	uint16_t avcProfile;
	uint16_t frameRateNum;
	uint16_t frameRateDen;
	uint32_t videoReserved;
	int64_t aspectRatioScaled;
	uint8_t fontSize;
	uint8_t textFlags[7];
};

/* Access unit descriptor (56 bytes) */
struct AvAccessUnit {
	uint8_t trackIndex;
	uint8_t isVideo;
	uint8_t reservedTrack[2];
	uint32_t size;
	uint8_t isSyncSample;
	uint8_t reservedSync[7];
	uint64_t pts;
	uint64_t dts;
	uint32_t duration;
	uint32_t sampleFlags;
	uint8_t isEof;
	uint8_t isEmpty;
	uint8_t isLoopBoundary;
	uint8_t reservedFlags[5];
	uint8_t *buffer;
	uint8_t isConsumed;
	uint8_t consumedPad[3];
};

/* Decoded output frame descriptor (56 bytes) */
struct AvDecodedFrame {
	uint8_t *buffer;
	uint32_t bufferIndex;
	uint64_t pts;
	uint32_t resetFlag;
	uint32_t width;
	uint32_t heightOrSize;
	uint32_t cropLeftOrReadOffset;
	uint32_t cropRightOffset;
	uint32_t cropTopOffset;
	uint32_t cropBottomOffset;
	uint32_t reservedTail[2];
	uint8_t slotIndex;
	uint8_t slotPad[3];
};

/* Forward declarations */
class AvAuFifo;
class AvOutputFifo;
class AvBaseClock;
class AvStateMachine;
class AvSourceFilter;
class AvDecoder;
class AvCoreDecoder;
class AvCoreDemux;
class AvController;

/* Stream slot owned by AvController (32 bytes) */
struct AvStreamSlot {
	uint8_t enabled;
	uint8_t active;
	uint8_t reserved[2];
	AvStreamDescriptor *descriptor;
	AvCoreDecoder *coreDecoder;
	AvAuFifo *auFifo;
	void *auBufferMem;
	AvOutputFifo *outputFifo;
	AvDecodedFrame *currentFrame;
	void *outputBufferMem;
};

/* AvAuFifo (136 bytes) */
class AvAuFifo {
public:
	AvList<AvAccessUnit *> queue;
	volatile uint32_t isActive;
	uint32_t activePad;
	SceClibMspace mspace;
	uint32_t mspacePad;
	SceKernelLwMutexWork criticalLock;
	SceUID condVar;
	SceUID condMutex;
	volatile uint32_t abortFlag;
	uint8_t isFull;
	uint8_t reservedPad[3];
	int32_t debugLevel;
	uint32_t debugPad;

	int32_t init(uint32_t size, void *buffer, const char *name);
	void *allocateAu(uint32_t size);
	int32_t pushAu(AvAccessUnit *au);
	AvAccessUnit *peekAu();
	int32_t popAndFreeAu(AvAccessUnit *au);
	int32_t flush(void (*freeFunc)(void *));
	int32_t getCount();
	int32_t destroy();
	int32_t isBufferFull();
	int32_t signalAbort();
	int32_t clearAbort();
	bool isEmptyReady();
};

/* AvBaseClock (72 bytes) */
class AvBaseClock {
public:
	volatile int64_t audioBaseOffset;
	volatile int64_t videoSysTime;
	int64_t videoPts10k;
	volatile int64_t audioSysTime;
	volatile int64_t audioPts10k;
	volatile int64_t trickStartPts10k;
	volatile int64_t trickStartSysTime;
	volatile uint32_t playbackSpeed;
	volatile uint32_t clockMode;
	uint8_t normalResumeFlag;
	uint8_t reservedPad[3];

	int32_t initBaseClock();
	int32_t updateVideoPts(uint64_t pts);
	int32_t updateAudioPts(uint64_t pts);
	uint64_t getVideoPts();
	uint64_t getAudioPts();
	int32_t evaluateVideoSync();
	int32_t setPlaybackSpeed(int32_t speed);
	int32_t resumeClock();
	int32_t resetClock();
	int64_t getCurrentMediaTime90k();
	int32_t getPlaybackSpeed();
	int64_t getCurrentMediaTimeMs();
};

/* AvOutputFifo (184 bytes) */
class AvOutputFifo {
public:
	AvList<AvDecodedFrame *> readyQueue;
	AvList<AvDecodedFrame *> freeQueue;
	uint8_t *poolBase;
	uint32_t slotCount;
	uint32_t slotCountPad;
	volatile uint32_t writeIndex;
	volatile int32_t inUseCount;
	uint32_t slotSize;
	volatile uint32_t isActive;
	uint32_t maxHoldCount;
	volatile uint32_t abortFlag;
	uint8_t isFull;
	uint8_t reservedPad[3];
	uint8_t *slotUsedFlags;
	SceUID condVar;
	SceUID condMutex;
	int32_t debugLevel;

	int32_t init(uint32_t totalSize, uint32_t frameSize, uint32_t maxSlots, void *buffer, const char *name, int32_t dbgLevel);
	uint8_t *acquireBuffer(uint32_t *outIndex);
	int32_t pushFrame(AvDecodedFrame *frame);
	AvDecodedFrame *peekOrPopReady(uint8_t popFlag);
	AvDecodedFrame *popReadyNoWait();
	AvDecodedFrame *popReady();
	AvDecodedFrame *releaseOldest(uint8_t forceFlag);
	int32_t getReadyCount();
	int32_t destroy();
	int32_t signalAbort();
	int32_t clearAbort();
	int32_t isBufferFull();
	bool isLow();
};

/* MP4 demuxer sample descriptor (56 bytes = 0x38) */
struct AvMp4DemuxSample {
	uint8_t *data;
	int32_t capacity;
	int32_t size;
	int32_t reserved;
	int64_t pts;
	int64_t dts;
	int64_t duration;
	int32_t isKeyFrame;
	int32_t trackIndex;
	uint8_t isVideo;
	uint8_t samplePad[7];
};

/* MP4 memory replacement struct (12 bytes) */
struct AvMp4MemReplacement {
	void *objectPointer;
	SceAvPlayerAllocate allocate;
	SceAvPlayerDeallocate deallocate;
};

/* AvSourceFilter base class (virtual interface, 28 bytes) */
class AvSourceFilter {
public:
	SceAvPlayerFileReplacement *fileOpsPtr;
	SceAvPlayerMemAllocator *memAllocPtr;
	int32_t debugLevel;
	void *demuxHeapMem;
	uint32_t demuxHeapSize;
	int32_t playbackMode;

	virtual ~AvSourceFilter();
	virtual int32_t verifyURI(const char *uri, int32_t priority);
	virtual int32_t init();
	virtual int32_t shutdown();
	virtual int32_t getStreamInfo(uint32_t trackIndex, AvStreamDescriptor *outDesc);
	virtual int32_t enableStream(uint32_t trackIndex);
	virtual int32_t disableStream(uint32_t trackIndex);
	virtual int32_t resetCursors();
	virtual int32_t getNextAuInfo(AvAccessUnit *outAu);
	virtual int32_t copySampleData(void *dst);
	virtual int32_t discardSample();
	virtual int32_t seekToTime(int64_t targetTicks90k);
	virtual int64_t convertTicksToSec(uint64_t ticks90k);
	virtual int64_t convertTime100usToTicks(uint64_t time100us);
	virtual void suspendStreaming();
	virtual void resumeStreaming();
	virtual void abortStreaming();
	virtual int32_t sourceOpA();
	virtual int32_t sourceOpB(void *arg);
	virtual int32_t sourceOpC(int32_t idx, void *arg);
	virtual int32_t getSourceType();
};

/* AvMp4SourceFilter : public AvSourceFilter (120 bytes = 0x78) */
class AvMp4SourceFilter : public AvSourceFilter {
public:
	int32_t state;
	void *mp4Demux;
	int32_t streamCount;
	AvMp4DemuxSample currentSample;
	int64_t duration100us;
	SceAvPlayerFileReplacement *fileOpsCopy;
	AvMp4MemReplacement *memAllocCopy;
	int32_t sourceType;
	uint32_t sourceTypePad;

	AvMp4SourceFilter();
	virtual ~AvMp4SourceFilter();
	virtual int32_t verifyURI(const char *uri, int32_t priority);
	virtual int32_t init();
	virtual int32_t shutdown();
	virtual int32_t getStreamInfo(uint32_t trackIndex, AvStreamDescriptor *outDesc);
	virtual int32_t enableStream(uint32_t trackIndex);
	virtual int32_t disableStream(uint32_t trackIndex);
	virtual int32_t resetCursors();
	virtual int32_t getNextAuInfo(AvAccessUnit *outAu);
	virtual int32_t copySampleData(void *dst);
	virtual int32_t discardSample();
	virtual int32_t seekToTime(int64_t targetTicks90k);
	virtual int64_t convertTicksToSec(uint64_t ticks90k);
	virtual int64_t convertTime100usToTicks(uint64_t time100us);
	virtual void suspendStreaming();
	virtual void resumeStreaming();
	virtual void abortStreaming();
	virtual int32_t sourceOpA();
	virtual int32_t sourceOpB(void *arg);
	virtual int32_t sourceOpC(int32_t idx, void *arg);
	virtual int32_t getSourceType();
};

/* AvDecoder base class (152 bytes) */
class AvDecoder {
public:
	SceAvPlayerMemAllocator *memAlloc;
	int32_t debugLevel;
	uint32_t alignPad;
	AvStreamDescriptor descriptor;

	AvDecoder()
	{
		memAlloc = NULL;
		debugLevel = 0;
		sceClibMemset(&descriptor, 0, sizeof(descriptor));
	}
	virtual ~AvDecoder();
	virtual int32_t init(AvStreamDescriptor *desc);
	virtual int32_t start();
	virtual int32_t decode(AvAccessUnit *au, AvDecodedFrame *outFrame, int32_t playbackMode);
	virtual int32_t flushFrames(AvDecodedFrame *outFrame, int32_t playbackMode);
	virtual int32_t shutdown();
	virtual int32_t stop();
	virtual int32_t flushOutput(AvDecodedFrame *outFrame);
};

/* AvAacDecoder : public AvDecoder (236 bytes) */
class AvAacDecoder : public AvDecoder {
public:
	SceAudiodecCtrl audioCtrl;
	SceAudiodecInfo aacInfo;
	volatile uint32_t stopFlag;
	void *contextMem;
	SceUID unmapUid;
	SceUIntVAddr vaContext;

	AvAacDecoder();
	virtual ~AvAacDecoder();
	virtual int32_t init(AvStreamDescriptor *desc);
	virtual int32_t decode(AvAccessUnit *au, AvDecodedFrame *outFrame, int32_t playbackMode);
	virtual int32_t shutdown();
};

/* AvAvcDecoder : public AvDecoder (268 bytes) */
class AvAvcDecoder : public AvDecoder {
public:
	SceVideodecCtrl videodecCtrl;
	SceAvcdecCtrl avcdecCtrl;
	void *codecMem;
	SceUID unmapUid;
	SceUIntVAddr vaVideodec;
	SceUIntVAddr vaAvcdec;
	uint32_t framePitch;
	uint32_t frameWidth;
	uint32_t frameHeight;
	uint32_t ptsPad;
	int64_t lastPts;
	volatile uint32_t stopFlag;
	uint32_t extraState[3];
	uint32_t pendingResetFlag;
	uint32_t suppliedCount;
	uint32_t decodedCount;
	uint32_t maxCapacity;
	SceAvcdecQueryDecoderInfo decQuery;

	AvAvcDecoder();
	virtual ~AvAvcDecoder();
	virtual int32_t init(AvStreamDescriptor *desc);
	virtual int32_t start();
	virtual int32_t decode(AvAccessUnit *au, AvDecodedFrame *outFrame, int32_t playbackMode);
	virtual int32_t flushFrames(AvDecodedFrame *outFrame, int32_t playbackMode);
	virtual int32_t shutdown();
	virtual int32_t stop();
	virtual int32_t flushOutput(AvDecodedFrame *outFrame);
};

/* AvCoreDecoder (128 bytes) */
class AvCoreDecoder {
public:
	volatile uint32_t stopFlag;
	volatile uint32_t eventPendingFlag;
	volatile uint32_t decodeMode;
	uint32_t reservedAlign;
	volatile uint64_t discardUntilPts;
	AvAuFifo *inputFifo;
	AvOutputFifo *outputFifo;
	SceUID threadId;
	int32_t playbackMode;
	SceUID lockMutex;
	AvStateMachine *stateMachine;
	AvDecoder *decoder;
	int32_t debugLevel;
	AvList<AvEvent> eventQueue;
	uint8_t highFrameRateFlag;
	uint8_t hfrPad[3];
	uint32_t decoderState;

	int32_t flushInputAUs();
	void setInputAndDecoder(AvAuFifo *inFifo, AvDecoder *dec, AvOutputFifo *outFifo, AvStateMachine *sm);
	int32_t initDecoder(AvStreamDescriptor *desc, SceAvPlayerMemAllocator *alloc, int32_t dbgLevel);
	int32_t startVideo(int32_t priority, const char *threadName, uint8_t highFps);
	int32_t startAudio(int32_t priority, const char *threadName);
	int32_t addNewEvent(int32_t eventType, int64_t payload);
	int32_t processEvent();
	void decodeThread(uint8_t highFps);
	static void decodeThreadEntry(void *context);
	int32_t reset();
	int32_t stop();
	int32_t shutdown();
	int32_t jump(int64_t targetPts);
	int32_t setPlaybackMode(int32_t mode);
	int32_t getDiscardInformation(int64_t pts);
	int32_t setDiscardTarget(uint64_t targetPts);
	int32_t flushTillNextSyncSample();
};

struct AvSourceEntry {
	int32_t sourceId;
	char path[512];
};

/* Demux per-track FIFO entry (12 bytes) */
struct AvDemuxTrackEntry {
	uint32_t trackIndex;
	int32_t enabled;
	AvAuFifo *fifo;
};

/* AvCoreDemux (328 bytes = 0x148) */
class AvCoreDemux {
public:
	volatile uint32_t stopFlag;
	volatile uint32_t isRunning;
	int32_t streamCount;
	AvSourceFilter *sourceFilter;
	uint8_t loopEnabled;
	uint8_t pausedForSeek;
	uint8_t demuxFlagsPad[6];
	volatile int64_t discardTargetPts;
	int32_t playbackMode;
	uint32_t playbackModePad;
	AvList<AvEvent> eventQueue;
	AvList<AvDemuxTrackEntry *> trackList;
	AvStateMachine *stateMachine;
	SceUID threadId;
	SceAvPlayerEventReplacement *eventCb;
	void *playerInstance;
	int32_t debugLevel;
	int32_t demuxStatus;
	int32_t basePriority;
	uint32_t demuxAlignPad;
	AvList<int32_t> trackLoopFlagList;
	AvList<char *> sourcePathList;

	int32_t init(AvSourceFilter *srcFilter, AvStateMachine *sm, SceAvPlayerEventReplacement *evtCb, const char *path, void *player, int32_t priority, int32_t dbgLevel);
	int32_t checkSource(int32_t isRetry);
	int32_t start();
	int32_t addNewEvent(int32_t eventType, int64_t payload);
	int32_t processEvent();
	void demuxThread();
	int32_t jump(int64_t targetPts);
	int32_t stop();
	int32_t shutdown();
	int32_t setStreamFifo(uint32_t trackIndex, AvAuFifo *fifo);
	int32_t disableStream(uint32_t trackIndex);
	int32_t setPlaybackMode(int32_t mode);
	int32_t getTrackOffset(uint32_t trackIndex);
	int32_t getSourceType();
	int32_t discardAu(int64_t pts);
	int32_t flushAllAUs(uint32_t trackIndex);
	int32_t getStreamCount();
	void setLooping(uint8_t enable);
	int32_t getEnabledStreamCount();
};

/* State machine callback type */
typedef int32_t (*AvFlowMgrCallback)(AvController *controller, AvEvent *event, int32_t sender, void *outData);

/* AvStateMachine : public AvBaseClock (312 bytes) */
class AvStateMachine : public AvBaseClock {
public:
	AvFlowMgrCallback flowCallback;
	volatile uint32_t stopFlag;
	volatile uint8_t currentState;
	volatile uint8_t previousState;
	uint8_t reservedStatePad[2];
	int32_t debugLevel;
	SceAvPlayerMemAllocator *memAlloc;
	int32_t basePriority;
	AvController *controller;
	volatile uint32_t pendingAckCount;
	SceKernelLwMutexWork stateMutex;
	SceKernelLwMutexWork eventMutex;
	SceUID threadId;
	uint32_t reservedThreadPad;
	AvList<AvEvent> userEventQueue;
	AvList<AvAckEvent> ackEventQueue;
	void *playerInstance;
	int32_t syncCheckFlag;

	int32_t init(void *player, SceAvPlayerMemAllocator *alloc, int32_t priority, int32_t dbgLevel, AvController *ctrl, AvFlowMgrCallback cb);
	int32_t start();
	int32_t stop();
	int32_t shutdown();
	int32_t isStateTransitionValid(int8_t nextState);
	int32_t setState(int8_t nextState);
	volatile uint8_t *getStatePtr();
	int8_t getPreviousState();
	int32_t postUserEvent(int32_t eventType, int64_t payload);
	void postAckEvent(int32_t sender, int32_t eventType, int64_t timeStamp, int32_t status);
	int32_t mapStateCode(int32_t stateCode);
	int32_t processUserEvent();
	int32_t processAckEvent();
	int32_t monitorBuffering();
	int32_t monitorAvSync();
	void controllerThread();
};

/* AvController (424 bytes = 0x1A8) */
class AvController {
public:
	AvList<AvStreamSlot *> streamList;
	AvCoreDemux *demux;
	uint32_t reservedDemuxPad;
	AvList<AvStreamDescriptor *> streamDescList;
	uint8_t loopFlagPending;
	uint8_t clockSynced;
	uint8_t reservedSyncPad[2];
	int32_t loopingEnabled;
	volatile uint32_t videoLoopPending;
	volatile uint32_t audioLoopPending;
	volatile uint32_t loopBothReady;
	int32_t activeAudioStream;
	SceUID streamMutex;
	int32_t playbackMode;
	volatile uint32_t trickSpeed;
	uint8_t jumpCompletePending;
	uint8_t reservedJumpPad[3];
	AvStateMachine *stateMachine;
	SceAvPlayerMemAllocator memAlloc;
	SceAvPlayerEventReplacement eventCb;
	SceAvPlayerFileReplacement fileOps;
	uint32_t reservedFilterPad;
	AvSourceFilter *sourceFilter;
	AvDecoder *audioDecoder;
	AvDecoder *videoDecoder;
	uint32_t reservedSourceListPad;
	AvList<AvSourceEntry *> sourceList;
	int32_t sourceId;
	int32_t activeSourceId;
	int32_t basePriority;
	int32_t numOutputVideoBuffers;
	uint8_t autoStartFlag;
	char defaultLanguage[4];
	uint8_t reservedLangPad[3];
	AvList<AvDecoder *> decoderList;
	int32_t debugLevel;
	uint8_t highFrameRateFlag;
	uint8_t reservedFpsPad[3];
	uint32_t timedTextAuBufSize;
	uint32_t audioAuBufSize;
	uint32_t videoAuBufSize;
	uint32_t reservedEndPad;

	~AvController();
	int32_t init();
	int32_t supplyReplacements(SceAvPlayerMemAllocator *alloc, SceAvPlayerEventReplacement *evt, int32_t dbgLevel, uint32_t priority, int32_t numVideoBufs, uint8_t autoStartFlag, const char *defaultLang);
	int32_t initFilters();
	int32_t setSourceFilter(AvSourceFilter *filter);
	int32_t setDemuxVideoBufferSize(uint32_t size);
	int32_t addSource(const char *path);
	int32_t getStreamCount();
	int32_t getStreamInfo(uint32_t streamIndex, SceAvPlayerStreamInfo *outInfo);
	int32_t registerVideoDecoder(AvDecoder *dec);
	int32_t registerAudioDecoder(AvDecoder *dec);
	int32_t hasDecoderForType(int32_t streamType);
	AvDecoder *findDecoderForType(int32_t streamType);
	void *avMemAlign(uint32_t alignment, SceSize size);
	void *avGraphicsMemAlign(uint32_t alignment, SceSize size);
	void avMemFree(void *ptr);
	void avGraphicsFree(void *ptr);
	int32_t enableFrameOutput(AvStreamSlot *slot);
	int32_t enableAuInput(AvStreamSlot *slot, uint32_t trackOffset);
	int32_t enableDecoder(AvStreamSlot *slot, uint32_t trackOffset);
	int32_t enableStream(uint32_t streamIndex);
	int32_t disableStream(uint32_t streamIndex);
	int32_t isStreamEnabled(uint32_t streamIndex);
	int32_t changeFlowState(int8_t nextState);
	int32_t stop();
	int32_t start();
	int32_t jumpInternal(uint64_t targetPts90k);
	int32_t pause();
	int32_t resume();
	int32_t sendTimedTextEvent(uint64_t videoTimeMs);
	int32_t fetchFrame(int32_t streamType, uint32_t streamIndex, SceAvPlayerFrameInfo *outFrame);
	int32_t syncLoopAudio(uint32_t streamIndex, SceAvPlayerFrameInfo *outFrame);
	void drainInactiveAudio(uint32_t *activeAudioIdx, uint32_t *enabledAudioIdx);
	bool getAudioData(SceAvPlayerFrameInfo *outFrame);
	int32_t syncLoopVideo(uint32_t streamIndex, SceAvPlayerFrameInfo *outFrame);
	bool getVideoData(SceAvPlayerFrameInfo *outFrame);
	int32_t getVideoDataEx(SceAvPlayerFrameInfoEx *outFrame);
	bool isActive();
	int32_t isEof();
	int32_t finalize();
	int32_t setLooping(uint8_t loopFlag);
	uint64_t getCurrentTime();
	int32_t classifyTrickSpeed(int32_t speed, int32_t *outMode, int32_t *outClampedSpeed, uint8_t *outNeedJump);
	int32_t setTrickSpeed(int32_t speed);
	int32_t jumpToTime(int64_t timeMs);
	int32_t jumpTimeOffset(int64_t offsetMs);
	static int32_t handleFlowEvent(AvController *self, AvEvent *event, int32_t sender, void *outData);
};

/* Top-level player handle (152 bytes) */
struct SceAvPlayerInstance {
	AvController *controller;
	AvMp4SourceFilter *sourceFilter;
	AvList<AvDecoder *> decoderList;
	void *coreHeapMem;
	void *demuxHeapMem;
	SceAvPlayerInitData initData;
	volatile uint32_t sourceAdded;
};

#endif /* SCE_AVPLAYER_INTERNAL_H */
