/*
 * musiccore_heap.cpp: local heap allocator accessors for musiccore_plugin
 * (3.650.011-CEX: 0x811D3484..0x811D34BF).
 */
#include "musiccore_heap.h"
#include "musiccore_bufpool.h"
#include "musiccore_thread_mgr.h"
#include <allocator/heap_allocator.h>

paf::memory::HeapAllocator *g_musicCoreHeap = NULL;

static int g_musicCoreCodecAtracFactory = 0;
static int g_musicCoreCodecMp3Factory = 0;
static int g_musicCoreCodecWavFactory = 0;
static int g_musicCoreCodecMp4Factory = 0;

/* 0x811F7604 */
__attribute__((noinline)) void *musicCoreCodecMp4GetFactory()
{
	return &g_musicCoreCodecMp4Factory;
}

/* 0x811F760E */
__attribute__((noinline)) uint32_t musicCoreCodecMp4QueryStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	*parserStack = 0xD400u;
	*decoderStack = 0x13400u;
	*mgrStack = 0x4000u;
	return 0x4000u;
}

/* 0x811F8C7C */
__attribute__((noinline)) void *musicCoreCodecMp3GetFactory()
{
	return &g_musicCoreCodecMp3Factory;
}

/* 0x811F8C86 */
__attribute__((noinline)) uint32_t musicCoreCodecMp3QueryStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	*parserStack = 0xD400u;
	*decoderStack = 0x12400u;
	*mgrStack = 0x4000u;
	return 0x4000u;
}

/* 0x811FA248 */
__attribute__((noinline)) uint32_t musicCoreCodecWavQueryStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	*parserStack = 0xD400u;
	*decoderStack = 0u;
	*mgrStack = 0x4000u;
	return 0x4000u;
}

/* 0x811FAE28 */
__attribute__((noinline)) void *musicCoreCodecAtracGetFactory()
{
	return &g_musicCoreCodecAtracFactory;
}

/* 0x811FAE32 */
__attribute__((noinline)) uint32_t musicCoreCodecAtracQueryStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	(void)decoderStack;
	*parserStack = 0xD400u;
	*mgrStack = 0x4000u;
	return 0x4000u;
}

/* 0x811EA39C */
__attribute__((noinline)) uint32_t musicCoreCodecAtracGetStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	if (musicCoreCodecAtracGetFactory() != NULL)
		return musicCoreCodecAtracQueryStackSizes(parserStack, decoderStack, mgrStack);
	return 0;
}

/* 0x811EA4FC */
__attribute__((noinline)) uint32_t musicCoreCodecMp4GetStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	if (musicCoreCodecMp4GetFactory() != NULL)
		return musicCoreCodecMp4QueryStackSizes(parserStack, decoderStack, mgrStack);
	return 0;
}

/* 0x811EA658 */
__attribute__((noinline)) uint32_t musicCoreCodecMp3GetStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	if (musicCoreCodecMp3GetFactory() != NULL)
		return musicCoreCodecMp3QueryStackSizes(parserStack, decoderStack, mgrStack);
	return 0;
}

/* 0x811EA7B4 */
__attribute__((noinline)) uint32_t musicCoreCodecWavGetStackSizes(
	uint32_t *parserStack, uint32_t *decoderStack, uint32_t *mgrStack)
{
	if (&g_musicCoreCodecWavFactory != NULL)
		return musicCoreCodecWavQueryStackSizes(parserStack, decoderStack, mgrStack);
	return 0;
}

/* 0x811E9212 */
__attribute__((noinline)) void musicCoreGetThreadSpecs(
	MusicCoreThreadSpec *specs, uint32_t *ioCount)
{
	if (specs == NULL || *ioCount < 4u) {
		*ioCount = 0;
		return;
	}

	uint32_t maxParser = 0;
	uint32_t maxDecoder = 0;
	uint32_t maxMgr = 0;
	uint32_t p = 0;
	uint32_t d = 0;
	uint32_t m = 0;

	musicCoreCodecMp4GetStackSizes(&p, &d, &m);
	if (p != 0) maxParser = p;
	if (d != 0) maxDecoder = d;
	if (m != 0) maxMgr = m;

	musicCoreCodecMp3GetStackSizes(&p, &d, &m);
	if (maxParser < p) maxParser = p;
	if (maxDecoder < d) maxDecoder = d;
	if (maxMgr < m) maxMgr = m;

	musicCoreCodecWavGetStackSizes(&p, &d, &m);
	if (maxParser < p) maxParser = p;
	if (maxDecoder < d) maxDecoder = d;
	if (maxMgr < m) maxMgr = m;

	musicCoreCodecAtracGetStackSizes(&p, &d, &m);
	if (maxParser < p) maxParser = p;
	if (maxDecoder < d) maxDecoder = d;
	if (maxMgr < m) maxMgr = m;

	specs[0].name = "SceShellMusicCoreCacheIo";
	specs[0].priority = 0x100000F1;
	specs[0].stackSize = 0x2000u;

	specs[1].name = "SceShellMusicCoreParser";
	specs[1].priority = 0x100000F0;
	specs[1].stackSize = maxParser;

	specs[2].name = "SceShellMusicCoreDecoder";
	specs[2].priority = 0x100000EE;
	specs[2].stackSize = maxDecoder;

	specs[3].name = "SceShellMusicCoreDecoderManager";
	specs[3].priority = 0x100000E9;
	specs[3].stackSize = maxMgr;

	*ioCount = 4u;
}

/* 0x811D3484 */
paf::memory::HeapAllocator *musicCoreGetAllocator()
{
	return g_musicCoreHeap;
}

/* 0x811D3490 */
void *musicCoreMalloc(SceSize size)
{
	if (g_musicCoreHeap != NULL)
		return g_musicCoreHeap->sce_paf_malloc(size);
	return NULL;
}

/* 0x811D34AA */
void musicCoreFree(void *ptr)
{
	if (g_musicCoreHeap != NULL)
		g_musicCoreHeap->sce_paf_free(ptr);
}

/* 0x811D34C0 */
void musicCoreHeapInit()
{
	if (g_musicCoreHeap != NULL) {
		delete g_musicCoreHeap;
		g_musicCoreHeap = NULL;
	}
	g_musicCoreHeap = new paf::memory::HeapAllocator(
		NULL, 0x2A8000u, "SceShellMusicCoreLocalHeap", NULL);
	MusicCoreBufPoolMgr::GetInstance()->Init();
	uint32_t specCount = 4u;
	MusicCoreThreadSpec specs[4];
	musicCoreGetThreadSpecs(specs, &specCount);
	MusicCoreThreadMgr::GetInstance()->InitSlots(specs, specCount);
}

/* 0x811D3552 */
void musicCoreHeapTerm()
{
	MusicCoreThreadMgr::GetInstance()->DestroySlots();
	MusicCoreBufPoolMgr::GetInstance()->Destroy();
	if (g_musicCoreHeap != NULL) {
		delete g_musicCoreHeap;
		g_musicCoreHeap = NULL;
	}
}
