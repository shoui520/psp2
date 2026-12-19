#ifndef WP_CV_ALLOC_COMPAT_H
#define WP_CV_ALLOC_COMPAT_H

#include <stddef.h>
#include <stdlib.h>

class WpCvAllocator;
class WpCvDefaultAllocator;
class WpCvHeapAllocator;

class WpCharaAllocator {
public:
	virtual ~WpCharaAllocator() {}
	virtual void *allocateRaw(size_t size) = 0;
	virtual void *allocateRawAligned(size_t alignment, size_t size) = 0;
	virtual void *reallocateRaw(void *ptr, size_t size) = 0;
	virtual void deallocateRaw(void *ptr) = 0;
	virtual void *allocate(size_t size, const char *file, int line) = 0;
	virtual void *allocateAligned(size_t alignment, size_t size, const char *file, int line) = 0;
	virtual void *reallocate(void *ptr, size_t size, const char *file, int line) = 0;
	virtual void deallocate(void *ptr, const char *file, int line) = 0;
};

extern WpCharaAllocator *g_wpCharaAllocator;

class WpCvAllocator {
public:
	virtual ~WpCvAllocator() {}
	virtual void *allocate(size_t size, const char *file, int line) = 0;
	virtual void *allocateAligned(size_t size, size_t alignment, const char *file, int line) = 0;
	virtual void *reallocate(void *ptr, size_t size, const char *file, int line) = 0;
	virtual void *reallocateAligned(void *ptr, size_t size, size_t alignment, const char *file, int line) = 0;
	virtual void deallocate(void *ptr, const char *file, int line) = 0;
};

class WpCvDefaultAllocator : public WpCvAllocator {
public:
	~WpCvDefaultAllocator() {}
	void *allocate(size_t size, const char *, int) { return malloc(size); }
	void *allocateAligned(size_t size, size_t alignment, const char *, int) { return memalign(alignment, size); }
	void *reallocate(void *ptr, size_t size, const char *, int) { return realloc(ptr, size); }
	void *reallocateAligned(void *ptr, size_t size, size_t alignment, const char *, int)
	{
		return reallocalign(ptr, size, alignment);
	}
	void deallocate(void *ptr, const char *, int) { if (ptr) free(ptr); }
};

class WpCvHeapAllocator : public WpCvAllocator {
public:
	~WpCvHeapAllocator() {}
	void *allocate(size_t size, const char *file, int line)
	{
		return g_wpCharaAllocator->allocate(size, file, line);
	}
	void *allocateAligned(size_t size, size_t alignment, const char *file, int line)
	{
		return g_wpCharaAllocator->allocateAligned(alignment, size, file, line);
	}
	void *reallocate(void *ptr, size_t size, const char *file, int line)
	{
		return g_wpCharaAllocator->reallocate(ptr, size, file, line);
	}
	void *reallocateAligned(void *ptr, size_t size, size_t, const char *file, int line)
	{
		return g_wpCharaAllocator->reallocate(ptr, size, file, line);
	}
	void deallocate(void *ptr, const char *file, int line)
	{
		g_wpCharaAllocator->deallocate(ptr, file, line);
	}
};

extern WpCvAllocator *g_wpCvAllocator;
extern WpCvDefaultAllocator g_wpCvDefaultAllocator;
extern WpCvHeapAllocator g_wpCvHeapAllocator;

extern "C" {
void *cvAllocDebug(size_t alignment, size_t size, const char *file, int line);
void cvFreeDebug(void *ptr, const char *file, int line);
WpCvAllocator *wpCvSetAllocator(WpCvAllocator *allocator);
}

#endif
