/*
 * BECore's object manager: the one object the player's shared registries (the component
 * creators, the stream kinds, ...) file themselves in under their interface kind, so that a host
 * embedding several player libraries can share them. The host may hand the library its own
 * manager; otherwise the library makes one. The manager also passes the components' events to
 * the host's event handler.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_OBJECT_MANAGER_H
#define BE_OBJECT_MANAGER_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_mem.h"
#include "be_hash_map.h"
#include "be_event.h"

#define BE_OBJECT_MANAGER_INTERFACE_KIND	1

/* How many buckets the manager's map has. */
#define BE_OBJECT_MANAGER_BUCKETS		16

/* The host's event handler: the component's interface and the event's. */
typedef int (*BeEventHandler)(BeInterface *source, BeInterface *event);

/*
 * The manager as the host sees it through its interface: the kind, the lookup and the event
 * handler. Sony's binary keeps the base's own vtable and destructors.
 */
class BeObjectManagerBase : public BeNamedObject {
public:
	virtual ~BeObjectManagerBase() {}

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_OBJECT_MANAGER_INTERFACE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_OBJECT_MANAGER_INTERFACE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	virtual BeObject *Find(int kind) = 0;
	virtual bool SetEventHandler(BeEventHandler handler) = 0;
};

class BeObjectManager : public BeObjectManagerBase {
public:
	BeObjectManager();
	virtual ~BeObjectManager();

	/* The object filed under kind, or 0. */
	virtual BeObject *Find(int kind);
	virtual bool SetEventHandler(BeEventHandler handler);

	/* Files object under kind; false when kind is taken. */
	bool Register(int kind, BeObject *object);
	bool Unregister(int kind);
	/* Hands the event to the host's handler; its result, 0 without one. */
	int SendEvent(BeInterface *source, BeEvent *event, bool *handled);

	/* The map's delete function: the objects belong to whoever registered them. */
	static void ReleaseObject(BeObject *object)
	{
	}

	/* The allocator the manager's libraries share. */
	BeAllocFunc m_allocFunc;
	BeMemalignFunc m_memalignFunc;
	BeFreeFunc m_freeFunc;
	bool m_reserved;		/* never read in the player */
	BeHashMap<int, BeObject *> m_objects;
	BeEventHandler m_eventHandler;
};

/* The library's manager: the host's or its own, 0 before beObjectManagerInit. */
extern BeObjectManager *g_beObjectManager;
/* Whether the manager is the host's (the library then leaves the shared objects alone). */
extern SceUChar8 g_beObjectManagerIsHost;

/* Takes the host's manager when it gives one, otherwise makes the library's own. */
BeObjectManager *beObjectManagerInit(BeObjectManager *hostManager);
BeObjectManager *beGetObjectManager(void);
void beObjectManagerTerm(void);
/* The manager's interface for the host, with the library's allocator filled in. */
bool beGetObjectManagerInterface(BeInterface *iface);

BeObjectManager *beObjectManagerCreate(void);
BeObjectManager *beObjectManagerAttach(BeObjectManager *hostManager);
void beObjectManagerDestroy(void);

#endif
