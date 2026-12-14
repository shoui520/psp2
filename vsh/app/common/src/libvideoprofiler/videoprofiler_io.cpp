/*
 * The module's stream and read cache functions, and the memory and string functions the
 * FFL MP4 reader is given (each takes the reader's context first, and sizes as 64 bits).
 */
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "videoprofiler_ffl_callback.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_read_cache.h"
#include "videoprofiler_stream.h"

/* a buffered reader of the file at path */
int VideoProfilerOpenFileStream(const char *path, VideoProfilerStream **stream)
{
	VideoProfilerBufferedFileReader *reader =
		new (VideoProfilerGetHeap()) VideoProfilerBufferedFileReader;

	if (reader == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;

	VideoProfilerStreamParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.source = path;
	param.size = VIDEO_PROFILER_STREAM_BUFFER_SIZE;
	param.preload = true;
	return reader->Open(&param, stream);
}

int VideoProfilerCreateStream(int type, const void *source, SceUInt32 size, bool truncate,
			      VideoProfilerStream **stream)
{
	if (source == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	SceUInt32 bufferSize = size;
	if (size == 0)
		bufferSize = VIDEO_PROFILER_STREAM_BUFFER_SIZE;

	VideoProfilerStream *created;
	if (type == VIDEO_PROFILER_STREAM_MEMORY)
		created = new (VideoProfilerGetHeap()) VideoProfilerMemoryReader;
	else if (type == VIDEO_PROFILER_STREAM_BUFFERED_FILE)
		created = new (VideoProfilerGetHeap()) VideoProfilerBufferedFileReader;
	else if (type == VIDEO_PROFILER_STREAM_FILE_WRITER)
		created = new (VideoProfilerGetHeap()) VideoProfilerFileWriter;
	else
		created = new (VideoProfilerGetHeap()) VideoProfilerBufferedFileReader;
	if (created == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;

	VideoProfilerStreamParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.source = source;
	param.size = bufferSize;
	param.preload = true;
	param.truncate = truncate;
	return created->Open(&param, stream);
}

int VideoProfilerDestroyStream(VideoProfilerStream *stream)
{
	if (stream == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	stream->Close();
	delete stream;
	return 0;
}

int VideoProfilerStreamTransfer(VideoProfilerStream *stream, void *buffer, SceInt64 size,
				SceInt64 *transferred)
{
	if (stream == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return stream->Transfer(buffer, size, transferred);
}

int VideoProfilerStreamSync(VideoProfilerStream *stream)
{
	if (stream == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return stream->Sync();
}

int VideoProfilerStreamSeek(VideoProfilerStream *stream, SceInt64 offset, int whence)
{
	if (stream == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return stream->Seek(offset, whence);
}

int VideoProfilerStreamTell(VideoProfilerStream *stream, SceInt64 *position)
{
	if (stream == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return stream->Tell(position);
}

int VideoProfilerStreamGetSize(VideoProfilerStream *stream, SceInt64 *size)
{
	if (stream == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return stream->GetSize(size);
}

int VideoProfilerStreamSetSize(VideoProfilerStream *stream, SceInt64 size)
{
	if (stream == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return stream->SetSize(size);
}

void *VideoProfilerFflMalloc(void *, SceUInt64 size)
{
	return g_videoProfilerMalloc(size);
}

void VideoProfilerFflFree(void *, void *ptr)
{
	g_videoProfilerFree(ptr);
}

int VideoProfilerFflStrncmp(void *, const char *string1, const char *string2,
			    SceUInt64 count)
{
	return sce_paf_strncmp(string1, string2, count);
}

/* copies at most count characters, and no more than dstSize unless count fits with its NUL */
char *VideoProfilerFflStrncpy(void *, char *dst, SceUInt64 dstSize, const char *src,
			      SceUInt64 count)
{
	if (dstSize > count + 1)
		dstSize = count;
	return sce_paf_strncpy(dst, src, dstSize);
}

int VideoProfilerFflMemcmp(void *, const void *buffer1, const void *buffer2,
			   SceUInt64 count)
{
	return sce_paf_memcmp(buffer1, buffer2, count);
}

void *VideoProfilerFflMemcpy(void *, void *dst, SceUInt64 dstSize, const void *src,
			     SceUInt64 count)
{
	if (src == NULL || dst == NULL || dstSize < count)
		return NULL;
	return sce_paf_memcpy(dst, src, count);
}

void *VideoProfilerFflMemmove(void *, void *dst, SceUInt64 dstSize, const void *src,
			      SceUInt64 count)
{
	if (src == NULL || dst == NULL || dstSize < count)
		return NULL;
	return sce_paf_memmove(dst, src, count);
}

void *VideoProfilerFflMemset(void *, void *dst, int c, SceUInt64 count)
{
	return sce_paf_memset(dst, c, count);
}

int VideoProfilerCreateFileReadCache(const char *path, VideoProfilerFileReadCache **cache,
				     int cacheSize)
{
	VideoProfilerFileReadCache *created =
		new (VideoProfilerGetHeap()) VideoProfilerFileReadCache;

	if (created == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;

	int ret = created->Open(path, false, cacheSize);
	if (ret != 0) {
		delete created;
		return ret;
	}
	created->Start();
	*cache = created;
	return 0;
}

int VideoProfilerDestroyFileReadCache(VideoProfilerFileReadCache *cache)
{
	if (cache == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	cache->Stop();
	cache->Join();
	delete cache;
	return 0;
}

int VideoProfilerFileReadCacheRead(VideoProfilerFileReadCache *cache, void *buffer,
				   SceInt64 size, SceInt64 *readSize)
{
	if (cache == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return cache->Read(buffer, size, readSize);
}

int VideoProfilerFileReadCacheSeek(VideoProfilerFileReadCache *cache, SceInt64 offset,
				   int whence)
{
	if (cache == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return cache->Seek(offset, whence);
}

int VideoProfilerFileReadCacheTell(VideoProfilerFileReadCache *cache, SceInt64 *position)
{
	if (cache == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return cache->Tell(position);
}

int VideoProfilerFileReadCacheGetSize(VideoProfilerFileReadCache *cache, SceInt64 *size)
{
	if (cache == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	return cache->GetSize(size);
}

int VideoProfilerRemoveFile(const char *path)
{
	return g_videoProfilerFileRemove(path);
}
