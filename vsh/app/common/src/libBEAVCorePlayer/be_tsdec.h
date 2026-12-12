/*
 * The MPEG-2 transport stream demultiplexer component (kind BE_KIND_TSDEC): its thread reads the
 * stream through the input port in whole packets and feeds them to SceBemp2sys's demultiplexer,
 * which reports the PAT and the PMTs; the component asks its listener which elementary streams
 * to play, opens an output port for each and passes the streams' PES payloads on through them.
 *
 * The thread name, the property names and the event names are Sony's; the class, member and
 * constant names are ours.
 */
#ifndef BE_TSDEC_H
#define BE_TSDEC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_mem.h"
#include "be_component.h"
#include "be_event.h"
#include "be_message.h"
#include "be_mutex.h"
#include "be_os.h"
#include "be_payload.h"
#include "be_port.h"
#include "be_property.h"
#include "be_ts_demuxer.h"

#define BE_TSDEC_COND_COUNT		4
#define BE_TSDEC_THREAD_PRIORITY	165
#define BE_TSDEC_THREAD_STACK_SIZE	0x4000
#define BE_TSDEC_OUTPORT_GROWTH		5
#define BE_TSDEC_LIST_GROWTH		5
#define BE_TSDEC_PACKET_SIZE		188
#define BE_TSDEC_READ_PACKETS		4096	/* "tsdec-rbufpktsize" when it is not given */
#define BE_TSDEC_BITRATE_PERIOD		500000	/* microseconds */
#define BE_TSDEC_DEFAULT_SPEED		100	/* percent */
/* The demultiplexer's packet block pool: blocks at first, blocks added, free blocks kept. */
#define BE_TSDEC_INITIAL_BLOCKS		5
#define BE_TSDEC_GROW_BLOCKS		5
#define BE_TSDEC_MAX_FREE_BLOCKS	15

/* m_flags */
#define BE_TSDEC_RUNNING	0x00000001
#define BE_TSDEC_STARTED	0x00000002	/* the demultiplexer is open and the thread reads */
#define BE_TSDEC_END		0x00000004	/* the input reached the stream's end */
#define BE_TSDEC_PAUSE_REQUEST	0x00000100
#define BE_TSDEC_PLAY_REQUEST	0x00000200
#define BE_TSDEC_FLUSH_REQUEST	0x00010000
#define BE_TSDEC_COMMAND	0x80000000	/* a request waits for the thread */

/* m_mutex's condition variables */
#define BE_TSDEC_COND_STARTED	0
#define BE_TSDEC_COND_END	1
#define BE_TSDEC_COND_FLUSHED	2
#define BE_TSDEC_COND_PAUSED	3

/* The messages the component answers besides the commands. */
#define BE_MESSAGE_TSDEC_REPORT_PROGRAM		1100
#define BE_MESSAGE_TSDEC_COUNT_VIDEO		1200
#define BE_MESSAGE_TSDEC_COUNT_AUDIO		1201
#define BE_MESSAGE_TSDEC_GET_VIDEO_PIDS		1202
#define BE_MESSAGE_TSDEC_GET_AUDIO_PIDS		1203
#define BE_MESSAGE_TSDEC_GET_VIDEO_STREAMS	1204
#define BE_MESSAGE_TSDEC_GET_AUDIO_STREAMS	1205

/* The capabilities of the component and of its ports. */
extern BePropertySet *g_beTsdecCapabilities;
extern BePropertySet *g_beTsdecInportCapabilities;
extern BePropertySet *g_beTsdecOutportCapabilities;

/* An output port and the elementary stream it carries. */
typedef struct BeTsdecOutput {
	uint16_t pid;
	int streamKind;
	BePortBase *port;
	bool unitStart;		/* a PES packet began: the next payload carries its times */
	bool sequencePending;	/* the arrived sequence mark is still to go out through the port */
} BeTsdecOutput;

/* A program of the PAT. */
typedef struct BeTsdecProgram {
	uint16_t programNumber;
	uint16_t pid;		/* of its PMT */
} BeTsdecProgram;

/*
 * An elementary stream of a program's PMT; the engine sets enabled on the ones to play. In the
 * copies a stream selector chooses from, the selector marks the stream it returns enabled and
 * chosen.
 */
typedef struct BeTsdecStream {
	uint16_t pid;
	int avStreamType;
	const uint8_t *descriptors;
	int descriptorLength;
	bool enabled;
	bool chosen;
} BeTsdecStream;

/* An elementary stream's PID and type. */
typedef struct BeTsdecStreamId {
	int pid;
	int avStreamType;
} BeTsdecStreamId;

/* The data of BE_EVENT_TSDEC_PAT_PARSED: the PAT's programs. */
class BeTsdecPatData {
public:
	static void DeleteProgram(BeTsdecProgram *program)
	{
		if (program != 0)
			beFree(program);
	}

	BeTsdecPatData()
	{
		programs.Init(BE_TSDEC_LIST_GROWTH, DeleteProgram);
	}

	virtual ~BeTsdecPatData()
	{
		programs.Term(true);
	}

	BeArray<BeTsdecProgram *> programs;
};

class BeTsdecPatEvent : public BeEvent {
public:
	BeTsdecPatEvent()
	{
		m_id = BE_EVENT_TSDEC_PAT_PARSED;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeTsdecPatData m_data;
};

/* The data of BE_EVENT_TSDEC_PMT_PARSED: a program's video streams, then its audio streams. */
class BeTsdecPmtData {
public:
	static void DeleteStream(BeTsdecStream *stream)
	{
		if (stream != 0)
			beFree(stream);
	}

	BeTsdecPmtData()
	{
		pid = -1;
		programNumber = -1;
		streams.Init(BE_TSDEC_LIST_GROWTH, DeleteStream);
	}

	virtual ~BeTsdecPmtData()
	{
		streams.Term(true);
	}

	uint16_t pid;
	uint16_t programNumber;
	BeArray<BeTsdecStream *> streams;
};

class BeTsdecPmtEvent : public BeEvent {
public:
	BeTsdecPmtEvent()
	{
		m_id = BE_EVENT_TSDEC_PMT_PARSED;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeTsdecPmtData m_data;
};

/* The data of BE_EVENT_TSDEC_CHK_STRTYPE: the listener maps a PMT stream type. */
class BeTsdecStreamTypeData {
public:
	BeTsdecStreamTypeData()
	{
		streamType = 0;
		avStreamType = -1;
	}

	virtual ~BeTsdecStreamTypeData() {}

	uint8_t streamType;
	int avStreamType;
};

class BeTsdecStreamTypeEvent : public BeEvent {
public:
	BeTsdecStreamTypeEvent()
	{
		m_id = BE_EVENT_TSDEC_CHK_STRTYPE;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeTsdecStreamTypeData m_data;
};

/* The data of BE_EVENT_TSDEC_CHK_STRTYP_EX: the same with the stream's PMT descriptors. */
class BeTsdecStreamTypeExData {
public:
	BeTsdecStreamTypeExData()
	{
		streamType = 0;
		avStreamType = -1;
		pid = -1;
		descriptors = 0;
		descriptorLength = 0;
	}

	virtual ~BeTsdecStreamTypeExData() {}

	uint8_t streamType;
	int avStreamType;
	uint16_t pid;
	const uint8_t *descriptors;
	int descriptorLength;
};

class BeTsdecStreamTypeExEvent : public BeEvent {
public:
	BeTsdecStreamTypeExEvent()
	{
		m_id = BE_EVENT_TSDEC_CHK_STRTYP_EX;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeTsdecStreamTypeExData m_data;
};

/* What BE_MESSAGE_TSDEC_REPORT_PROGRAM asks for: the PMT event of a program sent again. */
class BeTsdecProgramRequest {
public:
	BeTsdecProgramRequest()
	{
		programNumber = 0;
		pid = 0;
	}

	virtual ~BeTsdecProgramRequest() {}

	int programNumber;
	int pid;		/* of the program's PMT */
};

class BeTsdecProgramMessage : public BeMessage {
public:
	BeTsdecProgramMessage()
	{
		Renew(BE_MESSAGE_TSDEC_REPORT_PROGRAM);
	}

	BeTsdecProgramRequest m_request;
};

/* What BE_MESSAGE_TSDEC_COUNT_* answer: the number of a program's video or audio streams. */
class BeTsdecStreamCountRequest {
public:
	BeTsdecStreamCountRequest()
	{
		programNumber = 0;
		count = 0;
	}

	virtual ~BeTsdecStreamCountRequest() {}

	int programNumber;
	int count;
};

template <int ID>
class BeTsdecStreamCountMessage : public BeMessage {
public:
	BeTsdecStreamCountMessage()
	{
		Renew(ID);
	}

	BeTsdecStreamCountRequest m_request;
};

/*
 * What BE_MESSAGE_TSDEC_GET_* fill: a program's video or audio streams, BeTsdecStreamId entries
 * for the PIDs, BeTsdecStream entries for the streams.
 */
template <class T>
class BeTsdecStreamListRequest {
public:
	BeTsdecStreamListRequest()
	{
		programNumber = 0;
		list = 0;
		max = 0;
		count = 0;
	}

	virtual ~BeTsdecStreamListRequest() {}

	int programNumber;
	T *list;
	int max;
	int count;
};

template <int ID, class T>
class BeTsdecStreamListMessage : public BeMessage {
public:
	BeTsdecStreamListMessage()
	{
		Renew(ID);
	}

	BeTsdecStreamListRequest<T> m_request;
};

class BeTsEngine;

class BeTsdecInPort : public BeMport {
public:
	BeTsdecInPort();
	virtual ~BeTsdecInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beTsdecInportCapabilities == 0 || !g_beTsdecInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beTsdecInportCapabilities == 0)
			return false;
		return g_beTsdecInportCapabilities->AcceptsAll(properties);
	}
};

class BeTsdecOutPort : public BeMport {
public:
	BeTsdecOutPort();
	virtual ~BeTsdecOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beTsdecOutportCapabilities == 0 || !g_beTsdecOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beTsdecOutportCapabilities == 0)
			return false;
		return g_beTsdecOutportCapabilities->AcceptsAll(properties);
	}
};

class BeTsdec : public BeAvComponent, public BeMp2sysDescListener, public BeMp2sysPesListener {
public:
	static void DeleteOutput(BeTsdecOutput *output)
	{
		if (output != 0) {
			if (output->port != 0) {
				delete output->port;
				output->port = 0;
			}
			beFree(output);
		}
	}

	/* The engine the player passed in "tsdecopt", or 0. */
	BeTsEngine *GetEngine();
	/* Whether an output carries the stream already. */
	bool HasOutput(BeTsdecStream *stream);
	/*
	 * Tells the listener a program's streams and, when it enabled one no output carries, opens
	 * the outputs anew.
	 */
	void ReportProgram(BeMp2sysPidInfo *program, int programNumber, int pid)
		__attribute__((always_inline));
	/* Takes the sequence mark the engine queued when the read reaches it. */
	void TakeSequenceMark(BeTsEngine *engine);
	/* Sends the end of the stream through every output. */
	void SendEndOfStream(SceUInt64 position);
	/* Has the input's source go back to the start of the stream. */
	void RewindInput();

	BeTsdec();
	virtual bool Close();
	virtual ~BeTsdec();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	/*
	 * Sony's build keeps an out-of-line member here that only answers true and that nothing
	 * calls; its name is lost.
	 */
	bool CanCreateOutputs();
	/* Opens an output port for each enabled stream of the PMT event and starts it. */
	bool CreateOutputs(BeTsdecPmtEvent *event);
	/* Adds the program's video or audio streams to the PMT event; false when memory ran out. */
	bool AddStreams(BeTsdecPmtEvent *event, BeMp2sysPidInfo *program, bool video);
	virtual void OnDemuxerEvent(int event, BeMp2sysPidInfo *pidInfo);
	virtual void ResolveStreamType(uint8_t streamType, int *avStreamType);
	virtual void ResolveStreamTypeWithDesc(uint8_t streamType, int *avStreamType,
		BeMp2sysPidInfo *pidInfo, const uint8_t *descriptors, int descriptorLength, int version);
	virtual void OnPesHeader(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo);
	virtual void OnPesPayload(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo, const void *data,
		int size);
	virtual bool GetInfo(BeComponentInfo *info);
	/* A program's streams of a kind into a list of at most max entries; the entries filled. */
	int GetAudioStreams(int programNumber, BeTsdecStream *streams, int max);
	int GetVideoStreams(int programNumber, BeTsdecStream *streams, int max);
	int GetAudioPids(int programNumber, BeTsdecStreamId *ids, int max);
	int GetVideoPids(int programNumber, BeTsdecStreamId *ids, int max);
	int CountAudioStreams(int programNumber);
	int CountVideoStreams(int programNumber);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);
	/* As CanCreateOutputs: an out-of-line member that only answers true; its name is lost. */
	bool CanOpenDemuxer();
	/* Creates the demultiplexer, or resets it, with the "tsdecopt" options. */
	bool OpenDemuxer();
	void Run();

	BeTsdecInPort *m_inPort;
	BeArray<BeTsdecOutput *> m_outputs;
	SceUID m_thread;
	SceUInt32 m_flags;
	BeTsDemuxer *m_demuxer;
	BeMutex *m_mutex;
	int m_readPackets;		/* the packets read at a time ("tsdec-rbufpktsize") */
	int m_packetSize;		/* a packet with its extra header */
	int m_speed;			/* BE_TSDEC_DEFAULT_SPEED */
	bool m_pmtParsed;
	SceUInt64 m_bitrate;
	int m_readSize;			/* the read buffer's size */
	bool m_reserved;
	int m_streamKbps[2];		/* video, audio */
	SceUInt64 m_videoBytes;
	SceUInt64 m_audioBytes;
};

/* Registers the component kind; its creator, or 0 when it is registered already or fails. */
BeComponentCreator beTsdecComponentRegister(void);
void beTsdecComponentUnregister(void);

#endif
