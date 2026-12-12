/*
 * The audio frame buffer component (kind BE_KIND_AFRAMEBUF): it owns a pool of equal frames
 * ("aframebuf-count" frames of "aframebuf-size" bytes, in a buffer of its own or one it is
 * handed, "aframebuf-extbuf") that the audio decoder ahead of it asks for one at a time
 * (BE_MESSAGE_AFRAME_BUFFER). A frame the decoder fills comes back through the input port and
 * goes on to the output port; it returns to the pool when its payload is deleted downstream.
 * "aframebuf-hold-cnt" frames always stay in the pool.
 *
 * The property names are Sony's; the class, member and constant names are ours.
 */
#ifndef BE_AFRAMEBUF_H
#define BE_AFRAMEBUF_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_mem.h"
#include "be_mutex.h"
#include "be_event.h"
#include "be_component.h"
#include "be_message.h"
#include "be_payload.h"
#include "be_property.h"
#include "be_port.h"
#include "be_queue_port.h"
#include "be_aframebuf_property.h"

/* m_state */
#define BE_AFRAMEBUF_OPEN	0x00000001
#define BE_AFRAMEBUF_PLAYING	0x00000002
#define BE_AFRAMEBUF_FLUSHING	0x00010000

/* The slots the frame queues start with: the frame count, kept within these. */
#define BE_AFRAMEBUF_MIN_SLOTS	4
#define BE_AFRAMEBUF_MAX_SLOTS	1024

extern BePropertySet *g_beAframebufCapabilities;
extern BePropertySet *g_beAframebufInportCapabilities;
extern BePropertySet *g_beAframebufOutportCapabilities;

/* The data of BE_EVENT_LASTFRAME_DECODED. */
class BeLastFrameData {
public:
	BeLastFrameData()
	{
		flag = false;
	}

	virtual ~BeLastFrameData() {}

	bool flag;			/* never set */
};

/* The stream's last frame came back from the decoder. */
class BeLastFrameEvent : public BeEvent {
public:
	BeLastFrameEvent()
	{
		m_id = BE_EVENT_LASTFRAME_DECODED;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeLastFrameData m_data;
};

/* The data of BE_EVENT_DECFRAMES_OUT. */
class BeDecFramesData {
public:
	BeDecFramesData()
	{
		count = 0;
	}

	virtual ~BeDecFramesData() {}

	int count;			/* the frames queued on the output port */
};

/* A decoded frame went out on the output port. */
class BeDecFramesEvent : public BeEvent {
public:
	BeDecFramesEvent()
	{
		m_id = BE_EVENT_DECFRAMES_OUT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeDecFramesData m_data;
};

/* The input port: the frames the decoder filled. */
class BeAframebufInPort : public BeMport {
public:
	BeAframebufInPort();
	virtual ~BeAframebufInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAframebufInportCapabilities == 0 ||
		    !g_beAframebufInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAframebufInportCapabilities == 0)
			return false;
		return g_beAframebufInportCapabilities->AcceptsAll(properties);
	}
};

/* The output port: the filled frames, queued for the component after the buffer. */
class BeAframebufOutPort : public BeQueuePort {
public:
	BeAframebufOutPort();
	virtual ~BeAframebufOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAframebufOutportCapabilities == 0 ||
		    !g_beAframebufOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAframebufOutportCapabilities == 0)
			return false;
		return g_beAframebufOutportCapabilities->AcceptsAll(properties);
	}
};

class BeAframebuf : public BeAvComponent, public BePayloadOwner {
public:
	BeAframebuf();
	virtual bool Close();
	virtual ~BeAframebuf();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	virtual bool GetInfo(BeComponentInfo *info);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);

	/* A frame's payload was deleted downstream: the frame goes back to the pool. */
	virtual void OnPayloadDeleted(BePayload *payload)
	{
		void *frame;

		if (m_mutex != 0)
			m_mutex->Lock();
		if (payload != 0 && (frame = payload->m_data) != 0 && m_used.Remove(frame, false))
			m_free.Add(payload->m_data);
		if (m_mutex != 0)
			m_mutex->Unlock();
	}

	BeAframebufInPort *m_inPort;
	BeAframebufOutPort *m_outPort;
	BeMutex *m_mutex;
	bool m_extBuffer;		/* the frames are the host's ("aframebuf-extbuf") */
	SceUInt8 *m_buffer;
	BeArray<void *> m_free;		/* the frames in the pool, the oldest first */
	BeArray<void *> m_used;		/* the frames handed to the decoder or downstream */
	SceUInt32 m_count;		/* "aframebuf-count" */
	SceUInt32 m_holdCount;		/* "aframebuf-hold-cnt" */
	SceUInt32 m_size;		/* "aframebuf-size" */
	SceUInt32 m_state;
};

/* Registers the component kind; its creator, or 0 when it fails. */
BeComponentCreator beAframebufRegister(void);
void beAframebufUnregister(void);

#endif
