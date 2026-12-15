#ifndef GAIKAI_UTILS_GAIKAI_QUEUE_H
#define GAIKAI_UTILS_GAIKAI_QUEUE_H

#include "CriticalSection.h"
#include "GaikaiCondition.h"

#include <stddef.h>
#include <queue>

template <typename T>
class GaikaiQueue {
public:
	explicit GaikaiQueue(size_t maxSize = 0)
		: m_maxSize(maxSize)
		, m_queue()
		, m_waiters(0)
		, m_closed(false)
		, m_lock()
		, m_notEmpty(&m_lock)
		, m_noWaiters(&m_lock)
	{
	}

	~GaikaiQueue()
	{
		close();
	}

	void close()
	{
		AutoLock lock(&m_lock);
		m_closed = true;
		while (m_waiters != 0) {
			m_notEmpty.broadcast();
			m_noWaiters.wait();
		}
	}

	bool push(const T &item)
	{
		AutoLock lock(&m_lock);
		if (m_closed || (m_maxSize != 0 && m_queue.size() >= m_maxSize))
			return false;
		m_queue.push(item);
		m_notEmpty.signal();
		return true;
	}

	bool waitForData(int timeoutMs)
	{
		bool hasData = !m_queue.empty();
		if (!hasData && !m_closed && timeoutMs != 0) {
			++m_waiters;
			hasData = m_notEmpty.timedWait(timeoutMs) && !m_queue.empty();
			--m_waiters;
			if (m_waiters == 0 && m_closed)
				m_noWaiters.signal();
		}
		return hasData;
	}

	bool pop(T *outItem, int timeoutMs)
	{
		AutoLock lock(&m_lock);
		if (waitForData(timeoutMs)) {
			*outItem = m_queue.front();
			m_queue.pop();
			return true;
		}
		return false;
	}

	bool peek(T *outItem, int timeoutMs)
	{
		AutoLock lock(&m_lock);
		if (waitForData(timeoutMs)) {
			*outItem = m_queue.front();
			return true;
		}
		return false;
	}

	bool empty()
	{
		AutoLock lock(&m_lock);
		return m_queue.empty();
	}

	size_t size()
	{
		AutoLock lock(&m_lock);
		return m_queue.size();
	}

private:
	size_t m_maxSize;
	std::queue<T> m_queue;
	int m_waiters;
	bool m_closed;
	CriticalSection m_lock;
	GaikaiCondition m_notEmpty;
	GaikaiCondition m_noWaiters;
};

#endif
