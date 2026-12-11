/*
 * BECore's components: the stages of the player (sources, demultiplexers, buffers, decoders)
 * joined port to port. A component is opened with its properties, makes and drops its ports from
 * port property sets, hears from its ports when a payload arrives or leaves and when a message
 * passes, and handles the messages sent to it: ids up to BE_MESSAGE_COMMAND_MAX are commands,
 * handled once per message serial, the rest go to HandleMessage.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_COMPONENT_H
#define BE_COMPONENT_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"

/* The message ids handled as commands. */
#define BE_MESSAGE_COMMAND_MAX	1000

class BeMessage;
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
		g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeComponent() {}

	/* Takes a copy of properties and the object opening the component. */
	virtual bool Open(BePropertySet *properties, BeObject *owner) = 0;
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
	virtual bool DestroyPort(BePropertySet *properties) = 0;

	virtual bool GetInfo(BeComponentInfo *info)
	{
		return false;
	}

	virtual bool HandleMessage(BeMessage *message, BePortBase *port) = 0;
	virtual bool HandleCommand(BeMessage *message) = 0;

	int m_kind;
	BePropertySet *m_properties;
	BeObject *m_owner;
	int m_lastSerial;
};

#endif
