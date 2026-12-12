/*
 * BECore's progressive-download stream ("pgdnmp4://<source URL>"): a thread copies the source
 * stream into a local cache file through a writer stream while the player reads the cache back
 * through a reader stream. Class, member and option names are ours; Sony's binary carries the
 * scheme, the thread name "SceBePgdnMp4Thread" and the stream roles (source, DestWrite,
 * DestRead) in its messages.
 */
#ifndef BE_PGDN_MP4_STREAM_H
#define BE_PGDN_MP4_STREAM_H

#include <scetypes.h>
#include "be_stream.h"

#define BE_PGDN_MP4_SCHEME		"pgdnmp4://"
#define BE_PGDN_MP4_CACHE_PATH_SIZE	1024
#define BE_PGDN_MP4_COPY_SIZE		0x10000

#define BE_PGDN_MP4_THREAD_PRIORITY	191
#define BE_PGDN_MP4_THREAD_STACK_SIZE	0x8000

/* The cache writer's open mode: read and write, plus 8 when the cache is opened afresh. */
#define BE_PGDN_MP4_WRITER_PERM		3
#define BE_PGDN_MP4_WRITER_PERM_NEW	11

/*
 * The host reports its buffering state and progress through the same interface.
 */
class BePgdnMp4Listener {
public:
	virtual ~BePgdnMp4Listener() {}
	virtual void SetTotalSize(SceUInt64 size) = 0;
	virtual void SetDownloadedSize(SceUInt64 size) = 0;
	virtual bool OnReadBegin() = 0;
	virtual bool OnReadEnd(SceInt64 size) = 0;
	virtual bool IsBuffering() = 0;
	virtual void OnOpen() = 0;
	virtual int GetBufferPercent() = 0;
};

/* What a progressive-download stream is opened with: the three streams' options and the cache. */
typedef struct BePgdnMp4Option {
	const void *sourceOption;
	int sourceOptionSize;
	const void *writerOption;
	int writerOptionSize;
	const void *readerOption;
	int readerOptionSize;
	char cachePath[BE_PGDN_MP4_CACHE_PATH_SIZE];
	bool newCache;
	int threadPriority;
	int threadStackSize;
	BePgdnMp4Listener *listener;
} BePgdnMp4Option;

class BePgdnMp4Stream : public BeRandomAccessStream {
public:
	BePgdnMp4Stream();
	void ClearOption();
	void CloseStreams();
	virtual void Close();
	virtual ~BePgdnMp4Stream();
	bool SetOption(const BePgdnMp4Option *option);
	static bool IsPgdnMp4Url(const char *url);
	virtual bool Open(const char *url, int perm, const BeStreamOption *option);
	virtual bool IsOpen();
	virtual SceInt64 Read(void *buffer, SceUInt32 size);
	virtual SceInt64 ReadAt(void *buffer, SceUInt32 size, SceInt64 offset);
	virtual SceInt64 GetSize();
	virtual SceInt64 GetPosition();
	virtual SceInt64 Seek(SceInt64 offset, int whence);

	/* A stream for a pgdnmp4:// URL; 0 for any other URL. */
	static BePgdnMp4Stream *Create(const char *url);

	void DownloadThread();
	static int DownloadThreadEntry(SceSize argSize, void *argBlock);

	virtual SceInt64 Write(const void *buffer, SceUInt32 size)
	{
		return -1;
	}
	virtual bool IsAvailable()
	{
		return m_opened;
	}

private:
	bool m_opened;
	SceUInt64 m_totalSize;
	SceInt64 m_downloadedSize;
	BeRandomAccessStream *m_source;
	BeRandomAccessStream *m_writer;
	BeRandomAccessStream *m_reader;
	SceUID m_thread;
	int m_mutex;
	const void *m_sourceOption;
	int m_sourceOptionSize;
	const void *m_writerOption;
	int m_writerOptionSize;
	const void *m_readerOption;
	int m_readerOptionSize;
	char m_cachePath[BE_PGDN_MP4_CACHE_PATH_SIZE];
	bool m_newCache;
	int m_threadPriority;
	int m_threadStackSize;
	BePgdnMp4Listener *m_listener;
	void *m_sourceOptionCopy;
	void *m_writerOptionCopy;
	void *m_readerOptionCopy;
	int m_perm;
};

#endif
