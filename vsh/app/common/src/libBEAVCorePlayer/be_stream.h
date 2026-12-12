/*
 * BECore's byte streams: the sequential stream interface the player's sources read through, the
 * random-access stream that adds seeking and positioned reads, and the HTTP stream on top of
 * SimpleVITAHttp.
 */
#ifndef BE_STREAM_H
#define BE_STREAM_H

#include <scetypes.h>
#include "be_object.h"

#define BE_STREAM_KIND			10000000
#define BE_STREAM_KIND_RANDOM_ACCESS	10010000
#define BE_STREAM_KIND_LIVE_CONTROL	10020000
#define BE_STREAM_KIND_INDEXED		10030000

#define BE_STREAM_URL_SIZE		4096

/* Capability and open-mode bits. */
#define BE_STREAM_READ			0x01
#define BE_STREAM_WRITE			0x02
#define BE_STREAM_RANDOM_ACCESS		0x80
#define BE_STREAM_LIVE_CONTROL		0x100	/* GetLiveControl gives the playback controls */
#define BE_STREAM_AU_SOURCE		0x4000	/* the stream hands out access units */

#define BE_STREAM_PERM_READ		1

#define BE_STREAM_SEEK_SET		0
#define BE_STREAM_SEEK_CUR		1
#define BE_STREAM_SEEK_END		2

class LsEventListener;
class BeLiveControl;
class BeLiveStats;
class BeIndexedStream;
class BeAuSource;
struct SimpleVITAHttpConfig;
class SimpleVITAHttp;

/* The options a stream is opened with ("istreamoption"). */
typedef struct BeStreamOption {
	int listenerId;
	LsEventListener *listener;
	const SimpleVITAHttpConfig *httpConfig;
} BeStreamOption;

class BeStream : public BeObject {
public:
	BeStream();
	virtual ~BeStream();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_STREAM_KIND;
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

	virtual bool Open(const char *url, int perm, const BeStreamOption *option) = 0;
	virtual void Close() = 0;
	virtual bool IsOpen() = 0;
	virtual SceInt64 Read(void *buffer, SceUInt32 size) = 0;
	virtual SceInt64 Write(const void *buffer, SceUInt32 size) = 0;
	virtual SceInt64 GetSize() = 0;
	virtual SceInt64 GetPosition() = 0;
	virtual bool IsAvailable() = 0;

	/*
	 * Optional controls and live-stream interface queries. The names are ours: Sony's
	 * binary carries none, and the pass-through source only calls Flush after IsAvailable.
	 */
	virtual int Flush()
	{
		return 0;
	}
	virtual int Sync()
	{
		return 0;
	}
	virtual BeLiveControl *GetLiveControl()
	{
		return 0;
	}
	virtual BeIndexedStream *GetIndexedStream()
	{
		return 0;
	}
	/* The stream's own access units, when it carries them already split. */
	virtual BeAuSource *GetAuSource()
	{
		return 0;
	}
	virtual BeLiveStats *GetLiveStats()
	{
		return 0;
	}

	/* The stream's capability bits (BE_STREAM_READ, BE_STREAM_RANDOM_ACCESS); the name is ours. */
	SceUInt32 GetCapabilities() const
	{
		return m_capabilities;
	}

	const char *GetUrl() const
	{
		return m_url;
	}

	/* The permission bits the stream was opened with; the name is ours. */
	SceUInt32 GetOpenMode() const
	{
		return m_openMode;
	}

protected:
	char m_url[BE_STREAM_URL_SIZE];
	SceUInt32 m_capabilities;
	SceUInt32 m_openMode;
};

class BeRandomAccessStream : public BeStream {
public:
	BeRandomAccessStream();

	static int GetVersion()
	{
		return 2;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_STREAM_KIND_RANDOM_ACCESS || kind == BE_STREAM_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_KIND_RANDOM_ACCESS;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	virtual SceInt64 Seek(SceInt64 offset, int whence) = 0;
	virtual bool IsSeekable()
	{
		return false;
	}
	virtual SceInt64 ReadAt(void *buffer, SceUInt32 size, SceInt64 offset)
	{
		return -1;
	}
	virtual SceInt64 WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset)
	{
		return -1;
	}
};

/*
 * The playback controls a stream can offer the player (GetLiveControl): trick play on an
 * indexed transport stream, segment control on an HLS live stream. The names are ours; the
 * HLS stream implements the trick-play slots as no-ops.
 */
class BeLivePlayback {
public:
	virtual ~BeLivePlayback() {}
	virtual int GetSpeed() = 0;
	virtual bool FastForward(int speed) = 0;
	virtual bool Rewind(int speed) = 0;
	virtual bool RequestStart(int position) = 0;
};

class BeLiveControl : public BeLivePlayback, public BeObject {
public:
	virtual ~BeLiveControl() {}
	static int GetVersion() { return 1; }
	static bool IsKindOf(int kind) { return kind == BE_STREAM_KIND_LIVE_CONTROL; }
	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_KIND_LIVE_CONTROL;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
	virtual bool ResumePlayer() = 0;
	virtual bool PausePlayer() = 0;
	virtual int GetCurrentTime() = 0;
	virtual int GetDuration() = 0;
	virtual int GetTimeAtOffset(SceUInt64 offset) = 0;
};

struct BeAuTimes;

/*
 * The access units of a stream that carries them already split, for the AV source to answer the
 * AU manager with. No stream of the library has them; the names are ours.
 */
class BeAuSource : public BeObject {
public:
	/* The next AU of the stream: its times, where it sits in the stream and its size. */
	virtual bool GetAu(int streamId, int streamKind, BeAuTimes *times, SceUInt64 *position,
		SceUInt32 *size, bool *isKey, bool *hasTimes) = 0;
	/* The AU went to no decoder. */
	virtual void PutBackAu(int streamId, int streamKind, BeAuTimes times, SceUInt64 position,
		SceUInt32 size) = 0;
	/* The stream ended at times. */
	virtual bool EndStream(int streamId, int streamKind, BeAuTimes *times) = 0;
};

class BeLiveStats {
public:
	virtual ~BeLiveStats() {}
	virtual int GetAverageBufferPercent() = 0;
	virtual int GetSegmentStart() = 0;
};

/*
 * A random-access stream over a transport stream with a frame index (GetIndexedStream): the
 * playback controls plus the index queries. Times are in milliseconds, PTS in 90 kHz ticks.
 * The names are ours.
 */
class BeIndexedStream : public BeLiveControl, public BeRandomAccessStream {
public:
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
		iface->kind = BE_STREAM_KIND_INDEXED;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}
	virtual SceInt64 GetOffsetAtTime(int time) = 0;
	virtual bool LoadIndex() = 0;
	virtual bool GetFirstPts(SceUInt64 *pts) = 0;
	virtual bool GetLastPts(SceUInt64 *pts) = 0;
	virtual bool SetMarkPts(SceUInt64 pts) = 0;
	virtual int GetIndexedDuration() = 0;
	virtual bool IsInSync(BeRandomAccessStream *stream) = 0;
	virtual int SetEndOffset(SceUInt64 offset) = 0;
	virtual int GetHeaderRange(SceUInt64 *offset) = 0;
	virtual int ReadHeader(void *buffer, int size) = 0;
};

#define BE_STREAM_PERM_WRITE 2
#define BE_STREAM_PERM_APPEND 4
#define BE_STREAM_PERM_TRUNCATE 8

class BeFileStream : public BeRandomAccessStream {
public:
	BeFileStream();
	virtual ~BeFileStream();
	static BeStream *Create(const char *url);
	static int GetVersion() { return 2; }
	static bool IsKindOf(int kind)
	{
		return kind == BE_STREAM_KIND_RANDOM_ACCESS || kind == BE_STREAM_KIND;
	}
	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	virtual bool Open(const char *url, int perm, const BeStreamOption *option);
	virtual void Close();
	virtual bool IsOpen();
	virtual SceInt64 Read(void *buffer, SceUInt32 size);
	virtual SceInt64 Write(const void *buffer, SceUInt32 size);
	virtual SceInt64 GetSize();
	virtual SceInt64 GetPosition();
	virtual bool IsAvailable() { return m_file != -1; }
	virtual int Flush();
	virtual SceInt64 Seek(SceInt64 offset, int whence);
	virtual bool IsSeekable() { return true; }
	virtual SceInt64 ReadAt(void *buffer, SceUInt32 size, SceInt64 offset);
	virtual SceInt64 WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset);

private:
	SceUID m_file;
	SceInt64 m_size;
	SceInt64 m_position;
	int m_mutex;
};

typedef BeStream *(*BeStreamCreator)(const char *url);

#define BE_NULL_STREAM_URL	"/NULLSTREAM/"
#define BE_STREAM_SOURCE_URL_SIZE	1024

/* What a null stream opens behind itself, passed in place of its BeStreamOption. */
typedef struct BeStreamSource {
	char url[BE_STREAM_SOURCE_URL_SIZE];
	int perm;
	const BeStreamOption *option;
} BeStreamSource;

/*
 * The stream at BE_NULL_STREAM_URL: an empty stream counting the bytes passed through it, or,
 * given a BeStreamSource, a stream forwarding to the stream opened from that source.
 */
class BeNullStream : public BeRandomAccessStream {
public:
	BeNullStream();
	virtual ~BeNullStream();
	static BeStream *Create(const char *url);
	static int GetVersion() { return 2; }
	static bool IsKindOf(int kind)
	{
		return kind == BE_STREAM_KIND_RANDOM_ACCESS || kind == BE_STREAM_KIND;
	}
	virtual bool GetInterface(BeInterface *iface)
	{
		if (!this || !iface)
			return false;
		iface->object = this;
		iface->kind = BE_STREAM_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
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
	virtual int Sync();
	virtual SceInt64 Seek(SceInt64 offset, int whence);
	virtual bool IsSeekable();
	virtual SceInt64 ReadAt(void *buffer, SceUInt32 size, SceInt64 offset);
	virtual SceInt64 WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset);

private:
	bool m_open;
	SceInt64 m_position;
	BeStream *m_source;
};
bool beStreamInit();
bool beStreamTerm();
bool beStreamRegister(BeStreamCreator creator);
bool beStreamUnregister(BeStreamCreator creator);

class BeHttpStream : public BeRandomAccessStream {
public:
	BeHttpStream();
	virtual void Close();
	virtual ~BeHttpStream();

	/* A stream for an http:// or https:// URL; 0 for any other URL. */
	static BeHttpStream *Create(const char *url);

	virtual bool Open(const char *url, int perm, const BeStreamOption *option);
	virtual bool IsOpen()
	{
		return m_opened;
	}
	virtual SceInt64 Read(void *buffer, SceUInt32 size);
	virtual SceInt64 Write(const void *buffer, SceUInt32 size)
	{
		return -1;
	}
	virtual SceInt64 GetSize();
	virtual SceInt64 GetPosition();
	virtual bool IsAvailable()
	{
		return m_opened;
	}
	virtual SceInt64 Seek(SceInt64 offset, int whence);
	virtual bool IsSeekable()
	{
		return true;
	}
	virtual SceInt64 ReadAt(void *buffer, SceUInt32 size, SceInt64 offset);

private:
	BeStreamOption m_option;
	bool m_opened;
	SimpleVITAHttp *m_http;
};

/*
 * A stream for a URL from the registered stream creators; 0 when none takes the URL. The name is
 * ours.
 */
BeStream *beStreamCreate(const char *url);

#endif
