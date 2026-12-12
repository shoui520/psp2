/*
 * BECore's queueing port: a media port that holds any number of payloads in a payload list
 * instead of one, pushed at the tail (at the head when the push carries a message) and taken
 * from the head. The buffering components (aubuf, aframebuf, vframebuf) derive their ports
 * from it. Every method is inline: each derived port carries its own copies.
 *
 * The class and member names are ours: Sony's binary carries none.
 */
#ifndef BE_QUEUE_PORT_H
#define BE_QUEUE_PORT_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_mem.h"
#include "be_list.h"
#include "be_component.h"
#include "be_message.h"
#include "be_payload.h"
#include "be_payload_list.h"
#include "be_property.h"
#include "be_mport_property.h"
#include "be_port.h"

/* The capabilities the plain queueing port checks its properties against; never made. */
extern BePropertySet *g_beQueuePortCapabilities;

class BeQueuePort : public BePort {
public:
	BeQueuePort()
	{
		m_properties = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeQueuePort()
	{
		Close();
	}

	/* The queue's delete function. */
	static void DeletePayload(void *data)
	{
		if (data != 0)
			delete static_cast<BePayload *>(data);
	}

	virtual bool GetPayloadCount(int *count)
	{
		*count = 0;
		if (m_properties == 0)
			return false;
		*count = m_queue.Count();
		return *count > 0;
	}

	virtual bool Pull(BePayload **payload, BeMessage *message)
	{
		*payload = 0;
		if (message == 0) {
			if (m_queue.Count() <= 0)
				return false;
			if (m_component != 0 && !m_isInput)
				m_component->OnPayloadTaken(m_queue.Count(), this);
			*payload = m_queue.PopFront();
			return true;
		}
		if (m_component != 0 && !m_isInput) {
			if (Deliver(message) != true)
				return false;
			if (m_queue.Count() <= 0)
				return false;
			if (!m_isInput)
				m_component->OnPayloadTaken(m_queue.Count(), 0);
			*payload = m_queue.PopFront();
			return true;
		}
		if (m_peer == 0 || m_isInput != true)
			return false;
		if (m_peer->m_paused)
			return false;
		return m_peer->Pull(payload, message);
	}

	virtual bool Send(BeMessage *message)
	{
		if (m_isInput) {
			if (m_component == 0)
				return false;
			m_component->OnPortMessage(this);
			return Deliver(message);
		}
		if (m_peer == 0)
			return false;
		return SendThrough(m_peer, message);
	}

	virtual bool Open(BeComponent *component, BePropertySet *properties)
	{
		BeProperty *kind;

		if (component == 0 || properties == 0 || m_properties != 0 || !Accepts(properties))
			return false;
		kind = properties->Find("mportkind");
		if (kind == 0 || kind->GetValueCount() != 1 || kind->GetKind() != BE_PROPERTY_KIND_VALUE ||
		    kind->GetValue(0)->type != BE_PROPERTY_TYPE_UINT32 ||
		    (kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_INPUT &&
		     kind->GetValue(0)->value.uint32Value != BE_MPORT_KIND_OUTPUT))
			return false;
		if (!InitQueue())
			return false;
		m_isInput = kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT;
		m_properties = new BePropertySet;
		if (m_properties == 0) {
			m_queue.Term();
			return false;
		}
		if (!m_properties->Init()) {
			delete m_properties;
			m_properties = 0;
			m_queue.Term();
			return false;
		}
		if (!properties->CopyTo(m_properties)) {
			delete m_properties;
			m_properties = 0;
			m_queue.Term();
			return false;
		}
		m_component = component;
		m_peer = 0;
		return true;
	}

	virtual bool Close()
	{
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		m_component = 0;
		if (m_peer != 0)
			m_peer->m_peer = 0;
		m_peer = 0;
		m_isInput = false;
		m_queue.Term();
		return true;
	}

	virtual BePropertySet *GetProperties()
	{
		return m_properties;
	}

	virtual bool IsInput()
	{
		return m_isInput;
	}

	/* The queue takes any number of payloads (count: 1 while the port is open). */
	virtual bool GetFreeCount(int *count)
	{
		*count = 0;
		if (m_properties != 0) {
			*count = 1;
			return true;
		}
		return false;
	}

	virtual bool Push(BePayload *payload, BeMessage *message)
	{
		if (payload == 0)
			return false;
		if (message == 0) {
			if (!Enqueue(payload, BE_DLIST_TAIL))
				return false;
			if (m_component != 0 && m_isInput == true)
				m_component->OnPayloadArrived(m_queue.Count(), this);
			return true;
		}
		if (m_component == 0 || !Enqueue(payload, BE_DLIST_HEAD))
			return false;
		if (m_isInput == true)
			m_component->OnPayloadArrived(m_queue.Count(), 0);
		return Deliver(message);
	}

	virtual bool Flush()
	{
		BePayload *payload;

		if (m_isInput || m_peer == 0 || m_queue.Count() <= 0)
			return false;
		payload = m_queue.PopFront();
		if (m_peer->Push(payload, 0) == true)
			return true;
		PushFront(payload);
		return false;
	}

	virtual bool Fetch()
	{
		BePayload *payload;

		if (!m_isInput || m_queue.Count() <= 0 || m_peer == 0)
			return false;
		payload = 0;
		if (m_peer->m_paused || !m_peer->Pull(&payload, 0) || payload == 0)
			return false;
		if (!Enqueue(payload, BE_DLIST_TAIL)) {
			if (payload != 0)
				delete payload;
			return false;
		}
		return true;
	}

	virtual void DropPayload()
	{
		m_queue.Clear();
	}

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beQueuePortCapabilities == 0 || !g_beQueuePortCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beQueuePortCapabilities == 0)
			return false;
		return g_beQueuePortCapabilities->AcceptsAll(properties);
	}

	/* Makes the queue's list; false when it exists already or cannot be made. */
	bool InitQueue()
	{
		if (m_queue.m_list != 0)
			return false;
		m_queue.m_list = (BeDList *)beMalloc(sizeof(BeDList));
		if (m_queue.m_list == 0)
			return false;
		m_queue.Lock();
		beDListInit(m_queue.m_list, DeletePayload, beMalloc, beFree);
		beOsAtomicExchange32(&m_queue.m_count, 0);
		m_queue.Unlock();
		return true;
	}

	/* Queues payload at where (BE_DLIST_HEAD or BE_DLIST_TAIL); false when it cannot. */
	bool Enqueue(BePayload *payload, int where)
	{
		BeDListNode *node;

		if (m_queue.m_list == 0)
			return false;
		m_queue.Lock();
		node = (BeDListNode *)beMalloc(sizeof(BeDListNode));
		if (node == 0) {
			m_queue.Unlock();
			return false;
		}
		node->data = payload;
		beDListInsertNode(m_queue.m_list, node, where);
		beOsAtomicIncrement32(&m_queue.m_count);
		m_queue.Unlock();
		return true;
	}

	/* Puts payload back at the head of the queue. */
	void PushFront(BePayload *payload)
	{
		BeDListNode *node;

		if (m_queue.m_list == 0)
			return;
		m_queue.Lock();
		node = (BeDListNode *)beMalloc(sizeof(BeDListNode));
		if (node != 0) {
			node->data = payload;
			beDListInsertNode(m_queue.m_list, node, BE_DLIST_HEAD);
			beOsAtomicIncrement32(&m_queue.m_count);
		}
		m_queue.Unlock();
	}

	/* The payload at the head, left in the queue, or 0. */
	BePayload *Front()
	{
		return m_queue.Front();
	}

	/* The payload at the tail, left in the queue, or 0. */
	BePayload *Back()
	{
		BeDListNode *node;
		BePayload *payload = 0;

		if (m_queue.m_list == 0)
			return 0;
		m_queue.Lock();
		node = m_queue.m_list->tail;
		if (node != 0)
			payload = static_cast<BePayload *>(node->data);
		m_queue.Unlock();
		return payload;
	}

	BePropertySet *m_properties;
	BePayloadList m_queue;
};

#endif
