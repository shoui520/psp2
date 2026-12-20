#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <kernel.h>

extern void *sceClibMemset(void *dst, int ch, SceSize len);
extern char *sceClibStrrchr(const char *src, int ch);
extern int sceClibStrncasecmp(const char *lhs, const char *rhs, SceSize len);
extern SceUID sceIoOpen(const char *file, int flags, SceMode mode);
extern int sceIoClose(SceUID fd);
extern SceOff sceIoLseek(SceUID fd, SceOff offset, int whence);
extern SceSSize sceIoRead(SceUID fd, void *buf, SceSize nbyte);

extern void *avPlayerHeapCalloc(int align, SceSize size);
extern void avPlayerHeapFree(void *ptr);
extern int avPlayerLogInfo(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogError(int level, const char *fn, int line, const char *fmt, ...);

extern void *SceMp4_05474AF0(const char *uri, void *fileCb, void *memCb,
			     void *heapMem, uint32_t heapSize, int flags, int logLevel);
extern int SceMp4_30E49E4D(void *handle, int32_t *outTrackCount, int64_t *outDuration);
extern int SceMp4_920623C8(void *handle);
extern int SceMp4_7B4832FE(void *handle, void *auBuf);
extern int SceMp4_8BE0E3D3(void *handle, uint32_t trackIdx, void *outInfo);
extern int SceMp4_609E57AD(void *handle, uint32_t trackIdx, int enable);
extern int SceMp4_40351E1A(void *handle);
extern int SceMp4_32A15788(void *handle, void *auBuf);
extern int SceMp4_40C64DC0(void *handle, void *auBuf);
extern int SceMp4_20A01112(void *handle, void *auBuf);
extern int SceMp4_D092A066(void *handle);
extern int SceMp4_96676BA0(void *handle);
extern int SceMp4_A7C09746(void *src, void *dst);
extern int SceMp4_6B69F900(void *src, void *dst);
extern int SceMp4_94E1305D(void *handle);
extern int SceMp4_EFE299C9(void *handle);
extern int SceMp4_A870587F(void *handle);
extern int SceMp4_D2871F1C(void *handle);
extern int SceMp4_CB91CEBC(void *handle);

extern const void *const _ZTV17AvPlayerDemuxBase[];
extern const void *const _ZTV19AvPlayerDecoderBase[];
extern const void *const g_avPlayerDemuxVtbl[12];
extern const void *const g_avPlayerBaseVtbl[2];
extern const void *const g_avPlayerAudioDecVtbl[5];
extern const void *const g_avPlayerDecBaseVtbl[2];

struct AvPlayerFileCb {
	void *m_objectPtr;
	int (*m_open)(void *obj, const char *filename);
	int (*m_close)(void *obj);
	SceSSize (*m_readOffset)(void *obj, uint8_t *buf, uint64_t pos, uint32_t size);
	uint64_t (*m_size)(void *obj);
};

struct AvPlayerMemCb {
	void *m_objectPtr;
	void *(*m_alloc)(void *obj, uint32_t align, uint32_t size);
	void (*m_free)(void *obj, void *ptr);
};

struct AvMp4AuInfo {
	uint32_t m_type;                        /* 0x00 */
	uint32_t m_meta;                        /* 0x04 */
	uint32_t m_dataSize;                    /* 0x08 */
	uint32_t m_sizeAlign;                   /* 0x0C */
	uint64_t m_pts;                         /* 0x10 */
	uint64_t m_dts;                         /* 0x18 */
	uint32_t m_auFlags[2];                  /* 0x20 */
	int32_t m_isKeyFrame;                   /* 0x28 */
	uint32_t m_trackId;                     /* 0x2C */
	uint8_t m_isEos;                        /* 0x30 */
	uint8_t m_tailAlign[7];                 /* 0x31 */
};

struct AvMp4AuOut {
	uint8_t m_trackId;                      /* 0x00 */
	uint8_t m_isEos;                        /* 0x01 */
	uint8_t m_hdrAlign[2];                  /* 0x02 */
	uint32_t m_dataSize;                    /* 0x04 */
	uint8_t m_isKeyFrame;                   /* 0x08 */
	uint8_t m_keyAlign[7];                  /* 0x09 */
	uint64_t m_pts;                         /* 0x10 */
	uint64_t m_dts;                         /* 0x18 */
};

struct AvMp4TrackInfo {
	int32_t m_trackType;                    /* 0x00 */
	int32_t m_codecType;                    /* 0x04 */
	uint32_t m_width;                       /* 0x08 */
	uint32_t m_height;                      /* 0x0C */
	uint32_t m_cropX;                       /* 0x10 */
	uint32_t m_cropY;                       /* 0x14 */
	uint32_t m_cropW;                       /* 0x18 */
	uint32_t m_cropH;                       /* 0x1C */
	uint32_t m_profile;                     /* 0x20 */
	uint32_t m_codecWords[3];               /* 0x24..0x2F */
	int64_t m_aspectRatio;                  /* 0x30 */
	uint32_t m_audioMeta[3];                /* 0x38..0x43 */
	uint32_t m_sampleRate;                  /* 0x44 */
	uint32_t m_channelCount;                /* 0x48 */
	uint8_t m_language[4];                  /* 0x4C..0x4F */
	uint8_t m_extra[0x158 - 0x50];          /* 0x50..0x157 */
};

struct AvStreamInfoOut {
	uint32_t m_type;                        /* 0x00 */
	uint32_t m_codecId;                     /* 0x04 */
	uint32_t m_infoMeta[2];                 /* 0x08 */
	int64_t m_duration;                     /* 0x10 */
	int64_t m_startTime;                    /* 0x18 */
	uint32_t m_profile;                     /* 0x20 */
	uint32_t m_streamMeta[9];               /* 0x24 */
	uint8_t m_language[4];                  /* 0x48 */
	uint16_t m_channelCount;                /* 0x4C */
	uint16_t m_audioAlign;                  /* 0x4E */
	uint32_t m_sampleRate;                  /* 0x50 */
	uint32_t m_videoMeta[3];                /* 0x54 */
	uint32_t m_width;                       /* 0x60 */
	uint32_t m_height;                      /* 0x64 */
	uint32_t m_videoFlags;                  /* 0x68 */
	uint8_t m_cropW;                        /* 0x6C */
	uint8_t m_cropH;                        /* 0x6D */
	uint16_t m_cropX;                       /* 0x6E */
	uint16_t m_cropY;                       /* 0x70 */
	uint16_t m_cropAlign;                   /* 0x72 */
	uint32_t m_aspectAlign;                 /* 0x74 */
	int64_t m_aspectRatio;                  /* 0x78 */
};

struct AvPlayerDemuxObj {
	const void *const *m_vtable;            /* 0x00 */
	struct AvPlayerFileCb *m_fileCb;        /* 0x04 */
	struct AvPlayerMemCb *m_memCb;          /* 0x08 */
	int32_t m_dbgLevel;                     /* 0x0C */
	void *m_heapMem;                        /* 0x10 */
	uint32_t m_heapSize;                    /* 0x14 */
	int32_t m_mode;                         /* 0x18 */
	void *m_mp4Handle;                      /* 0x1C */
	int32_t m_streamCount;                  /* 0x20 */
	uint32_t m_demuxAlign;                  /* 0x24 */
	struct AvMp4AuInfo m_auInfo;            /* 0x28..0x5F (0x38 bytes) */
	int64_t m_duration;                     /* 0x60 */
	struct AvPlayerFileCb *m_activeFileCb;  /* 0x68 */
	struct AvPlayerMemCb *m_activeMemCb;    /* 0x6C */
};

struct AvPlayerAudioDecObj {
	const void *const *m_vtable;            /* 0x00 */
	void *m_allocArg;                       /* 0x04 */
	int32_t m_dbgLevel;                     /* 0x08 */
	uint32_t m_decState[17];                /* 0x0C..0x4F */
	void *m_codecHandle;                    /* 0x50 */
	void *m_inBuf;                          /* 0x54 */
	void *m_outBuf;                         /* 0x58 */
	void *m_workBuf;                        /* 0x5C */
};

struct AvCoreLoopField {
	uint8_t m_head[0xDC];
	uint32_t m_loopFlag;
	uint8_t m_mid[0x198 - 0xE0];
	int32_t m_dbgLevel;
};

static SceUID g_avMp4Fd = -1;

static void avSmAtomicStore(volatile int8_t *state, int8_t val)
{
	do {
		__ldrex((volatile unsigned char *)state);
	} while (__strex((unsigned char)val, (volatile unsigned char *)state) != 0);
}

/* 0x810ba36a */
void avPlayerCoreSetLooping(void *corePtr, uint8_t loop)
{
	struct AvCoreLoopField *core = (struct AvCoreLoopField *)corePtr;
	avPlayerLogInfo(core->m_dbgLevel, "SetLoopingFlag", 1008, " Looping set for media");
	core->m_loopFlag = loop;
}

/* 0x810ba394 */
int avPlayerStateMachineInit(volatile int8_t *state)
{
	*state = 1;
	avSmAtomicStore(state, 1);
	return 0;
}

/* 0x810ba3a8 */
int avPlayerStateMachineDestroy(volatile int8_t *state)
{
	avSmAtomicStore(state, 0);
	return 0;
}

/* 0x810ba3ba */
int avPlayerStateMachineSet(volatile int8_t *state, uint8_t next)
{
	avSmAtomicStore(state, (int8_t)next);
	return 0;
}

/* 0x810ba3d0 */
int8_t *avPlayerStateMachineGet(int8_t *state)
{
	return state;
}

/* 0x810ba3d4 */
struct AvPlayerDemuxObj *avPlayerDemuxCtor(struct AvPlayerDemuxObj *obj)
{
	obj->m_fileCb = NULL;
	obj->m_memCb = NULL;
	obj->m_dbgLevel = 2;
	obj->m_heapMem = NULL;
	obj->m_heapSize = 0;
	obj->m_mode = 0;
	obj->m_vtable = g_avPlayerDemuxVtbl;
	obj->m_mp4Handle = NULL;
	obj->m_streamCount = 0;
	obj->m_duration = 0;
	sceClibMemset(&obj->m_auInfo, 0, sizeof(obj->m_auInfo));
	return obj;
}

/* 0x810ba414 */
struct AvPlayerDemuxObj *avPlayerDemuxDtor(struct AvPlayerDemuxObj *obj)
{
	obj->m_vtable = _ZTV17AvPlayerDemuxBase + 2;
	return obj;
}

/* 0x810ba422 */
struct AvPlayerDemuxObj *avPlayerDemuxDeletingDtor(struct AvPlayerDemuxObj *obj)
{
	if (obj != NULL) {
		obj->m_vtable = _ZTV17AvPlayerDemuxBase + 2;
		avPlayerHeapFree(obj);
	}
	return obj;
}

/* 0x810ba8c2 */
static int avMp4DefaultClose(void *obj)
{
	(void)obj;
	return (sceIoClose(g_avMp4Fd) < 0) ? -1 : 0;
}

/* 0x810ba8e0 */
static int avMp4DefaultOpen(void *obj, const char *filename)
{
	(void)obj;
	g_avMp4Fd = 0;
	g_avMp4Fd = sceIoOpen(filename, 1, 0);
	return (g_avMp4Fd == 0) ? -1 : 0;
}

/* 0x810ba906 */
static SceSSize avMp4DefaultReadOffset(void *obj, uint8_t *buf, uint64_t pos, uint32_t size)
{
	(void)obj;
	if (sceIoLseek(g_avMp4Fd, (SceOff)pos, 0) < 0)
		return -1;
	SceSSize got = sceIoRead(g_avMp4Fd, buf, size);
	return (got == (SceSSize)size) ? got : -1;
}

/* 0x810ba958 */
static uint64_t avMp4DefaultSize(void *obj)
{
	(void)obj;
	if (sceIoLseek(g_avMp4Fd, 0, 0) < 0)
		return 0;
	SceOff size = sceIoLseek(g_avMp4Fd, 0, 2);
	if (size < 0)
		return 0;
	if (sceIoLseek(g_avMp4Fd, 0, 0) < 0)
		return 0;
	return (uint64_t)size;
}

/* 0x810ba43c */
int avPlayerMp4Open(struct AvPlayerDemuxObj *obj, const char *uri, int flags)
{
	const char *ext = sceClibStrrchr(uri, '.');
	if (ext == NULL ||
	    (sceClibStrncasecmp(ext, ".mp4", 4u) != 0 &&
	     sceClibStrncasecmp(ext, ".m4v", 4u) != 0 &&
	     sceClibStrncasecmp(ext, ".m4a", 4u) != 0 &&
	     sceClibStrncasecmp(ext, ".mov", 4u) != 0)) {
		avPlayerLogError(obj->m_dbgLevel, "VerifyURI", 51, "Invalid URI:  %s ", uri);
	}

	struct AvPlayerFileCb *fileCb =
		(struct AvPlayerFileCb *)avPlayerHeapCalloc(4, sizeof(*fileCb));
	obj->m_activeFileCb = fileCb;
	fileCb->m_objectPtr = obj->m_fileCb->m_objectPtr;
	fileCb->m_close = (obj->m_fileCb->m_close != NULL)
		? obj->m_fileCb->m_close : avMp4DefaultClose;
	fileCb->m_open = (obj->m_fileCb->m_open != NULL)
		? obj->m_fileCb->m_open : avMp4DefaultOpen;
	fileCb->m_readOffset = (obj->m_fileCb->m_readOffset != NULL)
		? obj->m_fileCb->m_readOffset : avMp4DefaultReadOffset;
	fileCb->m_size = (obj->m_fileCb->m_size != NULL)
		? obj->m_fileCb->m_size : avMp4DefaultSize;

	struct AvPlayerMemCb *memCb =
		(struct AvPlayerMemCb *)avPlayerHeapCalloc(4, sizeof(*memCb));
	obj->m_activeMemCb = memCb;
	if (memCb == NULL) {
		avPlayerLogError(obj->m_dbgLevel, "VerifyURI", 81,
				 " Cannot allocate memory for memory replacement %d ",
				 (int)sizeof(*memCb));
		return -1;
	}
	memCb->m_alloc = obj->m_memCb->m_alloc;
	memCb->m_free = obj->m_memCb->m_free;
	memCb->m_objectPtr = obj->m_memCb->m_objectPtr;

	int logLevel = 0;
	if (obj->m_dbgLevel == 1)
		logLevel = 3;
	else if (obj->m_dbgLevel == 2)
		logLevel = 2;
	else if (obj->m_dbgLevel == 3)
		logLevel = 4;

	obj->m_mp4Handle = SceMp4_05474AF0(uri, obj->m_activeFileCb, memCb,
					   obj->m_heapMem, obj->m_heapSize, flags, logLevel);
	if (obj->m_mp4Handle == NULL) {
		avPlayerLogError(obj->m_dbgLevel, "VerifyURI", 106,
				 " Failed to Open File (%s) ", uri);
		return -1;
	}
	return 0;
}

/* 0x810ba5d0 */
int avPlayerMp4Init(struct AvPlayerDemuxObj *obj)
{
	if (SceMp4_30E49E4D(obj->m_mp4Handle, &obj->m_streamCount, &obj->m_duration) < 0) {
		avPlayerLogError(obj->m_dbgLevel, "Init", 117, " Failed to start File ");
		return -1;
	}
	avPlayerLogInfo(obj->m_dbgLevel, "Init", 121, " Streams count: %d ", obj->m_streamCount);
	return obj->m_streamCount;
}

/* 0x810ba626 */
int avPlayerMp4Close(struct AvPlayerDemuxObj *obj)
{
	if (SceMp4_920623C8(obj->m_mp4Handle) < 0)
		return -1;
	SceMp4_7B4832FE(obj->m_mp4Handle, &obj->m_auInfo);
	avPlayerHeapFree(obj->m_activeFileCb);
	avPlayerHeapFree(obj->m_activeMemCb);
	return 0;
}

/* 0x810ba654 */
int avPlayerMp4GetStreamInfo(struct AvPlayerDemuxObj *obj, uint32_t trackIdx,
			     struct AvStreamInfoOut *out)
{
	struct AvMp4TrackInfo info;
	sceClibMemset(&info, 0, sizeof(info));
	int err = SceMp4_8BE0E3D3(obj->m_mp4Handle, trackIdx, &info);
	if (info.m_trackType == 0) {
		if (info.m_codecType != 1) {
			out->m_codecId = 4;
			avPlayerLogInfo(obj->m_dbgLevel, "GetStreamInfo", 153,
					"GetStreamInfo: Unsupported Codec type ");
			return -1;
		}
		out->m_codecId = 0;
		out->m_type = 0;
		out->m_width = info.m_width;
		out->m_height = info.m_height;
		out->m_aspectRatio = info.m_aspectRatio;
		out->m_cropX = (uint16_t)info.m_cropX;
		out->m_cropY = (uint16_t)info.m_cropY;
		out->m_cropW = (uint8_t)info.m_cropW;
		out->m_cropH = (uint8_t)info.m_cropH;
		out->m_profile = info.m_profile;
	} else if (info.m_trackType == 1) {
		if (info.m_codecType != 2 && info.m_codecType != 4) {
			out->m_codecId = 4;
			avPlayerLogError(obj->m_dbgLevel, "GetStreamInfo", 181,
					 "GetStreamInfo: Unsupported Codec type ");
			return -1;
		}
		out->m_codecId = 2;
		out->m_type = 1;
		if (info.m_channelCount > 2u) {
			avPlayerLogError(obj->m_dbgLevel, "GetStreamInfo", 188,
					 " Channel count %d greater than 2. Exiting",
					 info.m_trackType);
			return -1;
		}
		out->m_channelCount = (uint16_t)info.m_channelCount;
		out->m_sampleRate = info.m_sampleRate;
	} else {
		return -1;
	}
	out->m_duration = obj->m_duration;
	out->m_startTime = 0;
	out->m_language[0] = info.m_language[0];
	out->m_language[1] = info.m_language[1];
	out->m_language[2] = info.m_language[2];
	out->m_language[3] = info.m_language[3];
	return err;
}

/* 0x810ba7ac */
int avPlayerMp4EnableTrack(struct AvPlayerDemuxObj *obj, uint32_t trackIdx)
{
	return SceMp4_609E57AD(obj->m_mp4Handle, trackIdx, 1);
}

/* 0x810ba7b8 */
int avPlayerMp4DisableTrack(struct AvPlayerDemuxObj *obj, uint32_t trackIdx)
{
	return SceMp4_609E57AD(obj->m_mp4Handle, trackIdx, 0);
}

/* 0x810ba7c4 */
int avPlayerMp4SeekStart(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_40351E1A(obj->m_mp4Handle);
}

/* 0x810ba7ce */
int avPlayerMp4GetNextAUInfo(struct AvPlayerDemuxObj *obj, struct AvMp4AuOut *out)
{
	int err;
	if (obj->m_mode == 2)
		err = SceMp4_32A15788(obj->m_mp4Handle, &obj->m_auInfo);
	else if (obj->m_mode == 3)
		err = SceMp4_40C64DC0(obj->m_mp4Handle, &obj->m_auInfo);
	else
		err = SceMp4_20A01112(obj->m_mp4Handle, &obj->m_auInfo);

	if (err < 0) {
		avPlayerLogError(obj->m_dbgLevel, "GetNextAUInfo", 244, "Error in GetNextAU");
		return -1;
	}
	out->m_dts = obj->m_auInfo.m_dts;
	out->m_isKeyFrame = (obj->m_auInfo.m_isKeyFrame > 0) ? 1u : 0u;
	out->m_pts = obj->m_auInfo.m_pts;
	out->m_dataSize = obj->m_auInfo.m_dataSize;
	out->m_trackId = (uint8_t)obj->m_auInfo.m_trackId;
	out->m_isEos = obj->m_auInfo.m_isEos;
	return err;
}

/* 0x810ba860 */
int avPlayerMp4GetAUData(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_D092A066(obj->m_mp4Handle);
}

/* 0x810ba86a */
int avPlayerMp4StubOp(void)
{
	return 0;
}

/* 0x810ba86e */
int avPlayerMp4Reset(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_96676BA0(obj->m_mp4Handle);
}

/* 0x810ba878 */
int avPlayerMp4ReadVideo(struct AvPlayerDemuxObj *obj, uint32_t track, void *src, void *dst)
{
	(void)obj;
	(void)track;
	return SceMp4_A7C09746(src, dst);
}

/* 0x810ba884 */
int avPlayerMp4ReadAudio(struct AvPlayerDemuxObj *obj, uint32_t track, void *src, void *dst)
{
	(void)obj;
	(void)track;
	return SceMp4_6B69F900(src, dst);
}

/* 0x810ba890 */
int avPlayerMp4Stop(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_94E1305D(obj->m_mp4Handle);
}

/* 0x810ba89a */
int avPlayerMp4Flush(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_EFE299C9(obj->m_mp4Handle);
}

/* 0x810ba8a4 */
int avPlayerMp4Pause(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_A870587F(obj->m_mp4Handle);
}

/* 0x810ba8ae */
int avPlayerMp4Resume(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_D2871F1C(obj->m_mp4Handle);
}

/* 0x810ba8b8 */
int avPlayerMp4EndOfStream(struct AvPlayerDemuxObj *obj)
{
	return SceMp4_CB91CEBC(obj->m_mp4Handle);
}

/* 0x810ba9e8 */
struct AvPlayerAudioDecObj *avPlayerAudioDecCtor(struct AvPlayerAudioDecObj *obj)
{
	obj->m_allocArg = NULL;
	obj->m_dbgLevel = 0;
	obj->m_vtable = g_avPlayerAudioDecVtbl;
	obj->m_codecHandle = NULL;
	obj->m_inBuf = NULL;
	obj->m_outBuf = NULL;
	obj->m_workBuf = NULL;
	return obj;
}

/* 0x810baa04 */
struct AvPlayerAudioDecObj *avPlayerAudioDecDtor(struct AvPlayerAudioDecObj *obj)
{
	obj->m_vtable = _ZTV19AvPlayerDecoderBase + 2;
	return obj;
}

/* 0x810baa12 */
struct AvPlayerAudioDecObj *avPlayerAudioDecDeletingDtor(struct AvPlayerAudioDecObj *obj)
{
	if (obj != NULL) {
		obj->m_vtable = _ZTV19AvPlayerDecoderBase + 2;
		avPlayerHeapFree(obj);
	}
	return obj;
}

extern int avPlayerAacDecInit(void *dec, void *desc);
extern int avPlayerAacDecDecode(void *dec, void *au, void *out);
extern int avPlayerAacDecShutdown(void *dec);

const void *const g_avPlayerBaseVtbl[2] = { 0, 0 };
const void *const g_avPlayerDecBaseVtbl[2] = { 0, 0 };
const void *const g_avPlayerDemuxVtbl[12] = {
	(const void *)avPlayerDemuxDtor,
	(const void *)avPlayerDemuxDeletingDtor,
	(const void *)avPlayerMp4Open,
	(const void *)avPlayerMp4Init,
	(const void *)avPlayerMp4Close,
	(const void *)avPlayerMp4GetStreamInfo,
	(const void *)avPlayerMp4EnableTrack,
	(const void *)avPlayerMp4DisableTrack,
	(const void *)avPlayerMp4SeekStart,
	(const void *)avPlayerMp4GetNextAUInfo,
	(const void *)avPlayerMp4GetAUData,
	(const void *)avPlayerMp4Reset,
};
const void *const g_avPlayerAudioDecVtbl[5] = {
	(const void *)avPlayerAudioDecDtor,
	(const void *)avPlayerAudioDecDeletingDtor,
	(const void *)avPlayerAacDecInit,
	(const void *)avPlayerAacDecDecode,
	(const void *)avPlayerAacDecShutdown,
};
