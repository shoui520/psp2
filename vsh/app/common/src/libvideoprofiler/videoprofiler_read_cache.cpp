/*
 * SceVideoFileReadCache: a file read through eight blocks of an eighth of the cache size
 * each, the least used block reloaded on a miss.
 */
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "videoprofiler_error.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_os.h"
#include "videoprofiler_read_cache.h"

/* reads stop running ahead of the caller */
void VideoProfilerFileReadCache::DisableReadAhead()
{
	m_running = false;
}

int VideoProfilerFileReadCache::Stop()
{
	m_running = false;
	VideoProfilerSleep(100);
	m_cond.Notify();
	if (m_file != NULL) {
		g_videoProfilerFileClose(m_file);
		m_file = NULL;
	}
	for (int i = 0; i < VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT; i++) {
		if (m_blocks[i].buffer != NULL) {
			g_videoProfilerFree(m_blocks[i].buffer);
			m_blocks[i].buffer = NULL;
		}
	}
	return 0;
}

int VideoProfilerFileReadCache::Open(const char *path, bool running, int cacheSize)
{
	int blockSize = cacheSize / VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT;

	if (m_current != NULL)
		return 0;

	m_mutex.Lock();
	if (g_videoProfilerFileOpen(path, "r", &m_file) != 0) {
		m_mutex.Unlock();
		return VIDEO_PROFILER_ERROR_INTERNAL;
	}

	int ret = g_videoProfilerFileGetstat(path, &m_stat);
	if (ret == 0) {
		for (int i = 0; i < VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT; i++) {
			if (m_blocks[i].buffer == NULL) {
				m_blocks[i].buffer = (SceUChar8 *)g_videoProfilerMemalign(64, blockSize);
				if (m_blocks[i].buffer == NULL) {
					ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
					break;
				}
			}
			m_blocks[i].position = 0;
			m_blocks[i].offset = 0;
			m_blocks[i].validSize = 0;
			m_blocks[i].valid = false;
			m_blocks[i].size = blockSize;
			m_blocks[i].hitCount = 0;
			m_blocks[i].loadCount = 0;
		}
		if (ret == 0) {
			Block *first = &m_blocks[0];
			int readSize;

			ret = ReadBlock(first, blockSize, &readSize);
			first->validSize = readSize;
			m_current = first;
			first->valid = true;
			if (ret == 0) {
				m_current = first;
				m_started = running;
				m_running = running;
				m_mutex.Unlock();
				return ret;
			}
		}
	}

	for (int i = 0; i < VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT; i++) {
		if (m_blocks[i].buffer != NULL) {
			delete[] m_blocks[i].buffer;
			m_blocks[i].buffer = NULL;
		}
	}
	if (m_file != NULL) {
		g_videoProfilerFileClose(m_file);
		m_file = NULL;
	}
	m_mutex.Unlock();
	return ret;
}

/* makes block hold offset, reading the block-aligned part of the file around it */
int VideoProfilerFileReadCache::LoadBlock(Block *block, SceInt64 offset)
{
	SceInt64 size = block->size;
	SceInt64 start = block->offset;
	int readSize = 0;

	if (start > offset || start + size <= offset) {
		SceInt64 aligned = offset;

		if (offset != 0)
			aligned = offset / size * size;
		if (aligned < 0)
			aligned = 0;

		SceInt64 position;
		if (g_videoProfilerFileSeek(m_file, aligned, VIDEO_PROFILER_SEEK_SET, &position) != 0)
			return VIDEO_PROFILER_ERROR_INTERNAL;
		int ret = ReadBlock(block, block->size, &readSize);
		if (ret != 0 || readSize == 0)
			return VIDEO_PROFILER_ERROR_INTERNAL;
		block->validSize = readSize;
		block->valid = true;
		block->offset = aligned;
		start = aligned;
	}
	block->position = offset - start;
	return 0;
}

/* the block holding offset, else an unused block, else the least used one */
VideoProfilerFileReadCache::Block *VideoProfilerFileReadCache::FindBlock(SceInt64 offset)
{
	Block *block = FindLoadedBlock(offset);

	if (block != NULL)
		return block;

	Block *found = m_current;
	SceUInt32 least = 0xFFFFFFFF;
	for (int i = 0; i < VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT; i++) {
		if (m_blocks[i].validSize == 0)
			return &m_blocks[i];
		if (least > m_blocks[i].hitCount) {
			found = &m_blocks[i];
			least = m_blocks[i].hitCount;
		}
	}
	return found;
}

int VideoProfilerFileReadCache::Seek(SceInt64 offset, int whence)
{
	m_mutex.Lock();

	Block *current = m_current;
	SceInt64 position = 0;
	m_seekCount++;
	if (whence == VIDEO_PROFILER_SEEK_SET)
		position = offset;
	else if (whence == VIDEO_PROFILER_SEEK_CUR)
		position = current->offset + current->position + offset;
	else if (whence == VIDEO_PROFILER_SEEK_END)
		position = m_stat.size - offset;
	if (position < 0)
		position = 0;
	else if (position > m_stat.size)
		position = m_stat.size;

	Block *block = FindBlock(position);
	int ret = LoadBlock(block, position);
	if (m_current != block)
		m_current = block;
	m_mutex.Unlock();
	return ret;
}

int VideoProfilerFileReadCache::Tell(SceInt64 *position)
{
	*position = m_current->offset + m_current->position;
	return 0;
}

int VideoProfilerFileReadCache::GetSize(SceInt64 *size)
{
	*size = m_stat.size;
	return 0;
}

int VideoProfilerFileReadCache::Read(void *buffer, SceInt64 size, SceInt64 *readSize)
{
	SceUChar8 *dst = (SceUChar8 *)buffer;
	int left = size;

	*readSize = 0;
	m_readCount++;
	m_mutex.Lock();

	int ret = 0;
	while (left > 0) {
		Block *block = m_current;
		int position = block->position;
		int blockSize = block->size;

		if (position < block->validSize) {
			int count = left;

			if (left > blockSize - position)
				count = blockSize - position;
			sce_paf_memcpy(dst, block->buffer + position, count);
			block->position += count;
			block->hitCount++;
			*readSize += count;
			left -= count;
			dst += count;
		} else {
			Block *next = FindBlock(block->offset + blockSize);

			ret = LoadBlock(next, block->offset + block->size);
			if (ret != 0)
				break;
			m_current = next;
		}
	}
	m_mutex.Unlock();
	m_cond.Notify();
	return ret;
}

/* the block after block, the first after the last */
VideoProfilerFileReadCache::Block *VideoProfilerFileReadCache::GetNextBlock(Block *block)
{
	for (int i = 0; i < VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT; i++) {
		if (block == &m_blocks[i]) {
			int next = 0;

			if (i != VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT - 1)
				next = i + 1;
			return &m_blocks[next];
		}
	}
	return NULL;
}

void VideoProfilerFileReadCache::EntryFunction()
{
	m_threadMutex.Lock();
	m_running = false;
	m_threadMutex.Unlock();
}
