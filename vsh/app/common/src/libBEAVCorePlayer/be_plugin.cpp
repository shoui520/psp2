/*
 * BECore's plugins: the registry of the host's plugin creators by kind and tag.
 */
#include "be_kind.h"
#include "be_stream_kind.h"
#include "be_object_manager.h"
#include "be_plugin.h"

BePluginRegistry *g_bePluginRegistry;
SceUChar8 g_bePluginRegistryIsShared;

static uint32_t bePluginKindHash(const int &kind);
static uint32_t bePluginTagHash(const SceUInt64 &tag);

BePlugin *BePluginRegistry::Create(int kind, SceUInt64 tag)
{
	BePlugin *plugin = 0;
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
		plugin = creator(kind, tag);
	return plugin;
}

BePlugin *beCreatePlugin(int kind, SceUInt64 tag)
{
	BePlugin *plugin = 0;

	if (g_bePluginRegistry != 0) {
		plugin = g_bePluginRegistry->Create(kind, tag);
		if (plugin != 0)
			plugin->m_tag = tag;
	}
	return plugin;
}

BePluginRegistry::BePluginRegistry()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_interfaceKind = BE_PLUGIN_REGISTRY_KIND;
	m_kinds.Init(BE_PLUGIN_REGISTRY_BUCKETS, bePluginKindHash, DeleteTags);
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(m_interfaceKind, this);
}

bool bePluginRegistryCreate(void)
{
	if (g_beObjectManager != 0) {
		g_bePluginRegistry = static_cast<BePluginRegistry *>(
			g_beObjectManager->Find(BE_PLUGIN_REGISTRY_KIND));
		if (g_bePluginRegistry == 0)
			g_bePluginRegistry = new BePluginRegistry;
		if (g_bePluginRegistry != 0)
			g_bePluginRegistryIsShared = g_beObjectManagerIsHost;
	} else if (g_bePluginRegistry == 0) {
		g_bePluginRegistry = new BePluginRegistry;
		if (g_bePluginRegistry != 0)
			g_bePluginRegistryIsShared = 0;
	}
	return g_bePluginRegistry != 0;
}

bool bePluginRegistryDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_bePluginRegistry != 0 && !g_bePluginRegistryIsShared) {
			delete g_bePluginRegistry;
			g_bePluginRegistry = 0;
		} else {
			g_bePluginRegistry = 0;
		}
	} else {
		g_bePluginRegistry = 0;
	}
	g_bePluginRegistryIsShared = 0;
	return true;
}

BePluginRegistry::~BePluginRegistry()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_kinds.Term(true);
}

bool BePluginRegistry::Register(int kind, SceUInt64 tag, BePluginCreator creator)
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
		if (!tags->Init(BE_PLUGIN_TAG_BUCKETS, bePluginTagHash, ReleaseCreator) ||
		    !m_kinds.Put(kind, tags)) {
			delete tags;
			return result;
		}
	}
	result = tags->Put(tag, creator);
	return result;
}

bool BePluginRegistry::Unregister(int kind, SceUInt64 tag)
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

static uint32_t bePluginKindHash(const int &kind)
{
	return (uint32_t)kind % BE_PLUGIN_REGISTRY_BUCKETS;
}

static uint32_t bePluginTagHash(const SceUInt64 &tag)
{
	return (uint32_t)(tag ^ (tag >> 32)) % BE_PLUGIN_TAG_BUCKETS;
}
