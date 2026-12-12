/*
 * The ISO base media file demultiplexer component (kind BE_KIND_ISOBMFDEC): its thread reads the
 * file through the input port, hands the bytes to the box parser until the movie box is complete,
 * reports the tracks, and then passes each chosen track's samples on through an output port of
 * their own, in file order or by decoding time.
 *
 * The thread name, the property names and the event names are Sony's; the class, member and
 * constant names are ours.
 */
#ifndef BE_ISOBMFDEC_H
#define BE_ISOBMFDEC_H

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
#include "be_isobmf.h"
#include "be_isobmf_track.h"

#define BE_ISOBMFDEC_COND_COUNT			4
#define BE_ISOBMFDEC_THREAD_PRIORITY		165
#define BE_ISOBMFDEC_THREAD_STACK_SIZE		0x4000
#define BE_ISOBMFDEC_OUTPORT_GROWTH		5
#define BE_ISOBMFDEC_PROBE_SIZE			0x1000	/* the bytes read at a time for the parser */
#define BE_ISOBMFDEC_SAMPLE_ALIGN		0x80
#define BE_ISOBMFDEC_MIN_SAMPLE_BUFFER		0x20000
#define BE_ISOBMFDEC_MAX_PAGE_COUNT		1024	/* pages of 1 KiB the page buffer holds */
#define BE_ISOBMFDEC_MIN_PAGE_COUNT		4
#define BE_ISOBMFDEC_READ_RETRIES		10
#define BE_ISOBMFDEC_BITRATE_PERIOD		500000	/* microseconds */
#define BE_ISOBMFDEC_DEFAULT_SPEED		100	/* percent; below 0 plays backwards */
#define BE_ISOBMFDEC_DEFAULT_SAMPLE_RATE	48000
#define BE_ISOBMFDEC_DEFAULT_CHANNELS		2
/* The interleave a track may fall behind the others by before the file counts as not interleaved. */
#define BE_ISOBMFDEC_AUDIO_INTERLEAVE		0x40000
#define BE_ISOBMFDEC_VIDEO_INTERLEAVE		0x300000
#define BE_ISOBMFDEC_TEXT_PAYLOAD_RETRIES	8

/* m_flags */
#define BE_ISOBMFDEC_RUNNING		0x00000001
#define BE_ISOBMFDEC_STARTED		0x00000002	/* the tracks are reported */
#define BE_ISOBMFDEC_END		0x00000004	/* the input ended or failed */
#define BE_ISOBMFDEC_PREPARED		0x00000008
#define BE_ISOBMFDEC_PARSING		0x00000010	/* the movie box is still being read */
#define BE_ISOBMFDEC_PARSED		0x00000020
#define BE_ISOBMFDEC_END_SENT		0x00000040
#define BE_ISOBMFDEC_PAUSE_REQUEST	0x00000100
#define BE_ISOBMFDEC_PLAY_REQUEST	0x00000200
#define BE_ISOBMFDEC_PLAYING		0x00000400
#define BE_ISOBMFDEC_FLUSH_REQUEST	0x00001000
#define BE_ISOBMFDEC_SEEK_REQUEST	0x00002000
#define BE_ISOBMFDEC_COMMAND		0x80000000	/* a request waits for the thread */

/* m_mutex's condition variables */
#define BE_ISOBMFDEC_COND_PARSED	0
#define BE_ISOBMFDEC_COND_FLUSHED	2
#define BE_ISOBMFDEC_COND_PAUSED	3

/* m_order: how the thread picks the track whose sample goes out next. */
#define BE_ISOBMFDEC_ORDER_DTS		0	/* the earliest decoding time, wrapping at 32 bits */
#define BE_ISOBMFDEC_ORDER_OFFSET	1	/* the lowest file offset */
#define BE_ISOBMFDEC_ORDER_DTS_LOW	2	/* the earliest low word of the decoding time */

/* How the thread steps through the samples, by m_speed. */
#define BE_ISOBMFDEC_STEP_ALL		0	/* every sample, in m_order */
#define BE_ISOBMFDEC_STEP_FORWARD	1	/* the video sync samples, forward */
#define BE_ISOBMFDEC_STEP_BACKWARD	2	/* the video sync samples, backward */

/* The messages the component answers besides the commands. */
#define BE_MESSAGE_ISOBMFDEC_REPORT_TRACKS	1101
#define BE_MESSAGE_ISOBMFDEC_GET_MOVIE		1400
#define BE_MESSAGE_ISOBMFDEC_GET_AVC_PROFILE	1401

/* The track info flags: which of the fields the track has. */
#define BE_ISOBMFDEC_TRACK_SIZE		0x01
#define BE_ISOBMFDEC_TRACK_LANGUAGE	0x02
#define BE_ISOBMFDEC_TRACK_VIDEO_SIZE	0x04
#define BE_ISOBMFDEC_TRACK_APERTURE	0x08
#define BE_ISOBMFDEC_TRACK_ASPECT	0x10

/* The capabilities of the component and of its ports. */
extern BePropertySet *g_beIsobmfdecCapabilities;
extern BePropertySet *g_beIsobmfdecInportCapabilities;
extern BePropertySet *g_beIsobmfdecOutportCapabilities;

/* The memory the player keeps for its stream buffers, which the movie box must leave free. */
extern SceUInt32 g_beStreamBufferSize;

/* What the component tells of a track when it reports them. */
typedef struct BeIsobmfdecTrackInfo {
	int index;
	int trackId;
	SceUInt32 flags;		/* BE_ISOBMFDEC_TRACK_* */
	int streamKind;
	float width;
	float height;
	float volume;
	char language[4];
	uint16_t videoWidth;
	uint16_t videoHeight;
	BeIsobmfCleanAperture aperture;
	BeIsobmfPixelAspect aspect;
	int avcLevel;
	SceUInt32 maxBitrate;		/* AAC */
	SceUInt32 avgBitrate;
	int sampleRate;
	uint8_t channels;
	bool sbr;
} BeIsobmfdecTrackInfo;

/* A track the listener may choose. */
typedef struct BeIsobmfdecTrackChoice {
	bool chosen;
	BeIsobmfdecTrackInfo *info;
} BeIsobmfdecTrackChoice;

/* A track of the movie and whether it was chosen. */
class BeIsobmfdecTrack {
public:
	bool chosen;
	int index;
	BeIsobmfTrack track;
};

/* An output port and the track it carries. */
typedef struct BeIsobmfdecOutput {
	int trackIndex;
	int streamKind;
	BePortBase *port;
} BeIsobmfdecOutput;

/* A sample the thread read but could not pass on yet. */
typedef struct BeIsobmfdecPending {
	bool pending;
	BeIsobmfSampleInfo info;
} BeIsobmfdecPending;

/* The data of BE_EVENT_BMFDEC_HDR_PARSED. */
class BeIsobmfdecHeaderData {
public:
	BeIsobmfdecHeaderData()
	{
		parsed = false;
		durationUs = 0;
	}

	virtual ~BeIsobmfdecHeaderData() {}

	bool parsed;
	SceUInt64 durationUs;
};

class BeIsobmfdecHeaderEvent : public BeEvent {
public:
	BeIsobmfdecHeaderEvent()
	{
		m_id = BE_EVENT_BMFDEC_HDR_PARSED;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeIsobmfdecHeaderData m_data;
};

/* The data of BE_EVENT_BMFDEC_TRK_PARSED: the tracks, which the listener marks as chosen. */
class BeIsobmfdecTrackData {
public:
	static void DeleteChoice(BeIsobmfdecTrackChoice *choice)
	{
		if (choice != 0)
			beFree(choice);
	}

	BeIsobmfdecTrackData()
	{
		count = 0;
		choices.Init(BE_ISOBMFDEC_OUTPORT_GROWTH, DeleteChoice);
	}

	virtual ~BeIsobmfdecTrackData()
	{
		choices.Term(true);
	}

	SceUInt32 count;
	BeArray<BeIsobmfdecTrackChoice *> choices;
};

class BeIsobmfdecTrackEvent : public BeEvent {
public:
	BeIsobmfdecTrackEvent()
	{
		m_id = BE_EVENT_BMFDEC_TRK_PARSED;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeIsobmfdecTrackData m_data;
};

/* The data of BE_EVENT_BMFDEC_NO_MOOV_BOX: the file ended before the movie box. */
class BeIsobmfdecNoMovieData {
public:
	BeIsobmfdecNoMovieData()
	{
		fileSize = -1;
	}

	virtual ~BeIsobmfdecNoMovieData() {}

	SceUInt64 fileSize;
};

class BeIsobmfdecNoMovieEvent : public BeEvent {
public:
	BeIsobmfdecNoMovieEvent()
	{
		m_id = BE_EVENT_BMFDEC_NO_MOOV_BOX;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeIsobmfdecNoMovieData m_data;
};

/* The data of BE_EVENT_BMFDEC_NO_MEM: the memory needed and what is left. */
class BeIsobmfdecNoMemoryData {
public:
	BeIsobmfdecNoMemoryData()
	{
		needed = 0;
		available = 0;
	}

	virtual ~BeIsobmfdecNoMemoryData() {}

	SceSize needed;
	SceSize available;
};

class BeIsobmfdecNoMemoryEvent : public BeEvent {
public:
	BeIsobmfdecNoMemoryEvent()
	{
		m_id = BE_EVENT_BMFDEC_NO_MEM;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeIsobmfdecNoMemoryData m_data;
};

/* What BE_MESSAGE_ISOBMFDEC_GET_MOVIE answers: the movie box, 0 before it is read. */
class BeIsobmfdecMovieRequest {
public:
	virtual ~BeIsobmfdecMovieRequest() {}

	IsoBox *movie;
};

class BeIsobmfdecMovieMessage : public BeMessage {
public:
	BeIsobmfdecMovieRequest m_request;
};

/* What BE_MESSAGE_ISOBMFDEC_GET_AVC_PROFILE answers: the AVC track's profile class, 0 for none. */
class BeIsobmfdecAvcProfileRequest {
public:
	BeIsobmfdecAvcProfileRequest()
	{
		profile = 0;
	}

	virtual ~BeIsobmfdecAvcProfileRequest() {}

	int profile;
};

class BeIsobmfdecAvcProfileMessage : public BeMessage {
public:
	BeIsobmfdecAvcProfileMessage()
	{
		Renew(BE_MESSAGE_ISOBMFDEC_GET_AVC_PROFILE);
	}

	BeIsobmfdecAvcProfileRequest m_request;
};

/* The time the file's first bytes play to and the bytes a time needs, for the source to pace by. */
class BeIsobmfdecDataMap {
public:
	virtual ~BeIsobmfdecDataMap() {}

	/* The file bytes needed to play to timeUs; -1 before the header is parsed. */
	virtual SceInt64 GetDataSizeForTime(SceUInt64 timeUs) = 0;
	/* The time the file's first size bytes play to; -1 before the header is parsed. */
	virtual SceInt64 GetTimeForDataSize(SceUInt64 size) = 0;
};

/* Where the sample writer hands a track's sample data. */
class BeIsobmfdecSampleSink {
public:
	virtual ~BeIsobmfdecSampleSink() {}

	/* Passes size bytes of info's sample on through the track's output port; first begins it. */
	virtual bool WriteSample(int trackIndex, BeIsobmfSampleInfo *info, bool first, const void *data,
		SceUInt32 size) = 0;
};

/*
 * Passes the sample info describes, size bytes at data, through sink; AVC samples go out with
 * start codes and, at a sync sample, the parameter sets before them.
 */
bool beIsobmfdecWriteSample(const void *data, SceUInt32 size, BeIsobmfdecTrack *track,
	BeIsobmfSampleInfo *info, BeIsobmfdecSampleSink *sink);

class BeIsobmfdecInPort : public BeMport {
public:
	BeIsobmfdecInPort();
	virtual ~BeIsobmfdecInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beIsobmfdecInportCapabilities == 0 || !g_beIsobmfdecInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beIsobmfdecInportCapabilities == 0)
			return false;
		return g_beIsobmfdecInportCapabilities->AcceptsAll(properties);
	}
};

class BeIsobmfdecOutPort : public BeMport {
public:
	BeIsobmfdecOutPort();
	virtual ~BeIsobmfdecOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beIsobmfdecOutportCapabilities == 0 ||
		    !g_beIsobmfdecOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beIsobmfdecOutportCapabilities == 0)
			return false;
		return g_beIsobmfdecOutportCapabilities->AcceptsAll(properties);
	}
};

class BeIsobmfdec : public BeAvComponent, public BeIsobmfdecDataMap, public BeIsobmfdecSampleSink {
public:
	static void DeleteOutput(BeIsobmfdecOutput *output)
	{
		if (output != 0) {
			if (output->port != 0) {
				delete output->port;
				output->port = 0;
			}
			beFree(output);
		}
	}

	/* The lock over the parser and the tracks, which the thread and the pacing calls share. */
	void LockTracks()
	{
		while (beOsAtomicCompareAndSwap32(&m_lock, 0, 1) == 1)
			beOsSleepUs(10);
	}

	void UnlockTracks()
	{
		beOsAtomicCompareAndSwap32(&m_lock, 1, 0);
	}

	void DeleteTracks()
	{
		if (m_tracks != 0) {
			delete[] m_tracks;
			m_tracks = 0;
		}
		m_trackCount = 0;
	}

	void FreeBuffers()
	{
		if (m_pages != 0) {
			beFree(m_pages);
			m_pages = 0;
		}
		m_pagesSize = 0;
		m_pagesLength = 0;
		m_pagesOffset = -1;
		if (m_sample != 0) {
			beFree(m_sample);
			m_sample = 0;
		}
		m_sampleSize = 0;
	}

	/*
	 * Copies the bytes of a payload read from the input into buffer, takes the stream position and
	 * size from its descriptor and counts the bytes toward the bit rate; deletes the payload. Sets
	 * length to the bytes copied, leaves it as it is when there were none.
	 */
	void TakeData(BePayload *payload, void *buffer, SceUInt32 size, int &length);
	/* Whether the thread runs with no command waiting for it. */
	bool IsReading();
	/* Steps the selected track on after its sample went out, or keeps the sample pending. */
	void FinishSample(int selected, int mode, bool written, BeIsobmfSampleInfo *info,
		BeIsobmfdecPending *pending);
	/* Moves the selected track to its last sample. */
	void SkipToLastSample(int selected);
	/* Makes the sample buffer hold size bytes, when the memory is there. */
	void GrowSampleBuffer(SceUInt32 size);
	/* Has the input's source go to offset; true when it went. */
	bool SeekInput(SceUInt64 offset);
	bool LoadPage(SceUInt64 offset);
	bool CopyFromPage(BeIsobmfSampleInfo *info);
	/* Has the input's source go back to the start of the file; false without a source. */
	bool RewindInput();
	/* Sends the end of the stream through every output. */
	void SendEndOfStream();
	/* Tells the listener the memory ran short and ends the stream. */
	void SendNoMemory(SceSize needed);
	/* Moves the tracks to the seek time. */
	void SeekTracks(BeIsobmfdecPending *pending);

	BeIsobmfdec();
	virtual bool Close();
	virtual ~BeIsobmfdec();
	/* Forgets the movie box, the movie header and the duration. */
	void ResetMovie();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	virtual void SendHeaderParsed(bool parsed, SceUInt64 durationUs, BeIsobmfdecDataMap *map);
	virtual void SendTracks(SceUInt32 count, BeIsobmfdecTrackInfo *infos);
	virtual SceInt64 GetDataSizeForTime(SceUInt64 timeUs);
	virtual SceInt64 GetTimeForDataSize(SceUInt64 size);
	virtual bool GetInfo(BeComponentInfo *info);
	virtual bool WriteSample(int trackIndex, BeIsobmfSampleInfo *info, bool first, const void *data,
		SceUInt32 size);
	/* Answers BE_MESSAGE_ISOBMFDEC_GET_AVC_PROFILE from the AVC tracks' parameter sets. */
	void GetAvcProfile(BeIsobmfdecAvcProfileMessage *message);
	/* Reports the tracks' infos to the listener. */
	bool ReportTracks();
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);
	/* Reads up to size bytes at offset of the file into buffer; -1 on an error, 0 when none came. */
	int ReadAt(void *buffer, SceUInt64 offset, SceUInt32 size);
	/* Reads the next sample of the chosen tracks into the sample buffer and passes it on. */
	void PassSample(BeIsobmfSampleInfo *infos, BeIsobmfdecPending *pending);
	/* Reads up to size bytes of the file from where the input stands. */
	int Read(void *buffer, SceUInt32 size);
	/* As PassSample, reading the file a page buffer at a time. */
	void PassSampleFromPages(BeIsobmfSampleInfo *infos, BeIsobmfdecPending *pending);
	/* The movie's duration in microseconds from the movie header, -1 when it has none. */
	SceUInt64 UpdateDuration();
	/* Reads the movie header and the tracks once the movie box is complete. */
	void ParseMovie();
	void Run();

	BeIsobmfdecInPort *m_inPort;
	BeArray<BeIsobmfdecOutput *> m_outputs;
	SceUID m_thread;
	SceUInt32 m_flags;
	BeMutex *m_mutex;
	volatile uint32_t m_lock;	/* guards the parser and the tracks */
	BeIsobmfDecoder *m_decoder;
	SceUInt64 m_fileSize;
	SceUInt64 m_position;		/* the input's read position */
	int m_speed;			/* BE_ISOBMFDEC_DEFAULT_SPEED */
	IsoBox *m_movie;		/* moov */
	IsoBox *m_movieHeader;		/* mvhd */
	SceUInt64 m_durationUs;
	uint16_t m_videoWidth;
	uint16_t m_videoHeight;
	int m_sampleRate;
	int m_channels;
	BeIsobmfdecTrack *m_tracks;
	int m_trackCount;
	bool m_reserved;
	bool m_stop;
	uint8_t *m_sample;		/* the sample buffer */
	SceUInt32 m_sampleSize;
	SceUInt32 m_pageCount;		/* "isobmf-pagesize" */
	uint8_t *m_pages;		/* the page buffer */
	SceUInt32 m_pagesSize;
	SceUInt32 m_pagesLength;
	SceUInt64 m_pagesOffset;
	SceUInt64 m_seekTimeUs;
	int m_seekSpeed;
	SceUInt64 m_bitrate;
	SceUInt64 m_bitrateTime;
	SceUInt64 m_bitrateBytes;
	uint8_t m_order;		/* "isobmfdec-dmux-order" */
	bool m_autoRewind;		/* "isobmfdec-auto-rewind" */
};

/* Registers the component kind; its creator, or 0 when it is registered already or fails. */
BeComponentCreator beIsobmfdecComponentRegister(void);
void beIsobmfdecComponentUnregister(void);

#endif
