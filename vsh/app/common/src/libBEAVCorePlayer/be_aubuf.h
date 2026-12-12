/*
 * The access-unit buffer component (kind BE_KIND_AUBUF): it collects the audio stream that comes
 * through its input port in a buffer of its own (or one it is handed, "aubuf-extbuf"), has a
 * frame parser of the stream's kind ("aubuf-elemtype") cut it into access units and queues each
 * unit, the bytes left in the buffer, on its output port. The descriptors that came with the
 * input stay with the bytes they came with, so each unit carries the ones of its bytes. Closed-
 * caption data a unit carries goes to the closed-caption component through a third port.
 *
 * The property names are Sony's; the class, member and constant names are ours.
 */
#ifndef BE_AUBUF_H
#define BE_AUBUF_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_mem.h"
#include "be_list.h"
#include "be_mutex.h"
#include "be_component.h"
#include "be_component_desc.h"
#include "be_au_desc.h"
#include "be_message.h"
#include "be_payload.h"
#include "be_port.h"
#include "be_queue_port.h"
#include "be_frame_parser.h"
#include "be_aubuf_property.h"

/* m_state */
#define BE_AUBUF_OPEN		0x00000001
#define BE_AUBUF_PLAYING	0x00000002
#define BE_AUBUF_FLUSHING	0x00010000

/* How deep ProcessAu recurses unless "aubuf-procau-maxrecur" says otherwise. */
#define BE_AUBUF_MAX_RECURSION	50
/* The play speed, in percent, the buffer starts at. */
#define BE_AUBUF_NORMAL_SPEED	100
/* What the condition variables wait for: room in the buffer, units taken downstream. */
#define BE_AUBUF_COND_SPACE	0
#define BE_AUBUF_COND_UNIT	1
#define BE_AUBUF_COND_COUNT	2
#define BE_AUBUF_WAIT_MS	10

extern BePropertySet *g_beAubufCapabilities;
extern BePropertySet *g_beAubufInportCapabilities;
extern BePropertySet *g_beAubufOutportCapabilities;

/* The bytes of the buffer that came with one input payload, and the payload's descriptors. */
typedef struct BeAubufUnit {
	int offset;
	int size;
	BeComponentLink *links;
} BeAubufUnit;

/* The units in the buffer in the order they came, on BECore's doubly linked list. */
class BeAubufUnitList : public BeNamedObject {
public:
	BeAubufUnitList()
	{
		m_list = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		beOsAtomicExchange32(&m_count, 0);
		beOsAtomicExchange32(&m_lock, 0);
	}

	virtual ~BeAubufUnitList()
	{
		Term();
	}

	/* The list's delete function: drops the unit's descriptors. */
	static void DeleteUnit(void *data)
	{
		BeAubufUnit *unit = static_cast<BeAubufUnit *>(data);

		if (unit != 0) {
			if (g_beComponentDescRegistry != 0)
				g_beComponentDescRegistry->Release(unit->links);
			beFree(unit);
		}
	}

	void Lock()
	{
		while (beOsAtomicCompareAndSwap32(&m_lock, 0, 1) == 1)
			beOsSleepUs(10);
	}

	void Unlock()
	{
		beOsAtomicCompareAndSwap32(&m_lock, 1, 0);
	}

	/* Makes the list; false when it exists already or cannot be made. */
	bool Init()
	{
		if (m_list != 0)
			return false;
		m_list = (BeDList *)beMalloc(sizeof(BeDList));
		if (m_list == 0)
			return false;
		Lock();
		beDListInit(m_list, DeleteUnit, beMalloc, beFree);
		beOsAtomicExchange32(&m_count, 0);
		Unlock();
		return true;
	}

	/* Deletes every unit and frees the list. */
	void Term()
	{
		BeDListNode *node;

		if (m_list == 0)
			return;
		Lock();
		beDListSeek(m_list, BE_DLIST_SEEK_HEAD);
		for (node = beDListGetCursor(m_list); node != 0; node = beDListGetCursor(m_list)) {
			beDListSeek(m_list, BE_DLIST_SEEK_NEXT);
			beDListRemoveNode(m_list, node);
			if (m_list->deleteFunc != 0)
				m_list->deleteFunc(node->data);
			if (m_list->freeFunc != 0)
				m_list->freeFunc(node);
		}
		beOsAtomicExchange32(&m_count, 0);
		Unlock();
		Lock();
		beFree(m_list);
		m_list = 0;
		Unlock();
	}

	/* Puts unit at the tail; false when it cannot. */
	bool PushBack(BeAubufUnit *unit)
	{
		BeDListNode *node;

		if (m_list == 0)
			return false;
		Lock();
		node = (BeDListNode *)beMalloc(sizeof(BeDListNode));
		if (node == 0) {
			Unlock();
			return false;
		}
		node->data = unit;
		beDListInsertNode(m_list, node, BE_DLIST_TAIL);
		beOsAtomicIncrement32(&m_count);
		Unlock();
		return true;
	}

	/* The unit at the head, left in the list, or 0. */
	BeAubufUnit *Front()
	{
		BeDListNode *node;
		BeAubufUnit *unit = 0;

		if (m_list == 0)
			return 0;
		Lock();
		node = m_list->head;
		if (node != 0)
			unit = static_cast<BeAubufUnit *>(node->data);
		Unlock();
		return unit;
	}

	/* The unit at the tail, left in the list, or 0. */
	BeAubufUnit *Back()
	{
		BeDListNode *node;
		BeAubufUnit *unit = 0;

		if (m_list == 0)
			return 0;
		Lock();
		node = m_list->tail;
		if (node != 0)
			unit = static_cast<BeAubufUnit *>(node->data);
		Unlock();
		return unit;
	}

	/* Takes the head's node out of the list, leaving its unit to the caller. */
	void RemoveFront()
	{
		BeDListNode *node;

		if (m_list == 0)
			return;
		Lock();
		node = m_list->head;
		if (node != 0) {
			beDListRemoveNode(m_list, node);
			beFree(node);
			beOsAtomicDecrement32(&m_count);
		}
		Unlock();
	}

	/* The first unit, with the list's cursor on it, or 0. */
	BeAubufUnit *First()
	{
		BeDListNode *node;
		BeAubufUnit *unit = 0;

		if (m_list == 0)
			return 0;
		Lock();
		beDListSeek(m_list, BE_DLIST_SEEK_HEAD);
		node = beDListGetCursor(m_list);
		if (node != 0)
			unit = static_cast<BeAubufUnit *>(node->data);
		Unlock();
		return unit;
	}

	/* The unit after the cursor's, the cursor moved on to it, or 0. */
	BeAubufUnit *Next()
	{
		BeDListNode *node;
		BeAubufUnit *unit = 0;

		if (m_list == 0)
			return 0;
		Lock();
		beDListSeek(m_list, BE_DLIST_SEEK_NEXT);
		node = beDListGetCursor(m_list);
		if (node != 0)
			unit = static_cast<BeAubufUnit *>(node->data);
		Unlock();
		return unit;
	}

	BeDList *m_list;
	volatile SceUInt32 m_count;
	volatile SceUInt32 m_lock;
};

/* The input port: the stream to buffer. */
class BeAubufInPort : public BeMport {
public:
	BeAubufInPort();
	virtual ~BeAubufInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAubufInportCapabilities == 0 || !g_beAubufInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAubufInportCapabilities == 0)
			return false;
		return g_beAubufInportCapabilities->AcceptsAll(properties);
	}
};

/*
 * The output ports: the queued units, with the bytes they hold and the times of the last unit
 * queued, for the buffer query. While the AU manager feeds the stream the port hands out none.
 */
class BeAubufOutPort : public BeQueuePort {
public:
	BeAubufOutPort();
	virtual ~BeAubufOutPort();

	/* Forgets the bytes and times of the queued units. */
	void ResetLevel()
	{
		m_bytes = 0;
		m_times.dts = -1;
		m_times.pts = -1;
		m_times.invalidTime = -1;
	}

	/* Counts payload in: its bytes, and its times when it has them. */
	void Added(BePayload *payload)
	{
		BeComponentDesc *desc;
		SceUInt32 size;

		if (payload == 0)
			return;
		desc = 0;
		size = payload->m_size;
		if (payload->m_links != 0 && payload->m_links->FindByKind(BE_DESC_KIND_AU) != 0)
			desc = payload->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc;
		m_bytes += size;
		if (desc != 0 && static_cast<BeAuDesc *>(desc)->m_data.times.invalidTime !=
				 static_cast<BeAuDesc *>(desc)->m_data.times.pts)
			g_beClibMemcpy(&m_times, &static_cast<BeAuDesc *>(desc)->m_data.times,
				       sizeof(m_times));
	}

	/* Counts payload out, and forgets the times once the queue is empty. */
	void Taken(BePayload *payload)
	{
		SceUInt32 size;

		if (payload == 0)
			return;
		size = payload->m_size;
		if (size >= m_bytes)
			m_bytes = 0;
		else
			m_bytes -= size;
		if (m_queue.Count() == 0) {
			m_times.dts = -1;
			m_times.pts = -1;
			m_times.invalidTime = -1;
		}
	}

	virtual bool GetPayloadCount(int *count)
	{
		*count = 0;
		if (m_feeding)
			return false;
		return BeQueuePort::GetPayloadCount(count);
	}

	virtual bool Pull(BePayload **payload, BeMessage *message)
	{
		bool result;

		if (m_feeding)
			return false;
		result = BeQueuePort::Pull(payload, message);
		if (result)
			Taken(*payload);
		return result;
	}

	virtual bool Open(BeComponent *component, BePropertySet *properties)
	{
		ResetLevel();
		return BeQueuePort::Open(component, properties);
	}

	virtual bool Push(BePayload *payload, BeMessage *message)
	{
		bool result = BeQueuePort::Push(payload, message);

		if (result)
			Added(payload);
		return result;
	}

	virtual bool Flush()
	{
		BePayload *front;

		if (m_feeding)
			return false;
		front = Front();
		if (!BeQueuePort::Flush())
			return false;
		Taken(front);
		return true;
	}

	virtual bool Fetch()
	{
		if (!BeQueuePort::Fetch())
			return false;
		Added(Back());
		return true;
	}

	virtual void DropPayload()
	{
		ResetLevel();
		BeQueuePort::DropPayload();
	}

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAubufOutportCapabilities == 0 || !g_beAubufOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAubufOutportCapabilities == 0)
			return false;
		return g_beAubufOutportCapabilities->AcceptsAll(properties);
	}

	bool m_feeding;			/* the AU manager feeds the stream (BE_MESSAGE_FEED) */
	SceUInt64 m_bytes;		/* the bytes of the queued units */
	BeAuTimes m_times;		/* of the last unit queued that has times */
};

class BeAubuf : public BeAvComponent, public BePayloadOwner {
public:
	BeAubuf();
	virtual bool Close();
	virtual ~BeAubuf();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	/* Takes size from every unit's offset: the bytes before them left the buffer. */
	void ShiftUnits(int size);
	/* Drops the units that end by end; their descriptors go, a sequence one is kept. */
	BeComponentLink *TakeUnitLinks(int start, int end);
	void DropUnits(int start, int end);
	/* Cuts the next access unit out of the buffered bytes and queues it on the output port. */
	void ProcessAu(bool final);
	/* Waits for size bytes of room; wrap is set when they are at the buffer's start. */
	void WaitSpace(bool *wrap, int size);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	virtual void OnPayloadDeleted(BePayload *payload);
	virtual bool GetInfo(BeComponentInfo *info);
	/*
	 * The kind of component the output port of an element type goes to: the decoder of the
	 * stream, the closed-caption component, or the encoder when the input comes from one.
	 */
	int GetPeerKind(int elemType);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	/* Drops every unit and its descriptors. */
	void ClearUnits();
	virtual bool HandleCommand(BeMessage *message);

	/* Resets the parser for the element type at the current play speed. */
	void ResetParser(int elemType)
	{
		BeFrameParserOption option;

		option.kind = elemType;
		option.mode = m_speed > BE_AUBUF_NORMAL_SPEED ? 'T' : 'N';
		option.flags = 0;
		m_parser->Reset(&option);
	}

	BeAubufInPort *m_inPort;
	BeAubufOutPort *m_outPort;
	BeAubufOutPort *m_ccPort;	/* the closed-caption data of the units */
	bool m_extBuffer;		/* the buffer is the host's ("aubuf-extbuf") */
	SceUInt8 *m_buffer;
	int m_dataEnd;			/* the end of the buffered bytes */
	int m_readOffset;		/* the first byte still held downstream, -1 when none is */
	int m_sentOffset;		/* the first byte not yet queued as a unit */
	int m_size;
	BeMutex *m_mutex;
	BeFrameParser *m_parser;
	SceUInt32 m_state;
	BeAubufUnitList m_units;
	BeComponentLink *m_sequence;	/* a sequence descriptor waiting for the next unit */
	int m_recursion;
	int m_maxRecursion;
	bool m_drained;			/* the end of the stream came and was queued */
	SceUInt32 m_speed;		/* the play speed in percent */
	int m_maxAuSize;
};

/* Registers the component kind; its creator, or 0 when it fails. */
BeComponentCreator beAubufRegister(void);
void beAubufUnregister(void);

#endif
