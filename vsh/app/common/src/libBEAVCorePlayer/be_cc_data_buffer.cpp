/*
 * The object a component keeps its closed-caption data queue and the queue's listener in.
 */
#include "be_cc_data.h"

BeCcDataBuffer::BeCcDataBuffer()
{
	m_queue = 0;
}

BeCcDataBuffer::~BeCcDataBuffer()
{
}

void BeCcDataBuffer::Create()
{
	if (m_queue != 0)
		return;
	m_queue = new BeCcDataQueue;
	if (m_queue != 0)
		m_queue->Init();
}

void BeCcDataBuffer::Destroy()
{
	m_listener = 0;
	if (m_queue == 0)
		return;
	m_queue->Term();
	delete m_queue;
	m_queue = 0;
}

void BeCcDataBuffer::Reset()
{
	if (m_queue != 0)
		m_queue->Reset();
}

void BeCcDataBuffer::Deliver(BeObject *sender, uint16_t id, uint8_t age)
{
	if (m_queue != 0)
		m_queue->Deliver(sender, id, m_listener, age);
}

void BeCcDataBuffer::Push(const void *data, uint8_t size)
{
	if (m_queue != 0)
		m_queue->Push(data, size);
}

void BeCcDataBuffer::Remove(uint16_t id)
{
	if (m_queue != 0)
		m_queue->Remove(id);
}

uint16_t BeCcDataBuffer::GetLastId()
{
	if (m_queue != 0)
		return m_queue->GetLastId();
	return 0;
}
