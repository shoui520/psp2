#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <kernel.h>

typedef void *SceClibMspace;
typedef uintptr_t SceUIntVAddr;

extern int SceLibKernel_A7819967(SceKernelLwMutexWork *mutex, int lockCount, unsigned int *pTimeout);
extern int SceLibKernel_499EA781(SceKernelLwMutexWork *mutex, int unlockCount);
extern SceClibMspace sceClibMspaceCreate(void *memblock, SceSize size);
extern void *sceClibMspaceMemalign(SceClibMspace mspace, SceSize alignment, SceSize size);
extern void *sceClibMemset(void *dst, int ch, SceSize len);
extern void *sceClibMemcpy(void *dst, const void *src, SceSize len);
extern int sceClibPrintf(const char *fmt, ...);

extern void *avPlayerHeapCalloc(int align, SceSize size);
extern void avPlayerHeapFree(void *ptr);
extern int avPlayerLogInfo(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogDebug(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogError(int level, const char *fn, int line, const char *fmt, ...);

extern int sceAudiodecGetContextSize(void *pCtrl, uint32_t codecType);
extern int sceAudiodecCreateDecoderExternal(void *pCtrl, uint32_t codecType,
					    SceUIntVAddr vaContext, uint32_t contextSize);
extern int sceAudiodecDecode(void *pCtrl);
extern int sceAudiodecDeleteDecoderExternal(void *pCtrl, SceUIntVAddr *pvaContext);

extern int sceCodecEngineOpenUnmapMemBlock(void *memBlock, uint32_t size);
extern int sceCodecEngineCloseUnmapMemBlock(int uid);
extern SceUIntVAddr sceCodecEngineAllocMemoryFromUnmapMemBlock(int uid, uint32_t size,
							       uint32_t alignment);
extern int sceCodecEngineFreeMemoryFromUnmapMemBlock(int uid, SceUIntVAddr addr);

extern int sceVideodecQueryMemSize(uint32_t codecType, void *initInfo, uint32_t *outMemSize);
extern int sceVideodecInitLibraryWithUnmapMem(uint32_t codecType, void *ctrl, void *initInfo);
extern int sceVideodecTermLibrary(uint32_t codecType);
extern int sceAvcdecQueryDecoderMemSize(uint32_t codecType, void *query, void *memSize);
extern int sceAvcdecCreateDecoder(uint32_t codecType, void *decoder, void *query);
extern int sceAvcdecDecode(const void *decoder, const void *au, void *arrayPicture);
extern int sceAvcdecDeleteDecoder(void *decoder);

extern const void *const g_avPlayerVideoDecVtbl[5];
extern const void *const g_avPlayerDecBaseVtbl[];

struct AvDecMemAlloc {
	void *m_objectPtr;
	void *(*m_alloc)(void *obj, uint32_t align, uint32_t size);
	void (*m_free)(void *obj, void *ptr);
	void *(*m_allocUnmap)(void *obj, uint32_t align, uint32_t size);
	void (*m_freeUnmap)(void *obj, void *ptr);
};

struct AvDecStreamDesc {
	uint32_t m_type;                        /* 0x00 */
	uint32_t m_codecId;                     /* 0x04 */
	uint32_t m_descMeta[17];                /* 0x08..0x4B */
	uint16_t m_channels;                    /* 0x4C */
	uint16_t m_audioAlign;                  /* 0x4E */
	uint32_t m_sampleRate;                  /* 0x50 */
	uint32_t m_bitsPerSample;               /* 0x54 */
	uint32_t m_avgBitrate;                  /* 0x58 */
	uint32_t m_videoAlign;                  /* 0x5C */
	uint32_t m_width;                       /* 0x60 */
	uint32_t m_height;                      /* 0x64 */
	uint32_t m_videoFlags;                  /* 0x68 */
	uint8_t m_maxRefFrames;                 /* 0x6C */
	uint8_t m_maxDecFrames;                 /* 0x6D */
	uint16_t m_profile;                     /* 0x6E */
	uint16_t m_level;                       /* 0x70 */
};

struct AvDecAuPacket {
	uint32_t m_meta;                        /* 0x00 */
	uint32_t m_size;                        /* 0x04 */
	uint32_t m_flags[2];                    /* 0x08 */
	uint64_t m_pts;                         /* 0x10 */
	uint64_t m_dts;                         /* 0x18 */
	uint32_t m_trackIndex;                  /* 0x20 */
	uint8_t m_trackAlign;                   /* 0x24 */
	uint8_t m_isEos;                        /* 0x25 */
	uint16_t m_eosAlign;                    /* 0x26 */
	void *m_data;                           /* 0x28 */
	uint8_t m_consumed;                     /* 0x2C */
};

struct AvDecOutFrame {
	void *m_buffer;                         /* 0x00 */
	uint32_t m_bufMeta;                     /* 0x04 */
	uint64_t m_timeStamp;                   /* 0x08 */
	uint8_t m_isEos;                        /* 0x10 */
	uint8_t m_eosAlign[3];                  /* 0x11 */
	uint32_t m_width;                       /* 0x14 */
	uint32_t m_height;                      /* 0x18 */
	uint32_t m_reserved;                    /* 0x1C */
};

struct AvAacInfo {
	uint32_t m_size;
	uint32_t m_type;
	uint32_t m_channels;
	uint32_t m_samplingRate;
	uint32_t m_reserved[3];
};

struct AvAudiodecCtrl {
	uint32_t m_size;
	void *m_pWork;
	void *m_pEs;
	uint32_t m_maxEsSize;
	uint32_t m_esSize;
	void *m_pPcm;
	uint32_t m_maxPcmSize;
	uint32_t m_pcmSize;
	uint32_t m_wordSize;
	struct AvAacInfo *m_pInfo;
};

struct AvPlayerAacDec {
	const void *const *m_vtable;            /* 0x00 */
	struct AvDecMemAlloc *m_memAlloc;       /* 0x04 */
	int32_t m_dbgLevel;                     /* 0x08 */
	struct AvAudiodecCtrl m_ctrl;           /* 0x0C..0x33 */
	struct AvAacInfo m_info;                /* 0x34..0x4F */
	volatile int32_t m_stopFlag;            /* 0x50 */
	void *m_unmapMem;                       /* 0x54 */
	int32_t m_codecEngineUid;               /* 0x58 */
	SceUIntVAddr m_ctxAddr;                 /* 0x5C */
};

struct AvVideodecInit {
	uint32_t m_size;
	uint32_t m_horizontal;
	uint32_t m_vertical;
	uint32_t m_numOfRefFrames;
	uint32_t m_numOfUid;
	uint32_t m_reserved[3];
};

struct AvVideodecCtrl {
	uint32_t m_numOfAux;
	void *m_pWork;
	uint32_t m_workSize;
	void *m_pUnmapMem;
	uint32_t m_unmapMemSize;
};

struct AvAvcdecCtrl {
	uint32_t m_handle;
	void *m_pFrameBuf;
	uint32_t m_frameBufSize;
};

struct AvAvcdecQuery {
	uint32_t m_horizontal;
	uint32_t m_vertical;
	uint32_t m_numOfRefFrames;
};

struct AvAvcdecMemSize {
	uint32_t m_frameMemSize;
};

struct AvAvcdecAu {
	uint32_t m_ptsUpper;
	uint32_t m_ptsLower;
	uint32_t m_dtsUpper;
	uint32_t m_dtsLower;
	void *m_pEsBuf;
	uint32_t m_esSize;
};

struct AvAvcdecPicture {
	uint32_t m_size;
	uint32_t m_pixelType;
	uint32_t m_framePitch;
	uint32_t m_frameWidth;
	uint32_t m_frameHeight;
	uint32_t m_cropInfo[8];
	uint32_t m_ptsUpper;
	uint32_t m_ptsLower;
	void *m_pPicture;
	uint32_t m_reserved[9];
};

struct AvAvcdecArrayPicture {
	uint32_t m_numOfOutput;
	uint32_t m_numOfElm;
	struct AvAvcdecPicture **m_pPicture;
};

struct AvPlayerAvcDec {
	const void *const *m_vtable;            /* 0x00 */
	struct AvDecMemAlloc *m_memAlloc;       /* 0x04 */
	int32_t m_dbgLevel;                     /* 0x08 */
	struct AvVideodecCtrl m_videoCtrl;      /* 0x0C..0x1F */
	struct AvAvcdecCtrl m_avcCtrl;          /* 0x20..0x2B */
	void *m_unmapMem;                       /* 0x2C */
	int32_t m_codecEngineUid;               /* 0x30 */
	SceUIntVAddr m_workAddr;                /* 0x34 */
	SceUIntVAddr m_frameAddr;               /* 0x38 */
	uint32_t m_framePitch;                  /* 0x3C */
	uint32_t m_width;                       /* 0x40 */
	uint32_t m_height;                      /* 0x44 */
	uint32_t m_extraAlign[2];               /* 0x48..0x4F */
	volatile int32_t m_stopFlag;            /* 0x50 */
};

struct AvFifoListNode {
	struct AvFifoListNode *m_prev;
	void *m_value;
	struct AvFifoListNode *m_next;
};

struct AvAuFifo {
	struct AvFifoListNode *m_head;          /* 0x00 */
	struct AvFifoListNode *m_tail;          /* 0x04 */
	uint32_t m_count;                       /* 0x08 */
	uint32_t m_bytes;                       /* 0x0C */
	uint32_t m_meta[12];                    /* 0x10..0x3F */
	volatile int32_t m_active;              /* 0x40 */
	uint32_t m_activeAlign;                 /* 0x44 */
	SceClibMspace m_auHeap;                 /* 0x48 */
	uint32_t m_heapAlign;                   /* 0x4C */
	SceKernelLwMutexWork m_critical;        /* 0x50..0x6F */
	SceUID m_cond;                          /* 0x70 */
	SceUID m_mutex;                         /* 0x74 */
	int32_t m_dbgLevel;                     /* 0x78 */
};

static void avDecAtomicSet(volatile int32_t *dst, int32_t val)
{
	do {
		__ldrex((volatile unsigned int *)dst);
	} while (__strex((unsigned int)val, (volatile unsigned int *)dst) != 0);
}

/* 0x810baa2c */
int avPlayerAacDecInit(struct AvPlayerAacDec *dec, struct AvDecStreamDesc *desc)
{
	if (desc->m_codecId != 2u)
		return -1;
	sceClibMemset(&dec->m_ctrl, 0, sizeof(dec->m_ctrl));
	sceClibMemset(&dec->m_info, 0, sizeof(dec->m_info));
	avPlayerLogInfo(dec->m_dbgLevel, "Init", 53, " AAC Decoder Started ... ");

	dec->m_info.m_type = 0;
	dec->m_info.m_size = 20;
	dec->m_info.m_channels = desc->m_channels;
	dec->m_info.m_samplingRate = desc->m_sampleRate;
	dec->m_ctrl.m_pInfo = &dec->m_info;
	dec->m_ctrl.m_size = 40;
	dec->m_ctrl.m_wordSize = 16;

	avPlayerLogDebug(dec->m_dbgLevel, "Init", 63, "AAC Decoder initialized with: ");
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 64, "\t\tNum of Channels:\t%d",
			 dec->m_info.m_channels);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 65, "\t\tSampling Rate:\t%d",
			 dec->m_info.m_samplingRate);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 66, "\t\tBits Per Sample: %d ",
			 desc->m_bitsPerSample);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 67, "\t\tavg bitrate: %d ",
			 desc->m_avgBitrate);

	int ctxSize = sceAudiodecGetContextSize(&dec->m_ctrl, 0x1005u);
	if (ctxSize == 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 70, " Adec Get context size failed");
		return -1;
	}
	uint32_t allocSize = ((uint32_t)ctxSize + 0x001000FFu) & 0xFFF00000u;
	dec->m_unmapMem = dec->m_memAlloc->m_allocUnmap(dec->m_memAlloc->m_objectPtr,
							0x100000u, allocSize);
	if (dec->m_unmapMem == NULL) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 76,
				 " Adec Cannot allocate req memory: %d ", allocSize);
		return -1;
	}
	dec->m_codecEngineUid = sceCodecEngineOpenUnmapMemBlock(dec->m_unmapMem, allocSize);
	if (dec->m_codecEngineUid < 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 81,
				 " Adec Codec Engine cannot be Opened, 0x%x [%p 0x%x]",
				 dec->m_codecEngineUid, dec->m_unmapMem, allocSize);
		return -1;
	}
	dec->m_ctxAddr = sceCodecEngineAllocMemoryFromUnmapMemBlock(dec->m_codecEngineUid,
								    (uint32_t)ctxSize, 0x100u);
	if (dec->m_ctxAddr == 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 86,
				 " Adec Codec Engine unmap allocation failed, 0x%x [0x%x %p 0x%x]",
				 0, dec->m_codecEngineUid, dec->m_unmapMem, ctxSize);
		return -1;
	}
	int err = sceAudiodecCreateDecoderExternal(&dec->m_ctrl, 0x1005u,
						   dec->m_ctxAddr, (uint32_t)ctxSize);
	if (err < 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 91,
				 " Adec cannot created Decoder, 0x%x", err);
		return -1;
	}
	return 0;
}

/* 0x810bac24 */
int avPlayerAacDecDecode(struct AvPlayerAacDec *dec, struct AvDecAuPacket *au,
			 struct AvDecOutFrame *out)
{
	out->m_timeStamp = 0;
	if (dec->m_stopFlag == 1)
		return 0;
	dec->m_ctrl.m_pEs = au->m_data;
	dec->m_ctrl.m_pPcm = out->m_buffer;
	int err = sceAudiodecDecode(&dec->m_ctrl);
	if (err < 0) {
		avPlayerLogError(dec->m_dbgLevel, "DecodeFrame", 108,
				 " Error (0x%x) Adec failed to decide frame", err);
		return -1;
	}
	out->m_height = dec->m_ctrl.m_pcmSize;
	out->m_reserved = 0;
	out->m_timeStamp = au->m_pts;
	out->m_isEos = au->m_isEos;
	return 1;
}

/* 0x810bac92 */
int avPlayerAacDecShutdown(struct AvPlayerAacDec *dec)
{
	SceUIntVAddr ctxAddr = 0;
	int ret = 0;
	avDecAtomicSet(&dec->m_stopFlag, 1);

	int err = sceAudiodecDeleteDecoderExternal(&dec->m_ctrl, &ctxAddr);
	if (err < 0) {
		ret = err;
		avPlayerLogError(dec->m_dbgLevel, "Shutdown", 130,
				 "Error Deleting Adec, 0x%x", ret);
	}
	if (dec->m_codecEngineUid > 0) {
		if (dec->m_ctxAddr != 0) {
			err = sceCodecEngineFreeMemoryFromUnmapMemBlock(dec->m_codecEngineUid,
									dec->m_ctxAddr);
			if (err < 0) {
				ret = err;
				avPlayerLogError(dec->m_dbgLevel, "Shutdown", 140,
						 "Cannot free unmap memory for Adec Codec Engine, 0x%x [0x%x %p]",
						 ret, dec->m_codecEngineUid, (void *)dec->m_ctxAddr);
			}
		}
		err = sceCodecEngineCloseUnmapMemBlock(dec->m_codecEngineUid);
		if (err < 0) {
			ret = err;
			avPlayerLogError(dec->m_dbgLevel, "Shutdown", 147,
					 "Cannot close Adec Codec Engine, 0x%x [0x%x %p]",
					 ret, dec->m_codecEngineUid, (void *)ctxAddr);
		}
	}
	if (dec->m_unmapMem != NULL)
		dec->m_memAlloc->m_freeUnmap(dec->m_memAlloc->m_objectPtr, dec->m_unmapMem);
	avPlayerLogInfo(dec->m_dbgLevel, "Shutdown", 155, " AAC Decoder ShutDown ... ");
	return ret;
}

/* 0x810bad74 */
struct AvPlayerAvcDec *avPlayerAvcDecCtor(struct AvPlayerAvcDec *dec)
{
	dec->m_memAlloc = NULL;
	dec->m_dbgLevel = 0;
	dec->m_vtable = g_avPlayerVideoDecVtbl;
	dec->m_unmapMem = NULL;
	dec->m_codecEngineUid = 0;
	dec->m_workAddr = 0;
	dec->m_frameAddr = 0;
	dec->m_framePitch = 0;
	dec->m_width = 0;
	dec->m_height = 0;
	dec->m_extraAlign[0] = 0;
	dec->m_extraAlign[1] = 0;
	dec->m_stopFlag = 0;
	return dec;
}

/* 0x810bada4 */
struct AvPlayerAvcDec *avPlayerAvcDecDtor(struct AvPlayerAvcDec *dec)
{
	dec->m_vtable = g_avPlayerDecBaseVtbl;
	return dec;
}

/* 0x810badb2 */
struct AvPlayerAvcDec *avPlayerAvcDecDeletingDtor(struct AvPlayerAvcDec *dec)
{
	if (dec != NULL) {
		dec->m_vtable = g_avPlayerDecBaseVtbl;
		avPlayerHeapFree(dec);
	}
	return dec;
}

/* 0x810badcc */
int avPlayerAvcDecInit(struct AvPlayerAvcDec *dec, struct AvDecStreamDesc *desc)
{
	avPlayerLogInfo(dec->m_dbgLevel, "Init", 53, " AVC Decoder Started ... ");
	sceClibMemset(&dec->m_videoCtrl, 0, sizeof(dec->m_videoCtrl));
	sceClibMemset(&dec->m_avcCtrl, 0, sizeof(dec->m_avcCtrl));

	struct AvVideodecInit initInfo;
	uint32_t vdecMemSize;
	sceClibMemset(&initInfo, 0, sizeof(initInfo));
	sceClibMemset(&vdecMemSize, 0, sizeof(vdecMemSize));

	initInfo.m_size = sizeof(dec->m_videoCtrl);
	uint32_t width = (desc->m_width + 15u) & ~15u;
	uint32_t height = (desc->m_height + 15u) & ~15u;
	initInfo.m_horizontal = width;
	initInfo.m_vertical = height;
	initInfo.m_numOfUid = 1;

	if (width > 1280u || height > 720u) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 71,
				 " Resolution %d x %d not supported by AVC decoder ", width, height);
		return -1;
	}
	uint32_t maxRef = 4608000u / (width * height);
	if (maxRef > 16u)
		maxRef = 16u;
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 82,
			 " Calculated max numof ref frames: %d ", maxRef);

	uint32_t refFrames = desc->m_maxRefFrames;
	if (refFrames > maxRef) {
		desc->m_maxRefFrames = (uint8_t)maxRef;
		refFrames = maxRef;
	}
	initInfo.m_numOfRefFrames = refFrames;
	dec->m_framePitch = initInfo.m_horizontal;
	dec->m_width = initInfo.m_horizontal;
	dec->m_height = initInfo.m_vertical;

	avPlayerLogDebug(dec->m_dbgLevel, "Init", 93, "AVC Decoder initialized with: ");
	const char *profileName;
	if (desc->m_profile == 66u)
		profileName = "Baseline Profile";
	else if (desc->m_profile == 77u)
		profileName = "Main Profile";
	else if (desc->m_profile == 88u)
		profileName = "Extended Profile";
	else
		profileName = "High profile";
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 94, "\t\tAVC Profile:\t\t%s ", profileName);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 95, "\t\tAVC Level:\t\t\t%1.2f ",
			 (float)desc->m_level / 10.0f);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 96, "\t\tWidth: \t\t\t\t%d ", dec->m_width);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 97, "\t\tHeight: \t\t\t%d ", dec->m_height);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 98, "\t\tMax Ref Frames: \t%d ",
			 initInfo.m_numOfRefFrames);
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 99, "\t\tMax Decoding frames %d ",
			 desc->m_maxDecFrames);

	int err = sceVideodecQueryMemSize(0x1001u, &initInfo, &vdecMemSize);
	if (err < 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 103,
				 " Error retrieving Decoder Query, 0x%x ", err);
		return err;
	}
	struct AvAvcdecQuery query;
	struct AvAvcdecMemSize avcMemSize;
	sceClibMemset(&query, 0, sizeof(query));
	sceClibMemset(&avcMemSize, 0, sizeof(avcMemSize));
	query.m_horizontal = initInfo.m_horizontal;
	query.m_vertical = initInfo.m_vertical;
	query.m_numOfRefFrames = initInfo.m_numOfRefFrames;

	err = sceAvcdecQueryDecoderMemSize(0x1001u, &query, &avcMemSize);
	if (err < 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 119,
				 " Error retrieving AVC Decoder Query, 0x%x", err);
		return err;
	}
	uint32_t totalSize = (avcMemSize.m_frameMemSize + vdecMemSize + 0x0023FFFFu) & 0xFFF00000u;
	avPlayerLogDebug(dec->m_dbgLevel, "Init", 125,
			 "AVC Decoder created with Memory: %d ", totalSize);
	dec->m_unmapMem = dec->m_memAlloc->m_allocUnmap(dec->m_memAlloc->m_objectPtr,
							0x100000u, totalSize);
	if (dec->m_unmapMem == NULL) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 128,
				 "Vdec cannot allocate req memory: %d ", totalSize);
		return -1;
	}
	dec->m_codecEngineUid = sceCodecEngineOpenUnmapMemBlock(dec->m_unmapMem, totalSize);
	if (dec->m_codecEngineUid < 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 133,
				 "Vdec Codec Engine cannot be Opened, 0x%x [%p 0x%x]",
				 dec->m_codecEngineUid, dec->m_unmapMem, totalSize);
		return dec->m_codecEngineUid;
	}
	dec->m_workAddr = sceCodecEngineAllocMemoryFromUnmapMemBlock(dec->m_codecEngineUid,
								     vdecMemSize, 0x40000u);
	if (dec->m_workAddr == 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 138,
				 "Vdec Codec Engine unmap allocation failed, 0x%x [0x%x %p 0x%x]",
				 0, dec->m_codecEngineUid, dec->m_unmapMem, vdecMemSize);
		return -1;
	}
	dec->m_frameAddr = sceCodecEngineAllocMemoryFromUnmapMemBlock(dec->m_codecEngineUid,
								      avcMemSize.m_frameMemSize,
								      0x100000u);
	if (dec->m_frameAddr == 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 143,
				 "AVC Codec Engine unmap allocation failed, 0x%x [0x%x %p 0x%x]",
				 0, dec->m_codecEngineUid, dec->m_unmapMem,
				 avcMemSize.m_frameMemSize);
		return -1;
	}
	dec->m_videoCtrl.m_pUnmapMem = (void *)dec->m_workAddr;
	dec->m_videoCtrl.m_unmapMemSize = vdecMemSize;
	err = sceVideodecInitLibraryWithUnmapMem(0x1001u, &dec->m_videoCtrl, &initInfo);
	if (err < 0) {
		avPlayerLogError(dec->m_dbgLevel, "Init", 153,
				 "Error Initializing AVC library, 0x%x", err);
		return -1;
	}
	dec->m_avcCtrl.m_handle = 0;
	dec->m_avcCtrl.m_pFrameBuf = (void *)dec->m_frameAddr;
	dec->m_avcCtrl.m_frameBufSize = avcMemSize.m_frameMemSize;
	err = sceAvcdecCreateDecoder(0x1001u, &dec->m_avcCtrl, &query);
	if (err < 0)
		avPlayerLogError(dec->m_dbgLevel, "Init", 164,
				 "Error Creating AVC Decoder, 0x%x", err);
	return err;
}

/* 0x810bb1e0 */
int avPlayerAvcDecDecode(struct AvPlayerAvcDec *dec, struct AvDecAuPacket *au,
			 struct AvDecOutFrame *out)
{
	if (dec->m_stopFlag == 1)
		return 0;

	struct AvAvcdecAu avcAu;
	struct AvAvcdecPicture pic;
	struct AvAvcdecArrayPicture arr;
	struct AvAvcdecPicture *picPtr;
	sceClibMemset(&avcAu, 0, sizeof(avcAu));
	sceClibMemset(&pic, 0, sizeof(pic));
	sceClibMemset(&arr, 0, sizeof(arr));

	if (au->m_pts != 0 || au->m_dts != 0) {
		avcAu.m_ptsUpper = (uint32_t)(au->m_pts >> 32);
		avcAu.m_ptsLower = (uint32_t)au->m_pts;
		avcAu.m_dtsUpper = (uint32_t)(au->m_dts >> 32);
		avcAu.m_dtsLower = (uint32_t)au->m_dts;
	} else {
		avcAu.m_ptsUpper = 0xFFFFFFFFu;
		avcAu.m_ptsLower = 0xFFFFFFFFu;
		avcAu.m_dtsUpper = 0xFFFFFFFFu;
		avcAu.m_dtsLower = 0xFFFFFFFFu;
	}
	avcAu.m_pEsBuf = au->m_data;
	avcAu.m_esSize = au->m_size;

	pic.m_size = sizeof(pic);
	pic.m_pixelType = 32;
	pic.m_framePitch = dec->m_framePitch;
	pic.m_frameWidth = dec->m_width;
	pic.m_frameHeight = dec->m_height;
	pic.m_pPicture = out->m_buffer;
	picPtr = &pic;

	arr.m_numOfOutput = 0;
	arr.m_numOfElm = 1;
	arr.m_pPicture = &picPtr;

	int err = sceAvcdecDecode(&dec->m_avcCtrl, &avcAu, &arr);
	if (err < 0) {
		if (err == (int)0x8062000Au) {
			avPlayerLogError(dec->m_dbgLevel, "DecodeFrame", 219,
					 " AVC decoder busy, SCE_AVCDEC_ERROR_ES_BUFFER_FULL ");
			au->m_consumed = 0;
		} else if (err == (int)0x80620004u || err == (int)0x8062000Cu ||
			   err == (int)0x8062000Du || err == (int)0x80620003u) {
			avPlayerLogError(dec->m_dbgLevel, "DecodeFrame", 225,
					 " Error (0x%x) during Decode Frame. Stopped decoder ", err);
			return -1;
		} else {
			avPlayerLogError(dec->m_dbgLevel, "DecodeFrame", 228,
					 " Decoder Frame returned error: 0x%x ", err);
			return 0;
		}
	}
	if (au->m_isEos != 0)
		out->m_isEos = 1;
	out->m_width = pic.m_frameWidth;
	out->m_height = pic.m_frameHeight;
	out->m_timeStamp = ((uint64_t)pic.m_ptsUpper << 32) + pic.m_ptsLower;
	return (int)arr.m_numOfOutput;
}

/* 0x810bb36a */
int avPlayerAvcDecShutdown(struct AvPlayerAvcDec *dec)
{
	avDecAtomicSet(&dec->m_stopFlag, 1);

	int err = sceAvcdecDeleteDecoder(&dec->m_avcCtrl);
	if (err < 0) {
		avPlayerLogError(dec->m_dbgLevel, "Shutdown", 260,
				 "Error Deleting AVC Decoder, 0x%x", err);
	} else {
		err = sceVideodecTermLibrary(0x1001u);
		if (err < 0) {
			avPlayerLogError(dec->m_dbgLevel, "Shutdown", 265,
					 "Error Finalizing AVC library, 0x%x", err);
		}
	}
	if (dec->m_codecEngineUid > 0) {
		if (dec->m_frameAddr != 0) {
			int fe = sceCodecEngineFreeMemoryFromUnmapMemBlock(dec->m_codecEngineUid,
									   dec->m_frameAddr);
			if (fe < 0) {
				err = fe;
				avPlayerLogError(dec->m_dbgLevel, "Shutdown", 274,
						 "Cannot free unmap memory for AVC Codec Engine, 0x%x [0x%x %p]",
						 fe, dec->m_codecEngineUid, (void *)dec->m_frameAddr);
			}
		}
		if (dec->m_workAddr != 0) {
			int fe = sceCodecEngineFreeMemoryFromUnmapMemBlock(dec->m_codecEngineUid,
									   dec->m_workAddr);
			if (fe < 0) {
				err = fe;
				avPlayerLogError(dec->m_dbgLevel, "Shutdown", 283,
						 "Cannot free unmap memory for Video Codec Engine, 0x%x [0x%x %p]",
						 fe, dec->m_codecEngineUid, (void *)dec->m_workAddr);
			}
		}
		int ce = sceCodecEngineCloseUnmapMemBlock(dec->m_codecEngineUid);
		if (ce < 0) {
			err = ce;
			avPlayerLogError(dec->m_dbgLevel, "Shutdown", 291,
					 "Cannot close Video Codec Engine, 0x%x [0x%x %p]",
					 ce, dec->m_codecEngineUid, NULL);
		}
	}
	if (dec->m_unmapMem != NULL)
		dec->m_memAlloc->m_freeUnmap(dec->m_memAlloc->m_objectPtr, dec->m_unmapMem);
	avPlayerLogInfo(dec->m_dbgLevel, "Shutdown", 299, " AVC Decoder ShutDown ... ");
	return err;
}

/* 0x810bb4b8 */
int avPlayerAuFifoInit(struct AvAuFifo *fifo, SceSize size, void *memblock, const char *name)
{
	SceKernelLwMutexOptParam opt;
	sceClibMemset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	if (sceKernelCreateLwMutex(&fifo->m_critical, name, 0, 0, &opt) < 0) {
		avPlayerLogError(fifo->m_dbgLevel, "Init", 16, " Cannot Create AU Critical");
		return -1;
	}
	fifo->m_mutex = sceKernelCreateMutex(name, 0x2000u, 0, NULL);
	if (fifo->m_mutex < 0) {
		avPlayerLogError(fifo->m_dbgLevel, "Init", 21, " Cannot Create AU Mutex");
		return -1;
	}
	fifo->m_cond = sceKernelCreateCond(name, 0x2000u, fifo->m_mutex, NULL);
	if (fifo->m_cond < 0) {
		avPlayerLogError(fifo->m_dbgLevel, "Init", 26, " Cannot Create AU Mutex Condition");
		return -1;
	}
	fifo->m_auHeap = sceClibMspaceCreate(memblock, size);
	sceClibPrintf("memheap m_auHeap = 0x%x\n", (unsigned int)fifo->m_auHeap);
	if (fifo->m_auHeap == NULL) {
		avPlayerLogError(fifo->m_dbgLevel, "Init", 33,
				 " Failed to allocate memory: 0x%x [%d] ",
				 (unsigned int)memblock, (int)size);
		return -1;
	}
	avDecAtomicSet(&fifo->m_active, 1);
	return 0;
}

/* 0x810bb5d0 */
void *avPlayerAuFifoAlloc(struct AvAuFifo *fifo, uint32_t size)
{
	if (fifo->m_active == 0) {
		avPlayerLogError(fifo->m_dbgLevel, "GetBufferSpace", 43,
				 " AU FIFO is not active");
		return NULL;
	}
	if (size == 0) {
		avPlayerLogError(fifo->m_dbgLevel, "GetBufferSpace", 47,
				 " Buffer req with size %d ", 0);
		return NULL;
	}
	uint32_t aligned = (size + 3u) & ~3u;
	for (;;) {
		void *ptr = sceClibMspaceMemalign(fifo->m_auHeap, 0x100u, aligned);
		if (ptr != NULL)
			return ptr;
		if (sceKernelLockMutex(fifo->m_mutex, 1, NULL) < 0)
			return NULL;
		if (sceKernelWaitCond(fifo->m_cond, NULL) < 0)
			return NULL;
		if (fifo->m_active == 0)
			return NULL;
		if (sceKernelUnlockMutex(fifo->m_mutex, 1) < 0)
			return NULL;
	}
}

/* 0x810bb674 */
int avPlayerAuFifoPush(struct AvAuFifo *fifo, void *item)
{
	if (fifo->m_active == 0)
		return 0;
	if (SceLibKernel_A7819967(&fifo->m_critical, 1, NULL) < 0)
		return -1;
	if (fifo->m_active == 0) {
		if (SceLibKernel_499EA781(&fifo->m_critical, 1) < 0)
			return -1;
		return 0;
	}
	SceLibKernel_A7819967((SceKernelLwMutexWork *)&fifo->m_meta[4], 1, NULL);
	struct AvFifoListNode *node =
		(struct AvFifoListNode *)avPlayerHeapCalloc(8, sizeof(*node));
	if (node != NULL) {
		node->m_prev = NULL;
		node->m_next = NULL;
		sceClibMemcpy(&node->m_value, &item, sizeof(item));
	}
	if (fifo->m_tail != NULL) {
		fifo->m_tail->m_next = node;
		node->m_prev = fifo->m_tail;
	} else {
		fifo->m_head = node;
	}
	fifo->m_tail = node;
	fifo->m_count++;
	fifo->m_bytes += sizeof(*node);
	SceLibKernel_499EA781((SceKernelLwMutexWork *)&fifo->m_meta[4], 1);
	if (SceLibKernel_499EA781(&fifo->m_critical, 1) < 0)
		return -1;
	return 0;
}

const void *const g_avPlayerVideoDecVtbl[5] = {
	(const void *)avPlayerAvcDecDtor,
	(const void *)avPlayerAvcDecDeletingDtor,
	(const void *)avPlayerAvcDecInit,
	(const void *)avPlayerAvcDecDecode,
	(const void *)avPlayerAvcDecShutdown,
};
