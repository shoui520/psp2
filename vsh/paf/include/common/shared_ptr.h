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
#ifdef PAF_SHARED_PTR_EXACT_O0
namespace thread {
namespace atomic {
inline int32_t inc32(volatile int32_t *ptr)
{
	return sceAtomicIncrement32(ptr);
}

inline int32_t dec32(volatile int32_t *ptr)
{
	return sceAtomicDecrement32(ptr);
}
}
}

namespace common {
namespace detail {

struct RefCounter {
	int32_t inc_counter()
	{
		return paf::thread::atomic::inc32(&m_counter);
	}

	int32_t dec_counter()
	{
		return paf::thread::atomic::dec32(&m_counter);
	}

	int32_t inc_weak_counter()
	{
		return paf::thread::atomic::inc32(&m_weak_counter);
	}

	int32_t dec_weak_counter()
	{
		return paf::thread::atomic::dec32(&m_weak_counter);
	}

	void *m_ptr;
	int32_t m_counter;
	int32_t m_weak_counter;
	void (*m_deleter)(void *ptr);
};

}

template<class T>
class WeakPtr;

template<class T>
class SharedPtr {
public:
	typedef detail::RefCounter RefCounter;

	SharedPtr() : m_ptr(NULL), m_ref_counter(NULL)
	{
	}

	template<class U>
	explicit SharedPtr(U *ptr)
	{
		init(ptr, (void (*)(void *))&SharedPtr<U>::DefaultDeleter);
	}

	SharedPtr(const SharedPtr &src) : m_ptr(src.m_ptr), m_ref_counter(src.m_ref_counter)
	{
		add_ref();
	}

	template<class U>
	SharedPtr(const SharedPtr<U> &src) : m_ptr(src.m_ptr), m_ref_counter(src.m_ref_counter)
	{
		add_ref();
	}

	SharedPtr(const WeakPtr<T> &src) : m_ref_counter(src.m_ref_counter)
	{
		if (m_ref_counter != NULL && m_ref_counter->m_counter != 0) {
			m_ptr = static_cast<T *>(m_ref_counter->m_ptr);
			add_ref();
		} else {
			m_ptr = NULL;
		}
	}

	~SharedPtr()
	{
		release();
	}

	SharedPtr &operator=(const SharedPtr &src)
	{
		assign(src.m_ptr, src.m_ref_counter);
		return *this;
	}

	template<class U>
	SharedPtr &operator=(const SharedPtr<U> &src)
	{
		assign(src.m_ptr, src.m_ref_counter);
		return *this;
	}

	template<class U>
	void reset(U *ptr)
	{
		if (m_ptr != ptr) {
			release();
			init(ptr, &SharedPtr<T>::deleter<U>);
		}
	}

	void reset()
	{
		clear();
	}

	int clear()
	{
		release();
		m_ptr = NULL;
		m_ref_counter = NULL;
		return 0;
	}

	T *get() const
	{
		return m_ptr;
	}

	int CheckNull() const
	{
		int ret = 0;
		if (m_ptr == NULL)
			return -1;
		return ret;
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
	void init(T *ptr, void (*del)(void *))
	{
		m_ptr = ptr;
		if (m_ptr == NULL) {
			m_ref_counter = NULL;
		} else {
			m_ref_counter = (RefCounter *)operator new(sizeof(RefCounter));
			if (m_ref_counter != NULL) {
				m_ref_counter->m_ptr = const_cast<void *>(static_cast<const void *>(ptr));
				m_ref_counter->m_counter = 1;
				m_ref_counter->m_weak_counter = 1;
				m_ref_counter->m_deleter = del;
			} else {
				m_ptr = NULL;
				m_ref_counter = NULL;
			}
		}
	}

	void add_ref()
	{
		if (m_ptr != NULL)
			m_ref_counter->inc_counter();
	}

	void assign(T *ptr, RefCounter *counter)
	{
		if (ptr != m_ptr) {
			release();
			m_ptr = ptr;
			m_ref_counter = counter;
			add_ref();
		}
	}

	void release()
	{
		if (m_ptr != NULL && m_ref_counter->dec_counter() == 1) {
			m_ref_counter->m_deleter(const_cast<void *>(static_cast<const void *>(m_ptr)));
			if (m_ref_counter->dec_weak_counter() == 1)
				delete m_ref_counter;
		}
	}
};

#else
namespace common {

#ifdef PAF_SHARED_PTR_COMMON_COUNTER
namespace detail {

/* the counter block one class for every SharedPtr (web_ui_plugin: the File and JobItem
   releases call one dec_counter, 0x81011684 in 3.650.011-CEX); the object and its deleter
   untyped (name ours) */
struct SharedCounter {
	typedef void (*Deleter)(void *ptr);

	int32_t inc_counter()
	{
		sceAtomicMemoryBarrier();
		int32_t ret = sceAtomicIncrement32Relaxed(&m_counter);
		sceAtomicMemoryBarrier();
		return ret;
	}

	int32_t dec_counter()
	{
		sceAtomicMemoryBarrier();
		int32_t ret = sceAtomicDecrement32Relaxed(&m_counter);
		sceAtomicMemoryBarrier();
		return ret;
	}

	int32_t inc_weak_counter()
	{
		return PAF_SHARED_ATOMIC_INC32(&m_weak_counter);
	}

	/* inline in every release, where dec_counter is called */
	__attribute__((always_inline)) int32_t dec_weak_counter()
	{
		sceAtomicMemoryBarrier();
		int32_t ret = sceAtomicDecrement32Relaxed(&m_weak_counter);
		sceAtomicMemoryBarrier();
		return ret;
	}

	void *m_ptr;
	int32_t m_counter;
	int32_t m_weak_counter;
	Deleter m_deleter;
};

}
#endif

template<class T>
class WeakPtr;

template<class T>
class SharedPtr {
public:
#ifdef PAF_SHARED_PTR_COMMON_COUNTER
	typedef detail::SharedCounter RefCounter;
#else
	struct RefCounter {
		typedef void (*Deleter)(T *ptr);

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
		Deleter m_deleter;
	};
#endif

#ifdef PAF_BUILD_2014
	__attribute__((always_inline)) SharedPtr() : m_ptr(NULL), m_ref_counter(NULL)
#else
	SharedPtr() : m_ptr(NULL), m_ref_counter(NULL)
#endif
	{
	}

	/* Takes ownership of ptr, deleted as the class it was made as (Sony's build has a deleter
	   for each); on no memory for the counter block it holds nothing. */
	/* PAF_SHARED_PTR_INLINE_CTOR: built in place even where the caller is compiled without
	   inlining (web_ui_plugin's StartDirectDownload) */
	template<class U>
#ifdef PAF_SHARED_PTR_INLINE_CTOR
	__attribute__((always_inline))
#endif
	explicit SharedPtr(U *ptr)
	{
		init(ptr, (void (*)(T *))&SharedPtr<U>::DefaultDeleter);
	}

	/* Takes ownership of ptr, deleted through deleter */
	template<class U>
	SharedPtr(U *ptr, void (*deleter)(U *))
	{
		init(ptr, (void (*)(T *))deleter);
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

	/* ptr, kept alive by src's counter block (a pointer into or cast from src's object). */
	template<class U>
	SharedPtr(const SharedPtr<U> &src, T *ptr)
		: m_ptr(ptr), m_ref_counter((RefCounter *)src.m_ref_counter)
	{
		if (m_ptr != NULL)
			m_ref_counter->inc_counter();
	}

	/* What a weak pointer holds while a strong reference remains, else nothing. */
	SharedPtr(const WeakPtr<T> &src) : m_ref_counter(src.m_ref_counter)
	{
		if (m_ref_counter != NULL && m_ref_counter->m_counter != 0) {
			m_ptr = static_cast<T *>(m_ref_counter->m_ptr);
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
						(typename RefCounter::Deleter)&SharedPtr<U>::DefaultDeleter;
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

#ifdef PAF_SHARED_PTR_INLINE_CTOR
	__attribute__((always_inline))
#endif
	T *get() const
	{
		return m_ptr;
	}

	int CheckNull() const
	{
		int ret = 0;
		if (m_ptr == NULL)
			return -1;
		return ret;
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
				m_ref_counter->m_deleter = (typename RefCounter::Deleter)deleter;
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
#endif /* PAF_SHARED_PTR_EXACT_O0 */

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

	WeakPtr &operator=(const WeakPtr &src)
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

/* src's object as a T (a class derived from U), sharing src's counter block */
template<class T, class U>
inline __attribute__((always_inline)) SharedPtr<T> static_pointer_cast(const SharedPtr<U> &src)
{
	return SharedPtr<T>(src, static_cast<T *>(src.get()));
}

}
}

/* SharedPtr<T> taking a U * out of line, where the file otherwise builds that constructor in
   place (PAF_SHARED_PTR_INLINE_CTOR). */
#define PAF_SHARED_PTR_NOINLINE_CTOR_TYPE(T, U) \
	namespace paf { \
	namespace common { \
	template<> template<> inline __attribute__((noinline)) \
	SharedPtr<T>::SharedPtr(U *ptr) \
	{ \
		init(ptr, (void (*)(T *))&SharedPtr<U>::DefaultDeleter); \
	} \
	} \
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
