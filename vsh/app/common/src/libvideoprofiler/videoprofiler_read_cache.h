/*
 * SceVideoFileReadCache: a file read through eight blocks of an eighth of the cache size
 * each, the least used block reloaded on a miss.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_READ_CACHE_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_READ_CACHE_H

#include <scetypes.h>
#include <std/string.h>
#include <thread/thread.h>

#include "videoprofiler_file.h"

#define VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT	8

class VideoProfilerFileReadCache : public paf::thread::Thread {
public:
	struct Block {
		SceUChar8 *buffer;
		SceInt64 offset;	/* where buffer starts in the file */
		int position;		/* the next byte to read */
		int validSize;		/* bytes read into buffer; 0 while unused */
		bool valid;
		int size;
		SceUInt32 hitCount;	/* reads served */
		SceUInt32 loadCount;
	};

	VideoProfilerFileReadCache()
		: paf::thread::Thread(0x100000E0, 0x4000, "SceVideoFileReadCache", NULL),
		  m_file(NULL), m_current(NULL), m_running(false), m_seekCount(0), m_readCount(0),
		  m_loadCount(0), m_threadMutex("SceVideoFileReadCache", 0),
		  m_cond(m_threadMutex, "SceVideoFileReadCache", 0),
		  m_mutex("SceVideoFileReadCache", 0)
	{
		sce_paf_memset(m_blocks, 0, sizeof(m_blocks));
	}

	~VideoProfilerFileReadCache()
	{
		if (m_file != NULL)
			Stop();
	}

	void EntryFunction();

	void DisableReadAhead();
	int Stop();
	int Open(const char *path, bool running, int cacheSize);
	int LoadBlock(Block *block, SceInt64 offset);
	Block *FindBlock(SceInt64 offset);
	int Seek(SceInt64 offset, int whence);
	int Tell(SceInt64 *position);
	int GetSize(SceInt64 *size);
	int Read(void *buffer, SceInt64 size, SceInt64 *readSize);
	Block *GetNextBlock(Block *block);

private:
	int ReadBlock(Block *block, int size, int *readSize)
	{
		if (block != NULL)
			block->loadCount++;
		m_loadCount++;
		return g_videoProfilerFileRead(m_file, block->buffer, size, readSize);
	}

	Block *FindLoadedBlock(SceInt64 offset)
	{
		for (int i = 0; i < VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT; i++) {
			Block *block = &m_blocks[i];

			if (offset >= block->offset && offset < block->offset + block->size)
				return block;
		}
		return NULL;
	}

	Block m_blocks[VIDEO_PROFILER_READ_CACHE_BLOCK_COUNT];
	paf::File *m_file;
	VideoProfilerFileStat m_stat;
	Block *m_current;
	bool m_running;
	SceUInt32 m_seekCount;
	SceUInt32 m_readCount;
	SceUInt32 m_loadCount;
	paf::thread::Mutex m_threadMutex;
	paf::thread::Cond m_cond;
	bool m_started;
	paf::thread::Mutex m_mutex;
};

int VideoProfilerCreateFileReadCache(const char *path, VideoProfilerFileReadCache **cache,
				     int cacheSize);
int VideoProfilerDestroyFileReadCache(VideoProfilerFileReadCache *cache);
int VideoProfilerFileReadCacheRead(VideoProfilerFileReadCache *cache, void *buffer,
				   SceInt64 size, SceInt64 *readSize);
int VideoProfilerFileReadCacheSeek(VideoProfilerFileReadCache *cache, SceInt64 offset,
				   int whence);
int VideoProfilerFileReadCacheTell(VideoProfilerFileReadCache *cache, SceInt64 *position);
int VideoProfilerFileReadCacheGetSize(VideoProfilerFileReadCache *cache, SceInt64 *size);
int VideoProfilerRemoveFile(const char *path);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_READ_CACHE_H */
