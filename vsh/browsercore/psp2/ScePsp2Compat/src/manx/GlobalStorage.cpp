#include <manx/GlobalStorage.h>
#include <manx/Pipe.h>
#include <manx/SharedMemory.h>
#include <kernel.h>
#include <string.h>

extern "C" {
SceUID sceKernelOpenMemBlock(const char *name, int flags);
}

namespace Manx {

static GlobalStorage *s_globalStorage = 0;

bool GlobalStorage::init()
{
	if (!reinterpret_cast<MemoryPool *>(sharedMemoryArea)->init())
		return false;
	if (!reinterpret_cast<PipePool *>(pipeArea)->init())
		return false;
	return true;
}

GlobalStorage *GlobalStorage::get()
{
	if (s_globalStorage != 0)
		return s_globalStorage;

	SceUID uid = sceKernelOpenMemBlock("SceManxGlobalStorage", 0x30);
	if (uid >= 0) {
		if (sceKernelGetMemBlockBase(uid, reinterpret_cast<void **>(&s_globalStorage)) < 0)
			return 0;
		return s_globalStorage;
	}

	SceKernelAllocMemBlockOpt opt;
	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = 0x4000;

	uid = sceKernelAllocMemBlock("SceManxGlobalStorage", 0x0c20d060, 0x1000, &opt);
	if (uid < 0)
		return 0;

	if (sceKernelGetMemBlockBase(uid, reinterpret_cast<void **>(&s_globalStorage)) < 0
		|| !s_globalStorage->init()) {
		sceKernelFreeMemBlock(uid);
		return 0;
	}

	return s_globalStorage;
}

} // namespace Manx
