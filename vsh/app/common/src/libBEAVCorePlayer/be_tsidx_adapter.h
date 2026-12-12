/*
 * BECore's indexing adapter ("tsidxadapter://<source URL>"): plays a TS file while a thread
 * ("SceBeTsIdxAdapterIndexing") copies it through a tsidx writer that builds its frame index,
 * and reads it back through a tsidx reader that never runs ahead of the indexed bytes. The
 * class, member and option names are ours: Sony's binary carries only the scheme, the thread
 * name and the URL formats.
 */
#ifndef BE_TSIDX_ADAPTER_H
#define BE_TSIDX_ADAPTER_H

#include <scetypes.h>
#include "be_stream.h"
#include "be_tsidx_stream.h"

#define BE_TSIDX_ADAPTER_SCHEME		"tsidxadapter://"
#define BE_TSIDX_ADAPTER_URL_SIZE	1024
#define BE_TSIDX_ADAPTER_WRITER_URL	"tsidx:///NULLSTREAM/"

#define BE_TSIDX_ADAPTER_THREAD_NAME	"SceBeTsIdxAdapterIndexing"
#define BE_TSIDX_ADAPTER_STACK_SIZE	0x10000

/* The option defaults: read 512 packets at a time once 2 MiB are indexed. */
#define BE_TSIDX_ADAPTER_MIN_INDEXED	0x200000
#define BE_TSIDX_ADAPTER_READ_SIZE	96256
#define BE_TSIDX_ADAPTER_PRIORITY	160

/* The reader's and writer's open modes: read, or write, plus 8 for a new index. */
#define BE_TSIDX_ADAPTER_READER_PERM	3
#define BE_TSIDX_ADAPTER_READER_PERM_NEW 11
#define BE_TSIDX_ADAPTER_WRITER_PERM	2
#define BE_TSIDX_ADAPTER_WRITER_PERM_NEW 10

/* Retries of an empty source read before a partial packet is given up. */
#define BE_TSIDX_ADAPTER_READ_RETRIES	10
/* What the adapter reports before it is opened: readable. */
#define BE_TSIDX_ADAPTER_CAPABILITIES	1

/* Where the index of a source is kept and how it is opened. */
typedef struct BeTsIdxSource {
	char url[BE_TSIDX_ADAPTER_URL_SIZE];
	const BeStreamOption *option;
	int optionSize;
} BeTsIdxSource;

/* What an adapter is opened with, passed in place of its BeStreamOption. */
typedef struct BeTsIdxAdapterOption {
	BeTsIdxAdapterOption() { Clear(); }
	void Clear()
	{
		streamOption = 0;
		minIndexed = BE_TSIDX_ADAPTER_MIN_INDEXED;
		readSize = BE_TSIDX_ADAPTER_READ_SIZE;
		packetSize = BE_TS_PACKET_SIZE;
		newIndex = false;
		threadPriority = BE_TSIDX_ADAPTER_PRIORITY;
		indexSource = 0;
		reuseIndex = false;
	}

	BeTsIdxStreamOption *streamOption;
	int minIndexed;			/* bytes indexed before the start can be read */
	int readSize;
	int packetSize;
	bool newIndex;
	int threadPriority;
	BeTsIdxSource *indexSource;	/* 0: the source itself */
	bool reuseIndex;		/* read an existing complete index in place */
} BeTsIdxAdapterOption;

class BeTsIdxAdapter : public BeIndexedStream {
public:
	BeTsIdxAdapter();
	virtual ~BeTsIdxAdapter();

	static int GetVersion() { return 4; }
	static bool IsKindOf(int kind)
	{
		return kind == BE_STREAM_KIND_INDEXED || kind == BE_STREAM_KIND_LIVE_CONTROL ||
		       kind == BE_STREAM_KIND_RANDOM_ACCESS || kind == BE_STREAM_KIND;
	}
	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/* The playback controls and index queries are the reader's. */
	virtual int GetSpeed()
	{
		return GetLiveControl() ? GetLiveControl()->GetSpeed() : 0;
	}
	virtual bool FastForward(int speed)
	{
		return GetLiveControl() ? GetLiveControl()->FastForward(speed) : false;
	}
	virtual bool Rewind(int speed)
	{
		return GetLiveControl() ? GetLiveControl()->Rewind(speed) : false;
	}
	virtual bool RequestStart(int position)
	{
		return GetLiveControl() ? GetLiveControl()->RequestStart(position) : false;
	}
	virtual bool ResumePlayer()
	{
		return GetLiveControl() ? GetLiveControl()->ResumePlayer() : false;
	}
	virtual bool PausePlayer()
	{
		return GetLiveControl() ? GetLiveControl()->PausePlayer() : false;
	}
	virtual int GetCurrentTime()
	{
		return GetLiveControl() ? GetLiveControl()->GetCurrentTime() : -1;
	}
	virtual int GetDuration()
	{
		return GetLiveControl() ? GetLiveControl()->GetDuration() : 0;
	}
	virtual int GetTimeAtOffset(SceUInt64 offset)
	{
		return GetLiveControl() ? GetLiveControl()->GetTimeAtOffset(offset) : -1;
	}
	virtual SceInt64 GetOffsetAtTime(int time)
	{
		return GetIndexedStream() ? GetIndexedStream()->GetOffsetAtTime(time) : -1;
	}
	virtual bool LoadIndex()
	{
		return GetIndexedStream() ? GetIndexedStream()->LoadIndex() : false;
	}
	virtual bool GetFirstPts(SceUInt64 *pts)
	{
		return GetIndexedStream() ? GetIndexedStream()->GetFirstPts(pts) : false;
	}
	virtual bool GetLastPts(SceUInt64 *pts)
	{
		return GetIndexedStream() ? GetIndexedStream()->GetLastPts(pts) : false;
	}
	virtual bool SetMarkPts(SceUInt64 pts)
	{
		return GetIndexedStream() ? GetIndexedStream()->SetMarkPts(pts) : false;
	}
	virtual int GetIndexedDuration()
	{
		return GetIndexedStream() ? GetIndexedStream()->GetIndexedDuration() : -1;
	}
	virtual bool IsInSync(BeRandomAccessStream *stream)
	{
		return GetIndexedStream() ? GetIndexedStream()->IsInSync(stream) : true;
	}
	virtual int SetEndOffset(SceUInt64 offset)
	{
		return GetIndexedStream() ? GetIndexedStream()->SetEndOffset(offset) : 0;
	}
	virtual int GetHeaderRange(SceUInt64 *offset)
	{
		return GetIndexedStream() ? GetIndexedStream()->GetHeaderRange(offset) : -1;
	}
	virtual int ReadHeader(void *buffer, int size)
	{
		return GetIndexedStream() ? GetIndexedStream()->ReadHeader(buffer, size) : -1;
	}

	virtual bool Open(const char *url, int perm, const BeStreamOption *option);
	virtual void Close();
	virtual bool IsOpen();
	virtual SceInt64 Read(void *buffer, SceUInt32 size);
	virtual SceInt64 Write(const void *buffer, SceUInt32 size);
	virtual SceInt64 GetSize();
	virtual SceInt64 GetPosition();
	virtual bool IsAvailable();
	virtual int Flush();
	virtual SceInt64 Seek(SceInt64 offset, int whence);
	virtual bool IsSeekable()
	{
		return m_reader ? m_reader->IsSeekable() : false;
	}
	virtual SceInt64 ReadAt(void *buffer, SceUInt32 size, SceInt64 offset)
	{
		return m_reader ? m_reader->ReadAt(buffer, size, offset) : -1;
	}
	/* Sony's adapter forwards positioned writes to the reader's ReadAt. */
	virtual SceInt64 WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset)
	{
		return m_reader ? m_reader->ReadAt((void *)buffer, size, offset) : -1;
	}
	virtual BeIndexedStream *GetIndexedStream()
	{
		return m_reader;
	}
	virtual BeLiveControl *GetLiveControl()
	{
		return m_reader;
	}

	static bool IsTsIdxAdapterUrl(const char *url);
	/* A stream for a tsidxadapter:// URL; 0 for any other URL. */
	static BeStream *Create(const char *url);

	void IndexThread();
	static int IndexThreadEntry(SceSize argSize, void *argBlock);

private:
	BeRandomAccessStream *m_source;
	BeTsIdxStream *m_reader;
	BeTsIdxStream *m_writer;
	SceUID m_thread;
	bool m_open;
	bool m_indexing;
	int m_mutex;
	SceInt64 m_indexedSize;
	SceInt64 m_size;
	char *m_buffer;
	BeTsIdxAdapterOption m_option;
};

#endif
