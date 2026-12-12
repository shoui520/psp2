/* Player state used by the command interface. Names inferred from callers and vtables. */
#ifndef BE_CORE_PLAYER_H
#define BE_CORE_PLAYER_H

#include "be_player_engine.h"
#include "be_event.h"
#include "be_component_info.h"
#include "be_ts_engine.h"
#include "be_mp4_engine.h"
#include "be_au_engine.h"
#include "be_pgdn_mp4_stream.h"

class BeComponentInfo;
class BePassThroughInfo;
class BeTsEngine;
class BeStreamInfo;
class LsEventListener;
/* The host's check of an AVC track's profile_idc << 16 | level_idc before the player offers it. */
class BeAvcProfileListener {
public:
	virtual ~BeAvcProfileListener() {}
	virtual bool IsPlayable(int profileLevel) = 0;
};

struct BeLsOption;

struct BePlayerCache {
	const char *path;
	SceInt64 size;
	int flags;
	int chunkSize;
	int priority;
	bool success;
};

struct BePlayerPath {
	const char *path;
	bool success;
};

struct BePlayerFrameBuffers {
	int width;
	int height;
	int count;
	union {
		void *memory;
		void **buffers;
	};
	bool success;
};

struct BePlayerVariant {
	int mode;
	int argument;
	SceUInt32 minimum;
	SceUInt32 maximum;
	bool success;
};

struct BePlayerDecoderMemory {
	SceInt64 offset;
	SceUInt64 size;
	bool success;
};

struct BePlayerVideoFrame {
	BePayload *payload;
	void *data;
	SceUInt16 pitch;
	SceUInt16 width;
	SceUInt16 height;
	SceUInt8 available;
	SceUInt8 hasPts;
	SceUInt64 pts;
	SceUInt16 displayWidth;
	SceUInt16 displayHeight;
	SceUInt16 sarWidth;
	SceUInt16 sarHeight;
	SceUInt16 aspectWidth;
	SceUInt16 aspectHeight;
	SceUInt8 interlaced;
	SceUInt32 cropLeft;
	SceUInt32 cropRight;
	SceUInt32 cropTop;
	SceUInt32 cropBottom;
};

struct BePlayerAudioFrame {
	BePayload *payload;
	void *data;
	SceUInt32 size;
	bool hasFormat;
	SceUInt32 sampleRate;
	SceUInt32 channels;
	SceUInt32 samplesPerChannel;
};

template <class Frame>
struct BePlayerFrameRequest {
	Frame *volatile frame;
	bool success;
};

struct BePlayerVideoSignal {
	BePayload *payload;
	struct {
		SceUInt8 colourPrimaries;
		SceUInt8 transferCharacteristics;
		SceUInt8 matrixCoefficients;
		SceUInt8 fullRange;
		SceUInt8 picStruct[2];
		SceUInt8 ctType;
	} signal;
	bool valid;
};


/* The alternate playback path has a separate event-listener vtable. */
class BeAvsyncReady;

/* The interface kind the stream player answers GetInterface with. */
#define BE_STREAM_PLAYER_KIND		110000

/* The stream player's interface: its kind; Sony's binary keeps the base's vtable and destructors. */
class BeStreamPlayerBase : public BeEventListener {
public:
	virtual ~BeStreamPlayerBase() {}

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_STREAM_PLAYER_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_PLAYER_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
};

class BeStreamPlayer : public BeStreamPlayerBase {
public:
	BeStreamPlayer();
	virtual ~BeStreamPlayer();

	virtual bool OnEvent(BeObject *sender, BeEvent *event);
	virtual bool Open(const char *url, const BePlayerEngineParam *param);
	virtual bool Open(BeStream *stream, bool closeStream);
	virtual bool Start();
	virtual bool Close();
	virtual bool Pause();
	virtual bool Resume();
	virtual bool Stop();
	virtual bool SetMute(int track, bool mute);
	virtual bool IsPlayable()
	{
		return true;
	}
	virtual int GetState()
	{
		return m_state;
	}
	virtual BePayload *GetAudioInfo();
	virtual const char *GetUrl()
	{
		return m_stream != 0 ? m_stream->GetUrl() : 0;
	}
	virtual SceInt64 GetPosition()
	{
		return m_position;
	}
	virtual SceInt64 GetDuration();
	virtual BeStream *GetStream()
	{
		return m_stream;
	}
	/* The output port of a stream source and the input port of a video frame buffer. */
	BePortBase *CreateStreamOutputPort(BeAvComponent *component);
	BePortBase *CreateVframebufPort(BeAvComponent *vframebuf);
	bool GetDemuxInfo(BeComponentInfo *info);
	bool GetAubufInfo(BeComponentInfo *info);
	bool GetAframebufInfo(BeComponentInfo *info);

	static void DeleteComponent(BeAvComponent *component)
	{
		if (component != 0)
			delete component;
	}
	/* The audio kind of the next stream opened (BE_STREAM_KIND_AAC or BE_STREAM_KIND_MP3). */
	void SetStreamKind(int kind)
	{
		m_streamKind = kind;
	}

private:
	/* Connects the port a component offers to the component its kind asks for. */
	bool ConnectPort(BeAvComponent *sender, BePortEventData *data);
	/* Closes a component of the graph and deletes it from the component list. */
	void DropComponent(BeAvComponent **slot)
	{
		if (*slot != 0) {
			(*slot)->Close();
			m_components.Remove(*slot, true);
			*slot = 0;
		}
	}
	bool CloseComponents();
	BePortBase *CreateSourcePort(BeAvComponent *source);
	BePortBase *CreateDemuxPort(BeAvComponent *demux);
	BePortBase *CreateAvsyncOutputPort(BeAvComponent *component, BeAvsyncReady *ready);
	BePortBase *CreateAvsyncPort(BeAvComponent *avsync, SceUInt64 dataId);
	BePortBase *CreateAframebufPort(BeAvComponent *aframebuf);
	BePortBase *CreateDecoderPort(BeAvComponent *decoder);
	BePortBase *CreateAubufPort(BeAvComponent *aubuf);
	BeAvComponent *CreateAvsync(BeEventListener *owner);
	BeAvComponent *CreateAframebuf(SceUInt32 count, SceUInt32 holdCount, BeEventListener *owner);
	BeAvComponent *CreateAubuf(int kind, SceUInt64 id, BeEventListener *owner);
	BeAvComponent *CreateMp3Dec(SceUInt32 version, BeEventListener *owner);
	BeAvComponent *CreateAacDec(SceUInt32 adts, BeEventListener *owner);
	BeAvComponent *CreateDemux(BeEventListener *owner);
	BeAvComponent *CreateSource(const char *url, SceUInt32 permission, BeEventListener *owner,
				    void *option, SceSize size);
	BeAvComponent *CreateSource(BeStream *stream, bool closeStream, BeEventListener *owner,
				    void *option, SceSize size);
	bool ConnectSource(bool closeStream);
	enum { AUDIO_STREAM_ID = 123 };

	BeStream *m_stream;
	SceUID m_stateMutex;
	SceUID m_mutex;
	int m_state;
	bool m_opened;
	bool m_closeStream;
	BePlayerEngineParam m_params;
	bool m_discarded;
	SceInt64 m_position;
	BeAvComponent *m_source;
	BeAvComponent *m_demux;
	BeAvComponent *m_aubuf;
	BeAvComponent *m_decoder;
	BeAvComponent *m_aframebuf;
	BeAvComponent *m_avsync;
	BePortBase *m_sourcePort;
	BePortBase *m_audioPort;
	BePayload *m_audioFrame;
	BeArray<BeAvComponent *> m_components;
	int m_streamKind;
};

struct BePlayerRingbufInfo {
	int size;
	int level;
	SceInt64 windowOffset;
	SceInt64 position;
	SceInt64 bitrate;
	SceInt64 averageBitrate;
};

struct BePlayerAuBufferInfo {
	int capacity, readOffset, sentOffset, dataSize, queued;
};

struct BePlayerFrameBufferInfo {
	int frameSize, frameCount, holdCount, freeCount, usedCount;
};

struct BePlayerComponentQuery {
	enum Kind { Ringbuf, Demux, AudioAu, VideoAu, AudioFrames, VideoFrames };
	Kind kind;
	void *result;
};

struct BePlayerBufferRange {
	SceUInt64 start;
	SceUInt64 end;
	bool valid;
};

struct BePlayerSeek {
	int position;
	bool success;
};

struct BePlayerStartMovie {
	const char *url;
	bool start;
	bool success;
};

struct BePlayerStartMovieWithType {
	int type;
	const char *url;
	bool start;
	bool success;
};

struct BePlayerOpenUrl {
	int type;
	const char *url;
	const BePlayerEngineParam *param;
	bool success;
};

struct BePlayerOpenStream {
	int type;
	BeStream *stream;
	bool closeStream;
	const BePlayerEngineParam *param;
	bool success;
};

struct BePlayerCaptionText {
	char *text;
	int size;
	SceUInt64 pts;
	bool success;
};

struct BePlayerAudioTrack {
	int id;
	int streamKind;
	char language[4];
	bool selected;
};

struct BePlayerAudioList {
	BePlayerAudioTrack *tracks;
	int count;
};

struct BePlayerCaptionTrack {
	int id;
	char language[4];
	bool selected;
};

struct BePlayerCaptionList {
	BePlayerCaptionTrack *tracks;
	int count;
};

struct BePlayerCaptionDelay {
	int delayMs;
	bool success;
};

struct BePlayerTracks {
	int audioId;
	int captionId;
	bool success;
};

struct BePlayerSpeed {
	int speed;
	int position;
	bool success;
};

struct BeDownloadSample {
	SceInt64 bytes;
	SceInt64 elapsed;
};

template <class Listener>
struct BeListenerRequest {
	Listener *listener;
	bool success;
};

class BeCorePlayer : public BeTsListener, public BeMovieListener, public BePgdnMp4Listener, public BeParamProvider {
public:
	BeCorePlayer();
	virtual ~BeCorePlayer();
	virtual void OnPatParsed(BePlayerEngine *engine, int count, int *programNumbers);
	virtual void OnProgramLost(BePlayerEngine *engine, int programNumber);
	virtual int GetRefFrames() { return m_refFrames; }
	virtual void OnCaptionData(SceUInt16 service, SceUInt16 size, const void *data);
	virtual void OnHeaderParsed(BePlayerEngine *engine, bool parsed, SceUInt64 durationUs, BeIsobmfdecDataMap *map);
	virtual bool SelectTracks(BePlayerEngine *engine, int count, BeIsobmfdecTrackInfo *tracks,
		BeTrackSelection *selections);
	virtual void OnNoMovieBox(BePlayerEngine *engine, SceUInt64 fileSize);
	virtual void OnNoMemory(BePlayerEngine *engine, SceSize needed, SceSize available);
	virtual void OnDecodeError(BePlayerEngine *engine, int streamKind, int error);
	virtual void OnFileIoError(BePlayerEngine *engine, const char *url, int size);
	virtual bool IsBuffered(BePlayerEngine *engine, SceUInt64 offset, SceUInt32 size);
	virtual void SetTotalSize(SceUInt64 size) { m_totalBytes = size; }
	virtual void SetDownloadedSize(SceUInt64 size);
	virtual bool OnReadBegin();
	virtual bool OnReadEnd(SceInt64 size);
	virtual bool IsBuffering() { return m_buffering; }
	virtual void OnOpen();
	virtual int GetBufferPercent();
	virtual bool GetParam(const char *name, BeAvComponent *component, BeEvent *event, BePropertyValue *value);

	static int SetEventListener(BeCorePlayer *player, BeListenerRequest<LsEventListener> *request);
	static int SetStreamListener(BeCorePlayer *player, BeListenerRequest<void> *request);
	static int SetProfileListener(BeCorePlayer *player, BeListenerRequest<BeAvcProfileListener> *request);

	bool Open(int type, const char *url, const BePlayerEngineParam *param);
	bool Open(int type, BeStream *stream, bool closeStream, const BePlayerEngineParam *param);
	bool StartMovie(const char *url, bool start);
	bool StartMovie(int type, const char *url, bool start);
	bool IsSupportedSamplingRate(SceUInt32 rate);
	bool NextAudioTrack();
	bool PreviousAudioTrack();
	bool GetCaptionText(char *text, int size, SceUInt64 *pts);
	int GetAudioTrackCount();
	int GetAudioTracks(BePlayerAudioTrack *out, int capacity);
	int GetCaptionTrackCount();
	int GetCaptionTracks(BePlayerCaptionTrack *out, int capacity);
	bool SetTracks(int audioId, int captionId);
	int GetCaptionDelay();
	bool SetCaptionDelay(int delayMs);
	int Reset();
	bool SetFrameMemory(int width, int height, int count, void *memory);
	bool SetFrameBuffers(int width, int height, int count, void *const *buffers);
	bool SetSourcePath(const char *path);
	bool SetCache(const char *path, SceInt64 size, int flags, int chunkSize, int priority);
	bool SetHttpConfig(const char *path);
	bool IsVideo(const char *url);
	bool SetVariant(int mode, int argument, SceUInt32 minimum, SceUInt32 maximum);
	void SetDecoderMemory(SceInt64 offset, SceUInt64 size);
	bool IsActive();
	bool IsPlaying();
	bool IsSizeUnknown();
	SceInt64 GetStreamSize();
	bool GetVideoInfo(BePlayerVideoInfo *info);
	int GetState();
	BePayload *GetAudioInfo();
	SceUInt32 GetPositionMs();
	SceUInt32 GetDurationMs();
	int GetPlaySpeed();
	bool SeekSeconds(int seconds);
	bool SetPlaySpeed(int speed, int position);
	bool SeekStopped(int position);
	bool IsPlayable();
	bool Start();
	bool Close();
	bool Stop();
	bool Resume();
	bool Pause();
	bool TogglePause();

	static int SetRefFrames(BeCorePlayer *player, const int *frames);
	static int QueryComponent(BeCorePlayer *player, BePlayerComponentQuery *query);
	BeRingbufInfo *GetRingbufInfo();
	BeComponentInfo *GetDemuxInfo();
	BeAubufInfo *GetAubufInfo(int index);
	BeAframebufInfo *GetAframebufInfo();
	BeVframebufInfo *GetVframebufInfo();
	static int QueryType(BeCorePlayer *player, int *type);
	static int QueryBufferEnd(BeCorePlayer *player, SceUInt64 *end);
	static int QueryBufferRange(BeCorePlayer *player, BePlayerBufferRange *range);

private:
	bool OpenMp4(const char *url, bool start);
	bool OpenAudio(const char *url, bool start);
	bool OpenDash(const char *url, bool start);
	bool OpenTs(const char *url, bool start, bool live, bool gls);
	void UpdatePlayableTime();
	static int PlayableTimeThreadEntry(SceSize argSize, void *argBlock);

	bool HasStreamPlayer() const
	{
		return m_streamPlayer && (m_type == BE_PLAYER_ENGINE_TYPE_MP4 ||
					  m_type == BE_PLAYER_ENGINE_TYPE_AU);
	}


	int m_maxWidth;
	int m_maxHeight;
	int m_frameBufferCount;
	int m_refFrames;
	void *m_frameMemory;
	void **m_frameBuffers;
	char m_sourcePath[128];
	char m_cachePath[128];
	SceInt64 m_cacheSize;
	int m_cacheFlags;
	int m_chunkSize;
	int m_priority;
	bool m_monitorBuffer;
	char m_httpConfig[128];
	int m_type;
	BePlayerEngine *m_engine;
	bool m_normalSpeedOnly;
	BeTsEngine *m_tsEngine;
	BePlayerEngine *m_fileEngine;
	BeStreamPlayer *m_streamPlayer;
	BeAuEngine *m_auEngine;
	BeIsobmfdecDataMap *m_dataMap;
	bool m_buffering;
	bool m_pauseRequested;
	int m_bufferSeconds;
	SceUInt64 m_totalBytes;
	SceUInt64 m_bufferedBytes;
	SceUInt64 m_bufferStart;
	SceUInt64 m_bufferEnd;
	bool m_bufferActive;
	SceUID m_bufferThread;
	bool m_bufferRunning;
	BeDownloadSample *m_bufferHistory;
	SceInt64 m_readStart;
	bool m_readStarted;
	int m_sampleCount;
	int m_averageRate;
	int m_lastRate;
	BeStreamInfo *m_streamInfo;
	BeRingbufInfo *m_ringbufInfo;
	BeTsdecInfo *m_tsInfo;
	BeIsobmfdecInfo *m_mp4Info;
	BePassThroughInfo *m_passThroughInfo;
	BeAubufInfo *m_aubufInfo[2];
	BeAframebufInfo *m_aframebufInfo;
	BeVframebufInfo *m_vframebufInfo;
	LsEventListener *m_eventListener;
	void *m_streamListener;
	BeAvcProfileListener *m_profileListener;
	BeLsOption *m_liveOption;
	SceInt64 m_decoderOffset;
	SceUInt64 m_decoderSize;
};

#endif
