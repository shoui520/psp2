/*
 * The MP4 engine (BE_PLAYER_ENGINE_TYPE_MP4): plays an MP4 file from a URL or an opened stream
 * through an input stream source, an optional ring buffer and the ISOBMF (or MP4) demultiplexer,
 * and builds the rest of the graph (AU buffers, decoders, frame buffers, the A/V synchroniser and
 * the caption component) as the demultiplexer reports its output ports. It is the components'
 * event listener and parameter provider.
 *
 * Sony's binary names none of these: the class, member, method and constant names are ours.
 */
#ifndef BE_MP4_ENGINE_H
#define BE_MP4_ENGINE_H

#include <scetypes.h>
#include "be_player_engine.h"
#include "be_event.h"
#include "be_component_factory.h"
#include "be_property.h"
#include "be_stream.h"
#include "be_isobmfdec.h"
#include "be_port.h"
#include "be_os.h"

class BeAvComponent;
class BePortBase;
class BePayload;
class BeComponentInfo;
struct BeIsobmfdecTrackInfo;
struct BeIsobmfdecTrackChoice;

/* The interface kind the MP4 engine answers GetInterface with, besides the engines' one. */
#define BE_MP4_ENGINE_KIND		80020000

/* The ring buffer's default settings. */
#define BE_MP4_ENGINE_RINGBUF_CHUNK	4096
#define BE_MP4_ENGINE_RINGBUF_SIZE	0x400000
#define BE_MP4_ENGINE_RINGBUF_CENTER	33

/* The decoders' default reference frames and the macroblocks of their decoded picture buffer. */
#define BE_MP4_ENGINE_REF_FRAMES	3
#define BE_MP4_ENGINE_DPB_MACROBLOCKS	18000
#define BE_MP4_ENGINE_REF_FRAMES_MAX	16
/* The reference frames for a movie whose size is not known. */
#define BE_MP4_ENGINE_REF_FRAMES_UNSIZED	6

/* The AU buffers' "aubuf": the buffer kind, "mp4mdat" as a big-endian string. */
#define BE_MP4_ENGINE_AUBUF_TAG		0x6D70346D64617400ULL

/* The MP3 decoder's "mp3-version". */
#define BE_MP4_ENGINE_MP3_VERSION	3

/* The stream kind of the caption track. */
#define BE_MP4_ENGINE_CAPTION_KIND	30000

/* How a track listener marks a track: offered, and chosen. */
typedef struct BeTrackSelection {
	bool offered;
	bool chosen;
} BeTrackSelection;

/*
 * The host's listener of an MP4 engine (BeMp4EngineParam::listener): what the demultiplexer
 * found and the tracks to play.
 */
class BeMovieListener {
public:
	virtual ~BeMovieListener() {}
	virtual void OnHeaderParsed(BePlayerEngine *engine, bool parsed, SceUInt64 durationUs, BeIsobmfdecDataMap *map) = 0;
	/* Marks the tracks to play in selections; false leaves the choice to the engine. */
	virtual bool SelectTracks(BePlayerEngine *engine, int count, BeIsobmfdecTrackInfo *tracks,
		BeTrackSelection *selections) = 0;
	virtual void OnNoMovieBox(BePlayerEngine *engine, SceUInt64 fileSize) {}
	virtual void OnNoMemory(BePlayerEngine *engine, SceSize needed, SceSize available) {}
	virtual void OnDecodeError(BePlayerEngine *engine, int streamKind, int error) {}
	virtual void OnFileIoError(BePlayerEngine *engine, const char *url, int size) {}
	/* Whether size bytes from offset are in the host's buffer. */
	virtual bool IsBuffered(BePlayerEngine *engine, SceUInt64 offset, SceUInt32 size) { return true; }
	/* The reference frames the video decoder is to keep, or -1 to work them out. */
	virtual int GetRefFrames() { return BE_MP4_ENGINE_REF_FRAMES; }
};

class BeMp4EngineParam : public BePlayerEngineParam {
public:
	BeMp4EngineParam()
	{
		type = BE_PLAYER_ENGINE_TYPE_MP4;
		autoRewind = true;
		listener = 0;
		pageSize = 0;
	}

	SceUChar8 autoRewind;		/* a flag: the demultiplexer's "isobmfdec-auto-rewind" */
	BeMovieListener *listener;
	int pageSize;			/* the demultiplexer's "isobmf-pagesize" */
};

/* A track of the movie as the engine keeps it to switch audio tracks. */
typedef struct BeMp4EngineTrack {
	int id;
	int streamKind;
	char language[4];
} BeMp4EngineTrack;

/* A track the MP4 demultiplexer reports (BE_EVENT_MP4DEC_INFO_PARSED). */
typedef struct BeMp4decTrackInfo {
	int16_t id;
	int streamKind;
	bool chosen;
	SceUInt32 width;
	SceUInt32 height;
	int reserved;
	int avcLevel;
	char unused[52];
	char language[4];
} BeMp4decTrackInfo;

/* The data of BE_EVENT_MP4DEC_INFO_PARSED: the tracks, which the listener marks as chosen. */
class BeMp4decInfoData {
public:
	virtual ~BeMp4decInfoData() {}

	int reserved;
	SceUInt64 reservedTime;
	BeArray<BeMp4decTrackInfo *> tracks;
};

class BeMp4decInfoEvent : public BeEvent {
public:
	BeMp4decInfoData m_data;
};

/*
 * The MP4 demultiplexer the engine builds instead of the ISOBMF one when m_isobmf is clear: a
 * component of the host's this library does not have. The engine sets its file size, where the
 * ISOBMF demultiplexer keeps it, and reads its duration, kept in units of 100 microseconds; the
 * rest of the object is the host's.
 */
class BeMp4dec : public BeAvComponent {
public:
	char m_opaque[128];
	SceUInt64 m_fileSize;
	char m_reserved[8];
	SceUInt64 m_duration;
};

class BeMp4Engine : public BePlayerEngine, public BeEventListener, public BeParamProvider {
public:
	BeMp4Engine();
	virtual ~BeMp4Engine();

	static int GetVersion()
	{
		return BE_PLAYER_ENGINE_TYPE_MP4;
	}

	static bool IsKindOf(int kind)
	{
		bool result = false;

		if (kind == BE_MP4_ENGINE_KIND || kind == BE_PLAYER_ENGINE_KIND ||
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
		iface->kind = BE_MP4_ENGINE_KIND;
		iface->isKindOf = IsKindOf;
		return true;
	}

	virtual int GetType()
	{
		return BE_PLAYER_ENGINE_TYPE_MP4;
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

	virtual int GetWidth();
	virtual int GetHeight();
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

	/* The text of the caption due first and its time; false without captions. */
	virtual bool GetCaptionText(char *text, int size, SceUInt64 *pts);
	virtual bool OnEvent(BeObject *sender, BeEvent *event);
	virtual bool GetParam(const char *name, BeAvComponent *component, BeEvent *event,
		BePropertyValue *value);

	/* Switches to the audio track id; the caption track goes with SetTracks. */
	bool SetAudioTrack(int id);
	bool PreviousAudioTrack();
	bool NextAudioTrack();
	/* Switches to the audio track and the caption track (0: none). */
	bool SetTracks(int audioId, int captionId);
	const BeMp4EngineTrack *GetTracks() const { return m_tracks; }
	int GetTrackCount() const { return m_trackCount; }
	int GetSelectedAudioTrack() const { return m_audioTrack; }
	int GetCaptionTrackId() const { return m_captionEnabled ? m_captionTrack : -1; }
	int GetCaptionDelay() const { return m_captionDelayMs; }
	void SetCaptionDelay(int delayMs) { m_captionDelayMs = delayMs; }

	/* The components' info: GetInfo of the ring buffer, the demultiplexer and the rest. */
	bool GetRingbufInfo(BeComponentInfo *info);
	/* The ring buffer put in front of the source on the next open; a temporary URL is copied. */
	void SetRingbuf(bool use, int chunkSize, int size, int center, int flushWait, const char *tempUrl)
	{
		m_useRingbuf = use;
		m_ringbufChunkSize = chunkSize;
		m_ringbufSize = size;
		m_ringbufCenter = center;
		m_ringbufFlushWait = flushWait;
		if (m_ringbufTempUrl != 0) {
			beFree(m_ringbufTempUrl);
			m_ringbufTempUrl = 0;
		}
		if (tempUrl != 0 && g_beClibStrlen(tempUrl) != 0) {
			m_ringbufTempUrl = (char *)beMalloc(g_beClibStrlen(tempUrl) + 1);
			g_beClibMemset(m_ringbufTempUrl, 0, g_beClibStrlen(tempUrl) + 1);
			g_beClibMemcpy(m_ringbufTempUrl, tempUrl, g_beClibStrlen(tempUrl));
		}
	}
	bool GetDemuxInfo(BeComponentInfo *info);
	BeAvComponent *GetDemux()
	{
		return m_demux;
	}
	bool GetAubufInfo(int index, BeComponentInfo *info);
	bool GetVframebufInfo(BeComponentInfo *info);
	bool GetAframebufInfo(BeComponentInfo *info);
	/* The bytes a video frame buffer takes. */
	int GetFrameBufferSize();
	int GetDpbMacroblocks();

	static void DeleteComponent(BeAvComponent *component)
	{
		if (component != 0)
			delete component;
	}

	static void ReleaseCaption(BePayload *payload)
	{
		if (payload != 0)
			delete payload;
	}

private:
	/* Drops the components and the captions and makes the engine a closed one. */
	int Reset();
	/* Moves the payloads of the caption port into m_captions in time order. */
	bool QueueCaptions();
	/* Builds the part of the graph the port of event asks for. */
	bool ConnectPort(BeAvComponent *sender, BePortEvent *event);
	void ChooseMp4decTrack(BeMp4decTrackInfo *track);
	void ChooseIsobmfdecTrack(BeIsobmfdecTrackChoice *choice);
	void KeepTracks(BeIsobmfdecTrackData *data);
	bool KeepTrack(int index, BeIsobmfdecTrackChoice *choice);
	void SelectMp4decTracks(BeMp4decInfoData *info);
	void SelectIsobmfdecTracks(BeIsobmfdecTrackData *data);
	/* Rebuilds the graph after the demultiplexer for the chosen tracks. */
	bool RestartTracks() __attribute__((always_inline));
	void DropComponent(BeAvComponent **slot);
	bool MakeComponent(BeAvComponent **slot, BeComponentFactory *factory, BeFactoryCreator create,
		BeAvComponent *sender, BePortEvent *event, int streamKind);
	bool PlugComponent(BeAvComponent **slot, BeComponentFactory *factory,
		BeFactoryPortCreator createPort, BeAvComponent *sender, BePortEvent *event);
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

	BeMp4EngineTrack *m_tracks;
	int m_trackCount;
	BeStream *m_stream;		/* the input stream source's */
	int m_videoTrackId;
	int m_audioTrackId;
	int m_videoTrack;		/* the chosen tracks, -1 for none */
	int m_audioTrack;
	int m_captionTrack;
	bool m_tracksChosen;
	int m_state;			/* BE_PLAYER_ENGINE_STATE_* */
	int m_width;
	int m_height;
	bool m_opened;
	bool m_audioEnabled;
	bool m_captionEnabled;
	SceUChar8 m_closeStream;	/* a flag */
	bool m_muted;
	BeMp4EngineParam m_params;
	int m_stateMutex;
	int m_mutex;
	bool m_discarded;		/* the source took BE_COMMAND_DISCARD */
	SceUInt64 m_videoTime;		/* the video clock, microseconds */
	SceUInt64 m_audioPts;
	bool m_noVideo;
	int m_refFrames;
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
	BePortBase *m_captionPort;
	BePayload *m_videoFrame;
	BePayload *m_audioFrame;
	BeArray<BeAvComponent *> m_components;
	bool m_useRingbuf;
	int m_ringbufChunkSize;
	int m_ringbufSize;
	int m_ringbufCenter;
	int m_ringbufFlushWait;
	char *m_ringbufTempUrl;
	bool m_isobmf;			/* the ISOBMF demultiplexer rather than the MP4 one */
	BeArray<BePayload *> m_captions;
	int m_captionDelayMs;
	SceUChar8 m_sbr;		/* a flag */
	int m_channels;
	int m_sampleRate;
	int m_avcLevel;
	bool m_seeking;
	bool m_firstFrameShown;
	BePlayerVideoInfo m_lastVideo;
	const char *m_url;
	BeStream *m_openedStream;
};

#endif
