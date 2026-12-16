#ifndef SKYHOOK_SNC_PLACEMENT_H
#define SKYHOOK_SNC_PLACEMENT_H

#include <xmemory>
#include <utility>
#include <string>

namespace skyhook_detail {

template <class T>
struct PlacementSlot {
	T value;

	inline __attribute__((always_inline)) PlacementSlot()
		: value()
	{
	}

	inline __attribute__((always_inline)) PlacementSlot(const T &arg)
		: value(arg)
	{
	}

	static inline __attribute__((always_inline)) void *operator new(size_t, void *where)
	{
		return where;
	}
};

} /* namespace skyhook_detail */

namespace std {

template <class T>
class allocator<T *> : public _Allocator_base<T *> {
public:
	typedef _Allocator_base<T *> _Mybase;
	typedef typename _Mybase::value_type value_type;
	typedef value_type *pointer;
	typedef value_type &reference;
	typedef const value_type *const_pointer;
	typedef const value_type &const_reference;
	typedef size_t size_type;
	typedef ptrdiff_t difference_type;

	template <class Other>
	struct rebind {
		typedef allocator<Other> other;
	};

	pointer address(reference val) const { return &val; }
	const_pointer address(const_reference val) const { return &val; }

	allocator() _THROW0() {}
	allocator(const allocator<T *> &) _THROW0() {}
	template <class Other>
	allocator(const allocator<Other> &) _THROW0() {}
	template <class Other>
	allocator<T *> &operator=(const allocator<Other> &) { return *this; }

	void deallocate(pointer ptr, size_type) { ::operator delete(ptr); }
	pointer allocate(size_type count) { return _Allocate(count, (pointer)0); }
	pointer allocate(size_type count, const void *) { return allocate(count); }

	void construct(T **ptr)
	{
		new (ptr) skyhook_detail::PlacementSlot<T *>();
	}

	void construct(T **ptr, T *const &val)
	{
		new (ptr) skyhook_detail::PlacementSlot<T *>(val);
	}

	template <class Obj, class Arg>
	void construct(Obj *ptr, Arg &val)
	{
		new (ptr) skyhook_detail::PlacementSlot<Obj>(val);
	}

	template <class Obj, class Arg>
	void construct(Obj *ptr, const Arg &val)
	{
		new (ptr) skyhook_detail::PlacementSlot<Obj>(val);
	}

	template <class U>
	void destroy(U *ptr) { _Destroy(ptr); }

	size_t max_size() const _THROW0()
	{
		size_t count = (size_t)(-1) / sizeof(T *);
		return 0 < count ? count : 1;
	}
};

template <class A, class B>
class allocator<pair<A, B> > : public _Allocator_base<pair<A, B> > {
public:
	typedef _Allocator_base<pair<A, B> > _Mybase;
	typedef typename _Mybase::value_type value_type;
	typedef value_type *pointer;
	typedef value_type &reference;
	typedef const value_type *const_pointer;
	typedef const value_type &const_reference;
	typedef size_t size_type;
	typedef ptrdiff_t difference_type;

	template <class Other>
	struct rebind {
		typedef allocator<Other> other;
	};

	pointer address(reference val) const { return &val; }
	const_pointer address(const_reference val) const { return &val; }

	allocator() _THROW0() {}
	allocator(const allocator<pair<A, B> > &) _THROW0() {}
	template <class Other>
	allocator(const allocator<Other> &) _THROW0() {}
	template <class Other>
	allocator<pair<A, B> > &operator=(const allocator<Other> &) { return *this; }

	void deallocate(pointer ptr, size_type) { ::operator delete(ptr); }
	pointer allocate(size_type count) { return _Allocate(count, (pointer)0); }
	pointer allocate(size_type count, const void *) { return allocate(count); }

	void construct(pair<A, B> *ptr)
	{
		new (ptr) skyhook_detail::PlacementSlot<pair<A, B> >();
	}

	void construct(pair<A, B> *ptr, const pair<A, B> &val)
	{
		new (ptr) skyhook_detail::PlacementSlot<pair<A, B> >(val);
	}

	template <class Obj, class Arg>
	void construct(Obj *ptr, Arg &val)
	{
		new (ptr) skyhook_detail::PlacementSlot<Obj>(val);
	}

	template <class Obj, class Arg>
	void construct(Obj *ptr, const Arg &val)
	{
		new (ptr) skyhook_detail::PlacementSlot<Obj>(val);
	}

	template <class U>
	void destroy(U *ptr) { _Destroy(ptr); }

	size_t max_size() const _THROW0()
	{
		size_t count = (size_t)(-1) / sizeof(pair<A, B>);
		return 0 < count ? count : 1;
	}
};

} /* namespace std */

#define SKYHOOK_INLINE_ALLOC(T) \
namespace std { \
template <> inline void allocator<T>::construct(T *ptr, const T &val) \
{ \
	new (ptr) skyhook_detail::PlacementSlot<T>(val); \
} \
template <> template <> inline void allocator<T>::construct<T, T>(T *ptr, T &val) \
{ \
	new (ptr) skyhook_detail::PlacementSlot<T>(val); \
} \
}

#define SKYHOOK_ALWAYS_INLINE_ALLOC(T) \
namespace std { \
template <> inline __attribute__((always_inline)) void allocator<T>::construct(T *ptr, const T &val) \
{ \
	new (ptr) skyhook_detail::PlacementSlot<T>(val); \
} \
template <> template <> inline __attribute__((always_inline)) void allocator<T>::construct<T, T>(T *ptr, T &val) \
{ \
	new (ptr) skyhook_detail::PlacementSlot<T>(val); \
} \
}

#define SKYHOOK_INLINE_CONSTRUCT(T) \
namespace std { \
template <> inline void _Construct<T, T>(T *ptr, const T &val) \
{ \
	new (ptr) skyhook_detail::PlacementSlot<T>(val); \
} \
}

#define SKYHOOK_ALWAYS_INLINE_CONSTRUCT(T) \
namespace std { \
template <> inline __attribute__((always_inline)) void _Construct<T, T>(T *ptr, const T &val) \
{ \
	new (ptr) skyhook_detail::PlacementSlot<T>(val); \
} \
}

SKYHOOK_INLINE_ALLOC(unsigned char)
SKYHOOK_INLINE_ALLOC(short)
SKYHOOK_INLINE_ALLOC(int)
SKYHOOK_INLINE_ALLOC(unsigned int)
SKYHOOK_INLINE_ALLOC(long)
SKYHOOK_INLINE_ALLOC(unsigned long)
SKYHOOK_INLINE_ALLOC(unsigned long long)
SKYHOOK_INLINE_ALLOC(double)
SKYHOOK_INLINE_ALLOC(std::string)

#endif /* SKYHOOK_SNC_PLACEMENT_H */
