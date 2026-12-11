/*
 * BECore's component descriptors: the objects describing a component of a given kind that the
 * player passes along a component graph in a chain of links (BeComponentLink), each pointing at
 * the descriptor upstream of it, and the registry that makes them from the host's creators and
 * keeps every descriptor it handed out until the last link to it is released.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_COMPONENT_DESC_H
#define BE_COMPONENT_DESC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_os.h"
#include "be_property.h"
#include "be_hash_map.h"
#include "be_mutex.h"

#define BE_COMPONENT_DESC_KIND			80000
#define BE_COMPONENT_LINK_KIND			90000
#define BE_COMPONENT_DESC_REGISTRY_KIND		1000004
#define BE_COMPONENT_DESC_REGISTRY_BUCKETS	32

/* The common part of the descriptors: their kind, the descriptor upstream and the link count. */
class BeComponentDesc : public BeNamedObject {
public:
	BeComponentDesc();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_DESC_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_DESC_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	int m_kind;
	BeComponentDesc *m_upstream;
	volatile uint32_t m_refCount;
};

/* One link of a chain of descriptors. */
class BeComponentLink : public BeNamedObject {
public:
	/* The first link from this one on whose descriptor is of kind, or 0. */
	BeComponentLink *FindByKind(int kind);
	/* Makes next the following link; next's descriptor then takes this one's upstream. */
	void SetNext(BeComponentLink *next);
	/* Puts next after the last link of the chain. */
	void Append(BeComponentLink *next);

	BeComponentLink();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_LINK_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_LINK_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	BeComponentDesc *m_desc;
	BeComponentLink *m_next;
};

/*
 * The descriptor creators the host registers per component kind and the descriptors handed out,
 * shared through the object manager under BE_COMPONENT_DESC_REGISTRY_KIND.
 */
class BeComponentDescRegistry : public BeNamedObject {
public:
	virtual ~BeComponentDescRegistry();
	BeComponentDescRegistry();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_DESC_REGISTRY_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_DESC_REGISTRY_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	bool Register(int kind, BeObjectCreator creator);
	bool Unregister(int kind);
	/* A one-link chain holding a new descriptor of kind; 0 without a creator for it. */
	BeComponentLink *Create(int kind);
	/* A new chain holding the descriptors of source, each linked once more. */
	BeComponentLink *Duplicate(BeComponentLink *source);
	/* Frees a chain, deleting each descriptor whose last link it held. */
	void Release(BeComponentLink *link);

	/* The map's delete function: creators are functions. */
	static void ReleaseCreator(BeObjectCreator creator)
	{
	}

	void Lock()
	{
		if (m_mutex != 0)
			m_mutex->Lock();
	}

	void Unlock()
	{
		if (m_mutex != 0)
			m_mutex->Unlock();
	}

	int m_interfaceKind;
	BeArray<BeComponentDesc *> m_descs;
	BeHashMap<int, BeObjectCreator> m_creators;
	BeMutex *m_mutex;
};

/* The library's registry, 0 before beComponentDescRegistryCreate. */
extern BeComponentDescRegistry *g_beComponentDescRegistry;
/* Whether the registry is the host's (the library then leaves it alone). */
extern SceUChar8 g_beComponentDescRegistryIsShared;

/* Takes the host's registry from the object manager, otherwise makes the library's own. */
BeComponentDescRegistry *beComponentDescRegistryCreate(void);
void beComponentDescRegistryDestroy(void);

#endif
