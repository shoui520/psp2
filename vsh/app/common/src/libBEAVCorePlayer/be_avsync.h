/*
 * The audio/video synchroniser component (kind BE_KIND_AVSYNC). Each elementary stream passes
 * through it as an element: an input port the decoder's frames arrive on and an output port the
 * renderer takes them from. The renderers ask it, one message per frame, whether to show the next
 * one: the first stream to start sets the start times and the clock, the clock runs on the
 * real-time clock at the play speed, and each stream's frames go out when the clock reaches them,
 * late video frames being dropped on the way.
 *
 * The property names are Sony's; the class, member, message and constant names are ours.
 */
#ifndef BE_AVSYNC_H
#define BE_AVSYNC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_au_desc.h"
#include "be_component.h"
#include "be_event.h"
#include "be_message.h"
#include "be_mutex.h"
#include "be_payload_list.h"
#include "be_port.h"
#include "be_property.h"

#define BE_AVSYNC_ELEMENT_GROWTH	5
#define BE_AVSYNC_SPEED_NORMAL		100

/* m_flags */
#define BE_AVSYNC_OPEN		0x00000001
#define BE_AVSYNC_PLAYING	0x00000002
#define BE_AVSYNC_STARTED	0x00000010	/* a stream gave the start times */
#define BE_AVSYNC_CLOCK_RUNNING	0x00000020
#define BE_AVSYNC_SEEK_MARK	0x00000040	/* the last seek carried BE_SEEK_MARK */
#define BE_AVSYNC_FLUSHING	0x00010000

/* BeAvsyncElement's m_sequenceState: where the stream stands at a sequence change. */
#define BE_AVSYNC_SEQUENCE_NONE		0
#define BE_AVSYNC_SEQUENCE_WAITING	1	/* its next AU starts a new sequence */
#define BE_AVSYNC_SEQUENCE_CHANGED	2	/* the streams moved to the new sequence together */

/* The messages the synchroniser takes. */
#define BE_AVSYNC_MESSAGE_SET_OPTION		20000
#define BE_AVSYNC_MESSAGE_SET_CLOCK		20001
#define BE_AVSYNC_MESSAGE_SYNC_VIDEO		20010
#define BE_AVSYNC_MESSAGE_SYNC_AUDIO		20011
#define BE_AVSYNC_MESSAGE_NOTIFY_READY		20021
#define BE_AVSYNC_MESSAGE_ENABLE		20022
#define BE_AVSYNC_MESSAGE_DISABLE		20023
#define BE_AVSYNC_MESSAGE_GET_START_TIMES	20030
#define BE_AVSYNC_MESSAGE_GET_CLOCK		20031
#define BE_AVSYNC_MESSAGE_GET_STREAM_TIMES	20032

/* BeAvsyncStreamQuery's streamKind values beyond the stream kinds themselves. */
#define BE_AVSYNC_QUERY_ANY_VIDEO	0
#define BE_AVSYNC_QUERY_ANY_AUDIO	10000

/* BeAvsyncVideoRequest's state on return. */
#define BE_AVSYNC_VIDEO_SHOW		0	/* a frame went out in time */
#define BE_AVSYNC_VIDEO_LATE		1	/* the clock passed the frames there are */
#define BE_AVSYNC_VIDEO_WAIT		2

/* The real-time clock the synchroniser's clock runs on, in microseconds. */
class BeRtc {
public:
	virtual ~BeRtc() {}
	virtual SceUInt64 GetTime() = 0;
};

/* The clock the synchroniser makes when "sync-rtc" gives none: the OS's. */
class BeSystemRtc : public BeNamedObject, public BeRtc {
public:
	BeSystemRtc()
	{
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeSystemRtc() {}

	virtual SceUInt64 GetTime()
	{
		return beOsGetTimeUs();
	}
};

/* The capabilities of the component and of its ports. */
extern BePropertySet *g_beAvsyncCapabilities;
extern BePropertySet *g_beAvsyncInportCapabilities;
extern BePropertySet *g_beAvsyncOutportCapabilities;

class BeAvsyncInPort : public BeMport {
public:
	BeAvsyncInPort();
	virtual ~BeAvsyncInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAvsyncInportCapabilities == 0 || !g_beAvsyncInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAvsyncInportCapabilities == 0)
			return false;
		return g_beAvsyncInportCapabilities->AcceptsAll(properties);
	}
};

class BeAvsyncOutPort : public BeMport {
public:
	BeAvsyncOutPort();
	virtual ~BeAvsyncOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAvsyncOutportCapabilities == 0 || !g_beAvsyncOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAvsyncOutportCapabilities == 0)
			return false;
		return g_beAvsyncOutportCapabilities->AcceptsAll(properties);
	}
};

/* A stream through the synchroniser: its ports, the frames waiting and where it stands. */
class BeAvsyncElement : public BeNamedObject {
public:
	BeAvsyncElement()
	{
		m_inPort = 0;
		m_outPort = 0;
		m_current = 0;
		m_lastTime = 0;
		m_started = false;
		m_enabled = false;
		m_readyNotified = false;
		m_sequenceState = BE_AVSYNC_SEQUENCE_NONE;
		m_frameDuration = 0;
		m_streamKind = -1;
		m_streamId = -1;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		m_payloads.Init();
	}

	virtual ~BeAvsyncElement()
	{
		m_payloads.Term();
		if (m_inPort != 0)
			m_inPort->DropPayload();
		if (m_outPort != 0)
			m_outPort->DropPayload();
		if (m_current != 0) {
			delete m_current;
			m_current = 0;
		}
		if (m_inPort != 0) {
			delete m_inPort;
			m_inPort = 0;
		}
		if (m_outPort != 0) {
			delete m_outPort;
			m_outPort = 0;
		}
	}

	/* The element array's delete function. */
	static void Delete(BeAvsyncElement *element)
	{
		if (element != 0)
			delete element;
	}

	BeAvsyncInPort *m_inPort;
	BeAvsyncOutPort *m_outPort;
	BePayloadList m_payloads;	/* the frames that arrived */
	BePayload *m_current;		/* the frame that goes out next */
	BeAuTimes m_times;		/* the current frame's */
	SceUInt64 m_lastTime;		/* real time the times were last moved on */
	int m_streamKind;
	int m_streamId;
	bool m_started;
	bool m_enabled;
	bool m_readyNotified;
	SceUChar8 m_sequenceState;
	SceUInt64 m_frameDuration;	/* in timescale ticks */
};

/* What BE_EVENT_AVSYNC_READY_OUT reports: the stream whose first frame arrived. */
class BeAvsyncReady {
public:
	BeAvsyncReady()
	{
		streamKind = -1;
		streamId = -1;
		port = 0;
	}

	virtual ~BeAvsyncReady() {}

	int streamKind;
	int streamId;
	BePortBase *port;		/* the stream's input port */
};

class BeAvsyncReadyEvent : public BeEvent {
public:
	BeAvsyncReadyEvent()
	{
		m_id = BE_EVENT_AVSYNC_READY_OUT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeAvsyncReady m_data;
};

/* The messages the synchroniser takes, as their senders fill them. */
class BeAvsyncOption {
public:
	virtual ~BeAvsyncOption() {}

	bool flag;
	int value;
};

class BeAvsyncOptionMessage : public BeMessage {
public:
	BeAvsyncOption m_option;
};

/* The clock's times and the real time they were taken at. */
class BeAvsyncClock {
public:
	BeAvsyncClock()
	{
		times.pts = (SceUInt64)-1;
		times.dts = (SceUInt64)-1;
		times.invalidTime = (SceUInt64)-1;
		realTime = 0;
	}

	virtual ~BeAvsyncClock() {}

	BeAuTimes times;
	SceUInt64 realTime;
};

/* BE_AVSYNC_MESSAGE_SET_CLOCK, or BE_AVSYNC_MESSAGE_GET_CLOCK to read the clock back. */
class BeAvsyncClockMessage : public BeMessage {
public:
	BeAvsyncClockMessage()
	{
		Renew(BE_AVSYNC_MESSAGE_GET_CLOCK);
	}

	BeAvsyncClock m_clock;
};

/* What BE_AVSYNC_MESSAGE_GET_START_TIMES fills: the times the streams started at. */
class BeAvsyncStartTimes {
public:
	BeAvsyncStartTimes()
	{
		times.pts = (SceUInt64)-1;
		times.dts = (SceUInt64)-1;
		times.invalidTime = (SceUInt64)-1;
	}

	virtual ~BeAvsyncStartTimes() {}

	BeAuTimes times;
};

class BeAvsyncStartTimesMessage : public BeMessage {
public:
	BeAvsyncStartTimesMessage()
	{
		Renew(BE_AVSYNC_MESSAGE_GET_START_TIMES);
	}

	BeAvsyncStartTimes m_request;
};

/* A video renderer's question: whether to show the next frame of its stream. */
class BeAvsyncVideoRequest {
public:
	BeAvsyncVideoRequest()
	{
		streamId = -1;
		playedTime = 0;
	}

	virtual ~BeAvsyncVideoRequest() {}

	int streamId;
	SceUInt64 *playedTime;		/* out, when given: GetPlayedTime's */
	SceUChar8 state;		/* out */
};

class BeAvsyncVideoMessage : public BeMessage {
public:
	BeAvsyncVideoMessage()
	{
		Renew(BE_AVSYNC_MESSAGE_SYNC_VIDEO);
	}

	BeAvsyncVideoRequest m_request;
};

/* An audio renderer's question: whether to play the next frame of its stream. */
class BeAvsyncAudioRequest {
public:
	BeAvsyncAudioRequest()
	{
		streamId = -1;
		reserved[0] = 0;
		reserved[1] = 0;
		playedTime = 0;
	}

	virtual ~BeAvsyncAudioRequest() {}

	int streamId;
	int reserved[2];
	SceUInt64 *playedTime;		/* out, when given: GetPlayedTime's */
	bool ready;			/* out */
};

class BeAvsyncAudioMessage : public BeMessage {
public:
	BeAvsyncAudioMessage()
	{
		Renew(BE_AVSYNC_MESSAGE_SYNC_AUDIO);
	}

	BeAvsyncAudioRequest m_request;
};

/* Which stream to report ready again; force reports it with no listener. */
class BeAvsyncReadyRequest {
public:
	virtual ~BeAvsyncReadyRequest() {}

	int streamId;
	int streamKind;
	int force;
};

class BeAvsyncReadyMessage : public BeMessage {
public:
	BeAvsyncReadyRequest m_request;
};

class BeAvsyncPortRequest {
public:
	BeAvsyncPortRequest()
	{
		port = 0;
	}

	virtual ~BeAvsyncPortRequest() {}

	BePortBase *port;		/* an element's output port */
};

class BeAvsyncPortMessage : public BeMessage {
public:
	BeAvsyncPortMessage(int id)
	{
		Renew(id);
	}

	BeAvsyncPortRequest m_request;
};

/*
 * Which stream's times to report: a stream kind or a BE_AVSYNC_QUERY_ANY_* (-1: any kind), and
 * a stream id (-1: the first enabled stream). The stream found and its times come back.
 */
class BeAvsyncStreamQuery {
public:
	virtual ~BeAvsyncStreamQuery() {}

	int streamKind;
	int streamId;
	BeAuTimes times;
	SceUInt64 lastTime;
};

class BeAvsyncStreamQueryMessage : public BeMessage {
public:
	BeAvsyncStreamQuery m_query;
};

class BeAvsync : public BeAvComponent {
public:
	BeAvsync();
	virtual bool Close();
	virtual ~BeAvsync();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool Flush();
	/* The index of the element whose input port is port, or -1. */
	int FindInPort(BePortBase *port);
	/* FindInPort's search; the port callbacks carry their own copy of it. */
	__attribute__((always_inline)) int IndexOfInPort(BePortBase *port)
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
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	/* The index of the element whose output port is port, or -1. */
	int FindOutPort(BePortBase *port);
	/* FindOutPort's search; OnPayloadTaken carries its own copy of it. */
	__attribute__((always_inline)) int IndexOfOutPort(BePortBase *port)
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
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	/* Reports element ready to the listener, or with force to the handlers alone. */
	bool SendReady(BeAvsyncElement *element, bool force);
	/* Whether payload starts a new sequence. */
	bool HasSequence(BePayload *payload);
	/* Moves every stream to the new sequence once each one's next AU starts it. */
	void UpdateSequence();
	/* How far the clock is past the start times, in microseconds. */
	SceUInt64 GetPlayedTime();
	bool SyncAudio(BeAvsyncAudioRequest *request);
	bool SyncVideo(BeAvsyncVideoRequest *request);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	/* The start times moved on by timeMs milliseconds. */
	bool GetTimesAt(SceUInt32 timeMs, BeAuTimes *times);
	virtual bool HandleCommand(BeMessage *message);

	BeArray<BeAvsyncElement *> m_elements;
	BeAuTimes m_startTimes;		/* of the first frame that went out */
	int m_masterIndex;		/* the element the clock follows, or -1 */
	SceUInt32 m_flags;
	int m_speed;			/* percent; below 0 plays backwards */
	BeMutex *m_mutex;
	bool m_option;
	int m_optionValue;
	BeRtc *m_rtc;
	bool m_rtcIsExternal;		/* "sync-rtc" gave it */
	SceUInt64 m_referencePts;	/* a video frame's pts and the real time it had it */
	SceUInt64 m_referenceTime;
	BeAuTimes m_clock;
	SceUInt64 m_clockBase;		/* real time the clock had its times */
};

/* Registers the component kind; its creator, or 0 when it is registered already or fails. */
BeComponentCreator beAvsyncRegister(void);
void beAvsyncUnregister(void);

#endif
