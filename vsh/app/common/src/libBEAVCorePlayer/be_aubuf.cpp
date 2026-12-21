/*
 * The access-unit buffer component: see be_aubuf.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include <kernel/error.h>
#include "be_aubuf.h"
#include "be_adec.h"
#include "be_vdec.h"
#include "be_auman.h"
#include "be_avstream_desc.h"
#include "be_cc_component.h"
#include "be_component_info.h"
#include "be_mport_property.h"
#include "be_parser_registry.h"
#include "be_stream_kind.h"
#include "be_kind.h"

BePropertySet *g_beQueuePortCapabilities;
BePropertySet *g_beAubufCapabilities;
BePropertySet *g_beAubufInportCapabilities;
BePropertySet *g_beAubufOutportCapabilities;

static BeAvComponent *beAubufCreate(int kind, BePropertySet *properties);

/* Takes the closed-caption data descriptor out of *chain and releases it. */
static inline void beAubufDropCcData(BeComponentLink **chain, BeComponentDescRegistry *registry)
{
	BeComponentLink *link;
	BeComponentLink *previous = 0;
	BeComponentLink *next;

	for (link = *chain; link != 0; link = next) {
		next = link->m_next;
		if (link->m_desc != 0 && link->m_desc->m_kind == BE_DESC_KIND_CC_DATA) {
			if (previous != 0)
				previous->SetNext(next);
			else
				*chain = link->m_next;
			link->SetNext(0);
			registry->Release(link);
			return;
		}
		previous = link;
	}
}

BeAubuf::BeAubuf()
{
	m_inPort = 0;
	m_outPort = 0;
	m_ccPort = 0;
	m_buffer = 0;
	m_extBuffer = false;
	m_dataEnd = 0;
	m_readOffset = -1;
	m_mutex = 0;
	m_sentOffset = 0;
	m_parser = 0;
	m_size = -1;
	m_state = 0;
	m_sequence = 0;
	m_recursion = 0;
	m_maxRecursion = BE_AUBUF_MAX_RECURSION;
	m_drained = false;
	m_speed = BE_AUBUF_NORMAL_SPEED;
	m_maxAuSize = 0;
	m_kind = BE_KIND_AUBUF;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAubuf::Close()
{
	BeComponentDescRegistry *registry = g_beComponentDescRegistry;

	if (m_mutex != 0) {
		m_mutex->Lock();
		if (registry != 0 && m_sequence != 0)
			registry->Release(m_sequence);
		m_dataEnd = 0;
		m_readOffset = -1;
		m_sentOffset = 0;
		m_size = -1;
		m_state = 0;
		m_mutex->Signal(BE_AUBUF_COND_SPACE);
		m_mutex->Signal(BE_AUBUF_COND_UNIT);
		m_mutex->Unlock();
		m_mutex->Delete();
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
	}
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	if (m_outPort != 0) {
		delete m_outPort;
		m_outPort = 0;
	}
	if (m_ccPort != 0) {
		delete m_ccPort;
		m_ccPort = 0;
	}
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	if (!m_extBuffer && m_buffer != 0)
		beFree(m_buffer);
	m_extBuffer = false;
	m_buffer = 0;
	m_dataEnd = 0;
	m_readOffset = -1;
	m_sentOffset = 0;
	m_size = -1;
	if (m_parser != 0) {
		delete m_parser;
		m_parser = 0;
	}
	m_units.Term();
	m_owner = 0;
	return false;
}

BeAubuf::~BeAubuf()
{
	Close();
}

bool BeAubuf::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *stream;
	BeProperty *size;
	BeProperty *align;
	BeProperty *elemType;
	BeProperty *extBuffer;
	BeProperty *maxRecursion;
	SceUInt32 alignment;
	SceUInt64 tag;
	int kind;
	char tagName[sizeof(tag) + 1];

	if (g_beAubufCapabilities == 0 || !g_beAubufCapabilities->AcceptsAll(properties))
		return false;
	if (owner == 0)
		return false;
	if (m_properties != 0)
		return false;
	m_inPort = 0;
	m_outPort = 0;
	m_ccPort = 0;
	stream = properties->Find("aubuf");
	size = properties->Find("aubuf-size");
	align = properties->Find("aubuf-align");
	elemType = properties->Find("aubuf-elemtype");
	extBuffer = properties->Find("aubuf-extbuf");
	maxRecursion = properties->Find("aubuf-procau-maxrecur");
	if (size == 0 || elemType == 0 || stream == 0)
		return false;
	m_size = size->GetValue(0)->value.int32Value;
	kind = elemType->GetValue(0)->value.int32Value;
	tag = stream->GetValue(0)->value.uint64Value;
	m_parser = beCreateParser(kind, tag);
	if (m_parser == 0) {
		g_beClibMemcpy(tagName, &tag, sizeof(tag));
		m_size = -1;
		return false;
	}
	m_properties = new BePropertySet;
	if (m_properties == 0) {
		if (m_parser != 0) {
			delete m_parser;
			m_parser = 0;
		}
		m_size = -1;
		return false;
	}
	if (!m_properties->Init() || !properties->CopyTo(m_properties) || !m_units.Init()) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		if (m_parser != 0) {
			delete m_parser;
			m_parser = 0;
		}
		m_size = -1;
		return false;
	}
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create(BE_AUBUF_COND_COUNT) != 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		m_units.Term();
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		if (m_parser != 0) {
			delete m_parser;
			m_parser = 0;
		}
		m_size = -1;
		return false;
	}
	m_buffer = 0;
	m_extBuffer = false;
	if (extBuffer != 0 &&
	    (m_buffer = static_cast<SceUInt8 *>(extBuffer->GetValue(0)->value.binary.data)) != 0) {
		m_extBuffer = true;
	} else {
		alignment = 0;
		if (align != 0)
			alignment = align->GetValue(0)->value.uint32Value;
		if (alignment != 0)
			m_buffer = static_cast<SceUInt8 *>(beMemalign(alignment, m_size));
		else
			m_buffer = static_cast<SceUInt8 *>(beMalloc(m_size));
		if (m_buffer == 0) {
			if (m_mutex != 0) {
				delete m_mutex;
				m_mutex = 0;
			}
			m_units.Term();
			if (m_properties != 0)
				delete m_properties;
			m_properties = 0;
			if (m_parser != 0) {
				delete m_parser;
				m_parser = 0;
			}
			m_size = -1;
			return false;
		}
	}
	if (maxRecursion != 0)
		m_maxRecursion = maxRecursion->GetValue(0)->value.int32Value;
	m_dataEnd = 0;
	m_readOffset = -1;
	m_sentOffset = 0;
	m_speed = BE_AUBUF_NORMAL_SPEED;
	m_maxAuSize = 0;
	m_owner = owner;
	if (m_mutex != 0)
		m_mutex->Lock();
	m_state = BE_AUBUF_OPEN;
	if (m_mutex != 0)
		m_mutex->Unlock();
	return true;
}

void BeAubuf::ShiftUnits(int size)
{
	BeAubufUnit *unit;

	for (unit = m_units.First(); unit != 0; unit = m_units.Next())
		unit->offset -= size;
}

BeComponentLink *BeAubuf::TakeUnitLinks(int start, int end)
{
	BeAubufUnit *unit;
	BeComponentLink *links = 0;

	for (unit = m_units.Front(); unit != 0; unit = m_units.Front()) {
		if (unit->offset >= end)
			break;
		if (unit->links != 0) {
			if (links == 0) {
				links = unit->links;
			} else {
				if (unit->offset + unit->size > end)
					return links;
				links->Append(unit->links);
			}
		}
		m_units.RemoveFront();
		beFree(unit);
	}
	return links;
}

void BeAubuf::DropUnits(int start, int end)
{
	BeAubufUnit *unit = m_units.Front();
	BeComponentDescRegistry *registry = g_beComponentDescRegistry;
	int unitEnd;

	while (registry != 0 && unit != 0) {
		unitEnd = unit->offset + unit->size;
		if (unitEnd <= start || unitEnd > end)
			break;
		m_units.RemoveFront();
		if (unit->links != 0 && unit->links->FindByKind(BE_DESC_KIND_AU_SEQUENCE) != 0) {
			if (m_sequence != 0)
				registry->Release(m_sequence);
			m_sequence = registry->Duplicate(unit->links->FindByKind(BE_DESC_KIND_AU_SEQUENCE));
		}
		registry->Release(unit->links);
		beFree(unit);
		unit = m_units.Front();
		if (m_sequence != 0 && unit != 0) {
			if (unit->links == 0)
				unit->links = m_sequence;
			else if (unit->links->FindByKind(BE_DESC_KIND_AU_SEQUENCE) != 0)
				registry->Release(m_sequence);
			else
				unit->links->Append(m_sequence);
			m_sequence = 0;
		}
	}
}

void BeAubuf::ProcessAu(bool final)
{
	BeMediaFrame frame;
	BeComponentDescRegistry *registry;
	BeComponentLink *link;
	BeComponentLink *links;
	BeCcDataRefDesc *ccData;
	BePayload *payload;
	SceUInt8 *start;
	SceUInt32 available;
	int skip;
	int result;
	bool queued;

	m_recursion++;
	if (m_recursion >= m_maxRecursion) {
		m_recursion--;
		return;
	}
	if ((m_state & BE_AUBUF_PLAYING) == 0 || (m_state & BE_AUBUF_FLUSHING) != 0) {
		m_recursion--;
		return;
	}
	if (m_parser == 0) {
		m_recursion--;
		return;
	}
	if (m_sentOffset < 0 || m_dataEnd > m_size) {
		m_recursion--;
		return;
	}
	if (m_sentOffset == m_dataEnd) {
		m_recursion--;
		return;
	}
	if (m_mutex != 0)
		m_mutex->Lock();
	frame.data = m_buffer + m_sentOffset;
	frame.format = 0;
	available = m_dataEnd - m_sentOffset;
	frame.size = available;
	result = m_parser->Parse(&frame, final);
	registry = g_beComponentDescRegistry;
	queued = false;
	if (result < 0) {
		if (result >= -1 && frame.data != 0) {
			start = m_buffer + m_sentOffset;
			skip = frame.data - start;
			if (available > frame.size)
				g_beClibMemmove(start, frame.data + frame.size, available - frame.size - skip);
			m_dataEnd = m_sentOffset + available - (frame.size + skip);
			DropUnits(m_sentOffset, m_sentOffset + frame.size + skip);
			ShiftUnits(frame.size + skip);
			if (m_dataEnd - m_sentOffset > 0) {
				if (m_mutex != 0)
					m_mutex->Unlock();
				ProcessAu(false);
				m_recursion--;
				return;
			}
		}
	} else if (result == 0 && frame.data != 0 && registry != 0) {
		skip = frame.data - m_buffer - m_sentOffset;
		payload = new BePayload;
		link = registry->Create(BE_DESC_KIND_AU_PICTURE);
		if (payload != 0 && link != 0 && link->m_desc != 0) {
			if (skip != 0)
				DropUnits(m_sentOffset, m_sentOffset + skip);
			links = TakeUnitLinks(m_sentOffset + skip, m_sentOffset + skip + frame.size);
			static_cast<BeAuPictureDesc *>(link->m_desc)->m_data.pictureType = frame.type;
			if (links != 0)
				links->Append(link);
			else
				links = link;
			if (frame.format != 0) {
				if (frame.format->FindByKind(BE_DESC_KIND_CC_DATA) != 0 &&
				    frame.format->FindByKind(BE_DESC_KIND_CC_DATA)->m_desc != 0) {
					BeCcDataMessage message;

					ccData = static_cast<BeCcDataRefDesc *>(
						frame.format->FindByKind(BE_DESC_KIND_CC_DATA)->m_desc);
					message.m_request.data = ccData->m_data.data;
					message.m_request.size = ccData->m_data.size;
					if (m_ccPort != 0 && BePortBase::SendThrough(m_ccPort, &message)) {
						ccData->m_data.component = m_ccPort->m_peer->m_component;
						ccData->m_data.number = message.m_request.number;
					} else {
						beAubufDropCcData(&frame.format, registry);
					}
				}
				links->Append(frame.format);
			}
			if ((int)frame.size > m_maxAuSize)
				m_maxAuSize = frame.size;
			if (payload->Set(frame.data, frame.size, 1, BE_AVDATAID_ACESUNIT, links, this)) {
				if (m_readOffset == -1)
					m_readOffset = m_sentOffset + skip;
				m_sentOffset = m_sentOffset + skip + frame.size;
				queued = true;
				if (m_outPort != 0) {
					m_outPort->Push(payload, 0);
					m_mutex->Signal(BE_AUBUF_COND_UNIT);
				}
			} else {
				delete payload;
				registry->Release(links);
			}
		} else {
			if (payload != 0)
				delete payload;
			registry->Release(link);
		}
	}
	if (m_mutex != 0)
		m_mutex->Unlock();
	if (queued && m_dataEnd - m_sentOffset > 0)
		ProcessAu(final);
	m_recursion--;
}

void BeAubuf::WaitSpace(bool *wrap, int size)
{
	int room;
	int error;

	ProcessAu(false);
	while (m_readOffset != -1) {
		*wrap = false;
		if (m_readOffset > m_dataEnd) {
			room = m_readOffset - m_dataEnd;
		} else {
			room = m_size - m_dataEnd;
			if (size > room) {
				*wrap = true;
				room = m_readOffset;
			}
		}
		if (size <= room)
			break;
		error = m_mutex->Wait(BE_AUBUF_COND_SPACE, BE_AUBUF_WAIT_MS);
		if ((m_state & BE_AUBUF_PLAYING) == 0 || (m_state & BE_AUBUF_FLUSHING) != 0)
			break;
		if (error == 0)
			ProcessAu(false);
		else if (error != SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			beOsSleepMs(BE_AUBUF_WAIT_MS);
	}
}

bool BeAubuf::OnPayloadArrived(int count, BePortBase *port)
{
	BeComponentDescRegistry *registry;
	BeComponentLink *links;
	BeComponentLink *unitLinks;
	BePayload *payload;
	BePayload *unit;
	BeAubufUnit *entry;
	BeProperty *property;
	SceUInt8 *data;
	SceUInt32 size;
	int unitSize;
	int elemType;
	int start;
	int remaining;
	bool wrap;

	if (port == m_inPort && (m_state & BE_AUBUF_PLAYING) != 0 &&
	    (m_state & BE_AUBUF_FLUSHING) == 0) {
		registry = g_beComponentDescRegistry;
		if (m_parser != 0 && m_buffer != 0 && m_mutex != 0 && registry != 0) {
			payload = 0;
			if (!m_inPort->m_paused && m_inPort->Pull(&payload, 0)) {
				links = payload->m_links;
				size = payload->m_size;
				if (links->FindByKind(BE_DESC_KIND_AU_SEQUENCE) != 0) {
					ProcessAu(true);
					if (m_dataEnd - m_sentOffset > 0) {
						if (m_mutex != 0)
							m_mutex->Lock();
						unit = new BePayload;
						if (unit != 0) {
							unitLinks = TakeUnitLinks(m_sentOffset, m_dataEnd);
							unitSize = m_dataEnd - m_sentOffset;
							if (unitSize > m_maxAuSize)
								m_maxAuSize = unitSize;
							if (unit->Set(m_buffer + m_sentOffset, unitSize, 1,
								      BE_AVDATAID_ACESUNIT, unitLinks, this) &&
							    (m_sentOffset = m_dataEnd, m_outPort != 0)) {
								m_outPort->Push(unit, 0);
								m_mutex->Signal(BE_AUBUF_COND_UNIT);
							} else {
								delete unit;
								registry->Release(unitLinks);
							}
						}
						if (m_mutex != 0)
							m_mutex->Unlock();
					}
					property = 0;
					if (m_properties != 0)
						property = m_properties->Find("aubuf-elemtype");
					elemType = -1;
					if (property != 0 && property->GetValue(0) != 0)
						elemType = property->GetValue(0)->value.int32Value;
					ResetParser(elemType);
				}
				if (links->FindByKind(BE_DESC_KIND_AU) != 0) {
					ProcessAu(true);
					if ((m_state & BE_AUBUF_PLAYING) == 0) {
						if (payload != 0)
							delete payload;
						return true;
					}
				} else if (m_maxAuSize > 0 && m_dataEnd - m_sentOffset > m_maxAuSize) {
					ProcessAu(false);
				}
				m_mutex->Lock();
				if (m_dataEnd < 0)
					m_dataEnd = 0;
				if (size + m_dataEnd > (SceUInt32)m_size) {
					wrap = false;
					WaitSpace(&wrap, m_dataEnd - m_sentOffset + size);
					if ((m_state & BE_AUBUF_PLAYING) == 0 || (m_state & BE_AUBUF_FLUSHING) != 0) {
						m_mutex->Unlock();
						if (payload != 0)
							delete payload;
						return false;
					}
					if (!wrap && m_readOffset != -1) {
						m_mutex->Unlock();
						ProcessAu(false);
						if (payload != 0)
							delete payload;
						return false;
					}
					start = m_sentOffset;
					data = m_buffer;
					remaining = m_dataEnd - start;
					ShiftUnits(start);
					g_beClibMemmove(data, data + start, remaining);
					m_dataEnd = remaining;
					m_sentOffset = 0;
				}
				while (size + m_dataEnd >= (SceUInt32)m_readOffset && m_readOffset != -1 &&
				       m_readOffset > m_dataEnd) {
					m_mutex->Wait(BE_AUBUF_COND_SPACE, BE_AUBUF_WAIT_MS);
					if ((m_state & BE_AUBUF_FLUSHING) != 0 || (m_state & BE_AUBUF_PLAYING) == 0) {
						m_mutex->Unlock();
						if (payload != 0)
							delete payload;
						return true;
					}
				}
				if (links == 0) {
					entry = m_units.Back();
					if (entry != 0)
						entry->size += size;
				} else {
					entry = static_cast<BeAubufUnit *>(beMalloc(sizeof(BeAubufUnit)));
					if (entry != 0) {
						entry->offset = m_dataEnd;
						entry->size = size;
						entry->links = registry->Duplicate(links);
						if (m_sequence != 0) {
							if (entry->links == 0)
								entry->links = m_sequence;
							else if (entry->links->FindByKind(BE_DESC_KIND_AU_SEQUENCE) != 0)
								registry->Release(m_sequence);
							else
								entry->links->Append(m_sequence);
						}
						m_sequence = 0;
						if (!m_units.PushBack(entry) && entry != 0)
							beFree(entry);
					}
				}
				g_beClibMemcpy(m_buffer + m_dataEnd, payload->m_data, size);
				m_dataEnd += size;
				m_mutex->Unlock();
				if (payload != 0)
					delete payload;
			}
		}
	}
	return port == m_inPort || port == 0;
}

bool BeAubuf::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BeAubuf::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BeAubufOutPort::BeAubufOutPort() : m_feeding(false), m_bytes(0)
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	m_times.dts = -1;
	m_times.pts = -1;
	m_times.invalidTime = -1;
}

BeAubufInPort::BeAubufInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePortBase *BeAubuf::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BePort *port;
	BeAubufOutPort *outPort;
	BeMportNoProperty *number;
	int elemType;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	port = 0;
	if (kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_INPUT) {
		if (m_outPort == 0) {
			outPort = new BeAubufOutPort;
			port = outPort;
			if (outPort != 0) {
				if (!outPort->Open(this, properties)) {
					delete outPort;
					port = 0;
				} else {
					number = new BeMportNoProperty;
					if (number != 0 && number->Set(0) && outPort->AddProperty(number)) {
						m_outPort = outPort;
					} else {
						delete outPort;
						port = 0;
						if (number != 0)
							delete number;
					}
				}
			}
		}
		elemType = properties->Find("aubuf-elemtype")->GetValue(0)->value.int32Value;
		if (!beStreamKindIsSource(elemType) || m_ccPort != 0)
			return port;
		outPort = new BeAubufOutPort;
		port = outPort;
		if (outPort == 0)
			return port;
		if (!outPort->Open(this, properties)) {
			delete outPort;
			return 0;
		}
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(0) && outPort->AddProperty(number)) {
			m_ccPort = outPort;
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
	port = new BeAubufInPort;
	if (port == 0)
		return port;
	if (!port->Open(this, properties)) {
		delete port;
		return 0;
	}
	number = new BeMportNoProperty;
	if (number != 0 && number->Set(0) && static_cast<BeAubufInPort *>(port)->AddProperty(number)) {
		m_inPort = static_cast<BeAubufInPort *>(port);
		return port;
	}
	delete port;
	port = 0;
	if (number != 0)
		delete number;
	return port;
}

BePortBase *BeAubuf::GetPort(BePropertySet *properties)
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

void BeAubuf::OnPayloadDeleted(BePayload *payload)
{
	SceUInt8 *data;
	SceUInt32 offset;
	int count;

	if (payload == 0)
		return;
	if (m_mutex != 0)
		m_mutex->Lock();
	data = static_cast<SceUInt8 *>(payload->m_data);
	if (data >= m_buffer) {
		offset = data - m_buffer;
		if (offset < (SceUInt32)m_size && (m_state & BE_AUBUF_PLAYING) != 0 &&
		    (m_state & BE_AUBUF_FLUSHING) == 0) {
			m_readOffset = offset + payload->m_size;
			count = 0;
			if (m_sentOffset == m_dataEnd && m_readOffset == m_sentOffset && m_outPort != 0 &&
			    (m_outPort->m_paused || (!m_outPort->GetPayloadCount(&count) && count == 0))) {
				m_dataEnd = 0;
				m_readOffset = -1;
				m_sentOffset = 0;
			}
			if (m_mutex != 0)
				m_mutex->Signal(BE_AUBUF_COND_SPACE);
		}
	}
	if (m_mutex != 0)
		m_mutex->Unlock();
}

static inline void beAubufInportCapabilitiesDestroy(void)
{
	if (g_beAubufInportCapabilities != 0) {
		delete g_beAubufInportCapabilities;
		g_beAubufInportCapabilities = 0;
	}
}

static inline void beAubufOutportCapabilitiesDestroy(void)
{
	if (g_beAubufOutportCapabilities != 0) {
		delete g_beAubufOutportCapabilities;
		g_beAubufOutportCapabilities = 0;
	}
}

/*
 * The input port's capabilities, made on first use: any port number and kind, the elementary
 * stream, no data cap, any element type.
 */
static inline BePropertySet *beAubufInportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BeAubufElemTypeProperty *elemType;

	if (g_beAubufInportCapabilities == 0) {
		g_beAubufInportCapabilities = new BePropertySet;
		if (g_beAubufInportCapabilities == 0)
			return 0;
		if (!g_beAubufInportCapabilities->Init()) {
			beAubufInportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beAubufInportCapabilities;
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
			elemType = new BeAubufElemTypeProperty;
			if (elemType == 0 || !elemType->SetSupported() ||
			    !g_beAubufInportCapabilities->Add(elemType))
				break;
			return g_beAubufInportCapabilities;
		} while (0);
		beAubufInportCapabilitiesDestroy();
		return 0;
	}
	return g_beAubufInportCapabilities;
}

/*
 * The output ports' capabilities, made on first use: any port number and kind, access units,
 * a data cap, any element type.
 */
static inline BePropertySet *beAubufOutportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BeAubufElemTypeProperty *elemType;

	if (g_beAubufOutportCapabilities == 0) {
		g_beAubufOutportCapabilities = new BePropertySet;
		if (g_beAubufOutportCapabilities == 0)
			return 0;
		if (!g_beAubufOutportCapabilities->Init()) {
			beAubufOutportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beAubufOutportCapabilities;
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
			if (!dataId->Set(BE_AVDATAID_ACESUNIT) || !capabilities->Add(dataId)) {
				delete dataId;
				break;
			}
			dataCap = new BeMportDataCapProperty;
			if (dataCap == 0)
				break;
			if (!dataCap->Set(1) || !capabilities->Add(dataCap)) {
				delete dataCap;
				break;
			}
			elemType = new BeAubufElemTypeProperty;
			if (elemType == 0 || !elemType->SetSupported() ||
			    !g_beAubufOutportCapabilities->Add(elemType))
				break;
			return g_beAubufOutportCapabilities;
		} while (0);
		beAubufOutportCapabilitiesDestroy();
		return 0;
	}
	return g_beAubufOutportCapabilities;
}

/*
 * The component's capabilities, made on first use: the stream, its element type, the buffer's
 * size, alignment and place, and the recursion depth. 0 when they cannot be made.
 */
static inline BePropertySet *beAubufCapabilitiesGet(void)
{
	BeProperty *property;

	if (g_beAubufCapabilities == 0) {
		g_beAubufCapabilities = new BePropertySet;
		if (g_beAubufCapabilities == 0 || !g_beAubufCapabilities->Init()) {
			if (g_beAubufCapabilities != 0)
				delete g_beAubufCapabilities;
			g_beAubufCapabilities = 0;
			return 0;
		}
		do {
			property = new BeAubufProperty;
			if (property == 0 || !static_cast<BeAubufProperty *>(property)->SetSupported() ||
			    !g_beAubufCapabilities->Add(property))
				break;
			property = new BeAubufElemTypeProperty;
			if (property == 0 ||
			    !static_cast<BeAubufElemTypeProperty *>(property)->SetSupported() ||
			    !g_beAubufCapabilities->Add(property))
				break;
			property = new BeAubufSizeProperty;
			if (property == 0 || !static_cast<BeAubufSizeProperty *>(property)->SetSupported() ||
			    !g_beAubufCapabilities->Add(property))
				break;
			property = new BeAubufAlignProperty;
			if (property == 0 || !static_cast<BeAubufAlignProperty *>(property)->SetSupported() ||
			    !g_beAubufCapabilities->Add(property))
				break;
			property = new BeAubufExtBufProperty;
			if (property == 0 ||
			    !static_cast<BeAubufExtBufProperty *>(property)->SetSupported() ||
			    !g_beAubufCapabilities->Add(property))
				break;
			property = new BeAubufProcAuMaxRecurProperty;
			if (property == 0 ||
			    !static_cast<BeAubufProcAuMaxRecurProperty *>(property)->SetSupported() ||
			    !g_beAubufCapabilities->Add(property))
				break;
			return g_beAubufCapabilities;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beAubufCapabilities != 0)
			delete g_beAubufCapabilities;
		g_beAubufCapabilities = 0;
		return 0;
	}
	return g_beAubufCapabilities;
}

BeComponentCreator beAubufRegister(void)
{
	if (beAubufInportCapabilitiesGet() == 0)
		return 0;
	if (beAubufOutportCapabilitiesGet() == 0) {
		beAubufInportCapabilitiesDestroy();
		return 0;
	}
	if (beAubufCapabilitiesGet() == 0) {
		beAubufInportCapabilitiesDestroy();
		beAubufOutportCapabilitiesDestroy();
		return 0;
	}
	if (beComponentRegister(BE_KIND_AUBUF, beAubufCreate, g_beAubufCapabilities) == true)
		return beAubufCreate;
	return 0;
}

void beAubufUnregister(void)
{
	beComponentUnregister(BE_KIND_AUBUF);
	if (g_beAubufCapabilities != 0) {
		delete g_beAubufCapabilities;
		g_beAubufCapabilities = 0;
	}
	beAubufInportCapabilitiesDestroy();
	beAubufOutportCapabilitiesDestroy();
}

bool BeAubuf::GetInfo(BeComponentInfo *info)
{
	BeAubufInfo *aubufInfo;

	if (info == 0 || info->m_kind != m_kind)
		return false;
	aubufInfo = static_cast<BeAubufInfo *>(info);
	aubufInfo->m_capacity = m_size;
	aubufInfo->m_readOffset = m_readOffset;
	aubufInfo->m_sentOffset = m_sentOffset;
	aubufInfo->m_dataSize = m_dataEnd;
	if (m_outPort == 0)
		aubufInfo->m_queued = 0;
	else if (!m_outPort->m_paused)
		m_outPort->GetPayloadCount(&aubufInfo->m_queued);
	aubufInfo->m_drained = m_drained;
	return true;
}

int BeAubuf::GetPeerKind(int elemType)
{
	BeComponent *source;
	int kind = 0;

	if (m_inPort != 0 && m_inPort->m_peer != 0 &&
	    (source = m_inPort->m_peer->m_component) != 0 && source->m_properties != 0 &&
	    (source->m_properties->Find("venc") != 0 || source->m_properties->Find("aenc") != 0))
		return BE_KIND_SYS_ENC;
	switch (elemType) {
	case 4:
		kind = BE_KIND_AVCDEC;
		break;
	case 10001:
		kind = BE_KIND_AC3DEC;
		break;
	case 10005:
	case 10006:
	case BE_STREAM_KIND_MP3:
		kind = BE_KIND_MP3DEC;
		break;
	case BE_STREAM_KIND_AAC:
		kind = BE_KIND_AACDEC;
		break;
	case 10010:
		kind = BE_KIND_DDPDEC;
		break;
	case 30001:
		kind = BE_KIND_CLOSED_CAPTION;
		break;
	default:
		break;
	}
	return kind;
}

bool BeAubuf::HandleMessage(BeMessage *message, BePortBase *port)
{
	BeComponentDescRegistry *registry;
	BeComponentLink *link;
	BeComponentLink *links;
	BeAubufUnit *unit;
	BePayload *payload;
	BeProperty *property;
	BeBufferStatus *status;
	BeAubufOutPort *outPort;
	SceUInt64 position;
	int size;
	bool result;

	if (message == 0)
		return false;
	result = true;
	switch (message->GetId()) {
	case BE_MESSAGE_FEED:
		result = false;
		if (m_outPort != 0) {
			m_outPort->m_feeding = static_cast<BeFeedMessage *>(message)->m_feed;
			result = true;
		}
		break;
	case BE_MESSAGE_BUFFER_QUERY:
		outPort = m_outPort;
		result = false;
		if (outPort != 0) {
			status = &static_cast<BeBufferQueryMessage *>(message)->m_status;
			status->count = outPort->m_bytes;
			status->duration = outPort->m_queue.Count();
			status->full = outPort->m_feeding;
			g_beClibMemcpy(&status->times, &outPort->m_times, sizeof(status->times));
			result = true;
		}
		break;
	case BE_MESSAGE_REPORT_PORTS:
		if (m_properties != 0 && m_outPort != 0 && m_outPort->m_peer == 0) {
			property = m_properties->Find("aubuf-elemtype");
			BePortEvent event;

			event.m_data.port = m_outPort;
			event.m_data.descKind = GetPeerKind(property->GetValue(0)->value.int32Value);
			beComponentSendEvent(this, &event);
		}
		break;
	case BE_MESSAGE_END_OF_STREAM:
		if (m_sentOffset < m_dataEnd && (m_state & BE_AUBUF_PLAYING) != 0 &&
		    (m_state & BE_AUBUF_FLUSHING) == 0) {
			result = false;
			registry = g_beComponentDescRegistry;
			if (m_parser != 0 && m_buffer != 0 && m_mutex != 0 && registry != 0) {
				link = registry->Create(BE_DESC_KIND_AVSTREAM_END);
				if (link != 0 && link->m_desc != 0) {
					position = static_cast<BeEndOfStreamMessage *>(message)->m_position;
					static_cast<BeAvStreamDesc *>(link->m_desc)->m_data.streamSize = position;
					static_cast<BeAvStreamDesc *>(link->m_desc)->m_data.position = position;
					unit = static_cast<BeAubufUnit *>(beMalloc(sizeof(BeAubufUnit)));
					if (unit != 0) {
						if (m_mutex != 0)
							m_mutex->Lock();
						unit->offset = m_dataEnd - 1;
						unit->size = 0;
						unit->links = registry->Duplicate(link);
						if (!m_units.PushBack(unit))
							beFree(unit);
						if (m_mutex != 0)
							m_mutex->Unlock();
					}
				}
				ProcessAu(true);
				if (m_dataEnd - m_sentOffset <= 0) {
					result = true;
					if (link != 0)
						registry->Release(link);
				} else {
					if (m_mutex != 0)
						m_mutex->Lock();
					payload = new BePayload;
					if (payload != 0 && link != 0 && link->m_desc != 0) {
						links = TakeUnitLinks(m_sentOffset, m_dataEnd);
						if (links != 0)
							links->Append(link);
						else
							links = link;
						size = m_dataEnd - m_sentOffset;
						if (size > m_maxAuSize)
							m_maxAuSize = size;
						if (payload->Set(m_buffer + m_sentOffset, size, 1, BE_AVDATAID_ACESUNIT,
								 links, this) &&
						    (m_sentOffset = m_dataEnd, m_outPort != 0)) {
							m_outPort->Push(payload, 0);
							m_mutex->Signal(BE_AUBUF_COND_UNIT);
							result = true;
						} else {
							delete payload;
							registry->Release(links);
						}
					} else {
						if (payload != 0)
							delete payload;
						if (link != 0)
							registry->Release(link);
					}
					if (m_mutex != 0)
						m_mutex->Unlock();
				}
			}
		}
		m_drained = true;
		break;
	default:
		break;
	}
	return result;
}

/* Drops every unit of units and its descriptors. */
static inline void beAubufClearUnits(BeAubufUnitList *units)
{
	BeAubufUnit *unit = units->Front();
	BeComponentDescRegistry *registry = g_beComponentDescRegistry;

	while (unit != 0) {
		units->RemoveFront();
		if (registry != 0)
			registry->Release(unit->links);
		beFree(unit);
		unit = units->Front();
	}
}

void BeAubuf::ClearUnits()
{
	beAubufClearUnits(&m_units);
}

bool BeAubuf::HandleCommand(BeMessage *message)
{
	BeProperty *property;
	BePropertySet *portProperties;
	BeProperty *portProperty;
	BeSeekRequest *seek;
	int elemType;
	int id;
	bool result;

	if (message == 0)
		return false;
	result = true;
	id = message->GetId();
	property = 0;
	if (m_properties != 0)
		property = m_properties->Find("aubuf-elemtype");
	elemType = -1;
	if (property != 0 && property->GetValue(0) != 0)
		elemType = property->GetValue(0)->value.int32Value;
	switch (id) {
	case BE_COMMAND_PLAY:
		if (m_mutex == 0) {
			result = false;
			break;
		}
		m_mutex->Lock();
		if ((m_state & BE_AUBUF_OPEN) != 0 && (m_state & BE_AUBUF_PLAYING) == 0 &&
		    m_properties != 0) {
			if (m_parser != 0)
				ResetParser(elemType);
			if (m_outPort == 0) {
				BePortEvent event;

				portProperties = new BePropertySet;
				result = false;
				do {
					if (property == 0 || portProperties == 0 || !portProperties->Init())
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
					if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_ACESUNIT) ||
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
					portProperty = new BeAubufElemTypeProperty;
					if (portProperty == 0)
						break;
					if (!static_cast<BeAubufElemTypeProperty *>(portProperty)->Set(elemType) ||
					    !portProperties->Add(portProperty)) {
						delete portProperty;
						break;
					}
					if (CreatePort(portProperties) == 0 || m_outPort == 0)
						break;
					event.m_data.port = m_outPort;
					event.m_data.descKind = GetPeerKind(elemType);
					beComponentSendEvent(this, &event);
					if (beStreamKindIsSource(elemType)) {
						BePortEvent ccEvent;

						ccEvent.m_data.port = m_ccPort;
						ccEvent.m_data.descKind = GetPeerKind(30001);
						if (m_owner != 0)
							m_owner->OnEvent(this, &ccEvent);
					}
					m_state |= BE_AUBUF_PLAYING;
					result = true;
				} while (0);
				if (!result && m_outPort != 0) {
					delete m_outPort;
					m_outPort = 0;
				}
				if (portProperties != 0)
					delete portProperties;
			}
		}
		m_mutex->Unlock();
		break;
	case BE_COMMAND_PAUSE:
		if ((m_state & BE_AUBUF_PLAYING) != 0) {
			if (m_mutex != 0)
				m_mutex->Lock();
			m_state &= ~BE_AUBUF_PLAYING;
			m_mutex->Signal(BE_AUBUF_COND_SPACE);
			m_mutex->Signal(BE_AUBUF_COND_UNIT);
			if (m_mutex != 0)
				m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_PREPARE:
	case BE_COMMAND_DISCARD:
		break;
	case BE_COMMAND_FLUSH:
		if ((m_state & BE_AUBUF_PLAYING) != 0) {
			if (m_mutex != 0)
				m_mutex->Lock();
			if (m_parser != 0)
				ResetParser(elemType);
			m_state |= BE_AUBUF_FLUSHING;
			m_mutex->Signal(BE_AUBUF_COND_SPACE);
			m_mutex->Signal(BE_AUBUF_COND_UNIT);
			beAubufClearUnits(&m_units);
			if (m_mutex != 0)
				m_mutex->Unlock();
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
			if (m_ccPort != 0)
				m_ccPort->DropPayload();
		}
		break;
	case BE_COMMAND_SEEK:
		if ((m_state & BE_AUBUF_PLAYING) != 0) {
			seek = &static_cast<BeSeekMessage *>(message)->m_seek;
			if ((seek->fields & BE_SEEK_HAS_MODE) != 0)
				m_speed = seek->mode;
			if ((seek->fields & BE_SEEK_HAS_TIME) != 0 || (seek->fields & BE_SEEK_HAS_OTHER) != 0) {
				if (m_mutex != 0)
					m_mutex->Lock();
				if (m_parser != 0)
					ResetParser(elemType);
				m_state |= BE_AUBUF_FLUSHING;
				m_mutex->Signal(BE_AUBUF_COND_SPACE);
				m_mutex->Signal(BE_AUBUF_COND_UNIT);
				beAubufClearUnits(&m_units);
				if (m_mutex != 0)
					m_mutex->Unlock();
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
				if (m_ccPort != 0)
					m_ccPort->DropPayload();
			}
		} else {
			result = false;
		}
		m_drained = false;
		break;
	default:
		break;
	}
	if (result && m_outPort != 0 && m_outPort->m_peer != 0)
		result = BePortBase::SendThrough(m_outPort, message->AddRef());
	if (m_ccPort != 0)
		BePortBase::SendThrough(m_ccPort, message->AddRef());
	switch (id) {
	case BE_COMMAND_FLUSH:
		if ((m_state & BE_AUBUF_PLAYING) != 0) {
			if (m_mutex != 0)
				m_mutex->Lock();
			if (m_parser != 0)
				ResetParser(elemType);
			m_readOffset = -1;
			m_sentOffset = 0;
			m_dataEnd = 0;
			m_state &= ~BE_AUBUF_FLUSHING;
			if (m_mutex != 0)
				m_mutex->Unlock();
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
			if (m_ccPort != 0)
				m_ccPort->DropPayload();
		}
		break;
	case BE_COMMAND_SEEK:
		if ((m_state & BE_AUBUF_PLAYING) != 0) {
			seek = &static_cast<BeSeekMessage *>(message)->m_seek;
			if ((seek->fields & BE_SEEK_HAS_TIME) != 0 || (seek->fields & BE_SEEK_HAS_OTHER) != 0) {
				if (m_mutex != 0)
					m_mutex->Lock();
				if (m_parser != 0)
					ResetParser(elemType);
				m_readOffset = -1;
				m_sentOffset = 0;
				m_dataEnd = 0;
				m_state &= ~BE_AUBUF_FLUSHING;
				if (m_mutex != 0)
					m_mutex->Unlock();
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
				if (m_ccPort != 0)
					m_ccPort->DropPayload();
			}
		}
		break;
	default:
		break;
	}
	return result;
}

static BeAvComponent *beAubufCreate(int kind, BePropertySet *properties)
{
	if (g_beAubufCapabilities == 0 || kind != BE_KIND_AUBUF ||
	    !g_beAubufCapabilities->AcceptsAll(properties))
		return 0;
	return new BeAubuf;
}

BeAubufInPort::~BeAubufInPort()
{
	Close();
}

BeAubufOutPort::~BeAubufOutPort()
{
	Close();
}
