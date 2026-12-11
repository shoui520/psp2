/*
 * The closed-caption component (kind BE_KIND_CLOSED_CAPTION): one input port, and the data buffer
 * the decoder pushes closed-caption data into and the player has delivered to the component's
 * owner by number.
 *
 * The class, member, message and constant names are ours.
 */
#ifndef BE_CC_COMPONENT_H
#define BE_CC_COMPONENT_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_component.h"
#include "be_message.h"
#include "be_port.h"
#include "be_cc_data.h"

#define BE_CC_MESSAGE_PUSH	5000	/* queue the data and answer its number */
#define BE_CC_MESSAGE_DELIVER	5001	/* send the numbered data to the owner */

class BeCcDataRequest {
public:
	virtual ~BeCcDataRequest() {}

	uint16_t number;
	uint8_t age;
	const void *data;
	uint16_t size;
};

class BeCcDataMessage : public BeMessage {
public:
	BeCcDataRequest m_request;
};

class BeCcInPort : public BeMport {
public:
	BeCcInPort() {}
	virtual ~BeCcInPort() {}
};

class BeCcComponent : public BeAvComponent {
public:
	BeCcComponent();
	virtual bool Close();
	virtual ~BeCcComponent();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);

	BeCcInPort *m_inPort;
	uint16_t m_opened;
	BeCcDataBuffer *m_buffer;
};

/* The capabilities of the component. */
extern BePropertySet *g_beCcCapabilities;

/* Registers the component kind; its creator, or 0 when it fails. */
BeComponentCreator beCcComponentRegister(void);
void beCcComponentUnregister(void);

#endif
