/*
 * The ring buffer component: see be_ringbuf.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_ringbuf.h"
#include "be_avstream_desc.h"
#include "be_file.h"
#include "be_mem.h"
#include "be_mport_property.h"
#include "be_payload.h"
#include "be_ringbuf_property.h"

BePropertySet *g_beRingbufCapabilities;

static BeAvComponent *beRingbufCreate(int kind, BePropertySet *properties);
static int beRingbufThreadEntry(SceSize argSize, void *argBlock);

BeRingbuf::BeRingbuf()
{
	m_inPort = 0;
	m_outPort = 0;
	m_mutex = -1;
	m_buffer = 0;
	m_thread = 0;
	m_state = 0;
	m_streamSize = -1;
	m_bitrate = 0;
	m_averageBitrate = 0;
	m_file = -1;
	m_kind = BE_KIND_RINGBUF;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	m_mutex = beOsMutexCreate();
}

void BeRingbuf::Stop()
{
	if (m_thread != 0) {
		m_state = 0;
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	if (m_buffer != 0) {
		beFree(m_buffer);
		m_buffer = 0;
	}
	if (m_file >= 0)
		beFileClose(m_file);
	m_file = -1;
}

bool BeRingbuf::Close()
{
	Stop();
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
	m_streamSize = -1;
	m_windowOffset = 0;
	m_position = 0;
	return true;
}

BeRingbuf::~BeRingbuf()
{
	Close();
	beOsMutexDelete(m_mutex);
}

bool BeRingbuf::Start()
{
	BeProperty *tempPurl;
	BeProperty *readChunkSize;
	BeProperty *size;
	BeProperty *center;
	BeProperty *threadPrio;
	BeProperty *threadStackSize;
	BeProperty *flushWait;
	SceSize stackSize;
	int priority;

	Stop();
	tempPurl = m_properties->Find("ringbuf-temppurl");
	readChunkSize = m_properties->Find("ringbuf-rchunksize");
	size = m_properties->Find("ringbuf-size");
	center = m_properties->Find("ringbuf-center");
	threadPrio = m_properties->Find("thread-prio");
	threadStackSize = m_properties->Find("thread-stacksize");
	flushWait = m_properties->Find("ringbuf-flushwait");
	m_flushWait = -1;
	m_readChunkSize = BE_RINGBUF_READ_CHUNK_SIZE;
	m_size = BE_RINGBUF_SIZE;
	m_center = BE_RINGBUF_CENTER;
	stackSize = BE_RINGBUF_THREAD_STACK_SIZE;
	priority = BE_RINGBUF_THREAD_PRIORITY;
	if (readChunkSize != 0 && readChunkSize->GetValue(0) != 0)
		m_readChunkSize = readChunkSize->GetValue(0)->value.uint32Value;
	if (size != 0 && size->GetValue(0) != 0)
		m_size = size->GetValue(0)->value.uint32Value;
	if (center != 0 && center->GetValue(0) != 0)
		m_center = center->GetValue(0)->value.uint32Value;
	if (threadPrio != 0 && threadPrio->GetValue(0) != 0)
		priority = threadPrio->GetValue(0)->value.int32Value;
	if (threadStackSize != 0 && threadStackSize->GetValue(0) != 0)
		stackSize = threadStackSize->GetValue(0)->value.uint32Value;
	if (flushWait != 0 && flushWait->GetValue(0) != 0)
		m_flushWait = flushWait->GetValue(0)->value.int32Value;
	if (tempPurl != 0) {
		m_file = beFileOpen(tempPurl->GetValue(0)->value.string,
				    BE_FILE_READ_WRITE | BE_FILE_CREATE | BE_FILE_TRUNCATE);
		if (m_file < 0) {
			m_file = -1;
			m_size = BE_RINGBUF_SIZE;
		}
	}
	if (m_buffer != 0) {
		beFree(m_buffer);
		m_buffer = 0;
	}
	if (m_file < 0) {
		m_buffer = static_cast<char *>(beMalloc(m_size));
		if (m_buffer == 0)
			return false;
		g_beClibMemset(m_buffer, 0, m_size);
	}
	m_readIndex = 0;
	m_writeIndex = 0;
	m_position = 0;
	m_windowOffset = 0;
	m_state = BE_RINGBUF_RUNNING;
	m_thread = beOsThreadCreate("SceBeRingbufThread", beRingbufThreadEntry, this, stackSize);
	if (m_thread < 0) {
		Stop();
		return false;
	}
	beOsSetThreadPriority(m_thread, priority);
	return true;
}

bool BeRingbuf::Open(BePropertySet *properties, BeEventListener *owner)
{
	if (g_beRingbufCapabilities == 0 || !g_beRingbufCapabilities->AcceptsAll(properties))
		return false;
	if (m_properties != 0)
		return false;
	m_inPort = 0;
	m_outPort = 0;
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
	m_windowOffset = 0;
	m_position = 0;
	if (!Start()) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	m_owner = owner;
	return true;
}

bool BeRingbuf::OnPayloadArrived(int count, BePortBase *port)
{
	return (m_state & BE_RINGBUF_FLUSHING) == 0 && (m_state & BE_RINGBUF_PLAYING) != 0;
}

bool BeRingbuf::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BeRingbuf::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BePortBase *BeRingbuf::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeMport *port;
	BeMportNoProperty *number;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	port = 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
		if (m_inPort == 0) {
			port = beMportCreate();
			if (!port->Open(this, properties)) {
				if (port != 0) {
					delete port;
					port = 0;
				}
				return port;
			}
			number = new BeMportNoProperty;
			if (number != 0 && number->Set(0) && port->AddProperty(number)) {
				m_inPort = port;
			} else {
				if (port != 0) {
					delete port;
					port = 0;
				}
				if (number != 0)
					delete number;
			}
		}
	} else if (m_outPort == 0) {
		port = beMportCreate();
		if (port != 0) {
			if (!port->Open(this, properties)) {
				delete port;
				return 0;
			}
			number = new BeMportNoProperty;
			if (number != 0 && number->Set(0) && port->AddProperty(number)) {
				m_outPort = port;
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

BePortBase *BeRingbuf::GetPort(BePropertySet *properties)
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

BeComponentCreator beRingbufComponentRegister(void)
{
	BePropertyValue priorities[2];
	BePropertyValue stackSizes[2];
	BeProperty *property;

	if (beMportCapabilitiesGet() == 0)
		return 0;
	if (g_beRingbufCapabilities == 0) {
		g_beRingbufCapabilities = new BePropertySet;
		if (g_beRingbufCapabilities == 0 || !g_beRingbufCapabilities->Init()) {
			if (g_beRingbufCapabilities != 0)
				delete g_beRingbufCapabilities;
			g_beRingbufCapabilities = 0;
			if (g_beMportCapabilities != 0) {
				delete g_beMportCapabilities;
				g_beMportCapabilities = 0;
			}
			return 0;
		}
		/* the component id, the ring's geometry, thread priority and stack size ranges, the temporary file */
		do {
			property = new BeRingbufProperty;
			if (property == 0 || !g_beRingbufCapabilities->Add(property))
				break;
			property = new BeRingbufReadChunkSizeProperty;
			if (property == 0 ||
			    !static_cast<BeRingbufReadChunkSizeProperty *>(property)->SetSupported() ||
			    !g_beRingbufCapabilities->Add(property))
				break;
			property = new BeRingbufSizeProperty;
			if (property == 0 || !static_cast<BeRingbufSizeProperty *>(property)->SetSupported() ||
			    !g_beRingbufCapabilities->Add(property))
				break;
			property = new BeRingbufCenterProperty;
			if (property == 0 || !static_cast<BeRingbufCenterProperty *>(property)->SetSupported() ||
			    !g_beRingbufCapabilities->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (property == 0)
				break;
			priorities[0].type = BE_PROPERTY_TYPE_INT32;
			priorities[0].value.int32Value = 191;
			priorities[1].type = BE_PROPERTY_TYPE_INT32;
			priorities[1].value.int32Value = 1;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_RANGE_REVERSED, priorities, 2) ||
			    !g_beRingbufCapabilities->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (property == 0)
				break;
			stackSizes[0].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[0].value.uint32Value = 0x2000;
			stackSizes[1].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[1].value.uint32Value = 0x40000;
			if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_RANGE, stackSizes, 2) ||
			    !g_beRingbufCapabilities->Add(property))
				break;
			property = new BeRingbufFlushWaitProperty;
			if (property == 0 ||
			    !static_cast<BeRingbufFlushWaitProperty *>(property)->SetSupported() ||
			    !g_beRingbufCapabilities->Add(property))
				break;
			property = new BeRingbufTempPurlProperty;
			if (property == 0 ||
			    !static_cast<BeRingbufTempPurlProperty *>(property)->SetSupported() ||
			    !g_beRingbufCapabilities->Add(property))
				break;
			if (beComponentRegister(BE_KIND_RINGBUF, beRingbufCreate, g_beRingbufCapabilities) == true)
				return beRingbufCreate;
			return 0;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beRingbufCapabilities != 0)
			delete g_beRingbufCapabilities;
		g_beRingbufCapabilities = 0;
		if (g_beMportCapabilities != 0) {
			delete g_beMportCapabilities;
			g_beMportCapabilities = 0;
		}
		return 0;
	}
	return 0;
}

void beRingbufComponentUnregister(void)
{
	beComponentUnregister(BE_KIND_RINGBUF);
	if (g_beRingbufCapabilities != 0) {
		delete g_beRingbufCapabilities;
		g_beRingbufCapabilities = 0;
	}
	if (g_beMportCapabilities != 0) {
		delete g_beMportCapabilities;
		g_beMportCapabilities = 0;
	}
}

int BeRingbuf::GetLevel()
{
	return (m_size + m_writeIndex - m_readIndex) % m_size;
}

int BeRingbuf::GetCapacity()
{
	return m_size - 1;
}

bool BeRingbuf::GetInfo(BeComponentInfo *info)
{
	BeRingbufInfo *ringbufInfo = static_cast<BeRingbufInfo *>(info);

	if (info == 0)
		return false;
	if (info->m_kind != m_kind)
		return false;
	ringbufInfo->m_size = GetCapacity();
	ringbufInfo->m_level = GetLevel();
	ringbufInfo->m_windowOffset = m_windowOffset;
	ringbufInfo->m_position = m_position;
	ringbufInfo->m_bitrate = m_bitrate;
	ringbufInfo->m_averageBitrate = m_averageBitrate;
	return true;
}

int BeRingbuf::Skip(int count)
{
	int result;

	if (count >= GetLevel()) {
		result = GetLevel();
		m_readIndex = 0;
		m_writeIndex = 0;
	} else {
		result = count;
		m_windowOffset += count;
		if (m_writeIndex >= m_readIndex) {
			m_readIndex += count;
		} else {
			if (m_size - m_readIndex > (SceUInt32)count)
				m_readIndex += count;
			else
				m_readIndex = count - (m_size - m_readIndex);
		}
	}
	return result;
}

bool BeRingbuf::HandleSeek(BeStreamSeekMessage *message)
{
	bool result = false;
	SceInt64 offset;

	beOsMutexLock(m_mutex);
	if (message != 0 && message->GetId() == BE_MESSAGE_STREAM_SEEK) {
		switch (message->m_request.origin) {
		case BE_STREAM_SEEK_SET:
			offset = message->m_request.offset;
			break;
		case BE_STREAM_SEEK_CUR:
			offset = m_position + message->m_request.offset;
			break;
		case BE_STREAM_SEEK_END:
			offset = m_streamSize - message->m_request.offset;
			break;
		default:
			beOsMutexUnlock(m_mutex);
			return result;
		}
		if (offset < m_windowOffset || offset >= m_windowOffset + GetCapacity()) {
			/* outside the ring: empty it and have the source go there */
			Skip(m_size);

			BeStreamSeekMessage seek;

			seek.m_request.origin = BE_STREAM_SEEK_SET;
			seek.m_request.offset = offset;
			if (m_inPort != 0 && m_inPort->m_peer != 0 && m_inPort->m_peer->m_component != 0 &&
			    beComponentDeliver(m_inPort->m_peer->m_component, &seek)) {
				m_position = offset;
				m_windowOffset = offset;
				result = true;
			}
		} else {
			m_position = offset;
			beOsMutexUnlock(m_mutex);
			return true;
		}
	}
	beOsMutexUnlock(m_mutex);
	return result;
}

bool BeRingbuf::HandleReadAt(BeStreamReadAtMessage *message, BePortBase *port)
{
	BeComponentLink *link;
	BeAvStreamDesc *desc;
	BePayload *payload;
	BePayload *pulled;
	SceInt64 offset;
	SceUInt32 ahead;
	SceUInt32 center;
	SceUInt32 size;
	void *buffer;
	uint16_t flags;
	int read;

	if (message != 0 && message->GetId() == BE_MESSAGE_STREAM_READ_AT && port != 0 && port == m_outPort &&
	    m_properties != 0 && g_beComponentDescRegistry != 0) {
		offset = message->m_request.offset;
		if (m_state & BE_RINGBUF_BYPASS) {
			/* nothing is kept: the request goes straight to the source */
			Skip(m_size);
			m_position = offset;
			m_windowOffset = offset;
			pulled = 0;
			if (!m_inPort->m_paused && m_inPort->Pull(&pulled, message) && pulled != 0)
				return port->Push(pulled, 0);
		}
	} else {
		return false;
	}
	beOsMutexLock(m_mutex);
	if (m_flushWait != -1) {
		ahead = m_flushWait;
	} else {
		center = 100 / m_center;
		ahead = m_size / center;
		if (m_streamSize > 0 && m_streamSize < m_size)
			ahead = (SceUInt32)m_streamSize / center;
	}
	do {
		if (offset < m_windowOffset || offset >= m_windowOffset + GetLevel() + ahead) {
			/* too far from the ring's bytes to wait for them: empty the ring and have the source go there */
			Skip(m_size);

			BeStreamSeekMessage seek;

			seek.m_request.origin = BE_STREAM_SEEK_SET;
			seek.m_request.offset = offset;
			if (m_inPort != 0 && m_inPort->m_peer != 0 && m_inPort->m_peer->m_component != 0) {
				beComponentDeliver(m_inPort->m_peer->m_component, &seek);
				m_position = offset;
				m_windowOffset = offset;
			}
			break;
		}
		size = message->m_request.size;
		if (size != 0) {
			if (GetLevel() - (offset - m_windowOffset) > 0) {
				payload = new BePayload;
				if (payload == 0)
					break;
				m_position = offset;
				link = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM);
				if (link != 0 && link->m_desc != 0) {
					desc = static_cast<BeAvStreamDesc *>(link->m_desc);
					flags = BE_PAYLOAD_FLAG_BORROWED;
					desc->m_data.position = m_position;
					desc->m_data.streamSize = m_streamSize;
					buffer = message->m_request.buffer;
					if (buffer == 0) {
						buffer = beMalloc(size);
						flags = 0;
					}
					if (buffer != 0) {
						read = (int)Read(buffer, size);
						if (read > 0 &&
						    payload->Set(buffer, size, flags, BE_PAYLOAD_TAG_AVSTREAM, link, 0) == true) {
							payload->m_length = read;
							if (port->Push(payload, 0) == true) {
								if (flags == 0)
									beFree(buffer);
								beOsMutexUnlock(m_mutex);
								return true;
							}
						}
						if (flags == 0)
							beFree(buffer);
					}
				}
				g_beComponentDescRegistry->Release(link);
				delete payload;
				break;
			}
			if (m_windowOffset + GetCapacity() <= offset) {
				Skip(m_size);
				break;
			}
		}
		if (m_streamSize != -1 && m_streamSize > 0 && m_position >= m_streamSize) {
			payload = new BePayload;
			if (payload != 0) {
				link = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM_END);
				if (link != 0 && link->m_desc != 0) {
					desc = static_cast<BeAvStreamDesc *>(link->m_desc);
					desc->m_data.position = m_position;
					desc->m_data.streamSize = m_streamSize;
					if (payload->Set(0, 0, 0, BE_PAYLOAD_TAG_AVSTREAM, link, 0) == true) {
						payload->m_length = 0;
						if (port->Push(payload, 0) == true) {
							beOsMutexUnlock(m_mutex);
							return true;
						}
					}
				}
				g_beComponentDescRegistry->Release(link);
				delete payload;
			}
		}
	} while (0);
	beOsMutexUnlock(m_mutex);
	return false;
}

bool BeRingbuf::HandleRead(BeStreamReadMessage *message, BePortBase *port)
{
	BeComponentLink *link;
	BeAvStreamDesc *desc;
	BePayload *payload;
	SceUInt32 size;
	void *buffer;
	uint16_t flags;
	int read;

	beOsMutexLock(m_mutex);
	if (message != 0 && message->GetId() == BE_MESSAGE_STREAM_READ && port != 0 && port == m_outPort &&
	    m_properties != 0 && g_beComponentDescRegistry != 0) {
		size = message->m_request.size;
		if (size != 0 && GetLevel() - (m_position - m_windowOffset) > 0) {
			payload = new BePayload;
			if (payload != 0) {
				link = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM);
				if (link != 0 && link->m_desc != 0) {
					desc = static_cast<BeAvStreamDesc *>(link->m_desc);
					flags = BE_PAYLOAD_FLAG_BORROWED;
					desc->m_data.position = m_position;
					desc->m_data.streamSize = m_streamSize;
					buffer = message->m_request.buffer;
					if (buffer == 0) {
						buffer = beMalloc(size);
						flags = 0;
					}
					if (buffer != 0) {
						read = (int)Read(buffer, size);
						if (read > 0 &&
						    payload->Set(buffer, size, flags, BE_PAYLOAD_TAG_AVSTREAM, link, 0) == true) {
							payload->m_length = read;
							if (port->Push(payload, 0) == true) {
								if (flags == 0)
									beFree(buffer);
								beOsMutexUnlock(m_mutex);
								return true;
							}
						}
						if (flags == 0)
							beFree(buffer);
					}
				}
				g_beComponentDescRegistry->Release(link);
				delete payload;
			}
		} else if (m_streamSize != -1 && m_streamSize > 0 && m_position >= m_streamSize) {
			payload = new BePayload;
			if (payload != 0) {
				link = g_beComponentDescRegistry->Create(BE_DESC_KIND_AVSTREAM_END);
				if (link != 0 && link->m_desc != 0) {
					desc = static_cast<BeAvStreamDesc *>(link->m_desc);
					desc->m_data.position = m_position;
					desc->m_data.streamSize = m_streamSize;
					if (payload->Set(0, 0, 0, BE_PAYLOAD_TAG_AVSTREAM, link, 0) == true) {
						payload->m_length = 0;
						if (port->Push(payload, 0) == true) {
							beOsMutexUnlock(m_mutex);
							return true;
						}
					}
				}
				g_beComponentDescRegistry->Release(link);
				delete payload;
			}
		}
	}
	beOsMutexUnlock(m_mutex);
	return false;
}

bool BeRingbuf::HandleMessage(BeMessage *message, BePortBase *port)
{
	if (message == 0)
		return false;
	if ((m_state & BE_RINGBUF_PLAYING) == 0 || (m_state & BE_RINGBUF_FLUSHING) != 0)
		return false;
	switch (message->GetId()) {
	case BE_MESSAGE_STREAM_READ:
		return HandleRead(static_cast<BeStreamReadMessage *>(message), port);
	case BE_MESSAGE_STREAM_READ_AT:
		return HandleReadAt(static_cast<BeStreamReadAtMessage *>(message), port);
	case BE_MESSAGE_STREAM_SEEK:
		return HandleSeek(static_cast<BeStreamSeekMessage *>(message));
	default:
		return true;
	}
}

bool BeRingbuf::HandleCommand(BeMessage *message)
{
	BeSeekMessage *seek;
	SceUInt32 state;
	bool result;
	int id;

	if (message != 0) {
		result = true;
		id = message->GetId();
		switch (id) {
		case BE_COMMAND_PLAY:
			beOsMutexLock(m_mutex);
			state = m_state;
			if (state & BE_RINGBUF_RUNNING) {
				if ((state & BE_RINGBUF_PLAYING) == 0)
					m_state = state | BE_RINGBUF_PLAYING;
			} else {
				result = false;
			}
			beOsMutexUnlock(m_mutex);
			break;
		case BE_COMMAND_PAUSE:
			beOsMutexLock(m_mutex);
			state = m_state;
			if (state & BE_RINGBUF_PLAYING)
				m_state = state & ~BE_RINGBUF_PLAYING;
			else
				result = false;
			beOsMutexUnlock(m_mutex);
			break;
		case BE_COMMAND_FLUSH:
			beOsMutexLock(m_mutex);
			if (m_state & BE_RINGBUF_PLAYING) {
				m_state |= BE_RINGBUF_FLUSHING;
				Skip(m_size);
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
			} else {
				result = false;
			}
			beOsMutexUnlock(m_mutex);
			break;
		case BE_COMMAND_SEEK:
			seek = static_cast<BeSeekMessage *>(message);
			beOsMutexLock(m_mutex);
			if (m_state & BE_RINGBUF_PLAYING) {
				if (seek->m_seek.fields & BE_SEEK_HAS_MODE) {
					if (seek->m_seek.mode == BE_RINGBUF_SPEED_NORMAL)
						m_state &= ~BE_RINGBUF_BYPASS;
					else
						m_state |= BE_RINGBUF_BYPASS;
				}
				if (m_state & BE_RINGBUF_BYPASS)
					Skip(m_size);
			}
			beOsMutexUnlock(m_mutex);
			break;
		default:
			break;
		}
		if (m_outPort != 0 && result && m_outPort->m_peer != 0)
			result = BePortBase::SendThrough(m_outPort, message->AddRef());
		if (id != BE_COMMAND_SEEK) {
			if (id == BE_COMMAND_FLUSH) {
				beOsMutexLock(m_mutex);
				if (m_state & BE_RINGBUF_PLAYING) {
					m_state &= ~BE_RINGBUF_FLUSHING;
					Skip(m_size);
					if (m_inPort != 0)
						m_inPort->DropPayload();
					if (m_outPort != 0)
						m_outPort->DropPayload();
				}
				beOsMutexUnlock(m_mutex);
			}
		} else {
			beOsMutexLock(m_mutex);
			if ((m_state & BE_RINGBUF_PLAYING) && (m_state & BE_RINGBUF_BYPASS)) {
				Skip(m_size);
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
			}
			beOsMutexUnlock(m_mutex);
		}
		return result;
	}
	return false;
}

static BeAvComponent *beRingbufCreate(int kind, BePropertySet *properties)
{
	if (g_beRingbufCapabilities != 0 && kind == BE_KIND_RINGBUF &&
	    g_beRingbufCapabilities->AcceptsAll(properties))
		return new BeRingbuf;
	return 0;
}

int BeRingbuf::GetFree()
{
	return m_size - GetLevel() - 1;
}

bool BeRingbuf::Write(const void *data, int size)
{
	const char *bytes = static_cast<const char *>(data);
	SceUID file;
	int written;
	int tail;
	int rest;

	if (size > GetFree())
		return false;
	file = m_file;
	if (m_writeIndex >= m_readIndex) {
		tail = m_size - m_writeIndex;
		if ((SceUInt32)tail > (SceUInt32)size) {
			if (file >= 0) {
				written = beFilePwrite(file, bytes, size, m_writeIndex);
				if (size != written)
					ReportWriteError(written);
			} else {
				g_beClibMemcpy(m_buffer + m_writeIndex, bytes, size);
			}
			m_writeIndex += size;
		} else {
			/* the ring's end comes first: the rest goes to its start */
			rest = size - tail;
			if (file >= 0) {
				written = beFilePwrite(file, bytes, tail, m_writeIndex);
				if (rest > 0)
					written += beFilePwrite(m_file, bytes + tail, rest, 0);
				if (size != written)
					ReportWriteError(written);
			} else {
				g_beClibMemcpy(m_buffer + m_writeIndex, bytes, tail);
				if (rest > 0)
					g_beClibMemcpy(m_buffer, bytes + tail, rest);
			}
			m_writeIndex = rest;
		}
	} else {
		if (file >= 0) {
			written = beFilePwrite(file, bytes, size, m_writeIndex);
			if (size != written)
				ReportWriteError(written);
		} else {
			g_beClibMemcpy(m_buffer + m_writeIndex, bytes, size);
		}
		m_writeIndex += size;
	}
	return true;
}

void BeRingbuf::Run()
{
	BePayload *payload = 0;
	static SceUInt64 lastTime = beOsGetTimeUs();
	BeComponentLink *link;
	BeAvStreamDesc *desc;
	SceUInt64 received = 0;
	SceInt64 chunkOffset;
	SceUInt64 now;
	bool request = true;
	bool pulled;
	int capacity;
	int center;
	int skip;

	while (m_state != 0) {
		if (m_inPort == 0 || (m_state & BE_RINGBUF_PLAYING) == 0 || (m_state & BE_RINGBUF_FLUSHING) != 0 ||
		    (m_state & BE_RINGBUF_BYPASS) != 0) {
			if (payload != 0) {
				delete payload;
				payload = 0;
			}
			request = true;
		} else {
			if (request) {
				BeStreamReadMessage read;

				read.m_request.size = m_readChunkSize;
				pulled = false;
				if (!m_inPort->m_paused)
					pulled = m_inPort->Pull(&payload, &read);
				if (!pulled) {
					if (payload != 0) {
						delete payload;
						payload = 0;
					}
				} else if (payload != 0) {
					now = beOsGetTimeUs();
					received += payload->m_length;
					request = false;
					if (now - lastTime > BE_RINGBUF_BITRATE_PERIOD) {
						m_bitrate = received * 8 * 1000000 / (now - lastTime);
						m_averageBitrate = (m_averageBitrate * 5 + m_bitrate) / 6;
						lastTime = now;
						received = 0;
						request = false;
					}
				}
			}
			beOsMutexLock(m_mutex);
			/* keep the read position at the ring's center: drop what lies further behind it */
			center = 100 / m_center;
			capacity = GetCapacity();
			if (m_position - m_windowOffset >= capacity / center) {
				skip = (int)(center * (m_position - m_windowOffset) - capacity) / (center - 1);
				if (skip < (int)m_readChunkSize)
					skip = m_readChunkSize;
				Skip(skip);
			}
			if (capacity - GetLevel() > m_readChunkSize) {
				if (payload != 0) {
					chunkOffset = 0;
					if (payload->m_links != 0) {
						link = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM);
						if (link != 0 && link->m_desc != 0) {
							desc = static_cast<BeAvStreamDesc *>(link->m_desc);
							m_streamSize = desc->m_data.streamSize;
							chunkOffset = desc->m_data.position;
						} else {
							link = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END);
							if (link != 0 && link->m_desc != 0) {
								desc = static_cast<BeAvStreamDesc *>(link->m_desc);
								m_streamSize = desc->m_data.streamSize;
								chunkOffset = desc->m_data.position;
								if (m_readIndex == m_writeIndex) {
									m_position = chunkOffset;
									m_windowOffset = chunkOffset;
								}
							}
						}
					}
					if (payload->m_data != 0 && payload->m_length != 0 &&
					    payload->m_length <= m_readChunkSize) {
						/* a chunk that does not follow the ring's last byte starts the ring afresh */
						if (chunkOffset > 0 && chunkOffset != m_windowOffset + GetLevel() &&
						    (m_state & BE_RINGBUF_BYPASS) == 0)
							Skip(m_size);
						if (m_readIndex == m_writeIndex) {
							m_position = chunkOffset;
							m_windowOffset = chunkOffset;
						}
						Write(payload->m_data, payload->m_length);
					}
					if (payload != 0) {
						delete payload;
						payload = 0;
					}
				}
				request = true;
			}
			beOsMutexUnlock(m_mutex);
		}
		if (m_file >= 0)
			beOsSleepMs(10);
		else
			beOsSleepMs(1);
	}
	if (payload != 0)
		delete payload;
}

static int beRingbufThreadEntry(SceSize argSize, void *argBlock)
{
	(*static_cast<BeRingbuf **>(argBlock))->Run();
	return 0;
}

int BeRingbuf::Peek(void *buffer, int size, int offset)
{
	char *bytes = static_cast<char *>(buffer);
	SceUInt32 tail;
	SceUID file;
	int level;
	int start;
	int rest;
	int end;

	end = offset + size;
	level = GetLevel();
	file = m_file;
	if (end > level)
		size = GetLevel() - offset;
	start = (m_readIndex + offset) % m_size;
	if (m_writeIndex >= (SceUInt32)start) {
		if (file >= 0)
			beFilePread(file, bytes, size, start);
		else
			g_beClibMemcpy(bytes, m_buffer + start, size);
	} else {
		tail = m_size - start;
		if (tail > (SceUInt32)size) {
			if (file >= 0)
				beFilePread(file, bytes, size, start);
			else
				g_beClibMemcpy(bytes, m_buffer + start, size);
		} else {
			rest = size - tail;
			if (file >= 0) {
				beFilePread(file, bytes, tail, start);
				beFilePread(m_file, bytes + tail, rest, 0);
			} else {
				g_beClibMemcpy(bytes, m_buffer + start, tail);
				g_beClibMemcpy(bytes + tail, m_buffer, rest);
			}
		}
	}
	return size;
}

SceInt64 BeRingbuf::Read(void *buffer, SceUInt32 size)
{
	int read = 0;

	if (m_state != 0 && GetLevel() > 0) {
		read = Peek(buffer, size, (int)(m_position - m_windowOffset));
		m_position += read;
	}
	return read;
}
