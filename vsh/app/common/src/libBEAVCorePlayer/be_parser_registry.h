/*
 * BECore's access unit parsers by stream kind and tag: the registry the host fills with parser
 * creators, kept like the plugin registry and shared through the object manager under
 * BE_PARSER_REGISTRY_KIND. A kind without its own creator falls back to the creators of the
 * generic source (kind 0) or of the generic demultiplexer (BE_KIND_TSDEC).
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_PARSER_REGISTRY_H
#define BE_PARSER_REGISTRY_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_hash_map.h"
#include "be_plugin.h"
#include "be_frame_parser.h"

#define BE_PARSER_REGISTRY_KIND		1000002
#define BE_PARSER_REGISTRY_BUCKETS	32
#define BE_PARSER_TAG_BUCKETS		32

class BeParserRegistry : public BeNamedObject {
public:
	/* The creator registered for kind and tag, or 0. */
	BePluginCreator Find(const int &kind, const SceUInt64 &tag)
	{
		BePluginCreator creator = 0;
		BePluginTagMap *tags = m_kinds.Get(kind);

		if (tags != 0)
			creator = tags->Get(tag);
		return creator;
	}

	bool Register(int kind, SceUInt64 tag, BePluginCreator creator);

	BeParserRegistry();

	/* Drops the creator for kind and tag, and the kind's map once it is empty. */
	bool Unregister(int kind, SceUInt64 tag);
	/* A parser from the creator for kind and tag, or from the generic one; 0 without either. */
	BeFrameParser *Create(int kind, SceUInt64 tag);

	virtual ~BeParserRegistry();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PARSER_REGISTRY_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PARSER_REGISTRY_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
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

/* The library's registry, 0 before beParserRegistryCreate. */
extern BeParserRegistry *g_beParserRegistry;
/* Whether the registry is the host's (the library then leaves it alone). */
extern SceUChar8 g_beParserRegistryIsShared;

/* Takes the host's registry from the object manager, otherwise makes the library's own. */
bool beParserRegistryCreate(void);
/* Registers creator for kind and tag, making the registry first when there is none. */
bool beParserRegister(int kind, SceUInt64 tag, BePluginCreator creator);
bool beParserRegistryDestroy(void);
/* Drops the creator for kind and tag, and the library's own registry once it is empty. */
bool beParserUnregister(int kind, SceUInt64 tag);
/* A parser for kind and tag from the library's registry; 0 without one. */
BeFrameParser *beCreateParser(int kind, SceUInt64 tag);

#endif
