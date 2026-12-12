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
#include "be_event.h"
#include "be_os.h"

/* The interface kind an engine answers GetInterface with. */
#define BE_PLAYER_ENGINE_KIND		80000000

/* GetType: which engine an object is (BePlayerEngineParam::type carries the same values). */
#define BE_PLAYER_ENGINE_TYPE_NONE	0
#define BE_PLAYER_ENGINE_TYPE_TS	2	/* the transport stream engine */
#define BE_PLAYER_ENGINE_TYPE_MP4	3	/* the MP4 engine of HTTP and progressive-download URLs */
#define BE_PLAYER_ENGINE_TYPE_AU	4	/* the access-unit engine */

/* GetState: the low four bits are the play state, the rest flags. */
#define BE_PLAYER_ENGINE_STATE_MASK	0x0F
#define BE_PLAYER_ENGINE_STATE_PLAYING	0x04
#define BE_PLAYER_ENGINE_STATE_PAUSED	0x02
#define BE_PLAYER_ENGINE_STATE_STOPPED	0x01
/* the last frame came out: set with STOPPED, kept by Stop */
#define BE_PLAYER_ENGINE_STATE_ENDED	0x20
#define BE_PLAYER_ENGINE_STATE_SUSPENDED 0x40

/* The play speed in percent GetPlaySpeed returns for normal playback. */
#define BE_PLAYER_ENGINE_SPEED_NORMAL	100

class BeStream;
struct BeStreamOption;
class BePayload;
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

struct BePlayerCaptionInfo;

class BePlayerEngine;
class BeEvent;
class BeParamProvider;
class BePropertySet;

/*
 * The owner an engine reports to: its play state whenever it changes, and the events of
 * beAvpNotifyCompInitFail and beAvpNotifyPlugMportFail. Slots 3 and 4 are never called in this
 * library; their signatures are unknown and only their places are kept.
 */
class BePlayerEngineObserver {
public:
	virtual ~BePlayerEngineObserver() {}
	virtual void OnStateChanged(BePlayerEngine *engine, int state) = 0;
	virtual void ReservedSlot3() = 0;
	virtual void ReservedSlot4() = 0;
	virtual void OnEvent(BePlayerEngine *engine, BeEvent *event) = 0;
};

/*
 * The settings an engine is opened with. Each engine takes a parameter object of its own class
 * derived from this one; type tells the engine which (BE_PLAYER_ENGINE_TYPE_*), and an engine
 * ignores a parameter object of another type.
 */
class BePlayerEngineParam {
public:
	BePlayerEngineParam()
	{
		audioEnabled = true;
		captionEnabled = false;
		audioOutput = false;
		aframebufCount = 48;
		vframebufHoldCount = 1;
		aframebufHoldCount = 1;
		frameBufferMemory = 0;
		frameBuffers = 0;
		streamOption = 0;
		streamOptionSize = 0;
		observer = 0;
		maxDecodeWidth = -1;
		maxDecodeHeight = -1;
		maxFrameRate = -1;
		avcProfileLevel = -1;
		m2vProfileLevel = -1;
		paramProvider = 0;
		decoderMemoryOffset = 0;
		decoderMemorySize = 0;
		bufferTime = 0;
		type = 0;
	}

	virtual ~BePlayerEngineParam() {}

	bool audioEnabled;		/* +4: play the audio track */
	bool captionEnabled;		/* +5: decode the caption track */
	bool audioOutput;		/* +6: the host plays audio; without it audio cannot start */
	SceUInt16 maxWidth;		/* the video frame buffers' size */
	SceUInt16 maxHeight;
	SceInt8 vframebufCount;
	SceInt8 aframebufCount;	/* the player's default 48 */
	SceInt8 vframebufHoldCount;	/* the player's default 1 */
	SceInt8 aframebufHoldCount;	/* the player's default 1 */
	void *frameBufferMemory;	/* the host's frame buffers in one block, or 0 */
	void **frameBuffers;		/* vframebufCount buffers, or 0 */
	const BeStreamOption *streamOption;
	int streamOptionSize;
	BePlayerEngineObserver *observer;
	SceInt16 maxDecodeWidth;	/* the decoders' limits, -1 when the host sets none */
	SceInt16 maxDecodeHeight;
	SceInt16 maxFrameRate;		/* frames a second */
	int avcProfileLevel;		/* profile_idc << 16 | level_idc, or -1 */
	int m2vProfileLevel;		/* the same for MPEG-2 video */
	BeParamProvider *paramProvider;	/* asked first for the components' settings, or 0 */
	SceUInt64 decoderMemoryOffset;	/* the decoders' memory block, or 0 */
	SceUInt64 decoderMemorySize;
	SceInt64 bufferTime;
	int type;			/* BE_PLAYER_ENGINE_TYPE_* */
};

/*
 * The interface of an engine. Every engine is a BeObject of kind BE_PLAYER_ENGINE_KIND. The
 * methods with a body are the defaults of an engine that has no such feature; the engines
 * override them all.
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
		iface->getVersion = GetVersion;
		iface->kind = BE_PLAYER_ENGINE_KIND;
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
	virtual BePayload *GetAudioInfo() = 0;

	/* Sets or clears BE_PLAYER_ENGINE_STATE_SUSPENDED. */
	virtual bool SetSuspended(bool suspended)
	{
		return false;
	}

	/* The last video and audio frames' descriptions and the play position they were taken at. */
	virtual bool GetVideoTrack(BePlayerVideoInfo *info, SceInt64 *position)
	{
		return false;
	}

	virtual bool GetAudioTrack(BePlayerVideoInfo *info, SceInt64 *position)
	{
		return false;
	}

	/* The opened stream's URL, or 0. */
	virtual const char *GetUrl() = 0;
	virtual int GetWidth() = 0;
	virtual int GetHeight() = 0;
	/* The play position and the duration in microseconds. */
	virtual SceUInt64 GetPosition() = 0;

	virtual SceUInt64 GetDuration()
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

	/* The engine's component of a BeKind whose properties match, or 0 if there is none. */
	virtual BeObject *FindComponent(int kind, int index, BePropertySet *properties)
	{
		return 0;
	}

	virtual bool HasComponent(BeObject *component)
	{
		return false;
	}
};

/* The data of BE_EVENT_AVP_COMP_INIT_FAIL: the engine could not make a component. */
class BeAvpCompInitFail {
public:
	BeAvpCompInitFail()
	{
		streamKind = -1;
		descKind = 0;
		value = 0;
	}

	virtual ~BeAvpCompInitFail() {}

	int streamKind;			/* the stream the decoder was for, -1 for other components */
	int descKind;			/* the descriptor kind of the port that asked for it */
	SceInt64 value;
};

class BeAvpCompInitFailEvent : public BeEvent {
public:
	BeAvpCompInitFailEvent()
	{
		m_id = BE_EVENT_AVP_COMP_INIT_FAIL;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeAvpCompInitFail m_data;
};

/* Why a port could not be plugged in (BeAvpPlugMportFail::reason). */
#define BE_AVP_PLUG_NO_PORT		1	/* the new component made no input port */
#define BE_AVP_PLUG_NOT_CONNECTED	2	/* the ports would not connect */

/* The data of BE_EVENT_AVP_PLUG_MPORT_FAIL: a component's port could not be plugged in. */
class BeAvpPlugMportFail {
public:
	BeAvpPlugMportFail()
	{
		kind = 0;
		descKind = 0;
		reason = 0;
	}

	virtual ~BeAvpPlugMportFail() {}

	int kind;			/* the BeKind of the component whose port it was */
	int descKind;
	int reason;			/* BE_AVP_PLUG_* */
};

class BeAvpPlugMportFailEvent : public BeEvent {
public:
	BeAvpPlugMportFailEvent()
	{
		m_id = BE_EVENT_AVP_PLUG_MPORT_FAIL;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeAvpPlugMportFail m_data;
};

/* Tell the observer, if there is one, that the engine could not build its graph. */
void beAvpNotifyCompInitFail(BePlayerEngine *engine, BePlayerEngineObserver *observer,
	int streamKind, int descKind, SceInt64 value);
void beAvpNotifyPlugMportFail(BePlayerEngine *engine, BePlayerEngineObserver *observer, int kind,
	int descKind, int reason);

/* The decoders' "vdec-max-frate" of a frame rate: frames a 1001 seconds, or a 1000 for 24 and 25. */
static inline SceUInt32 bePlayerEngineMaxFrameRate(int rate)
{
	if (rate < 24)
		return 23976;
	if (rate < 25)
		return 24000;
	if (rate == 25)
		return 25000;
	if (rate < 30)
		return 29971;
	if (rate == 30)
		return 30001;
	if (rate <= 50)
		return 50001;
	if (rate < 60)
		return 59971;
	return 60001;
}

#endif
