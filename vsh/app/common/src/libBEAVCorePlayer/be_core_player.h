/* Player state used by the command interface. Names inferred from callers and vtables. */
#ifndef BE_CORE_PLAYER_H
#define BE_CORE_PLAYER_H

#include "be_player_engine.h"
#include "be_event.h"

class BeComponentInfo;
class BeTsEngine;
class BeStreamInfo;
class LsEventListener;
class BeAvcProfileListener;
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

struct BePlayerVideoInfo {
	int index;
	void *data;
	SceUInt64 pts;
	SceUInt8 interlaced;
	SceUInt8 pictureFlags;
	SceUInt16 pitch;
	SceUInt16 width;
	SceUInt16 height;
	SceUInt8 available;
	SceUInt8 hasPts;
	SceUInt16 fieldCount;
	SceUInt16 pictureType;
	char pictureTiming[6];
	SceUInt16 displayWidth;
	SceUInt16 displayHeight;
	SceUInt16 sarWidth;
	SceUInt16 sarHeight;
	SceUInt16 aspectWidth;
	SceUInt16 aspectHeight;
	char pictureMetadata[140];
	BePayload *payload;
	SceUInt8 pictureStatus;
	SceUInt8 fieldOrder;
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
class BeStreamPlayer : public BeEventListener {
public:
	virtual bool Open(const char *url, const BePlayerEngineParam *param) = 0;
	virtual bool Open(BeStream *stream, bool closeStream) = 0;
	virtual bool Start() = 0;
	virtual bool Close() = 0;
	virtual bool Pause() = 0;
	virtual bool Resume() = 0;
	virtual bool Stop() = 0;
	virtual bool SetMute(int track, bool mute) = 0;
	virtual bool IsPlayable() = 0;
	virtual int GetState() = 0;
	virtual BePayload *GetAudioInfo() = 0;
	virtual BeObject *GetStreamEventSource() = 0;
	virtual SceInt64 GetPosition() = 0;
	virtual SceInt64 GetDuration() = 0;
	virtual BeStream *GetStream() = 0;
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

struct BePlayerSpeed {
	int speed;
	int position;
	bool success;
};

class BeCorePlayer {
public:
	virtual ~BeCorePlayer();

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

	static int SetListenerId(BeCorePlayer *player, const int *id);
	static int QueryType(BeCorePlayer *player, int *type);
	static int QueryBufferEnd(BeCorePlayer *player, SceUInt64 *end);
	static int QueryBufferRange(BeCorePlayer *player, BePlayerBufferRange *range);

private:
	bool HasStreamPlayer() const
	{
		return m_streamPlayer && (m_type == BE_PLAYER_ENGINE_TYPE_MP4 ||
					  m_type == BE_PLAYER_ENGINE_TYPE_MP4_STREAM);
	}

	/* Secondary interfaces and configuration preceding the selected engine. */
	void *m_secondaryInterfaces[3];
	int m_maxWidth;
	int m_maxHeight;
	int m_frameBufferCount;
	int m_listenerId;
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
	BePlayerEngine *m_mp4Engine;
	BeStream *m_stream;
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
	void *m_bufferHistory;
	char m_bufferProgress[24];
	BeStreamInfo *m_streamInfo;
	BeComponentInfo *m_componentInfo[8];
	LsEventListener *m_eventListener;
	void *m_streamListener;
	BeAvcProfileListener *m_profileListener;
	BeLsOption *m_liveOption;
	SceInt64 m_decoderOffset;
	SceUInt64 m_decoderSize;
};

#endif
