/*
 * backup_restore_ring_buffer.cpp: the pipes' ring buffer in a memory block
 * (0x8100475C-0x81004904).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/sysmem.h>
#include <std/string.h>

#include "backup_restore_internal.h"

/* user main memory, read/write */
#define BACKUP_RESTORE_MEMBLOCK_TYPE	0x0C20D060

RingBuffer::RingBuffer(SceSize size, int *error)
{
	int ret;

	*error = 0;
	base = NULL;
	block = sceKernelAllocMemBlock("SceBackupRestoreMemBlock", BACKUP_RESTORE_MEMBLOCK_TYPE, size, NULL);
	if (block < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		*error = block;
		return;
	}
	ret = sceKernelGetMemBlockBase(block, (void **)&base);
	if (ret < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		*error = ret;
		return;
	}
	this->size = size;
	writePos = base;
	readPos = base;
	*error = 0;
}

RingBuffer::~RingBuffer()
{
	if (base != NULL) {
		sceKernelFreeMemBlock(block);
		base = NULL;
	}
}

SceSize RingBuffer::getFreeSize(void)
{
	SceSize free;

	if (readPos > writePos)
		free = readPos - writePos;
	else
		free = (base + size - writePos) + (readPos - base);
	return free - 1;
}

SceSize RingBuffer::getDataSize(void)
{
	if (readPos > writePos)
		return (base + size - readPos) + (writePos - base);
	return writePos - readPos;
}

void RingBuffer::read(void *dst, SceSize size, SceSize *readSize)
{
	SceSize toEnd;
	SceSize n;
	SceSize rest;

	if (size == 0) {
		*readSize = 0;
		return;
	}
	toEnd = base + this->size - readPos;
	n = getDataSize();
	if (n > size)
		n = size;
	sce_paf_memcpy(dst, readPos, n < toEnd ? n : toEnd);
	if (n <= toEnd) {
		*readSize = n;
		readPos += n;
	} else {
		rest = n - toEnd;
		readPos = base;
		sce_paf_memcpy((char *)dst + toEnd, readPos, rest);
		*readSize = n;
		readPos += rest;
	}
}

void RingBuffer::write(const void *src, SceSize size, SceSize *writtenSize)
{
	SceSize toEnd;
	SceSize n;
	SceSize rest;

	if (size == 0) {
		*writtenSize = 0;
		return;
	}
	toEnd = base + this->size - writePos;
	n = getFreeSize();
	if (n > size)
		n = size;
	sce_paf_memcpy(writePos, src, n < toEnd ? n : toEnd);
	if (n <= toEnd) {
		*writtenSize = n;
		writePos += n;
	} else {
		rest = n - toEnd;
		writePos = base;
		sce_paf_memcpy(writePos, (const char *)src + toEnd, rest);
		*writtenSize = n;
		writePos += rest;
	}
}
