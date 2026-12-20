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
extern int avPlayerStateMachineGet(void *sm);
extern void avPlayerStateMachineSet(void *sm, int state);
extern int avPlayerCoreTransitionState(void *core, int state);
extern int64_t avPlayerScaleTime(int64_t val, int64_t num, int den);

extern int avPlayerDecStartVideo(void *dec, int prio, const char *name);
extern int avPlayerDecStartAudio(void *dec, int prio, const char *name);
extern int avPlayerDecStop(void *dec);

struct AvCoreListNode {
	struct AvCoreListNode *m_prev;
	void *m_value;
	struct AvCoreListNode *m_next;
};

struct AvSourceFilterVtbl {
	void *m_dtor;
	void *m_destroy;
	void *m_open;
	void *m_read;
	int (*m_shutdown)(void *self);
	int (*m_getStreamInfo)(void *self, uint32_t streamIdx, void *outInfo);
	int (*m_selectStream)(void *self, uint32_t streamIdx);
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

struct AvDemuxFull {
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
	SceKernelLwMutexWork m_mutex;           /* 0x48..0x67 */
	uint32_t m_mutexAlign;                  /* 0x68 */
	SceUID m_threadId;                      /* 0x6C */
	uint32_t m_threadMeta[2];               /* 0x70 */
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

struct AvTrackNode {
	uint8_t m_enabled;                      /* 0x00 */
	uint8_t m_enableAlign[3];               /* 0x01 */
	struct AvStreamDesc *m_desc;            /* 0x04 */
	void *m_decoder;                        /* 0x08 */
	void *m_inputPool;                      /* 0x0C */
	uint32_t m_trackMeta;                   /* 0x10 */
	void *m_outputPool;                     /* 0x14 */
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
	uint32_t m_streamSemaMeta[36];          /* 0x88..0xFB */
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

/* 0x810b9f0e */
int avPlayerCoreIsBuffering(void *corePtr)
{
	struct AvCoreLayout *core = (struct AvCoreLayout *)corePtr;
	return avPlayerStateMachineGet(&core->m_stateMachine) == 8;
}
