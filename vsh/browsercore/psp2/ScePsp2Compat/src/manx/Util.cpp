#include <kernel/processmgr.h>
#include <scetypes.h>
#include <stdlib.h>

extern "C" {

int sceAppMgrSaveSafeMemory(const void *data, SceSize size, SceOff offset);
int sceAppMgrLoadSafeMemory(void *data, SceSize size, SceOff offset);

SceUInt64 ScePsp2Compat_4A90C3A8(void)
{
	return sceKernelGetProcessTimeWide();
}

int scrachpad_save(const void *buf, SceSize size, SceSize offset)
{
	return sceAppMgrSaveSafeMemory(buf, size, offset);
}

int scrachpad_load(void *buf, SceSize size, SceSize offset)
{
	return sceAppMgrLoadSafeMemory(buf, size, offset);
}

size_t malloc_max_inuse_size(void)
{
	struct malloc_managed_size mms = { 0 };
	malloc_stats_fast(&mms);
	return mms.max_inuse_size;
}

size_t malloc_current_inuse_size(void)
{
	struct malloc_managed_size mms = { 0 };
	malloc_stats_fast(&mms);
	return mms.current_inuse_size;
}

}
