/*
 * The transport stream engine (BE_PLAYER_ENGINE_TYPE_TS): plays an MPEG-2 transport stream from a
 * URL or an opened stream through an input stream source, an optional ring buffer and the TS
 * demultiplexer, and builds the rest of the graph (AU buffers, decoders, frame buffers, the A/V
 * synchroniser and the closed caption decoder) as the demultiplexer reports its output ports. It
 * keeps the programs of the stream's PAT, lets the host's listener choose the program and the
 * elementary streams to play, and queues the sequence marks the demultiplexer passes on.
 *
 * Sony's binary names none of these: the class, member, method and constant names are ours.
 */
#ifndef BE_TS_ENGINE_H
#define BE_TS_ENGINE_H

#include <scetypes.h>
#include "be_player_engine.h"
#include "be_event.h"
#include "be_component_factory.h"
#include "be_property.h"
#include "be_stream.h"
#include "be_port.h"
#include "be_sequence_mark.h"
#include "be_tsdec.h"
#include "be_codec_property.h"
#include "be_os.h"

class BeAvComponent;
class BePortBase;
class BePayload;
class BeComponentInfo;
class BeStreamInfo;

/* The interface kind the TS engine answers GetInterface with, besides the engines' one. */
#define BE_TS_ENGINE_VERSION	3
/* The reference frames of an AVC stream: as many as fit the decoder's picture buffer. */
#define BE_TS_ENGINE_DPB_MACROBLOCKS	18000
#define BE_TS_ENGINE_REF_FRAMES_MAX	16
#define BE_TS_ENGINE_REF_FRAMES_UNSIZED	6
/* The "aubuf" property of the engine's AU buffers. */
#define BE_TS_ENGINE_AUBUF_TAG		0x69676E626F756E64ULL
#define BE_TS_ENGINE_MP3_VERSION	3
/* The stream kind the engine reports a closed-caption decoder it could not make under. */
#define BE_TS_ENGINE_CAPTION_KIND	30001
#define BE_TS_ENGINE_KIND		80010000

/* The ring buffer's default settings: sixteen packets a read. */
#define BE_TS_ENGINE_RINGBUF_CHUNK	(16 * BE_TSDEC_PACKET_SIZE)
#define BE_TS_ENGINE_RINGBUF_SIZE	0x2F0000
#define BE_TS_ENGINE_RINGBUF_CENTER	10

/* The decoders' default reference frames. */
#define BE_TS_ENGINE_REF_FRAMES		3

/* The sequence value of a mark whose source gives none, until the host sets one. */
#define BE_TS_ENGINE_SEQUENCE_VALUE	0x2000

/* The program number the engine never takes for the one it plays. */
#define BE_TS_ENGINE_NO_PROGRAM		70000

/*
 * Chooses among a program's elementary streams (BeTsListener::GetStreamSelector): the index in
 * streams of the one to play, or -1.
 */
class BeTsStreamSelector {
public:
	virtual ~BeTsStreamSelector() {}
	/* a slot the library never calls; its name and role are not known */
	virtual void Unused() = 0;
	virtual int SelectStream(bool video, BeTsdecStream *streams, int count) = 0;
};

/*
 * The host's listener of a TS engine (BeTsEngineParam::listener): the programs of the PAT, the
 * stream types the demultiplexer does not know and the closed caption data.
 */
class BeTsListener {
public:
	virtual ~BeTsListener() {}
	virtual void OnPatParsed(BePlayerEngine *engine, int count, int *programNumbers) = 0;
	/* The program the engine played is not in the new PAT. */
	virtual void OnProgramLost(BePlayerEngine *engine, int programNumber) = 0;
	/* The selector of the streams to play, or 0 to leave the demultiplexer's choice. */
	virtual BeTsStreamSelector *GetStreamSelector() { return 0; }
	virtual bool CheckStreamType(SceUInt8 streamType, int *avStreamType) { return true; }
	virtual bool CheckStreamTypeEx(SceUInt8 streamType, int *avStreamType, SceInt16 pid,
		const SceUInt8 *descriptors, int descriptorLength) { return true; }
	/* The reference frames the video decoder is to keep. */
	virtual int GetRefFrames() { return BE_TS_ENGINE_REF_FRAMES; }
	virtual void OnCaptionData(SceUInt16 service, SceUInt16 size, const void *data) {}
};

/*
 * The settings of a TS engine. The host sets the fields after listener that the engine copies
 * but never reads; nothing in the library reads them, so their names are guesses.
 */
class BeTsEngineParam : public BePlayerEngineParam {
public:
	BeTsEngineParam()
	{
		type = BE_PLAYER_ENGINE_TYPE_TS;
		listener = 0;
		liveSource = false;
		seamless = false;
		startPosition = 0;
		trickPlay = false;
		audioSync = true;
		streamInfo = 0;
		indexed = false;
		extraHeaderSize = 0;
		extraHeaderBeforeSync = false;
		defaultSequenceValue = BE_TS_ENGINE_SEQUENCE_VALUE;
	}

	BeTsListener *listener;
	bool liveSource;
	bool seamless;
	int bufferingMode;
	int defaultSequenceValue;	/* the value of a sequence mark whose source gives none */
	int startPosition;
	bool trickPlay;
	bool audioSync;
	BeStreamInfo *streamInfo;	/* the demultiplexer's "tsdecopt" */
	bool indexed;
	int extraHeaderSize;
	bool extraHeaderBeforeSync;
};

/* The message the engine sends its AU buffers when it queues a sequence mark of its own. */
#define BE_MESSAGE_SEQUENCE_MARK	1010

class BeSequenceMarkRequest {
public:
	virtual ~BeSequenceMarkRequest() {}
};

class BeSequenceMarkMessage : public BeMessage {
public:
	BeSequenceMarkMessage()
	{
		Renew(BE_MESSAGE_SEQUENCE_MARK);
	}

	BeSequenceMarkRequest m_request;
};

/* A program of the PAT as the engine keeps it. */
typedef struct BeTsEngineProgram {
	int programNumber;
	int pmtPid;
} BeTsEngineProgram;

class BeTsEngine : public BePlayerEngine, public BeEventListener, public BeParamProvider {
	friend class BeTsdec;

public:
	BeTsEngine();
	virtual ~BeTsEngine();

	static int GetVersion()
	{
		return BE_TS_ENGINE_VERSION;
	}

	static bool IsKindOf(int kind)
	{
		bool result = false;

		if (kind == BE_TS_ENGINE_KIND || kind == BE_PLAYER_ENGINE_KIND ||
		    kind == BE_EVENT_LISTENER_KIND)
			return true;
		return result;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->getVersion = GetVersion;
		iface->kind = BE_TS_ENGINE_KIND;
		iface->isKindOf = IsKindOf;
		return true;
	}

	virtual int GetType()
	{
		return BE_PLAYER_ENGINE_TYPE_TS;
	}

	virtual bool Open(const char *url, const BePlayerEngineParam *param);
	virtual bool Open(BeStream *stream, bool closeStream, const BePlayerEngineParam *param);
	virtual bool Start();
	virtual bool Close();
	virtual bool Pause();
	virtual bool Resume();
	virtual bool Stop();
	virtual bool SetMute(int track, bool mute);
	virtual bool SetPlaySpeed(int speed, int position);
	virtual int GetPlaySpeed();
	virtual bool SeekSeconds(int seconds);
	virtual bool SeekStopped(int position);

	virtual bool IsPlayable()
	{
		return m_firstFrameShown;
	}

	virtual int GetState()
	{
		return m_state;
	}

	virtual bool GetVideoInfo(BePlayerVideoInfo *info);
	virtual bool GetCaptionInfo(BePlayerCaptionInfo *info);
	virtual BePayload *GetAudioInfo();
	virtual bool SetSuspended(bool suspended);
	virtual bool GetVideoTrack(BePlayerVideoInfo *info, SceInt64 *position);
	virtual bool GetAudioTrack(BePlayerVideoInfo *info, SceInt64 *position);

	virtual const char *GetUrl()
	{
		if (m_stream == 0)
			return 0;
		return m_stream->GetUrl();
	}

	virtual int GetWidth()
	{
		return m_width;
	}

	virtual int GetHeight()
	{
		return m_height;
	}

	virtual SceUInt64 GetPosition();
	virtual SceUInt64 GetDuration();

	virtual int GetVideoTrackId()
	{
		return m_videoTrackId;
	}

	virtual int GetAudioTrackId()
	{
		return m_audioTrackId;
	}

	virtual BeStream *GetStream()
	{
		return m_stream;
	}

	virtual BeObject *FindComponent(int kind, int index, BePropertySet *properties);

	virtual bool HasComponent(BeObject *component)
	{
		return m_components.Find(static_cast<BeAvComponent *>(component)) >= 0;
	}

	virtual BePlayerEngineObserver *GetObserver()
	{
		return m_params.observer;
	}

	virtual bool OnEvent(BeObject *sender, BeEvent *event);
	virtual bool GetParam(const char *name, BeAvComponent *component, BeEvent *event,
		BePropertyValue *value);
	virtual void OnSuspend();
	virtual void OnResume();

	/* Switches the demultiplexer to the program of the PAT with the number. */
	bool SetProgram(int programNumber);
	/* The PID of the PMT of the program played, or 0. */
	int GetProgramPmtPid();
	/* Queues a sequence mark of the engine's own for the demultiplexer to pass on. */
	bool QueueSequenceMark();
	/* Queues a sequence mark carrying source; *number is its number. */
	bool QueueSequenceMark(int *number, BeSequenceMarkSource *source);
	/* Tells the AU buffers a sequence mark was queued. */
	bool SendSequenceMark();

	/* What the demultiplexer finds in a program's PMT. */
	int CountVideoStreams(int programNumber);
	int CountAudioStreams(int programNumber);
	int GetVideoPids(int programNumber, BeTsdecStreamId *pids, int max);
	int GetAudioPids(int programNumber, BeTsdecStreamId *pids, int max);
	int GetVideoStreams(int programNumber, BeTsdecStream *streams, int max);
	int GetAudioStreams(int programNumber, BeTsdecStream *streams, int max);

	/* The components' info: GetInfo of the ring buffer, the demultiplexer and the rest. */
	bool GetRingbufInfo(BeComponentInfo *info);
	bool GetDemuxInfo(BeComponentInfo *info);
	bool GetAubufInfo(int index, BeComponentInfo *info);
	bool GetVframebufInfo(BeComponentInfo *info);
	bool GetAframebufInfo(BeComponentInfo *info);
	/* The bytes a video frame buffer takes. */
	int GetFrameBufferSize();

	static void DeleteComponent(BeAvComponent *component)
	{
		if (component != 0)
			delete component;
	}

	int GetSelectedAudioPid() const { return m_audioTrack; }
	bool SetAudioTrack(int pid);
	static void DeleteProgram(BeTsEngineProgram *program);

private:
	/* Drops the components and makes the engine a closed one. */
	bool Reset();
	/* Whether the AU buffer of the stream (0 audio, 1 video) still fills before playback. */
	bool IsBuffering(SceUInt32 index);
	/* Builds the part of the graph the port of event asks for. */
	/* Rebuilds the graph from the demultiplexer on and asks the PMT again. */
	bool RestartStreams();
	static void SetAllocator(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc,
		BeFreeFunc freeFunc);
	bool SetStreamTypeMap(uint8_t streamType, int avStreamType);
	bool GetStreamTypeMap(uint8_t streamType, int *avStreamType);
	void DumpPrograms();
	bool ConnectPort(BeAvComponent *sender, BePortEvent *event);
	void DropComponent(BeAvComponent **slot);
	bool MakeComponent(BeAvComponent **slot, BeComponentFactory *factory, BeFactoryCreator create,
		BeAvComponent *sender, BePortEvent *event, int streamKind);
	bool PlugComponent(BeAvComponent **slot, BeComponentFactory *factory,
		BeFactoryPortCreator createPort, BeAvComponent *sender, BePortEvent *event);
	BePortBase *GetAubufPort(BeAvComponent *aubuf);
	/* Marks the streams of the PMT to play, with the listener's selector. */
	void SelectStreams(BeTsdecPmtData *data);
	bool GetComponentParam(const char *name, BeAvComponent *component, BePortEvent *event,
		BePropertyValue *value);

	/* Tells the observer the play state. */
	void NotifyState()
	{
		if (m_params.observer != 0)
			m_params.observer->OnStateChanged(this, m_state);
	}

	/* Sets the play state under the state mutex. */
	void SetState(int state)
	{
		beOsMutexLock(m_stateMutex);
		m_state = state;
		beOsMutexUnlock(m_stateMutex);
	}

	BeStream *m_stream;		/* the input stream source's */
	int m_programNumber;		/* the program played, -1 for none */
	BeArray<BeTsEngineProgram *> m_programs;
	int m_videoTrackId;
	int m_audioTrackId;
	int m_videoTrack;		/* the PIDs of the chosen streams, 0 for none */
	int m_audioTrack;
	int m_requestedAudioPid;	/* the audio stream to take when the PMT next arrives, 0 for any */
	bool m_tracksChosen;
	int m_sequenceValue;		/* the arrived mark's value, set by the demultiplexer */
	int m_stateMutex;
	int m_mutex;
	int m_state;			/* BE_PLAYER_ENGINE_STATE_* */
	int m_width;
	int m_height;
	bool m_opened;
	bool m_audioEnabled;
	SceUChar8 m_closeStream;	/* a flag */
	bool m_sequenceStarted;
	bool m_sequenceIdle;
	bool m_markPending;
	BeSequenceMarkList m_marks;
	bool m_muted;
	BeTsEngineParam m_params;
	bool m_discarded;		/* the source took BE_COMMAND_DISCARD */
	SceUInt64 m_videoTime;		/* the video clock, microseconds */
	bool m_noVideo;
	int m_refFrames;
	BeAvComponent *m_captionDecoder;
	BeAvComponent *m_source;
	BeAvComponent *m_ringbuf;
	BeAvComponent *m_demux;
	BeAvComponent *m_aubuf[2];	/* audio, video */
	BeAvComponent *m_videoDecoder;
	BeAvComponent *m_audioDecoder;
	BeAvComponent *m_vframebuf;
	BeAvComponent *m_aframebuf;
	BeAvComponent *m_avsync;
	BePortBase *m_demuxPort;
	BePortBase *m_videoPort;	/* the synchroniser's output ports */
	BePortBase *m_audioPort;
	BePayload *m_videoFrame;
	BePayload *m_audioFrame;
	BeArray<BeAvComponent *> m_components;
	bool m_useRingbuf;
	int m_ringbufChunkSize;
	int m_ringbufSize;
	int m_ringbufCenter;
	bool m_seeking;
	bool m_firstFrameShown;
	BePlayerVideoInfo m_lastVideo;
	bool m_buffering[2];		/* the AU buffers still fill: audio, video */
	bool m_lastFrameDecoded;
	SceUInt64 m_firstPts;		/* the first frame's time after a start or seek */
	const char *m_url;
	BeStream *m_openedStream;
	BeTsdecOption m_tsdecOption;
};

#endif
