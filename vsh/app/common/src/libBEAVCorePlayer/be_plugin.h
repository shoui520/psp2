/*
 * BECore's plugins: objects a component asks for by its kind and an eight-character tag
 * ("mp4mdat", "usebound", "ignbound"), made by the creators the host registers per kind and tag.
 * A kind without its own creator falls back to the creators of the generic source (kind 0) or of
 * the generic demultiplexer (BE_KIND_TSDEC).
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_PLUGIN_H
#define BE_PLUGIN_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_hash_map.h"
#include "be_component_desc.h"
#include "be_au_desc.h"
#include "be_payload.h"
#include "be_port.h"

#define BE_PLUGIN_REGISTRY_KIND		1000003
#define BE_PLUGIN_REGISTRY_BUCKETS	32
#define BE_PLUGIN_TAG_BUCKETS		32
/* the kinds whose creators stand for every source and every demultiplexer */
#define BE_PLUGIN_ANY_SOURCE		BE_KIND_INVALID
#define BE_PLUGIN_ANY_DEMUX		BE_KIND_TSDEC
/* the last demultiplexer kind the registry knows without asking the stream kind table */
#define BE_PLUGIN_LAST_DEMUX_KIND	10011

#define BE_PLUGIN_KIND			130000

/* The plugins' tags, eight characters read as a big-endian 64-bit value. */
#define BE_PLUGIN_TAG_MP4MDAT		0x6D70346D64617400ULL	/* "mp4mdat" */
#define BE_PLUGIN_TAG_USEBOUND		0x757365626F756E64ULL	/* "usebound" */
#define BE_PLUGIN_TAG_IGNBOUND		0x69676E626F756E64ULL	/* "ignbound" */

/* The tags of the parameters SetParam takes. */
#define BE_PLUGIN_PARAM_AVCBSFC		0x6176636273666300ULL	/* "avcbsfc": a BeAvcBsfConfig */
#define BE_PLUGIN_PARAM_AVCCMP4		0x617663636D703400ULL	/* "avccmp4": the track's avcC box */

/* The stream kind of H.264 video, the one the AVC filter serves. */
#define BE_PLUGIN_STREAM_AVC		4

/* The NAL unit types the AVC filter looks for. */
#define BE_AVC_NAL_TYPE_MASK		0x1f
#define BE_AVC_NAL_IDR			5
#define BE_AVC_NAL_AUD			9

/* A parameter for a plugin: the stream kind it is for, its tag and its data. */
typedef struct BePluginParam {
	int streamKind;
	SceUInt64 tag;
	const void *data;
	uint32_t size;
} BePluginParam;

/* BE_PLUGIN_PARAM_AVCBSFC: the NAL length size and the SPS and PPS units, start codes included. */
typedef struct BeAvcBsfConfig {
	int nalLengthSize;
	const void *config;
	uint32_t configSize;
} BeAvcBsfConfig;

/*
 * An access unit handed to a plugin: its data, its times when hasTimes, the output port to push
 * it through, its stream's id and, when hasSequence, the sequence number it belongs to.
 */
typedef struct BePluginInput {
	const uint8_t *data;
	uint32_t size;
	BeAuTimes times;
	BePortBase *port;
	int streamId;
	int sequence;
	bool hasSequence;
	bool hasTimes;
} BePluginInput;

/* The common part of the plugins: the tag they were made for and the two operations. */
class BePlugin : public BeNamedObject {
public:
	BePlugin()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual void SetParam(const BePluginParam *param) = 0;
	/* Hands the access unit on in an "esstream" payload; false when it was not taken. */
	virtual bool Run(BePluginInput *input) = 0;

	SceUInt64 m_tag;
};

/* The plugins that answer the plugin interface. */
class BeEsPlugin : public BePlugin {
public:
	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PLUGIN_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PLUGIN_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
};

/*
 * "usebound": hands on only the access units whose times are known, each with its times, its
 * sequence number when there is one and, on the stream's first unit, the first-unit mark.
 */
class BeUseboundPlugin : public BeEsPlugin {
public:
	BeUseboundPlugin() : m_streamKind(-1), m_started(false)
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual void SetParam(const BePluginParam *param)
	{
		if (param != 0)
			m_streamKind = param->streamKind;
		m_started = false;
	}

	virtual bool Run(BePluginInput *input)
	{
		BeComponentDescRegistry *registry = g_beComponentDescRegistry;
		BePortBase *port;
		BePayload *payload;
		BeComponentLink *link;
		int count;

		if (registry == 0)
			return false;
		port = input->port;
		if (port == 0 || !input->hasTimes)
			return false;
		count = 0;
		if (!port->GetFreeCount(&count) || count <= 0)
			return false;
		payload = new BePayload;
		if (payload == 0)
			return false;
		link = registry->Create(BE_DESC_KIND_AU);
		if (link != 0) {
			BeAuDesc *desc = (BeAuDesc *)link->m_desc;
			BeComponentLink *next;

			if (desc != 0) {
				desc->m_data.streamKind = m_streamKind;
				desc->m_data.streamId = input->streamId;
				g_beClibMemcpy(&desc->m_data.times, &input->times, sizeof(desc->m_data.times));
			}
			if (input->hasSequence) {
				next = registry->Create(BE_DESC_KIND_AU_SEQUENCE);
				if (next != 0) {
					BeAuSequenceDesc *sequence = (BeAuSequenceDesc *)next->m_desc;

					if (sequence != 0) {
						sequence->m_data.sequence = input->sequence;
						link->Append(next);
					} else {
						registry->Release(next);
					}
				}
			}
			if (!m_started) {
				next = registry->Create(BE_DESC_KIND_AU_FIRST);
				if (next != 0) {
					if (next->m_desc != 0)
						link->Append(next);
					else
						registry->Release(next);
				}
			}
			if (payload->Set(input->data, input->size, 0, BE_PAYLOAD_TAG_ESSTREAM, link, 0) &&
			    input->port->Push(payload, 0) && input->port->Flush()) {
				m_started = true;
				return true;
			}
			registry->Release(link);
		}
		delete payload;
		return false;
	}

	static BeNamedObject *Create(int kind, SceUInt64 tag)
	{
		return new BeUseboundPlugin;
	}

	int m_streamKind;
	bool m_started;
};

/*
 * "ignbound": hands on every access unit, with its times and the other descriptors when its
 * times are known.
 */
class BeIgnboundPlugin : public BeEsPlugin {
public:
	BeIgnboundPlugin() : m_streamKind(-1), m_started(false)
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual void SetParam(const BePluginParam *param)
	{
		if (param != 0)
			m_streamKind = param->streamKind;
		m_started = false;
	}

	virtual bool Run(BePluginInput *input);

	static BeNamedObject *Create(int kind, SceUInt64 tag)
	{
		return new BeIgnboundPlugin;
	}

	int m_streamKind;
	bool m_started;
};

/*
 * "mp4mdat" for H.264: turns the length-prefixed NAL units of an MP4 sample into a byte stream
 * with start codes, putting the SPS and PPS units before the first unit and every IDR unit.
 */
class BeAvcBsfPlugin : public BeEsPlugin {
public:
	virtual ~BeAvcBsfPlugin();
	virtual void SetParam(const BePluginParam *param);
	virtual bool Run(BePluginInput *input);
	BeAvcBsfPlugin();

	static BeNamedObject *Create(int kind, SceUInt64 tag)
	{
		if (kind != BE_PLUGIN_STREAM_AVC || tag != BE_PLUGIN_TAG_MP4MDAT)
			return 0;
		return new BeAvcBsfPlugin;
	}

	uint32_t m_nalLengthSize;
	uint8_t *m_config;
	uint32_t m_configSize;
	uint32_t m_configCapacity;
	uint8_t *m_buffer;
	uint32_t m_bufferCapacity;
	bool m_configSent;
	bool m_started;
};

/*
 * Makes the object for a kind and tag; 0 when it does not serve them. The plugin and parser
 * registries share the type: their creators make plugins and frame parsers.
 */
typedef BeNamedObject *(*BePluginCreator)(int kind, SceUInt64 tag);

/* The creators of one kind, by tag. */
typedef BeHashMap<SceUInt64, BePluginCreator> BePluginTagMap;

/* The registry's base; Sony's binary keeps its vtable and destructors and nothing else. */
class BePluginRegistryBase : public BeNamedObject {
public:
	virtual ~BePluginRegistryBase() {}
};

/* The creators by kind and tag, shared through the object manager under BE_PLUGIN_REGISTRY_KIND. */
class BePluginRegistry : public BePluginRegistryBase {
public:
	/* A plugin from the creator for kind and tag, or from the generic one; 0 without either. */
	BePlugin *Create(int kind, SceUInt64 tag);

	BePluginRegistry();
	virtual ~BePluginRegistry();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PLUGIN_REGISTRY_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PLUGIN_REGISTRY_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	bool Register(int kind, SceUInt64 tag, BePluginCreator creator);
	/* Drops the creator for kind and tag, and the kind's map once it is empty. */
	bool Unregister(int kind, SceUInt64 tag);

	/* The creator registered for kind and tag, or 0. */
	BePluginCreator Find(const int &kind, const SceUInt64 &tag)
	{
		BePluginCreator creator = 0;
		BePluginTagMap *tags = m_kinds.Get(kind);

		if (tags != 0)
			creator = tags->Get(tag);
		return creator;
	}

	/* The delete functions of the two maps: a kind's tag map goes with it, creators are functions. */
	static void DeleteTags(BePluginTagMap *tags)
	{
		delete tags;
	}

	static void ReleaseCreator(BePluginCreator creator)
	{
	}

	int m_interfaceKind;
	BeHashMap<int, BePluginTagMap *> m_kinds;
};

/* The library's registry, 0 before bePluginRegistryCreate. */
extern BePluginRegistry *g_bePluginRegistry;
/* Whether the registry is the host's (the library then leaves it alone). */
extern SceUChar8 g_bePluginRegistryIsShared;

/* A plugin for kind and tag from the library's registry, its tag set; 0 without one. */
BePlugin *beCreatePlugin(int kind, SceUInt64 tag);
/* Takes the host's registry from the object manager, otherwise makes the library's own. */
bool bePluginRegistryCreate(void);
bool bePluginRegistryDestroy(void);

#endif
