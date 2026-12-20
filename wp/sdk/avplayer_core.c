#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <kernel.h>
#include <libsysmodule.h>
#include <sceavplayer.h>

typedef void *SceClibMspace;

extern int SceLibKernel_A7819967(SceKernelLwMutexWork *mutex, int lockCount, unsigned int *pTimeout);
extern int SceLibKernel_499EA781(SceKernelLwMutexWork *mutex, int unlockCount);
extern int sceKernelWaitThreadEnd(SceUID thid, int *stat, unsigned int *timeout);
extern int sceKernelDeleteThread(SceUID thid);
extern int sceKernelDelayThread(unsigned int usec);
extern void sceClibMspaceDestroy(SceClibMspace mspace);
extern void *sceClibMemset(void *dst, int ch, SceSize len);
extern void *sceClibMemcpy(void *dst, const void *src, SceSize len);

extern void *avPlayerHeapCalloc(int align, SceSize size);
extern void avPlayerHeapFree(void *ptr);

extern int avPlayerLogInfo(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogError(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogWarn(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerAuFifoCount(void *fifo);
extern void *avPlayerAuFifoAlloc(void *fifo, uint32_t size);
extern int avPlayerAuFifoPush(void *fifo, void *item);
extern int sceKernelExitThread(int status);

extern void *avPlayerListNodeAtDemux(void *head, int idx, int pos);
extern void *avPlayerListNodePrevDemux(void *node, void *cur);
extern void *avPlayerListNodeAtSrc(void *head, int idx, int pos);
extern void *avPlayerListNodeAtStream(void *head, int idx, int pos);
extern void *avPlayerListNodePrevStream(void *node, void *cur);
extern void *avPlayerListNodeAtTrack(void *head, int idx, int pos);

extern int avPlayerQueueGetCount(void *queue);
extern void *avPlayerQueuePop(void *queue);
extern int avPlayerQueueFreeItem(void *queue, void *item);
extern int avPlayerPoolCount(void *pool);

extern int avPlayerDemuxAddSource(void *demux, void *sourceFilter, void *memRep, void *fileRep,
				  void *entry, int srcId, int heapSize, int dbgLevel);
extern void avPlayerStateMachineInit(void *sm);
extern void avPlayerStateMachineReset(void *sm);
extern int avPlayerStateMachineGet(void *sm);
extern void avPlayerStateMachineSet(void *sm, int state);
extern int avPlayerCoreTransitionState(void *core, int state);
extern int avPlayerCoreInitTrack(void *core, void *track, SceSize auBufSize);
extern int64_t avPlayerScaleTime(int64_t val, int64_t num, int den);

extern int avPlayerDecStartVideo(void *dec, int prio, const char *name);
extern int avPlayerDecStartAudio(void *dec, int prio, const char *name);
extern int avPlayerDecStop(void *dec);
extern int avPlayerDecShutdown(void *dec);
extern int avPlayerAuFifoInit(void *fifo, SceSize size, void *memblock, const char *name);
extern int avPlayerAuFifoDestroy(void *fifo);
extern int avPlayerOutPoolInit(void *pool, int totalSize, int slotSize,
			       uint32_t userArg, uint8_t *baseMem, const char *name);
extern int avPlayerOutPoolIsLow(void *pool);
extern int avPlayerOutPoolCount(void *pool);
extern void *avPlayerOutPoolPeek(void *pool);
extern void *avPlayerOutPoolPop(void *pool, uint32_t wait);
extern int avPlayerClockReset(void *clock, int unused, int64_t pts);
extern int avPlayerClockMarkPause(void *clock, int unused, int64_t pts);
extern int avPlayerClockCheckSync(void *clock);
extern int avPlayerClockSyncResume(void *clock);
extern void avPlayerCropUpdate(void *dec, void *inPool, int extra, void *outPool);
extern int avPlayerDecInitCodec(void *dec, void *desc, void *memAlloc, int dbgLevel);
extern int sceKernelLockMutex(SceUID mutexid, int lockCount, unsigned int *timeout);
extern int sceKernelUnlockMutex(SceUID mutexid, int unlockCount);
extern int sceKernelCloseMutex(SceUID mutexid);
extern int sceKernelDeleteLwMutex(SceKernelLwMutexWork *mutex);

struct AvCoreListNode {
	struct AvCoreListNode *m_prev;
	void *m_value;
	struct AvCoreListNode *m_next;
};

struct AvSourceFilterVtbl {
	void *m_dtor;
	void *m_destroy;
	int (*m_open)(void *self, void *entry, int prio);
	int (*m_getStreamCount)(void *self);
	int (*m_shutdown)(void *self);
	int (*m_getStreamInfo)(void *self, uint32_t streamIdx, void *outInfo);
	int (*m_selectStream)(void *self, uint32_t streamIdx);
	int (*m_deselectStream)(void *self, uint32_t streamIdx);
	int (*m_seekStart)(void *self);
	int (*m_readAuHeader)(void *self, void *au);
	int (*m_readAuData)(void *self, void *buf);
	int (*m_skipAuData)(void *self);
};

struct AvSourceFilter {
	const struct AvSourceFilterVtbl *m_vtable;
};

struct AvSourceEntry {
	char m_uri[256];
	uint32_t m_sourceId;
};

struct AvDemuxStreamEntry {
	uint32_t m_streamId;
	void *m_queue;
};

struct AvDemuxState {
	volatile int32_t m_stopFlag;            /* 0x00 */
	uint32_t m_threadActive;                /* 0x04 */
	int32_t m_streamCount;                  /* 0x08 */
	struct AvSourceFilter *m_source;        /* 0x0C */
	uint8_t m_looping;                      /* 0x10 */
	uint8_t m_eosFlag;                      /* 0x11 */
	uint8_t m_flagAlign[6];                 /* 0x12 */
	int64_t m_duration;                     /* 0x18 */
	uint32_t m_readPos;                     /* 0x20 */
	uint32_t m_writePos;                    /* 0x24 */
	struct AvCoreListNode *m_streamHead;    /* 0x28 */
	struct AvCoreListNode *m_streamTail;    /* 0x2C */
	uint32_t m_streamListCount;             /* 0x30 */
	uint32_t m_streamListBytes;             /* 0x34 */
	uint32_t m_streamListMeta[3];           /* 0x38 */
	struct AvCoreListNode *m_sentinel;      /* 0x44 */
	SceKernelLwMutexWork m_mutex;           /* 0x48 */
	uint32_t m_tailMeta[3];                 /* 0x68 */
	SceUID m_threadId;                      /* 0x6C overlap handled below */
};

struct AvDemuxAuHeader {
	uint8_t m_streamId;                     /* 0x00 */
	uint8_t m_idAlign[3];                   /* 0x01 */
	uint32_t m_size;                        /* 0x04 */
	uint32_t m_meta[7];                     /* 0x08..0x23 */
	uint8_t m_trackAlign;                   /* 0x24 */
	uint8_t m_isLoopStart;                  /* 0x25 */
	uint8_t m_flagAlign[2];                 /* 0x26 */
	void *m_data;                           /* 0x28 */
	uint32_t m_consumed;                    /* 0x2C */
};

struct AvDemuxEvtCb {
	void *m_objectPtr;
	void (*m_callback)(void *obj, int evt, void *userArg, void *data);
};

struct AvDemuxFull {
	volatile int32_t m_stopFlag;            /* 0x00 */
	volatile int32_t m_threadActive;        /* 0x04 */
	int32_t m_streamCount;                  /* 0x08 */
	struct AvSourceFilter *m_source;        /* 0x0C */
	uint8_t m_looping;                      /* 0x10 */
	uint8_t m_eosFlag;                      /* 0x11 */
	uint8_t m_flagAlign[6];                 /* 0x12 */
	int64_t m_duration;                     /* 0x18 */
	uint32_t m_readMode;                    /* 0x20 */
	uint32_t m_writePos;                    /* 0x24 */
	struct AvCoreListNode *m_streamHead;    /* 0x28 */
	struct AvCoreListNode *m_streamTail;    /* 0x2C */
	uint32_t m_streamListCount;             /* 0x30 */
	uint32_t m_streamListBytes;             /* 0x34 */
	uint32_t m_streamListMeta[3];           /* 0x38 */
	struct AvCoreListNode *m_sentinel;      /* 0x44 */
	SceKernelLwMutexWork m_mutex;           /* 0x48..0x67 */
	uint8_t *m_stateMachine;                /* 0x68 */
	SceUID m_threadId;                      /* 0x6C */
	struct AvDemuxEvtCb *m_evtCb;           /* 0x70 */
	void *m_evtUserArg;                     /* 0x74 */
	int32_t m_dbgLevel;                     /* 0x78 */
	uint32_t m_tailAlign;                   /* 0x7C */
};

struct AvStreamDesc {
	uint32_t m_type;                        /* 0x00 */
	uint32_t m_descMeta[3];                 /* 0x04 */
	int64_t m_duration;                     /* 0x10 */
	int64_t m_startTime;                    /* 0x18 */
	uint32_t m_codecMeta[10];               /* 0x20 */
	uint8_t m_language[4];                  /* 0x48 */
	uint16_t m_channels;                    /* 0x4C */
	uint16_t m_audioAlign;                  /* 0x4E */
	uint32_t m_sampleRate;                  /* 0x50 */
	uint32_t m_videoMeta[3];                /* 0x54 */
	uint32_t m_width;                       /* 0x60 */
	uint32_t m_height;                      /* 0x64 */
	uint32_t m_aspectMeta[4];               /* 0x68 */
	int64_t m_aspectNum;                    /* 0x78 */
};

struct AvCoreFrameItem {
	uint8_t *m_buffer;                      /* 0x00 */
	uint32_t m_bufMeta;                     /* 0x04 */
	int64_t m_pts;                          /* 0x08 */
	uint8_t m_isEos;                        /* 0x10 */
	uint8_t m_eosAlign[3];                  /* 0x11 */
	uint32_t m_width;                       /* 0x14 */
	uint32_t m_sizeOrHeight;                /* 0x18 */
	uint32_t m_consumedBytes;               /* 0x1C */
};

struct AvTrackNode {
	uint8_t m_enabled;                      /* 0x00 */
	uint8_t m_enableAlign[3];               /* 0x01 */
	struct AvStreamDesc *m_desc;            /* 0x04 */
	void *m_decoder;                        /* 0x08 */
	void *m_inputPool;                      /* 0x0C */
	void *m_cropObj;                        /* 0x10 */
	void *m_outputPool;                     /* 0x14 */
	struct AvCoreFrameItem *m_curFrame;     /* 0x18 */
	void *m_textureMem;                     /* 0x1C */
};

struct AvPoolCleanup {
	uint32_t m_meta0[4];                    /* 0x00..0x0F */
	uint32_t m_extOwned0;                   /* 0x10 */
	void *m_listIter0;                      /* 0x14 */
	void *m_listCursor0;                    /* 0x18 */
	void *m_listSentinel0;                  /* 0x1C */
	SceKernelLwMutexWork m_mutex0;          /* 0x20..0x3F */
	uint32_t m_meta1[2];                    /* 0x40..0x47 */
	SceClibMspace m_mspace;                 /* 0x48 */
	uint32_t m_meta2;                       /* 0x4C */
	uint32_t m_extOwned1;                   /* 0x50 */
	void *m_listIter1;                      /* 0x54 */
	void *m_listCursor1;                    /* 0x58 */
	void *m_listSentinel1;                  /* 0x5C */
	SceKernelLwMutexWork m_mutex1;          /* 0x60..0x7F */
};

struct AvDemuxCleanup {
	uint32_t m_meta0[14];                   /* 0x00..0x37 */
	uint32_t m_extOwned;                    /* 0x38 */
	void *m_bufA;                           /* 0x3C */
	void *m_bufB;                           /* 0x40 */
	void *m_bufC;                           /* 0x44 */
	SceKernelLwMutexWork m_mutex;           /* 0x48..0x67 */
};

struct AvDecCleanup {
	uint32_t m_meta[10];                    /* 0x00..0x27 */
	SceUID m_mutex;                         /* 0x28 */
};

struct AvCoreState {
	struct AvCoreListNode *m_trackHead;     /* 0x00 */
	struct AvCoreListNode *m_trackTail;     /* 0x04 */
	uint32_t m_trackCount;                  /* 0x08 */
	uint32_t m_trackBytes;                  /* 0x0C */
	uint32_t m_trackMeta[3];                /* 0x10 */
	struct AvCoreListNode *m_trackSentinel; /* 0x1C */
	SceKernelLwMutexWork m_trackMutex;      /* 0x20 */
	struct AvDemuxFull *m_demux;            /* 0x40 */
	uint32_t m_demuxMeta;                   /* 0x44 */
	struct AvCoreListNode *m_streamHead;    /* 0x48 */
	struct AvCoreListNode *m_streamTail;    /* 0x4C */
	uint32_t m_streamCount;                 /* 0x50 */
	uint32_t m_streamBytes;                 /* 0x54 */
	uint32_t m_streamMeta[3];               /* 0x58 */
	struct AvCoreListNode *m_streamSentinel;/* 0x64 */
	SceUID m_streamSema;                    /* 0x68 */
	uint32_t m_streamSemaMeta[7];           /* 0x6C */
	uint32_t m_playbackMeta[44];            /* 0x88..0x137 */
	struct AvSourceFilter *m_sourceFilter;  /* 0x134 overlap fixed below */
};

struct AvCoreFull {
	struct AvCoreListNode *m_trackHead;     /* 0x00 */
	struct AvCoreListNode *m_trackTail;     /* 0x04 */
	uint32_t m_trackCount;                  /* 0x08 */
	uint32_t m_trackBytes;                  /* 0x0C */
	uint32_t m_trackMeta[3];                /* 0x10 */
	struct AvCoreListNode *m_trackSentinel; /* 0x1C */
	SceKernelLwMutexWork m_trackMutex;      /* 0x20 */
	struct AvDemuxFull *m_demux;            /* 0x40 */
	uint32_t m_demuxMeta;                   /* 0x44 */
	struct AvCoreListNode *m_streamHead;    /* 0x48 */
	struct AvCoreListNode *m_streamTail;    /* 0x4C */
	uint32_t m_streamCount;                 /* 0x50 */
	uint32_t m_streamBytes;                 /* 0x54 */
	uint32_t m_streamMeta[3];               /* 0x58 */
	struct AvCoreListNode *m_streamSentinel;/* 0x64 */
	SceUID m_streamSema;                    /* 0x68 */
	uint32_t m_streamSemaMeta[37];          /* 0x6C..0xFF */
	uint8_t m_smState;                      /* 0xFC overlap fixed below */
};

struct AvCoreLayout {
	struct AvCoreListNode *m_trackHead;     /* 0x00 */
	struct AvCoreListNode *m_trackTail;     /* 0x04 */
	uint32_t m_trackCount;                  /* 0x08 */
	uint32_t m_trackBytes;                  /* 0x0C */
	uint32_t m_trackMeta[3];                /* 0x10 */
	struct AvCoreListNode *m_trackSentinel; /* 0x1C */
	SceKernelLwMutexWork m_trackMutex;      /* 0x20 */
	struct AvDemuxFull *m_demux;            /* 0x40 */
	uint32_t m_demuxMeta;                   /* 0x44 */
	struct AvCoreListNode *m_streamHead;    /* 0x48 */
	struct AvCoreListNode *m_streamTail;    /* 0x4C */
	uint32_t m_streamCount;                 /* 0x50 */
	uint32_t m_streamBytes;                 /* 0x54 */
	uint32_t m_streamMeta[3];               /* 0x58 */
	struct AvCoreListNode *m_streamSentinel;/* 0x64 */
	SceKernelLwMutexWork m_streamMutex;     /* 0x68 */
	uint32_t m_streamSemaMeta[2];           /* 0x88..0x8F */
	uint32_t m_avClock[18];                 /* 0x90..0xD7 */
	uint8_t m_videoStarted;                 /* 0xD8 */
	uint8_t m_videoStartAlign[3];           /* 0xD9..0xDB */
	int32_t m_resyncEnabled;                /* 0xDC */
	volatile int32_t m_audioEosAck;         /* 0xE0 */
	volatile int32_t m_videoEosAck;         /* 0xE4 */
	uint32_t m_syncAlign;                   /* 0xE8 */
	SceUID m_trackEnableMutex;              /* 0xEC */
	uint32_t m_muteAudio;                   /* 0xF0 */
	uint32_t m_trackEnableMeta[2];          /* 0xF4..0xFB */
	uint8_t m_stateMachine;                 /* 0xFC */
	uint8_t m_smAlign[3];                   /* 0xFD */
	SceAvPlayerMemAllocator m_memAlloc;     /* 0x100..0x113 */
	SceAvPlayerEventReplacement m_evtRep;   /* 0x114..0x11B */
	uint32_t m_evtMeta[6];                  /* 0x11C..0x133 */
	struct AvSourceFilter *m_sourceFilter;  /* 0x134 */
	void *m_videoDec;                       /* 0x138 */
	void *m_audioDec;                       /* 0x13C */
	struct AvCoreListNode *m_srcHead;       /* 0x140 */
	struct AvCoreListNode *m_srcTail;       /* 0x144 */
	uint32_t m_srcCount;                    /* 0x148 */
	uint32_t m_srcBytes;                    /* 0x14C */
	uint32_t m_srcMeta[3];                  /* 0x150 */
	struct AvCoreListNode *m_srcSentinel;   /* 0x15C */
	SceKernelLwMutexWork m_srcMutex;        /* 0x160 */
	uint32_t m_nextSrcId;                   /* 0x180 */
	uint32_t m_curSrcId;                    /* 0x184 */
	uint32_t m_vidBufSize;                  /* 0x188 */
	int32_t m_audBufSize;                   /* 0x18C */
	uint8_t m_autoStart;                    /* 0x190 */
	uint8_t m_defLang[4];                   /* 0x191 */
	uint8_t m_langAlign[3];                 /* 0x195 */
	int32_t m_dbgLevel;                     /* 0x198 */
};

static void avDemuxAtomicSet(volatile int32_t *dst, int32_t val)
{
	do {
		__ldrex((volatile unsigned int *)dst);
	} while (__strex((unsigned int)val, (volatile unsigned int *)dst) != 0);
}

static struct AvCoreListNode *avCoreAllocNode(void *val)
{
	struct AvCoreListNode *node =
		(struct AvCoreListNode *)avPlayerHeapCalloc(8, sizeof(*node));
	if (node != NULL) {
		node->m_prev = NULL;
		node->m_next = NULL;
		sceClibMemcpy(&node->m_value, &val, sizeof(val));
	}
	return node;
}

static struct AvDemuxFull *g_avDemuxThreadCtx = NULL;

static struct AvDemuxStreamEntry *avDemuxGetStreamEntry(struct AvDemuxFull *demux, uint32_t idx)
{
	struct AvDemuxStreamEntry **slot = (idx >= demux->m_streamListCount)
		? (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_sentinel, 0, 0)
		: (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_streamHead, 0, (int)idx);
	return *slot;
}

/* 0x810b7224 */
int avPlayerDemuxThreadLoop(struct AvDemuxFull *demux)
{
	int *loopFlags = NULL;
	int streamCount = demux->m_source->m_vtable->m_getStreamCount(demux->m_source);
	demux->m_streamCount = streamCount;
	if (streamCount <= 0) {
		avPlayerStateMachineSet(demux->m_stateMachine, 8);
		avPlayerLogError(demux->m_dbgLevel, "DemuxThread", 155,
				 " No streams to start Demux Thread. Exiting");
		return sceKernelExitThread(0);
	}
	avPlayerStateMachineSet(demux->m_stateMachine, 3);
	demux->m_evtCb->m_callback(demux->m_evtCb->m_objectPtr, 2, demux->m_evtUserArg, NULL);

	while (demux->m_streamListCount == 0) {
		sceKernelDelayThread(100);
		if (demux->m_stopFlag == 1)
			break;
	}
	if (demux->m_looping != 0) {
		loopFlags = (int *)avPlayerHeapCalloc(1, demux->m_streamListCount);
		for (uint32_t i = 0; i < demux->m_streamListCount; ++i)
			loopFlags[i] = 0;
	}
	avPlayerLogInfo(demux->m_dbgLevel, "DemuxThread", 179, " Demux Thread started ");

	int readRet = 0;
	while (readRet == 0 && demux->m_stopFlag == 0) {
		int st;
		while ((st = avPlayerStateMachineGet(demux->m_stateMachine)) == 10 ||
		       st == 11 || st == 9) {
			demux->m_eosFlag = 1;
			sceKernelDelayThread(100);
		}
		demux->m_eosFlag = 0;

		struct AvDemuxAuHeader *au =
			(struct AvDemuxAuHeader *)avPlayerHeapCalloc(1, sizeof(*au));
		au->m_data = NULL;
		readRet = demux->m_source->m_vtable->m_readAuHeader(demux->m_source, au);
		if (readRet != 0) {
			if (readRet <= 0) {
				avPlayerHeapFree(au);
				avPlayerStateMachineSet(demux->m_stateMachine, 8);
				avPlayerLogError(demux->m_dbgLevel, "DemuxThread", 225,
						 " Failure retrieving next AU. Mode %d ",
						 demux->m_readMode);
				for (uint32_t i = 0; i < demux->m_streamListCount; ++i) {
					int count = avPlayerAuFifoCount(
						avDemuxGetStreamEntry(demux, i)->m_queue);
					avPlayerLogInfo(demux->m_dbgLevel, "DemuxThread", 227,
							"Stream %d AUs count: %d ", i, count);
				}
				break;
			}
			if (demux->m_looping != 0) {
				avPlayerLogInfo(demux->m_dbgLevel, "DemuxThread", 196,
						" Looping back to start of the file");
				demux->m_source->m_vtable->m_seekStart(demux->m_source);
				readRet = demux->m_source->m_vtable->m_readAuHeader(demux->m_source, au);
				for (uint32_t i = 0; i < demux->m_streamListCount; ++i)
					loopFlags[i] = 1;
			} else {
				avPlayerHeapFree(au);
				readRet = 0;
				if (demux->m_readMode == 0) {
					int totalAus = 0;
					for (uint32_t i = 0; i < demux->m_streamListCount; ++i)
						totalAus += avPlayerAuFifoCount(
							avDemuxGetStreamEntry(demux, i)->m_queue);
					if (totalAus == 0) {
						avPlayerStateMachineSet(demux->m_stateMachine, 8);
						avPlayerLogWarn(demux->m_dbgLevel, "DemuxThread", 213,
								" End of Stream reached ");
						break;
					}
				}
				sceKernelDelayThread(100);
				continue;
			}
		}

		int matched = -1;
		for (uint32_t i = 0; i < demux->m_streamListCount; ++i) {
			if (avDemuxGetStreamEntry(demux, i)->m_streamId == au->m_streamId)
				matched = (int)i;
		}
		if (loopFlags != NULL && loopFlags[matched] == 1) {
			au->m_isLoopStart = 1;
			loopFlags[matched] = 0;
		}
		if (matched == -1) {
			avPlayerHeapFree(au);
			continue;
		}
		if (demux->m_readMode == 2 || demux->m_readMode == 3) {
			while (avPlayerAuFifoCount(
				       avDemuxGetStreamEntry(demux, (uint32_t)matched)->m_queue) > 20 &&
			       avPlayerStateMachineGet(demux->m_stateMachine) != 9) {
				sceKernelDelayThread(100);
			}
		}
		if (au->m_size == 0 || avPlayerStateMachineGet(demux->m_stateMachine) == 9) {
			avPlayerHeapFree(au);
			continue;
		}
		au->m_data = NULL;
		void *buf = avPlayerAuFifoAlloc(
			avDemuxGetStreamEntry(demux, (uint32_t)matched)->m_queue, au->m_size);
		au->m_data = buf;
		if (demux->m_stopFlag != 0 || buf == NULL) {
			avPlayerLogWarn(demux->m_dbgLevel, "DemuxThread", 265, " SKIP DATA ");
			demux->m_source->m_vtable->m_skipAuData(demux->m_source);
			avPlayerHeapFree(au);
			continue;
		}
		if (demux->m_source->m_vtable->m_readAuData(demux->m_source, buf) < 0)
			continue;
		avPlayerAuFifoPush(avDemuxGetStreamEntry(demux, (uint32_t)matched)->m_queue, au);
	}

	if (demux->m_looping != 0 && loopFlags != NULL)
		avPlayerHeapFree(loopFlags);
	avPlayerLogInfo(demux->m_dbgLevel, "DemuxThread", 280, " Demux Thread Exited ");
	return sceKernelExitThread(0);
}

/* 0x810b768a */
static int avPlayerDemuxThreadEntry(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	return avPlayerDemuxThreadLoop(g_avDemuxThreadCtx);
}

/* 0x810b769c */
int avPlayerDemuxAddSource(void *demuxPtr, void *sourceFilter, void *memRep, void *fileRep,
			   void *entry, int srcId, int heapSize, int dbgLevel)
{
	struct AvDemuxFull *demux = (struct AvDemuxFull *)demuxPtr;
	demux->m_source = (struct AvSourceFilter *)sourceFilter;
	demux->m_stateMachine = (uint8_t *)memRep;
	demux->m_evtCb = (struct AvDemuxEvtCb *)fileRep;
	demux->m_evtUserArg = (void *)(uintptr_t)srcId;
	demux->m_dbgLevel = dbgLevel;
	if (demux->m_source->m_vtable->m_open(demux->m_source, entry, heapSize) < 0)
		return -1;
	avDemuxAtomicSet(&demux->m_threadActive, 1);
	g_avDemuxThreadCtx = demux;
	SceUID thid = sceKernelCreateThread("avPlayer Demux", avPlayerDemuxThreadEntry,
					    heapSize + 5, 0x4000u, 0, 0, NULL);
	if (thid >= 0) {
		demux->m_threadId = thid;
		if (sceKernelStartThread(thid, 8u, demux) >= 0)
			return 0;
	}
	return -1;
}

/* 0x810b7742 */
void avPlayerDemuxSetLooping(void *demux, uint8_t loop)
{
	((struct AvDemuxFull *)demux)->m_looping = loop;
}

/* 0x810b7746 */
int avPlayerDemuxGetStreamCount(void *demux)
{
	return ((struct AvDemuxFull *)demux)->m_streamCount;
}

/* 0x810b774a */
int avPlayerDemuxSelectStream(void *demuxPtr, uint32_t streamId, void *queue)
{
	struct AvDemuxFull *demux = (struct AvDemuxFull *)demuxPtr;
	if (streamId >= demux->m_streamListCount) {
		if (queue == NULL)
			return -1;
		struct AvDemuxStreamEntry *entry =
			(struct AvDemuxStreamEntry *)avPlayerHeapCalloc(1, sizeof(*entry));
		entry->m_streamId = streamId;
		entry->m_queue = queue;

		SceLibKernel_A7819967(&demux->m_mutex, 1, NULL);
		struct AvCoreListNode *node = avCoreAllocNode(entry);
		if (demux->m_streamTail != NULL) {
			demux->m_streamTail->m_next = node;
			node->m_prev = demux->m_streamTail;
		} else {
			demux->m_streamHead = node;
		}
		demux->m_streamTail = node;
		demux->m_streamListCount++;
		demux->m_streamListBytes += sizeof(*node);
		SceLibKernel_499EA781(&demux->m_mutex, 1);
	}
	return demux->m_source->m_vtable->m_selectStream(demux->m_source, streamId);
}

/* 0x810b77e8 */
int avPlayerDemuxGetStreamMeta(void *demuxPtr, uint32_t streamIdx)
{
	struct AvDemuxFull *demux = (struct AvDemuxFull *)demuxPtr;
	struct AvStreamDesc desc;
	if (demux->m_source->m_vtable->m_getStreamInfo(demux->m_source, streamIdx, &desc) < 0)
		return -1;
	return (int)desc.m_codecMeta[0];
}

/* 0x810b780a */
int avPlayerDemuxStart(void *demuxPtr)
{
	struct AvDemuxFull *demux = (struct AvDemuxFull *)demuxPtr;
	if (demux->m_stopFlag == 1) {
		avPlayerLogError(demux->m_dbgLevel, "Start", 287,
				 " Cannot start as Shutdown is already called ");
		return -1;
	}
	if (demux->m_source != NULL && demux->m_streamListCount != 0)
		return 0;
	avPlayerLogError(demux->m_dbgLevel, "Start", 291,
			 " Source Filter not available for Demux to start ");
	return -1;
}

/* 0x810b7862 */
int avPlayerDemuxStop(void *demuxPtr)
{
	struct AvDemuxFull *demux = (struct AvDemuxFull *)demuxPtr;
	avDemuxAtomicSet(&demux->m_stopFlag, 1);
	avPlayerLogInfo(demux->m_dbgLevel, "Stop", 324, " Stop signelled for Demux ");
	return 0;
}

/* 0x810b7892 */
int avPlayerDemuxShutdown(void *demuxPtr)
{
	struct AvDemuxFull *demux = (struct AvDemuxFull *)demuxPtr;
	avDemuxAtomicSet(&demux->m_stopFlag, 1);
	avPlayerLogInfo(demux->m_dbgLevel, "Stop", 324, " Stop signelled for Demux ");

	for (uint32_t i = 0; i < demux->m_streamListCount; ++i) {
		for (;;) {
			struct AvDemuxStreamEntry **slot = (i >= demux->m_streamListCount)
				? (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_sentinel, 0, 0)
				: (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_streamHead, 0, (int)i);
			if (avPlayerQueueGetCount((*slot)->m_queue) <= 0)
				break;
			slot = (i >= demux->m_streamListCount)
				? (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_sentinel, 0, 0)
				: (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_streamHead, 0, (int)i);
			void *item = avPlayerQueuePop((*slot)->m_queue);
			if (item != NULL) {
				slot = (i >= demux->m_streamListCount)
					? (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_sentinel, 0, 0)
					: (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_streamHead, 0, (int)i);
				avPlayerQueueFreeItem((*slot)->m_queue, item);
				avPlayerHeapFree(item);
			}
		}
		struct AvDemuxStreamEntry **slot = (i >= demux->m_streamListCount)
			? (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_sentinel, 0, 0)
			: (struct AvDemuxStreamEntry **)avPlayerListNodeAtDemux(demux->m_streamHead, 0, (int)i);
		avPlayerHeapFree(*slot);
	}

	while (demux->m_streamListCount != 0) {
		SceLibKernel_A7819967(&demux->m_mutex, 1, NULL);
		struct AvCoreListNode *tail = demux->m_streamTail;
		if (demux->m_streamListCount != 0 && tail != NULL) {
			struct AvCoreListNode *prev = (struct AvCoreListNode *)
				avPlayerListNodePrevDemux(tail, tail);
			if (prev != NULL)
				prev->m_next = NULL;
			avPlayerHeapFree(tail);
			demux->m_streamTail = prev;
			demux->m_streamListCount--;
			demux->m_streamListBytes -= sizeof(*tail);
		}
		SceLibKernel_499EA781(&demux->m_mutex, 1);
	}

	if (demux->m_threadActive == 0)
		return 0;
	if (demux->m_threadId < 0 ||
	    sceKernelWaitThreadEnd(demux->m_threadId, NULL, NULL) < 0 ||
	    sceKernelDeleteThread(demux->m_threadId) < 0) {
		avPlayerLogError(demux->m_dbgLevel, "Shutdown", 352,
				 " Failed to Join Demux thread");
		return -1;
	}
	if (demux->m_source->m_vtable->m_shutdown(demux->m_source) < 0) {
		avPlayerLogError(demux->m_dbgLevel, "Shutdown", 358,
				 " Failed to Shutdown demux thread ");
		return -1;
	}
	return 0;
}

/* 0x810b7a4c */
int avPlayerCoreInit(void *corePtr, const SceAvPlayerMemAllocator *memAlloc,
		     const SceAvPlayerEventReplacement *evtRep, int dbgLevel,
		     uint32_t vidBufSize, int32_t audBufSize, uint8_t autoStart,
		     const void *defLang)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	if (memAlloc->allocate == NULL || memAlloc->deallocate == NULL ||
	    memAlloc->allocateTexture == NULL || memAlloc->deallocateTexture == NULL)
		return -1;
	core->m_memAlloc = *memAlloc;
	if (evtRep->eventCallback != NULL) {
		core->m_evtRep.eventCallback = evtRep->eventCallback;
		core->m_autoStart = autoStart;
	} else {
		core->m_autoStart = 1;
	}
	core->m_evtRep.objectPointer = evtRep->objectPointer;
	core->m_dbgLevel = dbgLevel;

	if (vidBufSize == 0)
		vidBufSize = 160;
	else if (vidBufSize < 125)
		vidBufSize = 125;
	else if (vidBufSize > 175)
		vidBufSize = 175;
	core->m_vidBufSize = vidBufSize;

	if (audBufSize == 0)
		audBufSize = 2;
	else if (audBufSize < 2)
		audBufSize = 2;
	else if (audBufSize > 6)
		audBufSize = 6;
	core->m_audBufSize = audBufSize;

	if (sceSysmoduleLoadModule(SCE_SYSMODULE_MP4) < 0)
		return -1;
	if (defLang != NULL)
		sceClibMemcpy(core->m_defLang, defLang, 3u);
	avPlayerStateMachineInit(&core->m_stateMachine);
	avPlayerLogInfo(dbgLevel, "SupplyReplacements", 413, " Supplied required Params ");
	return 0;
}

/* 0x810b7b7a */
int avPlayerCoreSetDemux(void *corePtr, void *demux)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	if (demux == NULL)
		return -1;
	core->m_sourceFilter = (struct AvSourceFilter *)demux;
	return 0;
}

/* 0x810b7b8c */
int avPlayerCoreAddSource(void *corePtr, const char *uri)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	struct AvSourceEntry *entry =
		(struct AvSourceEntry *)avPlayerHeapCalloc(8, sizeof(*entry));
	entry->m_sourceId = core->m_nextSrcId;

	size_t len = 0;
	while (uri[len] != '\0')
		++len;
	if (len > sizeof(entry->m_uri))
		len = sizeof(entry->m_uri);
	sceClibMemset(entry->m_uri, 0, sizeof(entry->m_uri));
	sceClibMemcpy(entry->m_uri, uri, len);

	SceLibKernel_A7819967(&core->m_srcMutex, 1, NULL);
	struct AvCoreListNode *node = avCoreAllocNode(entry);
	if (core->m_srcTail != NULL) {
		core->m_srcTail->m_next = node;
		node->m_prev = core->m_srcTail;
	} else {
		core->m_srcHead = node;
	}
	core->m_srcTail = node;
	core->m_srcCount++;
	core->m_srcBytes += sizeof(*node);
	SceLibKernel_499EA781(&core->m_srcMutex, 1);

	uint32_t srcId = core->m_nextSrcId;
	uint32_t retId = core->m_curSrcId;
	if (srcId == 0) {
		void **first = (core->m_srcCount != 0)
			? (void **)avPlayerListNodeAtSrc(core->m_srcHead, 0, 0)
			: (void **)avPlayerListNodeAtSrc(core->m_srcSentinel, 0, 0);
		struct AvDemuxFull *demux =
			(struct AvDemuxFull *)avPlayerHeapCalloc(1, sizeof(*demux));
		if (demux != NULL) {
			demux->m_duration = -1;
			SceKernelLwMutexOptParam opt;
			sceClibMemset(&opt, 0, sizeof(opt));
			opt.size = sizeof(opt);
			sceKernelCreateLwMutex(&demux->m_mutex,
					       "Stl Handler Mutex ", 0, 0, &opt);
			demux->m_sentinel = avCoreAllocNode(NULL);
			demux->m_threadId = -1;
			demux->m_dbgLevel = 2;
		}
		core->m_demux = demux;
		if (avPlayerDemuxAddSource(demux, core->m_sourceFilter, &core->m_memAlloc,
					   &core->m_evtRep, *first, (int)core->m_nextSrcId,
					   (int)core->m_vidBufSize, core->m_dbgLevel) < 0)
			avPlayerLogError(core->m_dbgLevel, "AddSource", 85,
					 " Add Source Failed ");
		srcId = core->m_nextSrcId;
		retId = srcId;
		core->m_curSrcId = srcId;
	}
	core->m_nextSrcId = srcId + 1;
	return (int)retId;
}

/* 0x810b7dc8 */
int avPlayerCoreStreamCount(void *corePtr)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int count = avPlayerDemuxGetStreamCount(core->m_demux);
	if (core->m_streamCount == 0 && count > 0) {
		for (int i = 0; i < count; ++i) {
			void *desc = avPlayerHeapCalloc(1, sizeof(struct AvStreamDesc));
			if (core->m_sourceFilter->m_vtable->m_getStreamInfo(
				    core->m_sourceFilter, (uint32_t)i, desc) < 0) {
				for (uint32_t j = 0; j < core->m_streamCount; ++j) {
					void **slot = (j >= core->m_streamCount)
						? (void **)avPlayerListNodeAtStream(core->m_streamSentinel, 0, 0)
						: (void **)avPlayerListNodeAtStream(core->m_streamHead, 0, (int)j);
					avPlayerHeapFree(*slot);
				}
				while (core->m_streamCount != 0) {
					SceLibKernel_A7819967(&core->m_streamMutex, 1, NULL);
					struct AvCoreListNode *tail = core->m_streamTail;
					if (core->m_streamCount != 0 && tail != NULL) {
						struct AvCoreListNode *prev = (struct AvCoreListNode *)
							avPlayerListNodePrevStream(tail, tail);
						if (prev != NULL)
							prev->m_next = NULL;
						avPlayerHeapFree(tail);
						core->m_streamTail = prev;
						core->m_streamCount--;
						core->m_streamBytes -= sizeof(*tail);
					}
					SceLibKernel_499EA781(&core->m_streamMutex, 1);
				}
				avPlayerHeapFree(desc);
				return 0;
			}
			SceLibKernel_A7819967(&core->m_streamMutex, 1, NULL);
			struct AvCoreListNode *node = avCoreAllocNode(desc);
			if (core->m_streamTail != NULL) {
				core->m_streamTail->m_next = node;
				node->m_prev = core->m_streamTail;
			} else {
				core->m_streamHead = node;
			}
			core->m_streamTail = node;
			core->m_streamCount++;
			core->m_streamBytes += sizeof(*node);
			SceLibKernel_499EA781(&core->m_streamMutex, 1);
		}
	}
	avPlayerLogInfo(core->m_dbgLevel, "StreamCount", 113, " Stream Count: %d ", count);
	return count;
}

static struct AvStreamDesc *avCoreGetStreamDesc(struct AvCoreLayout *core, uint32_t idx)
{
	struct AvStreamDesc **slot = (idx >= core->m_streamCount)
		? (struct AvStreamDesc **)avPlayerListNodeAtStream(core->m_streamSentinel, 0, 0)
		: (struct AvStreamDesc **)avPlayerListNodeAtStream(core->m_streamHead, 0, (int)idx);
	return *slot;
}

/* 0x810b7f28 */
int avPlayerCoreGetStreamInfo(void *corePtr, uint32_t idx, SceAvPlayerStreamInfo *info)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	if (idx >= core->m_streamCount) {
		avPlayerLogError(core->m_dbgLevel, "GetStreamInfo", 486,
				 " Cannot find Stream Index ");
		return -1;
	}
	sceClibMemset(info, 0, sizeof(*info));
	info->duration = (uint64_t)avPlayerScaleTime(avCoreGetStreamDesc(core, idx)->m_duration, 10, 0);
	info->startTime = (uint64_t)avCoreGetStreamDesc(core, idx)->m_startTime;

	if (avCoreGetStreamDesc(core, idx)->m_type == SCE_AVPLAYER_VIDEO) {
		info->type = SCE_AVPLAYER_VIDEO;
		info->details.video.width = (avCoreGetStreamDesc(core, idx)->m_width + 15u) & ~15u;
		info->details.video.height = (avCoreGetStreamDesc(core, idx)->m_height + 15u) & ~15u;
		info->details.video.languageCode[0] = avCoreGetStreamDesc(core, idx)->m_language[0];
		info->details.video.languageCode[1] = avCoreGetStreamDesc(core, idx)->m_language[1];
		info->details.video.languageCode[2] = avCoreGetStreamDesc(core, idx)->m_language[2];
		info->details.video.languageCode[3] = avCoreGetStreamDesc(core, idx)->m_language[3];
		info->details.video.aspectRatio = (float)avCoreGetStreamDesc(core, idx)->m_aspectNum;
	} else if (avCoreGetStreamDesc(core, idx)->m_type == SCE_AVPLAYER_AUDIO) {
		info->type = SCE_AVPLAYER_AUDIO;
		info->details.audio.channelCount = avCoreGetStreamDesc(core, idx)->m_channels;
		info->details.audio.sampleRate = avCoreGetStreamDesc(core, idx)->m_sampleRate;
		info->details.audio.languageCode[0] = avCoreGetStreamDesc(core, idx)->m_language[0];
		info->details.audio.languageCode[1] = avCoreGetStreamDesc(core, idx)->m_language[1];
		info->details.audio.languageCode[2] = avCoreGetStreamDesc(core, idx)->m_language[2];
		info->details.audio.languageCode[3] = avCoreGetStreamDesc(core, idx)->m_language[3];
	} else {
		info->type = SCE_AVPLAYER_UNKNOWN;
	}
	return 0;
}

/* 0x810b82a8 */
int avPlayerCoreSetVideoDecoder(void *corePtr, void *dec)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	if (dec == NULL)
		return -1;
	core->m_audioDec = dec;
	return 0;
}

/* 0x810b82ba */
int avPlayerCoreSetAudioDecoder(void *corePtr, void *dec)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	if (dec == NULL)
		return -1;
	core->m_videoDec = dec;
	return 0;
}

static struct AvTrackNode *avCoreGetTrack(struct AvCoreLayout *core, uint32_t idx)
{
	struct AvTrackNode **slot = (idx >= core->m_trackCount)
		? (struct AvTrackNode **)avPlayerListNodeAtTrack(core->m_trackSentinel, 0, 0)
		: (struct AvTrackNode **)avPlayerListNodeAtTrack(core->m_trackHead, 0, (int)idx);
	return *slot;
}

/* 0x810b8940 */
int avPlayerCoreTransitionState(void *corePtr, int state)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int8_t nextState = (int8_t)state;
	int evt = 0;
	avPlayerLogInfo(core->m_dbgLevel, "ChangeFlowState", 325,
			"State changed to %d ", (int)nextState);
	switch (nextState) {
	case 3:
		evt = 2;
		break;
	case 4:
		evt = 3;
		break;
	case 7:
		evt = 1;
		break;
	case 9:
		evt = 4;
		break;
	case 13:
		evt = 5;
		break;
	default:
		break;
	}
	core->m_evtRep.eventCallback(core->m_evtRep.objectPointer, evt,
				     (void *)(uintptr_t)core->m_curSrcId, NULL);
	avPlayerStateMachineSet(&core->m_stateMachine, nextState);
	return 0;
}

/* 0x810b89ba */
int avPlayerCoreStart(void *corePtr)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int st = avPlayerStateMachineGet(&core->m_stateMachine);
	if (st != 3 && st != 8)
		return -1;
	avPlayerStateMachineSet(&core->m_stateMachine, 14);

	int startedVideo = -1;
	for (uint32_t i = 0; i < core->m_trackCount; ++i) {
		struct AvTrackNode *track = avCoreGetTrack(core, i);
		if (track->m_desc->m_type == SCE_AVPLAYER_VIDEO && startedVideo < 0) {
			if (avPlayerDecStartVideo(track->m_decoder, (int)core->m_vidBufSize + 10,
						  "avPlayer VideoDec") < 0) {
				avPlayerLogError(core->m_dbgLevel, "Start", 663,
						 "Video Decoder thread creation failed");
				avPlayerStateMachineSet(&core->m_stateMachine, 3);
				return -1;
			}
			avPlayerLogInfo(core->m_dbgLevel, "Start", 668, " VideoDec thread started ");
			startedVideo = 1;
		} else if (track->m_desc->m_type == SCE_AVPLAYER_AUDIO) {
			if (avPlayerDecStartAudio(track->m_decoder, (int)core->m_vidBufSize + 10,
						  "avPlayer AudioDec") < 0) {
				avPlayerLogError(core->m_dbgLevel, "Start", 677,
						 "Audio Decoder thread creation failed");
				avPlayerStateMachineSet(&core->m_stateMachine, 3);
				return -1;
			}
			avPlayerLogInfo(core->m_dbgLevel, "Start", 681, " AudioDec thread started ");
		}
		track->m_enabled = 1;
	}

	int err = avPlayerDemuxStart(core->m_demux);
	if (err < 0) {
		avPlayerLogError(core->m_dbgLevel, "Start", 689, "Demux thread creation failed");
		avPlayerStateMachineSet(&core->m_stateMachine, 3);
		return -1;
	}
	avPlayerLogInfo(core->m_dbgLevel, "Start", 693, " Demux thread started ");
	avPlayerCoreTransitionState(core, 4);
	return err;
}

/* 0x810b8bd8 */
int avPlayerCoreStop(void *corePtr)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int st = avPlayerStateMachineGet(&core->m_stateMachine);
	if (st != 14 && st != 4 && st != 3 && st != 8) {
		if (st == 7)
			avPlayerLogError(core->m_dbgLevel, "Stop", 705,
					 " Failed to stop, already in Stop state ");
		else
			avPlayerLogError(core->m_dbgLevel, "Stop", 707,
					 " Failed to stop, Invalid state %d ", st);
		return -1;
	}
	while (avPlayerStateMachineGet(&core->m_stateMachine) == 14)
		sceKernelDelayThread(90);

	if (avPlayerCoreTransitionState(core, 7) < 0) {
		avPlayerLogError(core->m_dbgLevel, "Stop", 716, " cannot perform stop");
		return -1;
	}
	for (uint32_t i = 0; i < core->m_trackCount; ++i) {
		struct AvTrackNode *track = avCoreGetTrack(core, i);
		if (avPlayerDecStop(track->m_decoder) < 0) {
			avPlayerLogError(core->m_dbgLevel, "Stop", 723,
					 " Failed to stop Decoder thread");
			return -1;
		}
	}
	if (avPlayerDemuxStop(core->m_demux) < 0) {
		avPlayerLogError(core->m_dbgLevel, "Stop", 730, " Failed to stop Demux thread");
		return -1;
	}
	return 0;
}

/* 0x810b8d5a */
int avPlayerCoreSyncOtherAudio(void *corePtr, int *activeIdx, int *unused, int *firstIdx)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	(void)unused;
	sceKernelLockMutex(core->m_trackEnableMutex, 1, NULL);
	for (uint32_t i = 0; i < core->m_trackCount; ++i) {
		if ((int)i == *activeIdx)
			continue;
		if (avCoreGetTrack(core, i)->m_desc->m_type != SCE_AVPLAYER_AUDIO)
			continue;
		if (avPlayerOutPoolCount(avCoreGetTrack(core, i)->m_outputPool) <= 0)
			continue;
		if (avCoreGetTrack(core, i)->m_curFrame != NULL) {
			if ((int)i == *firstIdx)
				avPlayerClockReset(core->m_avClock, 0,
						   avCoreGetTrack(core, i)->m_curFrame->m_pts);
			void *old = avPlayerOutPoolPop(avCoreGetTrack(core, i)->m_outputPool, 0);
			if (old != NULL)
				avPlayerHeapFree(old);
			avCoreGetTrack(core, i)->m_curFrame = NULL;
		}
		avCoreGetTrack(core, i)->m_curFrame = (struct AvCoreFrameItem *)
			avPlayerOutPoolPeek(avCoreGetTrack(core, i)->m_outputPool);
	}
	return sceKernelUnlockMutex(core->m_trackEnableMutex, 1);
}

/* 0x810b8f24 */
int avPlayerCoreGetAudioData(void *corePtr, SceAvPlayerFrameInfo *outFrame)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int activeIdx = -1;
	int firstIdx = -1;
	int ret = 0;

	int st = avPlayerStateMachineGet(&core->m_stateMachine);
	if (st == 10 || st == 11 || st < 4)
		return 0;

	for (uint32_t i = 0; i < core->m_trackCount; ++i) {
		if (avCoreGetTrack(core, i)->m_desc->m_type == SCE_AVPLAYER_AUDIO) {
			if (firstIdx < 0)
				firstIdx = (int)i;
			if (activeIdx < 0 && avCoreGetTrack(core, i)->m_enabled != 0)
				activeIdx = (int)i;
		}
	}
	if ((firstIdx & activeIdx) < 0)
		return 0;

	int syncIdx = (activeIdx < 0) ? firstIdx : activeIdx;
	avPlayerCoreSyncOtherAudio(core, &syncIdx, &activeIdx, &firstIdx);
	if (activeIdx < 0)
		activeIdx = firstIdx;

	st = avPlayerStateMachineGet(&core->m_stateMachine);
	if ((st == 4 || st == 8) &&
	    avPlayerOutPoolIsLow(avCoreGetTrack(core, (uint32_t)activeIdx)->m_outputPool) == 0) {
		struct AvTrackNode *track = avCoreGetTrack(core, (uint32_t)activeIdx);
		if (core->m_resyncEnabled != 0 && track->m_enabled != 0 &&
		    track->m_curFrame != NULL && track->m_curFrame->m_isEos == 1 &&
		    core->m_videoEosAck == 0) {
			avDemuxAtomicSet(&core->m_audioEosAck, 1);
			return 0;
		}
		core->m_videoEosAck = 0;
		if (track->m_curFrame != NULL) {
			if (track->m_curFrame->m_consumedBytes >= track->m_curFrame->m_sizeOrHeight) {
				void *old = avPlayerOutPoolPop(track->m_outputPool, 0);
				if (old != NULL)
					avPlayerHeapFree(old);
				track->m_curFrame = (struct AvCoreFrameItem *)
					avPlayerOutPoolPeek(track->m_outputPool);
			}
		} else {
			track->m_curFrame = (struct AvCoreFrameItem *)
				avPlayerOutPoolPeek(track->m_outputPool);
		}
		if (track->m_curFrame == NULL)
			return 0;
		if (firstIdx == activeIdx)
			avPlayerClockReset(core->m_avClock, 0, track->m_curFrame->m_pts);

		outFrame->pData = track->m_curFrame->m_buffer + track->m_curFrame->m_consumedBytes;
		track->m_curFrame->m_consumedBytes += 4096u;
		outFrame->timeStamp = (uint64_t)avPlayerScaleTime(track->m_curFrame->m_pts, 90, 0);
		outFrame->details.audio.sampleRate = track->m_desc->m_sampleRate;
		outFrame->details.audio.channelCount = track->m_desc->m_channels;
		outFrame->details.audio.size = 4096u;
		if (track->m_enabled != 0)
			ret = 1;
		outFrame->details.audio.sampleRate *= (track->m_curFrame->m_sizeOrHeight >> 12);
		if (core->m_muteAudio != 0)
			return 0;
	} else {
		avPlayerStateMachineGet(&core->m_stateMachine);
		if (avPlayerStateMachineGet(&core->m_stateMachine) == 13 &&
		    avPlayerOutPoolIsLow(
			    avCoreGetTrack(core, (uint32_t)activeIdx)->m_outputPool) == 0) {
			avPlayerCoreTransitionState(core, 4);
		}
	}
	return ret;
}

/* 0x810b9468 */
int avPlayerCoreGetVideoData(void *corePtr, SceAvPlayerFrameInfo *outFrame)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int activeIdx = -1;
	int firstIdx = -1;
	int hasAudio = 0;
	int ret = 0;

	sceClibMemset(outFrame, 0, sizeof(*outFrame));
	int st = avPlayerStateMachineGet(&core->m_stateMachine);
	if (st != 4 && st != 8)
		return 0;

	for (uint32_t i = 0; i < core->m_trackCount; ++i) {
		struct AvTrackNode *track = avCoreGetTrack(core, i);
		if (track->m_desc->m_type == SCE_AVPLAYER_VIDEO) {
			firstIdx = (int)i;
			if (track->m_enabled != 0)
				activeIdx = (int)i;
		}
		if (track->m_desc->m_type == SCE_AVPLAYER_AUDIO && track->m_enabled != 0)
			hasAudio = 1;
	}
	if ((activeIdx & firstIdx) < 0)
		return 0;

	int syncState = avPlayerClockCheckSync(core->m_avClock);
	if (syncState == 0)
		core->m_videoStarted = 1;

	if (hasAudio == 0 && avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame != NULL)
		avPlayerClockReset(core->m_avClock, 0,
				   avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_pts);

	if (core->m_resyncEnabled != 0 && hasAudio == 1 &&
	    avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame != NULL &&
	    avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_isEos == 1) {
		if (core->m_audioEosAck != 1) {
			avPlayerLogInfo(core->m_dbgLevel, "GetVideoData", 921,
					" Waiting for both Audio & Video to end rendering for resync ");
			return 0;
		}
		avPlayerClockSyncResume(core->m_avClock);
		avDemuxAtomicSet(&core->m_videoEosAck, 1);
		avDemuxAtomicSet(&core->m_audioEosAck, 0);
		avPlayerLogInfo(core->m_dbgLevel, "GetVideoData", 919,
				" AvSync Reset performed ");
	}

	switch (syncState) {
	case 2:
		if (hasAudio == 1 && core->m_videoStarted == 0)
			return 0;
		if (avPlayerOutPoolCount(
			    avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool) > 0) {
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame =
				(struct AvCoreFrameItem *)avPlayerOutPoolPeek(
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool);
			struct AvCoreFrameItem *popped =
				(struct AvCoreFrameItem *)avPlayerOutPoolPop(
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool, 0);
			if (popped != NULL) {
				avPlayerClockMarkPause(core->m_avClock, 0, popped->m_pts);
				avPlayerHeapFree(popped);
			}
		}
		return ret;
	case 3:
		if (avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame != NULL) {
			void *old = avPlayerOutPoolPop(
				avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool, 0);
			if (old != NULL)
				avPlayerHeapFree(old);
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame = NULL;
		}
		if (avPlayerOutPoolCount(
			    avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool) > 0) {
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame =
				(struct AvCoreFrameItem *)avPlayerOutPoolPeek(
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool);
			if (avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame != NULL) {
				avPlayerClockMarkPause(
					core->m_avClock, 0,
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_pts);
				void *old = avPlayerOutPoolPop(
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool, 0);
				if (old != NULL) {
					avPlayerHeapFree(old);
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame = NULL;
				}
			}
		}
		/* fall through */
	case 0:
		if (avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame != NULL) {
			void *old = avPlayerOutPoolPop(
				avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool, 0);
			if (old != NULL)
				avPlayerHeapFree(old);
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame = NULL;
		}
		if (avPlayerOutPoolCount(
			    avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool) <= 0)
			return ret;
		avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame =
			(struct AvCoreFrameItem *)avPlayerOutPoolPeek(
				avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool);
		if (avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame == NULL)
			return 0;
		avPlayerClockMarkPause(
			core->m_avClock, 0,
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_pts);
		outFrame->pData = avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_buffer;
		outFrame->timeStamp = (uint64_t)avPlayerScaleTime(
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_pts, 90, 0);
		outFrame->details.video.width =
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_width;
		outFrame->details.video.height =
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_sizeOrHeight;
		return (avCoreGetTrack(core, (uint32_t)firstIdx)->m_enabled == 1) ? 1 : 0;
	case 1:
		return ret;
	case 4:
		if (avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame == NULL &&
		    avPlayerOutPoolCount(
			    avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool) > 1) {
			avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame =
				(struct AvCoreFrameItem *)avPlayerOutPoolPeek(
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_outputPool);
			if (avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame != NULL)
				avPlayerClockMarkPause(
					core->m_avClock, 0,
					avCoreGetTrack(core, (uint32_t)firstIdx)->m_curFrame->m_pts);
		}
		return ret;
	default:
		avPlayerLogError(core->m_dbgLevel, "GetVideoData", 1001,
				 "SCE_AVBASECLOCK_default ");
		return ret;
	}
}

/* 0x810b9d36 */
int avPlayerCoreIsActive(void *corePtr)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int videoOut = 0;
	int audioOut = 0;
	int queued = 0;
	for (uint32_t i = 0; i < core->m_trackCount; ++i) {
		struct AvTrackNode *track = avCoreGetTrack(core, i);
		if (track->m_enabled == 0)
			continue;
		if (track->m_desc->m_type == SCE_AVPLAYER_VIDEO && track->m_outputPool != NULL)
			videoOut = avPlayerPoolCount(track->m_outputPool);
		if (track->m_desc->m_type == SCE_AVPLAYER_AUDIO && track->m_outputPool != NULL)
			audioOut = avPlayerPoolCount(track->m_outputPool);
		if (track->m_inputPool != NULL)
			queued += avPlayerQueueGetCount(track->m_inputPool);
	}
	int st = avPlayerStateMachineGet(&core->m_stateMachine);
	return (st != 8 || queued > 0 || audioOut > 2 || videoOut > 1) &&
	       (avPlayerStateMachineGet(&core->m_stateMachine) != 7);
}

struct AvCoreOutPoolInit {
	uint32_t m_freeHead[7];                 /* 0x00..0x1B */
	struct AvCoreListNode *m_freeSentinel;  /* 0x1C */
	SceKernelLwMutexWork m_freeMutex;       /* 0x20..0x3F */
	uint32_t m_filledHead[7];               /* 0x40..0x5B */
	struct AvCoreListNode *m_filledSentinel;/* 0x5C */
	SceKernelLwMutexWork m_filledMutex;     /* 0x60..0x7F */
	uint32_t m_poolTail[8];                 /* 0x80..0x9F */
	uint32_t m_poolPad[10];                 /* 0xA0..0xC7 */
};

struct AvCoreAuFifoInit {
	uint32_t m_listHead[7];                 /* 0x00..0x1B */
	struct AvCoreListNode *m_sentinel;      /* 0x1C */
	SceKernelLwMutexWork m_listMutex;       /* 0x20..0x3F */
	uint32_t m_state[3];                    /* 0x40..0x4B */
	uint32_t m_meta[11];                    /* 0x4C..0x77 */
	int32_t m_dbgLevel;                     /* 0x78 */
	uint32_t m_tailAlign;                   /* 0x7C */
};

struct AvCoreDecInit {
	uint32_t m_head[4];                     /* 0x00..0x0F */
	int64_t m_pts;                          /* 0x10..0x17 */
	uint32_t m_mid[2];                      /* 0x18..0x1F */
	uint32_t m_state;                       /* 0x20 */
	uint32_t m_flag;                        /* 0x24 */
	SceUID m_mutex;                         /* 0x28 */
	uint32_t m_dbgLevel;                    /* 0x2C */
};

/* 0x810b82ce */
int avPlayerCoreInitTrack(void *corePtr, void *trackPtr, SceSize auBufSize)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	struct AvTrackNode *track = (struct AvTrackNode *)trackPtr;

	struct AvCoreOutPoolInit *outPool =
		(struct AvCoreOutPoolInit *)avPlayerHeapCalloc(32, sizeof(*outPool));
	if (outPool != NULL) {
		sceClibMemset(outPool->m_freeHead, 0, sizeof(outPool->m_freeHead));
		SceKernelLwMutexOptParam opt;
		sceClibMemset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		sceKernelCreateLwMutex(&outPool->m_freeMutex, "Stl Handler Mutex ", 0, 0, &opt);
		void *zero = NULL;
		outPool->m_freeSentinel = avCoreAllocNode(zero);

		sceClibMemset(outPool->m_filledHead, 0, sizeof(outPool->m_filledHead));
		SceKernelLwMutexOptParam filledOpt;
		sceClibMemset(&filledOpt, 0, sizeof(filledOpt));
		filledOpt.size = sizeof(filledOpt);
		sceKernelCreateLwMutex(&outPool->m_filledMutex, "Stl Handler Mutex ", 0, 0, &filledOpt);
		outPool->m_filledSentinel = avCoreAllocNode(zero);
		sceClibMemset(outPool->m_poolTail, 0, sizeof(outPool->m_poolTail));
	}
	track->m_outputPool = outPool;

	struct AvCoreDecInit *dec =
		(struct AvCoreDecInit *)avPlayerHeapCalloc(4, sizeof(*dec));
	if (dec != NULL) {
		dec->m_head[0] = 0;
		dec->m_head[1] = 0;
		dec->m_head[2] = 0;
		dec->m_head[3] = 0;
		dec->m_pts = -1;
		dec->m_mid[0] = 0;
		dec->m_mid[1] = 0;
		dec->m_flag = 0;
		dec->m_dbgLevel = 2;
		dec->m_mutex = 0;
		SceUID mtx = sceKernelCreateMutex("CoreDecoder", 0x2000u, 0, NULL);
		dec->m_mutex = (mtx >= 0) ? mtx : 0;
	}
	track->m_decoder = dec;

	struct AvStreamDesc *desc = track->m_desc;
	int totalSize = 0;
	int slotSize = 0;
	uint32_t poolCount = 0;
	void *poolMem = NULL;
	int extraArg = 0;

	if (desc->m_type == 0) {
		uint32_t alignedW = (desc->m_width + 15u) & ~15u;
		uint32_t alignedH = (desc->m_height + 15u) & ~15u;
		int32_t audBufs = core->m_audBufSize;
		extraArg = (int)core->m_evtMeta[5];
		poolCount = (uint32_t)(audBufs - 1);
		slotSize = (int)((3u * alignedW * alignedH) >> 1);
		totalSize = slotSize * audBufs;
		if (core->m_memAlloc.allocateTexture != NULL) {
			poolMem = core->m_memAlloc.allocateTexture(
				core->m_memAlloc.objectPointer, 32, (uint32_t)totalSize);
		} else {
			avPlayerLogError(core->m_dbgLevel, "avGraphicsMemAlign", 468,
					 " texture allocation fun not found ");
		}
		track->m_textureMem = poolMem;
		if (poolMem == NULL) {
			avPlayerLogError(core->m_dbgLevel, "EnableDecoder", 541,
					 " Video Frame Output Memory of %d cannot be allocated ",
					 totalSize);
			return -1;
		}
	} else if (desc->m_type == 1) {
		extraArg = (int)core->m_evtMeta[4];
		auBufSize = 0x20000u;
		totalSize = 0x20000;
		slotSize = 0x8000;
		poolCount = 3;
		poolMem = core->m_memAlloc.allocate(
			core->m_memAlloc.objectPointer, 32, 0x20000u);
		sceClibMemset(poolMem, 0, 0x20000u);
		track->m_textureMem = poolMem;
		if (poolMem == NULL) {
			avPlayerLogError(core->m_dbgLevel, "EnableDecoder", 558,
					 " Audio Frame Output Memory of %d cannot be allocated ",
					 0x20000);
			return -1;
		}
	} else {
		avPlayerLogError(core->m_dbgLevel, "EnableDecoder", 563,
				 " Invalid Stream Type ");
		return -1;
	}

	avPlayerOutPoolInit(track->m_outputPool, totalSize, slotSize, poolCount,
			    (uint8_t *)poolMem, "decbuff");

	void *auMem = NULL;
	if (auBufSize != 0) {
		auMem = core->m_memAlloc.allocate(
			core->m_memAlloc.objectPointer, 1, auBufSize);
		sceClibMemset(auMem, 0, auBufSize);
	} else {
		avPlayerLogError(core->m_dbgLevel, "avMemAlign", 436,
				 "Error in allocation size");
	}
	track->m_cropObj = auMem;
	if (auMem == NULL) {
		avPlayerLogError(core->m_dbgLevel, "EnableDecoder", 570,
				 " AU buffer of %d cannot be allocated ", (int)auBufSize);
		return -1;
	}
	sceClibMemset(auMem, 0, auBufSize);

	struct AvCoreAuFifoInit *auFifo =
		(struct AvCoreAuFifoInit *)avPlayerHeapCalloc(1, sizeof(*auFifo));
	if (auFifo != NULL) {
		int dbgLevel = core->m_dbgLevel;
		sceClibMemset(auFifo->m_listHead, 0, sizeof(auFifo->m_listHead));
		SceKernelLwMutexOptParam opt;
		sceClibMemset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		sceKernelCreateLwMutex(&auFifo->m_listMutex, "Stl Handler Mutex ", 0, 0, &opt);
		void *zero = NULL;
		auFifo->m_sentinel = avCoreAllocNode(zero);
		auFifo->m_state[0] = 0;
		auFifo->m_state[1] = 0;
		auFifo->m_state[2] = 0;
		auFifo->m_dbgLevel = dbgLevel;
	}
	track->m_inputPool = auFifo;
	if (avPlayerAuFifoInit(auFifo, auBufSize, track->m_cropObj, "FilterAu") < 0) {
		avPlayerLogError(core->m_dbgLevel, "EnableDecoder", 579,
				 " Cannot Initialze AU buffer for decoder with size: %d ",
				 (int)auBufSize);
		return -1;
	}
	avPlayerCropUpdate(track->m_decoder, track->m_inputPool, extraArg, track->m_outputPool);
	int ret = avPlayerDecInitCodec(track->m_decoder, track->m_desc,
				       &core->m_memAlloc, core->m_dbgLevel);
	if (ret < 0) {
		avPlayerLogError(core->m_dbgLevel, "EnableDecoder", 588,
				 " Cannot supply details to decoder filter ");
		return -1;
	}
	return ret;
}

/* 0x810b86f4 */
int avPlayerCoreEnableStream(void *corePtr, uint32_t streamIdx)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	int st = avPlayerStateMachineGet(&core->m_stateMachine);
	if (st == 8 || st == 7) {
		avPlayerLogError(core->m_dbgLevel, "EnableStream", 598,
				 " Cannot Enable stream, state in %d ",
				 avPlayerStateMachineGet(&core->m_stateMachine));
		return -1;
	}
	if (streamIdx < core->m_trackCount) {
		sceKernelLockMutex(core->m_trackEnableMutex, 1, NULL);
		struct AvTrackNode *track = avCoreGetTrack(core, streamIdx);
		track->m_enabled = 1;
		sceKernelUnlockMutex(core->m_trackEnableMutex, 1);
		avPlayerLogInfo(core->m_dbgLevel, "EnableStream", 612,
				" Enabled Stream:\t%d ", streamIdx);
		return 0;
	}
	avPlayerStateMachineSet(&core->m_stateMachine, 14);
	struct AvTrackNode *track =
		(struct AvTrackNode *)avPlayerHeapCalloc(1, sizeof(*track));
	track->m_curFrame = NULL;
	track->m_desc = avCoreGetStreamDesc(core, streamIdx);
	int meta = avPlayerDemuxGetStreamMeta(core->m_demux, streamIdx);
	int ret = avPlayerCoreInitTrack(core, track, meta);

	SceLibKernel_A7819967(&core->m_trackMutex, 1, NULL);
	struct AvCoreListNode *node = avCoreAllocNode(track);
	if (core->m_trackTail != NULL) {
		core->m_trackTail->m_next = node;
		node->m_prev = core->m_trackTail;
	} else {
		core->m_trackHead = node;
	}
	core->m_trackTail = node;
	core->m_trackCount++;
	core->m_trackBytes += sizeof(*node);
	SceLibKernel_499EA781(&core->m_trackMutex, 1);

	if (ret < 0) {
		avPlayerLogError(core->m_dbgLevel, "EnableStream", 621,
				 " Cannot create & enable Stream:\t%d ", track);
		if (avPlayerStateMachineGet(&core->m_stateMachine) == 14)
			avPlayerStateMachineSet(&core->m_stateMachine, 3);
		return -1;
	}
	avPlayerDemuxSelectStream(core->m_demux, streamIdx, track->m_inputPool);
	avPlayerLogInfo(core->m_dbgLevel, "EnableStream", 628,
			" Added & Enabled Stream:\t%d\t", streamIdx);
	if (avPlayerStateMachineGet(&core->m_stateMachine) == 14)
		avPlayerStateMachineSet(&core->m_stateMachine, 3);
	return 0;
}

/* 0x810b9f0e */
int avPlayerCoreIsBuffering(void *corePtr)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	return avPlayerStateMachineGet(&core->m_stateMachine) == 8;
}

/* 0x810b9f28 */
int avPlayerCoreClose(void *corePtr)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	avPlayerCoreStop(core);
	if (core->m_demux != NULL) {
		for (uint32_t i = 0; i < core->m_trackCount; ++i) {
			struct AvTrackNode *track = avCoreGetTrack(core, i);
			track->m_enabled = 0;
			if (avPlayerDecShutdown(avCoreGetTrack(core, i)->m_decoder) < 0)
				avPlayerLogError(core->m_dbgLevel, "Finalize", 1058,
						 " Failed to Shutdown Decoder");
		}
		if (avPlayerDemuxShutdown(core->m_demux) < 0)
			avPlayerLogError(core->m_dbgLevel, "Finalize", 1068,
					 " Failed to Shutdown Demux");

		for (uint32_t i = 0; i < core->m_trackCount; ++i) {
			struct AvTrackNode *track = avCoreGetTrack(core, i);
			if (track->m_desc->m_type == 0) {
				void *texMem = avCoreGetTrack(core, i)->m_textureMem;
				if (core->m_memAlloc.deallocateTexture != NULL)
					core->m_memAlloc.deallocateTexture(
						core->m_memAlloc.objectPointer, texMem);
				else
					avPlayerLogError(core->m_dbgLevel, "avGraphicsFree", 477,
							 " texture deallocation fun not found ");
			} else {
				void *texMem = avCoreGetTrack(core, i)->m_textureMem;
				core->m_memAlloc.deallocate(core->m_memAlloc.objectPointer, texMem);
			}
			struct AvPoolCleanup *inPool =
				(struct AvPoolCleanup *)avCoreGetTrack(core, i)->m_inputPool;
			if (inPool != NULL) {
				sceClibMspaceDestroy(inPool->m_mspace);
				if (inPool->m_extOwned0 == 0) {
					if (inPool->m_listIter0 != NULL)
						avPlayerHeapFree(inPool->m_listIter0);
					if (inPool->m_listCursor0 != NULL)
						avPlayerHeapFree(inPool->m_listCursor0);
					if (inPool->m_listSentinel0 != NULL)
						avPlayerHeapFree(inPool->m_listSentinel0);
				}
				sceKernelDeleteLwMutex(&inPool->m_mutex0);
				avPlayerHeapFree(inPool);
			}
			struct AvPoolCleanup *outPool =
				(struct AvPoolCleanup *)avCoreGetTrack(core, i)->m_outputPool;
			if (outPool != NULL) {
				if (outPool->m_extOwned1 == 0) {
					if (outPool->m_listIter1 != NULL)
						avPlayerHeapFree(outPool->m_listIter1);
					if (outPool->m_listCursor1 != NULL)
						avPlayerHeapFree(outPool->m_listCursor1);
					if (outPool->m_listSentinel1 != NULL)
						avPlayerHeapFree(outPool->m_listSentinel1);
				}
				sceKernelDeleteLwMutex(&outPool->m_mutex1);
				if (outPool->m_extOwned0 == 0) {
					if (outPool->m_listIter0 != NULL)
						avPlayerHeapFree(outPool->m_listIter0);
					if (outPool->m_listCursor0 != NULL)
						avPlayerHeapFree(outPool->m_listCursor0);
					if (outPool->m_listSentinel0 != NULL)
						avPlayerHeapFree(outPool->m_listSentinel0);
				}
				sceKernelDeleteLwMutex(&outPool->m_mutex0);
				avPlayerHeapFree(outPool);
			}
			avPlayerAuFifoDestroy(avCoreGetTrack(core, i)->m_inputPool);
			core->m_memAlloc.deallocate(core->m_memAlloc.objectPointer,
						    avCoreGetTrack(core, i)->m_cropObj);
			struct AvDecCleanup *dec =
				(struct AvDecCleanup *)avCoreGetTrack(core, i)->m_decoder;
			if (dec != NULL) {
				sceKernelCloseMutex(dec->m_mutex);
				avPlayerHeapFree(dec);
			}
			avPlayerHeapFree(avCoreGetTrack(core, i));
		}

		while (core->m_trackCount != 0) {
			SceLibKernel_A7819967(&core->m_trackMutex, 1, NULL);
			struct AvCoreListNode *tail = core->m_trackTail;
			if (core->m_trackCount != 0 && tail != NULL) {
				struct AvCoreListNode *prev = (struct AvCoreListNode *)
					avPlayerListNodePrevStream(tail, tail);
				if (prev != NULL)
					prev->m_next = NULL;
				avPlayerHeapFree(tail);
				core->m_trackTail = prev;
				core->m_trackCount--;
				core->m_trackBytes -= sizeof(*tail);
			}
			SceLibKernel_499EA781(&core->m_trackMutex, 1);
		}

		struct AvDemuxCleanup *demux = (struct AvDemuxCleanup *)core->m_demux;
		if (demux != NULL) {
			if (demux->m_extOwned == 0) {
				if (demux->m_bufA != NULL)
					avPlayerHeapFree(demux->m_bufA);
				if (demux->m_bufB != NULL)
					avPlayerHeapFree(demux->m_bufB);
				if (demux->m_bufC != NULL)
					avPlayerHeapFree(demux->m_bufC);
			}
			sceKernelDeleteLwMutex(&demux->m_mutex);
			avPlayerHeapFree(demux);
		}

		for (uint32_t i = 0; i < core->m_srcCount; ++i) {
			void **slot = (i >= core->m_srcCount)
				? (void **)avPlayerListNodeAtSrc(core->m_srcSentinel, 0, 0)
				: (void **)avPlayerListNodeAtSrc(core->m_srcHead, 0, (int)i);
			avPlayerHeapFree(*slot);
		}
		while (core->m_srcCount != 0) {
			SceLibKernel_A7819967(&core->m_srcMutex, 1, NULL);
			struct AvCoreListNode *tail = core->m_srcTail;
			if (core->m_srcCount != 0 && tail != NULL) {
				struct AvCoreListNode *prev = (struct AvCoreListNode *)
					avPlayerListNodePrevDemux(tail, tail);
				if (prev != NULL)
					prev->m_next = NULL;
				avPlayerHeapFree(tail);
				core->m_srcTail = prev;
				core->m_srcCount--;
				core->m_srcBytes -= sizeof(*tail);
			}
			SceLibKernel_499EA781(&core->m_srcMutex, 1);
		}
		avPlayerStateMachineReset(&core->m_stateMachine);
	}
	return (sceSysmoduleUnloadModule(SCE_SYSMODULE_MP4) >= 0) ? 0 : -1;
}
