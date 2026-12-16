#ifndef MANX_SHARED_MEMORY_H
#define MANX_SHARED_MEMORY_H

#include <stddef.h>
#include <kernel/threadmgr.h>

namespace Manx {

class SharedMemory {
public:
	typedef int Handle;

	enum {
		INVALID_HANDLE = -1
	};

	enum Protection {
		ReadOnly,
		ReadWrite
	};

	virtual ~SharedMemory() {}

	virtual size_t size() const = 0;
	virtual void *data() const = 0;

	static bool allocate(size_t size, Handle *handle);
	static void free(Handle handle);
	static Handle duplicate(Handle handle);
	static SharedMemory *map(Handle handle, Protection protection);
};

class MemoryPool {
public:
	struct Slot {
		size_t size;
		int refCount;
		SceUID memBlock;
	};

	static char *makePoolName(int index, char *buf);
	bool init();
	bool allocate(size_t size, SharedMemory::Handle *handle);
	void free(SharedMemory::Handle handle);
	SharedMemory::Handle duplicate(SharedMemory::Handle handle);
	bool map(SharedMemory::Handle handle, SharedMemory::Protection protection, size_t *size, void **data);

	static MemoryPool *get();

	SceKernelLwMutexWork m_mutex;
	Slot m_slots[32];
};

class SharedMemoryPSP2 : public SharedMemory {
public:
	SharedMemoryPSP2(size_t size, void *data)
		: m_size(size)
		, m_data(data)
	{
	}

	virtual ~SharedMemoryPSP2() {}

	virtual size_t size() const { return m_size; }
	virtual void *data() const { return m_data; }

private:
	size_t m_size;
	void *m_data;
};

} // namespace Manx

#endif /* MANX_SHARED_MEMORY_H */
