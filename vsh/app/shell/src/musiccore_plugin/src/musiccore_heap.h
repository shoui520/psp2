/*
 * musiccore_heap.h: local heap allocator accessors for musiccore_plugin
 * (3.650.011-CEX: 0x811D3484..0x811D34BF).
 */
#ifndef MUSICCORE_HEAP_H
#define MUSICCORE_HEAP_H

#include <stddef.h>
#include <scetypes.h>

namespace paf {
namespace memory {
class HeapAllocator;
}
}

paf::memory::HeapAllocator *musicCoreGetAllocator();
void *musicCoreMalloc(SceSize size);
void musicCoreFree(void *ptr);
void musicCoreHeapInit();
void musicCoreHeapTerm();

extern int g_musicCoreCodecWavFactory;
void *musicCoreCodecMp4GetFactory();
void *musicCoreCodecMp3GetFactory();
void *musicCoreCodecAtracGetFactory();

#endif /* MUSICCORE_HEAP_H */
