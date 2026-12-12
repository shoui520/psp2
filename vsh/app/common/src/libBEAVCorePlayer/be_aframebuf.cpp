/*
 * The audio frame buffer component: see be_aframebuf.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_aframebuf.h"
#include "be_adec.h"
#include "be_auman.h"
#include "be_codec_property.h"
#include "be_component_info.h"
#include "be_mport_property.h"
#include "be_kind.h"

BePropertySet *g_beAframebufCapabilities;
BePropertySet *g_beAframebufInportCapabilities;
BePropertySet *g_beAframebufOutportCapabilities;

static BeAvComponent *beAframebufCreate(int kind, BePropertySet *properties);

/* The slots a frame queue starts with for count frames. */
static inline int beAframebufSlots(int count)
{
	if (count < BE_AFRAMEBUF_MIN_SLOTS)
		return BE_AFRAMEBUF_MIN_SLOTS;
	if (count > BE_AFRAMEBUF_MAX_SLOTS)
		return BE_AFRAMEBUF_MAX_SLOTS;
	return count;
}

BeAframebuf::BeAframebuf()
	: m_inPort(0), m_outPort(0), m_mutex(0), m_extBuffer(false), m_buffer(0), m_count(0),
	  m_holdCount(0), m_size(-1), m_state(0)
{
	m_kind = BE_KIND_AFRAMEBUF;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAframebuf::Close()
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
	if (!m_extBuffer && m_buffer != 0)
		beFree(m_buffer);
	m_extBuffer = false;
	m_buffer = 0;
	m_holdCount = 0;
	m_size = -1;
	m_count = 0;
	m_owner = 0;
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	return true;
}

BeAframebuf::~BeAframebuf()
{
	Close();
}

bool BeAframebuf::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *size;
	BeProperty *align;
	BeProperty *extBuffer;
	BeProperty *count;
	BeProperty *holdCount;
	SceUInt32 alignment;
	SceUInt32 index;
	bool added;

	if (g_beAframebufCapabilities == 0 || !g_beAframebufCapabilities->AcceptsAll(properties))
		return false;
	if (m_properties != 0)
		return false;
	m_inPort = 0;
	m_outPort = 0;
	size = properties->Find("aframebuf-size");
	align = properties->Find("aframebuf-align");
	extBuffer = properties->Find("aframebuf-extbuf");
	count = properties->Find("aframebuf-count");
	holdCount = properties->Find("aframebuf-hold-cnt");
	if (size == 0 || count == 0 || holdCount == 0)
		return false;
	m_size = size->GetValue(0)->value.uint32Value;
	m_count = count->GetValue(0)->value.uint32Value;
	m_holdCount = holdCount->GetValue(0)->value.uint32Value;
	m_properties = new BePropertySet;
	if (m_properties == 0) {
		m_holdCount = 0;
		m_size = -1;
		m_count = 0;
		return false;
	}
	if (!m_properties->Init() || !properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		m_holdCount = 0;
		m_size = -1;
		m_count = 0;
		return false;
	}
	if (!m_free.Init(beAframebufSlots(m_count), 0) ||
	    !m_used.Init(beAframebufSlots(m_count), 0)) {
		m_free.Term(true);
		m_used.Term(true);
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		m_holdCount = 0;
		m_size = -1;
		m_count = 0;
		return false;
	}
	m_extBuffer = false;
	if (extBuffer != 0 && extBuffer->GetValue(0)->value.binary.data != 0) {
		m_extBuffer = true;
		m_buffer = static_cast<SceUInt8 *>(extBuffer->GetValue(0)->value.binary.data);
	} else {
		if (align != 0 && (alignment = align->GetValue(0)->value.uint32Value) != 0)
			m_buffer = static_cast<SceUInt8 *>(beMemalign(alignment, m_count * m_size));
		else
			m_buffer = static_cast<SceUInt8 *>(beMalloc(m_count * m_size));
		if (m_buffer == 0) {
			m_free.Term(true);
			m_used.Term(true);
			if (m_properties != 0)
				delete m_properties;
			m_properties = 0;
			m_holdCount = 0;
			m_size = -1;
			m_count = 0;
			return false;
		}
	}
	added = true;
	for (index = 0; index < m_count; index++) {
		if (!m_free.Add(m_buffer + m_size * index)) {
			added = false;
			break;
		}
	}
	if (added) {
		m_mutex = new BeMutex;
		if (m_mutex != 0 && m_mutex->Create() == 0) {
			m_owner = owner;
			m_mutex->Lock();
			m_state = BE_AFRAMEBUF_OPEN;
			m_mutex->Unlock();
			return true;
		}
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
	}
	if (!m_extBuffer && m_buffer != 0)
		beFree(m_buffer);
	m_buffer = 0;
	m_free.Term(true);
	m_used.Term(true);
	if (m_properties != 0)
		delete m_properties;
	m_holdCount = 0;
	m_size = -1;
	m_count = 0;
	m_extBuffer = false;
	return false;
}

bool BeAframebuf::OnPayloadArrived(int count, BePortBase *port)
{
	BePayload *payload;
	BeComponentLink *links;

	if (port == m_inPort && m_outPort != 0 && (m_state & BE_AFRAMEBUF_PLAYING) != 0 &&
	    (m_state & BE_AFRAMEBUF_FLUSHING) == 0) {
		payload = 0;
		if (!m_inPort->m_paused && m_inPort->Pull(&payload, 0) && payload != 0) {
			links = payload->m_links;
			if (links != 0 && links->FindByKind(BE_DESC_KIND_END) != 0 &&
			    payload->m_links->FindByKind(BE_DESC_KIND_END)->m_desc != 0) {
				BeLastFrameEvent lastFrame;

				lastFrame.m_data.flag = false;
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

bool BeAframebuf::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BeAframebuf::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BeAframebufOutPort::BeAframebufOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAframebufInPort::BeAframebufInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePortBase *BeAframebuf::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BePort *port;
	BeAframebufOutPort *outPort;
	BeAframebufInPort *inPort;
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
		outPort = new BeAframebufOutPort;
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
	inPort = new BeAframebufInPort;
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

BePortBase *BeAframebuf::GetPort(BePropertySet *properties)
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

static inline void beAframebufInportCapabilitiesDestroy(void)
{
	if (g_beAframebufInportCapabilities != 0) {
		delete g_beAframebufInportCapabilities;
		g_beAframebufInportCapabilities = 0;
	}
}

static inline void beAframebufOutportCapabilitiesDestroy(void)
{
	if (g_beAframebufOutportCapabilities != 0) {
		delete g_beAframebufOutportCapabilities;
		g_beAframebufOutportCapabilities = 0;
	}
}

/*
 * A port's capabilities, made in *capabilities on first use: any port number and kind, audio
 * frames, and the data cap dataCap.
 */
static inline BePropertySet *beAframebufPortCapabilitiesGet(BePropertySet **capabilities,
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
			if (!dataId->Set(BE_AVDATAID_AFRAME) || !set->Add(dataId)) {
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
 * count and hold count, the stream's channel count and sample size, the alignment and the
 * external buffer. 0 when they cannot be made.
 */
static inline BePropertySet *beAframebufCapabilitiesGet(void)
{
	BeProperty *property;

	if (g_beAframebufCapabilities == 0) {
		g_beAframebufCapabilities = new BePropertySet;
		if (g_beAframebufCapabilities == 0 || !g_beAframebufCapabilities->Init()) {
			if (g_beAframebufCapabilities != 0)
				delete g_beAframebufCapabilities;
			g_beAframebufCapabilities = 0;
			return 0;
		}
		do {
			property = new BeFramebufProperty;
			if (property == 0 || !g_beAframebufCapabilities->Add(property))
				break;
			property = new BeAframebufSizeProperty;
			if (property == 0 ||
			    !static_cast<BeAframebufSizeProperty *>(property)->SetSupported() ||
			    !g_beAframebufCapabilities->Add(property))
				break;
			property = new BeAframebufCountProperty;
			if (property == 0 ||
			    !static_cast<BeAframebufCountProperty *>(property)->SetSupported() ||
			    !g_beAframebufCapabilities->Add(property))
				break;
			property = new BeAframebufHoldCountProperty;
			if (property == 0 ||
			    !static_cast<BeAframebufHoldCountProperty *>(property)->SetSupported() ||
			    !g_beAframebufCapabilities->Add(property))
				break;
			property = new BeAudioChannelCountProperty;
			if (property == 0 ||
			    !static_cast<BeAudioChannelCountProperty *>(property)->SetSupported() ||
			    !g_beAframebufCapabilities->Add(property))
				break;
			property = new BeAudioSampleSizeProperty;
			if (property == 0 ||
			    !static_cast<BeAudioSampleSizeProperty *>(property)->SetSupported() ||
			    !g_beAframebufCapabilities->Add(property))
				break;
			property = new BeAframebufAlignProperty;
			if (property == 0 ||
			    !static_cast<BeAframebufAlignProperty *>(property)->SetSupported() ||
			    !g_beAframebufCapabilities->Add(property))
				break;
			property = new BeAframebufExtBufProperty;
			if (property == 0 ||
			    !static_cast<BeAframebufExtBufProperty *>(property)->SetSupported() ||
			    !g_beAframebufCapabilities->Add(property))
				break;
			return g_beAframebufCapabilities;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beAframebufCapabilities != 0)
			delete g_beAframebufCapabilities;
		g_beAframebufCapabilities = 0;
		return 0;
	}
	return g_beAframebufCapabilities;
}

BeComponentCreator beAframebufRegister(void)
{
	if (beAframebufPortCapabilitiesGet(&g_beAframebufInportCapabilities, 0) == 0)
		return 0;
	if (beAframebufPortCapabilitiesGet(&g_beAframebufOutportCapabilities, 1) == 0) {
		beAframebufInportCapabilitiesDestroy();
		return 0;
	}
	if (beAframebufCapabilitiesGet() == 0)
		return 0;
	if (beComponentRegister(BE_KIND_AFRAMEBUF, beAframebufCreate, g_beAframebufCapabilities) ==
	    true)
		return beAframebufCreate;
	return 0;
}

void beAframebufUnregister(void)
{
	beComponentUnregister(BE_KIND_AFRAMEBUF);
	if (g_beAframebufCapabilities != 0) {
		delete g_beAframebufCapabilities;
		g_beAframebufCapabilities = 0;
	}
	beAframebufInportCapabilitiesDestroy();
	beAframebufOutportCapabilitiesDestroy();
}

bool BeAframebuf::GetInfo(BeComponentInfo *info)
{
	BeAframebufInfo *aframebufInfo;

	if (info == 0 || info->m_kind != m_kind)
		return false;
	aframebufInfo = static_cast<BeAframebufInfo *>(info);
	aframebufInfo->m_frameSize = m_size;
	aframebufInfo->m_frameCount = m_count;
	aframebufInfo->m_holdCount = m_holdCount;
	aframebufInfo->m_freeCount = m_free.Count();
	aframebufInfo->m_usedCount = m_used.Count();
	return true;
}

bool BeAframebuf::HandleMessage(BeMessage *message, BePortBase *port)
{
	BeAudioFrameBufferRequest *request;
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
	case BE_MESSAGE_AFRAME_BUFFER:
		if (m_inPort == 0 || (m_state & BE_AFRAMEBUF_PLAYING) == 0)
			break;
		request = &static_cast<BeAudioFrameBufferMessage *>(message)->m_request;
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

bool BeAframebuf::HandleCommand(BeMessage *message)
{
	BePropertySet *portProperties;
	BeProperty *portProperty;
	BeSeekRequest *seek;
	int id;
	bool result;

	if (message == 0 || m_mutex == 0)
		return true;
	result = true;
	id = message->GetId();
	switch (id) {
	case BE_COMMAND_PLAY:
		if ((m_state & BE_AFRAMEBUF_OPEN) == 0) {
			result = false;
			break;
		}
		if (m_outPort == 0 && (m_state & BE_AFRAMEBUF_PLAYING) == 0) {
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
				if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_AFRAME) ||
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
				m_state |= BE_AFRAMEBUF_PLAYING;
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
		if ((m_state & BE_AFRAMEBUF_PLAYING) != 0) {
			m_mutex->Lock();
			m_state &= ~BE_AFRAMEBUF_PLAYING;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_PREPARE:
	case BE_COMMAND_DISCARD:
		break;
	case BE_COMMAND_FLUSH:
		if ((m_state & BE_AFRAMEBUF_PLAYING) != 0) {
			m_mutex->Lock();
			m_state |= BE_AFRAMEBUF_FLUSHING;
			m_mutex->Unlock();
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
		}
		break;
	case BE_COMMAND_SEEK:
		if ((m_state & BE_AFRAMEBUF_PLAYING) != 0) {
			seek = &static_cast<BeSeekMessage *>(message)->m_seek;
			if ((seek->fields & BE_SEEK_HAS_TIME) != 0 || (seek->fields & BE_SEEK_HAS_OTHER) != 0) {
				m_mutex->Lock();
				m_state |= BE_AFRAMEBUF_FLUSHING;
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
		if ((m_state & BE_AFRAMEBUF_PLAYING) != 0) {
			m_mutex->Lock();
			m_state &= ~BE_AFRAMEBUF_FLUSHING;
			m_mutex->Unlock();
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
		}
		break;
	case BE_COMMAND_SEEK:
		if ((m_state & BE_AFRAMEBUF_PLAYING) != 0) {
			seek = &static_cast<BeSeekMessage *>(message)->m_seek;
			if ((seek->fields & BE_SEEK_HAS_TIME) != 0 || (seek->fields & BE_SEEK_HAS_OTHER) != 0) {
				m_mutex->Lock();
				m_state &= ~BE_AFRAMEBUF_FLUSHING;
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

static BeAvComponent *beAframebufCreate(int kind, BePropertySet *properties)
{
	if (g_beAframebufCapabilities == 0 || kind != BE_KIND_AFRAMEBUF ||
	    !g_beAframebufCapabilities->AcceptsAll(properties))
		return 0;
	return new BeAframebuf;
}

BeAframebufInPort::~BeAframebufInPort()
{
	Close();
}

BeAframebufOutPort::~BeAframebufOutPort()
{
	Close();
}
