#pragma once

#include "Mutex.h"
#include "../IbisMailEngine/PRXMain.h"
#include <stddef.h>

class IbisVector : public IbisObject {
public:
	IbisVector()
		: m_items(NULL)
		, m_count(0)
		, m_capacity(16)
		, m_reserved(false)
		, m_mutex(NULL)
	{
		m_mutex = new IbisMutex("SceEmailEngineVector");
	}

	virtual ~IbisVector()
	{
		{
			IbisScopedLock lock(m_mutex);
			if (m_items) {
				for (int i = 0; i < m_count; ++i) {
					if (m_items[i]) {
						delete m_items[i];
						m_items[i] = NULL;
					}
				}
				if (m_items) {
					emailFree(m_items);
					m_items = NULL;
				}
			}
			m_count = 0;
		}
		if (m_mutex) {
			delete m_mutex;
			m_mutex = NULL;
		}
	}

	int GetCount() const
	{
		IbisScopedLock lock(m_mutex);
		return m_count;
	}

	IbisObject *GetAt(int index) const
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items)
			return NULL;
		if (index < 0 || index >= m_count)
			return NULL;
		return m_items[index];
	}

	void EnsureCapacity(int needed)
	{
		IbisScopedLock lock(m_mutex);
		if (needed <= m_capacity && m_items)
			return;
		int nextCap = m_capacity;
		while (nextCap < needed)
			nextCap *= 2;
		IbisObject **nextItems = static_cast<IbisObject **>(
			emailRealloc(m_items, (size_t)(nextCap * 4)));
		if (!nextItems)
			return;
		m_items = nextItems;
		m_capacity = nextCap;
	}

	void Add(IbisObject *item)
	{
		InsertAt(m_count, item);
	}

	void InsertAt(int index, IbisObject *item)
	{
		IbisScopedLock lock(m_mutex);
		if (index < 0 || index > m_count)
			return;
		EnsureCapacity(m_count + 1);
		if (!m_items)
			return;
		if (index < m_count) {
			for (int i = m_count - 1; i >= index; --i)
				m_items[i + 1] = m_items[i];
		}
		m_items[index] = item;
		m_count++;
	}

	void RemoveRange(int start, int end)
	{
		IbisScopedLock lock(m_mutex);
		if (!m_items)
			return;
		if (start < 0 || end > m_count)
			return;
		int tail = m_count - end;
		if (tail > 0) {
			for (int i = 0; i < tail; ++i)
				m_items[start + i] = m_items[end + i];
		}
		m_count -= (end - start);
	}

private:
	IbisObject **m_items;
	int m_count;
	int m_capacity;
	bool m_reserved;
	IbisMutex *m_mutex;
};

class IbisList : public IbisObject {
public:
	explicit IbisList(IbisVector *vector);
	virtual ~IbisList();

	int GetCount() const;
	IbisObject *GetAt(int index) const;
	void Add(IbisObject *item);
	void RemoveAt(int index);

private:
	IbisVector *m_vector;
};
