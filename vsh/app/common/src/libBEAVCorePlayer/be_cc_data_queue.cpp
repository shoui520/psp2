/*
 * The closed-caption data queue: numbered copies of the data waiting for delivery, in nodes kept
 * on a free list between uses.
 */
#include "be_cc_data.h"

/* Clears node, takes it off the queue after prev and returns it to the free list. */
static inline void releaseNode(BeCcDataQueue *queue, BeCcDataNode *prev, BeCcDataNode *node)
{
	node->id = 0;
	node->size = 0;
	node->age = 0;
	if (prev == 0) {
		if (queue->m_head == queue->m_tail)
			queue->m_tail = 0;
		queue->m_head = node->next;
	} else {
		if (node == queue->m_tail)
			queue->m_tail = prev;
		prev->next = node->next;
	}
	node->next = queue->m_freeNodes;
	queue->m_freeNodes = node;
	queue->m_queuedNodes--;
	queue->TrimFreeNodes();
}

BeCcDataQueue::BeCcDataQueue()
{
	m_freeNodes = 0;
	m_head = 0;
	m_tail = 0;
	m_mutex = 0;
	m_nextId = 0;
	m_spareNodes = 0;
	m_nodeCount = 0;
	m_queuedNodes = 0;
}

BeCcDataQueue::~BeCcDataQueue()
{
}

void BeCcDataQueue::AllocNodes(int count)
{
	BeCcDataNode *node;

	while (count != 0) {
		node = (BeCcDataNode *)beMalloc(sizeof(BeCcDataNode));
		g_beOsClib.memset(node, 0, sizeof(BeCcDataNode));
		if (node == 0)
			break;
		count--;
		node->next = m_freeNodes;
		m_freeNodes = node;
		m_nodeCount++;
	}
}

void BeCcDataQueue::Init()
{
	if (m_freeNodes != 0 || m_head != 0)
		return;
	AllocNodes(BE_CC_DATA_SPARE_NODES);
	if (m_freeNodes == 0)
		return;
	m_spareNodes = BE_CC_DATA_SPARE_NODES;
	m_nextId = 1;
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create() >= 0)
		return;
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
}

void BeCcDataQueue::FreeNodes(BeCcDataNode *node)
{
	BeCcDataNode *next;

	while (node != 0) {
		next = node->next;
		node->id = 0;
		node->size = 0;
		if (node->data != 0)
			beFree(node->data);
		node->data = 0;
		node->capacity = 0;
		node->age = 0;
		beFree(node);
		node = next;
	}
}

void BeCcDataQueue::Term()
{
	if (m_mutex != 0) {
		m_mutex->Delete();
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
	}
	FreeNodes(m_freeNodes);
	FreeNodes(m_head);
	m_head = 0;
	m_tail = 0;
	m_freeNodes = 0;
	m_queuedNodes = 0;
	m_nodeCount = 0;
	m_spareNodes = 0;
}

void BeCcDataQueue::TrimFreeNodes()
{
	BeCcDataNode *node = m_freeNodes;
	BeCcDataNode *next;

	while (m_nodeCount - m_queuedNodes > m_spareNodes) {
		next = node->next;
		node->id = 0;
		node->size = 0;
		node->capacity = 0;
		if (node->data != 0)
			beFree(node->data);
		node->data = 0;
		node->age = 0;
		if (node != 0)
			beFree(node);
		node = next;
		m_nodeCount--;
	}
	m_freeNodes = node;
}

void BeCcDataQueue::Reset()
{
	BeCcDataNode *node;

	if (m_mutex != 0)
		m_mutex->Lock();
	if (m_head != 0) {
		/* the last node keeps its data */
		for (node = m_head; node->next != 0; node = node->next) {
			node->id = 0;
			node->size = 0;
			node->capacity = 0;
			node->age = 0;
			if (node->data != 0) {
				beFree(node->data);
				node->data = 0;
			}
		}
		node->next = m_freeNodes;
		m_freeNodes = m_head;
		m_head = 0;
	}
	TrimFreeNodes();
	if (m_mutex != 0)
		m_mutex->Unlock();
}

void BeCcDataQueue::Push(const void *data, uint8_t size)
{
	BeCcDataNode *node;

	if (m_mutex != 0)
		m_mutex->Lock();
	if (m_freeNodes == 0)
		AllocNodes(BE_CC_DATA_SPARE_NODES);
	node = m_freeNodes;
	if (node != 0) {
		m_freeNodes = node->next;
		node->age = 0;
		node->next = 0;
		node->id = 0;
		node->size = 0;
		if (node->capacity < size + 1) {
			if (node->data != 0 && node->capacity > 0) {
				beFree(node->data);
				node->data = 0;
				node->capacity = 0;
			}
			node->data = beMalloc(size + 1);
			node->capacity = size + 1;
		}
		if (node->data != 0) {
			m_queuedNodes++;
			if (m_tail != 0)
				m_tail->next = node;
			else
				m_head = node;
			m_tail = node;
			node->id = m_nextId;
			node->size = size;
			node->age = 0;
			g_beOsClib.memcpy(node->data, data, size);
			if (m_nextId == 0xFFFF)
				m_nextId = 1;
			else
				m_nextId++;
		} else {
			node->next = m_freeNodes;
			node->id = 0;
			node->size = 0;
			node->data = 0;
			node->age = 0;
			node->capacity = 0;
			m_freeNodes = node;
		}
	}
	if (m_mutex != 0)
		m_mutex->Unlock();
}

void BeCcDataQueue::Deliver(BeObject *sender, uint16_t id, BeEventListener *listener, uint8_t age)
{
	BeCcDataNode *node;
	BeCcDataNode *prev = 0;
	BeCcDataNode *next;

	if (m_mutex != 0)
		m_mutex->Lock();
	node = m_head;
	if (node != 0) {
		for (;;) {
			if (node->id == id) {
				if (listener != 0) {
					BeCcDataEvent event;

					event.m_ccData.m_id = node->id;
					event.m_ccData.m_data = node->data;
					event.m_ccData.m_size = node->size;
					listener->OnEvent(sender, &event);
				}
				releaseNode(this, prev, node);
				if (m_mutex != 0)
					m_mutex->Unlock();
				return;
			}
			if (age == 1 && ++node->age > 1) {
				next = node->next;
				releaseNode(this, prev, node);
				node = next;
			} else {
				prev = node;
				node = node->next;
			}
			if (node == 0)
				break;
		}
	}
	if (m_mutex != 0)
		m_mutex->Unlock();
}

void BeCcDataQueue::Remove(uint16_t id)
{
	BeCcDataNode *node;
	BeCcDataNode *prev = 0;

	if (id == 0)
		return;
	if (m_mutex != 0)
		m_mutex->Lock();
	for (node = m_head; node != 0; node = node->next) {
		if (node->id == id) {
			releaseNode(this, prev, node);
			if (m_mutex != 0)
				m_mutex->Unlock();
			return;
		}
		prev = node;
	}
	if (m_mutex != 0)
		m_mutex->Unlock();
}

uint16_t BeCcDataQueue::GetLastId()
{
	uint16_t id;

	if (m_mutex != 0)
		m_mutex->Lock();
	if (m_tail != 0) {
		id = m_tail->id;
		if (m_mutex != 0)
			m_mutex->Unlock();
		return id;
	}
	if (m_mutex != 0)
		m_mutex->Unlock();
	return 0;
}
