/*
 * BECore's transport stream index: the video frame scanners, the frame buffer the indexer
 * collects a frame's packets in and the index file itself.
 */
#include "be_os.h"
#include "be_param.h"
#include "be_ts_index.h"

void BeTsIndexEntry::Reset()
{
	Clear();
}

/* Reverse the bytes of a value in place: the index file is big-endian. */
static inline void beTsIndexSwap64(void *value)
{
	SceUInt8 *bytes = static_cast<SceUInt8 *>(value);
	SceUInt8 byte;

	byte = bytes[0];
	bytes[0] = bytes[7];
	bytes[7] = byte;
	byte = bytes[1];
	bytes[1] = bytes[6];
	bytes[6] = byte;
	byte = bytes[2];
	bytes[2] = bytes[5];
	bytes[5] = byte;
	byte = bytes[3];
	bytes[3] = bytes[4];
	bytes[4] = byte;
}

static inline void beTsIndexSwap32(void *value)
{
	SceUInt8 *bytes = static_cast<SceUInt8 *>(value);
	SceUInt8 byte;

	byte = bytes[0];
	bytes[0] = bytes[3];
	bytes[3] = byte;
	byte = bytes[1];
	bytes[1] = bytes[2];
	bytes[2] = byte;
}

static inline void beTsIndexSwapEntry(BeTsIndexEntry *entry)
{
	beTsIndexSwap64(&entry->pts);
	beTsIndexSwap64(&entry->offset);
	beTsIndexSwap32(&entry->size);
	beTsIndexSwap32(&entry->flags);
}

static inline void beTsIndexSwapHeader(BeTsIndexHeader *header)
{
	beTsIndexSwap64(&header->firstPts);
	beTsIndexSwap64(&header->lastPts);
	beTsIndexSwap64(&header->markPts);
	beTsIndexSwap64(&header->endOffset);
	beTsIndexSwap64(&header->psiOffset);
	beTsIndexSwap32(&header->psiSize);
	beTsIndexSwap32(&header->reserved);
}

/* Whether pts lies after reference, within the window a 33-bit time wraps in. */
static inline bool beTsIndexPtsAfter(SceUInt64 pts, SceUInt64 reference)
{
	if (pts < reference)
		pts += BE_TS_INDEX_PTS_WRAP;
	return pts - reference < BE_TS_INDEX_PTS_WINDOW && pts != reference;
}

BeTsIndexScanner *beTsIndexCreateScanner(int kind)
{
	switch (kind) {
	case BE_TS_INDEX_SCANNER_MPEG2:
		return new BeTsIndexMpeg2Scanner;
	case BE_TS_INDEX_SCANNER_AVC:
		return new BeTsIndexAvcScanner;
	}
	return 0;
}

/* MPEG-2 video: a frame runs from its first sequence, GOP or picture header to the next one. */
int beTsIndexScanMpeg2(SceUInt8 *data, int size, SceUInt8 **frame, int *frameSize,
		       SceUInt8 *pictureType, BeTsIndexMpeg2State *state)
{
	SceUInt8 *start = 0;
	bool picture = false;
	SceUInt8 *p = data;

	*pictureType = 0;
	if (state != 0) {
		if (state->frameStart >= 0) {
			if (state->frameStart < size) {
				start = data + state->frameStart;
				*pictureType = state->pictureType;
				picture = state->pictureType != 0;
			} else {
				state->pictureType = 0;
				state->frameStart = -1;
				state->scanOffset = -1;
			}
		}
		if (state->scanOffset >= 0)
			p = data + state->scanOffset;
	}

	while (p - data < size - 4) {
		if (p[0] == 0 && p[1] == 0 && p[2] == 1) {
			SceUInt8 code = p[3];

			if (code == 0xB8 || code == 0xB7 || code == 0x00 || code == 0xB3) {
				if (picture) {
					/* the sequence end code belongs to the frame */
					if (code == 0xB7)
						p += 4;
					*frame = start;
					*frameSize = p - start;
					if (state != 0) {
						state->frameStart = -1;
						state->scanOffset = -1;
						state->pictureType = 0;
					}
					return *frameSize;
				}
				if (code == 0x00 && (p - data) + 5 < size) {
					picture = true;
					*pictureType = (p[5] >> 3) & 7;
					if (state != 0)
						state->temporalReference = (p[4] << 2) | (p[5] >> 6);
				}
				if (start == 0)
					start = p;
			}
			p += 4;
		} else if (p[1] == 0 && p[2] == 0 && p[3] == 1) {
			p += 1;
		} else if (p[2] == 0 && p[3] == 0) {
			p += 2;
		} else if (p[3] == 0) {
			p += 3;
		} else {
			p += 4;
		}
	}

	*frame = start;
	if (start != 0)
		*frameSize = size - (start - data);
	else
		*frameSize = p - data;
	if (state != 0) {
		if (start != 0) {
			state->frameStart = 0;
			state->scanOffset = p - start;
			state->pictureType = *pictureType;
		} else {
			state->frameStart = -1;
			state->scanOffset = -1;
			state->pictureType = 0;
		}
	}
	return 0;
}

bool beTsIndexIsStartCode(const SceUInt8 *data, int count)
{
	bool zeros = true;
	SceUInt8 byte = data[0];
	int i;

	for (i = 0; i < count; i++) {
		if (byte != 0)
			zeros = false;
		byte = data[i + 1];
	}
	if (byte != 1)
		return false;
	return zeros;
}

int beTsIndexFindNal(SceUInt8 *data, int size, SceUInt8 **nal, int *nalSize, SceUInt8 **payload)
{
	int pos = 0;
	int header;
	bool four = false;
	bool three = false;

	*nal = data;
	*payload = data;
	*nalSize = 0;
	while (pos < size && data[pos++] == 0)
		;
	if (pos > size || data[pos - 1] != 1 || static_cast<unsigned int>(pos) < 3)
		return BE_TS_INDEX_NAL_NONE;

	header = pos;
	while (!three && !four) {
		int at = pos;

		if (pos >= size) {
			*nal = data;
			*nalSize = size;
			*payload = data + header + 1;
			return data[header] & 0x1F;
		}
		pos++;
		four = beTsIndexIsStartCode(data + at - 3, 3);
		if (!four)
			three = beTsIndexIsStartCode(data + at - 2, 2);
		if (four)
			pos = at - 3;
		else if (three)
			pos = at - 2;
	}
	*nal = data;
	*nalSize = pos;
	*payload = data + header + 1;
	return data[header] & 0x1F;
}

/*
 * AVC: a frame runs from its access unit delimiter to the next one (or to an end of sequence or
 * stream unit, which belongs to it); IDR slices and recovery point SEI messages make it a key
 * frame.
 */
int beTsIndexScanAvc(SceUInt8 *data, unsigned int size, SceUInt8 **frame, int *frameSize,
		     SceUInt8 *keyFrame, BeTsIndexAvcState *state)
{
	bool delimited = false;
	bool recovery = false;
	SceUInt8 *start = 0;
	SceUInt8 *p = data;
	SceUInt8 *scanned;
	unsigned int remaining;

	*keyFrame = 0;
	if (state != 0) {
		state->unspecified = 0;
		if (state->scanOffset >= 0)
			p = data + state->scanOffset;
		if (state->frameStart >= 0) {
			start = data + state->frameStart;
			delimited = true;
		}
		if (state->idr == 1)
			*keyFrame = 1;
		if (state->recoveryPoint != 0)
			recovery = true;
	}
	scanned = p;
	remaining = size - (p - data);

	for (;;) {
		SceUInt8 *q = p;
		SceUInt8 *limit = p + remaining - 4;
		SceUInt8 *nal = 0;
		SceUInt8 *payload = 0;
		unsigned int nalSize = 0;
		int type = BE_TS_INDEX_NAL_NONE;
		bool found = false;

		while (q < limit) {
			if (q[0] == 0 && q[1] == 0 && q[2] == 1) {
				if (found) {
					nalSize = q - nal;
					if (q[-1] == 0)
						nalSize--;
					break;
				}
				nal = q;
				if (q != p && q[-1] == 0)
					nal = q - 1;
				payload = q + 4;
				type = q[3] & 0x1F;
				q += 4;
				found = true;
			} else if (q[1] == 0 && q[2] == 0 && q[3] == 1) {
				q += 1;
			} else if (q[2] == 0 && q[3] == 0) {
				q += 2;
			} else if (q[3] == 0) {
				q += 3;
			} else {
				q += 4;
			}
		}
		if (q >= limit) {
			type = BE_TS_INDEX_NAL_NONE;
			nal = p;
		}

		if (type == BE_TS_INDEX_NAL_NONE) {
			*frame = start;
			if (start != 0 && delimited)
				*frameSize = size - (start - data);
			else
				*frameSize = scanned - data;
			if (state != 0) {
				if (start != 0) {
					state->scanOffset -= state->frameStart;
					state->frameStart = 0;
				} else {
					state->frameStart = -1;
				}
			}
			return 0;
		}

		if (state != 0) {
			state->scanOffset = nal - data;
			if (nalSize != remaining)
				state->scanOffset = nal + nalSize - data;
			state->nalTypes |= 1 << type;
		}
		{
			int primaryPictureType = 8;

			if (state != 0 && state->frameStart >= 0)
				primaryPictureType = state->primaryPictureType;
			switch (type) {
			case 0:
			case 24:
			case 25:
			case 26:
			case 27:
			case 28:
			case 29:
			case 30:
			case 31:
				if (state != 0)
					state->unspecified = 1;
				break;
			case 1:
			case 2:
			case 7:
			case 8:
				break;
			case 5:
				*keyFrame = 1;
				if (state != 0)
					state->idr = 1;
				break;
			case 6:
				/* a recovery point SEI message */
				if (payload != 0 && payload[0] == 6 && (payload[2] & 0x80) != 0) {
					recovery = true;
					if (state != 0)
						state->recoveryPoint = 1;
				}
				break;
			case 9:
			case 10:
			case 11:
				if (delimited) {
					*frame = start;
					if (primaryPictureType == 0 && recovery)
						*keyFrame = 1;
					*frameSize = scanned - start;
					if (type != 9)
						*frameSize += nalSize;
					if (state != 0) {
						state->frameStart = -1;
						state->scanOffset = -1;
						state->idr = 0;
						state->primaryPictureType = 8;
						state->recoveryPoint = 0;
					}
					return *frameSize;
				}
				if (type == 9) {
					delimited = true;
					if (state != 0)
						state->primaryPictureType = nal[nalSize - 1] >> 5;
				}
				if (start == 0) {
					start = nal;
					if (state != 0)
						state->frameStart = nal - data;
				}
				break;
			default:
				break;
			}
		}

		p = nal + nalSize;
		scanned = p;
		if (size <= static_cast<unsigned int>(p - data))
			break;
		remaining = size - (p - data);
	}

	*frame = start;
	if (start != 0 && delimited)
		*frameSize = size - (start - data);
	else
		*frameSize = p - data;
	if (state != 0) {
		if (start != 0) {
			state->scanOffset -= state->frameStart;
			state->frameStart = 0;
		} else {
			state->frameStart = -1;
		}
	}
	return 0;
}

BeTsIndexFrameBuffer::BeTsIndexFrameBuffer()
{
	m_data = 0;
	m_capacity = -1;
	m_used = -1;
	m_packetSize = BE_TS_PACKET_SIZE;
}

bool BeTsIndexFrameBuffer::Term()
{
	if (m_data != 0)
		beBufferFree(m_data);
	m_data = 0;
	return true;
}

BeTsIndexFrameBuffer::~BeTsIndexFrameBuffer()
{
	Term();
}

bool BeTsIndexFrameBuffer::Init(SceUInt32 size, int packetSize)
{
	if (m_data != 0)
		return false;
	m_data = static_cast<SceUInt8 *>(beBufferAlloc(size, 0x80));
	if (m_data == 0)
		return false;
	m_capacity = size;
	m_used = 0;
	m_packetSize = packetSize;
	m_current.Clear();
	m_next.Clear();
	return true;
}

bool BeTsIndexFrameBuffer::Reset()
{
	if (m_data == 0)
		return false;
	m_used = 0;
	m_current.Clear();
	m_next.Clear();
	return true;
}

bool BeTsIndexFrameBuffer::StartFrame(SceUInt64 pts, SceUInt64 offset)
{
	if (m_data == 0)
		return false;
	if (!m_current.IsValid()) {
		m_current.start = m_used;
		m_current.entry.size = 0;
		m_current.entry.offset = offset;
		m_current.entry.pts = pts;
		return true;
	}
	if (!m_next.IsValid()) {
		m_next.start = m_used;
		m_next.entry.size = 0;
		m_next.entry.offset = offset;
		m_next.entry.pts = pts;
		return true;
	}
	return false;
}

BeTsIndexEntry *BeTsIndexFrameBuffer::TakeFrame(bool *keyFrame, BeTsIndexEntry *entry,
						BeTsIndexScanner *scanner, bool last)
{
	SceUInt8 *frame;
	int frameSize;
	int start;
	int end;

	*keyFrame = false;
	entry->Clear();
	if (scanner == 0 || !m_current.entry.IsValid())
		return 0;
	start = m_current.start;
	if (start < 0)
		return 0;

	if (scanner->Scan(m_data + start, m_used - start, &frame, &frameSize, keyFrame) == 0) {
		if (frame != m_data + m_current.start && frame != 0)
			start += frame - (m_data + m_current.start);
		m_current.start = start;
		*entry = m_current.entry;
		return 0;
	}
	if (frame != m_data + m_current.start && frame != 0)
		start += frame - (m_data + m_current.start);
	*entry = m_current.entry;

	if (!m_next.IsValid()) {
		m_current.Clear();
		return entry;
	}
	end = start + frameSize;
	if (end < m_next.start) {
		m_current.start = end;
		return entry;
	}
	/* the frame runs into the next one's packets */
	if (end > m_next.start)
		entry->size += m_next.entry.size;
	if (end == m_used) {
		m_current.Clear();
		m_current.start = m_used;
		if (!last) {
			m_current.entry.pts = m_next.entry.pts;
			m_current.entry.size = 0;
			m_current.entry.offset = m_next.entry.offset + m_next.entry.size;
		}
	} else {
		m_current = m_next;
		m_current.start = end;
	}
	m_next.Clear();
	return entry;
}

bool BeTsIndexFrameBuffer::Append(const void *data, int size, SceUInt64 offset)
{
	if (m_data == 0)
		return false;
	if (!m_next.IsValid() && !m_current.IsValid())
		return false;

	if (m_capacity - m_used < size) {
		/* drop the data before the current frame */
		int discard = m_current.start;
		int nextStart = 0;

		if (m_next.IsValid())
			nextStart = m_next.start - discard;
		g_beClibMemmove(m_data, m_data + discard, m_used - discard);
		m_used -= discard;
		m_current.start = 0;
		if (m_next.IsValid())
			m_next.start = nextStart;
		if (m_capacity - m_used < size)
			return false;
	}
	g_beClibMemcpy(m_data + m_used, data, size);
	if (m_used >= m_next.start && m_next.IsValid())
		m_next.entry.size = offset - m_next.entry.offset + m_packetSize;
	else
		m_current.entry.size = offset - m_current.entry.offset + m_packetSize;
	m_used += size;
	return true;
}

BeTsIndex::BeTsIndex() : m_cursor(), m_first(), m_last()
{
	m_stream = 0;
	m_open = false;
	m_positioned = false;
	Reset();
	m_mutex = beOsMutexCreate();
}

bool BeTsIndex::Close()
{
	if (!m_open)
		return false;
	beOsMutexLock(m_mutex);
	if (m_stream != 0) {
		m_stream->Close();
		delete m_stream;
		m_stream = 0;
	}
	beOsMutexUnlock(m_mutex);
	m_open = false;
	return true;
}

BeTsIndex::~BeTsIndex()
{
	Close();
	beOsMutexDelete(m_mutex);
}

int BeTsIndex::Flush()
{
	if (m_stream != 0)
		return m_stream->Flush();
	return 0;
}

bool BeTsIndex::Load(int flags)
{
	SceInt64 position;
	SceInt64 size;

	if (!m_open || m_stream == 0)
		return false;
	beOsMutexLock(m_mutex);
	position = m_stream->GetPosition();
	m_stream->IsOpen();
	size = m_stream->GetSize();

	if ((flags & BE_TS_INDEX_LOAD_HEADER) != 0 ||
	    g_beClibMemcmp(m_header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE) != 0) {
		if (size < BE_TS_INDEX_HEADER_SIZE) {
			m_stream->Seek(position, BE_STREAM_SEEK_SET);
			beOsMutexUnlock(m_mutex);
			return false;
		}
		if (m_stream->Read(&m_header, BE_TS_INDEX_HEADER_SIZE) != BE_TS_INDEX_HEADER_SIZE) {
			beOsMutexUnlock(m_mutex);
			Close();
			return false;
		}
		beTsIndexSwapHeader(&m_header);
		if (g_beClibMemcmp(m_header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE) != 0) {
			beOsMutexUnlock(m_mutex);
			Close();
			return false;
		}
	}

	if ((flags & BE_TS_INDEX_LOAD_ENTRIES) != 0) {
		if (!m_first.IsValid()) {
			if (m_stream->Seek(BE_TS_INDEX_HEADER_SIZE, BE_STREAM_SEEK_SET) != BE_TS_INDEX_HEADER_SIZE) {
				m_stream->Seek(position, BE_STREAM_SEEK_SET);
				beOsMutexUnlock(m_mutex);
				return false;
			}
			if (m_stream->Read(&m_first, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
				m_stream->Seek(position, BE_STREAM_SEEK_SET);
				beOsMutexUnlock(m_mutex);
				return false;
			}
			beTsIndexSwapEntry(&m_first);
			m_firstOffset = BE_TS_INDEX_HEADER_SIZE;
		}

		if (!m_cursor.IsValid()) {
			m_cursor = m_first;
			m_cursorOffset = m_firstOffset;
			m_previousDistance = 0;
			m_cursorDistance = 0;
			m_nextDistance = 0;
			if (m_stream->GetPosition() == m_firstOffset + BE_TS_INDEX_ENTRY_SIZE) {
				BeTsIndexEntry next = {};
				BeTsIndexEntry after = {};

				if (m_stream->Read(&next, BE_TS_INDEX_ENTRY_SIZE) == BE_TS_INDEX_ENTRY_SIZE) {
					beTsIndexSwapEntry(&next);
					if (m_stream->Read(&after, BE_TS_INDEX_ENTRY_SIZE) == BE_TS_INDEX_ENTRY_SIZE) {
						beTsIndexSwapEntry(&after);
						m_nextDistance = after.offset - next.offset;
					}
				}
			}
		} else if (m_cursor.offset == m_first.offset && m_cursor.pts == m_first.pts &&
			   (m_cursorDistance == 0 || m_nextDistance == 0)) {
			BeTsIndexEntry next = {};
			BeTsIndexEntry after = {};

			if (m_stream->Seek(m_firstOffset + BE_TS_INDEX_ENTRY_SIZE, BE_STREAM_SEEK_SET) ==
				    m_firstOffset + BE_TS_INDEX_ENTRY_SIZE &&
			    m_stream->Read(&next, BE_TS_INDEX_ENTRY_SIZE) == BE_TS_INDEX_ENTRY_SIZE) {
				beTsIndexSwapEntry(&next);
				if (m_stream->Read(&after, BE_TS_INDEX_ENTRY_SIZE) == BE_TS_INDEX_ENTRY_SIZE) {
					beTsIndexSwapEntry(&after);
					m_nextDistance = after.offset - next.offset;
				}
			}
		}

		if (!m_complete) {
			SceInt64 lastOffset = size - BE_TS_INDEX_ENTRY_SIZE;
			BeTsIndexEntry entry = {};

			if (size < BE_TS_INDEX_HEADER_SIZE + BE_TS_INDEX_ENTRY_SIZE ||
			    m_stream->Seek(-BE_TS_INDEX_ENTRY_SIZE, BE_STREAM_SEEK_END) != lastOffset) {
				m_stream->Seek(position, BE_STREAM_SEEK_SET);
				beOsMutexUnlock(m_mutex);
				return false;
			}
			if (m_stream->Read(&entry, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
				m_stream->Seek(position, BE_STREAM_SEEK_SET);
				beOsMutexUnlock(m_mutex);
				return false;
			}
			beTsIndexSwapEntry(&entry);
			if (entry.pts == ~0ULL) {
				/* the terminator: the index is complete and the entry before it is the last */
				m_complete = true;
				if (!m_last.IsValid()) {
					lastOffset = size - 2 * BE_TS_INDEX_ENTRY_SIZE;
					if (m_stream->Seek(-2 * BE_TS_INDEX_ENTRY_SIZE, BE_STREAM_SEEK_END) != lastOffset) {
						m_stream->Seek(position, BE_STREAM_SEEK_SET);
						beOsMutexUnlock(m_mutex);
						return false;
					}
					if (m_stream->Read(&m_last, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
						m_stream->Seek(position, BE_STREAM_SEEK_SET);
						beOsMutexUnlock(m_mutex);
						return false;
					}
					beTsIndexSwapEntry(&m_last);
					m_lastOffset = lastOffset;
				}
				if (m_lastOffset == m_cursorOffset && m_header.endOffset != 0)
					m_cursorDistance = m_header.endOffset - m_last.offset;
			} else {
				m_last = entry;
				m_lastOffset = lastOffset;
			}
		}
	}

	m_stream->Seek(position, BE_STREAM_SEEK_SET);
	beOsMutexUnlock(m_mutex);
	if (m_stream != 0)
		m_stream->Flush();
	return true;
}

bool BeTsIndex::Open(const char *url, int perm, const BeStreamOption *option, bool positioned)
{
	if (m_open)
		return false;
	m_stream = static_cast<BeRandomAccessStream *>(beStreamCreate(url));
	if (m_stream == 0 || (m_stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0)
		return false;
	if (!m_stream->Open(url, perm, option)) {
		delete m_stream;
		m_stream = 0;
		return false;
	}
	m_positioned = positioned && m_stream->IsSeekable();
	Reset();
	m_open = true;
	Load(BE_TS_INDEX_LOAD_HEADER | BE_TS_INDEX_LOAD_ENTRIES);
	return true;
}

BeTsIndexHeader *BeTsIndex::GetHeader()
{
	if (g_beClibMemcmp(m_header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE) != 0)
		return 0;
	return &m_header;
}

/* Reads the entry at index into *entry: through ReadAt on a positioned stream, else seeking. */
inline bool BeTsIndex::ReadEntry(SceInt64 index, BeTsIndexEntry *entry, SceInt64 position)
{
	SceInt64 offset = BE_TS_INDEX_ENTRY_SIZE * index + BE_TS_INDEX_HEADER_SIZE;

	if (m_positioned)
		return m_stream->ReadAt(entry, BE_TS_INDEX_ENTRY_SIZE, offset) == BE_TS_INDEX_ENTRY_SIZE;
	if (m_stream->Seek(offset, BE_STREAM_SEEK_SET) != offset) {
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
		beOsMutexUnlock(m_mutex);
		return false;
	}
	if (m_stream->Read(entry, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
		beOsMutexUnlock(m_mutex);
		return false;
	}
	return true;
}

/* Gives back the stream a search found its entry on. */
inline BeTsIndexEntry *BeTsIndex::Found(BeTsIndexEntry *entry, const BeTsIndexEntry *found,
					 SceInt64 position)
{
	*entry = *found;
	if (!m_positioned) {
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
		beOsMutexUnlock(m_mutex);
	}
	return entry;
}

/*
 * Interpolates between the first and last entries for the frame shown at pts: the entry with
 * that time, else the last one before it.
 */
inline BeTsIndexEntry *BeTsIndex::SearchPts(SceUInt64 pts, BeTsIndexEntry *entry, SceInt64 position,
					    SceInt64 count)
{
	SceUInt64 lastPts = m_last.pts;
	SceUInt64 target;
	BeTsIndexEntry low;
	BeTsIndexEntry high;
	SceInt64 lowIndex;
	SceInt64 highIndex;
	SceInt64 range;
	BeTsIndexEntry current = {};
	BeTsIndexEntry next = {};

	if (lastPts < m_first.pts)
		lastPts += BE_TS_INDEX_PTS_WRAP;
	target = pts;
	if (target < m_last.pts)
		target += BE_TS_INDEX_PTS_WRAP;
	if (target - m_last.pts < lastPts - m_first.pts && target != m_last.pts) {
		/* after the last frame */
		if (!m_positioned)
			beOsMutexUnlock(m_mutex);
		*entry = m_last;
		return entry;
	}

	lowIndex = 0;
	highIndex = count - 1;
	low = m_first;
	high = m_last;
	range = highIndex;
	while (range != 0) {
		SceUInt64 from;
		SceUInt64 to;
		SceInt64 index;
		SceInt64 nextIndex;
		bool after;

		current.Clear();
		next.Clear();
		target = pts;
		if (target < low.pts)
			target += BE_TS_INDEX_PTS_WRAP;
		to = high.pts;
		if (to < low.pts)
			to += BE_TS_INDEX_PTS_WRAP;
		from = low.pts;
		index = lowIndex + (range * (target - from) + (target - from)) / (to - from);
		if (!ReadEntry(index, &current, position))
			return 0;
		beTsIndexSwapEntry(&current);
		if (current.pts == pts)
			return Found(entry, &current, position);

		after = beTsIndexPtsAfter(current.pts, pts);
		if (!after) {
			if (index == count - 1)
				return Found(entry, &current, position);
			nextIndex = index + 1;
		} else {
			if (index == 0)
				return Found(entry, &current, position);
			nextIndex = index - 1;
		}
		if (!ReadEntry(nextIndex, &next, position))
			return 0;
		beTsIndexSwapEntry(&next);
		if (next.pts == pts)
			return Found(entry, &next, position);

		if (beTsIndexPtsAfter(next.pts, pts)) {
			if (!after)
				return Found(entry, &current, position);
			if (nextIndex == 0)
				return Found(entry, &next, position);
			high = next;
			highIndex = nextIndex;
		} else {
			if (after)
				return Found(entry, &next, position);
			if (nextIndex == count - 1)
				return Found(entry, &next, position);
			low = next;
			lowIndex = nextIndex;
		}
		range = highIndex - lowIndex;
	}
	if (!m_positioned) {
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
		beOsMutexUnlock(m_mutex);
	}
	return 0;
}

BeTsIndexEntry *BeTsIndex::FindByTime(int ms, BeTsIndexEntry *entry)
{
	SceInt64 position;
	SceInt64 count;

	entry->Clear();
	if (!m_first.IsValid() || !m_last.IsValid() || !m_open)
		return 0;
	if (!m_positioned)
		beOsMutexLock(m_mutex);
	position = m_stream->GetPosition();
	count = (m_lastOffset - m_firstOffset + BE_TS_INDEX_ENTRY_SIZE) / BE_TS_INDEX_ENTRY_SIZE;
	return SearchPts(m_first.pts + static_cast<SceUInt32>(BE_TS_INDEX_PTS_PER_MS * ms), entry, position,
			 count);
}

BeTsIndexEntry *BeTsIndex::FindByOffset(SceUInt64 offset, BeTsIndexEntry *entry)
{
	SceInt64 position;
	SceInt64 count;
	BeTsIndexEntry low;
	BeTsIndexEntry high;
	SceInt64 lowIndex;
	SceInt64 highIndex;
	SceInt64 range;
	BeTsIndexEntry current = {};
	BeTsIndexEntry next = {};

	entry->Clear();
	if (!m_first.IsValid() || !m_last.IsValid() || !m_open)
		return 0;
	if (!m_positioned)
		beOsMutexLock(m_mutex);
	position = m_stream->GetPosition();
	count = (m_lastOffset - m_firstOffset + BE_TS_INDEX_ENTRY_SIZE) / BE_TS_INDEX_ENTRY_SIZE;
	if (offset > m_last.offset) {
		/* after the last frame */
		if (!m_positioned)
			beOsMutexUnlock(m_mutex);
		*entry = m_last;
		return entry;
	}

	lowIndex = 0;
	highIndex = count - 1;
	low = m_first;
	high = m_last;
	range = highIndex;
	while (range != 0) {
		SceInt64 index;
		SceInt64 nextIndex;

		current.Clear();
		next.Clear();
		index = lowIndex + (range * (offset - low.offset) + (offset - low.offset)) /
					   (high.offset + high.size - low.offset);
		if (!ReadEntry(index, &current, position))
			return 0;
		beTsIndexSwapEntry(&current);
		if (current.offset == offset)
			return Found(entry, &current, position);

		if (current.offset > offset) {
			if (index == 0)
				return Found(entry, &current, position);
			nextIndex = index - 1;
		} else {
			if (index == count - 1)
				return Found(entry, &current, position);
			nextIndex = index + 1;
		}
		if (!ReadEntry(nextIndex, &next, position))
			return 0;
		beTsIndexSwapEntry(&next);
		if (next.offset == offset)
			return Found(entry, &next, position);

		if (next.offset <= offset) {
			if (current.offset > offset)
				return Found(entry, &next, position);
			if (nextIndex == count - 1)
				return Found(entry, &next, position);
			low = next;
			lowIndex = nextIndex;
		} else {
			if (current.offset <= offset)
				return Found(entry, &current, position);
			if (nextIndex == 0)
				return Found(entry, &next, position);
			high = next;
			highIndex = nextIndex;
		}
		range = highIndex - lowIndex;
	}
	if (!m_positioned) {
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
		beOsMutexUnlock(m_mutex);
	}
	return 0;
}

BeTsIndexEntry *BeTsIndex::FindByPts(SceUInt64 pts, BeTsIndexEntry *entry)
{
	SceInt64 position;
	SceInt64 count;

	entry->Clear();
	if (!m_first.IsValid() || !m_last.IsValid() || !m_open)
		return 0;
	if (!m_positioned)
		beOsMutexLock(m_mutex);
	position = m_stream->GetPosition();
	count = (m_lastOffset - m_firstOffset + BE_TS_INDEX_ENTRY_SIZE) / BE_TS_INDEX_ENTRY_SIZE;
	return SearchPts(pts, entry, position, count);
}

/*
 * Searches the file for the entry holding offset and makes it the cursor, reading the entries
 * around it for the distances.
 */
BeTsIndexEntry *BeTsIndex::LoadCursor(SceUInt64 offset)
{
	SceInt64 position;
	SceInt64 count;
	BeTsIndexEntry low;
	BeTsIndexEntry high;
	BeTsIndexEntry entries[4] = {};
	SceInt64 lowIndex;
	SceInt64 highIndex;
	SceInt64 range;
	SceInt64 found = -1;

	beOsMutexLock(m_mutex);
	position = m_stream->GetPosition();
	count = (m_lastOffset - m_firstOffset + BE_TS_INDEX_ENTRY_SIZE) / BE_TS_INDEX_ENTRY_SIZE;
	low = m_first;
	high = m_last;
	if (offset > high.offset) {
		beOsMutexUnlock(m_mutex);
		return &m_last;
	}

	lowIndex = 0;
	highIndex = count - 1;
	range = highIndex;
	while (range != 0) {
		SceInt64 index;
		SceInt64 nextIndex;
		SceInt64 entryOffset;
		BeTsIndexEntry current = {};
		BeTsIndexEntry next = {};

		index = lowIndex + (range * (offset - low.offset) + (offset - low.offset)) /
					   (high.offset + high.size - low.offset);
		entryOffset = BE_TS_INDEX_ENTRY_SIZE * index + BE_TS_INDEX_HEADER_SIZE;
		if (m_stream->Seek(entryOffset, BE_STREAM_SEEK_SET) != entryOffset) {
			m_stream->Seek(position, BE_STREAM_SEEK_SET);
			beOsMutexUnlock(m_mutex);
			return 0;
		}
		if (m_stream->Read(&current, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
			m_stream->Seek(position, BE_STREAM_SEEK_SET);
			beOsMutexUnlock(m_mutex);
			return 0;
		}
		beTsIndexSwapEntry(&current);
		if (current.offset == offset) {
			found = index;
			break;
		}
		if (current.offset <= offset) {
			if (index == count - 1) {
				found = index;
				break;
			}
			nextIndex = index + 1;
		} else {
			if (index == 0) {
				found = index;
				break;
			}
			nextIndex = index - 1;
		}

		entryOffset = BE_TS_INDEX_ENTRY_SIZE * nextIndex + BE_TS_INDEX_HEADER_SIZE;
		if (m_stream->Seek(entryOffset, BE_STREAM_SEEK_SET) != entryOffset) {
			m_stream->Seek(position, BE_STREAM_SEEK_SET);
			beOsMutexUnlock(m_mutex);
			return 0;
		}
		if (m_stream->Read(&next, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
			m_stream->Seek(position, BE_STREAM_SEEK_SET);
			beOsMutexUnlock(m_mutex);
			return 0;
		}
		beTsIndexSwapEntry(&next);
		if (next.offset == offset) {
			found = nextIndex;
			break;
		}
		if (next.offset <= offset) {
			if (current.offset > offset || nextIndex == count - 1) {
				found = nextIndex;
				break;
			}
			low = next;
			lowIndex = nextIndex;
		} else {
			if (current.offset <= offset) {
				found = index;
				break;
			}
			if (nextIndex == 0) {
				found = nextIndex;
				break;
			}
			high = next;
			highIndex = nextIndex;
		}
		range = highIndex - lowIndex;
	}
	if (found == -1) {
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
		beOsMutexUnlock(m_mutex);
		return 0;
	}

	if (found > 0 && found <= count - 3) {
		/* the entry before the found one and the two after it */
		SceInt64 entryOffset = BE_TS_INDEX_ENTRY_SIZE * (found - 1) + BE_TS_INDEX_HEADER_SIZE;

		if (m_stream->Seek(entryOffset, BE_STREAM_SEEK_SET) != entryOffset) {
			m_stream->Seek(position, BE_STREAM_SEEK_SET);
			beOsMutexUnlock(m_mutex);
			return 0;
		}
		if (m_stream->Read(entries, 4 * BE_TS_INDEX_ENTRY_SIZE) == 4 * BE_TS_INDEX_ENTRY_SIZE) {
			beTsIndexSwapEntry(&entries[0]);
			beTsIndexSwapEntry(&entries[1]);
			beTsIndexSwapEntry(&entries[2]);
			beTsIndexSwapEntry(&entries[3]);
			m_cursorOffset = BE_TS_INDEX_ENTRY_SIZE * found + BE_TS_INDEX_HEADER_SIZE;
			m_cursor = entries[1];
			m_previousDistance = entries[1].offset - entries[0].offset;
			m_cursorDistance = entries[2].offset - entries[1].offset;
			m_nextDistance = entries[3].offset - entries[2].offset;
			beOsMutexUnlock(m_mutex);
			return &m_cursor;
		}
	} else if (found != 0) {
		SceInt64 entryOffset = BE_TS_INDEX_ENTRY_SIZE * (found - 1) + BE_TS_INDEX_HEADER_SIZE;

		if (found == count - 2) {
			/* the entry before the found one and the last */
			if (m_stream->Seek(entryOffset, BE_STREAM_SEEK_SET) != entryOffset) {
				m_stream->Seek(position, BE_STREAM_SEEK_SET);
				beOsMutexUnlock(m_mutex);
				return 0;
			}
			if (m_stream->Read(entries, 3 * BE_TS_INDEX_ENTRY_SIZE) == 3 * BE_TS_INDEX_ENTRY_SIZE) {
				beTsIndexSwapEntry(&entries[0]);
				beTsIndexSwapEntry(&entries[1]);
				beTsIndexSwapEntry(&entries[2]);
				m_cursorOffset = BE_TS_INDEX_ENTRY_SIZE * found + BE_TS_INDEX_HEADER_SIZE;
				m_cursor = entries[1];
				m_cursorDistance = entries[2].offset - entries[1].offset;
				m_previousDistance = entries[1].offset - entries[0].offset;
				m_nextDistance = 0;
				if (m_complete && m_header.endOffset != 0)
					m_nextDistance = m_header.endOffset - entries[2].offset;
				beOsMutexUnlock(m_mutex);
				return &m_cursor;
			}
		} else {
			/* the last entry and the one before it */
			if (m_stream->Seek(entryOffset, BE_STREAM_SEEK_SET) != entryOffset) {
				m_stream->Seek(position, BE_STREAM_SEEK_SET);
				beOsMutexUnlock(m_mutex);
				return 0;
			}
			if (m_stream->Read(entries, 2 * BE_TS_INDEX_ENTRY_SIZE) == 2 * BE_TS_INDEX_ENTRY_SIZE) {
				beTsIndexSwapEntry(&entries[0]);
				beTsIndexSwapEntry(&entries[1]);
				m_cursorOffset = BE_TS_INDEX_ENTRY_SIZE * found + BE_TS_INDEX_HEADER_SIZE;
				m_cursor = entries[1];
				m_previousDistance = entries[1].offset - entries[0].offset;
				m_cursorDistance = 0;
				if (m_complete && m_header.endOffset != 0)
					m_cursorDistance = m_header.endOffset - entries[1].offset;
				m_nextDistance = 0;
				beOsMutexUnlock(m_mutex);
				return &m_cursor;
			}
		}
	} else {
		/* the first entry and the two after it */
		if (m_stream->Seek(BE_TS_INDEX_HEADER_SIZE, BE_STREAM_SEEK_SET) != BE_TS_INDEX_HEADER_SIZE) {
			m_stream->Seek(position, BE_STREAM_SEEK_SET);
			beOsMutexUnlock(m_mutex);
			return 0;
		}
		if (m_stream->Read(entries, 3 * BE_TS_INDEX_ENTRY_SIZE) == 3 * BE_TS_INDEX_ENTRY_SIZE) {
			beTsIndexSwapEntry(&entries[0]);
			beTsIndexSwapEntry(&entries[1]);
			beTsIndexSwapEntry(&entries[2]);
			m_cursorOffset = BE_TS_INDEX_ENTRY_SIZE * found + BE_TS_INDEX_HEADER_SIZE;
			m_cursor = entries[0];
			m_previousDistance = 0;
			m_cursorDistance = entries[1].offset - entries[0].offset;
			m_nextDistance = entries[2].offset - entries[1].offset;
			beOsMutexUnlock(m_mutex);
			return &m_cursor;
		}
	}
	m_stream->Seek(position, BE_STREAM_SEEK_SET);
	beOsMutexUnlock(m_mutex);
	return 0;
}

/*
 * Makes the entry holding offset the cursor: stepping to the entry before or after it when the
 * offset lies there, else searching the file.
 */
BeTsIndexEntry *BeTsIndex::MoveCursor(SceUInt64 offset)
{
	BeTsIndexEntry entries[3] = {};
	SceUInt64 end;

	if (!m_first.IsValid() || !m_last.IsValid() || !m_open)
		return 0;
	if (offset >= m_cursor.offset && (offset < m_cursor.offset + m_cursorDistance || m_cursorDistance == 0))
		return &m_cursor;
	beOsMutexLock(m_mutex);

	if (offset < m_cursor.offset && offset >= m_cursor.offset - m_previousDistance &&
	    m_previousDistance != 0) {
		/* in the entry before the cursor */
		if (m_cursor.offset - m_previousDistance == m_first.offset) {
			m_nextDistance = m_cursorDistance;
			m_cursorDistance = m_previousDistance;
			m_previousDistance = 0;
			m_cursor = m_first;
			m_cursorOffset = m_firstOffset;
		} else {
			SceInt64 entryOffset = m_cursorOffset - 2 * BE_TS_INDEX_ENTRY_SIZE;

			if (m_stream->Seek(entryOffset, BE_STREAM_SEEK_SET) != entryOffset ||
			    m_stream->Read(entries, 2 * BE_TS_INDEX_ENTRY_SIZE) != 2 * BE_TS_INDEX_ENTRY_SIZE) {
				beOsMutexUnlock(m_mutex);
				return 0;
			}
			beTsIndexSwapEntry(&entries[0]);
			beTsIndexSwapEntry(&entries[1]);
			m_nextDistance = m_cursorDistance;
			m_cursorDistance = m_previousDistance;
			m_previousDistance = entries[1].offset - entries[0].offset;
			m_cursor = entries[1];
			m_cursorOffset -= BE_TS_INDEX_ENTRY_SIZE;
		}
		beOsMutexUnlock(m_mutex);
		return &m_cursor;
	}

	end = m_cursor.offset + m_cursorDistance;
	if (offset >= end && offset < end + m_nextDistance && (m_nextDistance != 0 || end == m_last.offset)) {
		/* in the entry after the cursor */
		if (end == m_last.offset) {
			m_previousDistance = m_cursorDistance;
			m_cursorDistance = m_nextDistance;
			m_nextDistance = 0;
			m_cursor = m_last;
			m_cursorOffset = m_lastOffset;
		} else {
			SceInt64 entryOffset = m_cursorOffset + BE_TS_INDEX_ENTRY_SIZE;

			if (m_stream->Seek(entryOffset, BE_STREAM_SEEK_SET) != entryOffset ||
			    m_stream->Read(entries, 3 * BE_TS_INDEX_ENTRY_SIZE) != 3 * BE_TS_INDEX_ENTRY_SIZE) {
				beOsMutexUnlock(m_mutex);
				return 0;
			}
			beTsIndexSwapEntry(&entries[0]);
			beTsIndexSwapEntry(&entries[1]);
			beTsIndexSwapEntry(&entries[2]);
			m_previousDistance = m_cursorDistance;
			m_cursorDistance = m_nextDistance;
			m_nextDistance = entries[2].offset - entries[1].offset;
			m_cursor = entries[0];
			m_cursorOffset += BE_TS_INDEX_ENTRY_SIZE;
		}
		beOsMutexUnlock(m_mutex);
		return &m_cursor;
	}

	if (offset >= m_first.offset) {
		beOsMutexUnlock(m_mutex);
		return LoadCursor(offset);
	}

	/* before the first entry: back to it */
	if (m_stream->Seek(m_firstOffset + BE_TS_INDEX_ENTRY_SIZE, BE_STREAM_SEEK_SET) !=
		    m_firstOffset + BE_TS_INDEX_ENTRY_SIZE ||
	    m_stream->Read(entries, 2 * BE_TS_INDEX_ENTRY_SIZE) != 2 * BE_TS_INDEX_ENTRY_SIZE) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	beTsIndexSwapEntry(&entries[0]);
	beTsIndexSwapEntry(&entries[1]);
	m_previousDistance = 0;
	m_cursorDistance = entries[0].offset - m_first.offset;
	m_nextDistance = entries[1].offset - entries[0].offset;
	m_cursor = m_first;
	m_cursorOffset = m_firstOffset;
	beOsMutexUnlock(m_mutex);
	return &m_cursor;
}

BeTsIndexEntry *BeTsIndex::GetCursor()
{
	BeTsIndexEntry *cursor = 0;

	beOsMutexLock(m_mutex);
	if (m_first.IsValid() && m_last.IsValid() && m_open)
		cursor = &m_cursor;
	beOsMutexUnlock(m_mutex);
	return cursor;
}

BeTsIndexEntry *BeTsIndex::Next()
{
	BeTsIndexEntry entries[3] = {};
	SceInt64 offset;
	int count;
	int i;

	beOsMutexLock(m_mutex);
	if (!m_first.IsValid() || !m_last.IsValid() || m_cursorOffset >= m_lastOffset || !m_open ||
	    m_cursorOffset == m_lastOffset) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	offset = m_cursorOffset + BE_TS_INDEX_ENTRY_SIZE;
	if (m_stream->Seek(offset, BE_STREAM_SEEK_SET) != offset) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	/* the next entry and up to two after it, for the distances */
	count = 3;
	if (offset == m_lastOffset)
		count = 1;
	if (offset + BE_TS_INDEX_ENTRY_SIZE == m_lastOffset)
		count = 2;
	if (m_stream->Read(entries, BE_TS_INDEX_ENTRY_SIZE * count) != BE_TS_INDEX_ENTRY_SIZE * count) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	for (i = 0; i < count; i++)
		beTsIndexSwapEntry(&entries[i]);

	m_previousDistance = m_cursorDistance;
	m_cursorDistance = m_nextDistance;
	if (count == 1) {
		if (m_complete && m_header.endOffset != 0 && m_cursorDistance == 0)
			m_cursorDistance = m_header.endOffset - entries[0].offset;
		m_nextDistance = 0;
	} else if (count == 2) {
		m_nextDistance = 0;
		if (m_complete && m_header.endOffset != 0)
			m_nextDistance = m_header.endOffset - entries[1].offset;
	} else {
		m_nextDistance = entries[2].offset - entries[1].offset;
	}
	m_cursor = entries[0];
	m_cursorOffset += BE_TS_INDEX_ENTRY_SIZE;
	beOsMutexUnlock(m_mutex);
	return &m_cursor;
}

BeTsIndexEntry *BeTsIndex::Previous()
{
	BeTsIndexEntry entries[2] = {};
	SceInt64 offset;
	int count;
	int i;

	beOsMutexLock(m_mutex);
	if (!m_first.IsValid() || !m_last.IsValid() || m_cursorOffset <= m_firstOffset ||
	    m_firstOffset == -1 || !m_open || m_cursorOffset == m_firstOffset) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	/* the previous entry and the one before it, for the distance */
	count = 2;
	if (m_cursorOffset - BE_TS_INDEX_ENTRY_SIZE == m_firstOffset)
		count = 1;
	offset = m_cursorOffset - BE_TS_INDEX_ENTRY_SIZE * count;
	if (m_stream->Seek(offset, BE_STREAM_SEEK_SET) != offset) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	if (m_stream->Read(entries, BE_TS_INDEX_ENTRY_SIZE * count) != BE_TS_INDEX_ENTRY_SIZE * count) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	for (i = 0; i < count; i++)
		beTsIndexSwapEntry(&entries[i]);

	m_nextDistance = m_cursorDistance;
	m_cursorDistance = m_previousDistance;
	if (count == 1) {
		m_previousDistance = 0;
		m_cursor = entries[0];
	} else {
		m_previousDistance = entries[1].offset - entries[0].offset;
		m_cursor = entries[1];
	}
	m_cursorOffset -= BE_TS_INDEX_ENTRY_SIZE;
	beOsMutexUnlock(m_mutex);
	return &m_cursor;
}

BeTsIndexEntry *BeTsIndex::SeekCursor(SceUInt64 offset)
{
	if (!m_first.IsValid() || !m_last.IsValid())
		return 0;
	if (m_cursor.offset <= offset && offset - m_cursor.offset < static_cast<SceUInt64>(m_cursorDistance))
		return &m_cursor;
	if (m_cursor.offset + m_cursorDistance <= offset &&
	    offset - m_cursor.offset <= static_cast<SceUInt64>(m_cursorDistance + m_nextDistance))
		return Next();
	if (offset >= m_cursor.offset ||
	    m_cursor.offset - offset > static_cast<SceUInt64>(m_previousDistance))
		return MoveCursor(offset);
	return Previous();
}

BeTsIndexEntry *BeTsIndex::GetFirst()
{
	if (m_first.IsValid())
		return &m_first;
	return 0;
}

BeTsIndexEntry *BeTsIndex::GetLast()
{
	if (m_last.IsValid())
		return &m_last;
	return 0;
}

bool BeTsIndex::WriteHeader(SceUInt64 firstPts, SceUInt64 markPts, SceUInt64 psiOffset,
			    SceUInt32 psiSize, SceUInt64 endOffset)
{
	BeTsIndexHeader header;
	SceInt64 written;

	if (!m_open)
		return false;
	if (!m_positioned) {
		beOsMutexLock(m_mutex);
		if (m_stream->Seek(0, BE_STREAM_SEEK_SET) != 0) {
			beOsMutexUnlock(m_mutex);
			return false;
		}
	}
	g_beClibStrncpy(header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE);
	header.firstPts = firstPts;
	header.lastPts = ~0ULL;
	header.markPts = markPts;
	header.endOffset = endOffset;
	header.psiOffset = psiOffset;
	header.psiSize = psiSize;
	header.reserved = 0;
	beTsIndexSwapHeader(&header);

	if (m_positioned) {
		if (m_stream->WriteAt(&header, BE_TS_INDEX_HEADER_SIZE, 0) != BE_TS_INDEX_HEADER_SIZE)
			return false;
		return Load(BE_TS_INDEX_LOAD_HEADER);
	}
	written = m_stream->Write(&header, BE_TS_INDEX_HEADER_SIZE);
	beOsMutexUnlock(m_mutex);
	if (written != BE_TS_INDEX_HEADER_SIZE)
		return false;
	return Load(BE_TS_INDEX_LOAD_HEADER);
}

bool BeTsIndex::AddEntry(BeTsIndexEntry *entry)
{
	if (!m_open || m_last.offset > entry->offset)
		return false;
	/* an entry before the last one is dropped */
	if (beTsIndexPtsAfter(m_last.pts, m_first.pts) && beTsIndexPtsAfter(m_last.pts, entry->pts) &&
	    m_last.offset != 0)
		return false;

	beOsMutexLock(m_mutex);
	if (!m_positioned) {
		m_stream->IsOpen();
		if (m_stream->Seek(0, BE_STREAM_SEEK_END) != m_stream->GetSize()) {
			beOsMutexUnlock(m_mutex);
			return false;
		}
		beTsIndexSwapEntry(entry);
		if (m_stream->Write(entry, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
			beOsMutexUnlock(m_mutex);
			beTsIndexSwapEntry(entry);
			return false;
		}
	} else {
		SceInt64 position = m_stream->GetPosition();

		m_stream->IsOpen();
		beTsIndexSwapEntry(entry);
		if (m_stream->WriteAt(entry, BE_TS_INDEX_ENTRY_SIZE, m_stream->GetSize()) != BE_TS_INDEX_ENTRY_SIZE) {
			beTsIndexSwapEntry(entry);
			return false;
		}
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
	}
	beOsMutexUnlock(m_mutex);
	beTsIndexSwapEntry(entry);
	return Load(BE_TS_INDEX_LOAD_ENTRIES);
}

bool BeTsIndex::Terminate()
{
	if (!m_open)
		return false;

	BeTsIndexEntry terminator = {};

	terminator.pts = ~0ULL;
	beOsMutexLock(m_mutex);
	beTsIndexSwapEntry(&terminator);
	if (m_positioned) {
		SceInt64 position = m_stream->GetPosition();

		m_stream->IsOpen();
		if (m_stream->WriteAt(&terminator, BE_TS_INDEX_ENTRY_SIZE, m_stream->GetSize()) !=
		    BE_TS_INDEX_ENTRY_SIZE)
			return false;
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
	} else {
		m_stream->IsOpen();
		if (m_stream->Seek(0, BE_STREAM_SEEK_END) != m_stream->GetSize()) {
			beOsMutexUnlock(m_mutex);
			return false;
		}
		if (m_stream->Write(&terminator, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE) {
			beOsMutexUnlock(m_mutex);
			return false;
		}
	}
	beOsMutexUnlock(m_mutex);
	return Load(BE_TS_INDEX_LOAD_ENTRIES);
}

/* Writes a changed copy of the header over the file's and reads it back. */
inline bool BeTsIndex::StoreHeader(BeTsIndexHeader *header)
{
	beTsIndexSwapHeader(header);
	if (m_positioned) {
		if (m_stream->WriteAt(header, BE_TS_INDEX_HEADER_SIZE, 0) != BE_TS_INDEX_HEADER_SIZE)
			return false;
		return Load(BE_TS_INDEX_LOAD_HEADER);
	}
	beOsMutexLock(m_mutex);
	if (m_stream->Seek(0, BE_STREAM_SEEK_SET) != 0) {
		beOsMutexUnlock(m_mutex);
		return false;
	}
	if (m_stream->Write(header, BE_TS_INDEX_HEADER_SIZE) != BE_TS_INDEX_HEADER_SIZE) {
		beOsMutexUnlock(m_mutex);
		return false;
	}
	beOsMutexUnlock(m_mutex);
	return Load(BE_TS_INDEX_LOAD_HEADER);
}

bool BeTsIndex::SetMarkPts(const SceUInt64 *pts)
{
	SceUInt64 mark;
	SceUInt64 last;

	if (g_beClibMemcmp(m_header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE) != 0 || !m_open)
		return false;

	BeTsIndexHeader header = m_header;

	mark = *pts;
	if (mark < header.firstPts)
		mark += BE_TS_INDEX_PTS_WRAP;
	last = header.lastPts;
	if (last < header.firstPts)
		last += BE_TS_INDEX_PTS_WRAP;
	if (mark - header.firstPts < last - header.firstPts)
		header.markPts = *pts;
	else
		header.markPts = ~0ULL;
	return StoreHeader(&header);
}

bool BeTsIndex::SetEndOffset(SceUInt64 offset)
{
	if (g_beClibMemcmp(m_header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE) != 0 || !m_open)
		return false;

	BeTsIndexHeader header = m_header;

	header.endOffset = offset;
	return StoreHeader(&header);
}

bool BeTsIndex::SetLastPts(const SceUInt64 *pts)
{
	if (g_beClibMemcmp(m_header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE) != 0 || !m_open)
		return false;

	BeTsIndexHeader header = m_header;

	header.lastPts = *pts;
	return StoreHeader(&header);
}

void BeTsIndex::Preload()
{
	if (g_beClibMemcmp(m_header.magic, BE_TS_INDEX_MAGIC, BE_TS_INDEX_MAGIC_SIZE) != 0 || !m_open)
		return;

	if (m_stream->IsSeekable()) {
		SceInt64 offset;

		for (offset = BE_TS_INDEX_HEADER_SIZE; offset < m_stream->GetSize(); offset += BE_TS_INDEX_ENTRY_SIZE) {
			BeTsIndexEntry entry = {};

			if (m_stream->ReadAt(&entry, BE_TS_INDEX_ENTRY_SIZE, offset) != BE_TS_INDEX_ENTRY_SIZE)
				break;
		}
	} else {
		SceInt64 position;

		beOsMutexLock(m_mutex);
		position = m_stream->GetPosition();
		m_stream->IsOpen();
		m_stream->Seek(BE_TS_INDEX_HEADER_SIZE, BE_STREAM_SEEK_SET);
		while (m_stream->GetPosition() < m_stream->GetSize()) {
			BeTsIndexEntry entry = {};

			if (m_stream->Read(&entry, BE_TS_INDEX_ENTRY_SIZE) != BE_TS_INDEX_ENTRY_SIZE)
				break;
		}
		m_stream->Seek(position, BE_STREAM_SEEK_SET);
		beOsMutexUnlock(m_mutex);
	}
}
