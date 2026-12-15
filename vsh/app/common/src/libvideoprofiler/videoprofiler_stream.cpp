/*
 * Byte streams the MP4 and thumbnail readers take their data from: a file read through
 * blocks, a file written through, a file read through one buffer, and a memory buffer.
 */
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "videoprofiler_file.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_stream.h"

static SceInt64 Distance(SceInt64 a, SceInt64 b)
{
	SceInt64 high = a;
	SceInt64 low = b;

	if (b > a) {
		high = b;
		low = a;
	}
	return high - low;
}

/* fills the block nearest offset (or the empty one) with the file from offset */
int VideoProfilerFileReader::Load(SceInt64 offset)
{
	VideoProfilerFileStreamState *state = m_state;

	if (state == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	VideoProfilerStreamBlock *target = NULL;
	for (SceUInt32 i = 0; i < VIDEO_PROFILER_STREAM_BLOCK_COUNT; i++) {
		if (state->blocks[i].offset == -1) {
			target = &state->blocks[i];
			break;
		}
		if (state->blocks[i].offset == offset) {
			state->blocks[i].position = 0;
			state->current = &state->blocks[i];
			return 0;
		}
		if (target == NULL ||
		    Distance(offset, target->offset) > Distance(offset, state->blocks[i].offset))
			target = &state->blocks[i];
	}
	if (target == NULL || target->buffer == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;

	SceInt64 position;
	int ret = g_videoProfilerFileSeek(state->file, offset, VIDEO_PROFILER_SEEK_SET, &position);
	if (ret != 0)
		return ret;

	int readSize;
	ret = g_videoProfilerFileRead(m_state->file, target->buffer, m_state->blockSize, &readSize);
	target->loadCount++;
	if (ret != 0)
		return ret;
	target->offset = offset;
	target->validSize = readSize;
	target->position = 0;
	m_state->current = target;
	return ret;
}

int VideoProfilerFileReader::Open(const VideoProfilerStreamParam *param,
				  VideoProfilerStream **stream)
{
	VideoProfilerFileStat stat;

	if (param->source == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	if (m_state != NULL) {
		delete m_state;
		m_state = NULL;
	}

	int ret = 0;
	m_state = new (VideoProfilerGetHeap()) VideoProfilerFileStreamState;
	if (m_state != NULL) {
		m_state->file = NULL;
		ret = g_videoProfilerFileOpen((const char *)param->source, "r", &m_state->file);
		if (ret == 0)
			ret = g_videoProfilerFileGetstat((const char *)param->source, &stat);
		if (ret == 0) {
			VideoProfilerFileStreamState *state = m_state;

			state->size = stat.size;
			state->blockSize = param->size;
			state->current = NULL;
			state->readCount = 0;
			state->writable = false;

			bool allocated = true;
			for (SceUInt32 i = 0; i < VIDEO_PROFILER_STREAM_BLOCK_COUNT; i++) {
				VideoProfilerStreamBlock *block = &m_state->blocks[i];

				if (m_state->blockSize != 0) {
					block->buffer = (SceUChar8 *)_ZnajPN3paf6memory13HeapAllocatorE(
						m_state->blockSize, VideoProfilerGetHeap());
					if (block->buffer == NULL) {
						allocated = false;
						break;
					}
				} else {
					block->buffer = NULL;
				}
				block->position = VIDEO_PROFILER_STREAM_BUFFER_SIZE + 1;
				block->offset = -1;
				block->loadCount = 0;
				block->hitCount = 0;
			}
			if (allocated && (!param->preload || (ret = Load(0)) == 0)) {
				*stream = this;
				return 0;
			}
		}
	}
	if (m_state != NULL)
		Close();
	return ret;
}

int VideoProfilerFileReader::Close()
{
	if (m_state == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	g_videoProfilerFileClose(m_state->file);
	for (SceUInt32 i = 0; i < VIDEO_PROFILER_STREAM_BLOCK_COUNT; i++) {
		if (m_state->blocks[i].buffer != NULL) {
			delete[] m_state->blocks[i].buffer;
			m_state->blocks[i].buffer = NULL;
		}
		m_state->blocks[i].buffer = NULL;
	}
	if (m_state != NULL) {
		delete m_state;
		m_state = NULL;
	}
	return 0;
}

int VideoProfilerFileReader::Transfer(void *buffer, SceInt64 size, SceInt64 *transferred)
{
	VideoProfilerFileStreamState *state = m_state;

	if (state == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	SceUChar8 *dst = (SceUChar8 *)buffer;
	VideoProfilerStreamBlock *block = state->current;
	SceUInt32 total = 0;
	state->readCount++;
	while (size != 0) {
		SceUInt32 position = block->position;

		if (position < block->validSize) {
			SceUInt32 count = size;

			if (position + size > block->validSize)
				count = block->validSize - position;
			sce_paf_memcpy(dst, block->buffer + block->position, count);
			position = block->position + count;
			block->position = position;
			dst += count;
			total += count;
			size -= count;
			state = m_state;
		}
		if (position < state->blockSize) {
			if (position >= block->validSize)
				break;
		} else {
			SceInt64 next = block->offset + state->blockSize;
			int ret = Load(next);

			if (ret != 0) {
				block->offset = next;
				return ret;
			}
			state = m_state;
			block = state->current;
		}
	}
	*transferred = total;
	return 0;
}

int VideoProfilerFileReader::Sync()
{
	return VIDEO_PROFILER_ERROR_INVALID_OPERATION;
}

int VideoProfilerFileReader::Seek(SceInt64 offset, int whence)
{
	VideoProfilerFileStreamState *state = m_state;

	if (state == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	VideoProfilerStreamBlock *block = state->current;
	paf::File *file = state->file;
	SceInt64 position;
	SceInt64 start;
	int ret;

	if (whence == VIDEO_PROFILER_SEEK_SET) {
		SceUInt64 blockSize = state->blockSize;

		start = block->offset;
		position = offset;
		if (offset > 0 && position > (SceInt64)state->size)
			position = state->size;
		if (position < 0)
			position = 0;
		if (position < start || position >= start + (SceInt64)blockSize) {
			SceInt64 blockStart = position / (SceInt64)blockSize * blockSize;

			ret = Load(blockStart);
			if (ret != 0) {
				block->offset = blockStart;
				return ret;
			}
			block = m_state->current;
			start = block->offset;
		}
		block->position = position - start;
		return 0;
	}

	if (whence == VIDEO_PROFILER_SEEK_CUR) {
		SceUInt32 current = block->position;
		SceInt64 target = current + offset;

		if (offset >= 0 ? target < (SceInt64)state->blockSize && target >= current
				: target <= current) {
			block->position = target;
			return 0;
		}

		g_videoProfilerFileTell(file, &position);
		target = position + offset;
		state = m_state;
		if (offset < 0) {
			if (position < target)
				target = 0;
		} else {
			if (position > target)
				target = state->size;
			if (target > (SceInt64)state->size)
				target = state->size;
		}
		position = target;
		start = block->offset;
		SceUInt64 blockSize = state->blockSize;
		if (target < start || target >= start + (SceInt64)blockSize) {
			SceInt64 blockStart = target / (SceInt64)blockSize * blockSize;

			ret = Load(blockStart);
			if (ret != 0) {
				block->offset = blockStart;
				return ret;
			}
			block = m_state->current;
			target = position;
			start = block->offset;
		}
		block->position = target - start;
		return 0;
	}

	if (whence == VIDEO_PROFILER_SEEK_END) {
		SceInt64 size = state->size;

		if (offset > 0)
			offset = 0;
		else if (offset < 0 && -offset > size)
			offset = -size;
		return Seek(size + offset, VIDEO_PROFILER_SEEK_SET);
	}
	return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
}

int VideoProfilerFileReader::Tell(SceInt64 *position)
{
	if (m_state == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	VideoProfilerStreamBlock *block = m_state->current;
	if (block == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	*position = block->offset + block->position;
	return 0;
}

int VideoProfilerFileReader::GetSize(SceInt64 *size)
{
	if (m_state == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	*size = m_state->size;
	return 0;
}

int VideoProfilerFileWriter::Open(const VideoProfilerStreamParam *param,
				  VideoProfilerStream **stream)
{
	if (param == NULL || param->source == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	VideoProfilerFileStat stat;
	m_state = new (VideoProfilerGetHeap()) VideoProfilerFileStreamState;
	if (m_state == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;

	m_state->file = NULL;
	if (g_videoProfilerFileOpenWithTruncate((const char *)param->source, "w", param->truncate,
						&m_state->file) != 0)
		return VIDEO_PROFILER_ERROR_INTERNAL;
	if (g_videoProfilerFileGetstat((const char *)param->source, &stat) != 0) {
		Close();
		return VIDEO_PROFILER_ERROR_INTERNAL;
	}

	VideoProfilerFileStreamState *state = m_state;
	state->size = stat.size;
	state->writtenSize = stat.size;
	state->blockSize = 0;
	state->current = NULL;
	state->readCount = 0;
	state->writable = true;
	*stream = this;
	return 0;
}

int VideoProfilerFileWriter::Close()
{
	if (m_state == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	g_videoProfilerFileClose(m_state->file);
	if (m_state != NULL) {
		delete m_state;
		m_state = NULL;
	}
	return 0;
}

int VideoProfilerFileWriter::Transfer(void *buffer, SceInt64 size, SceInt64 *transferred)
{
	paf::File *file = m_state->file;
	int writtenSize = 0;

	int ret = g_videoProfilerFileWrite(file, buffer, size, &writtenSize);
	if (ret == 0)
		g_videoProfilerFileFlush(file);
	*transferred = writtenSize;
	return ret;
}

int VideoProfilerFileWriter::Sync()
{
	return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
}

int VideoProfilerFileWriter::Seek(SceInt64 offset, int whence)
{
	SceInt64 position = 0;

	return g_videoProfilerFileSeek(m_state->file, offset, whence, &position);
}

int VideoProfilerFileWriter::Tell(SceInt64 *position)
{
	return g_videoProfilerFileTell(m_state->file, position);
}

int VideoProfilerFileWriter::GetSize(SceInt64 *)
{
	return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
}

int VideoProfilerBufferedFileReader::Open(const VideoProfilerStreamParam *param,
					  VideoProfilerStream **stream)
{
	if (param->source == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	if (m_buffer != NULL) {
		delete[] m_buffer;
		m_buffer = NULL;
	}

	VideoProfilerFileStat stat;
	SceUInt32 bufferSize = VIDEO_PROFILER_STREAM_BUFFER_SIZE;
	SceUInt32 position = VIDEO_PROFILER_STREAM_BUFFER_SIZE + 1;
	if (param->size != 0) {
		bufferSize = param->size;
		position = param->size + 1;
	}
	m_bufferSize = bufferSize;
	m_position = position;
	m_buffer = (SceUChar8 *)_ZnajPN3paf6memory13HeapAllocatorE(bufferSize, VideoProfilerGetHeap());
	if (m_buffer == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;

	int ret = g_videoProfilerFileOpen((const char *)param->source, "r", &m_file);
	if (ret != 0 || (ret = g_videoProfilerFileGetstat((const char *)param->source, &stat)) != 0) {
		if (m_buffer != NULL)
			Close();
		return ret;
	}
	m_size = stat.size;
	*stream = this;
	return 0;
}

int VideoProfilerBufferedFileReader::Close()
{
	if (m_buffer == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	int ret = g_videoProfilerFileClose(m_file);
	if (m_buffer != NULL) {
		delete[] m_buffer;
		m_buffer = NULL;
	}
	return ret;
}

/* reads the buffer from m_bufferOffset */
int VideoProfilerBufferedFileReader::Fill()
{
	if (m_size < (SceUInt64)m_bufferOffset)
		return VIDEO_PROFILER_ERROR_INTERNAL;

	SceUInt32 size = m_bufferSize;
	SceInt64 position = 0;
	Tell(&position);
	int ret = g_videoProfilerFileRead(m_file, m_buffer, size, &m_validSize);
	m_position = 0;
	return ret;
}

int VideoProfilerBufferedFileReader::Transfer(void *buffer, SceInt64 size, SceInt64 *transferred)
{
	if (buffer == NULL || transferred == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	SceUChar8 *dst = (SceUChar8 *)buffer;
	SceUChar8 *end = dst + (SceUInt32)size;
	SceUInt32 remaining = size;
	int total = 0;
	int ret = 0;
	do {
		if (m_position >= (SceUInt32)m_validSize) {
			if (m_bufferOffset >= 0)
				m_bufferOffset += m_bufferSize;
			else
				m_bufferOffset = 0;
			ret = Fill();
			if (ret != 0)
				break;
			m_position = 0;
		}

		SceUInt32 count = m_validSize - m_position;
		if (count > remaining)
			count = remaining;
		if (dst + count > end || dst < buffer)
			return VIDEO_PROFILER_ERROR_FAILED;
		sce_paf_memcpy(dst, m_buffer + m_position, count);
		total += count;
		remaining -= count;
		m_position += count;
		dst += count;
		if (remaining == 0)
			break;
	} while ((SceUInt32)m_validSize >= m_bufferSize || m_position < (SceUInt32)m_validSize);
	*transferred = total;
	return ret;
}

int VideoProfilerBufferedFileReader::Sync()
{
	return VIDEO_PROFILER_ERROR_INVALID_OPERATION;
}

int VideoProfilerBufferedFileReader::Seek(SceInt64 offset, int whence)
{
	if (m_size < (SceUInt64)offset)
		return VIDEO_PROFILER_ERROR_INTERNAL;

	if (m_bufferOffset >= 0 && offset >= m_bufferOffset &&
	    offset < m_bufferOffset + m_bufferSize) {
		m_position = offset - m_bufferOffset;
		return 0;
	}

	SceInt64 position;
	int ret = g_videoProfilerFileSeek(m_file, offset, whence, &position);
	if (ret != 0)
		return ret;
	m_bufferOffset = offset;
	m_validSize = 0;
	return Fill();
}

int VideoProfilerBufferedFileReader::Tell(SceInt64 *position)
{
	return g_videoProfilerFileTell(m_file, position);
}

int VideoProfilerBufferedFileReader::GetSize(SceInt64 *)
{
	return VIDEO_PROFILER_ERROR_INVALID_OPERATION;
}

int VideoProfilerMemoryReader::Open(const VideoProfilerStreamParam *param,
				    VideoProfilerStream **stream)
{
	if (param == NULL || param->source == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	m_data = (const SceUChar8 *)param->source;
	*stream = this;
	m_size = param->size;
	return 0;
}

int VideoProfilerMemoryReader::Close()
{
	return 0;
}

int VideoProfilerMemoryReader::Transfer(void *buffer, SceInt64 size, SceInt64 *transferred)
{
	SceInt64 position = m_position;

	if (position >= m_size)
		return VIDEO_PROFILER_ERROR_INTERNAL;

	int count = size;
	if (size + position > m_size)
		count = m_size - position;
	sce_paf_memcpy(buffer, m_data + position, count);
	m_position += count;
	*transferred = count;
	return 0;
}

int VideoProfilerMemoryReader::Sync()
{
	return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
}

int VideoProfilerMemoryReader::Seek(SceInt64 offset, int whence)
{
	switch (whence) {
	case VIDEO_PROFILER_SEEK_SET:
		m_position = offset;
		return 0;
	case VIDEO_PROFILER_SEEK_CUR:
		m_position += offset;
		if (m_position > m_size)
			m_position = m_size;
		if (m_position < 0)
			m_position = 0;
		return 0;
	case VIDEO_PROFILER_SEEK_END:
		m_position = m_size - offset;
		return 0;
	}
	return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
}

int VideoProfilerMemoryReader::Tell(SceInt64 *position)
{
	*position = m_position;
	return 0;
}

int VideoProfilerMemoryReader::GetSize(SceInt64 *size)
{
	*size = m_size;
	return 0;
}
