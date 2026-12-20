#include "wp_bpm_loader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fios2.h>
#include <libsysmodule.h>

#include "chara.h"

extern int wpCharaInvokeMainService(void);

static SceFiosParams g_fiosParams = SCE_FIOS_PARAMS_INITIALIZER;

WpBpmArchiveEntry g_bpmArchives[3] = {
	{ "DATA_GRAPH.BPM", 0, NULL, NULL },
	{ "DATA_MAIN.BPM", -1, NULL, NULL },
	{ NULL, 0, NULL, NULL }
};

__attribute__((noinline)) void *wpGuiAlloc(size_t size, WpMemAllocator *allocator)
{
	return allocator->allocate(size);
}

void wpBpmInitArchives()
{
	sceSysmoduleLoadModule(SCE_SYSMODULE_FIOS2);
	g_fiosParams.opStorage.pPtr = memalign(SCE_FIOS_OP_STORAGE_ALIGNMENT, 0x8000);
	g_fiosParams.opStorage.length = 0x8000;
	g_fiosParams.chunkStorage.pPtr = memalign(SCE_FIOS_CHUNK_STORAGE_ALIGNMENT, 0x10000);
	g_fiosParams.chunkStorage.length = 0x10000;
	g_fiosParams.fhStorage.pPtr = memalign(SCE_FIOS_FH_STORAGE_ALIGNMENT, 0x4000);
	g_fiosParams.fhStorage.length = 0x4000;
	g_fiosParams.dhStorage.pPtr = memalign(SCE_FIOS_DH_STORAGE_ALIGNMENT, 0x1000);
	g_fiosParams.dhStorage.length = 0x1000;
	sceFiosInitialize(&g_fiosParams);

	for (WpBpmArchiveEntry *entry = g_bpmArchives; entry->m_name != NULL; ++entry) {
		const char *name = entry->m_name;
		char path[256];
		SceFiosFH fh;
		int heapIndex = entry->m_heapIndex;
		sprintf(path, "%s%s", reinterpret_cast<const char *>(wpCharaInvokeMainService()), "HelloFace/");
		strcat(path, name);
		SceInt32 err = sceFiosFHOpenSync(NULL, &fh, path, NULL);
		void *data = NULL;
		if (err != 0) {
			printf("## load failed(%s): %08x\n", name, err);
		} else {
			int size = static_cast<int>(sceFiosFHGetSize(fh));
			if (heapIndex >= 0)
				data = wpCharaAllocAlignedByHeapIndex(16, static_cast<unsigned int>(size), heapIndex);
			else
				data = memalign(16, static_cast<size_t>(size));
			sceFiosFHReadSync(NULL, fh, data, size);
			sceFiosFHCloseSync(NULL, fh);
		}
		entry->m_archiveData = data;
		if (data != NULL) {
			WpBpmStream *raw = static_cast<WpBpmStream *>(wpGuiAlloc(sizeof(WpBpmStream), g_guiAllocator));
			WpBpmStream *stream = NULL;
			if (raw != NULL)
				stream = new (raw) WpBpmStream();
			stream->load(entry->m_archiveData);
			entry->m_stream = stream;
		}
	}
}

void wpBpmTerminateArchives()
{
	for (WpBpmArchiveEntry *entry = g_bpmArchives; entry->m_name != NULL; ++entry) {
		WpBpmStream *stream = entry->m_stream;
		WpMemAllocator *alloc = g_guiAllocator;
		if (stream != NULL) {
			stream->~WpBpmStream();
			alloc->deallocate(stream);
		}
		if (entry->m_heapIndex >= 0)
			wpCharaFreeObject(entry->m_archiveData, NULL);
		else
			free(entry->m_archiveData);
	}
	sceFiosTerminate();
	sceSysmoduleUnloadModule(SCE_SYSMODULE_FIOS2);
	free(g_fiosParams.opStorage.pPtr);
	free(g_fiosParams.chunkStorage.pPtr);
	free(g_fiosParams.fhStorage.pPtr);
	free(g_fiosParams.dhStorage.pPtr);
}

void *wpBpmFindResource(const char *path, int *outSize)
{
	for (WpBpmArchiveEntry *entry = g_bpmArchives; entry->m_name != NULL; ++entry) {
		void *outPtr;
		if (entry->m_stream->loadFile(path, &outPtr, outSize) >= 0)
			return outPtr;
	}
	return NULL;
}

void wpBpmReleaseResource(void *ptr)
{
	(void)ptr;
}
