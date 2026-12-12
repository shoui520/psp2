/*
 * BECore's access unit parsers: the registry of the host's parser creators by stream kind and
 * tag. See be_parser_registry.h.
 */
#include "be_kind.h"
#include "be_stream_kind.h"
#include "be_object_manager.h"
#include "be_parser_registry.h"
#include "be_mem.h"

BeParserRegistry *g_beParserRegistry;
SceUChar8 g_beParserRegistryIsShared;

static uint32_t beParserKindHash(const int &kind);
static uint32_t beParserTagHash(const SceUInt64 &tag);

bool BeParserRegistry::Register(int kind, SceUInt64 tag, BePluginCreator creator)
{
	bool result = false;
	BePluginTagMap *tags;

	if (creator == 0)
		return result;
	tags = m_kinds.Get(kind);
	if (tags == 0) {
		tags = new BePluginTagMap;
		if (tags == 0)
			return result;
		if (!tags->Init(BE_PARSER_TAG_BUCKETS, beParserTagHash, ReleaseCreator) ||
		    !m_kinds.Put(kind, tags)) {
			delete tags;
			return result;
		}
	}
	result = tags->Put(tag, creator);
	return result;
}

BeParserRegistry::BeParserRegistry()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	m_interfaceKind = BE_PARSER_REGISTRY_KIND;
	m_kinds.Init(BE_PARSER_REGISTRY_BUCKETS, beParserKindHash, DeleteTags);
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(m_interfaceKind, this);
}

bool beParserRegistryCreate(void)
{
	if (g_beObjectManager != 0) {
		g_beParserRegistry = static_cast<BeParserRegistry *>(
			g_beObjectManager->Find(BE_PARSER_REGISTRY_KIND));
		if (g_beParserRegistry == 0)
			g_beParserRegistry = new BeParserRegistry;
		if (g_beParserRegistry != 0)
			g_beParserRegistryIsShared = g_beObjectManagerIsHost;
	} else if (g_beParserRegistry == 0) {
		g_beParserRegistry = new BeParserRegistry;
		if (g_beParserRegistry != 0)
			g_beParserRegistryIsShared = 0;
	}
	return g_beParserRegistry != 0;
}

bool beParserRegister(int kind, SceUInt64 tag, BePluginCreator creator)
{
	bool result = false;

	if (g_beParserRegistry != 0 || beParserRegistryCreate())
		result = g_beParserRegistry->Register(kind, tag, creator);
	return result;
}

bool beParserRegistryDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_beParserRegistry != 0 && !g_beParserRegistryIsShared) {
			delete g_beParserRegistry;
			g_beParserRegistry = 0;
		} else {
			g_beParserRegistry = 0;
		}
	} else {
		g_beParserRegistry = 0;
	}
	g_beParserRegistryIsShared = 0;
	return true;
}

bool BeParserRegistry::Unregister(int kind, SceUInt64 tag)
{
	bool result = false;
	BePluginTagMap *tags = m_kinds.Get(kind);

	if (tags != 0) {
		result = tags->Remove(tag, false);
		if (tags->IsEmpty())
			m_kinds.Remove(kind, true);
	}
	return result;
}

bool beParserUnregister(int kind, SceUInt64 tag)
{
	bool result = false;

	if (g_beParserRegistry != 0) {
		result = g_beParserRegistry->Unregister(kind, tag);
		/* The library's own registry goes with its last creator. */
		if (result && g_beParserRegistry != 0 && g_beParserRegistry->m_kinds.IsEmpty() &&
		    g_beObjectManager == 0)
			beParserRegistryDestroy();
	}
	return result;
}

BeFrameParser *BeParserRegistry::Create(int kind, SceUInt64 tag)
{
	BeFrameParser *parser = 0;
	BePluginCreator creator = Find(kind, tag);

	if (creator == 0) {
		bool source;

		switch (kind) {
		case BE_KIND_FILESRC ... BE_KIND_ISTREAMSRC:
			source = true;
			break;
		default:
			source = g_beIsSourceStreamKind != 0 && g_beIsSourceStreamKind(kind);
			break;
		}
		if (source) {
			creator = Find(BE_PLUGIN_ANY_SOURCE, tag);
		} else {
			bool demux;

			switch (kind) {
			case BE_KIND_MP4DEC ... BE_PLUGIN_LAST_DEMUX_KIND:
				demux = true;
				break;
			default:
				demux = g_beIsDemuxStreamKind != 0 && g_beIsDemuxStreamKind(kind);
				break;
			}
			if (demux)
				creator = Find(BE_PLUGIN_ANY_DEMUX, tag);
		}
	}
	if (creator != 0)
		parser = static_cast<BeFrameParser *>(creator(kind, tag));
	return parser;
}

BeFrameParser *beCreateParser(int kind, SceUInt64 tag)
{
	BeFrameParser *parser = 0;

	if (g_beParserRegistry != 0)
		return g_beParserRegistry->Create(kind, tag);
	return parser;
}

BeParserRegistry::~BeParserRegistry()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_kinds.Term(true);
}

static uint32_t beParserKindHash(const int &kind)
{
	return (uint32_t)kind % BE_PARSER_REGISTRY_BUCKETS;
}

static uint32_t beParserTagHash(const SceUInt64 &tag)
{
	return (uint32_t)(tag ^ (tag >> 32)) % BE_PARSER_TAG_BUCKETS;
}
