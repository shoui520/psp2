#pragma once

#include <new>
#include <stddef.h>
#include <stdint.h>

struct WpMemAllocator {
	virtual ~WpMemAllocator() {}
	virtual void *allocate(size_t size) = 0;
	virtual void *allocateAligned(size_t size, size_t align) = 0;
	virtual void *reallocate(void *ptr, size_t size) = 0;
	virtual void deallocate(void *ptr) = 0;
};

extern WpMemAllocator *g_guiAllocator;

template <typename T>
struct WpGuiAllocator {
	typedef T value_type;
	typedef T *pointer;
	typedef const T *const_pointer;
	typedef T &reference;
	typedef const T &const_reference;
	typedef size_t size_type;
	typedef ptrdiff_t difference_type;

	template <typename U>
	struct rebind {
		typedef WpGuiAllocator<U> other;
	};

	WpGuiAllocator() {}
	template <typename U>
	WpGuiAllocator(const WpGuiAllocator<U> &) {}

	pointer allocate(size_type n, const void * = 0)
	{
		return static_cast<pointer>(g_guiAllocator->allocate(n * sizeof(T)));
	}
	void deallocate(pointer p, size_type)
	{
		g_guiAllocator->deallocate(p);
	}
	size_type max_size() const { return static_cast<size_type>(-1) / sizeof(T); }
	void construct(pointer p, const T &val) { ::new (p) T(val); }
	void destroy(pointer p) { p->~T(); }
};

template <typename T, typename U>
inline bool operator==(const WpGuiAllocator<T> &, const WpGuiAllocator<U> &) { return true; }
template <typename T, typename U>
inline bool operator!=(const WpGuiAllocator<T> &, const WpGuiAllocator<U> &) { return false; }

struct WpBpmBase {
	virtual ~WpBpmBase() {}
	virtual int findResourceInfo();
	virtual int findResource(int id, void **outPtr, int flag);
};

struct WpBpmStreamBase {
	virtual void *getOffsetPtr(int offset);
	virtual ~WpBpmStreamBase() {}
};

struct WpBpmStream : public WpBpmStreamBase, public virtual WpBpmBase {
	WpBpmStream();
	virtual ~WpBpmStream();
	int load(const void *data);
	uint8_t m_streamState[0x80];
};

struct WpBpmArchiveEntry {
	const char *m_name;
	int m_heapIndex;
	void *m_archiveData;
	WpBpmStream *m_stream;
};

extern WpBpmArchiveEntry g_bpmArchives[];

void *wpGuiAlloc(size_t size, WpMemAllocator *allocator);
void wpBpmInitArchives();
void wpBpmTerminateArchives();
void *wpBpmFindResource(int id, int flag);
void wpBpmReleaseResource(void *ptr);
