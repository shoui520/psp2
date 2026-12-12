#include "be_passthrough.h"
#include "be_component.h"
#include "be_property.h"
#include "be_kind.h"
#include "be_log.h"
#include "be_mport_property.h"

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
