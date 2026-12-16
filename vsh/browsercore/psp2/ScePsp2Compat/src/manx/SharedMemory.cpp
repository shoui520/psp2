#include <manx/SharedMemory.h>
#include <manx/GlobalStorage.h>
#include <kernel.h>
#include <stdio.h>
#include <string.h>

namespace Manx {

char *MemoryPool::makePoolName(int index, char *buf)
{
	snprintf(buf, 0x20, "SceManxMemoryPool%x", index);
	return buf;
}

bool MemoryPool::allocate(size_t size, SharedMemory::Handle *handle)
{
	*handle = SharedMemory::INVALID_HANDLE;
	bool result = false;

	sceKernelLockLwMutex(&m_mutex, 1, 0);
	for (int i = 0; i < 32; ++i) {
		if (m_slots[i].refCount == -1) {
			SceKernelAllocMemBlockOpt opt;
			memset(&opt, 0, sizeof(opt));
			opt.size = sizeof(opt);
			opt.attr = 0x4000;

			char name[32];
			makePoolName(i, name);

			SceSize alignedSize = ((size - 1) & ~0xfffU) + 0x1000;
			SceUID uid = sceKernelAllocMemBlock(name, 0x0c20d060, alignedSize, &opt);
			if (uid >= 0) {
				m_slots[i].size = size;
				m_slots[i].refCount = 1;
				m_slots[i].memBlock = uid;
				*handle = i;
				result = true;
			}
			break;
		}
	}
	sceKernelUnlockLwMutex(&m_mutex, 1);

	return result;
}

MemoryPool *MemoryPool::get()
{
	GlobalStorage *storage = GlobalStorage::get();
	if (!storage)
		return 0;
	return reinterpret_cast<MemoryPool *>(storage->sharedMemoryArea);
}

bool SharedMemory::allocate(size_t size, Handle *handle)
{
	return MemoryPool::get()->allocate(size, handle);
}

void MemoryPool::free(SharedMemory::Handle handle)
{
	sceKernelLockLwMutex(&m_mutex, 1, 0);
	if (m_slots[handle].refCount > 0) {
		if (--m_slots[handle].refCount == 0) {
			sceKernelFreeMemBlock(m_slots[handle].memBlock);
			m_slots[handle].refCount = -1;
		}
	}
	sceKernelUnlockLwMutex(&m_mutex, 1);
}

void SharedMemory::free(Handle handle)
{
	MemoryPool::get()->free(handle);
}

SharedMemory::Handle MemoryPool::duplicate(SharedMemory::Handle handle)
{
	sceKernelLockLwMutex(&m_mutex, 1, 0);
	if (m_slots[handle].refCount > 0)
		++m_slots[handle].refCount;
	sceKernelUnlockLwMutex(&m_mutex, 1);
	return handle;
}

SharedMemory::Handle SharedMemory::duplicate(Handle handle)
{
	return MemoryPool::get()->duplicate(handle);
}

bool MemoryPool::map(SharedMemory::Handle handle, SharedMemory::Protection protection, size_t *size, void **data)
{
	(void)protection;
	sceKernelLockLwMutex(&m_mutex, 1, 0);
	int ret = sceKernelGetMemBlockBase(m_slots[handle].memBlock, data);
	*size = m_slots[handle].size;
	sceKernelUnlockLwMutex(&m_mutex, 1);
	return ret >= 0;
}

SharedMemory *SharedMemory::map(Handle handle, Protection protection)
{
	size_t size;
	void *data = 0;
	if (!MemoryPool::get()->map(handle, protection, &size, &data))
		return 0;
	return new SharedMemoryPSP2(size, data);
}

bool MemoryPool::init()
{
	if (sceKernelCreateLwMutex(&m_mutex, "SceManxMemoryPoolSlots", 0x2002, 0, 0) < 0)
		return false;

	sceKernelLockLwMutex(&m_mutex, 1, 0);
	for (int i = 0; i < 32; ++i)
		m_slots[i].refCount = -1;
	sceKernelUnlockLwMutex(&m_mutex, 1);

	return true;
}

} // namespace Manx
