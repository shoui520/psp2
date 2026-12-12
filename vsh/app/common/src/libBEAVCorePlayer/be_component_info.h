/*
 * BECore's component information: the objects the player fills with a component's state
 * (buffer levels, positions, stream parameters) when the host asks for it, made per component kind
 * by beCreateComponentInfo, and the registry of the host's own creators for them.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_COMPONENT_INFO_H
#define BE_COMPONENT_INFO_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_os.h"
#include "be_kind.h"
#include "be_hash_map.h"

#define BE_COMPONENT_INFO_KIND	20000

/* The common part of the information objects: the kind of component they describe. */
class BeComponentInfo : public BeNamedObject {
public:
	BeComponentInfo()
	{
		m_kind = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_INFO_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_INFO_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	int m_kind;
};

/* A ring buffer's state: its usable size, the bytes buffered and the stream offsets it holds. */
class BeRingbufInfo : public BeComponentInfo {
public:
	BeRingbufInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_size = 0;
		m_level = 0;
		m_kind = BE_KIND_RINGBUF;
		m_windowOffset = 0;
		m_position = 0;
		m_bitrate = 0;
		m_averageBitrate = 0;
	}

	int m_size;			/* one less than the buffer's capacity */
	int m_level;			/* the bytes buffered */
	SceInt64 m_windowOffset;	/* the stream offset of the buffer's first byte */
	SceInt64 m_position;		/* the stream offset read next */
	SceInt64 m_bitrate;		/* bits per second received over the last half second */
	SceInt64 m_averageBitrate;	/* the same, smoothed over six measurements */
};

/* A transport stream demultiplexer's input rates and the size it reads at once. */
class BeTsdecInfo : public BeComponentInfo {
public:
	BeTsdecInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_bitrate = 0;
		m_streamKbps[0] = 0;
		m_kind = BE_KIND_TSDEC;
		m_streamKbps[1] = 0;
		m_readSize = 0;
	}

	SceInt64 m_bitrate;		/* bits per second over the last half second */
	int m_streamKbps[2];		/* the rates of the two streams it counts, in kbit/s */
	int m_readSize;			/* the packets read at once times the packet size */
};

/* The input bit rate of an MP4 demultiplexer. */
class BeMp4decInfo : public BeComponentInfo {
public:
	BeMp4decInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_bitrate = 0;
		m_kind = BE_KIND_MP4DEC;
	}

	SceInt64 m_bitrate;		/* bits per second over the last half second */
};

/* The input bit rate of an ISO base media file demultiplexer. */
class BeIsobmfdecInfo : public BeComponentInfo {
public:
	BeIsobmfdecInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_bitrate = 0;
		m_kind = BE_KIND_ISOBMFDEC;
	}

	SceInt64 m_bitrate;		/* bits per second over the last half second */
};

/* An audio buffer's state. */
class BeAubufInfo : public BeComponentInfo {
public:
	BeAubufInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_capacity = 0;
		m_dataSize = 0;
		m_kind = BE_KIND_AUBUF;
		m_queued = 0;
		m_readOffset = 0;
		m_sentOffset = 0;
	}

	int m_capacity;
	int m_readOffset;
	int m_sentOffset;		/* how far the buffered data went downstream */
	int m_dataSize;			/* the bytes buffered */
	int m_queued;			/* what the downstream component still holds */
	bool m_drained;
};

/* The bit rate of the stream an AVC decoder decodes. */
class BeAvcdecInfo : public BeComponentInfo {
public:
	BeAvcdecInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_bitrate = 0;
		m_kind = BE_KIND_AVCDEC;
	}

	SceInt64 m_bitrate;		/* bits per second over the last half second */
};

/* A video frame buffer's frame size and count and the frames in its two queues. */
class BeVframebufInfo : public BeComponentInfo {
public:
	BeVframebufInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_frameSize = 0;
		m_frameCount = 0;
		m_kind = BE_KIND_VFRAMEBUF;
		m_holdCount = 0;
		m_freeCount = 0;
		m_usedCount = 0;
	}

	int m_frameSize;		/* "vframebuf-size" */
	int m_frameCount;		/* "vframebuf-count" */
	int m_holdCount;		/* "vframebuf-hold-cnt" */
	int m_freeCount;		/* the frames in the pool */
	int m_usedCount;		/* the frames handed out */
};

/* An audio frame buffer's frame size and count and the frames in its two queues. */
class BeAframebufInfo : public BeComponentInfo {
public:
	BeAframebufInfo()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_frameSize = 0;
		m_frameCount = 0;
		m_kind = BE_KIND_AFRAMEBUF;
		m_holdCount = 0;
		m_freeCount = 0;
		m_usedCount = 0;
	}

	int m_frameSize;		/* "aframebuf-size" */
	int m_frameCount;		/* "aframebuf-count" */
	int m_holdCount;		/* "aframebuf-hold-cnt" */
	int m_freeCount;		/* the frames in the pool */
	int m_usedCount;		/* the frames handed out */
};

#define BE_COMPONENT_INFO_REGISTRY_KIND		1000005
#define BE_COMPONENT_INFO_REGISTRY_BUCKETS	32

/*
 * The information creators the host registers per component kind, shared through the object
 * manager under BE_COMPONENT_INFO_REGISTRY_KIND.
 */
class BeComponentInfoRegistry : public BeNamedObject {
public:
	BeComponentInfoRegistry();
	virtual ~BeComponentInfoRegistry();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_INFO_REGISTRY_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_INFO_REGISTRY_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/* An information object from the creator registered for kind; 0 without one. */
	BeComponentInfo *Create(int kind);
	bool Register(int kind, BeObjectCreator creator);
	bool Unregister(int kind);

	/* The map's delete function: creators are functions. */
	static void ReleaseCreator(BeObjectCreator creator)
	{
	}

	int m_interfaceKind;
	BeHashMap<int, BeObjectCreator> m_creators;
};

/* The library's registry, 0 before beComponentInfoRegistryCreate. */
extern BeComponentInfoRegistry *g_beComponentInfoRegistry;
/* Whether the registry is the host's (the library then leaves it alone). */
extern SceUChar8 g_beComponentInfoRegistryIsShared;

/* Takes the host's registry from the object manager, otherwise makes the library's own. */
bool beComponentInfoRegistryCreate(void);
bool beComponentInfoRegistryDestroy(void);

/*
 * A new information object for a component of the given BeKind: the registered creator for the kind when
 * the host registered one, otherwise the player's own; 0 for a kind without one.
 */
BeComponentInfo *beCreateComponentInfo(int kind);

#endif
