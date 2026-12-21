/*
 * The AU manager component: see be_auman.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_auman.h"
#include "be_auman_property.h"
#include "be_au_ticket.h"
#include "be_mport_property.h"
#include "be_stream_kind.h"

BePropertySet *g_beAumanCapabilities;
BePropertySet *g_beAumanInportCapabilities;
BePropertySet *g_beAumanOutportCapabilities;

static BeAvComponent *beAumanCreate(int kind, BePropertySet *properties);
static int beAumanThreadEntry(SceSize argSize, void *argBlock);

/* time ticks at timescale a second, in milliseconds */
static inline SceUInt64 beAuTimeToMs(SceUInt64 time, SceUInt32 timescale)
{
	return time / timescale * 1000 + time % timescale * 1000 / timescale;
}

BeAuman::BeAuman()
{
	m_inPort = 0;
	m_thread = 0;
	m_mutex = 0;
	m_flags = 0;
	m_speed = BE_AUMAN_SPEED_NORMAL;
	m_seekMode = 0;
	m_seekTime = -1;
	m_feeding = false;
	m_ticketPending = false;
	m_kind = BE_KIND_AUMAN;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAuman::Close()
{
	BeAuTicketTable *table;

	if (m_thread != 0) {
		m_flags = 0;
		m_mutex->Lock();
		m_mutex->Unlock();
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	m_streams.Term(true);
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	m_owner = 0;
	m_speed = BE_AUMAN_SPEED_NORMAL;
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	table = beAuTicketTableGet();
	if (table != 0)
		table->RemoveByOwner(this);
	m_ticketPending = false;
	return true;
}

BeAuman::~BeAuman()
{
	Close();
}

bool BeAuman::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *priorityProperty;
	BeProperty *stackSizeProperty;
	int priority;
	SceSize stackSize;

	if (g_beAumanCapabilities == 0 || !g_beAumanCapabilities->AcceptsAll(properties))
		return false;
	if (owner == 0 || m_properties != 0)
		return false;
	m_inPort = 0;
	m_properties = new BePropertySet;
	if (m_properties == 0)
		return false;
	if (!m_properties->Init()) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	if (!properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create(BE_AUMAN_COND_COUNT) < 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	if (!m_streams.Init(BE_AUMAN_STREAM_GROWTH, BeAuManStream::Delete)) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	priorityProperty = properties->Find("thread-prio");
	stackSizeProperty = properties->Find("thread-stacksize");
	priority = BE_AUMAN_THREAD_PRIORITY;
	stackSize = BE_AUMAN_THREAD_STACK_SIZE;
	if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
		priority = priorityProperty->GetValue(0)->value.int32Value;
	if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
		stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
	m_flags = BE_AUMAN_RUNNING;
	m_thread = beOsThreadCreate("SceBeAuManThread", beAumanThreadEntry, this, stackSize);
	if (m_thread < 0) {
		m_streams.Term(true);
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		m_thread = 0;
		m_flags = 0;
		return false;
	}
	beOsSetThreadPriority(m_thread, priority);
	m_owner = owner;
	m_ticketPending = false;
	m_speed = BE_AUMAN_SPEED_NORMAL;
	return true;
}

bool BeAuman::OnPayloadArrived(int count, BePortBase *port)
{
	return port == m_inPort || port == 0;
}

bool BeAuman::OnPayloadTaken(int count, BePortBase *port)
{
	int index;

	if (port == 0)
		return true;
	for (index = 0; index < m_streams.Count(); index++) {
		if (m_streams.Get(index) != 0 && m_streams.Get(index)->m_port == port)
			return true;
	}
	return false;
}

bool BeAuman::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BeAuManOutPort::BeAuManOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAuManInPort::BeAuManInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePortBase *BeAuman::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *idProperty;
	BeProperty *streamKindProperty;
	BeMportNoProperty *number;
	BeAuManStream *stream;
	BePortBase *port;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	port = 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
		if (m_inPort != 0)
			return port;
		port = new BeAuManInPort;
		if (port == 0)
			return port;
		if (!port->Open(this, properties)) {
			delete port;
			return 0;
		}
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(0) && static_cast<BeAuManInPort *>(port)->AddProperty(number)) {
			m_inPort = static_cast<BeAuManInPort *>(port);
		} else {
			delete port;
			port = 0;
			if (number != 0)
				delete number;
		}
		return port;
	}
	port = new BeAuManOutPort;
	if (port == 0)
		return port;
	if (!port->Open(this, properties)) {
		delete port;
		return 0;
	}
	number = 0;
	idProperty = properties->Find("auman-outport-id");
	streamKindProperty = properties->Find("auman-outport-streamkind");
	stream = new BeAuManStream;
	if (idProperty != 0 && idProperty->GetValue(0) != 0 && streamKindProperty != 0 &&
	    streamKindProperty->GetValue(0) != 0) {
		if (stream == 0) {
			delete port;
			port = 0;
			if (number != 0)
				delete number;
			return port;
		}
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(m_streams.Count()) && static_cast<BeAuManOutPort *>(port)->AddProperty(number)) {
			stream->m_info.id = idProperty->GetValue(0)->value.int32Value;
			stream->m_info.kind = streamKindProperty->GetValue(0)->value.int32Value;
			stream->m_port = port;
			if (m_streams.Add(stream))
				return port;
			delete stream;
			if (port != 0) {
				delete port;
				port = 0;
			}
			delete number;
			return port;
		}
	}
	if (stream != 0)
		delete stream;
	delete port;
	port = 0;
	if (number != 0)
		delete number;
	return port;
}

BePortBase *BeAuman::GetPort(BePropertySet *properties)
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
	if (number == 0 || kind->GetValueCount() != 1 || number->GetValueCount() != 1 ||
	    kind->GetValue(0)->type != BE_PROPERTY_TYPE_UINT32 ||
	    number->GetValue(0)->type != BE_PROPERTY_TYPE_UINT32)
		return 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
		port = m_inPort;
		if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
			return 0;
	} else if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_OUTPUT) {
		if (m_streams.Get(number->GetValue(0)->value.uint32Value) != 0) {
			port = m_streams.Get(number->GetValue(0)->value.uint32Value)->m_port;
			if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
				return 0;
		}
	}
	return port;
}

static inline void beAumanInportCapabilitiesDestroy(void)
{
	if (g_beAumanInportCapabilities != 0) {
		delete g_beAumanInportCapabilities;
		g_beAumanInportCapabilities = 0;
	}
}

static inline void beAumanOutportCapabilitiesDestroy(void)
{
	if (g_beAumanOutportCapabilities != 0) {
		delete g_beAumanOutportCapabilities;
		g_beAumanOutportCapabilities = 0;
	}
}

/*
 * The input port's capabilities, made on first use: any port number and kind, AV streams,
 * no data cap.
 */
static inline BePropertySet *beAumanInportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beAumanInportCapabilities == 0) {
		g_beAumanInportCapabilities = new BePropertySet;
		if (g_beAumanInportCapabilities == 0)
			return 0;
		if (!g_beAumanInportCapabilities->Init()) {
			beAumanInportCapabilitiesDestroy();
			return 0;
		}
		/* any port number and kind, AV streams, no data cap */
		capabilities = g_beAumanInportCapabilities;
		if (capabilities == 0)
			return 0;
		number = new BeMportNoProperty;
		if (number == 0 || !number->SetSupported() || !capabilities->Add(number)) {
			if (number != 0)
				delete number;
			beAumanInportCapabilitiesDestroy();
			return 0;
		}
		kind = new BeMportKindProperty;
		if (kind == 0 || !kind->SetSupported() || !capabilities->Add(kind)) {
			if (kind != 0)
				delete kind;
			beAumanInportCapabilitiesDestroy();
			return 0;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0 || !dataId->Set(BE_AVDATAID_AVSTREAM) || !capabilities->Add(dataId)) {
			if (dataId != 0)
				delete dataId;
			beAumanInportCapabilitiesDestroy();
			return 0;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0 || !dataCap->Set(0) || !capabilities->Add(dataCap)) {
			if (dataCap != 0)
				delete dataCap;
			beAumanInportCapabilitiesDestroy();
			return 0;
		}
	}
	return g_beAumanInportCapabilities;
}

/*
 * The output ports' capabilities, made on first use: any port number, kind, stream id and
 * stream kind; ES streams, no data cap.
 */
static inline BePropertySet *beAumanOutportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BeAumanOutportIdProperty *outportId;
	BeAumanOutportStreamKindProperty *outportStreamKind;

	if (g_beAumanOutportCapabilities == 0) {
		g_beAumanOutportCapabilities = new BePropertySet;
		if (g_beAumanOutportCapabilities == 0)
			return 0;
		if (!g_beAumanOutportCapabilities->Init()) {
			beAumanOutportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beAumanOutportCapabilities;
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
			if (!dataId->Set(BE_AVDATAID_ESSTREAM) || !capabilities->Add(dataId)) {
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
			outportId = new BeAumanOutportIdProperty;
			if (outportId != 0 && outportId->SetSupported() &&
			    g_beAumanOutportCapabilities->Add(outportId)) {
				outportStreamKind = new BeAumanOutportStreamKindProperty;
				if (outportStreamKind != 0 && outportStreamKind->SetSupported() &&
				    g_beAumanOutportCapabilities->Add(outportStreamKind))
					return g_beAumanOutportCapabilities;
			}
			beAumanOutportCapabilitiesDestroy();
			return 0;
		} while (0);
		beAumanOutportCapabilitiesDestroy();
		return 0;
	}
	return g_beAumanOutportCapabilities;
}

BeComponentCreator beAumanRegister(void)
{
	BeComponentCreator creator;
	BeProperty *property;

	if (beAumanInportCapabilitiesGet() == 0)
		return 0;
	creator = 0;
	if (beAumanOutportCapabilitiesGet() == 0) {
		beAumanInportCapabilitiesDestroy();
		return creator;
	}
	if (g_beAumanCapabilities == 0) {
		g_beAumanCapabilities = new BePropertySet;
		if (g_beAumanCapabilities == 0 || !g_beAumanCapabilities->Init()) {
			if (g_beAumanCapabilities != 0)
				delete g_beAumanCapabilities;
			g_beAumanCapabilities = 0;
			beAumanInportCapabilitiesDestroy();
			beAumanOutportCapabilitiesDestroy();
		} else {
			BePropertyValue priorities[2];
			BePropertyValue stackSizes[2];

			/* thread priority and stack size ranges and the AU policies */
			do {
				property = new BeThreadPrioProperty;
				if (property == 0)
					break;
				priorities[0].type = BE_PROPERTY_TYPE_INT32;
				priorities[0].value.int32Value = 191;
				priorities[1].type = BE_PROPERTY_TYPE_INT32;
				priorities[1].value.int32Value = 1;
				if (!property->Set("thread-prio", BE_PROPERTY_KIND_RANGE_REVERSED,
						   priorities, 2) ||
				    !g_beAumanCapabilities->Add(property))
					break;
				property = new BeThreadStackSizeProperty;
				if (property == 0)
					break;
				stackSizes[0].type = BE_PROPERTY_TYPE_UINT32;
				stackSizes[0].value.uint32Value = 0x2000;
				stackSizes[1].type = BE_PROPERTY_TYPE_UINT32;
				stackSizes[1].value.uint32Value = 0x40000;
				if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_RANGE, stackSizes, 2) ||
				    !g_beAumanCapabilities->Add(property))
					break;
				property = new BeAumanPolicyAuAccumulateProperty;
				if (property == 0 ||
				    !static_cast<BeAumanPolicyAuAccumulateProperty *>(property)->SetSupported() ||
				    !g_beAumanCapabilities->Add(property))
					break;
				property = new BeAumanPolicyAuAccumulateTimeGapProperty;
				if (property == 0 ||
				    !static_cast<BeAumanPolicyAuAccumulateTimeGapProperty *>(property)->SetSupported() ||
				    !g_beAumanCapabilities->Add(property))
					break;
				property = new BeAumanPolicyAuBufferingProperty;
				if (property == 0 ||
				    !static_cast<BeAumanPolicyAuBufferingProperty *>(property)->SetSupported() ||
				    !g_beAumanCapabilities->Add(property))
					break;
				property = new BeAumanPolicyAuBufferingValProperty;
				if (property == 0 ||
				    !static_cast<BeAumanPolicyAuBufferingValProperty *>(property)->SetSupported() ||
				    !g_beAumanCapabilities->Add(property))
					break;
				if (beComponentRegister(BE_KIND_AUMAN, beAumanCreate, g_beAumanCapabilities) == true)
					return beAumanCreate;
				return creator;
			} while (0);
			if (property != 0)
				delete property;
			if (g_beAumanCapabilities != 0)
				delete g_beAumanCapabilities;
			g_beAumanCapabilities = 0;
			beAumanInportCapabilitiesDestroy();
			beAumanOutportCapabilitiesDestroy();
		}
	}
	return creator;
}

void beAumanUnregister(void)
{
	beComponentUnregister(BE_KIND_AUMAN);
	if (g_beAumanCapabilities != 0) {
		delete g_beAumanCapabilities;
		g_beAumanCapabilities = 0;
	}
	if (g_beAumanInportCapabilities != 0) {
		delete g_beAumanInportCapabilities;
		g_beAumanInportCapabilities = 0;
	}
	if (g_beAumanOutportCapabilities != 0) {
		delete g_beAumanOutportCapabilities;
		g_beAumanOutportCapabilities = 0;
	}
}

bool BeAuman::AddTicket(BeAuTicketMessage *message)
{
	BeAuTicketTable *table;

	if (message == 0 || m_ticketPending)
		return false;
	table = beAuTicketTableGet();
	if (table == 0 || !table->Add(message->m_ticket.request, this, &message->m_ticket.ticketId))
		return false;
	m_ticketPending = true;
	return true;
}

bool BeAuman::SetPluginParam(BeAuManPluginParamMessage *message)
{
	BeAuManStream *stream;
	int index;
	int id;

	if (message == 0)
		return false;
	id = message->m_param.streamId;
	m_mutex->Lock();
	for (index = 0; index < m_streams.Count(); index++) {
		stream = m_streams.Get(index);
		if (stream != 0 && stream->m_info.id == id && stream->m_plugin != 0) {
			BePluginParam param;

			param.streamKind = stream->m_info.kind;
			param.tag = message->m_param.param.tag;
			param.data = message->m_param.param.data;
			param.size = message->m_param.param.size;
			stream->m_plugin->SetParam(&param);
			m_mutex->Unlock();
			return true;
		}
	}
	m_mutex->Unlock();
	return false;
}

bool BeAuman::RemoveStream(BeAuManRemoveStreamMessage *message)
{
	BeAuManStream *stream;
	BeComponent *component;
	int index;
	int id;

	if (message != 0) {
		id = message->m_removal.streamId;
		m_mutex->Lock();
		for (index = 0; index < m_streams.Count(); index++) {
			stream = m_streams.Get(index);
			if (stream != 0 && stream->m_info.id == id && stream->m_port->m_peer != 0) {
				component = stream->m_port->m_peer->m_component;
				if (component != 0) {
					message->m_removal.component = component;
					m_streams.Remove(stream, false);
					if (stream->m_port != 0) {
						delete stream->m_port;
						stream->m_port = 0;
					}
					if (stream->m_plugin != 0) {
						delete stream->m_plugin;
						stream->m_plugin = 0;
					}
					delete stream;
					m_mutex->Unlock();
					return true;
				}
			}
		}
		m_mutex->Unlock();
	}
	return false;
}

bool BeAuman::Feed(int index)
{
	BeFeedMessage message(true);
	BeAuManStream *stream;
	int count;

	if (index != -1 && m_feeding) {
		if (index < 0 || index >= m_streams.Count())
			return false;
		stream = m_streams.Get(index);
		if (stream != 0 && stream->m_port != 0)
			BePortBase::SendThrough(stream->m_port, &message);
	} else {
		for (count = 0; count < m_streams.Count(); count++) {
			stream = m_streams.Get(count);
			if (stream != 0 && stream->m_port != 0)
				BePortBase::SendThrough(stream->m_port, &message);
		}
		m_feeding = true;
	}
	return true;
}

bool BeAuman::AddStream(BeAuManAddStreamMessage *message)
{
	BeAuManStreamSpec *spec;
	BeAuManPluginParam *source;
	BePropertySet *properties;
	BeAuManStream *stream;
	BeMportKindProperty *mportKind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BeAumanOutportIdProperty *outportId;
	BeAumanOutportStreamKindProperty *outportStreamKind;
	BeProperty *property;
	BeProperty *number;
	BePortBase *port;
	BePluginParam param;
	int index;
	int found;
	uint16_t id;
	int kind;

	do {
		if (message == 0)
			break;
		spec = &message->m_spec;
		m_mutex->Lock();
		stream = 0;
		found = false;
		for (index = 0; index < m_streams.Count(); index++) {
			stream = m_streams.Get(index);
			if (stream != 0 && stream->m_info.id == spec->id) {
				found = true;
				break;
			}
		}
		m_mutex->Unlock();
		if (found)
			break;
		properties = new BePropertySet;
		BePortEvent event;
		if (properties == 0 || !properties->Init())
			break;
		id = spec->id;
		kind = spec->kind;
		mportKind = new BeMportKindProperty;
		property = mportKind;
		if (mportKind == 0)
			break;
		if (!mportKind->Set(BE_MPORT_KIND_OUTPUT) || !properties->Add(property)) {
			delete property;
			break;
		}
		dataId = new BeAvDataIdProperty;
		property = dataId;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_ESSTREAM) || !properties->Add(property)) {
			delete property;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		property = dataCap;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(property)) {
			delete property;
			break;
		}
		outportId = new BeAumanOutportIdProperty;
		property = outportId;
		if (outportId != 0 && outportId->Set(id) && properties->Add(property)) {
			outportStreamKind = new BeAumanOutportStreamKindProperty;
			property = outportStreamKind;
			if (outportStreamKind != 0 && outportStreamKind->Set(kind) && properties->Add(property)) {
				port = CreatePort(properties);
				if (port == 0)
					break;
				number = port->GetProperties()->Find("mportno");
				index = -1;
				if (number != 0) {
					index = number->GetValue(0)->value.uint32Value;
					stream = m_streams.Get(index);
				}
				if (stream == 0)
					break;
				stream->m_info.id = spec->id;
				stream->m_info.kind = spec->kind;
				stream->m_info.pluginTag = spec->pluginTag;
				stream->m_info.enabled = spec->enabled;
				stream->m_plugin = beCreatePlugin(spec->kind, spec->pluginTag);
				if (stream->m_plugin == 0)
					break;
				param.streamKind = spec->kind;
				source = spec;
				param.tag = source->tag;
				source = spec;
				param.data = source->data;
				source = spec;
				param.size = source->size;
				stream->m_plugin->SetParam(&param);
				event.m_data.port = port;
				event.m_data.descKind = BE_DESC_KIND_AU;
				beComponentSendEvent(this, &event);
				BeCommandMessage play(BE_COMMAND_PLAY);
				BePortBase::SendThrough(port, &play);
				m_mutex->Lock();
				Feed(index);
				m_mutex->Unlock();
				return true;
			}
		}
		if (property != 0)
			delete property;
	} while (0);
	return false;
}

bool BeAuman::HandleMessage(BeMessage *message, BePortBase *port)
{
	bool result;

	if (message == 0)
		return false;
	result = true;
	switch (message->GetId()) {
	case BE_MESSAGE_AU_TICKET:
		result = AddTicket(static_cast<BeAuTicketMessage *>(message));
		break;
	case BE_AUMAN_MESSAGE_ADD_STREAM:
		result = AddStream(static_cast<BeAuManAddStreamMessage *>(message));
		break;
	case BE_AUMAN_MESSAGE_SET_PLUGIN_PARAM:
		result = SetPluginParam(static_cast<BeAuManPluginParamMessage *>(message));
		break;
	case BE_AUMAN_MESSAGE_GET_STREAMS: {
		BeAuManGetStreamsMessage *streams = static_cast<BeAuManGetStreamsMessage *>(message);
		BeAuManStream *stream;
		int index;
		int filled;

		m_mutex->Lock();
		filled = 0;
		for (index = 0; index < m_streams.Count() && filled < streams->m_list.capacity; index++) {
			stream = m_streams.Get(index);
			if (stream != 0) {
				streams->m_list.specs[filled].id = stream->m_info.id;
				streams->m_list.specs[filled].kind = stream->m_info.kind;
				streams->m_list.specs[filled].pluginTag = stream->m_info.pluginTag;
				filled++;
			}
		}
		m_mutex->Unlock();
		break;
	}
	case BE_AUMAN_MESSAGE_GET_STREAM_COUNT:
		static_cast<BeAuManStreamCountMessage *>(message)->m_result.count = m_streams.Count();
		break;
	case BE_AUMAN_MESSAGE_REMOVE_STREAM:
		result = RemoveStream(static_cast<BeAuManRemoveStreamMessage *>(message));
		break;
	default:
		result = false;
		break;
	}
	return result;
}

bool BeAuman::HandleCommand(BeMessage *message)
{
	BeAuManStream *stream;
	bool result;
	int index;
	int id;

	do {
		if (message == 0)
			break;
		result = true;
		id = message->GetId();
		switch (id) {
		case BE_COMMAND_PLAY:
			if (m_mutex != 0) {
				if ((m_flags & BE_AUMAN_PLAYING) == 0) {
					m_mutex->Lock();
					m_flags |= BE_AUMAN_COMMAND | BE_AUMAN_PLAY_REQUEST;
					m_mutex->Unlock();
				}
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_PREPARE:
			break;
		case BE_COMMAND_DISCARD:
			if (m_mutex == 0)
				result = false;
			break;
		case BE_COMMAND_PAUSE:
			if (m_mutex != 0) {
				if ((m_flags & BE_AUMAN_PLAYING) != 0) {
					m_mutex->Lock();
					m_flags = (m_flags | BE_AUMAN_COMMAND | BE_AUMAN_PAUSE_REQUEST) & ~BE_AUMAN_PLAYING;
					m_mutex->Unlock();
				}
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_SEEK:
			if (m_mutex != 0) {
				BeSeekMessage *seek = static_cast<BeSeekMessage *>(message);

				m_mutex->Lock();
				if (seek->m_seek.fields & BE_SEEK_HAS_MODE)
					m_seekMode = seek->m_seek.mode;
				if (seek->m_seek.fields & BE_SEEK_HAS_TIME)
					m_seekTime = (SceInt64)seek->m_seek.timeMs * 1000;
				m_flags |= BE_AUMAN_COMMAND | BE_AUMAN_SEEK_REQUEST;
				m_mutex->Unlock();
			}
			/* fall through */
		case BE_COMMAND_FLUSH:
			if (m_mutex != 0) {
				m_mutex->Lock();
				m_flags |= BE_AUMAN_COMMAND | BE_AUMAN_FLUSH_REQUEST;
				m_mutex->Unlock();
			} else {
				result = false;
			}
			break;
		default:
			break;
		}
		for (index = 0; index < m_streams.Count(); index++) {
			if (m_streams.Get(index) != 0 && m_streams.Get(index)->m_port != 0 &&
			    m_streams.Get(index)->m_port->m_peer != 0 && result) {
				stream = m_streams.Get(index);
				result = BePortBase::SendThrough(stream->m_port, message->AddRef());
			}
		}
		switch (id) {
		case BE_COMMAND_PLAY:
			break;
		case BE_COMMAND_PAUSE:
			if (m_mutex != 0) {
				m_mutex->Lock();
				if (m_flags & BE_AUMAN_PAUSE_REQUEST)
					m_mutex->Wait(BE_AUMAN_COND_PAUSED, 0);
				m_mutex->Unlock();
			}
			break;
		case BE_COMMAND_PREPARE:
		case BE_COMMAND_DISCARD:
			break;
		case BE_COMMAND_FLUSH:
		case BE_COMMAND_SEEK:
			if (m_mutex != 0) {
				m_mutex->Lock();
				if (m_flags & BE_AUMAN_END)
					m_flags &= ~BE_AUMAN_END;
				if (m_flags & BE_AUMAN_FLUSH_REQUEST)
					m_mutex->Wait(BE_AUMAN_COND_FLUSHED, 0);
				m_flags |= BE_AUMAN_DISCARD_REQUEST;
				m_mutex->Unlock();
			} else {
				result = false;
			}
			break;
		default:
			break;
		}
		return result;
	} while (0);
	return false;
}

static BeAvComponent *beAumanCreate(int kind, BePropertySet *properties)
{
	if (g_beAumanCapabilities != 0 && kind == BE_KIND_AUMAN &&
	    g_beAumanCapabilities->AcceptsAll(properties))
		return new BeAuman;
	return 0;
}

bool BeAuman::Stop()
{
	BeFeedMessage message(false);
	BeAuManStream *stream;
	int index;

	if (m_feeding) {
		for (index = 0; index < m_streams.Count(); index++) {
			stream = m_streams.Get(index);
			if (stream != 0 && stream->m_port != 0)
				BePortBase::SendThrough(stream->m_port, &message);
		}
		m_feeding = false;
	}
	return true;
}

void BeAuman::Run()
{
	BeAuTimes reference;
	BeAuTicketTable *table;
	BeAuManStream *stream;
	SceUInt32 flags;
	SceUInt32 accumulate;
	SceUInt32 timeGap;
	SceUInt32 buffering;
	SceUInt32 bufferingValue;
	SceUInt32 shortest;
	SceUInt32 total;
	int pulled;
	int enabled;
	int index;

	reference.dts = -1;
	reference.pts = -1;
	reference.invalidTime = -1;
	pulled = 0;
	while (m_flags & BE_AUMAN_RUNNING) {
		if (m_flags & BE_AUMAN_COMMAND) {
			bool flushed = false;

			m_mutex->Lock();
			flags = m_flags;
			if (flags & BE_AUMAN_PLAY_REQUEST) {
				m_flags = (flags & ~BE_AUMAN_PLAY_REQUEST) | BE_AUMAN_PLAYING;
				Feed(-1);
				flags = m_flags;
			}
			if (flags & BE_AUMAN_DISCARD_REQUEST) {
				m_flags = flags & ~BE_AUMAN_DISCARD_REQUEST;
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_streams.Count() > 0) {
					for (index = 0; index < m_streams.Count(); index++) {
						if (m_streams.Get(index) != 0 && m_streams.Get(index)->m_port != 0)
							m_streams.Get(index)->m_port->DropPayload();
					}
				}
				if (m_ticketPending) {
					table = beAuTicketTableGet();
					m_ticketPending = false;
					if (table != 0)
						table->RemoveByOwner(this);
				}
				Feed(-1);
				flags = m_flags;
			}
			if (flags & BE_AUMAN_FLUSH_REQUEST) {
				m_flags = flags & ~(BE_AUMAN_FLUSH_REQUEST | BE_AUMAN_SEEK_REQUEST);
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_streams.Count() > 0) {
					for (index = 0; index < m_streams.Count(); index++) {
						if (m_streams.Get(index) != 0 && m_streams.Get(index)->m_port != 0)
							m_streams.Get(index)->m_port->DropPayload();
					}
				}
				if (m_ticketPending) {
					table = beAuTicketTableGet();
					m_ticketPending = false;
					if (table != 0)
						table->RemoveByOwner(this);
				}
				m_mutex->Signal(BE_AUMAN_COND_FLUSHED);
				Feed(-1);
				flags = m_flags;
				flushed = true;
			}
			if (flags & BE_AUMAN_PAUSE_REQUEST) {
				m_flags = flags & ~(BE_AUMAN_PAUSE_REQUEST | BE_AUMAN_PLAYING);
				m_mutex->Signal(BE_AUMAN_COND_PAUSED);
			}
			if (!flushed)
				m_flags &= ~BE_AUMAN_COMMAND;
			m_mutex->Unlock();
		}
		beOsSleepMs(1);
		flags = m_flags;
		if ((flags & BE_AUMAN_PLAYING) != 0 && (flags & BE_AUMAN_COMMAND) == 0) {
			BeProperty *accumulateProperty;
			BeProperty *timeGapProperty;
			BeProperty *bufferingProperty;
			BeProperty *bufferingValueProperty;
			int absSpeed;

			m_mutex->Lock();
			enabled = 0;
			for (index = 0; index < m_streams.Count() && (m_flags & BE_AUMAN_COMMAND) == 0; index++) {
				stream = m_streams.Get(index);
				if (stream != 0 && stream->m_info.enabled)
					enabled++;
			}
			m_mutex->Unlock();
			if (m_flags & BE_AUMAN_COMMAND)
				continue;
			if (enabled > pulled || enabled <= 0)
				beOsSleepMs(10);
			else
				beOsSleepMs(1);
			pulled = 0;
			if (m_properties == 0) {
				beOsSleepMs(10);
				continue;
			}
			accumulateProperty = m_properties->Find("auman-policy-au-accumulate");
			timeGapProperty = m_properties->Find("auman-policy-au-accumulate-time-gap");
			bufferingProperty = m_properties->Find("auman-policy-au-buffering");
			bufferingValueProperty = m_properties->Find("auman-policy-au-buffering-val");
			accumulate = 0;
			bufferingValue = 30;
			if (accumulateProperty != 0 && accumulateProperty->GetValue(0) != 0)
				accumulate = accumulateProperty->GetValue(0)->value.uint32Value;
			timeGap = 1;
			if (timeGapProperty != 0 && timeGapProperty->GetValue(0) != 0)
				timeGap = timeGapProperty->GetValue(0)->value.uint32Value;
			buffering = 1;
			if (bufferingProperty != 0 && bufferingProperty->GetValue(0) != 0)
				buffering = bufferingProperty->GetValue(0)->value.uint32Value;
			if (bufferingValueProperty != 0 && bufferingValueProperty->GetValue(0) != 0)
				bufferingValue = bufferingValueProperty->GetValue(0)->value.uint32Value;
			reference.dts = -1;
			reference.pts = -1;
			reference.invalidTime = -1;
			if (accumulate == 0) {
				/* Takes each stream's buffer report; the reference is the stream furthest behind. */
				m_mutex->Lock();
				for (index = 0; index < m_streams.Count() && (m_flags & BE_AUMAN_COMMAND) == 0; index++) {
					stream = m_streams.Get(index);
					if (stream == 0 || !stream->m_info.enabled)
						continue;
					BeBufferQueryMessage query;
					if (!BePortBase::SendThrough(stream->m_port, &query))
						continue;
					if (query.m_status.times.invalidTime != query.m_status.times.pts) {
						bool behind = true;
						bool wrapped = false;
						SceUInt64 last = stream->m_times.pts;

						if (stream->m_times.invalidTime != last) {
							SceUInt64 half = 1ULL << (stream->m_times.ptsBits - 1);
							SceUInt64 next = query.m_status.times.pts;

							if ((m_speed >= 0 && last > next && last - next > half) ||
							    (m_speed < 0 && next > last && next - last > half))
								wrapped = true;
						}
						if (reference.invalidTime != reference.pts) {
							SceUInt64 referenceMs = beAuTimeToMs(reference.pts, reference.timescale);
							SceUInt64 nextMs = beAuTimeToMs(query.m_status.times.pts,
											query.m_status.times.timescale);
							SceUInt64 halfMs = beAuTimeToMs(1ULL << (query.m_status.times.ptsBits - 1),
											query.m_status.times.timescale);

							if (wrapped)
								nextMs += 2 * halfMs;
							if (nextMs >= referenceMs) {
								if (nextMs <= referenceMs || nextMs - referenceMs >= halfMs || m_speed >= 0)
									behind = false;
							} else if (referenceMs - nextMs >= halfMs || m_speed < 0) {
								behind = false;
							}
						}
						if (behind)
							g_beClibMemcpy(&reference, &stream->m_times, sizeof(reference));
					}
					stream->m_bufferedDuration = query.m_status.duration;
					stream->m_bufferedCount = query.m_status.count;
					g_beClibMemcpy(&stream->m_times, &query.m_status.times, sizeof(stream->m_times));
				}
				m_mutex->Unlock();
			}
			if (m_flags & BE_AUMAN_COMMAND)
				continue;
			shortest = 0xffffffff;
			total = 0;
			if (m_inPort != 0) {
				m_mutex->Lock();
				for (index = 0; index < m_streams.Count() && (m_flags & BE_AUMAN_COMMAND) == 0; index++) {
					bool send;
					int speed;

					stream = m_streams.Get(index);
					if (stream != 0 && stream->m_info.enabled) {
						if (m_speed > BE_AUMAN_SPEED_NORMAL &&
						    (stream->m_info.kind <= 0 || stream->m_info.kind > 4) &&
						    (g_beIsSourceStreamKind == 0 || !g_beIsSourceStreamKind(stream->m_info.kind))) {
							pulled++;
							continue;
						}
						absSpeed = g_beClibAbs(m_speed);
						flags = m_flags;
						send = true;
						speed = m_speed;
						if (accumulate == 0 && stream->m_times.invalidTime != stream->m_times.pts &&
						    reference.invalidTime != reference.pts) {
							SceUInt64 referenceMs = beAuTimeToMs(reference.pts, reference.timescale);
							SceUInt32 timescale = stream->m_times.timescale;
							SceUInt64 streamMs = beAuTimeToMs(stream->m_times.pts, timescale);
							SceUInt64 rangeMs;
							SceUInt64 ahead;
							SceUInt64 behind;

							if (stream->m_times.ptsBits >= 64)
								rangeMs = beAuTimeToMs(0xffffffffffffffffULL, timescale) + 1000 / timescale;
							else
								rangeMs = beAuTimeToMs(1ULL << stream->m_times.ptsBits, timescale);
							if (speed < 0) {
								ahead = streamMs > referenceMs ? referenceMs + rangeMs : referenceMs;
								behind = streamMs;
							} else {
								ahead = streamMs < referenceMs ? streamMs + rangeMs : streamMs;
								behind = referenceMs;
							}
							send = true;
							if (ahead - behind > (SceUInt32)(10 * timeGap * absSpeed))
								send = false;
						}
						if ((flags & BE_AUMAN_COMMAND) == 0 && send && stream->m_plugin != 0) {
							BeAuManAuRequestMessage request;
							BePayload *payload;
							BeAuManInPort *port;

							request.m_au.streamId = stream->m_info.id;
							payload = 0;
							request.m_au.streamKind = stream->m_info.kind;
							m_mutex->Unlock();
							port = m_inPort;
							if (!port->m_paused && port->Pull(&payload, &request)) {
								BeComponentLink *end = 0;
								bool taken = false;

								m_mutex->Lock();
								if (payload != 0) {
									BePluginInput input;

									input.data = (const uint8_t *)payload->m_data;
									input.size = payload->m_size;
									input.hasTimes = request.m_au.hasTimes;
									input.port = stream->m_port;
									input.streamId = stream->m_info.id;
									g_beClibMemcpy(&input.times, &request.m_au.times, sizeof(input.times));
									input.hasSequence = false;
									input.sequence = -1;
									if (m_ticketPending) {
										BeAuTicket *ticket = 0;

										table = beAuTicketTableGet();
										if (table != 0)
											ticket = table->FindByState(BE_AU_TICKET_PENDING);
										m_ticketPending = false;
										input.hasSequence = true;
										if (ticket != 0) {
											input.sequence = ticket->id;
											ticket->state = BE_AU_TICKET_USED;
										}
									}
									if (payload->m_links != 0)
										end = payload->m_links->FindByKind(BE_DESC_KIND_END);
									if (input.data != 0) {
										m_mutex->Unlock();
										if ((m_flags & BE_AUMAN_COMMAND) == 0 &&
										    stream->m_plugin->Run(&input)) {
											taken = true;
											pulled++;
										}
										m_mutex->Lock();
									}
								}
								m_mutex->Unlock();
								if (!taken && end == 0) {
									BeAuManAuNoticeMessage notice;
									BeComponent *component;

									notice.m_au.streamId = request.m_au.streamId;
									notice.m_au.streamKind = request.m_au.streamKind;
									notice.m_au.position = request.m_au.position;
									notice.m_au.size = request.m_au.size;
									g_beClibMemcpy(&notice.m_au.times, &request.m_au.times,
											  sizeof(notice.m_au.times));
									component = m_inPort->m_component;
									if (component != 0) {
										if (notice.GetId() != 0 &&
										    notice.GetId() <= BE_MESSAGE_COMMAND_MAX) {
											if (notice.GetSerial() != component->m_lastSerial) {
												component->HandleCommand(&notice);
												component->m_lastSerial = notice.GetSerial();
											}
										} else {
											component->HandleMessage(&notice, 0);
										}
									}
								}
								flags = m_flags;
								if ((flags & BE_AUMAN_FLUSH_REQUEST) == 0 && end != 0 && end->m_desc != 0 &&
								    (flags & BE_AUMAN_PLAYING) != 0 && (flags & BE_AUMAN_RUNNING) != 0)
									m_flags = flags | BE_AUMAN_END;
							}
							if (payload != 0) {
								delete payload;
								payload = 0;
							}
							m_mutex->Lock();
						}
					}
					total += stream->m_bufferedCount;
					if (stream->m_bufferedDuration < shortest)
						shortest = stream->m_bufferedDuration;
				}
				m_mutex->Unlock();
			}
			flags = m_flags;
			if (flags & BE_AUMAN_COMMAND)
				continue;
			if (m_feeding && !m_ticketPending) {
				if (buffering == 0) {
					if (shortest != 0 && shortest != 0xffffffff && total > bufferingValue) {
						m_mutex->Lock();
						Stop();
						m_mutex->Unlock();
					}
				} else if (buffering <= 1 && shortest != 0xffffffff && bufferingValue < shortest) {
					m_mutex->Lock();
					Stop();
					m_mutex->Unlock();
				}
				flags = m_flags;
			}
		}
		if ((flags & BE_AUMAN_END) != 0 && (flags & BE_AUMAN_RUNNING) != 0) {
			BeEndOfStreamMessage endMessage;

			for (index = 0; index < m_streams.Count(); index++) {
				stream = m_streams.Get(index);
				if (stream != 0 && stream->m_port != 0)
					BePortBase::SendThrough(stream->m_port, endMessage.AddRef());
			}
			m_mutex->Lock();
			Stop();
			while ((m_flags & BE_AUMAN_FLUSH_REQUEST) == 0 && (m_flags & BE_AUMAN_END) != 0 &&
			       (m_flags & BE_AUMAN_COMMAND) == 0 && m_flags != 0)
				m_mutex->Wait(BE_AUMAN_COND_END, 10);
			Feed(-1);
			m_mutex->Unlock();
			if (m_ticketPending) {
				table = beAuTicketTableGet();
				m_ticketPending = false;
				if (table != 0)
					table->RemoveByState(BE_AU_TICKET_PENDING);
			}
			if ((m_flags & BE_AUMAN_FLUSH_REQUEST) == 0) {
				if (m_flags & BE_AUMAN_PLAYING) {
					for (index = 0; index < m_streams.Count(); index++) {
						stream = m_streams.Get(index);
						if (stream != 0 && stream->m_port != 0) {
							BeAuManStreamEndMessage streamEnd;

							streamEnd.m_end.streamId = stream->m_info.id;
							streamEnd.m_end.streamKind = stream->m_info.kind;
							BePortBase::SendThrough(stream->m_port, &streamEnd);
						}
					}
				}
				m_mutex->Lock();
				Feed(-1);
				m_mutex->Unlock();
			}
		}
	}
}

static int beAumanThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BeAuman **)argBlock)->Run();
	return 0;
}

BeAuManInPort::~BeAuManInPort()
{
	Close();
}

BeAuManOutPort::~BeAuManOutPort()
{
	Close();
}
