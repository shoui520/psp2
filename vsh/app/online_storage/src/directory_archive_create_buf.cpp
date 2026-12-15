/*
 * directory_archive_create_buf.cpp: Static 64-byte-aligned create buffer initializer
 * (0x81021610..0x8102162C).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

extern SceSize daAlignUp(SceSize value, SceSize align);

static SceUInt8 s_daCreateRawBuf[0x4040];
/* 0x81021610 (__sti___) */
void *g_daCreateAlignedBuf = (void *)(uintptr_t)daAlignUp((SceSize)(uintptr_t)s_daCreateRawBuf, 64U);
