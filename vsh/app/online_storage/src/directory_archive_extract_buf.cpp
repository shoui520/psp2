/*
 * directory_archive_extract_buf.cpp: Static 64-byte-aligned extract buffer initializer
 * (0x81023BD0..0x81023C00).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

/* 0x81023BD0 */
static __attribute__((noinline)) uintptr_t daAlignPtrExtract(uintptr_t addr, uintptr_t align)
{
	return ((addr + align - 1U) / align) * align;
}

static SceUInt8 s_daExtractRawBuf[0x8040];
/* 0x81023BE2 (__sti___) */
void *g_daExtractAlignedBuf = (void *)daAlignPtrExtract((uintptr_t)s_daExtractRawBuf, 64U);
