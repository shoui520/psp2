#include "be_passthrough.h"
#include "be_component.h"
#include "be_property.h"
#include "be_kind.h"
#include "be_log.h"
#include "be_mport_property.h"
#include "be_adec.h"
#include "be_au_desc.h"
#include "be_avstream_desc.h"
#include "be_stream_kind.h"
#include "be_passthrough_property.h"

BePropertySet *g_bePassThroughProperties;
BePropertySet *g_bePassThroughInputProperties;
BePropertySet *g_bePassThroughOutputProperties;

void bePassThroughUnregister()
{
	beComponentUnregister(BE_KIND_USERDEF + 1);
	if (g_bePassThroughProperties) {
		delete g_bePassThroughProperties;
		g_bePassThroughProperties = 0;
	}
	if (g_bePassThroughInputProperties) {
		delete g_bePassThroughInputProperties;
		g_bePassThroughInputProperties = 0;
	}
	if (g_bePassThroughOutputProperties) {
		delete g_bePassThroughOutputProperties;
		g_bePassThroughOutputProperties = 0;
	}
}

BePassThroughInPort::BePassThroughInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePassThroughInPort::~BePassThroughInPort()
{
	Close();
}

BePassThroughOutPort::BePassThroughOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePassThroughOutPort::~BePassThroughOutPort()
{
	Close();
}

bool BePassThrough::Close()
{
	if (m_thread != 0) {
		m_flags = 0;
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	if (m_outPort != 0) {
		delete m_outPort;
		m_outPort = 0;
	}
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	m_owner = 0;
	delete m_properties;
	m_properties = 0;
	return true;
}

bool BePassThrough::OnPayloadArrived(int count, BePortBase *port)
{
	return port == m_inPort || port == 0;
}

bool BePassThrough::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BePassThrough::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BePortBase *BePassThrough::CreatePort(BePropertySet *properties)
{
	if (!properties)
		return 0;
	BeProperty *kind = properties->Find("mportkind");
	if (!kind)
		return 0;
	bool input = kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT;
	if (input ? m_inPort != 0 : m_outPort != 0) {
		beLog(1, "[BECore] There is already in port!\n");
		return 0;
	}

	BeMport *port;
	if (input)
		port = new BePassThroughInPort;
	else
		port = new BePassThroughOutPort;
	if (!port)
		return 0;
	if (!port->Open(this, properties)) {
		delete port;
		return 0;
	}
	BeMportNoProperty *number = new BeMportNoProperty;
	if (!number || !number->Set(0) || !port->AddProperty(number)) {
		delete port;
		delete number;
		return 0;
	}
	if (input)
		m_inPort = static_cast<BePassThroughInPort *>(port);
	else
		m_outPort = static_cast<BePassThroughOutPort *>(port);
	return port;
}

BePortBase *BePassThrough::GetPort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *number;
	BePortBase *port = 0;

	if (properties != 0) {
		kind = properties->Find("mportkind");
		if (kind != 0) {
			number = properties->Find("mportno");
			if (number != 0 && kind->GetValueCount() == 1 && number->GetValueCount() == 1 &&
			    kind->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32 &&
			    number->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32) {
				if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
					port = m_inPort;
					if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
						return 0;
				} else if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_OUTPUT) {
					port = m_outPort;
					if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
						return 0;
				}
			}
		}
	}
	return port;
}

bool BePassThrough::GetInfo(BeComponentInfo *info)
{
	if (!info || info->m_kind != m_kind)
		return false;
	BePassThroughInfo *state = static_cast<BePassThroughInfo *>(info);
	int readSize = m_readSize;
	state->m_bitrate = m_bitrate;
	state->m_readSize = readSize;
	return true;
}

bool BePassThrough::HandleMessage(BeMessage *message, BePortBase *port)
{
	return message != 0;
}

bool BePassThrough::HandleCommand(BeMessage *message)
{
	if (message) {
		bool accepted = true;
		SceUInt32 id = message->GetId();
		switch (id) {
		case BE_COMMAND_PLAY:
			if (m_mutex) {
				if (m_flags & WORKING) {
					beLog(1, "[BECore] Already working!\n");
				} else {
					m_mutex->Lock();
					m_flags |= COMMAND_PENDING | REQUEST_START;
					m_mutex->Unlock();
				}
			} else {
				beLog(2, "[BECore] \x1b[31mthere is no mutex! Please check pass-through component is initialized properly!\n\x1b[0m");
				accepted = false;
			}
			break;
		case BE_COMMAND_PAUSE:
			if (m_mutex) {
				if (m_flags & WORKING) {
					m_mutex->Lock();
					m_flags = (m_flags | COMMAND_PENDING | REQUEST_STOP) & ~WORKING;
					m_mutex->Unlock();
				} else {
					beLog(1, "[BECore] Already stopped!\n");
				}
			} else {
				beLog(2, "[BECore] \x1b[31mthere is no mutex! Please check pass-through component is initialized properly!\n\x1b[0m");
				accepted = false;
			}
			break;
		case BE_COMMAND_PREPARE:
		case BE_COMMAND_DISCARD:
			break;
		case BE_COMMAND_FLUSH:
		case BE_COMMAND_SEEK:
			if (m_mutex) {
				m_mutex->Lock();
				m_flags |= COMMAND_PENDING | REQUEST_FLUSH;
				m_mutex->Unlock();
			} else {
				beLog(2, "[BECore] \x1b[31mthere is no mutex! Please check pass-through component is initialized properly!\n\x1b[0m");
				accepted = false;
			}
			break;
		}

		if (m_outPort && accepted)
			accepted = BePortBase::SendThrough(m_outPort, message->AddRef());
		/* The post-forward command switch has the same exit for all six commands. */
		switch (id) {
		case BE_COMMAND_PLAY:
		case BE_COMMAND_PAUSE:
		case BE_COMMAND_PREPARE:
		case BE_COMMAND_DISCARD:
		case BE_COMMAND_FLUSH:
		case BE_COMMAND_SEEK:
			break;
		default:
			break;
		}
		return accepted;
	}
	return false;
}

bool BePassThrough::OpenOutput()
{
	if (m_outPort == 0) {
		BePropertySet *properties = new BePropertySet;
		BePortEvent event;
		do {
			if (!properties || !properties->Init())
				break;
			BeMportKindProperty *kind = new BeMportKindProperty;
			if (!kind || !kind->Set(BE_MPORT_KIND_OUTPUT) || !properties->Add(kind)) {
				delete kind;
				break;
			}
			BeAvDataIdProperty *id = new BeAvDataIdProperty;
			if (!id || !id->Set(BE_AVDATAID_ESSTREAM) || !properties->Add(id)) {
				delete id;
				break;
			}
			BeMportDataCapProperty *capacity = new BeMportDataCapProperty;
			if (!capacity || !capacity->Set(0) || !properties->Add(capacity)) {
				delete capacity;
				break;
			}
			BePortBase *port = CreatePort(properties);
			if (!port)
				break;
			event.m_data.port = port;
			event.m_data.descKind = BE_DESC_KIND_AU;
			if (m_owner)
				m_owner->OnEvent(this, &event);
			BeCommandMessage play(BE_COMMAND_PLAY);
			BePortBase::SendThrough(port, &play);
		} while (0);
		delete properties;
	}
	return true;
}

bool BePassThrough::SendEnd(SceInt64 position)
{
	BeComponentLink *end = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM_END);
	if (end && end->m_desc) {
		BePayload *payload = new BePayload;
		if (payload) {
			BeAvStreamDesc *desc = static_cast<BeAvStreamDesc *>(end->m_desc);
			desc->m_data.position = position;
			desc->m_data.streamSize = position;
			if (payload->Set(0, 0, 0, BE_PAYLOAD_TAG_AVSTREAM, end, 0) == true) {
				payload->m_length = 0;
				if (m_outPort->Push(payload, 0) == true)
					return true;
			}
			delete payload;
		}
	}
	g_beComponentDescRegistry->Release(end);
	return false;
}

void BePassThrough::SendData(SceInt64 position, const SceUInt8 *data, int length, int *consumed)
{
	if (!data || length <= 0) {
		*consumed = -1;
		return;
	}
	if (m_skipBytes) {
		if (m_skipBytes < (SceUInt32)length) {
			*consumed = m_skipBytes;
			m_skipBytes = 0;
		} else {
			m_skipBytes -= length;
			*consumed = length;
		}
		return;
	}

	BeComponentDescRegistry *registry = g_beComponentDescRegistry;
	if (m_elemKind == BE_STREAM_KIND_MP3) {
		if (data[0] == 'T' && data[1] == 'A' && data[2] == 'G') {
			beLog(1, "[BECore] ID3v1\n");
			if (data[3] == '+')
				*consumed = 227;
			else
				*consumed = 128;
			return;
		}
		if (data[0] == 'I' && data[1] == 'D' && data[2] == '3') {
			beLog(1, "[BECore] ID3v2.%02d.%02d\n", data[3], data[4]);
			beLog(1, "[BECore] flags 0x%X\n", data[5]);
			int size = ((data[6] & 0x7f) << 21) | ((data[7] & 0x7f) << 14) |
				   ((data[8] & 0x7f) << 7) | (data[9] & 0x7f);
			beLog(1, "[BECore] size %d\n", size);
			m_skipBytes = size;
			*consumed = 10;
			return;
		}
	}
	if (length < 128) {
		beLog(1, "[BECore] wait~\n");
		return;
	}

	int failures = 0;
	*consumed = 0;
	while ((m_flags & WORKING) && !(m_flags & REQUEST_FLUSH) && registry && m_outPort) {
		int available = 0;
		int peerAvailable = 0;
		if (m_outPort->GetFreeCount(&available) && m_outPort->m_peer &&
		    m_outPort->m_peer->GetFreeCount(&peerAvailable) && available > 0 && peerAvailable > 0) {
			BePayload *payload = new BePayload;
			if (payload) {
				BeComponentLink *link = registry->Create(BE_DESC_KIND_AU);
				if (link && link->m_desc) {
					BeAuData &au = static_cast<BeAuDesc *>(link->m_desc)->m_data;
					au.times.pts = au.times.dts = au.times.invalidTime = -1;
					au.times.timescale = 90000;
					au.times.valid = 1;
					au.times.ptsBits = 33;
					au.position = position;
					au.streamKind = m_elemKind;
					au.streamId = m_elemId;
				}
				if (!(m_flags & REQUEST_FLUSH) &&
				    payload->Set(data, length, 0, BE_PAYLOAD_TAG_ESSTREAM, link, 0) &&
				    m_outPort->Push(payload, 0)) {
					payload = 0;
					if (m_outPort->Flush()) {
						*consumed = length;
						break;
					}
				}
				if (link)
					registry->Release(link);
			}
			if (++failures > 5)
				beLog(2, "[BECore] \x1b[31msuccessive failure occurs!\n\x1b[0m");
			delete payload;
		}
		beOsSleepMs(1);
	}
}

void BePassThrough::Run()
{
	static SceUInt64 lastTime;
	const unsigned int prefix = 128;
	SceUInt16 carry = 0;
	SceInt64 streamSize = 0;
	SceUInt64 readBytes = 0;
	SceUInt8 *buffer = static_cast<SceUInt8 *>(beMalloc(m_readSize));
	m_skipBytes = 0;
	beLog(1, "[BECore] thread start!\n");
	while (m_flags & RUNNING) {
		if ((m_flags & COMMAND_PENDING) == COMMAND_PENDING) {
			m_mutex->Lock();
			if (m_flags & REQUEST_START) {
				carry = 0;
				m_flags &= ~REQUEST_START;
				if (OpenOutput())
					m_flags |= WORKING;
			}
			if (m_flags & REQUEST_FLUSH) {
				carry = 0;
				m_flags &= ~REQUEST_FLUSH;
				if (m_inPort)
					m_inPort->DropPayload();
				if (m_outPort)
					m_outPort->DropPayload();
			}
			if (m_flags & REQUEST_STOP)
				m_flags &= ~(REQUEST_STOP | WORKING);
			m_flags &= ~COMMAND_PENDING;
			m_mutex->Unlock();
		}
		beOsSleepMs(1);
		if (m_flags & WORKING) {
			if (m_inPort) {
				BePayload *payload = 0;
				BeStreamReadMessage read;
				read.m_request.size = m_readSize - prefix;
				read.m_request.buffer = buffer + prefix;
				if (!m_inPort->m_paused && m_inPort->Pull(&payload, &read) && payload) {
					BeAvStreamDesc *desc = 0;
					if (payload->m_links) {
						BeComponentLink *link = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM);
						if (link && link->m_desc)
							desc = static_cast<BeAvStreamDesc *>(link->m_desc);
					}
					SceUInt32 length = payload->m_length + carry;
					SceUInt8 *data = buffer + (prefix - carry);
					SceInt64 position = -1;
					if (desc) {
						position = desc->m_data.position - carry;
						streamSize = desc->m_data.streamSize;
					}
					SceUInt32 offset = 0;
					SceUInt32 remaining = length;
					int consumed = 0;
					while (remaining >= prefix) {
						if (!(m_flags & WORKING) || !(m_flags & RUNNING) || (m_flags & REQUEST_FLUSH))
							break;
						SendData(position + offset, data + offset, remaining, &consumed);
						if (consumed > 0) {
							offset += consumed;
							remaining = length - offset;
						}
					}
					SceUInt64 now = beOsGetTimeUs();
					SceUInt64 elapsed = now - lastTime;
					readBytes += offset;
					if (elapsed > 500000) {
						m_bitrate = readBytes * 8 * 1000000 / elapsed;
						lastTime = now;
						readBytes = 0;
					}
					if (!(m_flags & REQUEST_FLUSH)) {
						if ((m_flags & RUNNING) && remaining != 0) {
							carry = remaining;
							if (carry < prefix)
								g_beClibMemmove(buffer + (prefix - carry), data + offset, carry);
						}
						if (streamSize != -1 && position + offset >= streamSize &&
						    (m_flags & WORKING) && (m_flags & RUNNING)) {
							m_flags |= STREAM_END;
							SendEnd(streamSize);
						}
					}
					if (!(m_flags & REQUEST_FLUSH)) {
						BeComponentLink *end = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END);
						if (end && end->m_desc && (m_flags & WORKING) && (m_flags & RUNNING)) {
							m_flags |= STREAM_END;
							SendEnd(streamSize);
						}
					}
					delete payload;
				}
			} else {
				beLog(2, "[BECore] \x1b[31mthere is no stream source to pass-through component!!!!!!\n\x1b[0m");
			}
		}
		if ((m_flags & STREAM_END) && !(m_flags & END_SENT)) {
			BeEndOfStreamMessage end;
			beLog(1, "[BECore] stream end condition detected!\n");
			m_bitrate = 0;
			end.m_position = streamSize;
			if (m_outPort)
				BePortBase::SendThrough(m_outPort, end.AddRef());
			m_flags = (m_flags & ~WORKING) | END_SENT;
		}
	}
	if (buffer)
		beFree(buffer);
	m_flags = 0;
	beLog(1, "[BECore] thread end!\n");
}

int BePassThrough::ThreadEntry(SceSize argSize, void *argBlock)
{
	(*static_cast<BePassThrough **>(argBlock))->Run();
	return 0;
}

BePassThrough::BePassThrough()
{
	m_inPort = 0;
	m_outPort = 0;
	m_skipBytes = 0;
	m_thread = 0;
	m_elemKind = -1;
	m_elemId = -1;
	m_mutex = 0;
	m_readSize = 4096;
	m_flags = 0;
	m_bitrate = 0;
	m_kind = BE_KIND_USERDEF + 1;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePassThrough::~BePassThrough()
{
	Close();
}

bool BePassThrough::Open(BePropertySet *properties, BeEventListener *owner)
{
	if (!g_bePassThroughProperties || !g_bePassThroughProperties->AcceptsAll(properties)) {
		beLog(2, "[BECore] \x1b[31mProperty cannot be accepted to initialize pass-through component.\n\x1b[0m");
		return false;
	}
	if (!owner) {
		beLog(2, "[BECore] \x1b[31mpass-through compoment should have event receiver!\n\x1b[0m");
		return false;
	}
	if (m_properties) {
		beLog(2, "[BECore] \x1b[31mAlready initialized.\n\x1b[0m");
		return false;
	}
	m_inPort = 0;
	m_outPort = 0;
	m_properties = new BePropertySet;
	if (!m_properties) {
		beLog(2, "[BECore] \x1b[31mMalloc error![propset]\n\x1b[0m");
		return false;
	}
	if (!m_properties->Init()) {
		beLog(2, "[BECore] \x1b[31mfail to intialize propset.\n\x1b[0m");
		delete m_properties;
		m_properties = 0;
		return false;
	}
	if (!properties->CopyTo(m_properties)) {
		beLog(2, "[BECore] \x1b[31mfail to set property set!\n\x1b[0m");
		delete m_properties;
		m_properties = 0;
		return false;
	}
	m_mutex = new BeMutex;
	if (!m_mutex || m_mutex->Create() < 0) {
		beLog(2, "[BECore] \x1b[31mfail to init mutex!\n\x1b[0m");
		if (m_mutex) {
			delete m_mutex;
			m_mutex = 0;
		}
		delete m_properties;
		m_properties = 0;
		return false;
	}
	BeProperty *id = m_properties->Find("passthrough-elemid");
	BeProperty *kind = m_properties->Find("passthrough-elemkind");
	if (!id || !kind) {
		beLog(2, "[BECore] \x1b[31mno property for elementary id or type.\n\x1b[0m");
		if (m_mutex) {
			delete m_mutex;
			m_mutex = 0;
		}
		delete m_properties;
		m_properties = 0;
		return false;
	}
	if (id->GetValue(0))
		m_elemId = id->GetValue(0)->value.int32Value;
	if (kind->GetValue(0))
		m_elemKind = kind->GetValue(0)->value.int32Value;
	if (m_elemId <= 0 || !beStreamKindIsDemux(m_elemKind)) {
		beLog(2, "[BECore] \x1b[31minvalid value for elementary id (%d) or type (%d).\n\x1b[0m",
		      m_elemId, m_elemKind);
		if (m_mutex) {
			delete m_mutex;
			m_mutex = 0;
		}
		delete m_properties;
		m_properties = 0;
		return false;
	}
	BeProperty *chunk = m_properties->Find("passthrough-rchunksize");
	BeProperty *priority = m_properties->Find("thread-prio");
	BeProperty *stack = m_properties->Find("thread-stacksize");
	m_readSize = 4096;
	int threadPriority = 165;
	SceSize stackSize = 0x4000;
	if (chunk && chunk->GetValue(0))
		m_readSize = chunk->GetValue(0)->value.int32Value;
	if (priority && priority->GetValue(0))
		threadPriority = priority->GetValue(0)->value.int32Value;
	if (stack && stack->GetValue(0))
		stackSize = stack->GetValue(0)->value.uint32Value;
	m_flags = RUNNING;
	m_thread = beOsThreadCreate("SceBePassThroughThread", ThreadEntry, this, stackSize);
	if (m_thread >= 0) {
		beOsSetThreadPriority(m_thread, threadPriority);
		m_owner = owner;
		return true;
	}
	beLog(2, "[BECore] \x1b[31mfail to start thread!\n\x1b[0m");
	if (m_mutex) {
		delete m_mutex;
		m_mutex = 0;
	}
	delete m_properties;
	m_properties = 0;
	m_thread = 0;
	m_flags = 0;
	return false;
}

BeComponent *BePassThrough::Create(int kind, BePropertySet *properties)
{
	BePassThrough *component = 0;
	if (!g_bePassThroughProperties) {
		beLog(2, "[BECore] \x1b[31mpass-through component component hasn't yet registered as component!\n\x1b[0m");
	} else if (kind == BE_KIND_USERDEF + 1) {
		if (g_bePassThroughProperties->AcceptsAll(properties)) {
			component = new BePassThrough;
			if (!component)
				beLog(2, "[BECore] \x1b[31mMalloc error!\n\x1b[0m");
		} else {
			beLog(2, "[BECore] \x1b[31mProperty cannot be accepted to construct pass-through component.\n\x1b[0m");
		}
	}
	return component;
}

static inline void bePassThroughDropProperties(BePropertySet *&properties)
{
	if (properties) {
		delete properties;
		properties = 0;
	}
}

static inline BePropertySet *bePassThroughPortProperties(BePropertySet *&properties, SceUInt64 tag)
{
	if (properties)
		return properties;
	properties = new BePropertySet;
	if (!properties)
		return 0;
	if (!properties->Init()) {
		bePassThroughDropProperties(properties);
		return 0;
	}
	BePropertySet *capabilities = properties;
	if (!capabilities)
		return 0;
	do {
		BeMportNoProperty *number = new BeMportNoProperty;
		if (!number || !number->SetSupported() || !capabilities->Add(number)) {
			delete number;
			break;
		}
		BeMportKindProperty *kind = new BeMportKindProperty;
		if (!kind || !kind->SetSupported() || !capabilities->Add(kind)) {
			delete kind;
			break;
		}
		BeAvDataIdProperty *id = new BeAvDataIdProperty;
		if (!id || !id->Set(tag) || !capabilities->Add(id)) {
			delete id;
			break;
		}
		BeMportDataCapProperty *capacity = new BeMportDataCapProperty;
		if (!capacity || !capacity->Set(0) || !capabilities->Add(capacity)) {
			delete capacity;
			break;
		}
		return properties;
	} while (0);
	bePassThroughDropProperties(properties);
	return 0;
}

BeComponentCreator bePassThroughRegister()
{
	BePropertyValue priorities[2];
	BePropertyValue stackSizes[2];
	BeProperty *property;

	if (!bePassThroughPortProperties(g_bePassThroughInputProperties, BE_AVDATAID_AVSTREAM))
		return 0;
	if (!bePassThroughPortProperties(g_bePassThroughOutputProperties, BE_AVDATAID_ESSTREAM)) {
		bePassThroughDropProperties(g_bePassThroughInputProperties);
		return 0;
	}
	if (g_bePassThroughProperties)
		return 0;
	g_bePassThroughProperties = new BePropertySet;
	if (g_bePassThroughProperties && g_bePassThroughProperties->Init()) {
		do {
			property = new BePassThroughProperty;
			if (!property || !g_bePassThroughProperties->Add(property))
				break;
			property = new BePassThroughElemIdProperty;
			if (!property || !static_cast<BePassThroughElemIdProperty *>(property)->SetSupported() ||
			    !g_bePassThroughProperties->Add(property))
				break;
			property = new BePassThroughElemKindProperty;
			if (!property || !static_cast<BePassThroughElemKindProperty *>(property)->SetSupported() ||
			    !g_bePassThroughProperties->Add(property))
				break;
			property = new BePassThroughRChunkSizeProperty;
			if (!property || !static_cast<BePassThroughRChunkSizeProperty *>(property)->SetSupported() ||
			    !g_bePassThroughProperties->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (property == 0)
				break;
			priorities[0].type = BE_PROPERTY_TYPE_INT32;
			priorities[0].value.int32Value = 191;
			priorities[1].type = BE_PROPERTY_TYPE_INT32;
			priorities[1].value.int32Value = 1;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_RANGE_REVERSED, priorities, 2) ||
			    !g_bePassThroughProperties->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (property == 0)
				break;
			stackSizes[0].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[0].value.uint32Value = 0x2000;
			stackSizes[1].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[1].value.uint32Value = 0x40000;
			if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_RANGE, stackSizes, 2) ||
			    !g_bePassThroughProperties->Add(property))
				break;
			/* This creator returns the base component without the AV interface override. */
			BeComponentCreator creator = reinterpret_cast<BeComponentCreator>(BePassThrough::Create);
			if (beComponentRegister(BE_KIND_USERDEF + 1, creator, g_bePassThroughProperties) == true)
				return creator;
			return 0;
		} while (0);
		if (property)
			delete property;
		delete g_bePassThroughProperties;
		g_bePassThroughProperties = 0;
		bePassThroughDropProperties(g_bePassThroughInputProperties);
		bePassThroughDropProperties(g_bePassThroughOutputProperties);
		return 0;
	}
	delete g_bePassThroughProperties;
	g_bePassThroughProperties = 0;
	bePassThroughDropProperties(g_bePassThroughInputProperties);
	bePassThroughDropProperties(g_bePassThroughOutputProperties);
	return 0;
}
