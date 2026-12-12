/*
 * The ISO base media file demultiplexer component: see be_isobmfdec.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include "be_isobmfdec.h"
#include "be_au_desc.h"
#include "be_avc_config.h"
#include "be_aac_config.h"
#include "be_avstream_desc.h"
#include "be_codec_property.h"
#include "be_component_info.h"
#include "be_mport_property.h"
#include "be_payload.h"
#include "be_vdec.h"

BePropertySet *g_beIsobmfdecCapabilities;
BePropertySet *g_beIsobmfdecInportCapabilities;
BePropertySet *g_beIsobmfdecOutportCapabilities;
SceUInt32 g_beStreamBufferSize;

static BeAvComponent *beIsobmfdecCreate(int kind, BePropertySet *properties);
static int beIsobmfdecThreadEntry(SceSize argSize, void *argBlock);

BeIsobmfdec::BeIsobmfdec()
{
	m_inPort = 0;
	m_mutex = 0;
	m_thread = 0;
	m_decoder = 0;
	m_flags = 0;
	m_fileSize = 0;
	m_movie = 0;
	m_movieHeader = 0;
	m_videoWidth = 0;
	m_videoHeight = 0;
	m_tracks = 0;
	m_trackCount = 0;
	m_sample = 0;
	m_reserved = false;
	m_stop = false;
	m_pages = 0;
	m_sampleSize = 0;
	m_pagesSize = 0;
	m_position = -1;
	m_durationUs = -1;
	m_pagesLength = 0;
	m_pagesOffset = -1;
	m_seekTimeUs = -1;
	m_speed = BE_ISOBMFDEC_DEFAULT_SPEED;
	m_seekSpeed = 0;
	m_bitrate = 0;
	m_order = BE_ISOBMFDEC_ORDER_DTS;
	m_bitrateTime = 0;
	m_autoRewind = false;
	m_sampleRate = BE_ISOBMFDEC_DEFAULT_SAMPLE_RATE;
	m_channels = BE_ISOBMFDEC_DEFAULT_CHANNELS;
	m_bitrateBytes = 0;
	m_kind = BE_KIND_ISOBMFDEC;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	beOsAtomicExchange32(&m_lock, 0);
}

bool BeIsobmfdec::Close()
{
	if (m_thread != 0) {
		m_flags = 0;
		m_mutex->Lock();
		m_mutex->Signal(BE_ISOBMFDEC_COND_PARSED);
		m_mutex->Signal(1);
		m_mutex->Signal(BE_ISOBMFDEC_COND_FLUSHED);
		m_mutex->Signal(BE_ISOBMFDEC_COND_PAUSED);
		m_mutex->Unlock();
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	m_outputs.Term(true);
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	m_owner = 0;
	m_speed = BE_ISOBMFDEC_DEFAULT_SPEED;
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	DeleteTracks();
	if (m_decoder != 0) {
		delete m_decoder;
		m_decoder = 0;
	}
	FreeBuffers();
	return true;
}

BeIsobmfdec::~BeIsobmfdec()
{
	Close();
}

void BeIsobmfdec::ResetMovie()
{
	m_movie = 0;
	m_movieHeader = 0;
	m_durationUs = -1;
}

bool BeIsobmfdec::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *pageCountProperty;
	BeProperty *priorityProperty;
	BeProperty *stackSizeProperty;
	BeProperty *orderProperty;
	BeProperty *autoRewindProperty;
	int priority;
	SceSize stackSize;

	if (g_beIsobmfdecCapabilities != 0)
		g_beIsobmfdecCapabilities->AcceptsAll(properties);
	m_inPort = 0;
	m_properties = new BePropertySet;
	if (m_properties == 0)
		return false;
	FreeBuffers();
	m_decoder = new BeIsobmfDecoder;
	if (m_decoder == 0) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	DeleteTracks();
	if (!m_properties->Init() || !properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		if (m_decoder != 0)
			delete m_decoder;
		m_decoder = 0;
		return false;
	}
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create(BE_ISOBMFDEC_COND_COUNT) < 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	if (!m_outputs.Init(BE_ISOBMFDEC_OUTPORT_GROWTH, DeleteOutput)) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		if (m_decoder != 0)
			delete m_decoder;
		m_decoder = 0;
		return false;
	}
	pageCountProperty = properties->Find("isobmf-pagesize");
	priorityProperty = properties->Find("thread-prio");
	stackSizeProperty = properties->Find("thread-stacksize");
	orderProperty = properties->Find("isobmfdec-dmux-order");
	autoRewindProperty = properties->Find("isobmfdec-auto-rewind");
	m_pageCount = 0;
	m_order = BE_ISOBMFDEC_ORDER_DTS;
	m_autoRewind = false;
	priority = BE_ISOBMFDEC_THREAD_PRIORITY;
	if (pageCountProperty != 0 && pageCountProperty->GetValue(0) != 0)
		m_pageCount = pageCountProperty->GetValue(0)->value.uint32Value;
	stackSize = BE_ISOBMFDEC_THREAD_STACK_SIZE;
	if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
		priority = priorityProperty->GetValue(0)->value.int32Value;
	if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
		stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
	if (orderProperty != 0 && orderProperty->GetValue(0) != 0)
		m_order = orderProperty->GetValue(0)->value.uint8Value;
	if (autoRewindProperty != 0 && autoRewindProperty->GetValue(0) != 0)
		m_autoRewind = autoRewindProperty->GetValue(0)->value.uint8Value;
	m_flags = BE_ISOBMFDEC_RUNNING | BE_ISOBMFDEC_PARSING;
	m_thread = beOsThreadCreate("SceBeIsobmfDmuxThread", beIsobmfdecThreadEntry, this, stackSize);
	if (m_thread < 0) {
		m_outputs.Term(true);
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		if (m_decoder != 0)
			delete m_decoder;
		m_decoder = 0;
		m_thread = 0;
		m_flags = 0;
		return false;
	}
	beOsSetThreadPriority(m_thread, priority);
	m_decoder->Reset();
	m_owner = owner;
	ResetMovie();
	return true;
}

bool BeIsobmfdec::OnPayloadArrived(int count, BePortBase *port)
{
	return port == m_inPort || port == 0;
}

bool BeIsobmfdec::OnPayloadTaken(int count, BePortBase *port)
{
	int index;

	if (port == 0)
		return true;
	for (index = 0; index < m_outputs.Count(); index++) {
		if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port == port)
			return true;
	}
	return false;
}

bool BeIsobmfdec::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BeIsobmfdecOutPort::BeIsobmfdecOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeIsobmfdecInPort::BeIsobmfdecInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePortBase *BeIsobmfdec::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *trackIndex;
	BeProperty *streamKind;
	BeMportNoProperty *number;
	BeIsobmfdecInPort *inPort;
	BeIsobmfdecOutPort *outPort;
	BeIsobmfdecOutput *output;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
		if (m_inPort != 0)
			return 0;
		inPort = new BeIsobmfdecInPort;
		if (inPort == 0)
			return 0;
		if (!inPort->Open(this, properties)) {
			delete inPort;
			return 0;
		}
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(0) && inPort->AddProperty(number)) {
			m_inPort = inPort;
		} else {
			delete inPort;
			inPort = 0;
			if (number != 0)
				delete number;
		}
		return inPort;
	}
	outPort = new BeIsobmfdecOutPort;
	if (outPort == 0)
		return 0;
	if (!outPort->Open(this, properties)) {
		delete outPort;
		return 0;
	}
	number = 0;
	trackIndex = properties->Find("isobmfdec-outport-trackidx");
	streamKind = properties->Find("isobmfdec-outport-streamkind");
	output = (BeIsobmfdecOutput *)beMalloc(sizeof(*output));
	if (trackIndex != 0 && trackIndex->GetValue(0) != 0 && streamKind != 0 &&
	    streamKind->GetValue(0) != 0 && output != 0) {
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(m_outputs.Count()) && outPort->AddProperty(number)) {
			output->streamKind = streamKind->GetValue(0)->value.int32Value;
			output->trackIndex = trackIndex->GetValue(0)->value.uint16Value;
			output->port = outPort;
			if (m_outputs.Add(output))
				return outPort;
			beFree(output);
			delete outPort;
			delete number;
			return 0;
		}
	}
	if (output != 0)
		beFree(output);
	delete outPort;
	if (number != 0)
		delete number;
	return 0;
}

BePortBase *BeIsobmfdec::GetPort(BePropertySet *properties)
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
	    number->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32) {
		if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
			port = m_inPort;
			if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
				return 0;
		} else if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_OUTPUT) {
			/* the port is looked up by the kind's value, not by the number */
			if (m_outputs.Get(kind->GetValue(0)->value.uint32Value) != 0) {
				port = m_outputs.Get(kind->GetValue(0)->value.uint32Value)->port;
				if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
					return 0;
			}
		}
	}
	return port;
}

void BeIsobmfdec::SendHeaderParsed(bool parsed, SceUInt64 durationUs, BeIsobmfdecDataMap *map)
{
	BeIsobmfdecHeaderEvent event;

	event.m_data.parsed = parsed;
	event.m_data.durationUs = durationUs;
	beComponentSendEvent(this, &event);
}

void BeIsobmfdec::SendTracks(SceUInt32 count, BeIsobmfdecTrackInfo *infos)
{
	BeIsobmfdecTrackEvent event;
	BeIsobmfdecTrackChoice *choice;
	BeIsobmfdecTrackInfo *info;
	BePropertySet *properties;
	BeProperty *property;
	BePortBase *port;
	SceUInt32 index;
	int streamKind;
	uint16_t trackIndex;

	event.m_data.count = count;
	for (index = 0; index < count; index++) {
		choice = (BeIsobmfdecTrackChoice *)beMalloc(sizeof(*choice));
		if (choice == 0)
			continue;
		choice->chosen = false;
		choice->info = &infos[index];
		if (!event.m_data.choices.Add(choice))
			beFree(choice);
	}
	beComponentSendEvent(this, &event);
	for (index = 0; index < count; index++) {
		choice = event.m_data.choices.Get(index);
		m_tracks[index].chosen = choice->chosen;
		if (!choice->chosen)
			continue;
		info = &infos[index];
		properties = new BePropertySet;
		BePortEvent portEvent;

		if (properties == 0)
			continue;
		do {
			if (!properties->Init())
				break;
			streamKind = info->streamKind;
			trackIndex = info->index;
			property = new BeMportKindProperty;
			if (property == 0)
				break;
			if (!static_cast<BeMportKindProperty *>(property)->Set(BE_MPORT_KIND_OUTPUT) ||
			    !properties->Add(property)) {
				delete property;
				break;
			}
			property = new BeAvDataIdProperty;
			if (property == 0)
				break;
			if (!static_cast<BeAvDataIdProperty *>(property)->Set(BE_AVDATAID_ESSTREAM) ||
			    !properties->Add(property)) {
				delete property;
				break;
			}
			property = new BeMportDataCapProperty;
			if (property == 0)
				break;
			if (!static_cast<BeMportDataCapProperty *>(property)->Set(0) ||
			    !properties->Add(property)) {
				delete property;
				break;
			}
			property = new BeIsobmfdecOutportTrackIdxProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfdecOutportTrackIdxProperty *>(property)->Set(trackIndex) ||
			    !properties->Add(property)) {
				if (property != 0)
					delete property;
				break;
			}
			property = new BeIsobmfdecOutportStreamKindProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfdecOutportStreamKindProperty *>(property)->Set(streamKind) ||
			    !properties->Add(property)) {
				if (property != 0)
					delete property;
				break;
			}
			port = CreatePort(properties);
			if (port == 0)
				break;
			if (info->streamKind == BE_ISOBMF_TRACK_AAC) {
				m_sampleRate = info->sampleRate;
				m_channels = info->channels;
			}
			if (beIsobmfIsVideoTrack(info->streamKind)) {
				m_videoWidth = (SceUInt32)info->width;
				m_videoHeight = (SceUInt32)info->height;
			}
			portEvent.m_data.port = port;
			portEvent.m_data.descKind = BE_DESC_KIND_AU;
			beComponentSendEvent(this, &portEvent);
			BeCommandMessage play(BE_COMMAND_PLAY);
			BePortBase::SendThrough(port, &play);
		} while (0);
		delete properties;
	}
}

SceInt64 BeIsobmfdec::GetDataSizeForTime(SceUInt64 timeUs)
{
	SceInt64 size = -1;
	SceInt64 trackSize;
	int index;

	LockTracks();
	if ((m_flags & BE_ISOBMFDEC_PARSED) && m_trackCount > 0 && timeUs <= m_durationUs) {
		for (index = 0; index < m_trackCount; index++) {
			trackSize = m_tracks[index].track.GetDataSizeForTime(timeUs, m_fileSize);
			if (trackSize > size)
				size = trackSize;
		}
	}
	UnlockTracks();
	return size;
}

SceInt64 BeIsobmfdec::GetTimeForDataSize(SceUInt64 size)
{
	SceInt64 timeUs = -1;
	SceInt64 trackTimeUs;
	int index;
	int type;

	LockTracks();
	if ((m_flags & BE_ISOBMFDEC_PARSED) && m_trackCount > 0 && size <= m_fileSize) {
		if (size == m_fileSize) {
			timeUs = m_durationUs;
		} else {
			for (index = 0; index < m_trackCount; index++) {
				type = m_tracks[index].track.GetType();
				if (!beIsobmfIsVideoTrack(type) && !beIsobmfIsAudioTrack(type))
					continue;
				trackTimeUs = m_tracks[index].track.GetTimeForDataSize(size);
				if ((timeUs < 0 && trackTimeUs >= 0) || trackTimeUs < timeUs)
					timeUs = trackTimeUs;
			}
		}
	}
	UnlockTracks();
	return timeUs;
}

static inline void beIsobmfdecInportCapabilitiesDestroy(void)
{
	if (g_beIsobmfdecInportCapabilities != 0) {
		delete g_beIsobmfdecInportCapabilities;
		g_beIsobmfdecInportCapabilities = 0;
	}
}

static inline void beIsobmfdecOutportCapabilitiesDestroy(void)
{
	if (g_beIsobmfdecOutportCapabilities != 0) {
		delete g_beIsobmfdecOutportCapabilities;
		g_beIsobmfdecOutportCapabilities = 0;
	}
}

/* The input port's capabilities, made on first use: any port number and kind, the stream. */
static inline BePropertySet *beIsobmfdecInportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beIsobmfdecInportCapabilities == 0) {
		g_beIsobmfdecInportCapabilities = new BePropertySet;
		if (g_beIsobmfdecInportCapabilities == 0)
			return 0;
		if (!g_beIsobmfdecInportCapabilities->Init()) {
			beIsobmfdecInportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beIsobmfdecInportCapabilities;
		if (capabilities == 0)
			return 0;
		do {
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
			return g_beIsobmfdecInportCapabilities;
		} while (0);
		beIsobmfdecInportCapabilitiesDestroy();
		return 0;
	}
	return g_beIsobmfdecInportCapabilities;
}

/*
 * The output ports' capabilities, made on first use: any port number, kind, track index and
 * stream kind; elementary streams.
 */
static inline BePropertySet *beIsobmfdecOutportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeProperty *portProperty;
	BeProperty *property;

	if (g_beIsobmfdecOutportCapabilities == 0) {
		g_beIsobmfdecOutportCapabilities = new BePropertySet;
		if (g_beIsobmfdecOutportCapabilities == 0)
			return 0;
		if (!g_beIsobmfdecOutportCapabilities->Init()) {
			beIsobmfdecOutportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beIsobmfdecOutportCapabilities;
		do {
			if (capabilities == 0)
				break;
			portProperty = new BeMportNoProperty;
			if (portProperty == 0)
				break;
			if (!static_cast<BeMportNoProperty *>(portProperty)->SetSupported() ||
			    !capabilities->Add(portProperty)) {
				delete portProperty;
				break;
			}
			portProperty = new BeMportKindProperty;
			if (portProperty == 0)
				break;
			if (!static_cast<BeMportKindProperty *>(portProperty)->SetSupported() ||
			    !capabilities->Add(portProperty)) {
				delete portProperty;
				break;
			}
			portProperty = new BeAvDataIdProperty;
			if (portProperty == 0)
				break;
			if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_ESSTREAM) ||
			    !capabilities->Add(portProperty)) {
				delete portProperty;
				break;
			}
			portProperty = new BeMportDataCapProperty;
			if (portProperty == 0)
				break;
			if (!static_cast<BeMportDataCapProperty *>(portProperty)->Set(0) ||
			    !capabilities->Add(portProperty)) {
				delete portProperty;
				break;
			}
			property = new BeIsobmfdecOutportTrackIdxProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfdecOutportTrackIdxProperty *>(property)->SetSupported() ||
			    !g_beIsobmfdecOutportCapabilities->Add(property))
				break;
			property = new BeIsobmfdecOutportStreamKindProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfdecOutportStreamKindProperty *>(property)->SetSupported() ||
			    !g_beIsobmfdecOutportCapabilities->Add(property))
				break;
			return g_beIsobmfdecOutportCapabilities;
		} while (0);
		beIsobmfdecOutportCapabilitiesDestroy();
		return 0;
	}
	return g_beIsobmfdecOutportCapabilities;
}

BeComponentCreator beIsobmfdecComponentRegister(void)
{
	BePropertyValue priorities[2];
	BePropertyValue stackSizes[2];
	BeProperty *property;

	if (beIsobmfdecInportCapabilitiesGet() == 0)
		return 0;
	if (beIsobmfdecOutportCapabilitiesGet() == 0) {
		beIsobmfdecInportCapabilitiesDestroy();
		return 0;
	}
	if (g_beIsobmfdecCapabilities == 0) {
		g_beIsobmfdecCapabilities = new BePropertySet;
		if (g_beIsobmfdecCapabilities == 0 || !g_beIsobmfdecCapabilities->Init()) {
			if (g_beIsobmfdecCapabilities != 0)
				delete g_beIsobmfdecCapabilities;
			g_beIsobmfdecCapabilities = 0;
			return 0;
		}
		/* the decoder id, the page buffer, thread priority and stack size ranges, the order */
		do {
			property = new BeIsobmfSdecProperty;
			if (property == 0 || !g_beIsobmfdecCapabilities->Add(property))
				break;
			property = new BeIsobmfPageSizeProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfPageSizeProperty *>(property)->SetSupported() ||
			    !g_beIsobmfdecCapabilities->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (property == 0)
				break;
			priorities[0].type = BE_PROPERTY_TYPE_INT32;
			priorities[0].value.int32Value = 191;
			priorities[1].type = BE_PROPERTY_TYPE_INT32;
			priorities[1].value.int32Value = 1;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_RANGE_REVERSED, priorities, 2) ||
			    !g_beIsobmfdecCapabilities->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (property == 0)
				break;
			stackSizes[0].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[0].value.uint32Value = 0x2000;
			stackSizes[1].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[1].value.uint32Value = 0x40000;
			if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_RANGE, stackSizes, 2) ||
			    !g_beIsobmfdecCapabilities->Add(property))
				break;
			property = new BeIsobmfdecDmuxOrderProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfdecDmuxOrderProperty *>(property)->SetSupported() ||
			    !g_beIsobmfdecCapabilities->Add(property))
				break;
			property = new BeIsobmfdecAutoRewindProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfdecAutoRewindProperty *>(property)->SetSupported() ||
			    !g_beIsobmfdecCapabilities->Add(property))
				break;
			property = new BeIsobmfdecStartTimeoutProperty;
			if (property == 0 ||
			    !static_cast<BeIsobmfdecStartTimeoutProperty *>(property)->SetSupported() ||
			    !g_beIsobmfdecCapabilities->Add(property))
				break;
			if (beComponentRegister(BE_KIND_ISOBMFDEC, beIsobmfdecCreate, g_beIsobmfdecCapabilities) ==
			    true)
				return beIsobmfdecCreate;
			return 0;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beIsobmfdecCapabilities != 0)
			delete g_beIsobmfdecCapabilities;
		g_beIsobmfdecCapabilities = 0;
		return 0;
	}
	return 0;
}

void beIsobmfdecComponentUnregister(void)
{
	beComponentUnregister(BE_KIND_ISOBMFDEC);
	if (g_beIsobmfdecCapabilities != 0) {
		delete g_beIsobmfdecCapabilities;
		g_beIsobmfdecCapabilities = 0;
	}
	if (g_beIsobmfdecInportCapabilities != 0) {
		delete g_beIsobmfdecInportCapabilities;
		g_beIsobmfdecInportCapabilities = 0;
	}
	if (g_beIsobmfdecOutportCapabilities != 0) {
		delete g_beIsobmfdecOutportCapabilities;
		g_beIsobmfdecOutportCapabilities = 0;
	}
}

bool BeIsobmfdec::GetInfo(BeComponentInfo *info)
{
	if (info == 0)
		return false;
	if (info->m_kind != m_kind)
		return false;
	static_cast<BeIsobmfdecInfo *>(info)->m_bitrate = m_bitrate;
	return true;
}

bool BeIsobmfdec::WriteSample(int trackIndex, BeIsobmfSampleInfo *info, bool first, const void *data,
	SceUInt32 size)
{
	BeIsobmfdecOutput *output;
	BeComponentDescRegistry *registry;
	BeComponentLink *links;
	BeComponentLink *format;
	BeComponentLink *frameSize;
	BeAuDesc *au;
	BePayload *payload;
	BeAuAudioFormatDesc *formatDesc;
	BeVframeSizeDesc *frameSizeDesc;
	int freeCount;
	int tries;
	int index;
	bool result;

	if (size == 0)
		return false;
	/* the caller holds the track lock; the ports may wait */
	UnlockTracks();
	for (index = 0;; index++) {
		if (index >= m_outputs.Count()) {
			output = 0;
			break;
		}
		if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->trackIndex == trackIndex) {
			output = m_outputs.Get(index);
			break;
		}
	}
	result = false;
	if (output != 0) {
		registry = g_beComponentDescRegistry;
		tries = 0;
		while (!(m_flags & BE_ISOBMFDEC_COMMAND)) {
			if (!(m_flags & BE_ISOBMFDEC_STARTED) || (m_flags & BE_ISOBMFDEC_FLUSH_REQUEST) ||
			    registry == 0 || output->port == 0)
				break;
			freeCount = 0;
			if (!output->port->GetFreeCount(&freeCount) || freeCount <= 0) {
				if (output->streamKind == BE_ISOBMF_TRACK_TEXT &&
				    ++tries > BE_ISOBMFDEC_TEXT_PAYLOAD_RETRIES)
					output->port->DropPayload();
			} else {
				payload = new BePayload;
				if (payload != 0) {
					links = 0;
					if (first && (links = registry->Create(BE_DESC_KIND_AU)) != 0) {
						au = static_cast<BeAuDesc *>(links->m_desc);
						format = 0;
						if (output->streamKind == BE_ISOBMF_TRACK_AAC) {
							format = registry->Create(BE_DESC_KIND_AU_AUDIO_FORMAT);
							if (format != 0) {
								formatDesc = static_cast<BeAuAudioFormatDesc *>(format->m_desc);
								if (formatDesc != 0) {
									formatDesc->m_data.fields = BE_AU_AUDIO_FORMAT_SAMPLE_RATE |
										BE_AU_AUDIO_FORMAT_CHANNELS;
									formatDesc->m_data.sampleRate = m_sampleRate;
									formatDesc->m_data.channels = m_channels;
								} else {
									registry->Release(format);
									format = 0;
								}
							}
						}
						frameSize = 0;
						if (beIsobmfIsVideoTrack(output->streamKind)) {
							frameSize = registry->Create(BE_DESC_KIND_VFRAME_SIZE);
							if (frameSize != 0) {
								frameSizeDesc = static_cast<BeVframeSizeDesc *>(frameSize->m_desc);
								if (frameSizeDesc != 0) {
									frameSizeDesc->m_data.width = m_videoWidth;
									frameSizeDesc->m_data.height = m_videoHeight;
								} else {
									registry->Release(frameSize);
									frameSize = 0;
								}
							}
						}
						if (format != 0)
							links->Append(format);
						if (frameSize != 0)
							links->Append(frameSize);
						if (au != 0) {
							au->m_data.times.invalidTime = -1;
							au->m_data.times.timescale = 90000;
							au->m_data.times.pts = -1;
							au->m_data.times.dts = -1;
							au->m_data.times.valid = 1;
							au->m_data.times.ptsBits = 33;
							if (info != 0) {
								au->m_data.times.dts = info->dts;
								au->m_data.times.pts = info->pts;
								au->m_data.position = info->offset;
							}
							au->m_data.streamKind = output->streamKind;
							au->m_data.streamId = output->trackIndex;
						}
					}
					if ((m_flags & BE_ISOBMFDEC_STARTED) && !(m_flags & BE_ISOBMFDEC_FLUSH_REQUEST) &&
					    payload->Set(data, size, 0, BE_AVDATAID_ESSTREAM, links, 0) &&
					    output->port->Push(payload, 0)) {
						if (output->streamKind == BE_ISOBMF_TRACK_TEXT) {
							result = true;
							break;
						}
						payload = 0;
						if (output->port->Flush()) {
							result = true;
							break;
						}
					}
					if (links != 0)
						registry->Release(links);
				}
				tries++;
				if (payload != 0)
					delete payload;
			}
			beOsSleepMs(10);
		}
	}
	LockTracks();
	return result;
}

void BeIsobmfdec::GetAvcProfile(BeIsobmfdecAvcProfileMessage *message)
{
	int index;

	if (message == 0 || message->GetId() != BE_MESSAGE_ISOBMFDEC_GET_AVC_PROFILE || m_movie == 0)
		return;
	LockTracks();
	for (index = 0; index < m_trackCount; index++) {
		if (m_tracks[index].track.GetType() != BE_ISOBMF_TRACK_AVC ||
		    m_tracks[index].track.GetDecoderConfig() == 0)
			continue;
		BeAvcConfig config(m_tracks[index].track.GetDecoderConfig());

		switch (config.GetProfileClass()) {
		case BE_AVC_CONFIG_BAD_PROFILE:
			message->m_request.profile = BE_AVC_CONFIG_BAD_PROFILE;
			break;
		case BE_AVC_CONFIG_BAD_WIDTH:
			message->m_request.profile = BE_AVC_CONFIG_BAD_WIDTH;
			break;
		case BE_AVC_CONFIG_BAD_HEIGHT:
			message->m_request.profile = BE_AVC_CONFIG_BAD_HEIGHT;
			break;
		default:
			message->m_request.profile = BE_AVC_CONFIG_SUPPORTED;
			break;
		}
	}
	UnlockTracks();
}

bool BeIsobmfdec::ReportTracks()
{
	BeIsobmfdecTrackInfo *infos = new BeIsobmfdecTrackInfo[m_trackCount];
	BeIsobmfdecTrackInfo *info;
	BeIsobmfTrack *track;
	int index;

	LockTracks();
	for (index = 0; index < m_trackCount; index++) {
		info = &infos[index];
		info->index = index;
		info->trackId = m_tracks[index].track.GetTrackId();
		info->flags = 0;
		info->width = 0;
		info->height = 0;
		info->streamKind = m_tracks[index].track.GetType();
		info->avcLevel = 0;
		if (m_tracks[index].track.GetTrackSize(&info->width, &info->height))
			info->flags |= BE_ISOBMFDEC_TRACK_SIZE;
		info->volume = m_tracks[index].track.GetVolume();
		g_beClibMemset(info->language, 0, sizeof(info->language));
		if (m_tracks[index].track.GetLanguage(info->language))
			info->flags |= BE_ISOBMFDEC_TRACK_LANGUAGE;
		info->videoHeight = 0;
		info->videoWidth = 0;
		if (m_tracks[index].track.GetVideoSize(&info->videoWidth, &info->videoHeight))
			info->flags |= BE_ISOBMFDEC_TRACK_VIDEO_SIZE;
		g_beClibMemset(&info->aperture, 0, sizeof(info->aperture));
		if (m_tracks[index].track.GetCleanAperture(&info->aperture))
			info->flags |= BE_ISOBMFDEC_TRACK_APERTURE;
		g_beClibMemset(&info->aspect, 0, sizeof(info->aspect));
		if (m_tracks[index].track.GetPixelAspect(&info->aspect))
			info->flags |= BE_ISOBMFDEC_TRACK_ASPECT;
		track = &m_tracks[index].track;
		if (info->streamKind == BE_ISOBMF_TRACK_AAC) {
			BeAacConfig config(track->GetDecoderConfig());

			info->maxBitrate = config.GetMaxBitrate();
			info->avgBitrate = config.GetAvgBitrate();
			info->sampleRate = config.GetSamplingFrequency();
			info->channels = config.GetChannelConfiguration();
			info->sbr = config.HasSbr();
		} else if (info->streamKind == BE_ISOBMF_TRACK_AVC && track->GetDecoderConfig() != 0) {
			BeAvcConfig config(track->GetDecoderConfig());

			info->avcLevel = config.GetLevel();
		}
	}
	UnlockTracks();
	SendTracks(m_trackCount, infos);
	delete[] infos;
	return true;
}

bool BeIsobmfdec::HandleMessage(BeMessage *message, BePortBase *port)
{
	if (message == 0)
		return false;
	switch (message->GetId()) {
	case BE_MESSAGE_ISOBMFDEC_REPORT_TRACKS:
		m_mutex->Lock();
		m_outputs.Empty();
		ReportTracks();
		m_flags |= BE_ISOBMFDEC_STARTED;
		m_mutex->Unlock();
		break;
	case BE_MESSAGE_ISOBMFDEC_GET_MOVIE:
		m_mutex->Lock();
		static_cast<BeIsobmfdecMovieMessage *>(message)->m_request.movie = m_movie;
		m_mutex->Unlock();
		break;
	case BE_MESSAGE_ISOBMFDEC_GET_AVC_PROFILE:
		m_mutex->Lock();
		GetAvcProfile(static_cast<BeIsobmfdecAvcProfileMessage *>(message));
		m_mutex->Unlock();
		break;
	default:
		break;
	}
	return true;
}

bool BeIsobmfdec::HandleCommand(BeMessage *message)
{
	BeProperty *timeoutProperty;
	BeSeekMessage *seek;
	SceInt64 startMs;
	SceUInt32 id;
	int timeoutMs;
	int index;
	bool result;

	if (message == 0)
		return false;
	id = message->GetId();
	result = true;
	switch (id) {
	case BE_COMMAND_PLAY:
		if (m_mutex == 0) {
			result = false;
			break;
		}
		timeoutProperty = m_properties->Find("isobmfdec-start-timeout");
		timeoutMs = 0;
		if (timeoutProperty != 0 && timeoutProperty->GetValue(0) != 0)
			timeoutMs = timeoutProperty->GetValue(0)->value.int32Value;
		startMs = beOsGetTimeMs();
		m_mutex->Lock();
		if ((m_flags & BE_ISOBMFDEC_RUNNING) && !(m_flags & BE_ISOBMFDEC_STARTED)) {
			m_flags |= BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_PLAY_REQUEST;
			while (!(m_flags & BE_ISOBMFDEC_PARSED)) {
				if (timeoutMs > 0 && (SceUInt64)(beOsGetTimeMs() - startMs) > (SceUInt64)timeoutMs)
					break;
				if (!(m_flags & BE_ISOBMFDEC_RUNNING) || (m_flags & BE_ISOBMFDEC_END))
					break;
				m_mutex->Wait(BE_ISOBMFDEC_COND_PARSED, 10);
			}
			if (!(m_flags & BE_ISOBMFDEC_STARTED) && !(m_flags & BE_ISOBMFDEC_PLAYING))
				result = false;
		}
		m_mutex->Unlock();
		break;
	case BE_COMMAND_PAUSE:
		if (m_mutex != 0) {
			m_mutex->Lock();
			if (m_flags & BE_ISOBMFDEC_STARTED)
				m_flags = (m_flags & ~(BE_ISOBMFDEC_STARTED | BE_ISOBMFDEC_PLAYING)) |
					BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_PAUSE_REQUEST;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_PREPARE:
		if (m_mutex != 0) {
			m_mutex->Lock();
			m_flags |= BE_ISOBMFDEC_PREPARED;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_DISCARD:
		if (m_mutex != 0) {
			m_mutex->Lock();
			m_flags &= ~BE_ISOBMFDEC_PREPARED;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_FLUSH:
		if (m_mutex != 0) {
			m_mutex->Lock();
			m_flags |= BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_FLUSH_REQUEST;
			m_mutex->Unlock();
		} else {
			result = false;
		}
		break;
	case BE_COMMAND_SEEK:
		if (m_mutex != 0) {
			m_mutex->Lock();
			seek = static_cast<BeSeekMessage *>(message);
			if (seek->m_seek.fields & BE_SEEK_HAS_MODE)
				m_seekSpeed = seek->m_seek.mode;
			if (seek->m_seek.fields & BE_SEEK_HAS_TIME)
				m_seekTimeUs = (SceInt64)seek->m_seek.timeMs * 1000;
			m_flags |= BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_SEEK_REQUEST;
			m_mutex->Unlock();
		}
		break;
	default:
		break;
	}
	for (index = 0; index < m_outputs.Count(); index++) {
		if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port != 0 &&
		    m_outputs.Get(index)->port->m_peer != 0 && result &&
		    m_outputs.Get(index)->streamKind != BE_ISOBMF_TRACK_TEXT)
			result = BePortBase::SendThrough(m_outputs.Get(index)->port, message->AddRef());
	}
	if (id == BE_COMMAND_FLUSH) {
		if (m_mutex == 0)
			return false;
		m_mutex->Lock();
		if (m_inPort != 0)
			m_inPort->DropPayload();
		for (index = 0; index < m_outputs.Count(); index++) {
			if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port != 0)
				m_outputs.Get(index)->port->DropPayload();
		}
		m_mutex->Signal(BE_ISOBMFDEC_COND_FLUSHED);
		m_flags &= ~BE_ISOBMFDEC_FLUSH_REQUEST;
		m_mutex->Unlock();
	} else if (id == BE_COMMAND_PAUSE) {
		if (m_mutex != 0) {
			m_mutex->Lock();
			if (m_flags & BE_ISOBMFDEC_PAUSE_REQUEST)
				m_mutex->Wait(BE_ISOBMFDEC_COND_PAUSED, 0);
			m_mutex->Unlock();
		}
	}
	return result;
}

static BeAvComponent *beIsobmfdecCreate(int kind, BePropertySet *properties)
{
	if (g_beIsobmfdecCapabilities != 0 && kind == BE_KIND_ISOBMFDEC &&
	    g_beIsobmfdecCapabilities->AcceptsAll(properties))
		return new BeIsobmfdec;
	return 0;
}

inline void BeIsobmfdec::TakeData(BePayload *payload, void *buffer, SceUInt32 size, int &length)
{
	BeComponentLink *link;
	BeAvStreamDesc *desc;
	SceUInt64 now;

	if (payload->m_links != 0) {
		link = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM);
		if (link != 0) {
			desc = static_cast<BeAvStreamDesc *>(link->m_desc);
			if (desc != 0) {
				m_position = desc->m_data.position;
				m_fileSize = desc->m_data.streamSize;
			}
		}
	}
	if (payload->m_data != 0 && payload->m_length != 0 && payload->m_length <= size) {
		g_beClibMemset(buffer, 0, size);
		g_beClibMemcpy(buffer, payload->m_data, payload->m_length);
		length = payload->m_length;
		m_position += length;
		now = beOsGetTimeUs();
		m_bitrateBytes += length;
		if (now - m_bitrateTime > BE_ISOBMFDEC_BITRATE_PERIOD && m_bitrateBytes != 0) {
			m_bitrate = m_bitrateBytes * 8 * 1000000 / (now - m_bitrateTime);
			m_bitrateTime = now;
			m_bitrateBytes = 0;
		}
	}
	if (payload != 0)
		delete payload;
}

int BeIsobmfdec::ReadAt(void *buffer, SceUInt64 offset, SceUInt32 size)
{
	BePayload *payload;
	int length;

	if (buffer == 0 || size == 0)
		return -1;
	length = -1;
	if (m_inPort != 0) {
		payload = 0;
		BeStreamReadAtMessage message;

		length = 0;
		message.m_request.offset = offset;
		message.m_request.size = size;
		if (!m_inPort->m_paused && m_inPort->Pull(&payload, &message) && payload != 0)
			TakeData(payload, buffer, size, length);
		else
			beOsSleepMs(100);
	}
	return length;
}

/* How the thread steps through the samples at a speed: forward in order, or sync samples only. */
static inline int beIsobmfdecStepMode(int speed)
{
	if (speed < 0)
		return BE_ISOBMFDEC_STEP_BACKWARD;
	if (speed > BE_ISOBMFDEC_DEFAULT_SPEED)
		return BE_ISOBMFDEC_STEP_FORWARD;
	return BE_ISOBMFDEC_STEP_ALL;
}

/* Whether sample a goes out before sample b in m_order's BE_ISOBMFDEC_ORDER_DTS. */
static inline bool beIsobmfdecDtsPrecedes(const BeIsobmfSampleInfo *a, const BeIsobmfSampleInfo *b)
{
	SceUInt32 aHigh = (SceUInt32)(a->dts >> 32);
	SceUInt32 bHigh = (SceUInt32)(b->dts >> 32);

	return (aHigh == bHigh && (SceUInt32)b->dts > (SceUInt32)a->dts) ||
	       (aHigh != bHigh && (SceUInt32)b->dts < (SceUInt32)a->dts);
}

inline bool BeIsobmfdec::IsReading()
{
	return (m_flags & BE_ISOBMFDEC_RUNNING) && (m_flags & BE_ISOBMFDEC_COMMAND) != BE_ISOBMFDEC_COMMAND;
}

inline void BeIsobmfdec::FinishSample(int selected, int mode, bool written, BeIsobmfSampleInfo *info,
	BeIsobmfdecPending *pending)
{
	BeIsobmfSampleInfo end;
	uint8_t terminator[4];

	if (written) {
		if (mode != BE_ISOBMFDEC_STEP_ALL) {
			if (mode == BE_ISOBMFDEC_STEP_BACKWARD) {
				LockTracks();
				m_tracks[selected].track.PrevSample(true);
				UnlockTracks();
			} else {
				LockTracks();
				m_tracks[selected].track.NextSample(true);
				UnlockTracks();
			}
		} else {
			LockTracks();
			m_tracks[selected].track.NextSample(false);
			if (m_tracks[selected].track.GetType() == BE_ISOBMF_TRACK_TEXT) {
				/* after the last text sample an empty one ends the subtitles */
				m_tracks[selected].track.GetSampleInfo(&end, false);
				if (end.sample == m_tracks[selected].track.GetSampleCount()) {
					g_beClibMemset(terminator, 0, sizeof(terminator));
					end.size = 2;
					beIsobmfdecWriteSample(terminator, sizeof(terminator), &m_tracks[selected], &end, this);
				}
			}
			UnlockTracks();
		}
		pending[selected].pending = false;
	} else if (info->reserved != 0) {
		pending[selected].pending = true;
		pending[selected].info = *info;
	}
}

inline void BeIsobmfdec::SkipToLastSample(int selected)
{
	LockTracks();
	m_tracks[selected].track.SetSample(m_tracks[selected].track.GetSampleCount() - 1);
	UnlockTracks();
}

inline void BeIsobmfdec::GrowSampleBuffer(SceUInt32 size)
{
	uint8_t *sample;

	if (m_sampleSize < size) {
		sample = (uint8_t *)beMemalign(BE_ISOBMFDEC_SAMPLE_ALIGN,
			size - (size & (BE_ISOBMFDEC_SAMPLE_ALIGN - 1)) + BE_ISOBMFDEC_SAMPLE_ALIGN);
		if (sample != 0) {
			if (m_sample != 0)
				beFree(m_sample);
			m_sample = sample;
			m_sampleSize = size - (size & (BE_ISOBMFDEC_SAMPLE_ALIGN - 1)) + BE_ISOBMFDEC_SAMPLE_ALIGN;
		}
	}
}

void BeIsobmfdec::PassSample(BeIsobmfSampleInfo *infos, BeIsobmfdecPending *pending)
{
	BeIsobmfSampleInfo *info;
	int mode;
	int selected = -1;
	bool blocked;
	bool pass;
	SceUInt32 done;
	int retries;
	int length;
	bool written;
	int i;

	mode = beIsobmfdecStepMode(m_speed);
	if (mode != BE_ISOBMFDEC_STEP_ALL) {
		/* fast forward and rewind pass the video tracks' sync samples only */
		LockTracks();
		blocked = false;
		for (i = 0; i < m_trackCount; i++) {
			if (infos[i].valid && m_tracks[i].chosen && beIsobmfIsVideoTrack(m_tracks[i].track.GetType())) {
				if (!pending[i].pending || pending[i].info.sample != infos[i].sample) {
					selected = i;
					break;
				}
				blocked = true;
			}
		}
		UnlockTracks();
		if (blocked && selected == -1)
			beOsSleepMs(1);
		pass = true;
	} else {
		LockTracks();
		blocked = false;
		switch (m_order) {
		case BE_ISOBMFDEC_ORDER_OFFSET:
			for (i = 0; i < m_trackCount; i++) {
				if (infos[i].valid && m_tracks[i].chosen &&
				    (selected == -1 || infos[selected].offset > infos[i].offset)) {
					if (m_tracks[i].track.GetType() == BE_ISOBMF_TRACK_TEXT) {
						selected = i;
					} else if (m_tracks[i].track.GetSampleCount() == 1 || !infos[i].last) {
						if (pending[i].pending && pending[i].info.sample == infos[i].sample)
							blocked = true;
						else
							selected = i;
					}
				}
			}
			break;
		case BE_ISOBMFDEC_ORDER_DTS_LOW:
			for (i = 0; i < m_trackCount; i++) {
				if (infos[i].valid && m_tracks[i].chosen &&
				    (selected == -1 || (SceUInt32)infos[selected].dts > (SceUInt32)infos[i].dts)) {
					if (m_tracks[i].track.GetType() == BE_ISOBMF_TRACK_TEXT) {
						selected = i;
					} else if (m_tracks[i].track.GetSampleCount() == 1 || !infos[i].last) {
						if (pending[i].pending && pending[i].info.sample == infos[i].sample)
							blocked = true;
						else
							selected = i;
					}
				}
			}
			break;
		default:
			for (i = 0; i < m_trackCount; i++) {
				if (infos[i].valid && m_tracks[i].chosen &&
				    (selected == -1 || beIsobmfdecDtsPrecedes(&infos[i], &infos[selected]))) {
					if (m_tracks[i].track.GetType() == BE_ISOBMF_TRACK_TEXT) {
						selected = i;
					} else if (m_tracks[i].track.GetSampleCount() == 1 || !infos[i].last) {
						if (pending[i].pending && pending[i].info.sample == infos[i].sample)
							blocked = true;
						else
							selected = i;
					}
				}
			}
			break;
		}
		UnlockTracks();
		pass = false;
		if (!blocked || selected != -1) {
			if (selected != -1 && (m_fileSize == (SceUInt64)-1 || !infos[selected].last ||
			    infos[selected].offset + infos[selected].size <= m_fileSize)) {
				m_flags &= ~(BE_ISOBMFDEC_END | BE_ISOBMFDEC_END_SENT);
				pass = true;
			} else if (m_position != 0 && !(m_flags & BE_ISOBMFDEC_END)) {
				m_flags |= BE_ISOBMFDEC_END;
			}
		}
	}
	if (!pass || selected == -1)
		return;

	info = &infos[selected];
	if (info->offset + info->size > m_fileSize && m_fileSize != (SceUInt64)-1) {
		/* the sample is past the end of the file: stop the track */
		SkipToLastSample(selected);
		return;
	}
	GrowSampleBuffer(info->size);
	if (m_sampleSize < info->size)
		return;
	done = 0;
	retries = 0;
	if (info->size != 0) {
		do {
			if (!IsReading() || m_stop)
				break;
			length = ReadAt(m_sample + done, info->offset + done, info->size - done);
			if (length == 0) {
				retries++;
				beOsSleepUs(100);
			}
			if (length < 0 || retries > BE_ISOBMFDEC_READ_RETRIES)
				break;
			done += length;
		} while (done < info->size);
	}
	if (done == info->size && !m_stop && IsReading()) {
		LockTracks();
		written = beIsobmfdecWriteSample(m_sample, m_sampleSize, &m_tracks[selected], info, this);
		UnlockTracks();
		FinishSample(selected, mode, written, info, pending);
	}
}

int BeIsobmfdec::Read(void *buffer, SceUInt32 size)
{
	BePayload *payload;
	int length;

	if (buffer == 0 || size == 0)
		return -1;
	length = -1;
	if (m_inPort != 0) {
		payload = 0;
		BeStreamReadMessage message;

		message.m_request.size = size;
		if (!m_inPort->m_paused && m_inPort->Pull(&payload, &message) && payload != 0)
			TakeData(payload, buffer, size, length);
		else
			beOsSleepMs(100);
	}
	return length;
}

inline bool BeIsobmfdec::SeekInput(SceUInt64 offset)
{
	BeStreamSeekMessage seek;

	seek.m_request.origin = BE_STREAM_SEEK_SET;
	seek.m_request.offset = offset;
	if (m_inPort != 0 && m_inPort->m_peer != 0 && m_inPort->m_peer->m_component != 0 &&
	    beComponentDeliver(m_inPort->m_peer->m_component, &seek)) {
		m_position = offset;
		return true;
	}
	return false;
}

/*
 * Fills the page buffer with the page at offset; false when the thread is to stop, the input
 * failed, or a seek toward the page went out and the page is read the next time.
 */
inline bool BeIsobmfdec::LoadPage(SceUInt64 offset)
{
	SceUInt32 got;
	int retries;
	int length;

	if (m_position != offset && SeekInput(offset))
		return false;
	retries = 0;
	for (got = 0; got < m_pagesSize; got += length) {
		if (m_position == m_fileSize)
			break;
		if (m_stop)
			return false;
		if (!IsReading())
			break;
		length = Read(m_pages + got, m_pagesSize - got);
		if (length == 0) {
			retries++;
			beOsSleepUs(100);
		}
		if (length < 0 || retries > BE_ISOBMFDEC_READ_RETRIES) {
			m_pagesOffset = (SceUInt64)-1;
			m_pagesLength = 0;
			return false;
		}
	}
	if (m_stop || !IsReading())
		return false;
	m_pagesLength = got;
	m_pagesOffset = offset;
	return true;
}

/* Copies the part of the sample info describes that the page buffer holds; false when none. */
inline bool BeIsobmfdec::CopyFromPage(BeIsobmfSampleInfo *info)
{
	SceUInt64 pageEnd = m_pagesOffset + m_pagesLength;
	SceUInt64 sampleEnd = info->offset + info->size;
	SceUInt32 source;
	SceUInt32 target;
	SceUInt32 length;

	if (m_pagesOffset > info->offset) {
		target = m_pagesOffset - info->offset;
		length = m_pagesLength;
		if (pageEnd > sampleEnd)
			length = sampleEnd - m_pagesOffset;
		source = 0;
		if (target == (SceUInt32)-1)
			return false;
	} else {
		source = info->offset - m_pagesOffset;
		length = m_pagesLength - source;
		if (pageEnd > sampleEnd)
			length = sampleEnd - info->offset;
		target = 0;
		if (source == (SceUInt32)-1)
			return false;
	}
	if (length == 0)
		return false;
	g_beClibMemcpy(m_sample + target, m_pages + source, length);
	return true;
}

void BeIsobmfdec::PassSampleFromPages(BeIsobmfSampleInfo *infos, BeIsobmfdecPending *pending)
{
	BeIsobmfSampleInfo *info;
	int mode;
	int selected = -1;
	bool blocked;
	bool pass;
	bool written;
	SceUInt64 base;
	SceUInt32 lead;
	SceUInt32 span;
	int pages;
	int i;

	mode = beIsobmfdecStepMode(m_speed);
	if (mode != BE_ISOBMFDEC_STEP_ALL) {
		LockTracks();
		blocked = false;
		for (i = 0; i < m_trackCount; i++) {
			if (infos[i].valid && m_tracks[i].chosen && beIsobmfIsVideoTrack(m_tracks[i].track.GetType())) {
				if (!pending[i].pending || pending[i].info.sample != infos[i].sample) {
					selected = i;
					break;
				}
				blocked = true;
			}
		}
		UnlockTracks();
		if (blocked && selected == -1)
			beOsSleepMs(1);
		pass = true;
	} else {
		LockTracks();
		switch (m_order) {
		case BE_ISOBMFDEC_ORDER_OFFSET:
			for (i = 0; i < m_trackCount; i++) {
				if (infos[i].valid && m_tracks[i].chosen &&
				    (selected == -1 || infos[selected].offset > infos[i].offset)) {
					if (m_tracks[i].track.GetType() == BE_ISOBMF_TRACK_TEXT)
						selected = i;
					else if (m_tracks[i].track.GetSampleCount() == 1 || !infos[i].last)
						selected = i;
				}
			}
			break;
		case BE_ISOBMFDEC_ORDER_DTS_LOW:
			for (i = 0; i < m_trackCount; i++) {
				if (infos[i].valid && m_tracks[i].chosen &&
				    (selected == -1 || (SceUInt32)infos[selected].dts > (SceUInt32)infos[i].dts)) {
					if (m_tracks[i].track.GetType() == BE_ISOBMF_TRACK_TEXT)
						selected = i;
					else if (m_tracks[i].track.GetSampleCount() == 1 || !infos[i].last)
						selected = i;
				}
			}
			break;
		default:
			for (i = 0; i < m_trackCount; i++) {
				if (infos[i].valid && m_tracks[i].chosen &&
				    (selected == -1 || beIsobmfdecDtsPrecedes(&infos[i], &infos[selected]))) {
					if (m_tracks[i].track.GetType() == BE_ISOBMF_TRACK_TEXT)
						selected = i;
					else if (m_tracks[i].track.GetSampleCount() == 1 || !infos[i].last)
						selected = i;
				}
			}
			break;
		}
		UnlockTracks();
		pass = false;
		if (selected != -1 && (m_fileSize == (SceUInt64)-1 || !infos[selected].last ||
		    infos[selected].offset + infos[selected].size <= m_fileSize)) {
			m_flags &= ~(BE_ISOBMFDEC_END | BE_ISOBMFDEC_END_SENT);
			pass = true;
		} else if (m_position != 0 && !(m_flags & BE_ISOBMFDEC_END)) {
			m_flags |= BE_ISOBMFDEC_END;
		}
	}
	if (!pass || selected == -1)
		return;

	info = &infos[selected];
	if (info->offset + info->size > m_fileSize && m_fileSize != (SceUInt64)-1) {
		SkipToLastSample(selected);
		return;
	}
	GrowSampleBuffer(info->size);
	if (m_pagesOffset <= info->offset && m_pagesOffset + m_pagesLength >= info->offset + info->size) {
		/* the page buffer holds the whole sample */
		LockTracks();
		written = beIsobmfdecWriteSample(m_pages + (info->offset - m_pagesOffset),
			m_pagesLength - (info->offset - m_pagesOffset), &m_tracks[selected], info, this);
		UnlockTracks();
	} else {
		lead = info->offset % m_pagesSize;
		base = info->offset - lead;
		span = lead + info->size;
		if ((lead + info->size) % m_pagesSize != 0)
			span += m_pagesSize - span % m_pagesSize;
		if (m_fileSize != 0 && base + span > m_fileSize)
			span = m_fileSize - base;
		if (m_sampleSize < info->size)
			return;
		pages = span / m_pagesSize;
		if (span % m_pagesSize != 0)
			pages++;
		if (mode == BE_ISOBMFDEC_STEP_BACKWARD) {
			for (i = pages - 1; i >= 0; i--) {
				if (m_stop)
					return;
				if (!IsReading())
					break;
				if (base + i * m_pagesSize != m_pagesOffset && !LoadPage(base + i * m_pagesSize))
					return;
				if (!CopyFromPage(info))
					return;
			}
		} else {
			for (i = 0; i < pages; i++) {
				if (m_stop)
					return;
				if (!IsReading())
					break;
				if (base + i * m_pagesSize != m_pagesOffset && !LoadPage(base + i * m_pagesSize))
					return;
				if (!CopyFromPage(info))
					return;
			}
		}
		if (m_stop || !IsReading())
			return;
		LockTracks();
		written = beIsobmfdecWriteSample(m_sample, m_sampleSize, &m_tracks[selected], info, this);
		UnlockTracks();
	}
	if (!m_stop && IsReading())
		FinishSample(selected, mode, written, info, pending);
}

SceUInt64 BeIsobmfdec::UpdateDuration()
{
	SceUInt32 timescale;
	SceUInt64 duration;

	if (SceBeisobmf_B0208E0C(m_movieHeader, "timescale") == 0 ||
	    SceBeisobmf_B0208E0C(m_movieHeader, "duration") == 0) {
		m_durationUs = (SceUInt64)-1;
		return (SceUInt64)-1;
	}
	timescale = *(SceUInt32 *)SceBeisobmf_B0208E0C(m_movieHeader, "timescale");
	if (SceBeisobmf_9722FE78(m_movieHeader, "duration") == BE_ISOBMF_FIELD_UINT64)
		duration = *(SceUInt64 *)SceBeisobmf_B0208E0C(m_movieHeader, "duration");
	else
		duration = *(SceUInt32 *)SceBeisobmf_B0208E0C(m_movieHeader, "duration");
	if (timescale == 0) {
		m_durationUs = (SceUInt64)-1;
		return (SceUInt64)-1;
	}
	m_durationUs = duration * 1000000 / timescale;
	return m_durationUs;
}

/* Reads a track's chunk offset table from its stco or co64 box; leaves offsets as is without one. */
static inline void beIsobmfdecReadChunkOffsets(IsoBox *box, BeIsobmfChunkOffsets *offsets)
{
	if (box == 0)
		return;
	switch (SceBeisobmf_18B99048(box)) {
	case BE_ISOBMF_BOX_CO64:
		offsets->is64 = true;
		/* fall through */
	case BE_ISOBMF_BOX_STCO:
		offsets->count = *(int *)SceBeisobmf_B0208E0C(box, "entry_count");
		offsets->entries = SceBeisobmf_B0208E0C(box, "Struct_chunk_offset");
		break;
	default:
		offsets->count = 0;
		offsets->is64 = false;
		offsets->entries = 0;
		break;
	}
}

/* How far, in bytes, a track of type may run ahead of the others in an interleaved file. */
static inline SceUInt32 beIsobmfdecInterleaveLimit(int type)
{
	if (beIsobmfIsVideoTrack(type))
		return BE_ISOBMFDEC_VIDEO_INTERLEAVE;
	return BE_ISOBMFDEC_AUDIO_INTERLEAVE;
}

void BeIsobmfdec::ParseMovie()
{
	BeIsobmfChunkOffsets *offsets;
	SceUInt64 chunkOffset;
	SceUInt64 nextOffset;
	SceUInt32 maxSampleSize;
	SceUInt32 size;
	SceUInt32 pagesSize;
	int count;
	int current;
	int next;
	bool scattered;
	int type;
	int i;

	if (m_movieHeader == 0) {
		LockTracks();
		if (m_decoder->Query("GetBox path /moov/mvhd") == 1)
			m_movieHeader = m_decoder->GetQueryResult();
		UnlockTracks();
		if (m_movieHeader == 0) {
			SendHeaderParsed(false, (SceUInt64)-1, 0);
			return;
		}
	}
	LockTracks();
	UpdateDuration();
	UnlockTracks();
	SendHeaderParsed(true, m_durationUs, this);

	LockTracks();
	if (m_decoder->Query("GetCount /moov trak") != 1) {
		UnlockTracks();
		return;
	}
	m_trackCount = *(int *)m_decoder->GetQueryResult();
	m_tracks = new BeIsobmfdecTrack[m_trackCount];
	for (i = 0; i < m_trackCount; i++) {
		m_tracks[i].chosen = false;
		m_tracks[i].index = i;
		m_tracks[i].track.Reset();
		m_tracks[i].track.Init(m_decoder, i);
	}
	UnlockTracks();
	ReportTracks();

	/* every track that plays starts at its first sample; the sample buffer fits the largest */
	LockTracks();
	maxSampleSize = 0;
	for (i = 0; i < m_trackCount; i++) {
		type = m_tracks[i].track.GetType();
		if (beIsobmfIsVideoTrack(type) || beIsobmfIsAudioTrack(type) || type == BE_ISOBMF_TRACK_TEXT) {
			m_tracks[i].track.SetSample(0);
			if (m_tracks[i].track.GetMaxSampleSize() > maxSampleSize)
				maxSampleSize = m_tracks[i].track.GetMaxSampleSize();
		}
	}
	UnlockTracks();
	if (m_sample != 0) {
		beFree(m_sample);
		m_sample = 0;
	}
	m_sampleSize = 0;
	size = maxSampleSize - (maxSampleSize & (BE_ISOBMFDEC_SAMPLE_ALIGN - 1)) + BE_ISOBMFDEC_SAMPLE_ALIGN;
	if (size < BE_ISOBMFDEC_MIN_SAMPLE_BUFFER)
		size = BE_ISOBMFDEC_MIN_SAMPLE_BUFFER;
	if (g_beMemAvailableFunc != 0 && g_beMemAvailableFunc() < size) {
		BeIsobmfdecNoMemoryEvent event;

		event.m_data.needed = size;
		event.m_data.available = g_beMemAvailableFunc();
		beComponentSendEvent(this, &event);
		m_flags = (m_flags & ~(BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_END)) | BE_ISOBMFDEC_END;
		return;
	}
	m_sample = (uint8_t *)beMemalign(BE_ISOBMFDEC_SAMPLE_ALIGN, size);
	if (m_sample != 0)
		m_sampleSize = size;

	if (m_pageCount >= BE_ISOBMFDEC_MIN_PAGE_COUNT) {
		/*
		 * Walk the chunks in file order; the page buffer pays off only when no track's chunks
		 * run ahead of the others' by more than the interleave limit.
		 */
		count = m_trackCount;
		offsets = new BeIsobmfChunkOffsets[count];
		{
			int chunk[m_trackCount];	/* the next chunk of each track */
			int run[m_trackCount];		/* the chunks of a track in a row */

			current = -1;
			chunkOffset = 0;
			scattered = false;
			LockTracks();
			for (i = 0; i < m_trackCount; i++) {
				beIsobmfdecReadChunkOffsets(m_tracks[i].track.GetChunkOffsetBox(), &offsets[i]);
				chunk[i] = 0;
				run[i] = 0;
				if (offsets[i].count == 0 ||
				    (offsets[i].count == 1 && m_tracks[i].track.GetSampleCount() > 1)) {
					scattered = true;
					break;
				}
				if (current == -1 || chunkOffset > beIsobmfGetChunkOffset(&offsets[i], 0)) {
					current = i;
					chunkOffset = beIsobmfGetChunkOffset(&offsets[i], 0);
				}
			}
			UnlockTracks();
			if (current != -1)
				chunk[current]++;
			while (!scattered) {
				next = -1;
				nextOffset = chunkOffset;
				for (i = 0; i < m_trackCount; i++) {
					if (chunk[i] < offsets[i].count &&
					    (next == -1 || nextOffset > beIsobmfGetChunkOffset(&offsets[i], chunk[i]))) {
						next = i;
						nextOffset = beIsobmfGetChunkOffset(&offsets[i], chunk[i]);
					}
				}
				if (current == next) {
					run[current]++;
					if (run[current] > 6 && run[current] > offsets[current].count / 4)
						break;
					if (nextOffset - beIsobmfGetChunkOffset(&offsets[current], chunk[current] - run[current]) >
					    9 * beIsobmfdecInterleaveLimit(m_tracks[current].track.GetType()) / 10)
						break;
				} else {
					if (next != -1)
						run[current] = 0;
					if (nextOffset - chunkOffset >
					    9 * beIsobmfdecInterleaveLimit(m_tracks[current].track.GetType()) / 10)
						break;
				}
				if (next != -1) {
					current = next;
					chunkOffset = nextOffset;
					chunk[next]++;
				}
				for (i = 0; i < m_trackCount; i++) {
					if (chunk[i] < offsets[i].count)
						break;
				}
				if (i >= m_trackCount) {
					/* every chunk is in reach: read the file a page buffer at a time */
					pagesSize = m_pageCount;
					if (pagesSize > BE_ISOBMFDEC_MAX_PAGE_COUNT)
						pagesSize = BE_ISOBMFDEC_MAX_PAGE_COUNT;
					pagesSize <<= 10;
					m_pages = (uint8_t *)beMemalign(BE_ISOBMFDEC_SAMPLE_ALIGN, pagesSize);
					if (m_pages != 0) {
						m_pagesSize = pagesSize;
						m_pagesLength = 0;
						m_pagesOffset = (SceUInt64)-1;
					}
					break;
				}
			}
		}
		delete[] offsets;
	}
	m_flags = (m_flags & ~(BE_ISOBMFDEC_PARSING | BE_ISOBMFDEC_PARSED)) | BE_ISOBMFDEC_PARSED;
}

/* Has the input's source go back to the start of the file; false without a source. */
inline bool BeIsobmfdec::RewindInput()
{
	BeStreamSeekMessage seek;

	seek.m_request.origin = BE_STREAM_SEEK_SET;
	seek.m_request.offset = 0;
	if (m_inPort != 0 && m_inPort->m_peer != 0 && m_inPort->m_peer->m_component != 0) {
		beComponentDeliver(m_inPort->m_peer->m_component, &seek);
		m_position = 0;
		return true;
	}
	return false;
}

inline void BeIsobmfdec::SendEndOfStream()
{
	BeEndOfStreamMessage message;
	int index;

	m_bitrate = 0;
	message.m_position = m_fileSize;
	for (index = 0; index < m_outputs.Count(); index++) {
		if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port != 0)
			BePortBase::SendThrough(m_outputs.Get(index)->port, message.AddRef());
	}
}

inline void BeIsobmfdec::SendNoMemory(SceSize needed)
{
	BeIsobmfdecNoMemoryEvent event;

	event.m_data.needed = needed;
	event.m_data.available = g_beMemAvailableFunc();
	beComponentSendEvent(this, &event);
	m_flags = (m_flags & ~(BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_END)) | BE_ISOBMFDEC_END;
}

/* Moves every track to the sample at the seek time, the video ones to their sync samples. */
inline void BeIsobmfdec::SeekTracks(BeIsobmfdecPending *pending)
{
	SceUInt64 timeUs;
	SceUInt64 foundUs;
	int selected;
	int sample;
	int mode;
	int type;
	int i;

	timeUs = m_seekTimeUs;
	if (m_seekSpeed != 0)
		m_speed = m_seekSpeed;
	mode = beIsobmfdecStepMode(m_speed);
	LockTracks();
	selected = -1;
	for (i = 0; i < m_trackCount; i++) {
		if (mode != BE_ISOBMFDEC_STEP_ALL && !beIsobmfIsVideoTrack(m_tracks[i].track.GetType()))
			continue;
		sample = m_tracks[i].track.FindSample(m_seekTimeUs, &foundUs, true);
		if (sample < 0) {
			m_tracks[i].track.SetSample(m_tracks[i].track.GetSampleCount() - 1);
			continue;
		}
		if (foundUs < timeUs && beIsobmfIsVideoTrack(m_tracks[i].track.GetType())) {
			timeUs = foundUs;
			selected = i;
		}
		if (selected == -1) {
			timeUs = foundUs;
			selected = i;
		}
		m_tracks[i].track.SetSample(sample);
	}
	if (selected != -1 && (SceInt64)timeUs < (SceInt64)m_seekTimeUs && mode == BE_ISOBMFDEC_STEP_ALL) {
		/* the video starts before the seek time: the audio starts with it */
		for (i = 0; i < m_trackCount; i++) {
			if (i == selected)
				continue;
			type = m_tracks[i].track.GetType();
			if (beIsobmfIsAudioTrack(type)) {
				sample = m_tracks[i].track.FindSample(timeUs, &foundUs, false);
				m_tracks[i].track.SetSample(sample);
				if (foundUs < timeUs)
					timeUs = foundUs;
			}
		}
	}
	UnlockTracks();
	if (pending != 0) {
		for (i = 0; i < m_trackCount; i++)
			pending[i].pending = false;
	}
}

void BeIsobmfdec::Run()
{
	uint8_t *probe;
	BeIsobmfSampleInfo *infos;
	BeIsobmfdecPending *pending;
	SceInt64 position;
	SceInt64 readOffset;
	SceInt64 base;
	SceUInt64 nextOffset;
	SceSize movieSize;
	int consumed;
	int length;
	int lead;
	int left;
	int index;
	int mode;
	int i;
	bool skipped;
	bool movieChecked;

	if (m_decoder == 0)
		return;
	probe = (uint8_t *)beMalloc(BE_ISOBMFDEC_PROBE_SIZE);
	position = m_position;
	consumed = 0;
	length = 0;
	infos = 0;
	pending = 0;
	skipped = false;
	movieChecked = false;
	while (m_flags & BE_ISOBMFDEC_RUNNING) {
		m_mutex->Lock();
		if ((m_flags & BE_ISOBMFDEC_PLAYING) && (m_flags & BE_ISOBMFDEC_PLAY_REQUEST)) {
			if (position < 0 && RewindInput())
				position = 0;
			if (m_flags & BE_ISOBMFDEC_PARSING) {
				if (consumed == length) {
					/* feed the parser the next probe of the file */
					lead = 0;
					readOffset = position;
					if (skipped) {
						lead = position % BE_ISOBMFDEC_PROBE_SIZE;
						readOffset -= lead;
					}
					length = ReadAt(probe, readOffset, BE_ISOBMFDEC_PROBE_SIZE);
					skipped = false;
					if (length <= 0) {
						consumed = 0;
						length = 0;
					} else if (lead > length) {
						consumed = lead;
						length = lead;
					} else {
						consumed = lead;
						position = m_position;
					}
				} else {
					if (consumed < length) {
						base = position - length;
						for (;;) {
							left = m_decoder->Feed(probe + consumed, length - consumed,
								(int)(base + consumed), base + consumed);
							if (m_movie == 0 && m_decoder->Query("GetBox path /moov") == 1)
								m_movie = m_decoder->GetQueryResult();
							if (m_movie != 0 && !movieChecked &&
							    SceBeisobmf_B0208E0C(m_movie, "size") != 0) {
								movieSize = *(SceSize *)SceBeisobmf_B0208E0C(m_movie, "size");
								movieChecked = true;
								if (g_beMemAvailableFunc != 0 && movieSize != 0 &&
								    g_beMemAvailableFunc() < movieSize) {
									SendNoMemory(movieSize);
									break;
								}
							}
							if (m_movieHeader == 0 &&
							    m_decoder->Query("GetBox path /moov/mvhd") == 1)
								m_movieHeader = m_decoder->GetQueryResult();
							if (m_decoder->GetNextOffset() != 0) {
								/* the parser skips over a box */
								nextOffset = m_decoder->GetNextOffset();
								if ((SceUInt64)position >= nextOffset) {
									consumed = nextOffset - base;
								} else {
									length = consumed;
									position = nextOffset;
									skipped = true;
									if (nextOffset > m_fileSize) {
										if (m_movie != 0 && m_movieHeader != 0) {
											m_position = m_fileSize;
											skipped = false;
										} else {
											BeIsobmfdecNoMovieEvent event;

											event.m_data.fileSize = m_fileSize;
											beComponentSendEvent(this, &event);
											m_flags = (m_flags & ~(BE_ISOBMFDEC_COMMAND |
												BE_ISOBMFDEC_END)) | BE_ISOBMFDEC_END;
											skipped = true;
										}
									}
									break;
								}
							} else {
								consumed = length - left;
							}
							if (consumed >= length)
								break;
						}
					}
					if (m_movie == 0 && m_decoder->Query("GetBox path /moov") == 1)
						m_movie = m_decoder->GetQueryResult();
					if (m_movieHeader == 0 && m_decoder->Query("GetBox path /moov/mvhd") == 1)
						m_movieHeader = m_decoder->GetQueryResult();
				}
				if (m_movie != 0 && (SceBeisobmf_72F99D98(m_movie) == BE_ISOBMF_BOX_COMPLETE ||
				    (SceBeisobmf_72F99D98(m_movie) == BE_ISOBMF_BOX_PARTIAL && consumed == length &&
				     m_position == m_fileSize))) {
					if (g_beMemAvailableFunc != 0 && g_beMemAvailableFunc() < g_beStreamBufferSize) {
						SendNoMemory(g_beStreamBufferSize);
					} else {
						ParseMovie();
						length = consumed;
						m_flags = (m_flags & ~BE_ISOBMFDEC_PLAY_REQUEST) | BE_ISOBMFDEC_STARTED;
					}
				}
			}
			if (m_flags & BE_ISOBMFDEC_PARSED)
				m_flags &= ~(BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_PLAYING);
		}
		if ((m_flags & BE_ISOBMFDEC_COMMAND) == BE_ISOBMFDEC_COMMAND) {
			if (m_flags & BE_ISOBMFDEC_PLAY_REQUEST)
				m_flags = (m_flags & ~(BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_PLAYING)) | BE_ISOBMFDEC_PLAYING;
			if (m_flags & BE_ISOBMFDEC_SEEK_REQUEST) {
				for (index = 0; index < m_outputs.Count(); index++) {
					if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port != 0)
						m_outputs.Get(index)->port->DropPayload();
				}
				if ((SceInt64)m_seekTimeUs >= 0)
					SeekTracks(pending);
				m_flags &= ~BE_ISOBMFDEC_SEEK_REQUEST;
				m_seekTimeUs = (SceUInt64)-1;
				m_seekSpeed = 0;
			}
			if (m_flags & BE_ISOBMFDEC_FLUSH_REQUEST)
				m_mutex->Wait(BE_ISOBMFDEC_COND_FLUSHED, 0);
			if (m_flags & BE_ISOBMFDEC_PAUSE_REQUEST) {
				m_flags &= ~(BE_ISOBMFDEC_PAUSE_REQUEST | BE_ISOBMFDEC_PLAYING | BE_ISOBMFDEC_STARTED);
				m_mutex->Signal(BE_ISOBMFDEC_COND_PAUSED);
			}
			if (m_flags & BE_ISOBMFDEC_PARSED)
				m_flags &= ~(BE_ISOBMFDEC_COMMAND | BE_ISOBMFDEC_PLAYING);
		}
		m_mutex->Unlock();
		beOsSleepMs(1);

		if ((m_flags & BE_ISOBMFDEC_STARTED) && m_decoder != 0) {
			if (position < 0 && RewindInput())
				position = 0;
			if ((m_flags & BE_ISOBMFDEC_PARSED) &&
			    (m_flags & BE_ISOBMFDEC_COMMAND) != BE_ISOBMFDEC_COMMAND && m_sample != 0) {
				if (infos == 0) {
					infos = (BeIsobmfSampleInfo *)beMalloc(sizeof(BeIsobmfSampleInfo) * m_trackCount);
					pending = (BeIsobmfdecPending *)beMalloc(sizeof(BeIsobmfdecPending) * m_trackCount);
					for (i = 0; i < m_trackCount; i++)
						pending[i].pending = false;
				}
				LockTracks();
				mode = beIsobmfdecStepMode(m_speed);
				for (i = 0; i < m_trackCount; i++)
					m_tracks[i].track.GetSampleInfo(&infos[i], mode != BE_ISOBMFDEC_STEP_ALL);
				UnlockTracks();
				if (infos != 0 && pending != 0) {
					if (m_pages != 0)
						PassSampleFromPages(infos, pending);
					else
						PassSample(infos, pending);
				}
			}
		}
		if ((m_flags & BE_ISOBMFDEC_END) && !(m_flags & BE_ISOBMFDEC_END_SENT)) {
			SendEndOfStream();
			m_flags |= BE_ISOBMFDEC_END_SENT;
			if (m_autoRewind == true && (m_flags & BE_ISOBMFDEC_STARTED)) {
				RewindInput();
				m_flags &= ~(BE_ISOBMFDEC_END | BE_ISOBMFDEC_END_SENT);
			}
		}
	}
	if (m_flags & BE_ISOBMFDEC_END)
		SendEndOfStream();
	if (infos != 0)
		beFree(infos);
	if (pending != 0)
		beFree(pending);
	if (probe != 0)
		beFree(probe);
}

static int beIsobmfdecThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BeIsobmfdec **)argBlock)->Run();
	return sceKernelExitThread(0);
}

BeIsobmfdecInPort::~BeIsobmfdecInPort()
{
	Close();
}

BeIsobmfdecOutPort::~BeIsobmfdecOutPort()
{
	Close();
}
