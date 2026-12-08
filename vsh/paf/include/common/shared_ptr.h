/*
 * paf::common::SharedPtr: a reference-counted pointer. The counter block holds
 * the strong and weak counts and the deleter; the last strong reference calls
 * the deleter, the last weak one frees the block.
 */
#ifndef PAF_COMMON_SHARED_PTR_H
#define PAF_COMMON_SHARED_PTR_H

#include <stddef.h>
#include <stdint.h>
#include <sce_atomic.h>
#include <std/new>

/* Some plugins' own sources (gamecard_installer_plugin) count without the barriers, as the
   2014 build does, while keeping the rest of the earlier headers. */
#if defined(PAF_BUILD_2014) || defined(PAF_SHARED_PTR_RELAXED)
#define PAF_SHARED_PTR_COUNT_RELAXED
#endif

#ifdef PAF_SHARED_PTR_COUNT_RELAXED
#define PAF_SHARED_ATOMIC_INC32(p) sceAtomicIncrement32Relaxed(p)
#define PAF_SHARED_ATOMIC_DEC32(p) sceAtomicDecrement32Relaxed(p)
#else
#define PAF_SHARED_ATOMIC_INC32(p) sceAtomicIncrement32AcqRel(p)
#define PAF_SHARED_ATOMIC_DEC32(p) sceAtomicDecrement32AcqRel(p)
#endif

namespace paf {
namespace common {

template<class T>
class WeakPtr;

template<class T>
class SharedPtr {
public:
	struct RefCounter {
		int32_t inc_counter()
		{
#ifdef PAF_SHARED_PTR_COUNT_RELAXED
			return sceAtomicIncrement32Relaxed(&m_counter);
#else
			sceAtomicMemoryBarrier();
			int32_t ret = sceAtomicIncrement32Relaxed(&m_counter);
			sceAtomicMemoryBarrier();
			return ret;
#endif
		}

		int32_t dec_counter()
		{
#ifdef PAF_SHARED_PTR_COUNT_RELAXED
			return sceAtomicDecrement32Relaxed(&m_counter);
#else
			sceAtomicMemoryBarrier();
			int32_t ret = sceAtomicDecrement32Relaxed(&m_counter);
			sceAtomicMemoryBarrier();
			return ret;
#endif
		}

		int32_t inc_weak_counter()
		{
			return PAF_SHARED_ATOMIC_INC32(&m_weak_counter);
		}

		int32_t dec_weak_counter()
		{
#ifdef PAF_SHARED_PTR_COUNT_RELAXED
			return sceAtomicDecrement32Relaxed(&m_weak_counter);
#else
			sceAtomicMemoryBarrier();
			int32_t ret = sceAtomicDecrement32Relaxed(&m_weak_counter);
			sceAtomicMemoryBarrier();
			return ret;
#endif
		}

		T *m_ptr;
		int32_t m_counter;
		int32_t m_weak_counter;
		void (*m_deleter)(T *ptr);
	};

#ifdef PAF_BUILD_2014
	__attribute__((always_inline)) SharedPtr() : m_ptr(NULL), m_ref_counter(NULL)
#else
	SharedPtr() : m_ptr(NULL), m_ref_counter(NULL)
#endif
	{
	}

	/* Takes ownership of ptr, deleted as the class it was made as (Sony's build has a deleter
	   for each); on no memory for the counter block it holds nothing. */
	template<class U>
	explicit SharedPtr(U *ptr)
	{
		init(ptr, (void (*)(T *))&SharedPtr<U>::DefaultDeleter);
	}

#if defined(PAF_BUILD_2014) && !defined(PAF_SHARED_PTR_NOINLINE_COPY)
	__attribute__((always_inline)) SharedPtr(const SharedPtr &src)
		: m_ptr(src.m_ptr), m_ref_counter(src.m_ref_counter)
#elif defined(PAF_SHARED_PTR_NOINLINE_COPY)
	__attribute__((noinline)) SharedPtr(const SharedPtr &src)
		: m_ptr(src.m_ptr), m_ref_counter(src.m_ref_counter)
#else
	SharedPtr(const SharedPtr &src) : m_ptr(src.m_ptr), m_ref_counter(src.m_ref_counter)
#endif
	{
		if (m_ptr != NULL)
			m_ref_counter->inc_counter();
	}

	/* From a SharedPtr of a derived (or less const) class: the same counter block. */
	template<class U>
	SharedPtr(const SharedPtr<U> &src)
		: m_ptr(src.m_ptr), m_ref_counter((RefCounter *)src.m_ref_counter)
	{
		if (m_ptr != NULL)
			m_ref_counter->inc_counter();
	}

	/* What a weak pointer holds while a strong reference remains, else nothing. */
	SharedPtr(const WeakPtr<T> &src) : m_ref_counter(src.m_ref_counter)
	{
		if (m_ref_counter != NULL && m_ref_counter->m_counter != 0) {
			m_ptr = m_ref_counter->m_ptr;
			if (m_ptr != NULL)
				m_ref_counter->inc_counter();
		} else {
			m_ptr = NULL;
		}
	}

	~SharedPtr()
	{
		Release();
	}

#ifdef PAF_SHARED_PTR_NOINLINE_ASSIGN
	__attribute__((noinline)) SharedPtr &operator=(const SharedPtr &src)
#else
	SharedPtr &operator=(const SharedPtr &src)
#endif
	{
		T *old = m_ptr;
		T *ptr = src.m_ptr;
		RefCounter *counter = src.m_ref_counter;

		if (ptr != old) {
			Release();
			m_ptr = ptr;
			m_ref_counter = counter;
			if (m_ptr != NULL)
				m_ref_counter->inc_counter();
		}
		return *this;
	}

	/* From a SharedPtr of a derived class: the same counter block. */
	template<class U>
	SharedPtr &operator=(const SharedPtr<U> &src)
	{
		T *old = m_ptr;
		T *ptr = src.m_ptr;
		RefCounter *counter = (RefCounter *)src.m_ref_counter;

		if (ptr != old) {
			Release();
			m_ptr = ptr;
			m_ref_counter = counter;
			if (m_ptr != NULL)
				m_ref_counter->inc_counter();
		}
		return *this;
	}

	/* the pointer held instead, with a counter block of its own */
	template<class U>
	void reset(U *ptr)
	{
		if (m_ptr != ptr) {
			Release();
			m_ptr = ptr;
			if (ptr != NULL) {
				m_ref_counter = (RefCounter *)operator new(sizeof(RefCounter));
				if (m_ref_counter != NULL) {
					m_ref_counter->m_ptr = ptr;
					m_ref_counter->m_counter = 1;
					m_ref_counter->m_weak_counter = 1;
					m_ref_counter->m_deleter =
						(void (*)(T *))&SharedPtr<U>::DefaultDeleter;
				} else {
					m_ptr = NULL;
					m_ref_counter = NULL;
				}
			} else {
				m_ref_counter = NULL;
			}
		}
	}

	void reset()
	{
		Release();
		m_ptr = NULL;
		m_ref_counter = NULL;
	}

	T *get() const
	{
		return m_ptr;
	}

	T *operator->() const
	{
		return m_ptr;
	}

	T &operator*() const
	{
		return *m_ptr;
	}

	typedef T *SharedPtr<T>::*unspecified_bool_type;

	operator unspecified_bool_type() const
	{
		return m_ptr != NULL ? &SharedPtr<T>::m_ptr : 0;
	}

	static void DefaultDeleter(T *ptr)
	{
		delete ptr;
	}

	T *m_ptr;
	RefCounter *m_ref_counter;

private:
	void init(T *ptr, void (*deleter)(T *))
	{
		m_ptr = ptr;
		if (m_ptr == NULL) {
			m_ref_counter = NULL;
		} else {
			m_ref_counter = (RefCounter *)operator new(sizeof(RefCounter));
			if (m_ref_counter != NULL) {
				m_ref_counter->m_ptr = ptr;
				m_ref_counter->m_counter = 1;
				m_ref_counter->m_deleter = deleter;
				m_ref_counter->m_weak_counter = 1;
			} else {
				m_ptr = NULL;
				m_ref_counter = NULL;
			}
		}
	}

	void Release()
	{
		if (m_ptr != NULL && m_ref_counter->dec_counter() == 1) {
			m_ref_counter->m_deleter(m_ptr);
			if (m_ref_counter->dec_weak_counter() == 1)
				delete m_ref_counter;
		}
	}
};

/* a reference to a SharedPtr's counter block that keeps the block, not the object */
template<class T>
class WeakPtr {
public:
#ifdef PAF_BUILD_2014
	__attribute__((always_inline)) WeakPtr() : m_ref_counter(NULL)
#else
	WeakPtr() : m_ref_counter(NULL)
#endif
	{
	}

	WeakPtr(const SharedPtr<T> &src) : m_ref_counter(src.m_ref_counter)
	{
		if (m_ref_counter != NULL)
			PAF_SHARED_ATOMIC_INC32(&m_ref_counter->m_weak_counter);
	}

	WeakPtr(const WeakPtr &src) : m_ref_counter(src.m_ref_counter)
	{
		if (m_ref_counter != NULL)
			PAF_SHARED_ATOMIC_INC32(&m_ref_counter->m_weak_counter);
	}

	/* the shared pointer's block kept instead */
	WeakPtr &operator=(const SharedPtr<T> &src)
	{
		typename SharedPtr<T>::RefCounter *counter = src.m_ref_counter;

		if (counter != m_ref_counter) {
			if (m_ref_counter != NULL &&
			    PAF_SHARED_ATOMIC_DEC32(&m_ref_counter->m_weak_counter) == 1)
				delete m_ref_counter;
			m_ref_counter = counter;
			if (counter != NULL)
				PAF_SHARED_ATOMIC_INC32(&counter->m_weak_counter);
		}
		return *this;
	}

	~WeakPtr()
	{
		if (m_ref_counter != NULL &&
		    PAF_SHARED_ATOMIC_DEC32(&m_ref_counter->m_weak_counter) == 1)
			delete m_ref_counter;
	}

	typename SharedPtr<T>::RefCounter *m_ref_counter;
};

}
}

#define PAF_SHARED_PTR_NOINLINE_COPY_TYPE(T) \
	namespace paf { \
	namespace common { \
	template<> inline __attribute__((noinline)) \
	SharedPtr<T>::SharedPtr(const SharedPtr<T> &src) \
		: m_ptr(src.m_ptr), m_ref_counter(src.m_ref_counter) \
	{ \
		if (m_ptr != NULL) \
			m_ref_counter->inc_counter(); \
	} \
	} \
	}

#endif
