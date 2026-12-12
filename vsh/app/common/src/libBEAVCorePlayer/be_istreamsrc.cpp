/*
 * The input stream source component: see be_istreamsrc.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_istreamsrc.h"
#include "be_avstream_desc.h"
#include "be_au_desc.h"
#include "be_mport_property.h"

BePropertySet *g_beIstreamsrcCapabilities;
BePropertySet *g_beIstreamsrcPortCapabilities;

static BeAvComponent *beIstreamsrcCreate(int kind, BePropertySet *properties);

/* The reads of an AU give up after this many passes. */
#define BE_ISTREAMSRC_READ_TRIES	5
#define BE_ISTREAMSRC_READ_WAIT_US	100

BeIstreamsrc::BeIstreamsrc()
{
	m_inPort = 0;
	m_outPort = 0;
	m_stream = 0;
	m_randomAccess = false;
	m_size = -1;
	m_buffer = 0;
	m_ownsStream = true;
	m_state = 0;
	m_bufferSize = 0;
	m_kind = BE_KIND_ISTREAMSRC;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	beOsAtomicExchange32(&m_lock, 0);
}

bool BeIstreamsrc::Close()
{
	if (m_stream != 0) {
		if (m_ownsStream) {
			m_stream->Close();
			if (m_stream != 0)
				delete m_stream;
		}
		m_stream = 0;
	}
	if (m_properties != 0) {
		delete m_properties;
		m_properties = 0;
	}
	m_owner = 0;
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	if (m_outPort != 0) {
		delete m_outPort;
		m_outPort = 0;
	}
	if (m_buffer != 0) {
		beFree(m_buffer);
		m_buffer = 0;
	}
	m_bufferSize = 0;
	m_stream = 0;
	m_size = -1;
	m_state = 0;
	return true;
}

BeIstreamsrc::~BeIstreamsrc()
{
	Close();
}

bool BeIstreamsrc::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *instance;
	BeProperty *closeOption;
	BeProperty *option;
	BeProperty *url;
	BeProperty *permission;
	BeIstreamOption *streamOption = 0;

	if (g_beIstreamsrcCapabilities == 0 || !g_beIstreamsrcCapabilities->AcceptsAll(properties))
		return false;
	if (m_properties != 0 || m_state != 0)
		return false;
	instance = properties->Find("istreaminstance");
	closeOption = properties->Find("istreamcloseopt");
	if (instance != 0 && instance->GetValue(0) != 0 &&
	    instance->GetValue(0)->value.binary.data != 0) {
		void *optionData = 0;
		SceSize optionSize = 0;
		bool closeStream = true;
		BeStream *stream;

		option = properties->Find("istreamoption");
		stream = static_cast<BeStream *>(instance->GetValue(0)->value.binary.data);
		if (closeOption != 0)
			closeStream = closeOption->GetValue(0)->value.uint8Value == 1;
		if (option != 0) {
			optionData = option->GetValue(0)->value.binary.data;
			optionSize = option->GetValue(0)->value.binary.size;
		}
		return OpenStream(stream, closeStream, optionData, optionSize, owner);
	}
	m_inPort = 0;
	m_outPort = 0;
	m_owner = owner;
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
	url = m_properties->Find("istreamurl");
	permission = m_properties->Find("istreamperm");
	option = m_properties->Find("istreamoption");
	if (url == 0) {
		delete m_properties;
		m_properties = 0;
		return false;
	}
	if (permission == 0) {
		delete m_properties;
		m_properties = 0;
		return false;
	}
	if (option != 0)
		streamOption = static_cast<BeIstreamOption *>(option->GetValue(0)->value.binary.data);
	m_stream = beStreamCreate(url->GetValue(0)->value.string);
	if (m_stream == 0) {
		delete m_properties;
		m_properties = 0;
		return false;
	}
	if (!m_stream->Open(url->GetValue(0)->value.string, permission->GetValue(0)->value.uint32Value,
			    streamOption != 0 ? streamOption->streamOption : 0)) {
		delete m_stream;
		m_stream = 0;
		delete m_properties;
		m_properties = 0;
		return false;
	}
	m_ownsStream = true;
	m_size = m_stream->GetSize();
	m_randomAccess = (m_stream->GetOpenMode() & BE_STREAM_RANDOM_ACCESS) != 0;
	m_state = BE_ISTREAMSRC_OPEN;
	m_buffer = 0;
	m_bufferSize = 0;
	return true;
}

bool BeIstreamsrc::OpenStream(BeStream *stream, bool closeStream, void *option, SceSize optionSize,
	BeEventListener *owner)
{
	BePropertySet *properties;
	SceUInt32 permission;
	BeProperty *property;

	if (stream == 0 || m_properties != 0 || m_state != 0)
		return false;
	m_owner = owner;
	m_inPort = 0;
	m_outPort = 0;
	m_properties = new BePropertySet;
	if (m_properties == 0)
		return false;
	if (!m_properties->Init()) {
		delete m_properties;
		m_properties = 0;
		return false;
	}
	properties = m_properties;
	permission = stream->GetCapabilities();
	do {
		if (properties == 0)
			break;
		property = new BeAvsrcProperty;
		if (property == 0)
			break;
		if (!properties->Add(property)) {
			delete property;
			break;
		}
		property = new BeIstreamUrlProperty;
		if (property == 0)
			break;
		if (!static_cast<BeIstreamUrlProperty *>(property)->Set(stream->GetUrl()) ||
		    !properties->Add(property)) {
			delete property;
			break;
		}
		property = new BeIstreamPermProperty;
		if (property == 0)
			break;
		if (!static_cast<BeIstreamPermProperty *>(property)->Set(permission) ||
		    !properties->Add(property)) {
			delete property;
			break;
		}
		if (option != 0) {
			property = new BeIstreamOptionProperty;
			if (property == 0)
				break;
			if (!static_cast<BeIstreamOptionProperty *>(property)->Set(option, optionSize) ||
			    !properties->Add(property)) {
				delete property;
				break;
			}
		}
		property = new BeIstreamCloseOptProperty;
		if (property == 0)
			break;
		if (!static_cast<BeIstreamCloseOptProperty *>(property)->Set(1) ||
		    !properties->Add(property)) {
			delete property;
			break;
		}
		m_stream = stream;
		m_ownsStream = closeStream;
		m_size = stream->GetSize();
		m_randomAccess = (m_stream->GetOpenMode() & BE_STREAM_RANDOM_ACCESS) != 0;
		m_state = BE_ISTREAMSRC_OPEN;
		m_buffer = 0;
		m_bufferSize = 0;
		return true;
	} while (0);
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	return false;
}

bool BeIstreamsrc::OnPayloadArrived(int count, BePortBase *port)
{
	if ((m_state & BE_ISTREAMSRC_FLUSHING) != 0 || (m_state & BE_ISTREAMSRC_PLAYING) == 0)
		return false;
	if (m_stream != 0 && port == m_inPort && m_inPort != 0)
		m_size = m_stream->GetSize();
	return port == m_inPort || port == 0;
}

bool BeIstreamsrc::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BeIstreamsrc::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BeIstreamsrcPort::BeIstreamsrcPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePortBase *BeIstreamsrc::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeIstreamsrcPort *port;
	BeMportNoProperty *number;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	port = 0;
	if (m_stream == 0)
		return port;
	if (kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_INPUT) {
		if (m_outPort != 0 || (m_stream->GetOpenMode() & BE_STREAM_READ) == 0)
			return port;
		port = new BeIstreamsrcPort;
		if (!port->Open(this, properties)) {
			delete port;
			return 0;
		}
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(0) && port->AddProperty(number)) {
			m_outPort = port;
		} else {
			if (port != 0) {
				delete port;
				port = 0;
			}
			if (number != 0)
				delete number;
		}
		return port;
	}
	if (m_inPort != 0 || (m_stream->GetOpenMode() & BE_STREAM_WRITE) == 0)
		return port;
	port = new BeIstreamsrcPort;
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
	return port;
}

BePortBase *BeIstreamsrc::GetPort(BePropertySet *properties)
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

bool BeIstreamsrc::CanCreateOutputs()
{
	return false;
}

static inline void beIstreamsrcPortCapabilitiesDestroy(void)
{
	if (g_beIstreamsrcPortCapabilities != 0)
		delete g_beIstreamsrcPortCapabilities;
	g_beIstreamsrcPortCapabilities = 0;
}

/*
 * The ports' capabilities, made on first use: any port number and kind, the stream's bytes, no
 * data cap. 0 when they cannot be made.
 */
static inline BePropertySet *beIstreamsrcPortCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beIstreamsrcPortCapabilities == 0) {
		g_beIstreamsrcPortCapabilities = new BePropertySet;
		if (g_beIstreamsrcPortCapabilities == 0)
			return 0;
		if (!g_beIstreamsrcPortCapabilities->Init()) {
			beIstreamsrcPortCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beIstreamsrcPortCapabilities;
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
			if (!dataId->Set(BE_AVDATAID_AVSTREAM) || !capabilities->Add(dataId)) {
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
			return g_beIstreamsrcPortCapabilities;
		} while (0);
		beIstreamsrcPortCapabilitiesDestroy();
		return 0;
	}
	return g_beIstreamsrcPortCapabilities;
}

static inline void beIstreamsrcCapabilitiesDestroy(void)
{
	if (g_beIstreamsrcCapabilities != 0)
		delete g_beIstreamsrcCapabilities;
	g_beIstreamsrcCapabilities = 0;
}

BeComponentCreator beIstreamsrcRegister(void)
{
	BeAvsrcProperty *avsrc;
	BeIstreamUrlProperty *url;
	BeIstreamPermProperty *permission;
	BeIstreamOptionProperty *option;
	BeIstreamInstanceProperty *instance;
	BeIstreamCloseOptProperty *closeOption;

	if (beIstreamsrcPortCapabilitiesGet() == 0)
		return 0;
	if (g_beIstreamsrcCapabilities == 0) {
		g_beIstreamsrcCapabilities = new BePropertySet;
		if (g_beIstreamsrcCapabilities != 0) {
			if (!g_beIstreamsrcCapabilities->Init()) {
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			avsrc = new BeAvsrcProperty;
			if (avsrc == 0) {
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			if (!g_beIstreamsrcCapabilities->Add(avsrc)) {
				delete avsrc;
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			url = new BeIstreamUrlProperty;
			if (url == 0) {
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			if (!url->SetSupported() || !g_beIstreamsrcCapabilities->Add(url)) {
				delete url;
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			permission = new BeIstreamPermProperty;
			if (permission == 0) {
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			if (!permission->SetSupported() || !g_beIstreamsrcCapabilities->Add(permission)) {
				delete permission;
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			option = new BeIstreamOptionProperty;
			if (option == 0) {
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			if (!option->SetSupported() || !g_beIstreamsrcCapabilities->Add(option)) {
				delete option;
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			instance = new BeIstreamInstanceProperty;
			if (instance == 0) {
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			if (!instance->SetSupported() || !g_beIstreamsrcCapabilities->Add(instance)) {
				delete instance;
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			closeOption = new BeIstreamCloseOptProperty;
			if (closeOption == 0) {
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			if (!closeOption->SetSupported() || !g_beIstreamsrcCapabilities->Add(closeOption)) {
				delete closeOption;
				beIstreamsrcCapabilitiesDestroy();
				return 0;
			}
			if (beComponentRegister(BE_KIND_ISTREAMSRC, beIstreamsrcCreate,
						g_beIstreamsrcCapabilities) == true)
				return beIstreamsrcCreate;
		}
		return 0;
	}
	return 0;
}

void beIstreamsrcUnregister(void)
{
	beComponentUnregister(BE_KIND_ISTREAMSRC);
	if (g_beIstreamsrcCapabilities != 0) {
		delete g_beIstreamsrcCapabilities;
		g_beIstreamsrcCapabilities = 0;
	}
	if (g_beIstreamsrcPortCapabilities != 0) {
		delete g_beIstreamsrcPortCapabilities;
		g_beIstreamsrcPortCapabilities = 0;
	}
}

bool BeIstreamsrc::EndAuStream(BeAuManStreamEndMessage *message)
{
	BeAuSource *source;

	if (m_stream == 0)
		return false;
	source = m_stream->GetAuSource();
	if (source == 0 || message == 0 || message->GetId() != BE_AUMAN_MESSAGE_STREAM_END ||
	    g_beComponentDescRegistry == 0 || !m_randomAccess)
		return false;
	return source->EndStream(message->m_end.streamId, message->m_end.streamKind,
				 &message->m_end.times);
}

bool BeIstreamsrc::PutBackAu(BeAuManAuNoticeMessage *message)
{
	BeAuSource *source;

	if (m_stream == 0)
		return false;
	source = m_stream->GetAuSource();
	if (source == 0 || message == 0 || message->GetId() != BE_AUMAN_MESSAGE_AU_NOT_TAKEN ||
	    g_beComponentDescRegistry == 0 || !m_randomAccess)
		return false;
	source->PutBackAu(message->m_au.streamId, message->m_au.streamKind, message->m_au.times,
			  message->m_au.position, message->m_au.size);
	return true;
}

bool BeIstreamsrc::ReserveBuffer(SceUInt32 size)
{
	void *buffer;
	void *old;

	if (size <= m_bufferSize)
		return true;
	buffer = beMalloc(size);
	if (buffer == 0)
		return false;
	old = m_buffer;
	m_buffer = buffer;
	m_bufferSize = size;
	if (old != 0)
		beFree(old);
	return true;
}

/* Adds the descriptor of the stream's end to links when the stream was read to its known end. */
static inline void beIstreamsrcAppendEnd(BeStream *stream, BeComponentLink *links)
{
	BeComponentLink *end;
	BeAvStreamDesc *desc;

	if (stream->GetPosition() != stream->GetSize() || stream->GetSize() == -1)
		return;
	end = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM_END);
	if (end == 0)
		return;
	desc = static_cast<BeAvStreamDesc *>(end->m_desc);
	if (desc != 0) {
		desc->m_data.position = stream->GetPosition();
		desc->m_data.streamSize = stream->GetSize();
		links->Append(end);
	} else {
		g_beComponentDescRegistry->Release(end);
	}
}

bool BeIstreamsrc::GetAu(BeAuManAuRequestMessage *message, BePortBase *port)
{
	BeAuSource *source;
	BeRandomAccessStream *stream;
	BePayload *payload;
	BeComponentLink *links;
	BeAvStreamDesc *desc;
	SceUInt32 got;
	SceUInt8 *buffer;
	int tries;
	int read;

	if (m_stream == 0)
		return false;
	source = m_stream->GetAuSource();
	if (source == 0 || message == 0 || message->GetId() != BE_AUMAN_MESSAGE_GET_AU ||
	    g_beComponentDescRegistry == 0 || !m_randomAccess)
		return false;
	stream = GetRandomAccessStream();
	if (!source->GetAu(message->m_au.streamId, message->m_au.streamKind, &message->m_au.times,
			  &message->m_au.position, &message->m_au.size, &message->m_au.isKey,
			  &message->m_au.hasTimes)) {
		if (stream->GetPosition() != stream->GetSize())
			return false;
		if (stream->GetSize() == -1)
			return false;
		links = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM_END);
		if (links != 0 && links->m_desc != 0) {
			payload = new BePayload;
			if (payload != 0) {
				desc = static_cast<BeAvStreamDesc *>(links->m_desc);
				desc->m_data.position = stream->GetPosition();
				desc->m_data.streamSize = stream->GetSize();
				if (payload->Set(0, 0, 0, BE_AVDATAID_AVSTREAM, links, 0) == true) {
					payload->m_length = 0;
					if (port->Push(payload, 0) == true)
						return true;
				}
				delete payload;
			}
		}
		g_beComponentDescRegistry->Release(links);
		return false;
	}
	if (message->m_au.size == 0)
		return false;
	payload = new BePayload;
	if (payload == 0)
		return false;
	links = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM);
	if (links != 0 && links->m_desc != 0) {
		desc = static_cast<BeAvStreamDesc *>(links->m_desc);
		desc->m_data.position = message->m_au.position;
		desc->m_data.streamSize = m_size;
		buffer = 0;
		if (message->m_au.size > m_bufferSize) {
			if (ReserveBuffer(message->m_au.size))
				buffer = static_cast<SceUInt8 *>(m_buffer);
		} else {
			buffer = static_cast<SceUInt8 *>(m_buffer);
		}
		if (buffer != 0) {
			got = 0;
			if (stream->IsSeekable() && message->m_au.position != (SceUInt64)-1) {
				for (tries = 0; got < message->m_au.size &&
				     tries < BE_ISTREAMSRC_READ_TRIES; tries++) {
					read = stream->ReadAt(buffer + got, message->m_au.size - got,
							      message->m_au.position + got);
					if (read < 0)
						break;
					got += read;
					if (read == 0)
						beOsSleepUs(BE_ISTREAMSRC_READ_WAIT_US);
				}
			} else {
				if (message->m_au.position != (SceUInt64)-1 &&
				    stream->GetPosition() != message->m_au.position)
					stream->Seek(message->m_au.position, BE_STREAM_SEEK_SET);
				if (message->m_au.position == (SceUInt64)-1 ||
				    m_stream->GetPosition() == message->m_au.position) {
					for (tries = 0; got < message->m_au.size &&
					     tries < BE_ISTREAMSRC_READ_TRIES; tries++) {
						read = stream->Read(buffer + got,
								    message->m_au.size - got);
						if (read < 0)
							break;
						got += read;
						if (read == 0)
							beOsSleepUs(BE_ISTREAMSRC_READ_WAIT_US);
					}
				}
			}
			if (got == message->m_au.size) {
				beIstreamsrcAppendEnd(stream, links);
				if (payload->Set(buffer, message->m_au.size, 0,
						 BE_AVDATAID_AVSTREAM, links, 0) == true) {
					payload->m_length = 0;
					if (port->Push(payload, 0) == true)
						return true;
				}
			}
		}
	}
	g_beComponentDescRegistry->Release(links);
	delete payload;
	return false;
}

bool BeIstreamsrc::Seek(BeStreamSeekMessage *message)
{
	BeRandomAccessStream *stream = GetRandomAccessStream();
	int whence;

	if (stream == 0)
		return false;
	if (message == 0 || message->GetId() != BE_MESSAGE_STREAM_SEEK ||
	    g_beComponentDescRegistry == 0 || !m_randomAccess)
		return false;
	switch (message->m_request.origin) {
	case BE_STREAM_SEEK_SET:
		whence = BE_STREAM_SEEK_SET;
		break;
	case BE_STREAM_SEEK_CUR:
		whence = BE_STREAM_SEEK_CUR;
		break;
	case BE_STREAM_SEEK_END:
		whence = BE_STREAM_SEEK_END;
		break;
	default:
		return false;
	}
	return stream->Seek(message->m_request.offset, whence) == message->m_request.offset;
}

bool BeIstreamsrc::WriteAt(BeStreamWriteAtMessage *message, BePortBase *port)
{
	BePayload *payload;
	BeRandomAccessStream *stream;
	SceUInt32 size;
	int written;

	if (m_stream == 0)
		return false;
	if (message == 0 || message->GetId() != BE_MESSAGE_STREAM_WRITE_AT || port == 0 ||
	    port != m_inPort)
		return false;
	payload = 0;
	if (g_beComponentDescRegistry == 0 || port->m_paused)
		return false;
	if (port->Pull(&payload, 0) && payload != 0) {
		stream = GetRandomAccessStream();
		if (m_randomAccess && (stream->GetOpenMode() & BE_STREAM_WRITE) != 0) {
			size = message->m_request.size;
			if (payload->m_size == size && size != 0) {
				Unlock();
				written = stream->WriteAt(payload->m_data, size, message->m_request.offset);
				Lock();
				m_size = stream->GetSize();
				if (written == size) {
					delete payload;
					return true;
				}
			}
		}
	}
	if (payload != 0)
		delete payload;
	return false;
}

bool BeIstreamsrc::ReadAt(BeStreamReadAtMessage *message, BePortBase *port)
{
	BeRandomAccessStream *stream;
	BePayload *payload;
	BeComponentLink *links;
	BeAvStreamDesc *desc;
	SceInt64 offset;
	SceUInt32 size;
	void *buffer;
	SceUInt16 flags;
	SceInt64 got;

	if (m_stream == 0)
		return false;
	m_size = m_stream->GetSize();
	if (message == 0 || message->GetId() != BE_MESSAGE_STREAM_READ_AT || port == 0 ||
	    port != m_outPort || g_beComponentDescRegistry == 0 || !m_randomAccess)
		return false;
	stream = GetRandomAccessStream();
	if ((stream->GetOpenMode() & BE_STREAM_READ) == 0)
		return false;
	size = message->m_request.size;
	if (size == 0)
		return false;
	payload = new BePayload;
	offset = message->m_request.offset;
	if (payload == 0)
		return false;
	if (offset >= 0) {
		if (m_size != -1 && offset + size > m_size)
			size = m_size - offset;
		if (offset < m_size || m_size == -1) {
			links = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM);
			if (links != 0 && links->m_desc != 0) {
				desc = static_cast<BeAvStreamDesc *>(links->m_desc);
				desc->m_data.position = offset;
				desc->m_data.streamSize = m_size;
				flags = 1;
				buffer = message->m_request.buffer;
				if (buffer == 0) {
					if (size > m_bufferSize) {
						if (ReserveBuffer(size))
							buffer = m_buffer;
					} else {
						buffer = m_buffer;
					}
					flags = 0;
				}
				if (buffer != 0) {
					Unlock();
					got = stream->ReadAt(buffer, size, offset);
					Lock();
					if (got >= 0 && (m_state & BE_ISTREAMSRC_PLAYING) != 0 &&
					    (m_state & BE_ISTREAMSRC_FLUSHING) == 0 &&
					    payload->Set(buffer, size, flags, BE_AVDATAID_AVSTREAM, links,
							 0) == true) {
						payload->m_length = got;
						if (port->Push(payload, 0) == true)
							return true;
					}
				}
			}
			g_beComponentDescRegistry->Release(links);
		} else {
			links = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM_END);
			if (links != 0 && links->m_desc != 0) {
				desc = static_cast<BeAvStreamDesc *>(links->m_desc);
				desc->m_data.position = offset;
				desc->m_data.streamSize = m_size;
				if (payload->Set(0, 0, 0, BE_AVDATAID_AVSTREAM, links, 0) == true) {
					payload->m_length = 0;
					if (port->Push(payload, 0) == true)
						return true;
				}
			}
			g_beComponentDescRegistry->Release(links);
		}
	}
	delete payload;
	return false;
}

bool BeIstreamsrc::Write(BeStreamWriteMessage *message, BePortBase *port)
{
	BePayload *payload;
	SceUInt32 size;
	int written;

	if (m_stream == 0)
		return false;
	if (message == 0 || message->GetId() != BE_MESSAGE_STREAM_WRITE || port == 0 ||
	    port != m_inPort)
		return false;
	payload = 0;
	if (g_beComponentDescRegistry == 0 || port->m_paused)
		return false;
	if (port->Pull(&payload, 0) && payload != 0 &&
	    (m_stream->GetOpenMode() & BE_STREAM_WRITE) != 0) {
		size = message->m_request.size;
		if (payload->m_size == size && size != 0) {
			Unlock();
			written = m_stream->Write(payload->m_data, size);
			Lock();
			m_size = m_stream->GetSize();
			if (written == size) {
				delete payload;
				return true;
			}
		}
	}
	if (payload != 0)
		delete payload;
	return false;
}

bool BeIstreamsrc::Read(BeStreamReadMessage *message, BePortBase *port)
{
	BePayload *payload;
	BeComponentLink *links;
	BeAvStreamDesc *desc;
	SceInt64 position;
	SceUInt32 size;
	void *buffer;
	SceUInt16 flags;
	SceInt64 got;

	if (m_stream == 0)
		return false;
	m_size = m_stream->GetSize();
	if (message == 0 || message->GetId() != BE_MESSAGE_STREAM_READ || port == 0 ||
	    port != m_outPort || g_beComponentDescRegistry == 0)
		return false;
	if ((m_stream->GetOpenMode() & BE_STREAM_READ) == 0)
		return false;
	size = message->m_request.size;
	if (size == 0)
		return false;
	payload = new BePayload;
	position = m_stream->GetPosition();
	if (payload == 0)
		return false;
	if (position >= 0) {
		if (m_size != -1 && position + size > m_size)
			size = m_size - position;
		if (position < m_size || m_size == -1) {
			links = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM);
			if (links != 0 && links->m_desc != 0) {
				desc = static_cast<BeAvStreamDesc *>(links->m_desc);
				desc->m_data.position = position;
				desc->m_data.streamSize = m_size;
				flags = 1;
				buffer = message->m_request.buffer;
				if (buffer == 0) {
					if (size > m_bufferSize) {
						if (ReserveBuffer(size))
							buffer = m_buffer;
					} else {
						buffer = m_buffer;
					}
					flags = 0;
				}
				if (buffer != 0) {
					Unlock();
					got = m_stream->Read(buffer, size);
					Lock();
					if (got >= 0 && (m_state & BE_ISTREAMSRC_PLAYING) != 0 &&
					    (m_state & BE_ISTREAMSRC_FLUSHING) == 0 &&
					    payload->Set(buffer, size, flags, BE_AVDATAID_AVSTREAM, links,
							 0) == true) {
						payload->m_length = got;
						if (port->Push(payload, 0) == true)
							return true;
					}
				}
			}
			g_beComponentDescRegistry->Release(links);
		} else {
			links = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM_END);
			if (links != 0 && links->m_desc != 0) {
				desc = static_cast<BeAvStreamDesc *>(links->m_desc);
				desc->m_data.position = position;
				desc->m_data.streamSize = m_size;
				if (payload->Set(0, 0, 0, BE_AVDATAID_AVSTREAM, links, 0) == true) {
					payload->m_length = 0;
					if (port->Push(payload, 0) == true)
						return true;
				}
			}
			g_beComponentDescRegistry->Release(links);
		}
	}
	delete payload;
	return false;
}

bool BeIstreamsrc::HandleMessage(BeMessage *message, BePortBase *port)
{
	bool result;

	Lock();
	if (message != 0 && (m_state & BE_ISTREAMSRC_PLAYING) != 0 &&
	    (m_state & BE_ISTREAMSRC_FLUSHING) == 0) {
		result = true;
		switch (message->GetId()) {
		case BE_MESSAGE_STREAM_READ:
			result = Read(static_cast<BeStreamReadMessage *>(message), port);
			break;
		case BE_MESSAGE_STREAM_WRITE:
			result = Write(static_cast<BeStreamWriteMessage *>(message), port);
			break;
		case BE_MESSAGE_STREAM_READ_AT:
			result = ReadAt(static_cast<BeStreamReadAtMessage *>(message), port);
			break;
		case BE_MESSAGE_STREAM_WRITE_AT:
			result = WriteAt(static_cast<BeStreamWriteAtMessage *>(message), port);
			break;
		case BE_MESSAGE_STREAM_SEEK:
			result = Seek(static_cast<BeStreamSeekMessage *>(message));
			break;
		case BE_AUMAN_MESSAGE_GET_AU:
			result = GetAu(static_cast<BeAuManAuRequestMessage *>(message), port);
			break;
		case BE_AUMAN_MESSAGE_AU_NOT_TAKEN:
			result = PutBackAu(static_cast<BeAuManAuNoticeMessage *>(message));
			break;
		case BE_AUMAN_MESSAGE_STREAM_END:
			result = EndAuStream(static_cast<BeAuManStreamEndMessage *>(message));
			break;
		default:
			break;
		}
		Unlock();
		return result;
	}
	Unlock();
	return false;
}

bool BeIstreamsrc::HandleCommand(BeMessage *message)
{
	BeSeekMessage *seek = static_cast<BeSeekMessage *>(message);
	BeLiveControl *live;
	SceUInt32 id;
	bool result;

	if (message == 0)
		return false;
	id = message->GetId();
	result = true;
	switch (id) {
	case BE_COMMAND_PLAY:
		if ((m_state & BE_ISTREAMSRC_OPEN) != 0) {
			if ((m_state & BE_ISTREAMSRC_PLAYING) == 0)
				m_state |= BE_ISTREAMSRC_PLAYING;
		} else {
			result = false;
		}
		break;
	case BE_COMMAND_PAUSE:
		if ((m_state & BE_ISTREAMSRC_PLAYING) != 0)
			m_state &= ~BE_ISTREAMSRC_PLAYING;
		else
			result = false;
		break;
	case BE_COMMAND_PREPARE:
		m_state &= ~BE_ISTREAMSRC_PLAYER_RESUMED;
		break;
	case BE_COMMAND_DISCARD:
		m_state |= BE_ISTREAMSRC_PLAYER_RESUMED;
		break;
	case BE_COMMAND_FLUSH:
		Lock();
		if ((m_state & BE_ISTREAMSRC_PLAYING) != 0) {
			m_state |= BE_ISTREAMSRC_FLUSHING;
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
		} else {
			result = false;
		}
		Unlock();
		break;
	case BE_COMMAND_SEEK:
		Lock();
		if ((m_state & BE_ISTREAMSRC_PLAYING) != 0) {
			if ((seek->m_seek.fields & BE_SEEK_HAS_TIME) != 0 ||
			    (seek->m_seek.fields & BE_SEEK_HAS_OTHER) != 0) {
				m_state |= BE_ISTREAMSRC_FLUSHING;
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
			}
		} else {
			result = false;
		}
		Unlock();
		break;
	default:
		break;
	}
	if (m_outPort != 0 && result && m_outPort->m_peer != 0)
		result = BePortBase::SendThrough(m_outPort, message->AddRef());
	switch (id) {
	case BE_COMMAND_PREPARE:
		if (m_stream != 0 && m_stream->GetLiveControl() != 0)
			m_stream->GetLiveControl()->PausePlayer();
		break;
	case BE_COMMAND_DISCARD:
		if (m_stream != 0 && m_stream->GetLiveControl() != 0)
			m_stream->GetLiveControl()->ResumePlayer();
		break;
	case BE_COMMAND_FLUSH:
		Lock();
		if ((m_state & BE_ISTREAMSRC_PLAYING) != 0) {
			m_state &= ~BE_ISTREAMSRC_FLUSHING;
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
		}
		Unlock();
		break;
	case BE_COMMAND_SEEK:
		Lock();
		if ((m_state & BE_ISTREAMSRC_PLAYING) != 0 &&
		    ((seek->m_seek.fields & BE_SEEK_HAS_TIME) != 0 ||
		     (seek->m_seek.fields & BE_SEEK_HAS_OTHER) != 0)) {
			m_state &= ~BE_ISTREAMSRC_FLUSHING;
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
			if (m_stream != 0) {
				live = m_stream->GetLiveControl();
				if (live != 0) {
					if ((seek->m_seek.fields & BE_SEEK_HAS_TIME) != 0)
						live->RequestStart(seek->m_seek.timeMs);
					if ((seek->m_seek.fields & BE_SEEK_HAS_MODE) != 0) {
						if (seek->m_seek.mode < 0)
							live->Rewind(seek->m_seek.mode);
						else if (seek->m_seek.mode > 100)
							live->FastForward(seek->m_seek.mode);
						else if ((m_state & BE_ISTREAMSRC_PLAYER_RESUMED) != 0)
							live->ResumePlayer();
						else
							live->PausePlayer();
					}
				}
			}
		}
		Unlock();
		break;
	default:
		break;
	}
	return result;
}

static BeAvComponent *beIstreamsrcCreate(int kind, BePropertySet *properties)
{
	if (g_beIstreamsrcCapabilities != 0 && kind == BE_KIND_ISTREAMSRC &&
	    g_beIstreamsrcCapabilities->AcceptsAll(properties))
		return new BeIstreamsrc;
	return 0;
}

BeIstreamsrcPort::~BeIstreamsrcPort()
{
	Close();
}
