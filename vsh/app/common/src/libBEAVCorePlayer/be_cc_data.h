/*
 * Closed-caption data waiting for its presentation time: a queue of numbered copies of the data a
 * decoder hands over, each sent to a listener in a "cc_data_ready" event once the player asks
 * for its number, and the object a component keeps the queue and its listener in.
 *
 * The event name is Sony's; the class, member and function names are ours.
 */
#ifndef BE_CC_DATA_H
#define BE_CC_DATA_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_event.h"
#include "be_mutex.h"

/* How many free nodes a queue starts with and keeps at most beyond the queued ones. */
#define BE_CC_DATA_SPARE_NODES	5

/* The data a "cc_data_ready" event carries. */
class BeCcData {
public:
	BeCcData()
	{
		m_id = 0;
		m_data = 0;
		m_size = 0;
	}

	virtual ~BeCcData()
	{
		m_id = 0;
		m_size = 0;
		m_data = 0;
	}

	uint16_t m_id;
	void *m_data;
	uint16_t m_size;
};

class BeCcDataEvent : public BeEvent {
public:
	BeCcDataEvent()
	{
		m_id = BE_EVENT_CC_DATA_READY;
		g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	}

	BeCcData m_ccData;
};

typedef struct BeCcDataNode {
	uint16_t id;
	uint16_t size;
	uint16_t capacity;		/* the size of the data buffer */
	uint8_t age;			/* how many deliveries passed the node over */
	void *data;
	struct BeCcDataNode *next;
} BeCcDataNode;

class BeCcDataQueue : public BeNamedObject {
public:
	BeCcDataQueue();
	virtual ~BeCcDataQueue();

	/* Moves count new nodes to the free list. */
	void AllocNodes(int count);
	void Init();
	/* Frees node and every node after it. */
	void FreeNodes(BeCcDataNode *node);
	void Term();
	/* Frees free nodes until no more than the spare count are left beyond the queued ones. */
	void TrimFreeNodes();
	/* Drops every queued node. */
	void Reset();
	/* Queues a copy of data under the next number. */
	void Push(const void *data, uint8_t size);
	/*
	 * Sends the node numbered id to listener and drops it; with age set to 1, a node passed over
	 * a second time is dropped as well.
	 */
	void Deliver(BeObject *sender, uint16_t id, BeEventListener *listener, uint8_t age);
	void Remove(uint16_t id);
	/* The number of the node queued last; 0 with none. */
	uint16_t GetLastId();

	BeCcDataNode *m_freeNodes;
	BeCcDataNode *m_head;
	BeCcDataNode *m_tail;
	BeMutex *m_mutex;
	uint16_t m_nextId;
	int m_spareNodes;
	int m_queuedNodes;
	int m_nodeCount;
};

class BeCcDataBuffer : public BeNamedObject {
public:
	BeCcDataBuffer();
	virtual ~BeCcDataBuffer();

	void Create();
	void Destroy();
	void Reset();
	void Deliver(BeObject *sender, uint16_t id, uint8_t age);
	void Push(const void *data, uint8_t size);
	void Remove(uint16_t id);
	uint16_t GetLastId();

	BeEventListener *m_listener;
	BeCcDataQueue *m_queue;
};

#endif
