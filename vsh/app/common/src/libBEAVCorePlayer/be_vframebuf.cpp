/*
 * The video frame buffer component: see be_vframebuf.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_vframebuf.h"
#include "be_vdec.h"
#include "be_auman.h"
#include "be_codec_property.h"
#include "be_component_info.h"
#include "be_mport_property.h"
#include "be_kind.h"

BePropertySet *g_beVframebufCapabilities;
BePropertySet *g_beVframebufInportCapabilities;
BePropertySet *g_beVframebufOutportCapabilities;

static BeAvComponent *beVframebufCreate(int kind, BePropertySet *properties);

/* The slots a frame queue starts with for count frames. */
static inline int beVframebufSlots(int count)
{
	if (count < BE_VFRAMEBUF_MIN_SLOTS)
		return BE_VFRAMEBUF_MIN_SLOTS;
	if (count > BE_VFRAMEBUF_MAX_SLOTS)
		return BE_VFRAMEBUF_MAX_SLOTS;
	return count;
}

BeVframebuf::BeVframebuf()
	: m_inPort(0), m_outPort(0), m_mutex(0), m_extBuffer(false), m_count(0),
	  m_holdCount(0), m_size(-1), m_state(0)
{
	m_kind = BE_KIND_VFRAMEBUF;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeVframebuf::Close()
{
	if (m_mutex != 0)
		m_mutex->Lock();
	m_state = 0;
	m_free.Term(true);
	m_used.Term(true);
	if (m_mutex != 0)
		m_mutex->Unlock();
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	if (m_outPort != 0) {
		delete m_outPort;
		m_outPort = 0;
	}
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	m_owner = 0;
	m_extBuffer = false;
	m_holdCount = 0;
	m_size = -1;
	m_count = 0;
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	return true;
}

BeVframebuf::~BeVframebuf()
{
	Close();
}

bool BeVframebuf::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *size;
	BeProperty *align;
	BeProperty *extBuffer;
	BeProperty *count;
	BeProperty *holdCount;
	SceUInt32 alignment;
	SceUInt32 index;
	void *frame;

	if (g_beVframebufCapabilities == 0 || !g_beVframebufCapabilities->AcceptsAll(properties))
		return false;
	if (m_properties != 0)
		return false;
	m_inPort = 0;
	m_outPort = 0;
	size = properties->Find("vframebuf-size");
	align = properties->Find("vframebuf-align");
	extBuffer = properties->Find("vframebuf-extbuf");
	count = properties->Find("vframebuf-count");
	holdCount = properties->Find("vframebuf-hold-cnt");
	if (size == 0 || extBuffer == 0 || count == 0 || holdCount == 0)
		return false;
	m_size = size->GetValue(0)->value.uint32Value;
	m_count = count->GetValue(0)->value.uint32Value;
	m_holdCount = holdCount->GetValue(0)->value.uint32Value;
	m_extBuffer = true;
	if (static_cast<SceUInt32>(extBuffer->GetValueCount()) != m_count) {
		m_holdCount = 0;
		m_size = -1;
		m_count = 0;
		m_extBuffer = false;
		return false;
	}
	/* every frame needs a buffer: the test looks at the first value each time */
	for (index = 0; index < m_count; index++) {
		if (extBuffer->GetValue(0) == 0 || extBuffer->GetValue(0)->value.binary.data == 0) {
			m_holdCount = 0;
			m_size = -1;
			m_count = 0;
			m_extBuffer = false;
			return false;
		}
	}
	m_properties = new BePropertySet;
	if (m_properties == 0) {
		m_holdCount = 0;
		m_size = -1;
		m_count = 0;
		m_extBuffer = false;
		return false;
	}
	if (!m_properties->Init()) {
		if (m_properties != 0)
			delete m_properties;
		return AbortOpen();
	}
	if (!properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		return AbortOpen();
	}
	if (!m_extBuffer) {
		alignment = 0;
		if (align != 0)
			alignment = align->GetValue(0)->value.uint32Value;
		if (!m_free.Init(beVframebufSlots(m_count), FreeFrame) ||
		    !m_used.Init(beVframebufSlots(m_count), FreeFrame)) {
			TermFrames();
			return AbortOpen();
		}
		for (index = 0; index < m_count; index++) {
			frame = alignment != 0 ? beMemalign(alignment, m_size) : beMalloc(m_size);
			if (frame == 0) {
				TermFrames();
				return AbortOpen();
			}
			if (!m_free.Add(frame)) {
				TermFrames();
				return AbortOpen();
			}
		}
	} else {
		if (!m_free.Init(beVframebufSlots(m_count), 0) ||
		    !m_used.Init(beVframebufSlots(m_count), 0)) {
			TermFrames();
			return AbortOpen();
		}
		for (index = 0; index < m_count; index++) {
			if (!m_free.Add(extBuffer->GetValue(index)->value.binary.data)) {
				TermFrames();
				return AbortOpen();
			}
		}
	}
	m_mutex = new BeMutex;
	if (m_mutex != 0 && m_mutex->Create() == 0) {
		m_owner = owner;
		m_mutex->Lock();
		m_state |= BE_VFRAMEBUF_OPEN;
		m_mutex->Unlock();
		return true;
	}
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	TermFrames();
	return AbortOpen();
}

bool BeVframebuf::OnPayloadArrived(int count, BePortBase *port)
{
	BePayload *payload;
	BeComponentLink *links;

	if (port == m_inPort && m_outPort != 0 && (m_state & BE_VFRAMEBUF_PLAYING) != 0 &&
	    (m_state & BE_VFRAMEBUF_FLUSHING) == 0) {
		payload = 0;
		if (!m_inPort->m_paused && m_inPort->Pull(&payload, 0) && payload != 0) {
			links = payload->m_links;
			if (links != 0 && links->FindByKind(BE_DESC_KIND_END) != 0 &&
			    payload->m_links->FindByKind(BE_DESC_KIND_END)->m_desc != 0) {
				BeLastFrameEvent lastFrame;

				lastFrame.m_data.flag = true;
				beComponentSendEvent(this, &lastFrame);
			}
			if (m_mutex != 0)
				m_mutex->Lock();
			if (m_used.IndexOf(payload->m_data) >= 0) {
				if (!m_outPort->Push(payload, 0)) {
					if (payload != 0) {
						delete payload;
						payload = 0;
					}
					if (m_mutex != 0)
						m_mutex->Unlock();
					return port == m_inPort || port == 0;
				}
				if (m_mutex != 0)
					m_mutex->Unlock();
				BeDecFramesEvent frames;

				if (!m_outPort->m_paused)
					m_outPort->GetPayloadCount(&frames.m_data.count);
				beComponentSendEvent(this, &frames);
				return true;
			}
			if (payload != 0) {
				delete payload;
				payload = 0;
			}
			if (m_mutex != 0)
				m_mutex->Unlock();
			return false;
		}
	}
	return port == m_inPort || port == 0;
}

bool BeVframebuf::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BeVframebuf::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BeVframebufOutPort::BeVframebufOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeVframebufInPort::BeVframebufInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePortBase *BeVframebuf::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BePort *port;
	BeVframebufOutPort *outPort;
	BeVframebufInPort *inPort;
	BeMportNoProperty *number;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	port = 0;
	if (kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_INPUT) {
		if (m_outPort != 0)
			return port;
		outPort = new BeVframebufOutPort;
		port = outPort;
		if (outPort == 0)
			return port;
		if (!outPort->Open(this, properties)) {
			delete outPort;
			return 0;
		}
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(0) && outPort->AddProperty(number)) {
			m_outPort = outPort;
			return port;
		}
		delete outPort;
		port = 0;
		if (number != 0)
			delete number;
		return port;
	}
	if (m_inPort != 0)
		return port;
	inPort = new BeVframebufInPort;
	port = inPort;
	if (inPort == 0)
		return port;
	if (!inPort->Open(this, properties)) {
		delete inPort;
		return 0;
	}
	number = new BeMportNoProperty;
	if (number != 0 && number->Set(0) && inPort->AddProperty(number)) {
		m_inPort = inPort;
		return port;
	}
	delete inPort;
	port = 0;
	if (number != 0)
		delete number;
	return port;
}

BePortBase *BeVframebuf::GetPort(BePropertySet *properties)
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
				if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT &&
				    number->GetValue(0)->value.uint32Value == 0) {
					port = m_inPort;
					if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
						return 0;
				} else if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_OUTPUT &&
					   number->GetValue(0)->value.uint32Value == 0) {
					port = m_outPort;
					if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
						return 0;
				}
			}
		}
	}
	return port;
}

static inline void beVframebufInportCapabilitiesDestroy(void)
{
	if (g_beVframebufInportCapabilities != 0) {
		delete g_beVframebufInportCapabilities;
		g_beVframebufInportCapabilities = 0;
	}
}

static inline void beVframebufOutportCapabilitiesDestroy(void)
{
	if (g_beVframebufOutportCapabilities != 0) {
		delete g_beVframebufOutportCapabilities;
		g_beVframebufOutportCapabilities = 0;
	}
}

/*
 * A port's capabilities, made in *capabilities on first use: any port number and kind, video
 * frames, and the data cap dataCap.
 */
static inline BePropertySet *beVframebufPortCapabilitiesGet(BePropertySet **capabilities,
							     SceUInt32 dataCap)
{
	BePropertySet *set;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *cap;

	if (*capabilities == 0) {
		*capabilities = new BePropertySet;
		if (*capabilities == 0)
			return 0;
		if (!(*capabilities)->Init()) {
			if (*capabilities != 0) {
				delete *capabilities;
				*capabilities = 0;
			}
			return 0;
		}
		set = *capabilities;
		do {
			if (set == 0)
				return 0;
			number = new BeMportNoProperty;
			if (number == 0)
				break;
			if (!number->SetSupported() || !set->Add(number)) {
				delete number;
				break;
			}
			kind = new BeMportKindProperty;
			if (kind == 0)
				break;
			if (!kind->SetSupported() || !set->Add(kind)) {
				delete kind;
				break;
			}
			dataId = new BeAvDataIdProperty;
			if (dataId == 0)
				break;
			if (!dataId->Set(BE_AVDATAID_VFRAME) || !set->Add(dataId)) {
				delete dataId;
				break;
			}
			cap = new BeMportDataCapProperty;
			if (cap == 0)
				break;
			if (!cap->Set(dataCap) || !set->Add(cap)) {
				delete cap;
				break;
			}
			return *capabilities;
		} while (0);
		if (*capabilities != 0) {
			delete *capabilities;
			*capabilities = 0;
		}
		return 0;
	}
	return *capabilities;
}

/*
 * The component's capabilities, made on first use: the frame buffer marker, the frame size,
 * count and hold count, the alignment and the external buffers. 0 when they cannot be made.
 */
static inline BePropertySet *beVframebufCapabilitiesGet(void)
{
	BeProperty *property;

	if (g_beVframebufCapabilities == 0) {
		g_beVframebufCapabilities = new BePropertySet;
		if (g_beVframebufCapabilities == 0 || !g_beVframebufCapabilities->Init()) {
			if (g_beVframebufCapabilities != 0)
				delete g_beVframebufCapabilities;
			g_beVframebufCapabilities = 0;
			return 0;
		}
		do {
			property = new BeVframebufProperty;
			if (property == 0 || !g_beVframebufCapabilities->Add(property))
				break;
			property = new BeVframebufSizeProperty;
			if (property == 0 ||
			    !static_cast<BeVframebufSizeProperty *>(property)->SetSupported() ||
			    !g_beVframebufCapabilities->Add(property))
				break;
			property = new BeVframebufCountProperty;
			if (property == 0 ||
			    !static_cast<BeVframebufCountProperty *>(property)->SetSupported() ||
			    !g_beVframebufCapabilities->Add(property))
				break;
			property = new BeVframebufHoldCountProperty;
			if (property == 0 ||
			    !static_cast<BeVframebufHoldCountProperty *>(property)->SetSupported() ||
			    !g_beVframebufCapabilities->Add(property))
				break;
			property = new BeVframebufAlignProperty;
			if (property == 0 ||
			    !static_cast<BeVframebufAlignProperty *>(property)->SetSupported() ||
			    !g_beVframebufCapabilities->Add(property))
				break;
			property = new BeVframebufExtBufProperty;
			if (property == 0 ||
			    !static_cast<BeVframebufExtBufProperty *>(property)->SetSupported() ||
			    !g_beVframebufCapabilities->Add(property))
				break;
			return g_beVframebufCapabilities;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beVframebufCapabilities != 0)
			delete g_beVframebufCapabilities;
		g_beVframebufCapabilities = 0;
		return 0;
	}
	return g_beVframebufCapabilities;
}

BeComponentCreator beVframebufRegister(void)
{
	if (beVframebufPortCapabilitiesGet(&g_beVframebufInportCapabilities, 0) == 0)
		return 0;
	if (beVframebufPortCapabilitiesGet(&g_beVframebufOutportCapabilities, 1) == 0) {
		beVframebufInportCapabilitiesDestroy();
		return 0;
	}
	if (beVframebufCapabilitiesGet() == 0)
		return 0;
	if (beComponentRegister(BE_KIND_VFRAMEBUF, beVframebufCreate, g_beVframebufCapabilities) ==
	    true)
		return beVframebufCreate;
	return 0;
}

void beVframebufUnregister(void)
{
	beComponentUnregister(BE_KIND_VFRAMEBUF);
	if (g_beVframebufCapabilities != 0) {
		delete g_beVframebufCapabilities;
		g_beVframebufCapabilities = 0;
	}
	beVframebufInportCapabilitiesDestroy();
	beVframebufOutportCapabilitiesDestroy();
}

bool BeVframebuf::GetInfo(BeComponentInfo *info)
{
	BeVframebufInfo *vframebufInfo;

	if (info == 0 || info->m_kind != m_kind)
		return false;
	vframebufInfo = static_cast<BeVframebufInfo *>(info);
	vframebufInfo->m_frameSize = m_size;
	vframebufInfo->m_frameCount = m_count;
	vframebufInfo->m_holdCount = m_holdCount;
	vframebufInfo->m_freeCount = m_free.Count();
	vframebufInfo->m_usedCount = m_used.Count();
	return true;
}

bool BeVframebuf::HandleMessage(BeMessage *message, BePortBase *port)
{
	BeVideoFrameBufferRequest *request;
	void *frame;
	bool result;

	if (message == 0)
		return false;
	result = true;
	switch (message->GetId()) {
	case BE_MESSAGE_REPORT_PORTS:
		if (m_outPort != 0 && m_outPort->m_peer == 0) {
			BePortEvent event;

			event.m_data.port = m_outPort;
			event.m_data.descKind = BE_KIND_AVSYNC;
			beComponentSendEvent(this, &event);
		}
		break;
	case BE_MESSAGE_VFRAME_BUFFER:
		if (m_inPort == 0 || (m_state & BE_VFRAMEBUF_PLAYING) == 0)
			break;
		request = &static_cast<BeVideoFrameBufferMessage *>(message)->m_request;
		if (request->size > m_size) {
			result = false;
			break;
		}
		if (m_mutex != 0)
			m_mutex->Lock();
		if ((SceUInt32)m_free.Count() <= m_holdCount) {
			result = false;
		} else if (request->buffer != 0 && request->owner != 0) {
			frame = m_free.RemoveFirst();
			*request->buffer = frame;
			*request->owner = this;
			m_used.Add(frame);
		} else {
			result = false;
		}
		if (m_mutex != 0)
			m_mutex->Unlock();
		break;
	default:
		break;
	}
	return result;
}

bool BeVframebuf::HandleCommand(BeMessage *message)
{
	BePropertySet *portProperties;
	BeProperty *portProperty;
	BeSeekRequest *seek;
	int id;
	bool result;

	if (message == 0 || m_mutex == 0)
		return false;
	result = true;
	id = message->GetId();
	switch (id) {
	case BE_COMMAND_PLAY:
		if ((m_state & BE_VFRAMEBUF_OPEN) == 0) {
			result = false;
			break;
		}
		if (m_outPort == 0 && (m_state & BE_VFRAMEBUF_PLAYING) == 0) {
			portProperties = new BePropertySet;
			BePortEvent event;

			result = false;
			do {
				if (portProperties == 0 || !portProperties->Init())
					break;
				portProperty = new BeMportKindProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportKindProperty *>(portProperty)->Set(BE_MPORT_KIND_OUTPUT) ||
				    !portProperties->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeAvDataIdProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_VFRAME) ||
				    !portProperties->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeMportDataCapProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportDataCapProperty *>(portProperty)->Set(1) ||
				    !portProperties->Add(portProperty)) {
					delete portProperty;
					break;
				}
				if (CreatePort(portProperties) == 0 || m_outPort == 0)
					break;
				event.m_data.port = m_outPort;
				event.m_data.descKind = BE_KIND_AVSYNC;
				beComponentSendEvent(this, &event);
				m_mutex->Lock();
				m_state |= BE_VFRAMEBUF_PLAYING;
				m_mutex->Unlock();
				result = true;
			} while (0);
			if (!result && m_outPort != 0) {
				delete m_outPort;
				m_outPort = 0;
			}
			if (portProperties != 0)
				delete portProperties;
		}
		break;
	case BE_COMMAND_PAUSE:
		if ((m_state & BE_VFRAMEBUF_PLAYING) != 0) {
			m_mutex->Lock();
			m_state &= ~BE_VFRAMEBUF_PLAYING;
			m_mutex->Unlock();
		} else {
			result = false;
		}
		break;
	case BE_COMMAND_PREPARE:
	case BE_COMMAND_DISCARD:
		break;
	case BE_COMMAND_FLUSH:
		if ((m_state & BE_VFRAMEBUF_PLAYING) != 0) {
			m_mutex->Lock();
			m_state |= BE_VFRAMEBUF_FLUSHING;
			m_mutex->Unlock();
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
		} else {
			result = false;
		}
		break;
	case BE_COMMAND_SEEK:
		if ((m_state & BE_VFRAMEBUF_PLAYING) != 0) {
			seek = &static_cast<BeSeekMessage *>(message)->m_seek;
			if ((seek->fields & BE_SEEK_HAS_TIME) != 0 || (seek->fields & BE_SEEK_HAS_OTHER) != 0) {
				m_mutex->Lock();
				m_state |= BE_VFRAMEBUF_FLUSHING;
				m_mutex->Unlock();
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
			}
		} else {
			result = false;
		}
		break;
	default:
		break;
	}
	if (result && m_outPort != 0 && m_outPort->m_peer != 0)
		result = BePortBase::SendThrough(m_outPort, message->AddRef());
	switch (id) {
	case BE_COMMAND_PLAY:
	case BE_COMMAND_PAUSE:
	case BE_COMMAND_PREPARE:
	case BE_COMMAND_DISCARD:
		break;
	case BE_COMMAND_FLUSH:
		if ((m_state & BE_VFRAMEBUF_PLAYING) != 0) {
			m_mutex->Lock();
			m_state &= ~BE_VFRAMEBUF_FLUSHING;
			m_mutex->Unlock();
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
		}
		break;
	case BE_COMMAND_SEEK:
		if ((m_state & BE_VFRAMEBUF_PLAYING) != 0) {
			seek = &static_cast<BeSeekMessage *>(message)->m_seek;
			if ((seek->fields & BE_SEEK_HAS_TIME) != 0 || (seek->fields & BE_SEEK_HAS_OTHER) != 0) {
				m_mutex->Lock();
				m_state &= ~BE_VFRAMEBUF_FLUSHING;
				m_mutex->Unlock();
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
			}
		}
		break;
	default:
		break;
	}
	return result;
}

static BeAvComponent *beVframebufCreate(int kind, BePropertySet *properties)
{
	if (g_beVframebufCapabilities == 0 || kind != BE_KIND_VFRAMEBUF ||
	    !g_beVframebufCapabilities->AcceptsAll(properties))
		return 0;
	return new BeVframebuf;
}

BeVframebufInPort::~BeVframebufInPort()
{
	Close();
}

BeVframebufOutPort::~BeVframebufOutPort()
{
	Close();
}
