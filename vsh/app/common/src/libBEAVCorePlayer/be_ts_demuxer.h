/*
 * The player's view of SceBemp2sys's transport stream demultiplexer: the handle, the buffers fed
 * to it, and the PID tree (the PAT, its programs' PMTs, their elementary streams) reached
 * through the demultiplexer's control messages.
 *
 * The class, method and parameter names are ours: Sony's binary carries none. The methods
 * follow the control message numbers the library dispatches on.
 */
#ifndef BE_TS_DEMUXER_H
#define BE_TS_DEMUXER_H

#include <stdint.h>
#include <scetypes.h>
#include "be_mem.h"
#include "be_stream_info.h"

struct BeMp2sysDemuxerHandle;
class BeMp2sysSectionListener;

/* BeMp2sysDemuxerListener::OnDemuxerEvent's events. */
#define BE_MP2SYS_EVENT_PAT_PARSED	1
#define BE_MP2SYS_EVENT_PMT_PARSED	2
#define BE_MP2SYS_EVENT_PID_ADDED	3	/* the first packet of a PID */
#define BE_MP2SYS_EVENT_PAT_SECTION	4	/* a PAT section begins */
#define BE_MP2SYS_EVENT_PMT_SECTION	5	/* a PMT section begins */
#define BE_MP2SYS_EVENT_SECTION_PARSED	6	/* another table's section */
#define BE_MP2SYS_EVENT_PCR		7	/* a PCR updated the bit rate */

/* The av stream types FindFirstEs and FindNextEs take for any video or any audio stream. */
#define BE_MP2SYS_AV_STREAM_VIDEO_ANY	0
#define BE_MP2SYS_AV_STREAM_AUDIO_ANY	10000

/* What the demultiplexer tells of the tables it parses, and asks of the stream types it meets. */
class BeMp2sysDemuxerListener {
public:
	virtual ~BeMp2sysDemuxerListener() {}
	virtual void OnDemuxerEvent(int event, BeMp2sysPidInfo *pidInfo) = 0;
	/* Maps a PMT stream type the library does not know to one of the player's. */
	virtual void ResolveStreamType(uint8_t streamType, int *avStreamType) {}
};

/* The same, asked again with the elementary stream's PMT descriptors. */
class BeMp2sysDescListener : public BeMp2sysDemuxerListener {
public:
	virtual void ResolveStreamTypeWithDesc(uint8_t streamType, int *avStreamType,
		BeMp2sysPidInfo *pidInfo, const uint8_t *descriptors, int descriptorLength, int version)
	{
	}
};

/* What the demultiplexer hands the PES packets of a PID to. */
class BeMp2sysPesListener {
public:
	virtual ~BeMp2sysPesListener() {}
	virtual void OnPesHeader(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo) = 0;
	virtual void OnPesPayload(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo, const void *data,
		int size) = 0;
};

#define BE_MP2SYS_ERROR_INVALID_ARG	((int)0x81004001)

#define BE_TS_DEMUXER_PARAM_VERSION	1

/* The demultiplexer asks its listener to tell stream types from the PMT's descriptors too. */
#define BE_MP2SYS_DEMUXER_FLAG_USE_DESCRIPTORS	0x1

typedef int (*BeMp2sysLogFunc)(const char *message);

/* The demultiplexer's control messages. */
enum BeMp2sysDemuxerMessage {
	BE_MP2SYS_DEMUXER_FIND_PID_INFO = 0,
	BE_MP2SYS_DEMUXER_GET_NEXT_PROGRAM = 1,
	BE_MP2SYS_DEMUXER_FIND_PROGRAM = 2,
	BE_MP2SYS_DEMUXER_FIND_NEXT_ES = 3,
	BE_MP2SYS_DEMUXER_FIND_FIRST_ES = 4,
	BE_MP2SYS_DEMUXER_FIND_ES_BY_PID = 5,
	BE_MP2SYS_DEMUXER_GET_MAX_PMT_COUNT = 6,
	BE_MP2SYS_DEMUXER_GET_BITRATE = 7,
	BE_MP2SYS_DEMUXER_SET_PTS_OFFSET = 8,
	BE_MP2SYS_DEMUXER_ATTACH_STREAM_INFO = 9,
	BE_MP2SYS_DEMUXER_IS_PES_PID = 10,
	BE_MP2SYS_DEMUXER_SET_PES_LISTENER = 11,
	BE_MP2SYS_DEMUXER_GET_AV_STREAM_TYPE = 12,
	BE_MP2SYS_DEMUXER_GET_SECTION_LISTENER = 13,
	BE_MP2SYS_DEMUXER_SET_SECTION_LISTENER = 14,
	BE_MP2SYS_DEMUXER_GET_CURRENT_PID_INFO = 15,
	BE_MP2SYS_DEMUXER_SET_EXTRA_HEADER_SIZE = 16,
	BE_MP2SYS_DEMUXER_GET_PROGRAM_COUNT = 17,
	BE_MP2SYS_DEMUXER_GET_ES_COUNT = 18,
	BE_MP2SYS_DEMUXER_SET_PES_STATE = 19,
	BE_MP2SYS_DEMUXER_SET_STREAM_TYPE_MAP = 20,
	BE_MP2SYS_DEMUXER_GET_STREAM_TYPE_MAP = 21,
	BE_MP2SYS_DEMUXER_SET_FLAGS = 22
};

/* What the library reaches the owner of a demultiplexer handle through. */
class BeMp2sysHost {
public:
	virtual ~BeMp2sysHost() {}
	virtual bool Initialize(const struct BeTsDemuxerParam *param) = 0;
	virtual void Terminate() = 0;
	virtual bool IsInitialized() = 0;
	virtual BeMp2sysPidInfo *GetCurrentPidInfo() = 0;
	virtual bool IsDemuxer() { return false; }
};

/* What a demultiplexer is made with. */
typedef struct BeTsDemuxerParam {
	int version;			/* BE_TS_DEMUXER_PARAM_VERSION */
	void *userData;
	BeMp2sysDemuxerListener *listener;
	int initialBlocks;		/* the packet block pool: blocks at first, */
	int growBlocks;			/* blocks added when it runs out, */
	int maxFreeBlocks;		/* and free blocks kept */
	int extraHeaderSize;		/* bytes before each packet's sync byte */
	bool extraHeaderBeforeSync;
	BeStreamInfo *streamInfo;
} BeTsDemuxerParam;

/* The same, as the library takes it. */
typedef struct BeMp2sysDemuxerInitParam {
	BeMp2sysHost *host;
	void *userData;
	BeMp2sysDemuxerListener *listener;
	int initialBlocks;
	int growBlocks;
	int maxFreeBlocks;
	int extraHeaderSize;
	int extraHeaderBeforeSync;
	BeStreamInfo *streamInfo;
} BeMp2sysDemuxerInitParam;

/* The parameter blocks of the control messages. */
typedef struct BeMp2sysFindPidInfoParam {
	uint16_t pid;
	BeMp2sysPidInfo *pidInfo;
} BeMp2sysFindPidInfoParam;

typedef struct BeMp2sysNextProgramParam {
	BeMp2sysPidInfo *pat;
	BeMp2sysPidInfo *current;
	int found;
	BeMp2sysPidInfo *next;
} BeMp2sysNextProgramParam;

typedef struct BeMp2sysFindProgramParam {
	int programNumber;
	BeMp2sysPidInfo *pidInfo;
} BeMp2sysFindProgramParam;

typedef struct BeMp2sysFindNextEsParam {
	BeMp2sysPidInfo *pmt;
	BeMp2sysPidInfo *current;
	int avStreamType;
	BeMp2sysPidInfo *es;
} BeMp2sysFindNextEsParam;

typedef struct BeMp2sysFindFirstEsParam {
	BeMp2sysPidInfo *pmt;
	int avStreamType;
	BeMp2sysPidInfo *es;
} BeMp2sysFindFirstEsParam;

typedef struct BeMp2sysFindEsByPidParam {
	BeMp2sysPidInfo *pmt;
	uint32_t pid;
	BeMp2sysPidInfo *es;
} BeMp2sysFindEsByPidParam;

typedef struct BeMp2sysPtsOffsetParam {
	SceInt64 offset;
} BeMp2sysPtsOffsetParam;

typedef struct BeMp2sysAttachStreamInfoParam {
	BeStreamInfo *streamInfo;
} BeMp2sysAttachStreamInfoParam;

typedef struct BeMp2sysIsPesPidParam {
	uint16_t pid;
	int isPes;
} BeMp2sysIsPesPidParam;

typedef struct BeMp2sysPesListenerParam {
	uint16_t pid;
	BeMp2sysPesListener *listener;
	int result;
} BeMp2sysPesListenerParam;

typedef struct BeMp2sysAvStreamTypeParam {
	uint16_t pid;
	int avStreamType;
} BeMp2sysAvStreamTypeParam;

typedef struct BeMp2sysGetSectionListenerParam {
	uint16_t pid;
	BeMp2sysSectionListener *listener;
} BeMp2sysGetSectionListenerParam;

typedef struct BeMp2sysSetSectionListenerParam {
	uint16_t pid;
	BeMp2sysSectionListener *listener;
	int result;
} BeMp2sysSetSectionListenerParam;

typedef struct BeMp2sysExtraHeaderParam {
	int size;
	int beforeSync;
} BeMp2sysExtraHeaderParam;

typedef struct BeMp2sysEsCountParam {
	BeMp2sysPidInfo *pmt;
	int count;
} BeMp2sysEsCountParam;

typedef struct BeMp2sysPesStateParam {
	uint16_t pid;
	int state;
	int result;
} BeMp2sysPesStateParam;

typedef struct BeMp2sysSetStreamTypeMapParam {
	uint8_t streamType;
	int avStreamType;
	int result;
	int previous;
} BeMp2sysSetStreamTypeMapParam;

typedef struct BeMp2sysGetStreamTypeMapParam {
	uint8_t streamType;
	int result;
	int avStreamType;
} BeMp2sysGetStreamTypeMapParam;

typedef struct BeMp2sysFlagsParam {
	uint32_t flags;
	int result;
} BeMp2sysFlagsParam;

extern "C" {
void SceBemp2sys_0287CA06(BeMp2sysLogFunc logFunc);
int SceBemp2sys_69F282FF(int level);
int SceBemp2sys_CF2FD310(void);
int SceBemp2sys_BBB64B8E(BeMp2sysDemuxerHandle **handle);	/* create */
void SceBemp2sys_9EA526F4(BeMp2sysDemuxerHandle *handle);	/* destroy */
int SceBemp2sys_4EE90DC7(BeMp2sysDemuxerHandle *handle, const BeMp2sysDemuxerInitParam *param);
void SceBemp2sys_D8F3128B(BeMp2sysDemuxerHandle *handle);	/* release */
int SceBemp2sys_541D24AE(BeMp2sysDemuxerHandle *handle, int message, void *param);
int SceBemp2sys_6901B91F(BeMp2sysDemuxerHandle *handle, const uint8_t *data, int size, int *consumed,
	SceUInt64 timeStamp);
}

class BeTsDemuxer : public BeMp2sysHost {
public:
	/* The library's allocator, log function and log level. */
	static void SetAllocator(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc, BeFreeFunc freeFunc);
	static void SetLogFunc(BeMp2sysLogFunc logFunc);
	static int SetLogLevel(int level);
	static int GetLogLevel();

	BeTsDemuxer();
	virtual void Terminate();
	virtual ~BeTsDemuxer();
	/* Creates and initialises the library's handle; false when there already is one. */
	virtual bool Initialize(const BeTsDemuxerParam *param);
	virtual bool IsInitialized();
	/* The PID of the packet being parsed. */
	virtual BeMp2sysPidInfo *GetCurrentPidInfo();
	virtual bool IsDemuxer() { return true; }

	/* Parses size bytes of the stream; *consumed tells how many were taken. */
	int Parse(const uint8_t *data, int size, int *consumed, SceUInt64 timeStamp);
	BeMp2sysPidInfo *FindPidInfo(uint16_t pid);
	/* The program after current under pat, the first one when current is 0. */
	BeMp2sysPidInfo *GetNextProgram(BeMp2sysPidInfo *pat, BeMp2sysPidInfo *current, bool *found);
	BeMp2sysPidInfo *FindProgram(int programNumber);
	BeMp2sysPidInfo *FindNextEs(BeMp2sysPidInfo *pmt, BeMp2sysPidInfo *current, int avStreamType);
	BeMp2sysPidInfo *FindFirstEs(BeMp2sysPidInfo *pmt, int avStreamType);
	BeMp2sysPidInfo *FindEsByPid(BeMp2sysPidInfo *pmt, uint16_t pid);
	int GetMaxPmtCount();
	int GetBitrate();
	void SetPtsOffset(SceInt64 offset);
	void AttachStreamInfo(BeStreamInfo *streamInfo);
	bool IsPesPid(uint16_t pid);
	bool SetPesListener(uint16_t pid, BeMp2sysPesListener *listener);
	int GetAvStreamType(int16_t pid);
	BeMp2sysSectionListener *GetSectionListener(uint16_t pid);
	bool SetSectionListener(uint16_t pid, BeMp2sysSectionListener *listener);
	void SetExtraHeaderSize(int size, bool beforeSync);
	int GetProgramCount();
	int GetEsCount(BeMp2sysPidInfo *pmt);
	bool SetPesState(uint16_t pid, int state);
	/* Maps a PMT stream type to one of the player's. */
	bool SetStreamTypeMap(uint8_t streamType, int avStreamType);
	int GetStreamTypeMap(uint8_t streamType);
	bool UseDescriptors();

private:
	BeMp2sysDemuxerHandle *m_handle;
};

#endif
