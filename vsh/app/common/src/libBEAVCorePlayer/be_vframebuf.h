/*
 * The video frame buffer component (kind BE_KIND_VFRAMEBUF): it keeps a pool of the frames
 * the host hands it ("vframebuf-count" frames of "vframebuf-size" bytes, one buffer per value of
 * "vframebuf-extbuf") that the video decoder ahead of it asks for one at a time
 * (BE_MESSAGE_VFRAME_BUFFER). A frame the decoder fills comes back through the input port and
 * goes on to the output port; it returns to the pool when its payload is deleted downstream.
 * "vframebuf-hold-cnt" frames always stay in the pool.
 *
 * The property names are Sony's; the class, member and constant names are ours.
 */
#ifndef BE_VFRAMEBUF_H
#define BE_VFRAMEBUF_H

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
#include "be_vframebuf_property.h"
#include "be_framebuf_event.h"

/* m_state */
#define BE_VFRAMEBUF_OPEN	0x00000001
#define BE_VFRAMEBUF_PLAYING	0x00000002
#define BE_VFRAMEBUF_FLUSHING	0x00010000

/* The slots the frame queues start with: the frame count, kept within these. */
#define BE_VFRAMEBUF_MIN_SLOTS	4
#define BE_VFRAMEBUF_MAX_SLOTS	1024

extern BePropertySet *g_beVframebufCapabilities;
extern BePropertySet *g_beVframebufInportCapabilities;
extern BePropertySet *g_beVframebufOutportCapabilities;

/* The input port: the frames the decoder filled. */
class BeVframebufInPort : public BeMport {
public:
	BeVframebufInPort();
	virtual ~BeVframebufInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beVframebufInportCapabilities == 0 ||
		    !g_beVframebufInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beVframebufInportCapabilities == 0)
			return false;
		return g_beVframebufInportCapabilities->AcceptsAll(properties);
	}
};

/* The output port: the filled frames, queued for the component after the buffer. */
class BeVframebufOutPort : public BeQueuePort {
public:
	BeVframebufOutPort();
	virtual ~BeVframebufOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beVframebufOutportCapabilities == 0 ||
		    !g_beVframebufOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beVframebufOutportCapabilities == 0)
			return false;
		return g_beVframebufOutportCapabilities->AcceptsAll(properties);
	}
};

class BeVframebuf : public BeAvComponent, public BePayloadOwner {
public:
	BeVframebuf();
	virtual bool Close();
	virtual ~BeVframebuf();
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

	/* Empties both frame arrays and drops the copied properties after a failed Open. */
	void TermFrames()
	{
		m_free.Term(true);
		m_used.Term(true);
		if (m_properties != 0)
			delete m_properties;
	}

	/* Forgets the configuration Open took and fails it. */
	bool AbortOpen()
	{
		m_properties = 0;
		m_holdCount = 0;
		m_size = -1;
		m_count = 0;
		m_extBuffer = false;
		return false;
	}

	/* Frees a frame the component allocated itself. */
	static void FreeFrame(void *frame)
	{
		if (frame != 0)
			beFree(frame);
	}

	BeVframebufInPort *m_inPort;
	BeVframebufOutPort *m_outPort;
	BeMutex *m_mutex;
	bool m_extBuffer;		/* the frames are the host's ("vframebuf-extbuf") */
	BeArray<void *> m_free;		/* the frames in the pool, the oldest first */
	BeArray<void *> m_used;		/* the frames handed to the decoder or downstream */
	SceUInt32 m_count;		/* "vframebuf-count" */
	SceUInt32 m_holdCount;		/* "vframebuf-hold-cnt" */
	SceUInt32 m_size;		/* "vframebuf-size" */
	SceUInt32 m_state;
};

/* Registers the component kind; its creator, or 0 when it fails. */
BeComponentCreator beVframebufRegister(void);
void beVframebufUnregister(void);

#endif
