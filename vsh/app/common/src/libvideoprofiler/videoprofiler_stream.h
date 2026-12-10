/*
 * Byte streams the MP4 and thumbnail readers take their data from: a file read through
 * blocks, a file written through, a file read through one buffer, and a memory buffer.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_STREAM_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_STREAM_H

#include <scetypes.h>

#include "videoprofiler_error.h"

namespace paf {
class File;
}

/* what CreateStream makes */
enum VideoProfilerStreamType {
	VIDEO_PROFILER_STREAM_FILE_WRITER = 1,
	VIDEO_PROFILER_STREAM_MEMORY = 2,
	VIDEO_PROFILER_STREAM_BUFFERED_FILE = 4	/* also made for any other type */
};

/* the default buffer and block size */
#define VIDEO_PROFILER_STREAM_BUFFER_SIZE	0x20000

struct VideoProfilerStreamParam {
	const void *source;	/* a file stream's path, or a memory stream's data */
	int size;		/* a file stream's buffer size, or the memory stream's data size */
	bool preload;		/* a block reader reads its first block on open */
	bool truncate;		/* a writer empties the file */
};

class VideoProfilerStream {
public:
	virtual ~VideoProfilerStream()
	{
	}

	virtual int Open(const VideoProfilerStreamParam *param, VideoProfilerStream **stream) = 0;
	virtual int Close() = 0;
	/* a reader copies size bytes out into buffer; a writer writes buffer out */
	virtual int Transfer(void *buffer, SceInt64 size, SceInt64 *transferred) = 0;
	/* never supported */
	virtual int Sync() = 0;
	virtual int Seek(SceInt64 offset, int whence) = 0;
	virtual int Tell(SceInt64 *position) = 0;
	virtual int GetSize(SceInt64 *size) = 0;
	virtual int SetSize(SceInt64 size) = 0;
};

/* a file block and what of it has been read */
struct VideoProfilerStreamBlock {
	SceUChar8 *buffer;
	SceUInt32 validSize;		/* bytes read into buffer */
	SceUInt32 position;		/* the next byte to copy out */
	SceInt64 offset;		/* where buffer starts in the file; -1 when empty */
	SceUInt64 loadCount;
	SceUInt64 hitCount;
};

#define VIDEO_PROFILER_STREAM_BLOCK_COUNT	1

/* the file and blocks of a block reader or a writer */
struct VideoProfilerFileStreamState {
	paf::File *file;
	SceUInt64 size;
	SceUInt32 blockSize;
	VideoProfilerStreamBlock *current;
	VideoProfilerStreamBlock blocks[VIDEO_PROFILER_STREAM_BLOCK_COUNT];
	SceUInt64 readCount;
	bool writable;
	SceUInt64 writtenSize;
	SceUInt64 reserved;
};

/* reads a file through blocks of the size Open is given */
class VideoProfilerFileReader : public VideoProfilerStream {
public:
	VideoProfilerFileReader() : m_state(NULL), m_size(0)
	{
	}

	int Open(const VideoProfilerStreamParam *param, VideoProfilerStream **stream);
	int Close();
	int Transfer(void *buffer, SceInt64 size, SceInt64 *transferred);
	int Sync();
	int Seek(SceInt64 offset, int whence);
	int Tell(SceInt64 *position);
	int GetSize(SceInt64 *size);
	int SetSize(SceInt64 size)
	{
		m_size = size;
		return 0;
	}

	int Load(SceInt64 offset);

private:
	VideoProfilerFileStreamState *m_state;
	SceInt64 m_size;		/* set by SetSize only; GetSize gives the file's */
};

/* writes through to a file, flushing every write */
class VideoProfilerFileWriter : public VideoProfilerStream {
public:
	VideoProfilerFileWriter() : m_state(NULL)
	{
	}

	int Open(const VideoProfilerStreamParam *param, VideoProfilerStream **stream);
	int Close();
	int Transfer(void *buffer, SceInt64 size, SceInt64 *transferred);
	int Sync();
	int Seek(SceInt64 offset, int whence);
	int Tell(SceInt64 *position);
	int GetSize(SceInt64 *size);
	int SetSize(SceInt64)
	{
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
	}

private:
	VideoProfilerFileStreamState *m_state;
};

/* reads a file through one buffer */
class VideoProfilerBufferedFileReader : public VideoProfilerStream {
public:
	VideoProfilerBufferedFileReader()
		: m_reserved(0), m_size(0), m_buffer(NULL), m_file(NULL), m_bufferSize(0),
		  m_bufferOffset(-1), m_validSize(0), m_position(0)
	{
	}

	int Open(const VideoProfilerStreamParam *param, VideoProfilerStream **stream);
	int Close();
	int Transfer(void *buffer, SceInt64 size, SceInt64 *transferred);
	int Sync();
	int Seek(SceInt64 offset, int whence);
	int Tell(SceInt64 *position);
	int GetSize(SceInt64 *size);
	int SetSize(SceInt64 size)
	{
		m_size = size;
		return 0;
	}

	int Fill();

private:
	int m_reserved;
	SceUInt64 m_size;
	SceUChar8 *m_buffer;
	paf::File *m_file;
	SceUInt32 m_bufferSize;
	SceInt64 m_bufferOffset;	/* -1 before the first read */
	int m_validSize;
	SceUInt32 m_position;
};

/* reads a buffer in memory */
class VideoProfilerMemoryReader : public VideoProfilerStream {
public:
	VideoProfilerMemoryReader() : m_reserved(0), m_data(NULL), m_size(0), m_position(0)
	{
	}

	int Open(const VideoProfilerStreamParam *param, VideoProfilerStream **stream);
	int Close();
	int Transfer(void *buffer, SceInt64 size, SceInt64 *transferred);
	int Sync();
	int Seek(SceInt64 offset, int whence);
	int Tell(SceInt64 *position);
	int GetSize(SceInt64 *size);
	int SetSize(SceInt64)
	{
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
	}

private:
	int m_reserved;
	const SceUChar8 *m_data;
	SceInt64 m_size;
	SceInt64 m_position;
};

int VideoProfilerOpenFileStream(const char *path, VideoProfilerStream **stream);
int VideoProfilerCreateStream(int type, const void *source, SceUInt32 size, bool truncate,
			      VideoProfilerStream **stream);
int VideoProfilerDestroyStream(VideoProfilerStream *stream);
int VideoProfilerStreamTransfer(VideoProfilerStream *stream, void *buffer, SceInt64 size,
				SceInt64 *transferred);
int VideoProfilerStreamSync(VideoProfilerStream *stream);
int VideoProfilerStreamSeek(VideoProfilerStream *stream, SceInt64 offset, int whence);
int VideoProfilerStreamTell(VideoProfilerStream *stream, SceInt64 *position);
int VideoProfilerStreamGetSize(VideoProfilerStream *stream, SceInt64 *size);
int VideoProfilerStreamSetSize(VideoProfilerStream *stream, SceInt64 size);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_STREAM_H */
