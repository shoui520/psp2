/*
 * BECore's components: the stages of the player (sources, demultiplexers, buffers, decoders)
 * joined port to port. A component is opened with its properties, makes and drops its ports from
 * port property sets, hears from its ports when a payload arrives or leaves and when a message
 * passes, and handles the messages sent to it: ids up to BE_MESSAGE_COMMAND_MAX are commands,
 * handled once per message serial, the rest go to HandleMessage. It reports events to the
 * listener that opened it.
 *
 * Each component kind is registered with its creator and the properties it accepts in the
 * component registry, shared through the object manager under BE_COMPONENT_REGISTRY_KIND.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_COMPONENT_H
#define BE_COMPONENT_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_event.h"
#include "be_hash_map.h"
#include "be_message.h"

#define BE_COMPONENT_KIND		10000
#define BE_COMPONENT_REGISTRY_KIND	1000001
#define BE_COMPONENT_REGISTRY_BUCKETS	64

/* The message ids handled as commands. */
#define BE_MESSAGE_COMMAND_MIN	1
#define BE_MESSAGE_COMMAND_MAX	1000

class BePortBase;
class BePropertySet;
class BeComponentInfo;

class BeComponent : public BeNamedObject {
public:
	BeComponent()
	{
		m_properties = 0;
		m_kind = 0;
		m_owner = 0;
		m_lastSerial = -1;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeComponent() {}

	/* Takes a copy of properties and the listener of the component's events. */
	virtual bool Open(BePropertySet *properties, BeEventListener *owner) = 0;
	virtual bool Close() = 0;
	virtual bool Flush()
	{
		return false;
	}

	/* A port's payload count went up (port 0: any port). */
	virtual bool OnPayloadArrived(int count, BePortBase *port) = 0;
	/* A port's payload count went down (port 0: any port). */
	virtual bool OnPayloadTaken(int count, BePortBase *port) = 0;
	/* A message is about to reach the component through port. */
	virtual bool OnPortMessage(BePortBase *port) = 0;
	/* The port described by properties ("mportkind", "mportno"), made and opened. */
	virtual BePortBase *CreatePort(BePropertySet *properties) = 0;
	/* The open port numbered by properties, when its properties accept them all. */
	virtual BePortBase *GetPort(BePropertySet *properties) = 0;

	virtual bool GetInfo(BeComponentInfo *info)
	{
		return false;
	}

	virtual bool HandleMessage(BeMessage *message, BePortBase *port) = 0;
	virtual bool HandleCommand(BeMessage *message) = 0;

	/* Hands message to the component from no port: commands once per serial, the rest as messages. */
	bool Dispatch(BeMessage *message)
	{
		bool result = true;

		if (message->GetId() >= BE_MESSAGE_COMMAND_MIN && message->GetId() <= BE_MESSAGE_COMMAND_MAX) {
			if (message->GetSerial() != m_lastSerial) {
				result = HandleCommand(message);
				m_lastSerial = message->GetSerial();
			}
		} else {
			result = HandleMessage(message, 0);
		}
		return result;
	}

	int m_kind;
	BePropertySet *m_properties;
	BeEventListener *m_owner;
	int m_lastSerial;
};

/* The player's components: the ones answering the component interface. */
class BeAvComponent : public BeComponent {
public:
	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
};

/* Makes the component of kind for properties; 0 when it does not serve them. */
typedef BeAvComponent *(*BeComponentCreator)(int kind, BePropertySet *properties);

/* A registered component kind: its creator and the properties it accepts. */
class BeComponentClass : public BeNamedObject {
public:
	BeComponentClass()
	{
		m_creator = 0;
		m_capabilities = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeComponentCreator m_creator;
	BePropertySet *m_capabilities;
};

class BeComponentRegistry : public BeNamedObject {
public:
	BeComponentRegistry();
	/* Registers creator for kind with the properties its components accept. */
	bool Register(int kind, BeComponentCreator creator, BePropertySet *capabilities);
	/* Drops kind; its capabilities, for the caller to free, or 0 when it was not registered. */
	BePropertySet *Unregister(int kind);
	/* A component of kind for properties, when the kind accepts them all. */
	BeAvComponent *Create(int kind, BePropertySet *properties);
	virtual ~BeComponentRegistry();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_REGISTRY_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_REGISTRY_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	int m_interfaceKind;
	BeHashMap<int, BeComponentClass *> m_classes;
};

/* The library's registry, 0 before beComponentRegistryCreate. */
extern BeComponentRegistry *g_beComponentRegistry;
/* Whether the registry is the host's (the library then leaves it alone). */
extern SceUChar8 g_beComponentRegistryIsShared;

/* Takes the host's registry from the object manager, otherwise makes the library's own. */
bool beComponentRegistryCreate(void);
bool beComponentRegistryDestroy(void);
/* The registry calls on the library's registry; false or 0 without one. */
bool beComponentRegister(int kind, BeComponentCreator creator, BePropertySet *capabilities);
BePropertySet *beComponentUnregister(int kind);
BeAvComponent *beCreateComponent(int kind, BePropertySet *properties);
/*
 * Reports event from component: to the object manager's handlers first, then, unless one of them
 * handled it, to the component's listener.
 */
bool beComponentSendEvent(BeAvComponent *component, BeEvent *event);
/* The same for a component known by the interface source. */
bool beComponentSendEventAs(BeAvComponent *component, BeInterface *source, BeEvent *event);

#endif
