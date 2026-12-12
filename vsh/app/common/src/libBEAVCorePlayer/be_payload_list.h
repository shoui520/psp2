/*
 * A queue of payloads on BECore's doubly linked list: pushed at the tail, taken from the head,
 * the list and its count guarded by a spin lock. The list owns the payloads it holds and deletes
 * the ones it drops.
 *
 * The class and member names are ours: Sony's binary carries none.
 */
#ifndef BE_PAYLOAD_LIST_H
#define BE_PAYLOAD_LIST_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_mem.h"
#include "be_list.h"
#include "be_payload.h"

class BePayloadList : public BeNamedObject {
public:
	BePayloadList()
	{
		m_list = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		beOsAtomicExchange32(&m_count, 0);
		beOsAtomicExchange32(&m_lock, 0);
	}

	virtual ~BePayloadList()
	{
		Term();
	}

	/* The list's delete function. */
	static void DeletePayload(void *data)
	{
		if (data != 0)
			delete static_cast<BePayload *>(data);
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

	int Count()
	{
		return beOsAtomicCompareAndSwap32(&m_count, 0, 0);
	}

	void Init()
	{
		if (m_list != 0)
			return;
		m_list = (BeDList *)beMalloc(sizeof(BeDList));
		if (m_list == 0)
			return;
		Lock();
		beDListInit(m_list, DeletePayload, beMalloc, beFree);
		beOsAtomicExchange32(&m_count, 0);
		Unlock();
	}

	/* Deletes every payload the list holds. */
	void Clear()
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
	}

	/* Clears the list and frees it. */
	void Term()
	{
		if (m_list == 0)
			return;
		Clear();
		Lock();
		beFree(m_list);
		m_list = 0;
		Unlock();
	}

	void PushBack(BePayload *payload)
	{
		BeDListNode *node;

		if (m_list == 0)
			return;
		Lock();
		node = (BeDListNode *)beMalloc(sizeof(BeDListNode));
		if (node != 0) {
			node->data = payload;
			beDListInsertNode(m_list, node, BE_DLIST_TAIL);
			beOsAtomicIncrement32(&m_count);
		}
		Unlock();
	}

	/* The payload at the head, left in the list, or 0. */
	BePayload *Front()
	{
		BeDListNode *node;
		BePayload *payload = 0;

		if (m_list == 0)
			return 0;
		Lock();
		node = m_list->head;
		if (node != 0)
			payload = static_cast<BePayload *>(node->data);
		Unlock();
		return payload;
	}

	/* The payload at the head, taken out of the list, or 0. */
	BePayload *PopFront()
	{
		BeDListNode *node;
		BePayload *payload = 0;

		if (m_list == 0)
			return 0;
		Lock();
		node = m_list->head;
		if (node != 0) {
			payload = static_cast<BePayload *>(node->data);
			beDListRemoveNode(m_list, node);
			beFree(node);
			beOsAtomicDecrement32(&m_count);
		}
		Unlock();
		return payload;
	}

	BeDList *m_list;
	volatile SceUInt32 m_count;
	volatile SceUInt32 m_lock;
};

#endif
