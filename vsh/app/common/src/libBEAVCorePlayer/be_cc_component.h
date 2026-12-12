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
#include "be_component_desc.h"
#include "be_port.h"
#include "be_cc_data.h"

/* The descriptor that ties caption data to the access unit it came with. */
#define BE_DESC_KIND_CC_DATA	21000

#define BE_CC_MESSAGE_PUSH	5000	/* queue the data and answer its number */
#define BE_CC_MESSAGE_DELIVER	5001	/* send the numbered data to the owner */

class BeCcDataRequest {
public:
	BeCcDataRequest()
	{
		number = 0;
		data = 0;
		size = 0;
	}

	virtual ~BeCcDataRequest()
	{
		number = 0;
		size = 0;
		data = 0;
	}

	uint16_t number;
	uint8_t age;
	const void *data;
	uint16_t size;
};

class BeCcDataMessage : public BeMessage {
public:
	BeCcDataMessage()
	{
		Renew(BE_CC_MESSAGE_PUSH);
	}

	BeCcDataRequest m_request;
};

/*
 * What BE_CC_MESSAGE_DELIVER carries: the number of the data to deliver, and age set to 1
 * when the frame it goes with is an I picture, which makes the data still queued older.
 */
class BeCcDeliverRequest {
public:
	BeCcDeliverRequest()
	{
		number = 0;
		age = 0;
	}

	virtual ~BeCcDeliverRequest()
	{
		number = 0;
	}

	uint16_t number;
	uint8_t age;
};

class BeCcDeliverMessage : public BeMessage {
public:
	BeCcDeliverMessage()
	{
		Renew(BE_CC_MESSAGE_DELIVER);
	}

	BeCcDeliverRequest m_request;
};

/*
 * The data of BE_DESC_KIND_CC_DATA: the number the closed-caption component gave the caption
 * data that came with the access unit, and that component.
 */
class BeCcDataRefData {
public:
	BeCcDataRefData()
	{
		number = 0;
		component = 0;
	}

	virtual ~BeCcDataRefData()
	{
		component = 0;
		number = 0;
	}

	/* Before queueing, the parser supplies the caption bytes and their length. */
	union {
		uint16_t number;
		uint16_t size;
	};
	union {
		BeComponent *component;
		const uint8_t *data;
	};
};

class BeCcDataRefDesc : public BeComponentDesc {
public:
	BeCcDataRefDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_CC_DATA;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeCcDataRefDesc() {}

	BeCcDataRefData m_data;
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
