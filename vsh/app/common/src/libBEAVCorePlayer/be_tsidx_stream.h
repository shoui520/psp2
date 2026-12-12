/*
 * BECore's indexed transport stream ("tsidx://<source URL>"): reads a TS file through the frame
 * index stored beside it ("<source>.tsidx"), and, opened for writing, demultiplexes the packets
 * written to it to build that index. It offers the trick-play controls (fast forward, rewind,
 * jumps to a time) on top of the index. The class, member and option names are ours: Sony's
 * binary carries only the scheme and the index file name format.
 */
#ifndef BE_TSIDX_STREAM_H
#define BE_TSIDX_STREAM_H

#include <scetypes.h>
#include "be_os.h"
#include "be_stream.h"
#include "be_ts_demuxer.h"
#include "be_ts_index.h"

#define BE_TSIDX_SCHEME			"tsidx://"
#define BE_TSIDX_SCHEME_SIZE		8
#define BE_TSIDX_INDEX_URL_SIZE		256
#define BE_TSIDX_INDEX_URL_FORMAT	"%s.tsidx"

/* The defaults: the index file is opened for reading and writing, with a 1 MiB frame buffer. */
#define BE_TSIDX_INDEX_PERM		3
#define BE_TSIDX_FRAME_BUFFER_SIZE	0x100000

/* Playback speeds in percent: normal, and the first fast-forward and rewind steps. */
#define BE_TSIDX_SPEED_NORMAL		100
#define BE_TSIDX_SPEED_FORWARD		200
#define BE_TSIDX_SPEED_REWIND		(-200)

/* The stream's capability bits. */
#define BE_TSIDX_CAPABILITIES		0x1183

/* The PSI seen so far (m_psiFlags): PAT and PMT sections started and parsed. */
#define BE_TSIDX_PSI_PAT_SECTION	0x1
#define BE_TSIDX_PSI_PMT_SECTION	0x2
#define BE_TSIDX_PSI_PAT		0x4
#define BE_TSIDX_PSI_PMT		0x8
#define BE_TSIDX_PSI_ALL		0xF

/* The demuxer's packet block pool. */
#define BE_TSIDX_DEMUXER_BLOCKS		5
#define BE_TSIDX_DEMUXER_GROW_BLOCKS	5
#define BE_TSIDX_DEMUXER_FREE_BLOCKS	15

/* Transforms the packets read or written (a descrambler); slot 2 is the only one called. */
class BeTsIdxTransform {
public:
	virtual ~BeTsIdxTransform() {}
	virtual int Process(const void *source, void *destination, int size) = 0;
};

/* What a tsidx stream is opened with, passed in place of its BeStreamOption. */
typedef struct BeTsIdxStreamOption {
	BeTsIdxTransform *transform;
	const BeStreamOption *sourceOption;
	int sourceOptionSize;
	const BeStreamOption *indexOption;
	int indexOptionSize;
	int indexPerm;
	char indexUrl[BE_TSIDX_INDEX_URL_SIZE];
	SceUInt32 frameBufferSize;
	bool sequential;		/* read the source without positioning it on the index */
	bool positioned;		/* the source reads at positions (ReadAt) */
	bool indexOnly;			/* writes only build the index */
	int packetHeaderSize;		/* bytes before each packet's sync byte */
	bool packetHeaderBeforeSync;

	BeTsIdxStreamOption()
	{
		Clear();
	}

	void Clear()
	{
		transform = 0;
		sourceOption = 0;
		indexOption = 0;
		sourceOptionSize = 0;
		indexOptionSize = 0;
		frameBufferSize = BE_TSIDX_FRAME_BUFFER_SIZE;
		sequential = false;
		positioned = false;
		indexOnly = false;
		packetHeaderSize = 0;
		packetHeaderBeforeSync = false;
		indexPerm = BE_TSIDX_INDEX_PERM;
		g_beClibMemset(indexUrl, 0, sizeof(indexUrl));
	}
} BeTsIdxStreamOption;

/* The last frame a trick-play read returned and how often it was repeated. */
typedef struct BeTsIdxFrame {
	void Clear()
	{
		entry.Clear();
		repeats = 0;
	}

	BeTsIdxFrame()
	{
		entry.Clear();
		Clear();
	}

	BeTsIndexEntry entry;
	int repeats;
} BeTsIdxFrame;

class BeTsIdxStream : public BeIndexedStream, public BeMp2sysDemuxerListener,
		      public BeMp2sysPesListener {
public:
	BeTsIdxStream();
	virtual ~BeTsIdxStream();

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

	virtual int GetSpeed();
	virtual bool FastForward(int speed);
	virtual bool Rewind(int speed);
	virtual bool RequestStart(int position);
	virtual bool ResumePlayer();
	virtual bool PausePlayer();
	virtual int GetCurrentTime();
	virtual int GetDuration();
	virtual int GetTimeAtOffset(SceUInt64 offset);
	virtual SceInt64 GetOffsetAtTime(int time);
	virtual bool LoadIndex();
	virtual bool GetFirstPts(SceUInt64 *pts);
	virtual bool GetLastPts(SceUInt64 *pts);
	virtual bool SetMarkPts(SceUInt64 pts);
	virtual int GetIndexedDuration();
	virtual bool IsInSync(BeRandomAccessStream *stream);
	virtual int SetEndOffset(SceUInt64 offset);
	virtual int GetHeaderRange(SceUInt64 *offset);
	virtual int ReadHeader(void *buffer, int size);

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
		return m_sourcePositioned;
	}
	virtual SceInt64 WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset);
	virtual SceInt64 ReadAt(void *buffer, SceUInt32 size, SceInt64 offset);
	virtual BeIndexedStream *GetIndexedStream()
	{
		return this;
	}
	virtual BeLiveControl *GetLiveControl()
	{
		return this;
	}

	/* A stream for a tsidx:// URL; 0 for any other URL. */
	static BeStream *Create(const char *url);
	void PreloadIndex();

	virtual void OnDemuxerEvent(int event, BeMp2sysPidInfo *pidInfo);
	virtual void OnPesHeader(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo);
	virtual void OnPesPayload(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo, const void *data,
				  int size);

private:
	/* The size of one packet with its header. */
	int GetPacketSize() const
	{
		int packetSize = BE_TS_PACKET_SIZE;

		if (m_option.packetHeaderSize > 0)
			packetSize = m_option.packetHeaderSize + BE_TS_PACKET_SIZE;
		return packetSize;
	}

	BeRandomAccessStream *m_source;
	BeTsIndex m_index;
	int m_speed;
	bool m_open;
	BeTsDemuxer *m_demuxer;
	BeTsIdxStreamOption m_option;
	SceUInt32 m_psiFlags;
	int m_programPid;
	SceUInt64 m_patOffset;
	int m_psiSize;
	SceUInt64 m_endOffset;
	bool m_playing;
	bool m_headerDone;
	int m_headerRead;
	int m_videoPid;
	int m_videoStreamType;
	BeTsIndexFrameBuffer m_frames;
	int m_mutex;
	SceUInt64 m_lastPts;
	BeTsIndexScanner *m_scanner;
	bool m_sourcePositioned;
	BeTsIdxFrame m_lastFrame;
};

#endif
