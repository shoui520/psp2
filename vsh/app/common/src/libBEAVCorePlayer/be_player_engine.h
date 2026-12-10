/*
 * BECore's player engines: the playback back ends the player drives through one interface (the
 * transport stream engine, the MP4 engines), and the open parameters it hands an engine. The
 * player picks the engine by URL, opens it with a parameter object of the engine's own class and
 * then forwards its calls to it.
 *
 * Sony's binary names none of these: the class, member, method and constant names are ours.
 */
#ifndef BE_PLAYER_ENGINE_H
#define BE_PLAYER_ENGINE_H

#include <scetypes.h>
#include "be_object.h"

/* The interface kind an engine answers GetInterface with. */
#define BE_PLAYER_ENGINE_KIND		80000000

/* GetType: which engine an object is (BePlayerEngineParam::type carries the same values). */
#define BE_PLAYER_ENGINE_TYPE_NONE	0
#define BE_PLAYER_ENGINE_TYPE_TS	2	/* the transport stream engine */
#define BE_PLAYER_ENGINE_TYPE_MP4	3	/* the MP4 engine of HTTP and progressive-download URLs */
#define BE_PLAYER_ENGINE_TYPE_MP4_STREAM 4	/* the MP4 engine of an opened BeStream */

/* GetState: the low four bits are the play state, the rest flags. */
#define BE_PLAYER_ENGINE_STATE_MASK	0x0F
#define BE_PLAYER_ENGINE_STATE_PLAYING	0x01
#define BE_PLAYER_ENGINE_STATE_PAUSED	0x02
#define BE_PLAYER_ENGINE_STATE_STOPPED	0x04
#define BE_PLAYER_ENGINE_STATE_SUSPENDED 0x40

/* The play speed in percent GetPlaySpeed returns for normal playback. */
#define BE_PLAYER_ENGINE_SPEED_NORMAL	100

class BeStream;
struct BeStreamOption;
struct BePlayerVideoInfo;
struct BePlayerAudioInfo;
struct BePlayerCaptionInfo;
struct BePlayerTrackInfo;

/*
 * The settings an engine is opened with. Each engine takes a parameter object of its own class
 * derived from this one; type tells the engine which (BE_PLAYER_ENGINE_TYPE_*), and an engine
 * ignores a parameter object of another type.
 */
class BePlayerEngineParam {
public:
	virtual ~BePlayerEngineParam() {}

	bool videoEnabled;		/* +4, the player's default 1 */
	bool audioOnly;			/* +5 */
	bool audioEnabled;		/* +6, the player's default 1 */
	SceUInt16 maxWidth;		/* the video frame buffers' size */
	SceUInt16 maxHeight;
	SceUInt8 frameBufferCount;
	SceUInt8 frameBufferAlignment;	/* the player's default 48 */
	bool syncEnabled;		/* +14, the player's default 1 */
	bool decodeEnabled;		/* +15, the player's default 1 */
	void *frameBufferMemory;	/* the host's frame buffers, or 0 */
	void **frameBuffers;		/* frameBufferCount buffers, or 0 */
	const BeStreamOption *streamOption;
	int streamOptionSize;
	int streamFlags;
	SceUInt16 videoProgram;		/* program and elementary ids, 0xFFFF for the first one */
	SceUInt16 videoStream;
	SceUInt16 audioStream;
	int videoTrack;			/* track ids, -1 for the first one */
	int audioTrack;
	int startFlags;
	SceInt64 startTime;		/* microseconds */
	SceInt64 endTime;
	SceInt64 bufferTime;
	int type;			/* BE_PLAYER_ENGINE_TYPE_* */
};

/*
 * The interface of an engine. Every engine is a BeObject of kind BE_PLAYER_ENGINE_KIND; the
 * methods with bodies are the defaults of the engines that do not override them.
 */
class BePlayerEngine : public BeObject {
public:
	virtual ~BePlayerEngine() {}

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PLAYER_ENGINE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PLAYER_ENGINE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/* BE_PLAYER_ENGINE_TYPE_* */
	virtual int GetType()
	{
		return BE_PLAYER_ENGINE_TYPE_NONE;
	}

	virtual bool Open(const char *url, const BePlayerEngineParam *param) = 0;
	/* Opens an already opened stream; with closeStream, Close closes the stream too. */
	virtual bool Open(BeStream *stream, bool closeStream, const BePlayerEngineParam *param) = 0;
	virtual bool Start() = 0;
	virtual bool Close() = 0;
	virtual bool Pause() = 0;
	virtual bool Resume() = 0;
	virtual bool Stop() = 0;

	/* Mutes or unmutes the audio of a track (only track 0 exists). */
	virtual bool SetMute(int track, bool mute)
	{
		return false;
	}

	/* Plays at speed percent from position (milliseconds, -1 for the current one). */
	virtual bool SetPlaySpeed(int speed, int position)
	{
		return false;
	}

	virtual int GetPlaySpeed()
	{
		return BE_PLAYER_ENGINE_SPEED_NORMAL;
	}

	/* Seeks at the current speed; the position in seconds. */
	virtual bool SeekSeconds(int seconds)
	{
		return false;
	}

	/* Seeks at the current speed and stops there; the position in milliseconds. */
	virtual bool SeekStopped(int position)
	{
		return false;
	}

	/* Whether the opened source can be played. */
	virtual bool IsPlayable()
	{
		return true;
	}

	virtual int GetState() = 0;
	virtual bool GetVideoInfo(BePlayerVideoInfo *info) = 0;
	virtual bool GetCaptionInfo(BePlayerCaptionInfo *info) = 0;
	virtual bool GetAudioInfo(BePlayerAudioInfo *info) = 0;

	/* Sets or clears BE_PLAYER_ENGINE_STATE_SUSPENDED. */
	virtual bool SetSuspended(bool suspended)
	{
		return false;
	}

	/* The video and audio tracks' descriptions and start times. */
	virtual bool GetVideoTrack(BePlayerTrackInfo *info, SceInt64 *startTime)
	{
		return false;
	}

	virtual bool GetAudioTrack(BePlayerTrackInfo *info, SceInt64 *startTime)
	{
		return false;
	}

	/* The opened stream's event source (its second base), or 0. */
	virtual BeObject *GetStreamEventSource() = 0;
	virtual int GetWidth() = 0;
	virtual int GetHeight() = 0;
	/* The play position and the duration in microseconds. */
	virtual SceInt64 GetPosition() = 0;

	virtual SceInt64 GetDuration()
	{
		return 0;
	}

	virtual int GetVideoTrackId()
	{
		return -1;
	}

	virtual int GetAudioTrackId()
	{
		return -1;
	}

	virtual BeStream *GetStream()
	{
		return 0;
	}

	/* The engine's component of a BeKind, with name when name is not 0; 0 if there is none. */
	virtual BeObject *FindComponent(int kind, int index, const char *name)
	{
		return 0;
	}

	virtual bool HasComponent(BeObject *component)
	{
		return false;
	}
};

#endif
