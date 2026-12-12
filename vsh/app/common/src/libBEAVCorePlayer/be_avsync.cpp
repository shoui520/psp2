/*
 * The audio/video synchroniser and its properties: see be_avsync.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_avsync.h"
#include "be_avsync_property.h"
#include "be_adec.h"
#include "be_mport_property.h"
#include "be_stream_kind.h"
#include "be_vdec.h"

BePropertySet *g_beAvsyncCapabilities;
BePropertySet *g_beAvsyncInportCapabilities;
BePropertySet *g_beAvsyncOutportCapabilities;

static BeAvComponent *beAvsyncCreate(int kind, BePropertySet *properties);

/* time counted in ticks of from a second, in ticks of to a second */
static inline SceUInt64 beAvsyncConvertTime(SceUInt64 time, SceUInt32 from, SceUInt32 to)
{
	return time / from * to + time % from * to / from;
}

static inline SceUInt64 beAvsyncTimeMask(SceUInt32 bits)
{
	return ~0ULL >> (64 - bits);
}

static inline void beAvsyncResetTimes(BeAuTimes *times)
{
	times->valid = 1;
	times->timescale = 0;
	times->ptsBits = 0;
	times->invalidTime = 0;
	times->dts = 0;
	times->pts = 0;
}

static inline void beAvsyncResetClock(BeAuTimes *clock)
{
	clock->dts = 0;
	clock->pts = 0;
	clock->invalidTime = 0;
}

BeAvsync::BeAvsync()
{
	m_masterIndex = -1;
	m_flags = 0;
	m_mutex = 0;
	m_option = false;
	m_rtc = 0;
	m_optionValue = -1;
	m_rtcIsExternal = false;
	m_referencePts = 0;
	m_referenceTime = 0;
	m_clockBase = 0;
	m_speed = BE_AVSYNC_SPEED_NORMAL;
	m_kind = BE_KIND_AVSYNC;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	beAvsyncResetTimes(&m_startTimes);
	beAvsyncResetClock(&m_clock);
}

bool BeAvsync::Close()
{
	if (m_mutex != 0)
		m_mutex->Lock();
	m_flags = 0;
	m_elements.Term(true);
	m_masterIndex = -1;
	m_optionValue = -1;
	m_speed = BE_AVSYNC_SPEED_NORMAL;
	beAvsyncResetTimes(&m_startTimes);
	beAvsyncResetClock(&m_clock);
	m_clockBase = 0;
	if (m_mutex != 0)
		m_mutex->Unlock();
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	if (!m_rtcIsExternal && m_rtc != 0) {
		delete m_rtc;
		m_rtc = 0;
	}
	if (m_properties != 0) {
		delete m_properties;
		m_properties = 0;
	}
	m_rtcIsExternal = false;
	return true;
}

BeAvsync::~BeAvsync()
{
	Close();
}

bool BeAvsync::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *rtcProperty;

	if (g_beAvsyncCapabilities == 0 || !g_beAvsyncCapabilities->AcceptsAll(properties))
		return false;
	if (owner == 0 || m_properties != 0)
		return false;
	rtcProperty = properties->Find("sync-rtc");
	if (!m_elements.Init(BE_AVSYNC_ELEMENT_GROWTH, BeAvsyncElement::Delete))
		return false;
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create() < 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		m_elements.Term(true);
		return false;
	}
	m_properties = new BePropertySet;
	if (m_properties == 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		m_elements.Term(true);
		return false;
	}
	if (!m_properties->Init() || !properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		m_elements.Term(true);
		return false;
	}
	if (rtcProperty != 0 && rtcProperty->GetValue(0) != 0 &&
	    rtcProperty->GetValue(0)->value.binary.data != 0) {
		m_rtcIsExternal = true;
		m_rtc = static_cast<BeRtc *>(rtcProperty->GetValue(0)->value.binary.data);
	} else {
		m_rtcIsExternal = false;
		m_rtc = new BeSystemRtc;
		if (m_rtc == 0) {
			if (m_properties != 0)
				delete m_properties;
			m_properties = 0;
			if (m_mutex != 0) {
				delete m_mutex;
				m_mutex = 0;
			}
			m_elements.Term(true);
			return false;
		}
	}
	m_mutex->Lock();
	m_option = false;
	m_flags = BE_AVSYNC_OPEN;
	m_speed = BE_AVSYNC_SPEED_NORMAL;
	m_masterIndex = -1;
	m_optionValue = -1;
	beAvsyncResetTimes(&m_startTimes);
	beAvsyncResetClock(&m_clock);
	m_clockBase = 0;
	m_owner = owner;
	m_mutex->Unlock();
	return true;
}

bool BeAvsync::Flush()
{
	if (m_mutex != 0)
		m_mutex->Lock();
	m_elements.Empty();
	m_masterIndex = -1;
	m_optionValue = -1;
	m_speed = BE_AVSYNC_SPEED_NORMAL;
	if (m_mutex != 0)
		m_mutex->Unlock();
	return true;
}

int BeAvsync::FindInPort(BePortBase *port)
{
	int index;

	if (port == 0)
		return -1;
	for (index = 0; index < m_elements.Count(); index++) {
		if (m_elements.Get(index) != 0 && m_elements.Get(index)->m_inPort == port)
			return index;
	}
	return -1;
}

bool BeAvsync::OnPayloadArrived(int count, BePortBase *port)
{
	if (port == 0)
		return true;
	return FindInPort(port) != -1;
}

int BeAvsync::FindOutPort(BePortBase *port)
{
	int index;

	if (port == 0)
		return -1;
	for (index = 0; index < m_elements.Count(); index++) {
		if (m_elements.Get(index) != 0 && m_elements.Get(index)->m_outPort == port)
			return index;
	}
	return -1;
}

bool BeAvsync::OnPayloadTaken(int count, BePortBase *port)
{
	if (port == 0)
		return true;
	return FindOutPort(port) != -1;
}

bool BeAvsync::OnPortMessage(BePortBase *port)
{
	if (port == 0)
		return true;
	return FindInPort(port) != -1;
}

BeAvsyncOutPort::BeAvsyncOutPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

BeAvsyncInPort::BeAvsyncInPort()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

/*
 * An input port starts a new element; an output port joins the element "sync-elemid",
 * "sync-elemkind" and "sync-inportptr" name.
 */
BePortBase *BeAvsync::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *idProperty;
	BeProperty *streamKindProperty;
	BeProperty *inPortProperty;
	BeAvsyncElement *element;
	BePortBase *port;
	int index;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	if (kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_INPUT) {
		port = new BeAvsyncOutPort;
		if (port == 0)
			return port;
		if (!port->Open(this, properties)) {
			delete port;
			return 0;
		}
		idProperty = properties->Find("sync-elemid");
		streamKindProperty = properties->Find("sync-elemkind");
		inPortProperty = properties->Find("sync-inportptr");
		if (idProperty == 0 || idProperty->GetValue(0) == 0 || streamKindProperty == 0 ||
		    streamKindProperty->GetValue(0) == 0 || inPortProperty == 0 ||
		    inPortProperty->GetValue(0) == 0) {
			delete port;
			return 0;
		}
		for (index = 0; index < m_elements.Count(); index++) {
			if (m_elements.Get(index) != 0 &&
			    m_elements.Get(index)->m_streamId == idProperty->GetValue(0)->value.int32Value &&
			    m_elements.Get(index)->m_streamKind ==
				    streamKindProperty->GetValue(0)->value.int32Value &&
			    m_elements.Get(index)->m_inPort == inPortProperty->GetValue(0)->value.binary.data) {
				m_elements.Get(index)->m_outPort = static_cast<BeAvsyncOutPort *>(port);
				return port;
			}
		}
		if (port != 0)
			delete port;
		return 0;
	}
	element = new BeAvsyncElement;
	if (element == 0)
		return 0;
	port = new BeAvsyncInPort;
	if (port == 0) {
		delete element;
		return port;
	}
	if (!port->Open(this, properties)) {
		delete port;
		delete element;
		return 0;
	}
	element->m_inPort = static_cast<BeAvsyncInPort *>(port);
	if (!m_elements.Add(element))
		delete element;
	return port;
}

BePortBase *BeAvsync::GetPort(BePropertySet *properties)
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
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT &&
	    m_elements.Get(number->GetValue(0)->value.uint32Value) != 0) {
		port = m_elements.Get(number->GetValue(0)->value.uint32Value)->m_inPort;
		if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
			return 0;
	} else if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_OUTPUT &&
		   m_elements.Get(number->GetValue(0)->value.uint32Value) != 0) {
		port = m_elements.Get(number->GetValue(0)->value.uint32Value)->m_outPort;
		if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
			return 0;
	}
	return port;
}

static inline void beAvsyncInportCapabilitiesDestroy(void)
{
	if (g_beAvsyncInportCapabilities != 0) {
		delete g_beAvsyncInportCapabilities;
		g_beAvsyncInportCapabilities = 0;
	}
}

static inline void beAvsyncOutportCapabilitiesDestroy(void)
{
	if (g_beAvsyncOutportCapabilities != 0) {
		delete g_beAvsyncOutportCapabilities;
		g_beAvsyncOutportCapabilities = 0;
	}
}

/* The input ports' capabilities, made on first use: any port number and kind, raw data. */
static inline BePropertySet *beAvsyncInportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beAvsyncInportCapabilities == 0) {
		g_beAvsyncInportCapabilities = new BePropertySet;
		if (g_beAvsyncInportCapabilities == 0)
			return 0;
		if (!g_beAvsyncInportCapabilities->Init()) {
			beAvsyncInportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beAvsyncInportCapabilities;
		if (capabilities == 0)
			return 0;
		number = new BeMportNoProperty;
		if (number == 0 || !number->SetSupported() || !capabilities->Add(number)) {
			if (number != 0)
				delete number;
			beAvsyncInportCapabilitiesDestroy();
			return 0;
		}
		kind = new BeMportKindProperty;
		if (kind == 0 || !kind->SetSupported() || !capabilities->Add(kind)) {
			if (kind != 0)
				delete kind;
			beAvsyncInportCapabilitiesDestroy();
			return 0;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0 || !dataId->Set(BE_AVDATAID_RAWDATA) || !capabilities->Add(dataId)) {
			if (dataId != 0)
				delete dataId;
			beAvsyncInportCapabilitiesDestroy();
			return 0;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0 || !dataCap->Set(0) || !capabilities->Add(dataCap)) {
			if (dataCap != 0)
				delete dataCap;
			beAvsyncInportCapabilitiesDestroy();
			return 0;
		}
	}
	return g_beAvsyncInportCapabilities;
}

/*
 * The output ports' capabilities, made on first use: any port number, kind, element id, element
 * kind and input port; raw data.
 */
static inline BePropertySet *beAvsyncOutportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BeAvsyncElemIdProperty *elemId;
	BeAvsyncElemKindProperty *elemKind;
	BeAvsyncInportPtrProperty *inportPtr;

	if (g_beAvsyncOutportCapabilities == 0) {
		g_beAvsyncOutportCapabilities = new BePropertySet;
		if (g_beAvsyncOutportCapabilities == 0)
			return 0;
		if (!g_beAvsyncOutportCapabilities->Init()) {
			beAvsyncOutportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beAvsyncOutportCapabilities;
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
			if (!dataId->Set(BE_AVDATAID_RAWDATA) || !capabilities->Add(dataId)) {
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
			elemId = new BeAvsyncElemIdProperty;
			if (elemId != 0 && elemId->SetSupported() &&
			    g_beAvsyncOutportCapabilities->Add(elemId)) {
				elemKind = new BeAvsyncElemKindProperty;
				if (elemKind != 0 && elemKind->SetSupported() &&
				    g_beAvsyncOutportCapabilities->Add(elemKind)) {
					inportPtr = new BeAvsyncInportPtrProperty;
					if (inportPtr != 0 && inportPtr->SetSupported() &&
					    g_beAvsyncOutportCapabilities->Add(inportPtr))
						return g_beAvsyncOutportCapabilities;
				}
			}
			beAvsyncOutportCapabilitiesDestroy();
			return 0;
		} while (0);
		beAvsyncOutportCapabilitiesDestroy();
		return 0;
	}
	return g_beAvsyncOutportCapabilities;
}

/* The component's capabilities, made on first use: the "sync" id and any "sync-rtc". */
static inline BePropertySet *beAvsyncCapabilitiesGet(void)
{
	BeProperty *property;

	if (g_beAvsyncCapabilities == 0) {
		g_beAvsyncCapabilities = new BePropertySet;
		if (g_beAvsyncCapabilities == 0 || !g_beAvsyncCapabilities->Init()) {
			if (g_beAvsyncCapabilities != 0)
				delete g_beAvsyncCapabilities;
			g_beAvsyncCapabilities = 0;
			return 0;
		}
		do {
			property = new BeAvsyncProperty;
			if (property == 0 || !g_beAvsyncCapabilities->Add(property))
				break;
			property = new BeAvsyncRtcProperty;
			if (property == 0 ||
			    !static_cast<BeAvsyncRtcProperty *>(property)->SetSupported() ||
			    !g_beAvsyncCapabilities->Add(property))
				break;
			return g_beAvsyncCapabilities;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beAvsyncCapabilities != 0)
			delete g_beAvsyncCapabilities;
		g_beAvsyncCapabilities = 0;
		return 0;
	}
	return g_beAvsyncCapabilities;
}

BeComponentCreator beAvsyncRegister(void)
{
	if (beAvsyncInportCapabilitiesGet() == 0)
		return 0;
	if (beAvsyncOutportCapabilitiesGet() == 0) {
		beAvsyncInportCapabilitiesDestroy();
		return 0;
	}
	if (beAvsyncCapabilitiesGet() == 0) {
		beAvsyncInportCapabilitiesDestroy();
		beAvsyncOutportCapabilitiesDestroy();
		return 0;
	}
	if (beComponentRegister(BE_KIND_AVSYNC, beAvsyncCreate, g_beAvsyncCapabilities) == true)
		return beAvsyncCreate;
	return 0;
}

void beAvsyncUnregister(void)
{
	beComponentUnregister(BE_KIND_AVSYNC);
	if (g_beAvsyncCapabilities != 0) {
		delete g_beAvsyncCapabilities;
		g_beAvsyncCapabilities = 0;
	}
	if (g_beAvsyncInportCapabilities != 0) {
		delete g_beAvsyncInportCapabilities;
		g_beAvsyncInportCapabilities = 0;
	}
	if (g_beAvsyncOutportCapabilities != 0) {
		delete g_beAvsyncOutportCapabilities;
		g_beAvsyncOutportCapabilities = 0;
	}
}

bool BeAvsync::SendReady(BeAvsyncElement *element, bool force)
{
	if ((force || m_owner != 0) && element != 0 && element->m_inPort != 0) {
		BeAvsyncReadyEvent event;

		event.m_data.streamKind = element->m_streamKind;
		event.m_data.streamId = element->m_streamId;
		event.m_data.port = element->m_inPort;
		beComponentSendEvent(this, &event);
		element->m_readyNotified = true;
		return true;
	}
	return false;
}

bool BeAvsync::HasSequence(BePayload *payload)
{
	if (payload == 0)
		return false;
	return payload->m_links != 0 && payload->m_links->FindByKind(BE_DESC_KIND_AU_SEQUENCE) != 0;
}

/*
 * The length of a frame of element's stream from its current AU's frame descriptor and timescale;
 * whether the AU carries a video frame.
 */
static inline bool beAvsyncSetFrameDuration(BeAvsyncElement *element, BeAuDesc *au)
{
	BeVideoFrameDesc *video;
	BeAudioFrameDesc *audio;

	if (beStreamKindIsSource(element->m_streamKind) &&
	    element->m_current->m_links->FindByKind(BE_DESC_KIND_VFRAME) != 0) {
		video = static_cast<BeVideoFrameDesc *>(
			element->m_current->m_links->FindByKind(BE_DESC_KIND_VFRAME)->m_desc);
		if (au != 0) {
			if (video != 0 && video->m_data.numUnitsInTick != 0 && video->m_data.timeScale != 0)
				element->m_frameDuration = au->m_data.times.timescale *
					video->m_data.numUnitsInTick / video->m_data.timeScale;
			if (element->m_frameDuration == 0)
				element->m_frameDuration = au->m_data.times.timescale / 60;
		}
		return true;
	}
	if (beStreamKindIsDemux(element->m_streamKind) &&
	    element->m_current->m_links->FindByKind(BE_DESC_KIND_AFRAME) != 0) {
		audio = static_cast<BeAudioFrameDesc *>(
			element->m_current->m_links->FindByKind(BE_DESC_KIND_AFRAME)->m_desc);
		if (au != 0 && audio != 0 && audio->m_data.sampleCount != 0 && audio->m_data.sampleRate != 0)
			element->m_frameDuration = au->m_data.times.timescale * audio->m_data.sampleCount /
				audio->m_data.sampleRate;
	}
	return false;
}

void BeAvsync::UpdateSequence()
{
	BeAvsyncElement *element;
	BePayload *current;
	BeAuDesc *au;
	int waiting = 0;
	int index;

	for (index = 0; index < m_elements.Count(); index++) {
		if (m_elements.Get(index) != 0 && m_elements.Get(index)->m_payloads.Count() > 0) {
			if (m_elements.Get(index)->m_sequenceState == BE_AVSYNC_SEQUENCE_NONE &&
			    HasSequence(m_elements.Get(index)->m_payloads.Front()))
				m_elements.Get(index)->m_sequenceState = BE_AVSYNC_SEQUENCE_WAITING;
			if (m_elements.Get(index)->m_sequenceState == BE_AVSYNC_SEQUENCE_WAITING)
				waiting++;
		}
	}
	if (waiting != m_elements.Count())
		return;
	m_masterIndex = -1;
	m_optionValue = -1;
	for (index = 0; index < m_elements.Count(); index++) {
		element = m_elements.Get(index);
		if (element == 0)
			continue;
		beAvsyncResetTimes(&element->m_times);
		element->m_lastTime = 0;
		element->m_started = false;
		if (element->m_current != 0) {
			delete element->m_current;
			element->m_current = 0;
		}
		current = element->m_payloads.PopFront();
		element->m_current = current;
		if (current != 0 && current->m_links != 0 &&
		    current->m_links->FindByKind(BE_DESC_KIND_AU) != 0) {
			au = static_cast<BeAuDesc *>(
				element->m_current->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
			if (au != 0) {
				element->m_streamKind = au->m_data.streamKind;
				element->m_streamId = au->m_data.streamId;
			}
			beAvsyncSetFrameDuration(element, au);
		}
		m_elements.Get(index)->m_sequenceState = BE_AVSYNC_SEQUENCE_CHANGED;
	}
}

SceUInt64 BeAvsync::GetPlayedTime()
{
	SceUInt64 clock;
	SceUInt64 start;
	SceUInt64 difference;
	SceUInt64 clockMs;
	SceUInt64 startMs;
	SceUInt64 wrapMs;

	if (m_masterIndex < 0 || m_masterIndex >= m_elements.Count())
		return 0;
	if (m_clock.invalidTime == m_clock.pts)
		return 0;
	if (m_startTimes.invalidTime == m_startTimes.pts)
		return 0;
	clock = m_clock.pts;
	start = m_startTimes.pts;
	if (m_startTimes.timescale == m_clock.timescale && m_startTimes.ptsBits == m_clock.ptsBits) {
		if (m_startTimes.timescale == 0)
			return 0;
		difference = clock - start;
		if (clock < start)
			difference = 2 * (1ULL << (m_startTimes.ptsBits - 1)) + clock - start;
		return difference * 1000000 / m_startTimes.timescale;
	}
	/* the times in milliseconds: Sony's build answers this case in those */
	if (m_startTimes.timescale == 0 || m_clock.timescale == 0)
		return 0;
	startMs = beAvsyncConvertTime(start, m_startTimes.timescale, 1000);
	clockMs = beAvsyncConvertTime(clock, m_clock.timescale, 1000);
	wrapMs = beAvsyncConvertTime(1ULL << (m_clock.ptsBits - 1), m_clock.timescale, 1000);
	if (clockMs < startMs)
		return 2 * wrapMs + clockMs - startMs;
	return clockMs - startMs;
}

/*
 * The clock at real time now: m_clock moved on at the play speed since m_clockBase. Playing
 * backwards, it stops at the start times. All its times invalid while the clock is unset.
 */
static inline void beAvsyncGetClock(BeAvsync *sync, SceUInt64 now, BeAuTimes *clock)
{
	SceUInt64 elapsed;
	SceUInt64 mask;
	SceUInt64 pts;
	bool before;

	if (sync->m_clock.invalidTime == sync->m_clock.pts) {
		clock->pts = -1;
		clock->dts = -1;
		clock->invalidTime = -1;
		return;
	}
	elapsed = (now - sync->m_clockBase) * sync->m_clock.timescale / 1000000;
	mask = beAvsyncTimeMask(sync->m_clock.ptsBits);
	g_beClibMemcpy(clock, &sync->m_clock, sizeof(BeAuTimes));
	if (sync->m_speed < 0) {
		if (g_beClibAbs(sync->m_speed) * elapsed / 100 <= clock->pts)
			pts = clock->pts - g_beClibAbs(sync->m_speed) * elapsed / 100;
		else
			pts = mask - (g_beClibAbs(sync->m_speed) * elapsed / 100 - clock->pts) + 1;
	} else {
		pts = clock->pts + elapsed * sync->m_speed / 100;
	}
	clock->pts = mask & pts;
	if (sync->m_speed < 0 && sync->m_startTimes.invalidTime != sync->m_startTimes.pts) {
		if (clock->timescale == sync->m_startTimes.timescale && clock->timescale != 0 &&
		    clock->ptsBits == sync->m_startTimes.ptsBits)
			before = clock->pts < sync->m_startTimes.pts;
		else
			before = beAvsyncConvertTime(clock->pts, clock->timescale, 1000000) <
				 beAvsyncConvertTime(sync->m_startTimes.pts, sync->m_startTimes.timescale,
						     1000000);
		if (before)
			g_beClibMemcpy(clock, &sync->m_clock, sizeof(BeAuTimes));
	}
}

/* Takes the frames that arrived at element's input port into its list. */
static inline void beAvsyncPullFrames(BeAvsyncElement *element)
{
	BePayload *payload = 0;

	element->m_inPort->Fetch();
	if (!element->m_inPort->m_paused)
		element->m_inPort->Pull(&payload, 0);
	while (payload != 0) {
		element->m_payloads.PushBack(payload);
		element->m_inPort->Fetch();
		payload = 0;
		if (!element->m_inPort->m_paused)
			element->m_inPort->Pull(&payload, 0);
	}
}

/* Drops element's frames up to the first that carries an AU descriptor, which becomes current. */
static inline void beAvsyncTakeFirstAu(BeAvsyncElement *element)
{
	BePayload *current = element->m_current;

	if (current != 0 &&
	    (current->m_links == 0 || current->m_links->FindByKind(BE_DESC_KIND_AU) == 0)) {
		delete element->m_current;
		element->m_current = 0;
	}
	if (element->m_current != 0)
		return;
	element->m_current = element->m_payloads.PopFront();
	while (element->m_current != 0) {
		if (element->m_current->m_links != 0 &&
		    element->m_current->m_links->FindByKind(BE_DESC_KIND_AU) != 0)
			break;
		if (element->m_current != 0) {
			delete element->m_current;
			element->m_current = 0;
		}
		element->m_current = element->m_payloads.PopFront();
	}
}

/* Moves element's times on to its current AU's, or by a frame when the AU carries none. */
static inline void beAvsyncAdvanceTimes(BeAvsyncElement *element, SceUInt64 mask)
{
	BeAuDesc *au;

	if (element->m_current->m_links != 0 &&
	    element->m_current->m_links->FindByKind(BE_DESC_KIND_AU) != 0 &&
	    element->m_current->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc != 0) {
		au = static_cast<BeAuDesc *>(
			element->m_current->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
		if (au->m_data.times.invalidTime == au->m_data.times.pts)
			element->m_times.pts = mask & (element->m_times.pts + element->m_frameDuration);
		else
			g_beClibMemcpy(&element->m_times, &au->m_data.times, sizeof(BeAuTimes));
	} else {
		element->m_times.pts = mask & (element->m_times.pts + element->m_frameDuration);
	}
}

/* Drops element's current frame for the next one in its list. */
static inline void beAvsyncTakeNext(BeAvsyncElement *element, SceUInt64 mask)
{
	if (element->m_current != 0) {
		delete element->m_current;
		element->m_current = 0;
	}
	element->m_current = element->m_payloads.PopFront();
	element->m_sequenceState = BE_AVSYNC_SEQUENCE_NONE;
	beAvsyncAdvanceTimes(element, mask);
}

/* Sends a payload sharing the data of element's current frame out through its output port. */
static inline bool beAvsyncSendCurrent(BeAvsyncElement *element, BeComponentDescRegistry *registry)
{
	BePayload *current = element->m_current;
	BeComponentLink *links;
	BePayload *payload;

	links = registry->Duplicate(current->m_links);
	payload = new BePayload;
	if (payload == 0 || !payload->Set(current->m_data, current->m_size, BE_PAYLOAD_FLAG_BORROWED,
					  current->m_tag, links, 0)) {
		registry->Release(links);
		if (payload != 0)
			delete payload;
		return false;
	}
	payload->m_length = current->m_size;
	if (element->m_outPort->Push(payload, 0))
		return true;
	delete payload;
	return false;
}

/*
 * Starts every stream at element's first AU: it gives the start times, and the clock when
 * none is set.
 */
static inline void beAvsyncStart(BeAvsync *sync, BeAvsyncElement *element, int selected,
				 SceUInt64 now, bool video)
{
	BeAuDesc *au;
	int index;

	au = static_cast<BeAuDesc *>(element->m_current->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
	if (sync->m_startTimes.invalidTime == sync->m_startTimes.pts &&
	    sync->m_startTimes.invalidTime == sync->m_startTimes.dts &&
	    au->m_data.times.invalidTime != au->m_data.times.pts)
		g_beClibMemcpy(&sync->m_startTimes, &au->m_data.times, sizeof(BeAuTimes));
	g_beClibMemcpy(&element->m_times, &au->m_data.times, sizeof(BeAuTimes));
	element->m_lastTime = now;
	element->m_started = true;
	if (video) {
		sync->m_referencePts = element->m_times.pts;
		sync->m_referenceTime = now;
	}
	if (sync->m_clock.invalidTime == sync->m_clock.pts) {
		g_beClibMemcpy(&sync->m_clock, &au->m_data.times, sizeof(BeAuTimes));
		sync->m_clockBase = video ? now : 0;
	}
	sync->m_flags |= BE_AVSYNC_STARTED;
	for (index = 0; index < sync->m_elements.Count(); index++) {
		if (sync->m_elements.Get(index) != 0 && index != selected) {
			sync->m_elements.Get(index)->m_started = true;
			g_beClibMemcpy(&sync->m_elements.Get(index)->m_times, &element->m_times,
				       sizeof(BeAuTimes));
			sync->m_elements.Get(index)->m_lastTime = now;
		}
	}
	sync->m_masterIndex = selected;
}

bool BeAvsync::SyncAudio(BeAvsyncAudioRequest *request)
{
	BeAvsyncElement *master;
	BeAvsyncElement *element;
	BeComponentDescRegistry *registry;
	BeAuDesc *au;
	BeAuTimes clock;
	SceUInt64 now;
	SceUInt64 mask;
	SceUInt64 due;
	SceUInt64 clockPts;
	bool waiting;
	bool result;
	int selected;
	int index;

	if (request->playedTime != 0)
		*request->playedTime = 0;
	request->ready = false;
	m_mutex->Lock();
	master = 0;
	if (m_masterIndex >= 0 && m_masterIndex < m_elements.Count())
		master = m_elements.Get(m_masterIndex);
	now = m_rtc->GetTime();
	beAvsyncGetClock(this, now, &clock);
	selected = -1;
	for (index = 0; index < m_elements.Count(); index++) {
		element = m_elements.Get(index);
		if (element == 0)
			continue;
		if (beStreamKindIsDemux(element->m_streamKind) && request->streamId != 0 &&
		    element->m_streamId != request->streamId)
			element->m_streamId = request->streamId;
		if (element->m_streamId == request->streamId)
			selected = index;
		UpdateSequence();
		if (element->m_sequenceState == BE_AVSYNC_SEQUENCE_CHANGED)
			element->m_sequenceState = BE_AVSYNC_SEQUENCE_NONE;
		if (element->m_inPort == 0)
			continue;
		beAvsyncPullFrames(element);
		if (element->m_payloads.Count() <= 0 || element->m_readyNotified ||
		    element->m_current != 0)
			continue;
		beAvsyncTakeFirstAu(element);
		if (element->m_current == 0)
			continue;
		au = static_cast<BeAuDesc *>(
			element->m_current->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
		if (au != 0) {
			element->m_streamKind = au->m_data.streamKind;
			element->m_streamId = au->m_data.streamId;
			if (element->m_streamId == request->streamId)
				selected = index;
		}
		beAvsyncSetFrameDuration(element, au);
		m_mutex->Unlock();
		SendReady(element, false);
		m_mutex->Lock();
	}
	result = false;
	registry = g_beComponentDescRegistry;
	if (selected != -1 && registry != 0) {
		element = m_elements.Get(selected);
		if (element->m_enabled && beStreamKindIsDemux(element->m_streamKind) &&
		    element->m_outPort != 0) {
			if (element->m_started || !(m_flags & BE_AVSYNC_CLOCK_RUNNING)) {
				if (!element->m_started) {
					/* waiting for the clock */
				} else if (m_flags & BE_AVSYNC_CLOCK_RUNNING) {
					if (master != 0) {
						if (element->m_current == 0)
							element->m_current = element->m_payloads.PopFront();
						if (element->m_current != 0) {
							mask = beAvsyncTimeMask(element->m_times.ptsBits);
							waiting = false;
							if (HasSequence(element->m_payloads.Front())) {
								UpdateSequence();
								waiting = element->m_sequenceState ==
									  BE_AVSYNC_SEQUENCE_WAITING;
							}
							if (!waiting && element->m_payloads.Front() != 0) {
								beAvsyncTakeNext(element, mask);
								element->m_lastTime = now;
								m_masterIndex = selected;
								g_beClibMemcpy(&m_clock, &element->m_times,
									       sizeof(BeAuTimes));
								m_clockBase = now;
								result = beAvsyncSendCurrent(element, registry);
							}
						}
					}
				} else if (element->m_current != 0) {
					element->m_lastTime = now;
					result = beAvsyncSendCurrent(element, registry);
				}
			} else if (master == 0) {
				beAvsyncTakeFirstAu(element);
				if (element->m_current != 0) {
					beAvsyncStart(this, element, selected, now, false);
					result = beAvsyncSendCurrent(element, registry);
				}
			}
			if (result && request->playedTime != 0)
				*request->playedTime = GetPlayedTime();
		} else if ((m_flags & BE_AVSYNC_CLOCK_RUNNING) && master != 0 &&
			   element->m_current != 0 && element->m_started) {
			/* a stream nobody plays: drop its frames as the clock passes them */
			mask = beAvsyncTimeMask(element->m_times.ptsBits);
			due = mask & (element->m_times.pts + (element->m_frameDuration >> 1));
			if (clock.timescale == 0 || (clock.timescale == element->m_times.timescale &&
						     clock.ptsBits == element->m_times.ptsBits))
				clockPts = clock.pts;
			else
				clockPts = mask & beAvsyncConvertTime(
					beAvsyncConvertTime(clock.pts, clock.timescale, 1000000), 1000000,
					element->m_times.timescale);
			if (due < clockPts) {
				if (!HasSequence(element->m_payloads.Front()) ||
				    (UpdateSequence(),
				     element->m_sequenceState != BE_AVSYNC_SEQUENCE_WAITING)) {
					if (element->m_payloads.Front() != 0)
						beAvsyncTakeNext(element, mask);
				}
				element->m_lastTime = now;
			}
		}
	}
	m_mutex->Unlock();
	return result;
}

/* Whether a frame due at due is past clockPts in the play direction. */
static inline bool beAvsyncIsLate(int speed, SceUInt64 due, SceUInt64 clockPts)
{
	return (speed >= 0 && due < clockPts) || (speed < 0 && due >= clockPts);
}

/* time moved on, or back for a negative speed, by the real microseconds elapsed */
static inline SceUInt64 beAvsyncMoveTime(SceUInt64 time, int speed, SceUInt64 elapsed,
					 SceUInt32 timescale, SceUInt64 mask)
{
	if (speed < 0)
		return mask & (time - elapsed * timescale * g_beClibAbs(speed) / 1000000 / 100);
	return mask & (time + elapsed * timescale * g_beClibAbs(speed) / 1000000 / 100);
}

bool BeAvsync::SyncVideo(BeAvsyncVideoRequest *request)
{
	BeAvsyncElement *audio;
	BeAvsyncElement *element;
	BeComponentDescRegistry *registry;
	BePayload *held;
	BeAuDesc *au;
	BeAuTimes clock;
	SceUInt64 now;
	SceUInt64 time;
	SceUInt64 mask;
	SceUInt64 due;
	SceUInt64 clockPts;
	bool newFrame;
	bool pushed;
	bool waited;
	bool result;
	int selected;
	int index;

	if (request->playedTime != 0)
		*request->playedTime = 0;
	request->state = BE_AVSYNC_VIDEO_WAIT;
	m_mutex->Lock();
	audio = 0;
	for (index = 0; index < m_elements.Count(); index++) {
		if (beStreamKindIsDemux(m_elements.Get(index)->m_streamKind)) {
			audio = m_elements.Get(index);
			if (audio != 0 && audio->m_sequenceState != BE_AVSYNC_SEQUENCE_NONE &&
			    m_masterIndex == -1) {
				m_mutex->Unlock();
				return false;
			}
			break;
		}
	}
	if (audio == 0 && m_masterIndex >= 0 && m_masterIndex < m_elements.Count())
		audio = m_elements.Get(m_masterIndex);
	now = m_rtc->GetTime();
	beAvsyncGetClock(this, now, &clock);
	selected = -1;
	newFrame = false;
	for (index = 0; index < m_elements.Count(); index++) {
		element = m_elements.Get(index);
		if (element == 0)
			continue;
		if (beStreamKindIsSource(element->m_streamKind) && request->streamId != 0 &&
		    element->m_streamId != request->streamId)
			element->m_streamId = request->streamId;
		if (element->m_streamId == request->streamId)
			selected = index;
		UpdateSequence();
		if (element->m_sequenceState == BE_AVSYNC_SEQUENCE_CHANGED) {
			if (m_elements.Count() != 1) {
				m_mutex->Unlock();
				return false;
			}
			element->m_sequenceState = BE_AVSYNC_SEQUENCE_NONE;
		}
		if (element->m_inPort == 0)
			continue;
		beAvsyncPullFrames(element);
		if (element->m_payloads.Count() <= 0 || element->m_readyNotified ||
		    element->m_current != 0)
			continue;
		beAvsyncTakeFirstAu(element);
		if (element->m_current == 0)
			continue;
		au = static_cast<BeAuDesc *>(
			element->m_current->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
		if (au != 0) {
			element->m_streamKind = au->m_data.streamKind;
			element->m_streamId = au->m_data.streamId;
			if (element->m_streamId == request->streamId)
				selected = index;
		}
		if (beAvsyncSetFrameDuration(element, au))
			newFrame = true;
		m_mutex->Unlock();
		SendReady(element, false);
		m_mutex->Lock();
	}
	result = false;
	registry = g_beComponentDescRegistry;
	if (selected != -1 && registry != 0) {
		element = m_elements.Get(selected);
		if (element->m_enabled && beStreamKindIsSource(element->m_streamKind) &&
		    element->m_outPort != 0) {
			if (element->m_started || !(m_flags & BE_AVSYNC_CLOCK_RUNNING)) {
				if (!element->m_started) {
					/* waiting for the clock */
				} else if (!(m_flags & BE_AVSYNC_CLOCK_RUNNING)) {
					if (element->m_current != 0) {
						element->m_lastTime = now;
						m_clockBase = now;
						result = beAvsyncSendCurrent(element, registry);
					}
				} else if (audio != 0) {
					if (element->m_current == 0)
						element->m_current = element->m_payloads.PopFront();
					if (element->m_current != 0) {
						pushed = false;
						waited = false;
						mask = beAvsyncTimeMask(element->m_times.ptsBits);
						due = mask & (element->m_times.pts + (element->m_frameDuration >> 1));
						if (clock.timescale == element->m_times.timescale &&
						    clock.ptsBits == element->m_times.ptsBits)
							clockPts = clock.pts;
						else if (clock.timescale != 0)
							clockPts = mask & beAvsyncConvertTime(
								beAvsyncConvertTime(clock.pts, clock.timescale,
										    1000000),
								1000000, element->m_times.timescale);
						else
							clockPts = clock.pts;
						if (newFrame) {
							beAvsyncAdvanceTimes(element, mask);
							element->m_lastTime = now;
							if (m_masterIndex == -1)
								m_masterIndex = selected;
							g_beClibMemcpy(&m_clock, &clock, sizeof(BeAuTimes));
							m_clockBase = now;
							pushed = true;
						} else {
							/* drop the frames the clock passed, waiting once for the next */
							held = 0;
							if (beAvsyncIsLate(m_speed, due, clockPts)) {
								held = element->m_current;
								element->m_current = 0;
							}
							while (beAvsyncIsLate(m_speed, due, clockPts)) {
								if (HasSequence(element->m_payloads.Front())) {
									UpdateSequence();
									if (element->m_sequenceState ==
									    BE_AVSYNC_SEQUENCE_WAITING)
										break;
								}
								if (element->m_payloads.Front() != 0) {
									beAvsyncTakeNext(element, mask);
									element->m_lastTime = now;
									if (m_masterIndex == -1)
										m_masterIndex = selected;
									g_beClibMemcpy(&m_clock, &clock,
										       sizeof(BeAuTimes));
									m_clockBase = now;
									pushed = true;
									due = mask & (element->m_times.pts +
										      (element->m_frameDuration >> 1));
									continue;
								}
								if (waited) {
									request->state = BE_AVSYNC_VIDEO_LATE;
									break;
								}
								beOsSleepMs(5);
								time = m_rtc->GetTime();
								if (m_speed >= 0 || clock.pts != m_startTimes.pts ||
								    clock.timescale != m_startTimes.timescale) {
									clockPts = beAvsyncMoveTime(
										clockPts, m_speed, time - now,
										element->m_times.timescale, mask);
									clock.pts = beAvsyncMoveTime(
										clock.pts, m_speed, time - now,
										m_clock.timescale,
										beAvsyncTimeMask(m_clock.ptsBits));
								}
								waited = true;
								now = time;
							}
							if (element->m_current != 0) {
								if (held != 0)
									delete held;
							} else {
								element->m_current = held;
							}
						}
						if (pushed) {
							if (!waited) {
								request->state = BE_AVSYNC_VIDEO_SHOW;
								m_masterIndex = selected;
							}
							result = beAvsyncSendCurrent(element, registry);
						}
					}
				}
			} else if (audio == 0) {
				beAvsyncTakeFirstAu(element);
				if (element->m_current != 0) {
					beAvsyncStart(this, element, selected, now, true);
					result = beAvsyncSendCurrent(element, registry);
				}
			}
			if (result && request->playedTime != 0)
				*request->playedTime = GetPlayedTime();
		} else if ((m_flags & BE_AVSYNC_CLOCK_RUNNING) && audio != 0 &&
			   element->m_current != 0 && element->m_started) {
			/* a stream nobody shows: drop its frames as the clock passes them */
			mask = beAvsyncTimeMask(element->m_times.ptsBits);
			due = mask & (element->m_times.pts + (element->m_frameDuration >> 1));
			if (clock.timescale == 0 || (clock.timescale == element->m_times.timescale &&
						     clock.ptsBits == element->m_times.ptsBits))
				clockPts = clock.pts;
			else
				clockPts = mask & beAvsyncConvertTime(
					beAvsyncConvertTime(clock.pts, clock.timescale, 1000000), 1000000,
					element->m_times.timescale);
			if (beAvsyncIsLate(m_speed, due, clockPts)) {
				if (!HasSequence(element->m_payloads.Front()) ||
				    (UpdateSequence(),
				     element->m_sequenceState != BE_AVSYNC_SEQUENCE_WAITING)) {
					if (element->m_payloads.Front() != 0)
						beAvsyncTakeNext(element, mask);
				}
				element->m_lastTime = now;
			}
		}
	}
	m_mutex->Unlock();
	return result;
}

bool BeAvsync::HandleMessage(BeMessage *message, BePortBase *port)
{
	BeAvsyncOptionMessage *option;
	BeAvsyncClockMessage *clockMessage;
	BeAvsyncReadyMessage *ready;
	BeAvsyncPortMessage *portMessage;
	BeAvsyncStreamQuery *query;
	BeAvsyncElement *element;
	BeAvsyncElement *found;
	SceUInt64 now;
	bool hasTime;
	bool result;
	int index;

	if (message == 0 || m_mutex == 0 || !(m_flags & BE_AVSYNC_PLAYING) ||
	    (m_flags & BE_AVSYNC_FLUSHING))
		return false;
	result = true;
	switch (message->GetId()) {
	case BE_AVSYNC_MESSAGE_SET_OPTION:
		option = static_cast<BeAvsyncOptionMessage *>(message);
		m_mutex->Lock();
		m_option = option->m_option.flag;
		m_optionValue = option->m_option.value;
		m_mutex->Unlock();
		break;
	case BE_AVSYNC_MESSAGE_SET_CLOCK:
		clockMessage = static_cast<BeAvsyncClockMessage *>(message);
		if (m_rtc == 0) {
			result = false;
			break;
		}
		hasTime = clockMessage->m_clock.times.invalidTime != clockMessage->m_clock.times.pts;
		now = m_rtc->GetTime();
		m_mutex->Lock();
		if (m_startTimes.invalidTime == m_startTimes.pts) {
			result = false;
		} else {
			m_flags |= BE_AVSYNC_CLOCK_RUNNING;
			if (clockMessage->m_clock.times.invalidTime == clockMessage->m_clock.times.pts) {
				m_referencePts = 0;
				m_referenceTime = 0;
				beAvsyncResetClock(&m_clock);
			} else {
				m_referencePts = clockMessage->m_clock.times.pts;
				m_referenceTime = now;
				g_beClibMemcpy(&m_clock, &clockMessage->m_clock.times, sizeof(BeAuTimes));
			}
			m_clockBase = now;
			m_masterIndex = -1;
			for (index = 0; index < m_elements.Count(); index++) {
				element = m_elements.Get(index);
				if (element == 0)
					continue;
				g_beClibMemcpy(&element->m_times, &clockMessage->m_clock.times,
					       sizeof(BeAuTimes));
				element->m_lastTime = now;
				/* Sony's build asks the hook about each audio stream and keeps no answer */
				if (hasTime)
					beStreamKindIsDemux(element->m_streamKind);
			}
		}
		m_mutex->Unlock();
		break;
	case BE_AVSYNC_MESSAGE_SYNC_VIDEO:
		result = SyncVideo(&static_cast<BeAvsyncVideoMessage *>(message)->m_request);
		break;
	case BE_AVSYNC_MESSAGE_SYNC_AUDIO:
		result = SyncAudio(&static_cast<BeAvsyncAudioMessage *>(message)->m_request);
		break;
	case BE_AVSYNC_MESSAGE_NOTIFY_READY:
		ready = static_cast<BeAvsyncReadyMessage *>(message);
		m_mutex->Lock();
		found = 0;
		for (index = 0; index < m_elements.Count(); index++) {
			if (m_elements.Get(index) != 0 &&
			    m_elements.Get(index)->m_streamKind == ready->m_request.streamKind &&
			    m_elements.Get(index)->m_streamId == ready->m_request.streamId &&
			    m_elements.Get(index)->m_outPort == 0) {
				found = m_elements.Get(index);
				break;
			}
		}
		m_mutex->Unlock();
		result = SendReady(found, ready->m_request.force != 0);
		break;
	case BE_AVSYNC_MESSAGE_ENABLE:
	case BE_AVSYNC_MESSAGE_DISABLE:
		portMessage = static_cast<BeAvsyncPortMessage *>(message);
		m_mutex->Lock();
		for (index = 0; index < m_elements.Count(); index++) {
			if (m_elements.Get(index) != 0 &&
			    m_elements.Get(index)->m_outPort == portMessage->m_request.port)
				break;
		}
		if (index < m_elements.Count())
			m_elements.Get(index)->m_enabled =
				message->GetId() == BE_AVSYNC_MESSAGE_ENABLE;
		else
			result = false;
		m_mutex->Unlock();
		break;
	case BE_AVSYNC_MESSAGE_GET_START_TIMES:
		clockMessage = static_cast<BeAvsyncClockMessage *>(message);
		if (m_startTimes.invalidTime == m_startTimes.pts)
			result = false;
		else
			g_beClibMemcpy(&clockMessage->m_clock.times, &m_startTimes, sizeof(BeAuTimes));
		break;
	case BE_AVSYNC_MESSAGE_GET_CLOCK:
		clockMessage = static_cast<BeAvsyncClockMessage *>(message);
		if (m_clock.invalidTime == m_clock.pts) {
			result = false;
		} else {
			g_beClibMemcpy(&clockMessage->m_clock.times, &m_clock, sizeof(BeAuTimes));
			clockMessage->m_clock.realTime = m_clockBase;
		}
		break;
	case BE_AVSYNC_MESSAGE_GET_STREAM_TIMES:
		query = &static_cast<BeAvsyncStreamQueryMessage *>(message)->m_query;
		found = 0;
		for (index = 0; index < m_elements.Count(); index++) {
			element = m_elements.Get(index);
			if (element == 0)
				continue;
			if (query->streamKind == BE_AVSYNC_QUERY_ANY_VIDEO) {
				if (!beStreamKindIsSource(element->m_streamKind))
					continue;
			} else if (query->streamKind == BE_AVSYNC_QUERY_ANY_AUDIO) {
				if (!beStreamKindIsDemux(element->m_streamKind))
					continue;
			} else if (element->m_streamKind != query->streamKind && query->streamKind != -1) {
				continue;
			}
			if (query->streamId == -1) {
				if (element->m_enabled &&
				    (query->streamKind == BE_AVSYNC_QUERY_ANY_VIDEO ||
				     query->streamKind == BE_AVSYNC_QUERY_ANY_AUDIO ||
				     element->m_streamKind == query->streamKind)) {
					found = element;
					break;
				}
			} else if (query->streamId == element->m_streamId) {
				found = element;
				break;
			}
		}
		if (found == 0) {
			result = false;
		} else {
			query->streamKind = found->m_streamKind;
			query->streamId = found->m_streamId;
			g_beClibMemcpy(&query->times, &found->m_times, sizeof(BeAuTimes));
			query->lastTime = found->m_lastTime;
		}
		break;
	default:
		break;
	}
	return result;
}

bool BeAvsync::GetTimesAt(SceUInt32 timeMs, BeAuTimes *times)
{
	SceUInt64 offset;
	SceUInt64 mask;

	if (m_startTimes.invalidTime == m_startTimes.pts)
		return false;
	if (m_startTimes.timescale == 0)
		return false;
	if (m_startTimes.ptsBits == 0 || m_startTimes.ptsBits > 64)
		return false;
	offset = (SceUInt64)m_startTimes.timescale * timeMs / 1000;
	mask = beAvsyncTimeMask(m_startTimes.ptsBits);
	g_beClibMemcpy(times, &m_startTimes, sizeof(BeAuTimes));
	times->pts = (times->pts + offset) & mask;
	times->dts = (times->dts + offset) & mask;
	return true;
}

/* Drops every frame element holds or has waiting at its ports. */
static inline void beAvsyncElementClear(BeAvsyncElement *element)
{
	element->m_sequenceState = BE_AVSYNC_SEQUENCE_NONE;
	element->m_payloads.Clear();
	if (element->m_inPort != 0)
		element->m_inPort->DropPayload();
	if (element->m_outPort != 0)
		element->m_outPort->DropPayload();
}

bool BeAvsync::HandleCommand(BeMessage *message)
{
	BeSeekRequest *seek;
	BeAvsyncElement *element;
	BeAuTimes seekTimes;
	SceUInt64 now;
	SceUInt64 pts;
	SceUInt64 mask;
	bool playing;
	bool seekValid;
	bool valid;
	bool result;
	int timeMs;
	int index;

	if (message == 0 || m_mutex == 0 || !(m_flags & BE_AVSYNC_OPEN))
		return false;
	playing = (m_flags & BE_AVSYNC_PLAYING) != 0;
	seekValid = false;
	valid = true;
	result = true;
	switch (message->GetId()) {
	case BE_COMMAND_PLAY:
		if (!playing) {
			m_mutex->Lock();
			m_flags |= BE_AVSYNC_PLAYING;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_PAUSE:
		if (playing) {
			m_mutex->Lock();
			m_flags &= ~BE_AVSYNC_PLAYING;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_PREPARE:
		if (playing) {
			m_mutex->Lock();
			m_flags &= ~BE_AVSYNC_CLOCK_RUNNING;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_DISCARD:
		if (!playing)
			break;
		m_mutex->Lock();
		m_flags |= BE_AVSYNC_CLOCK_RUNNING;
		for (index = 0; index < m_elements.Count(); index++) {
			element = m_elements.Get(index);
			if (element == 0)
				continue;
			if (m_rtc != 0)
				element->m_lastTime = m_rtc->GetTime();
			if (beStreamKindIsSource(element->m_streamKind)) {
				m_referencePts = element->m_times.pts;
				if (m_rtc != 0)
					m_referenceTime = element->m_lastTime;
			}
		}
		m_mutex->Unlock();
		break;
	case BE_COMMAND_FLUSH:
		if (!playing)
			break;
		m_mutex->Lock();
		m_flags |= BE_AVSYNC_FLUSHING;
		for (index = 0; index < m_elements.Count(); index++) {
			element = m_elements.Get(index);
			if (element == 0)
				continue;
			beAvsyncElementClear(element);
			if (beStreamKindIsDemux(element->m_streamKind) && element->m_current != 0) {
				delete element->m_current;
				element->m_current = 0;
			}
		}
		m_mutex->Unlock();
		break;
	case BE_COMMAND_SEEK:
		if (!playing)
			break;
		m_mutex->Lock();
		seek = &static_cast<BeSeekMessage *>(message)->m_seek;
		do {
			if (seek->fields & BE_SEEK_HAS_TIME) {
				if (!(m_flags & BE_AVSYNC_STARTED) || seek->timeMs < 0)
					valid = false;
				else
					seekValid = GetTimesAt(seek->timeMs, &seekTimes);
			}
			if (seek->fields & BE_SEEK_HAS_OTHER) {
				if (seekValid == true) {
					/* a time and an offset together */
					seekValid = false;
					result = false;
					break;
				}
				if (!(m_flags & BE_AVSYNC_STARTED)) {
					valid = false;
				} else if (m_masterIndex >= 0) {
					if (m_elements.Get(m_masterIndex) == 0) {
						valid = false;
					} else {
						timeMs = (int)(GetPlayedTime() / 1000) + seek->offsetMs;
						if (timeMs < 0)
							timeMs = 0;
						seekValid = GetTimesAt(timeMs, &seekTimes);
					}
				}
			}
			if (valid) {
				if (seek->fields & BE_SEEK_HAS_MODE)
					m_speed = seek->mode;
				if (seek->fields & BE_SEEK_MARK)
					m_flags |= BE_AVSYNC_SEEK_MARK;
				else
					m_flags &= ~BE_AVSYNC_SEEK_MARK;
			}
			result = valid;
			if (seekValid) {
				m_flags |= BE_AVSYNC_FLUSHING;
				for (index = 0; index < m_elements.Count(); index++) {
					element = m_elements.Get(index);
					if (element != 0)
						beAvsyncElementClear(element);
				}
			}
		} while (0);
		m_mutex->Unlock();
		break;
	default:
		break;
	}
	for (index = 0; index < m_elements.Count(); index++) {
		if (result && m_elements.Get(index) != 0 && m_elements.Get(index)->m_outPort != 0 &&
		    m_elements.Get(index)->m_outPort->m_peer != 0)
			result = BePortBase::SendThrough(m_elements.Get(index)->m_outPort,
							 message->AddRef());
	}
	switch (message->GetId()) {
	case BE_COMMAND_PAUSE:
		if (m_flags != BE_AVSYNC_OPEN) {
			m_mutex->Lock();
			m_masterIndex = -1;
			m_flags = BE_AVSYNC_OPEN;
			m_optionValue = -1;
			m_speed = BE_AVSYNC_SPEED_NORMAL;
			beAvsyncResetTimes(&m_startTimes);
			beAvsyncResetClock(&m_clock);
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_DISCARD:
		if (m_rtc != 0)
			m_clockBase = m_rtc->GetTime();
		break;
	case BE_COMMAND_FLUSH:
		if (m_flags & BE_AVSYNC_PLAYING) {
			m_mutex->Lock();
			m_flags &= ~BE_AVSYNC_FLUSHING;
			m_mutex->Unlock();
		}
		break;
	case BE_COMMAND_SEEK:
		if (!(m_flags & BE_AVSYNC_PLAYING))
			break;
		now = 0;
		if (m_rtc != 0)
			now = m_rtc->GetTime();
		if (seekValid) {
			m_mutex->Lock();
			if (m_masterIndex >= 0 && m_masterIndex < m_elements.Count()) {
				/* every stream and the clock to the seek times, each in its timescale */
				for (index = 0; index < m_elements.Count(); index++) {
					element = m_elements.Get(index);
					if (seekTimes.timescale == element->m_times.timescale &&
					    seekTimes.ptsBits == element->m_times.ptsBits) {
						g_beClibMemcpy(&element->m_times, &seekTimes, sizeof(BeAuTimes));
					} else if (seekTimes.timescale != 0) {
						pts = beAvsyncConvertTime(seekTimes.pts, seekTimes.timescale,
									  element->m_times.timescale);
						element->m_times.pts = pts;
						if (seekTimes.invalidTime != seekTimes.dts)
							element->m_times.dts = beAvsyncConvertTime(
								seekTimes.dts, seekTimes.timescale,
								element->m_times.timescale);
						mask = beAvsyncTimeMask(element->m_times.ptsBits);
						element->m_times.pts = pts & mask;
						if (element->m_times.invalidTime != element->m_times.dts)
							element->m_times.dts = mask & element->m_times.dts;
					}
					element->m_lastTime = now;
				}
				if (m_clock.invalidTime != m_clock.pts) {
					mask = beAvsyncTimeMask(m_clock.ptsBits);
					m_clock.pts = mask & beAvsyncConvertTime(seekTimes.pts,
										 seekTimes.timescale,
										 m_clock.timescale);
					if (seekTimes.invalidTime != seekTimes.dts)
						m_clock.dts = beAvsyncConvertTime(seekTimes.dts,
										  seekTimes.timescale,
										  m_clock.timescale) & mask;
				}
			}
			for (index = 0; index < m_elements.Count(); index++) {
				element = m_elements.Get(index);
				if (element == 0)
					continue;
				beAvsyncElementClear(element);
				if (element->m_current != 0) {
					delete element->m_current;
					element->m_current = 0;
				}
				if (m_speed == BE_AVSYNC_SPEED_NORMAL)
					element->m_started = false;
				else if (m_elements.Count() == 1)
					element->m_started = false;
			}
			m_optionValue = -1;
			m_masterIndex = -1;
			m_flags &= ~BE_AVSYNC_FLUSHING;
			m_mutex->Unlock();
		}
		if (static_cast<BeSeekMessage *>(message)->m_seek.fields & BE_SEEK_HAS_MODE) {
			m_mutex->Lock();
			if (m_masterIndex >= 0 && m_masterIndex < m_elements.Count()) {
				for (index = 0; index < m_elements.Count(); index++)
					m_elements.Get(index)->m_lastTime = now;
			}
			m_mutex->Unlock();
		}
		m_clockBase = now;
		break;
	default:
		break;
	}
	return result;
}

static BeAvComponent *beAvsyncCreate(int kind, BePropertySet *properties)
{
	if (g_beAvsyncCapabilities != 0 && kind == BE_KIND_AVSYNC &&
	    g_beAvsyncCapabilities->AcceptsAll(properties))
		return new BeAvsync;
	return 0;
}

BeAvsyncInPort::~BeAvsyncInPort()
{
	Close();
}

BeAvsyncOutPort::~BeAvsyncOutPort()
{
	Close();
}

BeAvsyncProperty::BeAvsyncProperty()
{
	BePropertyValue value;

	m_name = "sync";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	value.type = BE_PROPERTY_TYPE_UINT64;
	value.value.uint64Value = BE_AVSYNC_ID;
	BeProperty::Set("sync", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncRtcProperty::BeAvsyncRtcProperty()
{
	m_name = "sync-rtc";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

/* A clock is passed by pointer alone: the value carries no bytes, only the pointer. */
bool BeAvsyncRtcProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_BINARY)
		return false;
	if (m_values.Get(0)->type != other->GetValue(0)->type)
		return false;
	if (m_values.Get(0)->value.binary.size != 0)
		return false;
	return m_values.Get(0)->value.binary.size == other->GetValue(0)->value.binary.size;
}

bool BeAvsyncRtcProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("sync-rtc", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeAvsyncRtcProperty::Set(BeRtc *rtc)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = rtc;
	return BeProperty::Set("sync-rtc", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncElemIdProperty::BeAvsyncElemIdProperty()
{
	m_name = "sync-elemid";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvsyncElemIdProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("sync-elemid", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAvsyncElemIdProperty::Set(int id)
{
	BePropertyValue value;

	value.value.int32Value = id;
	value.type = BE_PROPERTY_TYPE_INT32;
	return BeProperty::Set("sync-elemid", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncElemKindProperty::BeAvsyncElemKindProperty()
{
	m_name = "sync-elemkind";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvsyncElemKindProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = 0;
	return BeProperty::Set("sync-elemkind", BE_PROPERTY_KIND_MIN, &value, 1);
}

bool BeAvsyncElemKindProperty::Set(int kind)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = kind;
	switch (kind) {
	/* the stream kinds built into the player */
	case 1:
	case 2:
		break;
	case 3:
	case 4:
		break;
	case 10001:
	case 10002:
		break;
	case 10003:
	case 10004:
		break;
	case 10005:
	case 10006:
		break;
	case 10007:
	case 10008:
		break;
	case 10009:
	case 10010:
		break;
	case 10011:
		break;
	case 20000:
	case 20001:
	case 20002:
		break;
	case 30000:
	case 30001:
		break;
	default:
		if (g_beIsKnownStreamKind == 0 || !g_beIsKnownStreamKind(kind))
			return false;
		break;
	}
	return BeProperty::Set("sync-elemkind", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvsyncInportPtrProperty::BeAvsyncInportPtrProperty()
{
	m_name = "sync-inportptr";
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

/* A port is passed by pointer alone, as the clock is. */
bool BeAvsyncInportPtrProperty::Accepts(BeProperty *other)
{
	if (!other->IsSameName(this))
		return false;
	if (!IsValid() || !other->IsValid())
		return false;
	if (m_kind != BE_PROPERTY_KIND_VALUE || other->GetKind() != BE_PROPERTY_KIND_VALUE)
		return false;
	if (m_values.Get(0)->type != BE_PROPERTY_TYPE_BINARY)
		return false;
	if (m_values.Get(0)->type != other->GetValue(0)->type)
		return false;
	if (m_values.Get(0)->value.binary.size != 0)
		return false;
	return m_values.Get(0)->value.binary.size == other->GetValue(0)->value.binary.size;
}

bool BeAvsyncInportPtrProperty::SetSupported()
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = 0;
	return BeProperty::Set("sync-inportptr", BE_PROPERTY_KIND_VALUE, &value, 1);
}

bool BeAvsyncInportPtrProperty::Set(BeMport *port)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_BINARY;
	value.value.binary.size = 0;
	value.value.binary.data = port;
	return BeProperty::Set("sync-inportptr", BE_PROPERTY_KIND_VALUE, &value, 1);
}
