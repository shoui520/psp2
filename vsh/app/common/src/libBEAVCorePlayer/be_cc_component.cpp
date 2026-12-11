/*
 * The closed-caption component: see be_cc_component.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_cc_component.h"
#include "be_codec_property.h"
#include "be_mport_property.h"

BePropertySet *g_beCcCapabilities;
BePropertySet *g_beMportCapabilities;

static BeAvComponent *beCcComponentCreate(int kind, BePropertySet *properties);

BeCcComponent::BeCcComponent()
{
	m_inPort = 0;
	m_opened = 0;
	m_buffer = 0;
}

bool BeCcComponent::Close()
{
	m_owner = 0;
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	m_owner = 0;
	if (m_buffer != 0) {
		m_buffer->Destroy();
		if (m_buffer != 0)
			delete m_buffer;
		m_buffer = 0;
	}
	return true;
}

BeCcComponent::~BeCcComponent()
{
	Close();
}

bool BeCcComponent::Open(BePropertySet *properties, BeEventListener *owner)
{
	if (owner == 0)
		return false;
	m_owner = owner;
	m_opened = 1;
	m_buffer = new BeCcDataBuffer;
	if (m_buffer != 0) {
		m_buffer->Create();
		m_buffer->m_listener = m_owner;
	}
	return true;
}

bool BeCcComponent::OnPayloadArrived(int count, BePortBase *port)
{
	return port == m_inPort || port == 0;
}

bool BeCcComponent::OnPayloadTaken(int count, BePortBase *port)
{
	return false;
}

bool BeCcComponent::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BePortBase *BeCcComponent::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeCcInPort *port;
	BeMportNoProperty *number;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	port = 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT && m_inPort == 0) {
		port = new BeCcInPort;
		if (port != 0) {
			if (!port->Open(this, properties)) {
				delete port;
				return 0;
			}
			number = new BeMportNoProperty;
			if (number != 0 && number->Set(0) && port->AddProperty(number)) {
				m_inPort = port;
			} else {
				delete port;
				port = 0;
				if (number != 0)
					delete number;
			}
		}
	}
	return port;
}

BePortBase *BeCcComponent::GetPort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *number;
	BePortBase *port = 0;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	number = properties->Find("mportno");
	if (number != 0 && kind->GetValueCount() == 1 && number->GetValueCount() == 1 &&
	    kind->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32 &&
	    number->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32 &&
	    kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT &&
	    number->GetValue(0)->value.uint32Value == 0) {
		port = m_inPort;
		if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
			return 0;
	}
	return port;
}

static inline void beMportCapabilitiesDestroy(void)
{
	if (g_beMportCapabilities != 0)
		delete g_beMportCapabilities;
	g_beMportCapabilities = 0;
}

/* Fills the component's capabilities: the closed-caption decoder id. */
static inline bool beCcCapabilitiesFill(void)
{
	BeClosedCaptionProperty *closedCaption;

	closedCaption = new BeClosedCaptionProperty;
	if (closedCaption == 0)
		return false;
	if (!closedCaption->SetSupported() || !g_beCcCapabilities->Add(closedCaption)) {
		delete closedCaption;
		return false;
	}
	return true;
}

BeComponentCreator beCcComponentRegister(void)
{
	if (g_beMportCapabilities == 0) {
		BePropertySet *capabilities;
		BeMportNoProperty *number;
		BeMportKindProperty *kind;
		BeAvDataIdProperty *dataId;
		BeMportDataCapProperty *dataCap;

		g_beMportCapabilities = new BePropertySet;
		if (g_beMportCapabilities == 0)
			return 0;
		if (!g_beMportCapabilities->Init()) {
			beMportCapabilitiesDestroy();
			return 0;
		}
		/* any port number and kind, raw data, no data cap */
		capabilities = g_beMportCapabilities;
		if (capabilities == 0) {
			beMportCapabilitiesDestroy();
			return 0;
		}
		number = new BeMportNoProperty;
		if (number == 0) {
			beMportCapabilitiesDestroy();
			return 0;
		}
		if (!number->SetSupported() || !capabilities->Add(number)) {
			delete number;
			beMportCapabilitiesDestroy();
			return 0;
		}
		kind = new BeMportKindProperty;
		if (kind == 0) {
			beMportCapabilitiesDestroy();
			return 0;
		}
		if (!kind->SetSupported() || !capabilities->Add(kind)) {
			delete kind;
			beMportCapabilitiesDestroy();
			return 0;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0) {
			beMportCapabilitiesDestroy();
			return 0;
		}
		if (!dataId->Set(BE_AVDATAID_RAWDATA) || !capabilities->Add(dataId)) {
			delete dataId;
			beMportCapabilitiesDestroy();
			return 0;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0) {
			beMportCapabilitiesDestroy();
			return 0;
		}
		if (!dataCap->Set(0) || !capabilities->Add(dataCap)) {
			delete dataCap;
			beMportCapabilitiesDestroy();
			return 0;
		}
	}
	if (g_beMportCapabilities == 0)
		return 0;
	if (g_beCcCapabilities == 0) {
		g_beCcCapabilities = new BePropertySet;
		if (g_beCcCapabilities == 0 || !g_beCcCapabilities->Init()) {
			if (g_beCcCapabilities != 0)
				delete g_beCcCapabilities;
			if (g_beMportCapabilities != 0) {
				delete g_beMportCapabilities;
				g_beMportCapabilities = 0;
			}
			return 0;
		}
		if (!beCcCapabilitiesFill()) {
			if (g_beCcCapabilities != 0)
				delete g_beCcCapabilities;
			g_beCcCapabilities = 0;
			if (g_beMportCapabilities != 0) {
				delete g_beMportCapabilities;
				g_beMportCapabilities = 0;
			}
		}
	}
	if (beComponentRegister(BE_KIND_CLOSED_CAPTION, beCcComponentCreate, g_beCcCapabilities) == true)
		return beCcComponentCreate;
	return 0;
}

void beCcComponentUnregister(void)
{
	beComponentUnregister(BE_KIND_CLOSED_CAPTION);
	if (g_beCcCapabilities != 0) {
		delete g_beCcCapabilities;
		g_beCcCapabilities = 0;
	}
	if (g_beMportCapabilities != 0) {
		delete g_beMportCapabilities;
		g_beMportCapabilities = 0;
	}
}

bool BeCcComponent::HandleMessage(BeMessage *message, BePortBase *port)
{
	BeCcDataMessage *data = static_cast<BeCcDataMessage *>(message);
	uint16_t id;

	if (message == 0)
		return false;
	switch (message->GetId()) {
	case BE_CC_MESSAGE_DELIVER:
		m_buffer->Deliver(this, data->m_request.number, data->m_request.age);
		return true;
	case BE_CC_MESSAGE_PUSH:
		m_buffer->Push(data->m_request.data, (uint8_t)data->m_request.size);
		id = m_buffer->GetLastId();
		data->m_request.number = id;
		return id != 0;
	default:
		return false;
	}
}

bool BeCcComponent::HandleCommand(BeMessage *message)
{
	return message != 0;
}

static BeAvComponent *beCcComponentCreate(int kind, BePropertySet *properties)
{
	if (g_beCcCapabilities != 0 && kind == BE_KIND_CLOSED_CAPTION &&
	    g_beCcCapabilities->AcceptsAll(properties))
		return new BeCcComponent;
	return 0;
}
