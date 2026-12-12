/*
 * BECore's transport stream index ("TSIDX01"): a file of 24-byte big-endian entries, one per video
 * frame of a recorded transport stream, each giving the frame's presentation time, its byte
 * offset in the stream and its size, after a 56-byte header at the start of the file. The frame
 * scanners find the frames in the video elementary stream and the frame buffer collects a frame's
 * packets until the scanner sees it end.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_TS_INDEX_H
#define BE_TS_INDEX_H

#include <stdint.h>
#include <scetypes.h>
#include "be_os.h"
#include "be_stream.h"

#define BE_TS_INDEX_MAGIC		"TSIDX01"
#define BE_TS_INDEX_MAGIC_SIZE		8
#define BE_TS_INDEX_HEADER_SIZE		56
#define BE_TS_INDEX_ENTRY_SIZE		24
#define BE_TS_PACKET_SIZE		188

/* The 33-bit presentation times wrap at 2^32 in the index; a later time is less than this ahead. */
#define BE_TS_INDEX_PTS_WRAP		0x100000000ULL
#define BE_TS_INDEX_PTS_WINDOW		0xADCEA100ULL
#define BE_TS_INDEX_PTS_PER_MS		90

/* BeTsIndex::Load flags */
#define BE_TS_INDEX_LOAD_HEADER		0x1
#define BE_TS_INDEX_LOAD_ENTRIES	0x2

/* beTsIndexCreateScanner kinds */
#define BE_TS_INDEX_SCANNER_MPEG2	2
#define BE_TS_INDEX_SCANNER_AVC		4

/* beTsIndexFindNal's type when data holds no NAL unit */
#define BE_TS_INDEX_NAL_NONE		120

/* One frame: its presentation time, byte offset and size in the stream. */
#pragma pack(1)
typedef struct BeTsIndexEntry {
	void Clear()
	{
		pts = 0;
		offset = 0;
		size = 0;
		flags = 0;
	}

	/* Clear out of line; Sony's binary keeps it, nothing calls it. */
	void Reset();

	bool IsValid() const
	{
		return pts != 0 || offset != 0 || size != 0;
	}

	SceUInt64 pts;
	SceUInt64 offset;
	SceUInt32 size;
	SceUInt32 flags;
} BeTsIndexEntry;

/*
 * The index file's header; an unknown time is all ones. The marked time lies between the first
 * and last ones. The PSI fields locate the PAT and PMT packets a reader parses before seeking.
 */
typedef struct BeTsIndexHeader {
	BeTsIndexHeader()
	{
		Clear();
	}

	void Clear()
	{
		g_beClibMemset(magic, 0, sizeof(magic));
		firstPts = 0;
		lastPts = 0;
		markPts = 0;
		endOffset = 0;
		psiOffset = ~0ULL;
		psiSize = 0;
		reserved = 0;
	}

	char magic[BE_TS_INDEX_MAGIC_SIZE];
	SceUInt64 firstPts;
	SceUInt64 lastPts;
	SceUInt64 markPts;
	SceUInt64 endOffset;
	SceUInt64 psiOffset;
	SceUInt32 psiSize;
	SceUInt32 reserved;
} BeTsIndexHeader;
#pragma pack()

/* Finds the frames of one video elementary stream. */
class BeTsIndexScanner {
public:
	virtual ~BeTsIndexScanner() {}
	virtual void Reset() {}
	/*
	 * Looks for the end of the frame starting at the next start code in data; once its end is in
	 * data, gives the frame (*frame, *frameSize, nonzero is returned) with *keyFrame set for an
	 * intra frame.
	 */
	virtual int Scan(SceUInt8 *data, int size, SceUInt8 **frame, int *frameSize, bool *keyFrame) = 0;
};

/* Where an MPEG-2 video scan stopped, kept between calls. */
typedef struct BeTsIndexMpeg2State {
	int frameStart;
	int scanOffset;
	SceUInt16 temporalReference;
	SceUInt8 pictureType;
} BeTsIndexMpeg2State;

/* Where an AVC scan stopped, kept between calls. */
typedef struct BeTsIndexAvcState {
	SceUInt8 unspecified;	/* an unspecified NAL unit type was seen */
	SceUInt8 idr;
	SceUInt8 recoveryPoint;
	SceUInt8 primaryPictureType;
	SceUInt32 nalTypes;
	int frameStart;
	int scanOffset;
	int reserved[3];
} BeTsIndexAvcState;

int beTsIndexScanMpeg2(SceUInt8 *data, int size, SceUInt8 **frame, int *frameSize,
		       SceUInt8 *pictureType, BeTsIndexMpeg2State *state);
/* Whether data holds count zero bytes and then a one. */
bool beTsIndexIsStartCode(const SceUInt8 *data, int count);
/* The type of the NAL unit at the start of data; *nal and *nalSize give the unit. */
int beTsIndexFindNal(SceUInt8 *data, int size, SceUInt8 **nal, int *nalSize, SceUInt8 **payload);
int beTsIndexScanAvc(SceUInt8 *data, unsigned int size, SceUInt8 **frame, int *frameSize,
		     SceUInt8 *keyFrame, BeTsIndexAvcState *state);

class BeTsIndexMpeg2Scanner : public BeTsIndexScanner {
public:
	BeTsIndexMpeg2Scanner()
	{
		m_state.pictureType = 0;
		m_state.frameStart = -1;
		m_state.scanOffset = -1;
	}

	virtual void Reset()
	{
		m_state.frameStart = -1;
		m_state.scanOffset = -1;
		m_state.pictureType = 0;
	}

	virtual int Scan(SceUInt8 *data, int size, SceUInt8 **frame, int *frameSize, bool *keyFrame)
	{
		SceUInt8 pictureType;
		int found = beTsIndexScanMpeg2(data, size, frame, frameSize, &pictureType, &m_state);

		*keyFrame = pictureType == 1;
		return found;
	}

	BeTsIndexMpeg2State m_state;
	int m_reserved;
};

class BeTsIndexAvcScanner : public BeTsIndexScanner {
public:
	BeTsIndexAvcScanner()
	{
		m_state.idr = 0;
		m_state.recoveryPoint = 0;
		m_state.frameStart = -1;
		m_state.scanOffset = -1;
		m_state.primaryPictureType = 8;
		m_state.reserved[0] = 0;
		m_state.reserved[1] = 0;
		m_state.reserved[2] = 0;
	}

	virtual void Reset()
	{
		m_state.frameStart = -1;
		m_state.scanOffset = -1;
		m_state.recoveryPoint = 0;
		m_state.idr = 0;
		m_state.primaryPictureType = 8;
		m_state.reserved[0] = 0;
		m_state.reserved[1] = 0;
		m_state.reserved[2] = 0;
	}

	virtual int Scan(SceUInt8 *data, int size, SceUInt8 **frame, int *frameSize, bool *keyFrame)
	{
		return beTsIndexScanAvc(data, size, frame, frameSize, reinterpret_cast<SceUInt8 *>(keyFrame),
					&m_state);
	}

	BeTsIndexAvcState m_state;
};

/* A new scanner for a stream of kind (BE_TS_INDEX_SCANNER_*), or 0. */
BeTsIndexScanner *beTsIndexCreateScanner(int kind);

/* A frame being collected: its entry and where its data starts in the buffer. */
typedef struct BeTsIndexPendingFrame {
	BeTsIndexPendingFrame() : entry()
	{
		start = -1;
		reserved = 0;
	}

	void Clear()
	{
		entry.Clear();
		start = -1;
		reserved = 0;
	}

	bool IsValid() const
	{
		return entry.IsValid() && start >= 0;
	}

	BeTsIndexEntry entry;
	int start;
	int reserved;
} BeTsIndexPendingFrame;

/* The packets of the frame being indexed and of the one after it. */
class BeTsIndexFrameBuffer {
public:
	BeTsIndexFrameBuffer();
	bool Term();
	virtual ~BeTsIndexFrameBuffer();
	bool Init(SceUInt32 size, int packetSize);
	bool Reset();
	/* Starts a frame at pts and offset: the current one, or the next while one is current. */
	bool StartFrame(SceUInt64 pts, SceUInt64 offset);
	/* The current frame's entry in *entry once the scanner sees its end, else 0. */
	BeTsIndexEntry *TakeFrame(bool *keyFrame, BeTsIndexEntry *entry, BeTsIndexScanner *scanner,
				  bool last);
	/* Adds a packet read at offset to the frame it belongs to. */
	bool Append(const void *data, int size, SceUInt64 offset);

	SceUInt8 *m_data;
	int m_capacity;
	int m_used;
	int m_packetSize;
	BeTsIndexPendingFrame m_current;
	BeTsIndexPendingFrame m_next;
};

/* An index file opened on a random-access stream. */
class BeTsIndex {
public:
	BeTsIndex();
	bool Close();
	virtual ~BeTsIndex();
	int Flush();
	/* Reads the header and the first and last entries again (BE_TS_INDEX_LOAD_*). */
	bool Load(int flags);
	bool Open(const char *url, int perm, const BeStreamOption *option, bool positioned);
	BeTsIndexHeader *GetHeader();
	/* The entry of the frame shown ms after the first, else the last one before it. */
	BeTsIndexEntry *FindByTime(int ms, BeTsIndexEntry *entry);
	/* The entry of the frame holding the byte at offset. */
	BeTsIndexEntry *FindByOffset(SceUInt64 offset, BeTsIndexEntry *entry);
	/* The entry of the frame shown at pts, else the last one before it. */
	BeTsIndexEntry *FindByPts(SceUInt64 pts, BeTsIndexEntry *entry);
	BeTsIndexEntry *GetCursor();
	BeTsIndexEntry *Next();
	BeTsIndexEntry *Previous();
	BeTsIndexEntry *LoadCursor(SceUInt64 offset);
	BeTsIndexEntry *MoveCursor(SceUInt64 offset);
	BeTsIndexEntry *SeekCursor(SceUInt64 offset);
	BeTsIndexEntry *GetFirst();
	BeTsIndexEntry *GetLast();
	bool WriteHeader(SceUInt64 firstPts, SceUInt64 markPts, SceUInt64 psiOffset,
			 SceUInt32 psiSize, SceUInt64 endOffset);
	/* Appends an entry; its fields are swapped in place while it is written. */
	bool AddEntry(BeTsIndexEntry *entry);
	/* Appends the terminator that marks the index complete. */
	bool Terminate();
	bool SetMarkPts(const SceUInt64 *pts);
	bool SetEndOffset(SceUInt64 offset);
	bool SetLastPts(const SceUInt64 *pts);
	/* Reads every entry once. */
	void Preload();
	/* Whether the terminator was read or written. */
	bool IsComplete() const
	{
		return m_complete;
	}

private:
	bool StoreHeader(BeTsIndexHeader *header);
	bool ReadEntry(SceInt64 index, BeTsIndexEntry *entry, SceInt64 position);
	BeTsIndexEntry *Found(BeTsIndexEntry *entry, const BeTsIndexEntry *found, SceInt64 position);
	BeTsIndexEntry *SearchPts(SceUInt64 pts, BeTsIndexEntry *entry, SceInt64 position, SceInt64 count)
		__attribute__((always_inline));

	/* Forgets the entries read and the header. */
	void Reset()
	{
		m_cursor.Clear();
		m_first.Clear();
		m_cursorOffset = -1;
		m_firstOffset = -1;
		m_last.Clear();
		m_lastOffset = -1;
		m_previousDistance = 0;
		m_cursorDistance = 0;
		m_nextDistance = 0;
		m_complete = false;
		m_header.Clear();
	}

	bool m_open;
	bool m_positioned;
	BeRandomAccessStream *m_stream;
	SceInt64 m_cursorOffset;
	BeTsIndexEntry m_cursor;
	SceInt64 m_previousDistance;
	SceInt64 m_cursorDistance;
	SceInt64 m_nextDistance;
	SceInt64 m_firstOffset;
	BeTsIndexEntry m_first;
	SceInt64 m_lastOffset;
	BeTsIndexEntry m_last;
	bool m_complete;
	BeTsIndexHeader m_header;
	int m_mutex;
};

#endif
