#pragma once

#include <stddef.h>

template <typename T>
class IbisAutoPtr {
public:
	IbisAutoPtr()
		: m_ptr(NULL)
	{
	}

	explicit IbisAutoPtr(T *ptr)
		: m_ptr(ptr)
	{
	}

	~IbisAutoPtr()
	{
		if (m_ptr) {
			delete m_ptr;
			m_ptr = NULL;
		}
	}

	void Reset(T *ptr)
	{
		if (m_ptr)
			delete m_ptr;
		m_ptr = ptr;
	}

	T *Release()
	{
		T *ptr = m_ptr;
		m_ptr = NULL;
		return ptr;
	}

	T *Get() const { return m_ptr; }
	T **GetAddress() { return &m_ptr; }
	T *operator->() const { return m_ptr; }
	operator T *() const { return m_ptr; }

private:
	IbisAutoPtr(const IbisAutoPtr &);
	IbisAutoPtr &operator=(const IbisAutoPtr &);

	T *m_ptr;
};
