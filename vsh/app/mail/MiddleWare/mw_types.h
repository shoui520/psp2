/*
 * The basic types of the message middleware: its error codes, the reference-counted base class
 * with its pointer, and the base of the objects kept on the C heap.
 */
#ifndef MAIL_MIDDLEWARE_MW_TYPES_H
#define MAIL_MIDDLEWARE_MW_TYPES_H

#include <stddef.h>
#include <scetypes.h>
#include <sce_atomic.h>
#include <std/stdlib.h>

namespace msgmw {

enum {
	MSG_ERROR_PENDING		= (int)0x80686201,	/* the server is told later */
	MSG_ERROR_INVALID_ARGUMENT	= (int)0x80686202,
	MSG_ERROR_INIT_FAILED		= (int)0x8068620A,
	MSG_ERROR_INVALID_TEXT		= (int)0x8068620C,
	MSG_ERROR_FILE			= (int)0x8068620D,
	MSG_ERROR_NOT_FOUND		= (int)0x8068620E,
	MSG_ERROR_OUT_OF_MEMORY		= (int)0x8068620F,
	MSG_ERROR_DB			= (int)0x80686214,
	MSG_ERROR_NOT_SIGNED_IN		= (int)0x80686215,
	MSG_ERROR_CANCELED		= (int)0x80686216,
	MSG_ERROR_SEND_REQUEST		= (int)0x80686217,
	/* what the servers answer: by the HTTP status, and by the code in the answer */
	MSG_ERROR_SERVER		= (int)0x80686218,	/* 5xx */
	MSG_ERROR_BAD_REQUEST		= (int)0x80686219,	/* 400 */
	MSG_ERROR_RECEIVE_RESPONSE	= (int)0x8068621A,
	MSG_ERROR_FORBIDDEN		= (int)0x8068621C,	/* 403, and 429 for the client */
	MSG_ERROR_SERVER_340		= (int)0x8068621D,
	MSG_ERROR_SERVER_185		= (int)0x8068621E,
	MSG_ERROR_SERVER_804		= (int)0x8068621F,
	MSG_ERROR_SERVER_302		= (int)0x80686220,
	MSG_ERROR_SERVER_800		= (int)0x80686221,
	MSG_ERROR_SERVER_341		= (int)0x80686227,
	MSG_ERROR_HTTP			= (int)0x80686228,
	MSG_ERROR_SERVER_211		= (int)0x80686229
};

/* an object that counts its references and deletes itself with the last one */
class RefObj {
public:
	RefObj() : m_refCount(0) {}
	virtual ~RefObj() {}

	void AddRef()
	{
		sceAtomicMemoryBarrier();
		sceAtomicIncrement32Relaxed(&m_refCount);
		sceAtomicMemoryBarrier();
	}

	void Release()
	{
		sceAtomicMemoryBarrier();
		SceInt32 prev = sceAtomicDecrement32Relaxed(&m_refCount);
		sceAtomicMemoryBarrier();
		if (prev - 1 <= 0)
			delete this;
	}

	volatile SceInt32 m_refCount;	/* +0x04 */
};

/* an object that new takes from malloc */
class HeapObj {
public:
	virtual ~HeapObj() {}

	static void *operator new(size_t size)
	{
		return sce_paf_malloc(size);
	}

	/* where a container keeps it */
	static void *operator new(size_t size, void *ptr)
	{
		return ptr;
	}

	static void operator delete(void *ptr)
	{
		sce_paf_free(ptr);
	}
};

/* the pointer that holds a reference of a RefObj */
template<class T>
class IntrusivePtr {
public:
	IntrusivePtr() : m_ptr(NULL) {}

	IntrusivePtr(T *ptr) : m_ptr(ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	IntrusivePtr(const IntrusivePtr &src) : m_ptr(src.m_ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	template<class U>
	IntrusivePtr(const IntrusivePtr<U> &src) : m_ptr(src.m_ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	~IntrusivePtr()
	{
		if (m_ptr != NULL)
			m_ptr->Release();
	}

	IntrusivePtr &operator=(const IntrusivePtr &src)
	{
		IntrusivePtr(src).Swap(*this);
		return *this;
	}

	IntrusivePtr &operator=(T *ptr)
	{
		IntrusivePtr(ptr).Swap(*this);
		return *this;
	}

	void Swap(IntrusivePtr &other)
	{
		T *ptr = m_ptr;

		m_ptr = other.m_ptr;
		other.m_ptr = ptr;
	}

	void Reset()
	{
		IntrusivePtr().Swap(*this);
	}

	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	T &operator*() const { return *m_ptr; }

	T *m_ptr;
};

}

#endif
