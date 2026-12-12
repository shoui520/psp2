/*
 * The player's view of SceBemp2sys's stream information: the PAT/PMT tables the transport
 * stream demultiplexer collects, reached through the stream information handle's control
 * messages, and the sink the library calls back as it parses.
 *
 * The class, method and parameter names are ours: Sony's binary carries none. The methods
 * follow the control message numbers the library dispatches on.
 */
#ifndef BE_STREAM_INFO_H
#define BE_STREAM_INFO_H

#include <stdint.h>
#include <scetypes.h>
#include "be_mem.h"

struct BeMp2sysStreamInfoHandle;
struct BeMp2sysSectionStorage;
struct BeMp2sysPayloadParser;

/* A 33-bit PES time stamp as the library passes it: the high and the low word. */
typedef struct BeMp2sysTime {
	int32_t high;
	uint32_t low;
} BeMp2sysTime;

/*
 * The library's record of a PID: the PAT, a program's PMT or an elementary stream. The player
 * reads the program number, the PID, the stream offset of the packet being parsed and an
 * elementary stream's descriptors from it.
 */
typedef struct BeMp2sysPidInfo {
	int32_t valid;			/* 1 while the PID is in use */
	int32_t programNumber;
	int16_t pid;
	int16_t pendingPid;
	int8_t continuityCounter;
	uint8_t payloadUnitStart;
	uint8_t scramblingControl;
	uint8_t hasAdaptationField;
	int16_t adaptationFieldLength;
	uint8_t randomAccessIndicator;
	SceUInt64 timeStamp;		/* what the packet was handed to the library with */
	const uint8_t *descriptors;	/* an elementary stream's PMT descriptors */
	int32_t descriptorLength;
	uint8_t needsUpdate;
	struct BeMp2sysPayloadParser *parser;
	struct BeMp2sysPidInfo *children;
	struct BeMp2sysPidInfo *next;
} BeMp2sysPidInfo;

/* What the library tells of the PES packet it parses. */
typedef struct BeMp2sysPesInfo {
	uint8_t streamType;
	uint8_t streamId;
	int32_t avStreamType;
	BeMp2sysTime pts;
	BeMp2sysTime dts;
	uint32_t packetLength;
	uint32_t bytesRead;
} BeMp2sysPesInfo;

/* One elementary stream of a program, as the stream information lists them. */
typedef struct BeMp2sysEsEntry {
	BeMp2sysEsEntry() : pid(0xffff), avStreamType(-1) {}

	uint8_t streamType;
	uint16_t pid;
	int32_t avStreamType;
} BeMp2sysEsEntry;

/* The stream information's control messages. */
enum BeMp2sysStreamInfoMessage {
	BE_MP2SYS_STREAM_INFO_IS_PAT_COMPLETE = 0,
	BE_MP2SYS_STREAM_INFO_GET_PROGRAM_COUNT = 1,
	BE_MP2SYS_STREAM_INFO_GET_PROGRAM_LIST = 2,
	BE_MP2SYS_STREAM_INFO_GET_PMT_PID = 3,
	BE_MP2SYS_STREAM_INFO_IS_PMT_COMPLETE = 4,
	BE_MP2SYS_STREAM_INFO_GET_PROGRAM_NUMBER = 5,
	BE_MP2SYS_STREAM_INFO_GET_ES_COUNT = 6,
	BE_MP2SYS_STREAM_INFO_GET_ES_LIST = 7,
	BE_MP2SYS_STREAM_INFO_GET_ES_AV_STREAM_TYPE = 8,
	BE_MP2SYS_STREAM_INFO_GET_PID_DESCRIPTORS = 9,
	BE_MP2SYS_STREAM_INFO_SET_PID_FILTER = 10,
	BE_MP2SYS_STREAM_INFO_ADD_PID_FILTER_MASK = 11,
	BE_MP2SYS_STREAM_INFO_REMOVE_PID_FILTER_MASK = 12,
	BE_MP2SYS_STREAM_INFO_REMOVE_PID_FILTER = 13
};

/* The parameter blocks of the control messages. */
typedef struct BeMp2sysProgramListParam {
	int maxCount;
	uint16_t *programs;
	int count;
} BeMp2sysProgramListParam;

typedef struct BeMp2sysProgramPidParam {
	uint16_t key;
	uint16_t value;
	int found;
} BeMp2sysProgramPidParam;

typedef struct BeMp2sysPmtParam {
	uint16_t pmtPid;
	int result;
} BeMp2sysPmtParam;

typedef struct BeMp2sysEsListParam {
	uint16_t pmtPid;
	int maxCount;
	BeMp2sysEsEntry *entries;
	int count;
} BeMp2sysEsListParam;

typedef struct BeMp2sysEsAvStreamTypeParam {
	uint16_t pmtPid;
	uint16_t esPid;
	int avStreamType;
	int found;
} BeMp2sysEsAvStreamTypeParam;

typedef struct BeMp2sysPidDescriptorsParam {
	uint16_t pmtPid;
	uint16_t pid;
	int length;
	const uint8_t *descriptors;
} BeMp2sysPidDescriptorsParam;

typedef struct BeMp2sysPidFilterParam {
	uint16_t pid;
	uint32_t mask;
	void *listener;
	int result;
} BeMp2sysPidFilterParam;

typedef struct BeMp2sysPidFilterMaskParam {
	uint16_t pid;
	uint32_t mask;
	int result;
} BeMp2sysPidFilterMaskParam;

typedef struct BeMp2sysPidParam {
	uint16_t pid;
	int result;
} BeMp2sysPidParam;

class BeStreamInfoSink;

typedef struct BeMp2sysStreamInfoInitParam {
	BeStreamInfoSink *sink;
} BeMp2sysStreamInfoInitParam;

extern "C" {
int SceBemp2sys_81EB635C(BeMp2sysStreamInfoHandle **handle);	/* create */
void SceBemp2sys_C877BD9E(BeMp2sysStreamInfoHandle *handle);	/* destroy */
int SceBemp2sys_958E24CE(BeMp2sysStreamInfoHandle *handle, const BeMp2sysStreamInfoInitParam *param);
void SceBemp2sys_6D48B143(BeMp2sysStreamInfoHandle *handle);	/* release */
int SceBemp2sys_25E3FEF3(BeMp2sysStreamInfoHandle *handle, int message, void *param);
/* the library's allocator, set with the player's */
void SceBemp2sys_491AD648(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc, BeFreeFunc freeFunc);
}

/* What the library calls while it parses the stream the information covers. */
class BeStreamInfoSink {
public:
	virtual ~BeStreamInfoSink() {}
	virtual void OnPesHeader(uint16_t pid, BeMp2sysTime pts, BeMp2sysTime dts) = 0;
	virtual void OnPesPayload(uint16_t pid, BeMp2sysTime pts, BeMp2sysTime dts, const uint8_t *data,
		int32_t size) = 0;
	virtual void OnSection(uint16_t pid, const uint8_t *section, int32_t length, int32_t status,
		BeMp2sysSectionStorage *storage) = 0;
	virtual void OnTsPayload(BeMp2sysPidInfo *pidInfo, const uint8_t *data, int32_t size) = 0;
	virtual void OnTsPacket(BeMp2sysPidInfo *pidInfo, const uint8_t *packet, int32_t packetSize,
		const uint8_t *payload, int32_t payloadSize)
	{
	}
};

class BeStreamInfo : public BeStreamInfoSink {
public:
	BeStreamInfo();
	virtual ~BeStreamInfo();

	virtual void OnPesHeader(uint16_t pid, BeMp2sysTime pts, BeMp2sysTime dts);
	virtual void OnPesPayload(uint16_t pid, BeMp2sysTime pts, BeMp2sysTime dts, const uint8_t *data,
		int32_t size);
	virtual void OnSection(uint16_t pid, const uint8_t *section, int32_t length, int32_t status,
		BeMp2sysSectionStorage *storage);
	virtual void OnTsPayload(BeMp2sysPidInfo *pidInfo, const uint8_t *data, int32_t size);
	virtual void OnTsPacket(BeMp2sysPidInfo *pidInfo, const uint8_t *packet, int32_t packetSize,
		const uint8_t *payload, int32_t payloadSize);

	/* Creates and initialises the library's handle; false when there already is one. */
	virtual bool Initialize();
	virtual bool Terminate();

	bool IsPatComplete();
	int GetProgramCount();
	int GetProgramList(int maxCount, uint16_t *programs);
	bool GetPmtPid(uint16_t programNumber, uint16_t *pmtPid);
	bool IsPmtComplete(uint16_t pmtPid);
	bool GetProgramNumber(uint16_t pmtPid, uint16_t *programNumber);
	int GetEsCount(uint16_t pmtPid);
	int GetEsList(uint16_t pmtPid, int maxCount, BeMp2sysEsEntry *entries);
	bool GetEsAvStreamType(uint16_t pmtPid, uint16_t esPid, int *avStreamType);
	const uint8_t *GetPidDescriptors(uint16_t pmtPid, uint16_t pid, int *length);
	bool SetPidFilter(uint16_t pid, uint32_t mask, void *listener);
	bool AddPidFilterMask(uint16_t pid, uint32_t mask);
	bool RemovePidFilterMask(uint16_t pid, uint32_t mask);
	bool RemovePidFilter(uint16_t pid);

private:
	BeMp2sysStreamInfoHandle *m_handle;
};

#endif
