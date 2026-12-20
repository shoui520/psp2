#include "wp_bpm_loader.h"

WpBpmArchiveEntry g_bpmArchives[3] = {
	{ "DATA_GRAPH.BPM", 0, 0, NULL },
	{ "DATA_MAIN.BPM", -1, 0, NULL },
	{ NULL, 0, 0, NULL }
};

void *wpGuiAlloc(size_t size, WpMemAllocator *allocator)
{
	return allocator->allocate(size);
}

void *wpBpmFindResource(int id, int flag)
{
	for (WpBpmArchiveEntry *entry = g_bpmArchives; entry->m_name != NULL; ++entry) {
		void *outPtr;
		if (entry->m_stream->findResource(id, &outPtr, flag) >= 0)
			return outPtr;
	}
	return NULL;
}

void wpBpmReleaseResource(void *ptr)
{
	(void)ptr;
}
