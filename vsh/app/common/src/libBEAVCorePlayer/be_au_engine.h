/*
 * The access-unit engine (BE_PLAYER_ENGINE_TYPE_AU): plays an opened stream, or the stream of a
 * URL, that hands out its access units already split. An input stream source feeds the AU
 * manager, and the host adds the elementary streams to play (AddStream); the AU manager reports
 * an output port for each, and the engine builds the AU buffer, decoder and frame buffer of the
 * stream and the A/V synchroniser behind them. It is the components' event listener and
 * parameter provider.
 *
 * Sony's binary names none of these: the class, member, method and constant names are ours.
 */
#ifndef BE_AU_ENGINE_H
#define BE_AU_ENGINE_H

#include <scetypes.h>
#include "be_player_engine.h"
#include "be_event.h"
#include "be_component_factory.h"
#include "be_property.h"
#include "be_stream.h"
#include "be_port.h"
#include "be_auman.h"
#include "be_au_desc.h"
#include "be_os.h"

class BeAvComponent;
class BePortBase;
class BePayload;
class BeComponentInfo;

/* The interface kind the AU engine answers GetInterface with, besides the engines' one. */
#define BE_AU_ENGINE_KIND		80030000
#define BE_AU_ENGINE_VERSION		3

/* The decoders' default reference frames and the macroblocks of their decoded picture buffer. */
#define BE_AU_ENGINE_REF_FRAMES		3
#define BE_AU_ENGINE_DPB_MACROBLOCKS	18000
#define BE_AU_ENGINE_REF_FRAMES_MAX	16
#define BE_AU_ENGINE_REF_FRAMES_UNSIZED	6

#define BE_AU_ENGINE_MP3_VERSION	3

/* The AU manager's policy defaults: accumulate no AUs, a gap of 1, buffer 30. */
#define BE_AU_ENGINE_AU_ACCUMULATE		0
#define BE_AU_ENGINE_AU_ACCUMULATE_TIME_GAP	1
#define BE_AU_ENGINE_AU_BUFFERING		1
#define BE_AU_ENGINE_AU_BUFFERING_VALUE		30

/* The "avdataid" of the synchroniser ports the engine connects: video and audio frames. */
#define BE_AU_ENGINE_AVDATAID_VFRAME	0x766672616D650000ULL
#define BE_AU_ENGINE_AVDATAID_AFRAME	0x616672616D650000ULL

/* The host's listener of an AU engine (BeAuEngineParam::listener). */
class BeAuEngineListener {
public:
	virtual ~BeAuEngineListener() {}
	/* The reference frames the video decoder is to keep, or -1 to work them out. */
	virtual int GetRefFrames() = 0;
};

class BeAuEngineParam : public BePlayerEngineParam {
public:
	BeAuEngineParam()
	{
		type = BE_PLAYER_ENGINE_TYPE_AU;
		reserved = true;
		auAccumulate = BE_AU_ENGINE_AU_ACCUMULATE;
		auAccumulateTimeGap = BE_AU_ENGINE_AU_ACCUMULATE_TIME_GAP;
		listener = 0;
		auBuffering = BE_AU_ENGINE_AU_BUFFERING;
		auBufferingValue = BE_AU_ENGINE_AU_BUFFERING_VALUE;
	}

	SceUChar8 reserved;		/* a flag no code of the library reads */
	int auAccumulate;		/* the AU manager's "auman-policy-au-accumulate" */
	int auAccumulateTimeGap;	/* "auman-policy-au-accumulate-time-gap" */
	int auBuffering;		/* "auman-policy-au-buffering" */
	int auBufferingValue;		/* "auman-policy-au-buffering-val" */
	BeAuEngineListener *listener;
};

/* A stream the host added: the AU manager's stream and the components the engine built for it. */
typedef struct BeAuEngineTrack {
	int id;
	int kind;
	SceUInt64 pluginTag;
	bool enabled;
	BeAvComponent *aubuf;
	BeAvComponent *decoder;
	BeAvComponent *framebuf;
	BePortBase *port;		/* the synchroniser's output port of the stream */
	BePayload *frame;		/* the last frame taken from it */
} BeAuEngineTrack;

class BeAuEngine : public BePlayerEngine, public BeEventListener, public BeParamProvider {
public:
	BeAuEngine();
	virtual ~BeAuEngine();

	static int GetVersion()
	{
		return BE_AU_ENGINE_VERSION;
	}

	static bool IsKindOf(int kind)
	{
		bool result = false;

		if (kind == BE_AU_ENGINE_KIND || kind == BE_PLAYER_ENGINE_KIND ||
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
		iface->kind = BE_AU_ENGINE_KIND;
		iface->isKindOf = IsKindOf;
		return true;
	}

	virtual int GetType()
	{
		return BE_PLAYER_ENGINE_TYPE_AU;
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
		if (m_videoTrack != 0)
			return m_videoTrack->kind;
		return -1;
	}

	virtual int GetAudioTrackId()
	{
		if (m_audioTrack != 0)
			return m_audioTrack->kind;
		return -1;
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

	virtual bool OnEvent(BeObject *sender, BeEvent *event);
	virtual bool GetParam(const char *name, BeAvComponent *component, BeEvent *event,
		BePropertyValue *value);

	/* Adds a stream of the source to the AU manager; with select, plays it as the video or audio. */
	bool AddStream(const BeAuManStreamSpec *spec, bool select);
	bool RemoveStream(int id);
	int GetStreamCount();
	/* Fills specs with up to capacity streams; the number filled, or -1. */
	int GetStreams(BeAuManStreamSpec *specs, int capacity);
	bool SetPluginParam(int id, const BeAuManPluginParam *param);
	/* Audio track switching; the engine cannot switch streams, and these always fail. */
	bool SetAudioTrack(int id);
	bool PreviousAudioTrack();
	bool NextAudioTrack();

	/* The components' info: GetInfo of the audio (0) or video (1) AU buffer and the rest. */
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

	static void FreeTrack(BeAuEngineTrack *track)
	{
		if (track != 0)
			beFree(track);
	}

private:
	/* Drops the components and the streams. */
	void Reset();
	/* Builds the part of the graph the port of event asks for. */
	bool ConnectPort(BeAvComponent *sender, BePortEvent *event);
	BeAuEngineTrack *FindTrack(int id);
	BeAuEngineTrack *FindTrackByAubuf(BeAvComponent *aubuf, int kind);
	void DropComponent(BeAvComponent **slot);
	bool MakeComponent(BeAvComponent **slot, BeComponentFactory *factory, BeFactoryCreator create,
		BeAvComponent *sender, BePortEvent *event, int streamKind);
	bool PlugComponent(BeAvComponent **slot, BeComponentFactory *factory,
		BeFactoryPortCreator createPort, BeAvComponent *sender, BePortEvent *event);
	bool PlugUnlisted(BeAvComponent **slot, BeComponentFactory *factory, BeFactoryCreator create,
		BeFactoryPortCreator createPort, BeAvComponent *sender, BePortEvent *event,
		int streamKind);
	bool PlugFramebuf(BeAuEngineTrack *track, BeComponentFactory *factory,
		BeFactoryCreator create, BeFactoryPortCreator createPort, BeAvComponent *sender,
		BePortEvent *event);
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

	/* Clears the audio clock's times. */
	void ClearAudioTimes()
	{
		m_audioTimes.pts = (SceUInt64)-1;
		m_audioTimes.dts = (SceUInt64)-1;
		m_audioTimes.invalidTime = (SceUInt64)-1;
	}

	BeStream *m_stream;		/* the input stream source's */
	BeAuEngineTrack *m_videoTrack;	/* the streams played, or 0 */
	BeAuEngineTrack *m_audioTrack;
	int m_state;			/* BE_PLAYER_ENGINE_STATE_* */
	int m_width;
	int m_height;
	int m_refFrames;
	bool m_opened;
	bool m_started;
	bool m_audioEnabled;
	SceUChar8 m_closeStream;	/* a flag */
	bool m_muted;
	bool m_discarded;		/* the source took BE_COMMAND_DISCARD */
	bool m_noVideo;
	SceUChar8 m_sbr;		/* a flag */
	BeAuEngineParam m_params;
	int m_stateMutex;
	int m_mutex;
	SceUInt64 m_videoTime;		/* the video clock, microseconds */
	BeAuTimes m_audioTimes;		/* the last audio AU's */
	BeAvComponent *m_source;
	BeAvComponent *m_auman;
	BeAvComponent *m_avsync;
	BePortBase *m_sourcePort;
	BeArray<BeAvComponent *> m_components;
	BeArray<BeAuEngineTrack *> m_tracks;
	bool m_seeking;
	bool m_firstFrameShown;
	BePlayerVideoInfo m_lastVideo;
	const char *m_url;
	BeStream *m_openedStream;
};

#endif
