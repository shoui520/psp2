/*
 * BECore's ports: the ends of the links between components. An output port holds one payload
 * its component pushes until it is flushed to the connected input port, and passes messages on
 * to the input port it is connected to; an input port holds the payload pushed to it and hands
 * the messages that reach it to its component. Messages 100 and 101 pause and resume the port
 * they pass through.
 *
 * BePortBase is the abstract port, BePort answers the port interface and BeMport is the port the
 * components make ("mport"), opened with a property set whose "mportkind" says its direction.
 * Each component kind derives its own input and output ports, checking the properties added to
 * them against the capabilities of the kind.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_PORT_H
#define BE_PORT_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_component.h"
#include "be_message.h"
#include "be_payload.h"
#include "be_property.h"
#include "be_mport_property.h"

#define BE_PORT_KIND		30000

/* The "mportkind" values. */
/* The messages that pause and resume the port they pass through. */
#define BE_MESSAGE_PAUSE	100
#define BE_MESSAGE_RESUME	101

class BePortBase : public BeNamedObject {
public:
	BePortBase()
	{
		m_paused = false;
		m_isInput = false;
		m_component = 0;
		m_peer = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BePortBase() {}

	/* Whether a payload waits in the port (count: 1 or 0). */
	virtual bool GetPayloadCount(int *count) = 0;
	/* Takes the waiting payload; a message is first delivered to fill it. */
	virtual bool Pull(BePayload **payload, BeMessage *message) = 0;
	virtual bool Send(BeMessage *message) = 0;
	virtual bool Open(BeComponent *component, BePropertySet *properties) = 0;
	virtual bool Close() = 0;
	virtual BePropertySet *GetProperties() = 0;
	virtual bool IsInput() = 0;
	/* Whether the port can take a payload (count: 1 or 0). */
	virtual bool GetFreeCount(int *count) = 0;
	virtual bool Push(BePayload *payload, BeMessage *message) = 0;
	/* Pushes the output port's payload on to the input port. */
	virtual bool Flush() = 0;
	/* Pulls the input port's payload from the output port. */
	virtual bool Fetch() = 0;
	virtual void DropPayload() = 0;
	/* Adds property to the port's properties when the port kind supports it. */
	virtual bool AddProperty(BeProperty *property) = 0;
	/* Whether the port kind supports properties. */
	virtual bool Accepts(BePropertySet *properties) = 0;

	/* Hands message to the port's component: commands once per serial, the rest as messages. */
	bool Deliver(BeMessage *message)
	{
		BeComponent *component = m_component;
		bool result;

		if (message == 0 || message->GetId() == 0 || message->GetId() > BE_MESSAGE_COMMAND_MAX)
			return component->HandleMessage(message, this);
		result = true;
		if (message->GetSerial() != component->m_lastSerial) {
			result = component->HandleCommand(message);
			component->m_lastSerial = message->GetSerial();
		}
		return result;
	}

	/* Joins an output port to an input port; false unless they are that. */
	static bool Connect(BePortBase *output, BePortBase *input)
	{
		if (output == 0 || output->m_isInput || input->m_isInput != true)
			return false;
		output->m_peer = input;
		input->m_peer = output;
		return true;
	}

	/* Pauses or resumes the port for messages 100 and 101 and sends message through it. */
	static bool SendThrough(BePortBase *port, BeMessage *message)
	{
		if (message != 0) {
			switch (message->GetId()) {
			case BE_MESSAGE_PAUSE:
				port->m_paused = true;
				break;
			case BE_MESSAGE_RESUME:
				port->m_paused = false;
				break;
			default:
				break;
			}
		}
		return port->Send(message);
	}

	BeComponent *m_component;
	BePortBase *m_peer;
	bool m_isInput;
	bool m_paused;
};

class BePort : public BePortBase {
public:
	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PORT_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PORT_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
};

/* The capabilities the plain media port checks its properties against. */
extern BePropertySet *g_beMportCapabilities;

class BeMport : public BePort {
public:
	BeMport()
	{
		m_properties = 0;
		m_payload = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeMport()
	{
		Close();
	}

	virtual bool GetPayloadCount(int *count)
	{
		BePayload *payload = m_payload;

		*count = 0;
		if (payload != 0)
			*count = 1;
		return m_properties != 0 && payload != 0;
	}

	virtual bool Pull(BePayload **payload, BeMessage *message)
	{
		*payload = 0;
		if (message == 0) {
			if (m_payload == 0)
				return false;
			*payload = m_payload;
			if (m_component != 0 && !m_isInput)
				m_component->OnPayloadTaken(1, this);
			m_payload = 0;
			return true;
		}
		if (m_payload != 0)
			return false;
		if (m_component != 0 && !m_isInput) {
			if (Deliver(message) != true)
				return false;
			if (m_payload == 0)
				return false;
			*payload = m_payload;
			if (!m_isInput)
				m_component->OnPayloadTaken(1, 0);
			m_payload = 0;
			return true;
		}
		if (m_peer == 0 || m_isInput != true)
			return false;
		if (m_peer->m_paused)
			return false;
		return m_peer->Pull(payload, message);
	}

	virtual bool Send(BeMessage *message)
	{
		if (m_isInput) {
			if (m_component == 0)
				return false;
			m_component->OnPortMessage(this);
			return Deliver(message);
		}
		if (m_peer == 0)
			return false;
		return SendThrough(m_peer, message);
	}

	virtual bool Open(BeComponent *component, BePropertySet *properties)
	{
		BeProperty *kind;

		if (component == 0 || properties == 0 || m_properties != 0 || !Accepts(properties))
			return false;
		kind = properties->Find("mportkind");
		if (kind == 0 || kind->GetValueCount() != 1 || kind->GetKind() != BE_PROPERTY_KIND_VALUE ||
		    kind->GetValue(0)->type != BE_PROPERTY_TYPE_UINT32 ||
		    (kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_INPUT &&
		     kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_OUTPUT))
			return false;
		m_isInput = kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT;
		m_properties = new BePropertySet;
		if (m_properties == 0)
			return false;
		if (!m_properties->Init()) {
			delete m_properties;
			m_properties = 0;
			return false;
		}
		if (!properties->CopyTo(m_properties)) {
			delete m_properties;
			m_properties = 0;
			return false;
		}
		m_component = component;
		m_peer = 0;
		m_payload = 0;
		return true;
	}

	virtual bool Close()
	{
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		m_component = 0;
		if (m_peer != 0)
			m_peer->m_peer = 0;
		m_peer = 0;
		m_isInput = false;
		if (m_payload != 0)
			delete m_payload;
		m_payload = 0;
		return true;
	}

	virtual BePropertySet *GetProperties()
	{
		return m_properties;
	}

	virtual bool IsInput()
	{
		return m_isInput;
	}

	virtual bool GetFreeCount(int *count)
	{
		BePayload *payload;

		*count = 1;
		payload = m_payload;
		if (payload != 0)
			*count = 0;
		return m_properties != 0 && payload == 0;
	}

	virtual bool Push(BePayload *payload, BeMessage *message)
	{
		if (m_payload != 0 || payload == 0)
			return false;
		if (message == 0) {
			m_payload = payload;
			if (m_component != 0 && m_isInput == true)
				m_component->OnPayloadArrived(1, this);
			return true;
		}
		if (m_component == 0)
			return false;
		m_payload = payload;
		if (m_isInput == true)
			m_component->OnPayloadArrived(1, 0);
		return Deliver(message);
	}

	virtual bool Flush()
	{
		if (m_isInput || m_payload == 0)
			return false;
		if (m_peer == 0 || m_peer->Push(m_payload, 0) != true)
			return false;
		m_payload = 0;
		return true;
	}

	virtual bool Fetch()
	{
		if (!m_isInput || m_payload != 0 || m_peer == 0)
			return false;
		if (m_peer->m_paused)
			return false;
		return m_peer->Pull(&m_payload, 0);
	}

	virtual void DropPayload()
	{
		BePayload *payload = m_payload;

		m_payload = 0;
		if (payload != 0)
			delete payload;
	}

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beMportCapabilities == 0 || !g_beMportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beMportCapabilities == 0)
			return false;
		return g_beMportCapabilities->AcceptsAll(properties);
	}

	BePropertySet *m_properties;
	BePayload *m_payload;
};

inline void beMportCapabilitiesDestroy(void)
{
	if (g_beMportCapabilities != 0)
		delete g_beMportCapabilities;
	g_beMportCapabilities = 0;
}

/*
 * The plain media port's capabilities, made on first use: any port number and kind, raw data, no
 * data cap. 0 when they cannot be made.
 */
inline BePropertySet *beMportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beMportCapabilities == 0) {
		g_beMportCapabilities = new BePropertySet;
		if (g_beMportCapabilities == 0)
			return 0;
		if (!g_beMportCapabilities->Init()) {
			beMportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beMportCapabilities;
		do {
			if (capabilities == 0)
				break;
			number = new BeMportNoProperty;
			if (number == 0)
				break;
			if (!number->SetSupported() || !capabilities->Add(number)) {
				delete number;
				break;
			}
			kind = new BeMportKindProperty;
			if (kind == 0)
				break;
			if (!kind->SetSupported() || !capabilities->Add(kind)) {
				delete kind;
				break;
			}
			dataId = new BeAvDataIdProperty;
			if (dataId == 0)
				break;
			if (!dataId->Set(BE_AVDATAID_RAWDATA) || !capabilities->Add(dataId)) {
				delete dataId;
				break;
			}
			dataCap = new BeMportDataCapProperty;
			if (dataCap == 0)
				break;
			if (!dataCap->Set(0) || !capabilities->Add(dataCap)) {
				delete dataCap;
				break;
			}
			return g_beMportCapabilities;
		} while (0);
		beMportCapabilitiesDestroy();
		return 0;
	}
	return g_beMportCapabilities;
}

/* A plain media port; 0 while the port capabilities are not registered. */
inline BeMport *beMportCreate(void)
{
	BeMport *port;

	if (g_beMportCapabilities != 0)
		port = new BeMport;
	else
		port = 0;
	return port;
}

/* Hands message straight to component, from no port: commands once per serial. */
inline bool beComponentDeliver(BeComponent *component, BeMessage *message)
{
	bool result;

	if (message->GetId() >= BE_MESSAGE_COMMAND_MIN && message->GetId() <= BE_MESSAGE_COMMAND_MAX) {
		result = true;
		if (message->GetSerial() != component->m_lastSerial) {
			result = component->HandleCommand(message);
			component->m_lastSerial = message->GetSerial();
		}
	} else {
		result = component->HandleMessage(message, 0);
	}
	return result;
}

/* The data of BE_EVENT_PORT_TO_CONNECT: the new port and the kind of descriptor it carries. */
class BePortEventData {
public:
	BePortEventData()
	{
		port = 0;
		descKind = 0;
	}

	virtual ~BePortEventData() {}

	BePortBase *port;
	SceUInt32 descKind;
};

class BePortEvent : public BeEvent {
public:
	BePortEvent()
	{
		m_id = BE_EVENT_PORT_TO_CONNECT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BePortEventData m_data;
};

#endif
