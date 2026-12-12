/*
 * The MPEG-2 transport stream demultiplexer component: see be_tsdec.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_tsdec.h"
#include "be_au_desc.h"
#include "be_avstream_desc.h"
#include "be_codec_property.h"
#include "be_component_info.h"
#include "be_mport_property.h"
#include "be_payload.h"
#include "be_sequence_mark.h"
#include "be_stream_kind.h"
#include "be_ts_engine.h"

BePropertySet *g_beTsdecCapabilities;
BePropertySet *g_beTsdecInportCapabilities;
BePropertySet *g_beTsdecOutportCapabilities;

static BeAvComponent *beTsdecCreate(int kind, BePropertySet *properties);
static int beTsdecThreadEntry(SceSize argSize, void *argBlock);
static int beTsdecLog(const char *message);

/* A PES time stamp as one value. */
static inline SceUInt64 beTsdecTime(const BeMp2sysTime *time)
{
	return ((SceUInt64)(SceUInt32)time->high << 32) | time->low;
}

BeTsdec::BeTsdec()
{
	m_inPort = 0;
	m_demuxer = 0;
	m_thread = 0;
	m_mutex = 0;
	m_flags = 0;
	m_readPackets = 0;
	m_packetSize = 0;
	m_pmtParsed = false;
	m_bitrate = 0;
	m_readSize = 0;
	m_reserved = false;
	m_streamKbps[0] = 0;
	m_streamKbps[1] = 0;
	m_speed = BE_TSDEC_DEFAULT_SPEED;
	m_videoBytes = 0;
	m_audioBytes = 0;
	m_kind = BE_KIND_TSDEC;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeTsdec::Close()
{
	if (m_thread != 0) {
		m_flags = 0;
		m_mutex->Lock();
		m_mutex->Signal(BE_TSDEC_COND_STARTED);
		m_mutex->Signal(BE_TSDEC_COND_END);
		m_mutex->Signal(BE_TSDEC_COND_FLUSHED);
		m_mutex->Signal(BE_TSDEC_COND_PAUSED);
		m_mutex->Unlock();
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	if (m_demuxer != 0)
		delete m_demuxer;
	m_demuxer = 0;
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
	m_speed = BE_TSDEC_DEFAULT_SPEED;
	m_pmtParsed = false;
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	m_packetSize = 0;
	return true;
}

BeTsdec::~BeTsdec()
{
	Close();
}

bool BeTsdec::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *priorityProperty;
	BeProperty *stackSizeProperty;
	int priority;
	SceSize stackSize;

	if (g_beTsdecCapabilities == 0 || !g_beTsdecCapabilities->AcceptsAll(properties))
		return false;
	if (owner == 0 || m_properties != 0 || m_demuxer != 0)
		return false;
	m_inPort = 0;
	m_properties = new BePropertySet;
	if (m_properties == 0)
		return false;
	if (!m_properties->Init() || !properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create(BE_TSDEC_COND_COUNT) < 0 ||
	    !m_outputs.Init(BE_TSDEC_OUTPORT_GROWTH, DeleteOutput)) {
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
	priority = BE_TSDEC_THREAD_PRIORITY;
	stackSize = BE_TSDEC_THREAD_STACK_SIZE;
	if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
		priority = priorityProperty->GetValue(0)->value.int32Value;
	if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
		stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
	m_flags = BE_TSDEC_RUNNING;
	m_speed = BE_TSDEC_DEFAULT_SPEED;
	m_pmtParsed = false;
	m_thread = beOsThreadCreate("SceBeTsDmuxThread", beTsdecThreadEntry, this, stackSize);
	if (m_thread < 0) {
		m_outputs.Term(true);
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
	return true;
}

bool BeTsdec::OnPayloadArrived(int count, BePortBase *port)
{
	return port == m_inPort || port == 0;
}

bool BeTsdec::OnPayloadTaken(int count, BePortBase *port)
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

bool BeTsdec::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BeTsdecOutPort::BeTsdecOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeTsdecInPort::BeTsdecInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BePortBase *BeTsdec::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *pid;
	BeProperty *streamKind;
	BeMportNoProperty *number;
	BeTsdecInPort *inPort;
	BeTsdecOutPort *outPort;
	BeTsdecOutput *output;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
		if (m_inPort != 0)
			return 0;
		inPort = new BeTsdecInPort;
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
	outPort = new BeTsdecOutPort;
	if (outPort == 0)
		return 0;
	if (!outPort->Open(this, properties)) {
		delete outPort;
		return 0;
	}
	number = 0;
	pid = properties->Find("tsdec-outport-pid");
	streamKind = properties->Find("tsdec-outport-streamkind");
	output = (BeTsdecOutput *)beMalloc(sizeof(*output));
	if (pid != 0 && pid->GetValue(0) != 0 && streamKind != 0 && streamKind->GetValue(0) != 0 &&
	    output != 0) {
		number = new BeMportNoProperty;
		if (number != 0 && number->Set(m_outputs.Count()) && outPort->AddProperty(number)) {
			output->streamKind = streamKind->GetValue(0)->value.int32Value;
			output->pid = pid->GetValue(0)->value.uint16Value;
			output->port = outPort;
			output->unitStart = false;
			output->sequencePending = false;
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

BePortBase *BeTsdec::GetPort(BePropertySet *properties)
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

bool BeTsdec::CanCreateOutputs()
{
	return true;
}

bool BeTsdec::CreateOutputs(BeTsdecPmtEvent *event)
{
	BeTsdecStream *stream;
	BePropertySet *properties;
	BeProperty *property;
	BePortBase *port;
	int index;
	int avStreamType;
	uint16_t pid;

	for (index = 0; index < event->m_data.streams.Count(); index++) {
		stream = event->m_data.streams.Get(index);
		if (stream == 0 || !stream->enabled)
			continue;
		properties = new BePropertySet;
		BePortEvent portEvent;

		if (properties == 0)
			continue;
		do {
			if (!properties->Init())
				break;
			pid = stream->pid;
			avStreamType = stream->avStreamType;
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
			property = new BeTsdecOutportPidProperty;
			if (property == 0 || !static_cast<BeTsdecOutportPidProperty *>(property)->Set(pid) ||
			    !properties->Add(property)) {
				if (property != 0)
					delete property;
				break;
			}
			property = new BeTsdecOutportStreamKindProperty;
			if (property == 0 ||
			    !static_cast<BeTsdecOutportStreamKindProperty *>(property)->Set(avStreamType) ||
			    !properties->Add(property)) {
				if (property != 0)
					delete property;
				break;
			}
			port = CreatePort(properties);
			if (port == 0)
				break;
			portEvent.m_data.port = port;
			portEvent.m_data.descKind = BE_DESC_KIND_AU;
			beComponentSendEvent(this, &portEvent);
			BeCommandMessage play(BE_COMMAND_PLAY);
			if (m_demuxer != 0)
				m_demuxer->SetPesListener(stream->pid, this);
			BePortBase::SendThrough(port, &play);
		} while (0);
		delete properties;
	}
	return true;
}

bool BeTsdec::AddStreams(BeTsdecPmtEvent *event, BeMp2sysPidInfo *program, bool video)
{
	BeMp2sysPidInfo *es;
	BeTsdecStream *stream;

	for (es = m_demuxer->FindFirstEs(program,
		video ? BE_MP2SYS_AV_STREAM_VIDEO_ANY : BE_MP2SYS_AV_STREAM_AUDIO_ANY);
	     es != 0;
	     es = m_demuxer->FindNextEs(program, es,
		video ? BE_MP2SYS_AV_STREAM_VIDEO_ANY : BE_MP2SYS_AV_STREAM_AUDIO_ANY)) {
		stream = (BeTsdecStream *)beMalloc(sizeof(*stream));
		if (stream == 0)
			return false;
		stream->enabled = false;
		stream->pid = es->pid;
		stream->avStreamType = m_demuxer->GetAvStreamType(es->pid);
		stream->descriptors = es->descriptors;
		stream->descriptorLength = es->descriptorLength;
		if (!event->m_data.streams.Add(stream)) {
			beFree(stream);
			return false;
		}
	}
	return true;
}

inline bool BeTsdec::HasOutput(BeTsdecStream *stream)
{
	BeTsdecOutput *output;
	int index;

	for (index = 0; index < m_outputs.Count(); index++) {
		output = m_outputs.Get(index);
		if (output->pid == stream->pid && output->streamKind == stream->avStreamType)
			return true;
	}
	return false;
}

inline void BeTsdec::ReportProgram(BeMp2sysPidInfo *program, int programNumber, int pid)
{
	BeTsdecPmtEvent event;
	BeTsdecStream *stream;
	int index;

	event.m_data.pid = pid;
	event.m_data.programNumber = programNumber;
	if (AddStreams(&event, program, true) && AddStreams(&event, program, false)) {
		beComponentSendEvent(this, &event);
		for (index = 0; index < event.m_data.streams.Count(); index++) {
			stream = event.m_data.streams.Get(index);
			if (!stream->enabled || HasOutput(stream))
				continue;
			/* the listener chose a stream no output carries: the outputs start over */
			m_outputs.Empty();
			CreateOutputs(&event);
			break;
		}
	}
}

void BeTsdec::OnDemuxerEvent(int event, BeMp2sysPidInfo *pidInfo)
{
	BeMp2sysPidInfo *program;
	BeTsdecProgram *entry;

	switch (event) {
	case BE_MP2SYS_EVENT_PAT_PARSED:
		if (m_owner != 0) {
			bool found = false;
			bool complete = true;
			BeTsdecPatEvent patEvent;

			program = m_demuxer->GetNextProgram(pidInfo, 0, &found);
			while (program != 0 && found) {
				entry = (BeTsdecProgram *)beMalloc(sizeof(*entry));
				if (entry == 0) {
					complete = false;
					break;
				}
				entry->pid = program->pid;
				entry->programNumber = program->programNumber;
				if (!patEvent.m_data.programs.Add(entry)) {
					complete = false;
					break;
				}
				program = m_demuxer->GetNextProgram(pidInfo, program, &found);
			}
			/* the listener hears of the PAT only when every program went in */
			if (complete)
				beComponentSendEvent(this, &patEvent);
		}
		break;
	case BE_MP2SYS_EVENT_PMT_PARSED:
		m_pmtParsed = true;
		if (m_owner == 0)
			break;
		program = m_demuxer->FindProgram(pidInfo->programNumber);
		if (program != 0)
			ReportProgram(program, pidInfo->programNumber, pidInfo->pid);
		break;
	case BE_MP2SYS_EVENT_PID_ADDED:
	case BE_MP2SYS_EVENT_PAT_SECTION:
	case BE_MP2SYS_EVENT_PMT_SECTION:
	case BE_MP2SYS_EVENT_SECTION_PARSED:
	case BE_MP2SYS_EVENT_PCR:
	default:
		break;
	}
}

void BeTsdec::ResolveStreamType(uint8_t streamType, int *avStreamType)
{
	if (m_owner != 0) {
		BeTsdecStreamTypeEvent event;

		event.m_data.streamType = streamType;
		event.m_data.avStreamType = *avStreamType;
		beComponentSendEvent(this, &event);
		*avStreamType = event.m_data.avStreamType;
	}
}

void BeTsdec::ResolveStreamTypeWithDesc(uint8_t streamType, int *avStreamType,
	BeMp2sysPidInfo *pidInfo, const uint8_t *descriptors, int descriptorLength, int version)
{
	if (m_owner != 0) {
		BeTsdecStreamTypeExEvent event;

		event.m_data.streamType = streamType;
		event.m_data.avStreamType = *avStreamType;
		event.m_data.pid = pidInfo->pid;
		event.m_data.descriptors = descriptors;
		event.m_data.descriptorLength = descriptorLength;
		beComponentSendEvent(this, &event);
		*avStreamType = event.m_data.avStreamType;
	}
}

void BeTsdec::OnPesHeader(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo)
{
	BeTsdecOutput *output;
	int index;

	if (pidInfo->valid != 1)
		return;
	for (index = 0; index < m_outputs.Count(); index++) {
		if (m_outputs.Get(index) == 0 || m_outputs.Get(index)->pid != pidInfo->pid)
			continue;
		output = m_outputs.Get(index);
		/* at another speed than the normal one the audio goes without times */
		if (output != 0 && (m_speed == BE_TSDEC_DEFAULT_SPEED || !beStreamKindIsDemux(output->streamKind)))
			output->unitStart = true;
		return;
	}
}

inline BeTsEngine *BeTsdec::GetEngine()
{
	BeProperty *option;
	BeTsdecOption *value;

	option = m_properties->Find("tsdecopt");
	if (option != 0) {
		value = (BeTsdecOption *)option->GetValue(0)->value.binary.data;
		if (value != 0)
			return (BeTsEngine *)value->userData;
	}
	return 0;
}

void BeTsdec::OnPesPayload(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo, const void *data,
	int size)
{
	BeTsEngine *engine;
	BeSequenceMarkList *marks;
	BeSequenceMark *mark;
	BeTsdecOutput *output;
	BeComponentDescRegistry *registry;
	BeComponentLink *links;
	BeComponentLink *sequence;
	BeAuDesc *au;
	BePayload *payload;
	SceInt64 length;
	int freeCount;
	int peerFreeCount;
	int pending;
	int index;
	bool newMark;

	if (pidInfo->valid != 1 || size <= 0)
		return;
	engine = GetEngine();
	newMark = false;
	if (engine != 0) {
		marks = &engine->m_marks;
		if (marks != 0 && marks->FindByState(BE_SEQUENCE_MARK_DEMUXING) == 0) {
			mark = marks->FindByState(BE_SEQUENCE_MARK_ARRIVED);
			if (mark != 0) {
				newMark = true;
				mark->state = BE_SEQUENCE_MARK_DEMUXING;
			}
		}
	}
	/* a stream of nothing but audio carries no sequence marks */
	if (m_outputs.Count() == 1 && m_outputs.Get(0) != 0 &&
	    beStreamKindIsDemux(m_outputs.Get(0)->streamKind))
		newMark = false;
	output = 0;
	pending = 0;
	for (index = 0; (SceUInt32)index < (SceUInt32)m_outputs.Count(); index++) {
		if (m_outputs.Get(index) == 0)
			continue;
		if (newMark)
			m_outputs.Get(index)->sequencePending = true;
		if (m_outputs.Get(index)->sequencePending)
			pending++;
		if (m_outputs.Get(index)->pid == pidInfo->pid)
			output = m_outputs.Get(index);
	}
	if (output == 0)
		return;
	if (m_speed != BE_TSDEC_DEFAULT_SPEED && beStreamKindIsDemux(output->streamKind))
		return;
	registry = g_beComponentDescRegistry;
	marks = &engine->m_marks;
	length = size;
	while (m_flags & BE_TSDEC_STARTED) {
		if ((m_flags & BE_TSDEC_FLUSH_REQUEST) || registry == 0 || output->port == 0)
			return;
		freeCount = 0;
		peerFreeCount = 0;
		if (output->port->GetFreeCount(&freeCount) && output->port->m_peer != 0 &&
		    output->port->m_peer->GetFreeCount(&peerFreeCount) && freeCount > 0 &&
		    peerFreeCount > 0 && (payload = new BePayload) != 0) {
			links = 0;
			if (output->unitStart) {
				links = registry->Create(BE_DESC_KIND_AU);
				if (links != 0) {
					au = static_cast<BeAuDesc *>(links->m_desc);
					if (au != 0) {
						au->m_data.times.invalidTime = -1;
						au->m_data.times.valid = 1;
						au->m_data.times.timescale = 90000;
						au->m_data.times.ptsBits = 33;
						au->m_data.times.dts = beTsdecTime(&pesInfo->dts);
						au->m_data.times.pts = beTsdecTime(&pesInfo->pts);
						au->m_data.position = pidInfo->timeStamp;
						au->m_data.streamKind = output->streamKind;
						au->m_data.streamId = output->pid;
						output->unitStart = false;
					}
				}
			}
			if (engine != 0 && marks != 0) {
				mark = marks->FindByState(BE_SEQUENCE_MARK_DEMUXING);
				if (mark != 0 && output->sequencePending) {
					output->sequencePending = false;
					pending--;
					sequence = registry->Create(BE_DESC_KIND_AU_SEQUENCE);
					if (sequence != 0) {
						if (links != 0)
							links->Append(sequence);
						else
							links = sequence;
					}
					/* every output passed the mark on */
					if (pending == 0)
						marks->Remove(mark);
				}
			}
			if (!(m_flags & BE_TSDEC_FLUSH_REQUEST) && !output->unitStart &&
			    payload->Set(data, size, 0, BE_AVDATAID_ESSTREAM, links, 0)) {
				if (beStreamKindIsSource(output->streamKind))
					m_videoBytes += length;
				else if (beStreamKindIsDemux(output->streamKind))
					m_audioBytes += length;
				if (output->port->Push(payload, 0)) {
					payload = 0;
					if (output->port->Flush())
						return;
				}
			}
			if (links != 0) {
				/* the times go out with the next payload */
				if (links->FindByKind(BE_DESC_KIND_AU) != 0)
					output->unitStart = true;
				registry->Release(links);
			}
			if (payload != 0)
				delete payload;
		}
		beOsSleepMs(1);
	}
}

static inline void beTsdecInportCapabilitiesDestroy(void)
{
	if (g_beTsdecInportCapabilities != 0) {
		delete g_beTsdecInportCapabilities;
		g_beTsdecInportCapabilities = 0;
	}
}

static inline void beTsdecOutportCapabilitiesDestroy(void)
{
	if (g_beTsdecOutportCapabilities != 0) {
		delete g_beTsdecOutportCapabilities;
		g_beTsdecOutportCapabilities = 0;
	}
}

/* The input port's capabilities, made on first use: any port number and kind, the stream. */
static inline BePropertySet *beTsdecInportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beTsdecInportCapabilities == 0) {
		g_beTsdecInportCapabilities = new BePropertySet;
		if (g_beTsdecInportCapabilities == 0)
			return 0;
		if (!g_beTsdecInportCapabilities->Init()) {
			beTsdecInportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beTsdecInportCapabilities;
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
			return g_beTsdecInportCapabilities;
		} while (0);
		beTsdecInportCapabilitiesDestroy();
		return 0;
	}
	return g_beTsdecInportCapabilities;
}

/* The output ports' capabilities: any port number and kind, the elementary stream, PID and kind. */
static inline BePropertySet *beTsdecOutportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeProperty *portProperty;
	BeProperty *property;

	if (g_beTsdecOutportCapabilities == 0) {
		g_beTsdecOutportCapabilities = new BePropertySet;
		if (g_beTsdecOutportCapabilities == 0)
			return 0;
		if (!g_beTsdecOutportCapabilities->Init()) {
			beTsdecOutportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beTsdecOutportCapabilities;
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
			property = new BeTsdecOutportPidProperty;
			if (property == 0 ||
			    !static_cast<BeTsdecOutportPidProperty *>(property)->SetSupported() ||
			    !g_beTsdecOutportCapabilities->Add(property))
				break;
			property = new BeTsdecOutportStreamKindProperty;
			if (property == 0 ||
			    !static_cast<BeTsdecOutportStreamKindProperty *>(property)->SetSupported() ||
			    !g_beTsdecOutportCapabilities->Add(property))
				break;
			return g_beTsdecOutportCapabilities;
		} while (0);
		beTsdecOutportCapabilitiesDestroy();
		return 0;
	}
	return g_beTsdecOutportCapabilities;
}

BeComponentCreator beTsdecComponentRegister(void)
{
	BePropertyValue priorities[2];
	BePropertyValue stackSizes[2];
	BeProperty *property;

	if (beTsdecInportCapabilitiesGet() == 0)
		return 0;
	if (beTsdecOutportCapabilitiesGet() == 0) {
		beTsdecInportCapabilitiesDestroy();
		return 0;
	}
	if (g_beTsdecCapabilities != 0)
		return 0;
	g_beTsdecCapabilities = new BePropertySet;
	if (g_beTsdecCapabilities != 0 && g_beTsdecCapabilities->Init()) {
		/* the decoder id, the options, the read size, thread priority and stack size ranges */
		do {
			property = new BeTsSdecProperty;
			if (property == 0 || !g_beTsdecCapabilities->Add(property))
				break;
			property = new BeTsdecOptProperty;
			if (property == 0 || !static_cast<BeTsdecOptProperty *>(property)->SetSupported() ||
			    !g_beTsdecCapabilities->Add(property))
				break;
			property = new BeTsdecRbufPacketSizeProperty;
			if (property == 0 ||
			    !static_cast<BeTsdecRbufPacketSizeProperty *>(property)->SetSupported() ||
			    !g_beTsdecCapabilities->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (property == 0)
				break;
			priorities[0].type = BE_PROPERTY_TYPE_INT32;
			priorities[0].value.int32Value = 191;
			priorities[1].type = BE_PROPERTY_TYPE_INT32;
			priorities[1].value.int32Value = 1;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_RANGE_REVERSED, priorities, 2) ||
			    !g_beTsdecCapabilities->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (property == 0)
				break;
			stackSizes[0].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[0].value.uint32Value = 0x2000;
			stackSizes[1].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[1].value.uint32Value = 0x40000;
			if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_RANGE, stackSizes, 2) ||
			    !g_beTsdecCapabilities->Add(property))
				break;
			BeTsDemuxer::SetAllocator(beMalloc, beMemalign, beFree);
			BeTsDemuxer::SetLogLevel(0);
			BeTsDemuxer::SetLogFunc(beTsdecLog);
			if (beComponentRegister(BE_KIND_TSDEC, beTsdecCreate, g_beTsdecCapabilities) == true)
				return beTsdecCreate;
			return 0;
		} while (0);
		if (property != 0)
			delete property;
	}
	if (g_beTsdecCapabilities != 0)
		delete g_beTsdecCapabilities;
	g_beTsdecCapabilities = 0;
	beTsdecInportCapabilitiesDestroy();
	beTsdecOutportCapabilitiesDestroy();
	return 0;
}

void beTsdecComponentUnregister(void)
{
	beComponentUnregister(BE_KIND_TSDEC);
	if (g_beTsdecCapabilities != 0) {
		delete g_beTsdecCapabilities;
		g_beTsdecCapabilities = 0;
	}
	if (g_beTsdecInportCapabilities != 0) {
		delete g_beTsdecInportCapabilities;
		g_beTsdecInportCapabilities = 0;
	}
	if (g_beTsdecOutportCapabilities != 0) {
		delete g_beTsdecOutportCapabilities;
		g_beTsdecOutportCapabilities = 0;
	}
}

bool BeTsdec::GetInfo(BeComponentInfo *info)
{
	if (info == 0)
		return false;
	if (info->m_kind != m_kind)
		return false;
	static_cast<BeTsdecInfo *>(info)->m_streamKbps[0] = m_streamKbps[0];
	static_cast<BeTsdecInfo *>(info)->m_streamKbps[1] = m_streamKbps[1];
	static_cast<BeTsdecInfo *>(info)->m_bitrate = m_bitrate;
	static_cast<BeTsdecInfo *>(info)->m_readSize = m_readSize;
	return true;
}

int BeTsdec::GetAudioStreams(int programNumber, BeTsdecStream *streams, int max)
{
	BeMp2sysPidInfo *program;
	BeMp2sysPidInfo *es;
	BeTsdecStream *stream;
	int count = 0;

	if (m_demuxer == 0 || programNumber == 0 || streams == 0 || max <= 0)
		return 0;
	program = m_demuxer->FindProgram(programNumber);
	if (program == 0)
		return 0;
	es = m_demuxer->FindFirstEs(program, BE_MP2SYS_AV_STREAM_AUDIO_ANY);
	if (es == 0)
		return 0;
	streams->pid = es->pid;
	streams->avStreamType = m_demuxer->GetAvStreamType(es->pid);
	streams->descriptors = es->descriptors;
	streams->descriptorLength = es->descriptorLength;
	count = 1;
	es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_AUDIO_ANY);
	/* the list takes one entry more than max */
	for (stream = streams + 1; count <= max;
	     es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_AUDIO_ANY)) {
		if (es == 0)
			break;
		stream->pid = es->pid;
		stream->avStreamType = m_demuxer->GetAvStreamType(es->pid);
		count++;
		stream->descriptors = es->descriptors;
		stream->descriptorLength = es->descriptorLength;
		stream++;
	}
	return count;
}

int BeTsdec::GetVideoStreams(int programNumber, BeTsdecStream *streams, int max)
{
	BeMp2sysPidInfo *program;
	BeMp2sysPidInfo *es;
	BeTsdecStream *stream;
	int count = 0;

	if (m_demuxer == 0 || programNumber == 0 || streams == 0 || max <= 0)
		return 0;
	program = m_demuxer->FindProgram(programNumber);
	if (program == 0)
		return 0;
	es = m_demuxer->FindFirstEs(program, BE_MP2SYS_AV_STREAM_VIDEO_ANY);
	if (es == 0)
		return 0;
	streams->pid = es->pid;
	streams->avStreamType = m_demuxer->GetAvStreamType(es->pid);
	streams->descriptors = es->descriptors;
	streams->descriptorLength = es->descriptorLength;
	count = 1;
	es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_VIDEO_ANY);
	/* the list takes one entry more than max */
	for (stream = streams + 1; count <= max;
	     es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_VIDEO_ANY)) {
		if (es == 0)
			break;
		stream->pid = es->pid;
		stream->avStreamType = m_demuxer->GetAvStreamType(es->pid);
		count++;
		stream->descriptors = es->descriptors;
		stream->descriptorLength = es->descriptorLength;
		stream++;
	}
	return count;
}

int BeTsdec::GetAudioPids(int programNumber, BeTsdecStreamId *ids, int max)
{
	BeMp2sysPidInfo *program;
	BeMp2sysPidInfo *es;
	BeTsdecStreamId *id;
	int count = 0;

	if (m_demuxer == 0 || programNumber == 0 || ids == 0 || max <= 0)
		return 0;
	program = m_demuxer->FindProgram(programNumber);
	if (program == 0)
		return 0;
	es = m_demuxer->FindFirstEs(program, BE_MP2SYS_AV_STREAM_AUDIO_ANY);
	if (es == 0)
		return 0;
	ids->pid = es->pid;
	ids->avStreamType = m_demuxer->GetAvStreamType(es->pid);
	count = 1;
	es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_AUDIO_ANY);
	/* the list takes one entry more than max */
	for (id = ids + 1; count <= max;
	     es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_AUDIO_ANY)) {
		if (es == 0)
			break;
		id->pid = es->pid;
		count++;
		id->avStreamType = m_demuxer->GetAvStreamType(es->pid);
		id++;
	}
	return count;
}

int BeTsdec::GetVideoPids(int programNumber, BeTsdecStreamId *ids, int max)
{
	BeMp2sysPidInfo *program;
	BeMp2sysPidInfo *es;
	BeTsdecStreamId *id;
	int count = 0;

	if (m_demuxer == 0 || programNumber == 0 || ids == 0 || max <= 0)
		return 0;
	program = m_demuxer->FindProgram(programNumber);
	if (program == 0)
		return 0;
	es = m_demuxer->FindFirstEs(program, BE_MP2SYS_AV_STREAM_VIDEO_ANY);
	if (es == 0)
		return 0;
	ids->pid = es->pid;
	ids->avStreamType = m_demuxer->GetAvStreamType(es->pid);
	count = 1;
	es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_VIDEO_ANY);
	/* the list takes one entry more than max */
	for (id = ids + 1; count <= max;
	     es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_VIDEO_ANY)) {
		if (es == 0)
			break;
		id->pid = es->pid;
		count++;
		id->avStreamType = m_demuxer->GetAvStreamType(es->pid);
		id++;
	}
	return count;
}

int BeTsdec::CountAudioStreams(int programNumber)
{
	BeMp2sysPidInfo *program;
	BeMp2sysPidInfo *es;
	int count = 0;

	if (m_demuxer == 0 || programNumber == 0)
		return 0;
	program = m_demuxer->FindProgram(programNumber);
	if (program == 0)
		return 0;
	es = m_demuxer->FindFirstEs(program, BE_MP2SYS_AV_STREAM_AUDIO_ANY);
	if (es == 0)
		return 0;
	for (count = 1, es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_AUDIO_ANY); es != 0;
	     count++)
		es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_AUDIO_ANY);
	return count;
}

int BeTsdec::CountVideoStreams(int programNumber)
{
	BeMp2sysPidInfo *program;
	BeMp2sysPidInfo *es;
	int count = 0;

	if (m_demuxer == 0 || programNumber == 0)
		return 0;
	program = m_demuxer->FindProgram(programNumber);
	if (program == 0)
		return 0;
	es = m_demuxer->FindFirstEs(program, BE_MP2SYS_AV_STREAM_VIDEO_ANY);
	if (es == 0)
		return 0;
	for (count = 1, es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_VIDEO_ANY); es != 0;
	     count++)
		es = m_demuxer->FindNextEs(program, es, BE_MP2SYS_AV_STREAM_VIDEO_ANY);
	return count;
}

bool BeTsdec::HandleMessage(BeMessage *message, BePortBase *port)
{
	BeTsdecProgramRequest *program;
	BeTsdecStreamCountRequest *count;
	BeTsdecStreamListRequest<BeTsdecStreamId> *pids;
	BeTsdecStreamListRequest<BeTsdecStream> *streams;
	BeMp2sysPidInfo *pidInfo;

	if (message == 0)
		return false;
	program = &static_cast<BeTsdecProgramMessage *>(message)->m_request;
	count = &static_cast<BeTsdecStreamCountMessage<BE_MESSAGE_TSDEC_COUNT_VIDEO> *>(message)->m_request;
	pids = &static_cast<BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_VIDEO_PIDS, BeTsdecStreamId> *>(
		message)->m_request;
	streams = &static_cast<BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_VIDEO_STREAMS, BeTsdecStream> *>(
		message)->m_request;
	switch (message->GetId()) {
	case BE_MESSAGE_TSDEC_REPORT_PROGRAM:
		if (m_pmtParsed && m_owner != 0 && program->pid != 0 && program->programNumber != 0) {
			pidInfo = m_demuxer->FindProgram(program->programNumber);
			if (pidInfo != 0)
				ReportProgram(pidInfo, program->programNumber, program->pid);
		}
		break;
	case BE_MESSAGE_TSDEC_COUNT_VIDEO:
		if (m_pmtParsed)
			count->count = CountVideoStreams(count->programNumber);
		break;
	case BE_MESSAGE_TSDEC_COUNT_AUDIO:
		if (m_pmtParsed)
			count->count = CountAudioStreams(count->programNumber);
		break;
	case BE_MESSAGE_TSDEC_GET_VIDEO_PIDS:
		if (m_pmtParsed)
			pids->count = GetVideoPids(pids->programNumber, pids->list, pids->max);
		break;
	case BE_MESSAGE_TSDEC_GET_AUDIO_PIDS:
		if (m_pmtParsed)
			pids->count = GetAudioPids(pids->programNumber, pids->list, pids->max);
		break;
	case BE_MESSAGE_TSDEC_GET_VIDEO_STREAMS:
		if (m_pmtParsed)
			streams->count = GetVideoStreams(streams->programNumber, streams->list, streams->max);
		break;
	case BE_MESSAGE_TSDEC_GET_AUDIO_STREAMS:
		if (m_pmtParsed)
			streams->count = GetAudioStreams(streams->programNumber, streams->list, streams->max);
		break;
	default:
		break;
	}
	return true;
}

bool BeTsdec::HandleCommand(BeMessage *message)
{
	BeSeekMessage *seek;
	SceUInt32 id;
	int index;
	bool result;

	if (message == 0)
		return false;
	id = message->GetId();
	result = true;
	seek = static_cast<BeSeekMessage *>(message);
	switch (id) {
	case BE_COMMAND_PLAY:
		if (m_mutex == 0) {
			result = false;
			break;
		}
		if (!(m_flags & BE_TSDEC_STARTED)) {
			m_mutex->Lock();
			m_flags |= BE_TSDEC_COMMAND | BE_TSDEC_PLAY_REQUEST;
			m_mutex->Wait(BE_TSDEC_COND_STARTED, 0);
			m_mutex->Unlock();
			if (!(m_flags & BE_TSDEC_STARTED))
				result = false;
		}
		break;
	case BE_COMMAND_PAUSE:
		if (m_mutex == 0) {
			result = false;
			break;
		}
		if (m_flags & BE_TSDEC_STARTED) {
			m_mutex->Lock();
			m_flags = (m_flags & ~BE_TSDEC_STARTED) | BE_TSDEC_COMMAND | BE_TSDEC_PAUSE_REQUEST;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_SEEK:
		if (seek->m_seek.fields & BE_SEEK_HAS_MODE)
			m_speed = seek->m_seek.mode;
		/* fall through: a seek drops what was read like a flush */
	case BE_COMMAND_FLUSH:
		if (m_mutex == 0) {
			result = false;
			break;
		}
		m_mutex->Lock();
		m_flags |= BE_TSDEC_COMMAND | BE_TSDEC_FLUSH_REQUEST;
		m_mutex->Unlock();
		break;
	case BE_COMMAND_PREPARE:
	case BE_COMMAND_DISCARD:
	default:
		break;
	}
	for (index = 0; index < m_outputs.Count(); index++) {
		if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port != 0 &&
		    m_outputs.Get(index)->port->m_peer != 0 && result)
			result = BePortBase::SendThrough(m_outputs.Get(index)->port, message->AddRef());
	}
	switch (id) {
	case BE_COMMAND_PAUSE:
		if (m_mutex != 0) {
			m_mutex->Lock();
			if (m_flags & BE_TSDEC_PAUSE_REQUEST)
				m_mutex->Wait(BE_TSDEC_COND_PAUSED, 0);
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_SEEK:
		if (seek->m_seek.fields & BE_SEEK_HAS_MODE)
			m_speed = seek->m_seek.mode;
		/* fall through */
	case BE_COMMAND_FLUSH:
		if (m_mutex == 0) {
			result = false;
			break;
		}
		m_mutex->Lock();
		if (m_flags & BE_TSDEC_END)
			m_flags &= ~BE_TSDEC_END;
		if (m_flags & BE_TSDEC_FLUSH_REQUEST)
			m_mutex->Wait(BE_TSDEC_COND_FLUSHED, 0);
		m_mutex->Unlock();
		break;
	case BE_COMMAND_PLAY:
	case BE_COMMAND_PREPARE:
	case BE_COMMAND_DISCARD:
	default:
		break;
	}
	return result;
}

static BeAvComponent *beTsdecCreate(int kind, BePropertySet *properties)
{
	if (g_beTsdecCapabilities != 0 && kind == BE_KIND_TSDEC &&
	    g_beTsdecCapabilities->AcceptsAll(properties))
		return new BeTsdec;
	return 0;
}

bool BeTsdec::CanOpenDemuxer()
{
	return true;
}

bool BeTsdec::OpenDemuxer()
{
	BeProperty *option;
	BeProperty *packets;
	BeTsdecOption *value;
	BeTsDemuxerParam param;
	bool result;

	option = m_properties->Find("tsdecopt");
	param.version = BE_TS_DEMUXER_PARAM_VERSION;
	param.userData = 0;
	param.listener = 0;
	param.initialBlocks = BE_TSDEC_INITIAL_BLOCKS;
	param.growBlocks = BE_TSDEC_GROW_BLOCKS;
	param.maxFreeBlocks = BE_TSDEC_MAX_FREE_BLOCKS;
	param.extraHeaderSize = 0;
	param.extraHeaderBeforeSync = true;
	param.streamInfo = 0;
	if (m_demuxer != 0) {
		m_demuxer->Terminate();
	} else {
		m_demuxer = new BeTsDemuxer;
		if (m_demuxer == 0)
			return false;
	}
	param.listener = this;
	if (option != 0) {
		value = (BeTsdecOption *)option->GetValue(0)->value.binary.data;
		if (value == 0)
			return false;
		param.userData = value->userData;
		param.extraHeaderBeforeSync = value->extraHeaderBeforeSync;
		param.extraHeaderSize = value->extraHeaderSize;
		param.streamInfo = value->streamInfo;
	}
	m_packetSize = BE_TSDEC_PACKET_SIZE;
	if (param.extraHeaderBeforeSync && param.extraHeaderSize > 0)
		m_packetSize = param.extraHeaderSize + BE_TSDEC_PACKET_SIZE;
	m_readPackets = BE_TSDEC_READ_PACKETS;
	if (m_properties != 0) {
		packets = m_properties->Find("tsdec-rbufpktsize");
		if (packets != 0) {
			if (packets->GetValue(0) != 0 &&
			    packets->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32)
				m_readPackets = packets->GetValue(0)->value.uint32Value;
			else
				m_readPackets = BE_TSDEC_READ_PACKETS;
		}
	}
	result = m_demuxer->Initialize(&param);
	if (result)
		m_demuxer->UseDescriptors();
	return result;
}

inline void BeTsdec::TakeSequenceMark(BeTsEngine *engine)
{
	BeSequenceMark *mark;
	SceInt64 offset;
	int value;
	int first;
	int last;

	value = engine->m_params.defaultSequenceValue;
	mark = engine->m_marks.FindByState(BE_SEQUENCE_MARK_NEW);
	last = -1;
	first = -1;
	if (mark != 0 && mark->source != 0) {
		offset = 0;
		if (!mark->source->GetPtsOffset(mark->number, &offset))
			offset = 0;
		m_demuxer->SetPtsOffset(offset);
		if (!mark->source->GetRange(mark->number, &first, &last)) {
			last = -1;
			first = -1;
		}
		if (!mark->source->GetValue(mark->number, &value))
			value = engine->m_params.defaultSequenceValue;
	}
	engine->m_markPending = false;
	engine->m_sequenceValue = value;
	if (mark != 0)
		mark->state = BE_SEQUENCE_MARK_ARRIVED;
}

inline void BeTsdec::SendEndOfStream(SceUInt64 position)
{
	BeEndOfStreamMessage message;
	int index;

	message.m_position = position;
	m_bitrate = 0;
	for (index = 0; index < m_outputs.Count(); index++) {
		if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port != 0)
			BePortBase::SendThrough(m_outputs.Get(index)->port, message.AddRef());
	}
}

inline void BeTsdec::RewindInput()
{
	BeStreamSeekMessage seek;

	seek.m_request.origin = BE_STREAM_SEEK_SET;
	seek.m_request.offset = 0;
	if (m_inPort != 0 && m_inPort->m_peer != 0 && m_inPort->m_peer->m_component != 0)
		beComponentDeliver(m_inPort->m_peer->m_component, &seek);
}

void BeTsdec::Run()
{
	BeTsEngine *engine;
	BePayload *payload;
	BeComponentLink *link;
	BeAvStreamDesc *desc;
	uint8_t *buffer = 0;
	uint8_t *data;
	SceUInt32 bufferSize = 0;
	SceUInt32 readBytes = 0;
	SceUInt64 lastTime = 0;
	SceUInt64 now;
	SceUInt64 elapsed;
	SceInt64 position;
	SceInt64 streamSize = 0;
	SceUInt32 flags;
	int carry = 0;
	int length;
	int remaining;
	int offset;
	int consumed;
	int packetSize;
	int index;

	m_audioBytes = 0;
	m_videoBytes = 0;
	engine = GetEngine();
	while (m_flags & BE_TSDEC_RUNNING) {
		if ((m_flags & BE_TSDEC_COMMAND) == BE_TSDEC_COMMAND) {
			m_mutex->Lock();
			if (m_flags & BE_TSDEC_PLAY_REQUEST) {
				m_flags &= ~BE_TSDEC_PLAY_REQUEST;
				if (OpenDemuxer()) {
					if (bufferSize < (SceUInt32)(m_packetSize + m_packetSize * m_readPackets)) {
						if (buffer != 0)
							beFree(buffer);
						buffer = (uint8_t *)beMalloc(m_packetSize + m_packetSize * m_readPackets);
						carry = 0;
						m_readSize = m_packetSize + m_packetSize * m_readPackets;
						bufferSize = m_readSize;
					}
					if (buffer != 0)
						m_flags |= BE_TSDEC_STARTED;
				}
				m_mutex->Signal(BE_TSDEC_COND_STARTED);
			}
			if (m_flags & BE_TSDEC_FLUSH_REQUEST) {
				m_flags &= ~BE_TSDEC_FLUSH_REQUEST;
				carry = 0;
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outputs.Count() > 0) {
					for (index = 0; index < m_outputs.Count(); index++) {
						if (m_outputs.Get(index) != 0 && m_outputs.Get(index)->port != 0)
							m_outputs.Get(index)->port->DropPayload();
					}
				}
				m_mutex->Signal(BE_TSDEC_COND_FLUSHED);
			}
			if (m_flags & BE_TSDEC_PAUSE_REQUEST) {
				m_flags &= ~(BE_TSDEC_PAUSE_REQUEST | BE_TSDEC_STARTED);
				m_mutex->Signal(BE_TSDEC_COND_PAUSED);
			}
			m_flags &= ~BE_TSDEC_COMMAND;
			m_mutex->Unlock();
		}
		beOsSleepMs(1);
		if ((m_flags & BE_TSDEC_STARTED) && m_demuxer != 0 && m_inPort != 0) {
			payload = 0;
			BeStreamReadMessage read;

			read.m_request.size = m_readPackets * m_packetSize;
			read.m_request.buffer = buffer + m_packetSize;
			if (!m_inPort->m_paused && m_inPort->Pull(&payload, &read) && payload != 0) {
				if (payload->m_links != 0) {
					link = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM);
					if (link != 0 && (desc = static_cast<BeAvStreamDesc *>(link->m_desc)) != 0) {
						/* the bytes the last read left of a packet go before the new ones */
						data = buffer + m_packetSize - carry;
						length = payload->m_length + carry;
						position = desc->m_data.position - carry;
						streamSize = desc->m_data.streamSize;
						consumed = 0;
						if (engine != 0 && engine->m_markPending)
							TakeSequenceMark(engine);
						offset = 0;
						for (remaining = length; remaining >= m_packetSize;
						     remaining = length - offset) {
							flags = m_flags;
							if (!(flags & BE_TSDEC_STARTED) || !(flags & BE_TSDEC_RUNNING) ||
							    (flags & BE_TSDEC_FLUSH_REQUEST))
								break;
							m_demuxer->Parse(data + offset, remaining, &consumed,
								streamSize != -1 ? position + offset : -1);
							if (consumed <= 0)
								offset++;
							else
								offset += consumed;
						}
						now = beOsGetTimeUs();
						elapsed = now - lastTime;
						flags = m_flags;
						readBytes += offset;
						packetSize = m_packetSize;
						if (elapsed > BE_TSDEC_BITRATE_PERIOD) {
							m_bitrate = (SceUInt64)readBytes * 8 * 1000000 / elapsed;
							m_streamKbps[0] = ((m_videoBytes * 1000000) >> 7) / elapsed;
							m_streamKbps[1] = ((m_audioBytes * 1000000) >> 7) / elapsed;
							m_audioBytes = 0;
							lastTime = now;
							m_videoBytes = 0;
							readBytes = 0;
						}
						if (!(flags & BE_TSDEC_FLUSH_REQUEST)) {
							/* a part packet is kept for the next read (none left keeps the old count) */
							if ((flags & BE_TSDEC_RUNNING) && remaining != 0) {
								carry = remaining;
								if ((uint16_t)remaining < packetSize) {
									g_beClibMemcpy(buffer + packetSize - (uint16_t)remaining,
										data + offset, (uint16_t)remaining);
									flags = m_flags;
								}
							}
							if (streamSize != -1 && position + offset >= streamSize &&
							    (flags & BE_TSDEC_STARTED) && (flags & BE_TSDEC_RUNNING))
								m_flags = flags | BE_TSDEC_END;
						}
					}
					if (!(m_flags & BE_TSDEC_FLUSH_REQUEST)) {
						link = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END);
						if (link != 0 && link->m_desc != 0 && (m_flags & BE_TSDEC_STARTED) &&
						    (m_flags & BE_TSDEC_RUNNING))
							m_flags |= BE_TSDEC_END;
					}
				}
				delete payload;
			}
		}
		if (m_flags & BE_TSDEC_END) {
			if (!(m_flags & BE_TSDEC_RUNNING))
				break;
			SendEndOfStream(streamSize);
			m_mutex->Lock();
			while (!(m_flags & BE_TSDEC_FLUSH_REQUEST)) {
				if (!(m_flags & BE_TSDEC_END) ||
				    (m_flags & BE_TSDEC_COMMAND) == BE_TSDEC_COMMAND || m_flags == 0)
					break;
				m_mutex->Wait(BE_TSDEC_COND_END, 10);
			}
			m_mutex->Unlock();
			if (engine != 0 && engine->m_markPending) {
				engine->m_markPending = false;
				engine->m_marks.Flush();
			}
			if (!(m_flags & BE_TSDEC_FLUSH_REQUEST)) {
				if (m_flags & BE_TSDEC_STARTED)
					RewindInput();
				/* waits for a command the caller holds the lock over */
				m_mutex->Lock();
				m_mutex->Unlock();
			}
		}
	}
	if (buffer != 0)
		beFree(buffer);
}

static int beTsdecThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BeTsdec **)argBlock)->Run();
	return 0;
}

/* SceBemp2sys's log goes nowhere. */
static int beTsdecLog(const char *message)
{
	return 0;
}

BeTsdecInPort::~BeTsdecInPort()
{
	Close();
}

BeTsdecOutPort::~BeTsdecOutPort()
{
	Close();
}
