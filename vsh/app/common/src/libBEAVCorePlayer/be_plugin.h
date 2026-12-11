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

#define BE_PLUGIN_REGISTRY_KIND		1000003
#define BE_PLUGIN_REGISTRY_BUCKETS	32
#define BE_PLUGIN_TAG_BUCKETS		32
/* the kinds whose creators stand for every source and every demultiplexer */
#define BE_PLUGIN_ANY_SOURCE		BE_KIND_INVALID
#define BE_PLUGIN_ANY_DEMUX		BE_KIND_TSDEC
/* the last demultiplexer kind the registry knows without asking the stream kind table */
#define BE_PLUGIN_LAST_DEMUX_KIND	10011

struct BePluginInput;

/* The common part of the plugins: the tag they were made for and the two operations. */
class BePlugin : public BeNamedObject {
public:
	virtual void SetParam(const int *param) = 0;
	virtual bool Run(BePluginInput *input) = 0;

	SceUInt64 m_tag;
};

/* Makes the plugin for a kind and tag; 0 when it does not serve them. */
typedef BePlugin *(*BePluginCreator)(int kind, SceUInt64 tag);

/* The creators of one kind, by tag. */
typedef BeHashMap<SceUInt64, BePluginCreator> BePluginTagMap;

/* The creators by kind and tag, shared through the object manager under BE_PLUGIN_REGISTRY_KIND. */
class BePluginRegistry : public BeNamedObject {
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
