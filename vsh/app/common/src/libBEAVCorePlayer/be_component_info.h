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
#include "be_hash_map.h"

#define BE_COMPONENT_INFO_KIND	20000

/* The common part of the information objects: the kind of component they describe. */
class BeComponentInfo : public BeNamedObject {
public:
	int m_kind;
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
