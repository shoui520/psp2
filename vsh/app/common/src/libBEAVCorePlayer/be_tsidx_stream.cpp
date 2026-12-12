#include <scetypes.h>
#include "be_mem.h"
#include "be_os.h"
#include "be_param.h"
#include "be_tsidx_stream.h"

BeTsIdxStream::BeTsIdxStream()
{
	m_source = 0;
	m_demuxer = 0;
	m_open = false;
	m_psiFlags = 0;
	m_psiSize = 0;
	m_capabilities = BE_TSIDX_CAPABILITIES;
	m_playing = false;
	m_headerDone = false;
	m_speed = BE_TSIDX_SPEED_NORMAL;
	m_programPid = -1;
	m_videoPid = -1;
	m_videoStreamType = -1;
	m_scanner = 0;
	m_sourcePositioned = false;
	m_patOffset = ~0ULL;
	m_endOffset = 0;
	m_mutex = beOsMutexCreate();
}

void BeTsIdxStream::Close()
{
	if (!m_open)
		return;
	beOsMutexLock(m_mutex);
	if (m_demuxer) {
		delete m_demuxer;
		m_demuxer = 0;
	}
	if (m_openMode & BE_STREAM_PERM_WRITE) {
		if (m_endOffset == 0 || m_source->GetPosition() == m_endOffset) {
			if (m_endOffset == 0)
				m_index.SetEndOffset(m_source->GetPosition());
			if (m_index.GetHeader() && m_index.GetHeader()->lastPts == ~0ULL)
				m_index.SetLastPts(&m_lastPts);
			if (!m_index.IsComplete())
				m_index.Terminate();
			Flush();
		}
	}
	m_index.Close();
	if (m_option.sourceOption)
		beBufferFree((void *)m_option.sourceOption);
	if (m_option.indexOption)
		beBufferFree((void *)m_option.indexOption);
	m_option.Clear();
	if (m_source) {
		m_source->Close();
		delete m_source;
		m_source = 0;
	}
	m_frames.Term();
	if (m_scanner) {
		delete m_scanner;
		m_scanner = 0;
	}
	m_speed = BE_TSIDX_SPEED_NORMAL;
	m_open = false;
	m_sourcePositioned = false;
	m_lastFrame.Clear();
	beOsMutexUnlock(m_mutex);
}

BeTsIdxStream::~BeTsIdxStream()
{
	Close();
	beOsMutexDelete(m_mutex);
}

bool BeTsIdxStream::Open(const char *url, int perm, const BeStreamOption *option)
{
	const BeTsIdxStreamOption *streamOption = (const BeTsIdxStreamOption *)option;
	BeStream *stream;
	BeTsDemuxerParam param;
	int consumed;
	int done;
	int sourcePerm;
	int size;
	char *psi;
	int read;

	if (m_open || g_beClibStrncmp(url, BE_TSIDX_SCHEME, BE_TSIDX_SCHEME_SIZE) != 0)
		return false;
	stream = beStreamCreate(url + BE_TSIDX_SCHEME_SIZE);
	if (stream == 0)
		return false;
	if ((stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0) {
		delete stream;
		return false;
	}
	beOsMutexLock(m_mutex);
	m_source = static_cast<BeRandomAccessStream *>(stream);
	m_lastFrame.Clear();
	m_option.Clear();
	if (streamOption) {
		m_option.indexPerm = streamOption->indexPerm;
		m_option.transform = streamOption->transform;
		m_option.sourceOptionSize = streamOption->sourceOptionSize;
		if (m_option.sourceOptionSize) {
			m_option.sourceOption = (const BeStreamOption *)beBufferAlloc(streamOption->sourceOptionSize, 16);
			g_beClibMemcpy((void *)m_option.sourceOption, streamOption->sourceOption,
				       streamOption->sourceOptionSize);
		}
		m_option.indexOptionSize = streamOption->indexOptionSize;
		if (m_option.indexOptionSize) {
			m_option.indexOption = (const BeStreamOption *)beBufferAlloc(streamOption->indexOptionSize, 16);
			g_beClibMemcpy((void *)m_option.indexOption, streamOption->indexOption,
				       streamOption->indexOptionSize);
		}
		if (g_beClibStrlen(streamOption->indexUrl))
			g_beClibStrncpy(m_option.indexUrl, streamOption->indexUrl, sizeof(m_option.indexUrl));
		m_option.frameBufferSize = streamOption->frameBufferSize;
		m_option.sequential = streamOption->sequential;
		m_option.positioned = streamOption->positioned;
		m_option.indexOnly = streamOption->indexOnly;
		m_option.packetHeaderSize = streamOption->packetHeaderSize;
		m_option.packetHeaderBeforeSync = streamOption->packetHeaderBeforeSync;
	} else {
		g_beClibSnprintf(m_option.indexUrl, sizeof(m_option.indexUrl), BE_TSIDX_INDEX_URL_FORMAT,
				 url + BE_TSIDX_SCHEME_SIZE);
	}
	sourcePerm = perm;
	if (m_option.positioned)
		sourcePerm |= BE_STREAM_PERM_READ | BE_STREAM_PERM_WRITE;
	if (m_option.indexOnly && (sourcePerm & BE_STREAM_PERM_WRITE))
		sourcePerm &= ~BE_STREAM_PERM_WRITE;
	if (!m_source->Open(url + BE_TSIDX_SCHEME_SIZE, sourcePerm | BE_STREAM_PERM_READ,
			    m_option.sourceOption)) {
		if (m_option.sourceOption)
			beBufferFree((void *)m_option.sourceOption);
		if (m_option.indexOption)
			beBufferFree((void *)m_option.indexOption);
		m_option.Clear();
		delete m_source;
		m_source = 0;
		beOsMutexUnlock(m_mutex);
		return false;
	}
	m_sourcePositioned = m_option.positioned && m_source->IsSeekable();
	if (perm & BE_STREAM_PERM_TRUNCATE)
		m_option.indexPerm |= BE_STREAM_PERM_TRUNCATE;
	if (!m_index.Open(m_option.indexUrl, m_option.indexPerm, m_option.indexOption, m_option.positioned)) {
		if (m_option.sourceOption)
			beBufferFree((void *)m_option.sourceOption);
		if (m_option.indexOption)
			beBufferFree((void *)m_option.indexOption);
		m_option.Clear();
		delete m_source;
		m_source = 0;
		beOsMutexUnlock(m_mutex);
		return false;
	}
	m_headerDone = false;
	m_headerRead = 0;
	if (m_index.GetHeader() &&
	    (m_index.GetHeader()->markPts == ~0ULL ||
	     m_index.GetHeader()->markPts == m_index.GetHeader()->firstPts))
		m_headerDone = true;
	if (perm & BE_STREAM_PERM_WRITE) {
		m_demuxer = new BeTsDemuxer();
		if (m_demuxer == 0) {
			if (m_option.sourceOption)
				beBufferFree((void *)m_option.sourceOption);
			if (m_option.indexOption)
				beBufferFree((void *)m_option.indexOption);
			m_option.Clear();
			delete m_source;
			m_source = 0;
			m_index.Close();
			beOsMutexUnlock(m_mutex);
			return false;
		}
		m_psiFlags = 0;
		m_programPid = -1;
		m_videoPid = -1;
		m_videoStreamType = -1;
		m_patOffset = ~0ULL;
		m_psiSize = 0;
		m_endOffset = 0;
		m_lastPts = 0;
		m_frames.Init(m_option.frameBufferSize, GetPacketSize());
		param.version = BE_TS_DEMUXER_PARAM_VERSION;
		param.userData = this;
		param.listener = this;
		param.initialBlocks = BE_TSIDX_DEMUXER_BLOCKS;
		param.growBlocks = BE_TSIDX_DEMUXER_GROW_BLOCKS;
		param.maxFreeBlocks = BE_TSIDX_DEMUXER_FREE_BLOCKS;
		param.extraHeaderSize = m_option.packetHeaderSize;
		param.extraHeaderBeforeSync = m_option.packetHeaderBeforeSync;
		param.streamInfo = 0;
		m_demuxer->Initialize(&param);
		if (m_index.GetHeader() && m_source->GetSize() < (SceInt64)m_index.GetHeader()->endOffset) {
			size = m_index.GetHeader()->psiSize;
			psi = new char[size];
			if (m_sourcePositioned) {
				read = m_source->ReadAt(psi, size, m_index.GetHeader()->psiOffset);
			} else {
				m_source->Seek(m_index.GetHeader()->psiOffset, BE_STREAM_SEEK_SET);
				read = m_source->Read(psi, size);
				m_source->Seek(0, BE_STREAM_SEEK_END);
			}
			for (done = 0; done < read; done += consumed)
				m_demuxer->Parse((const uint8_t *)psi + done, read - done, &consumed,
						 m_index.GetHeader()->psiOffset + done);
			m_endOffset = m_index.GetHeader()->endOffset;
			delete[] psi;
		}
	}
	m_openMode = perm;
	g_beClibStrncpy(m_url, url, BE_STREAM_URL_SIZE);
	m_speed = BE_TSIDX_SPEED_NORMAL;
	m_scanner = 0;
	m_open = true;
	beOsMutexUnlock(m_mutex);
	return true;
}

bool BeTsIdxStream::IsOpen()
{
	bool open;

	if (!m_open)
		return false;
	beOsMutexLock(m_mutex);
	open = m_source->IsOpen();
	beOsMutexUnlock(m_mutex);
	return open;
}

SceInt64 BeTsIdxStream::Read(void *buffer, SceUInt32 size)
{
	BeTsIndexHeader *header;
	BeTsIndexEntry *cursor;
	BeTsIndexEntry *next;
	BeTsIndexEntry entry;
	char *data;
	int packetSize;
	SceUInt32 wanted;
	SceUInt32 done;
	SceUInt32 count;
	SceUInt32 frameLeft;
	SceInt64 position;
	SceInt64 saved;
	int got;
	int retries;
	int skip;
	SceUInt32 excess;
	char *scratch;
	bool inHeader;

	if (!m_open || !m_playing)
		return -1;
	beOsMutexLock(m_mutex);
	packetSize = GetPacketSize();
	if ((int)size % packetSize != 0) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	wanted = size;
	data = (char *)buffer;
	if (m_option.transform)
		data = new char[size];
	header = m_index.GetHeader();
	if (header == 0)
		return -1;
	inHeader = false;
	done = 0;
	if (m_option.sequential || m_headerDone) {
		m_source->GetPosition();
	} else {
		if (m_source->GetPosition() != (SceInt64)(header->psiOffset + m_headerRead) &&
		    m_source->Seek(header->psiOffset + m_headerRead, BE_STREAM_SEEK_SET) !=
			    (SceInt64)(header->psiOffset + m_headerRead)) {
			beOsMutexUnlock(m_mutex);
			return 0;
		}
		if (wanted > header->psiSize - m_headerRead)
			wanted = header->psiSize - m_headerRead;
		inHeader = true;
	}
	if ((m_speed < 0 || m_speed > BE_TSIDX_SPEED_NORMAL) && !inHeader) {
		retries = 0;
		while (done < wanted) {
			cursor = m_index.GetCursor();
			position = m_source->GetPosition();
			if (cursor == 0)
				break;
			if (position < (SceInt64)cursor->offset) {
				position = m_source->Seek(cursor->offset, BE_STREAM_SEEK_SET);
				if (position < 0)
					break;
				frameLeft = cursor->size;
			} else if (position >= (SceInt64)(cursor->offset + cursor->size)) {
				if (m_speed > 0) {
					next = m_index.Next();
					if (next == 0) {
						if (cursor->offset != m_index.GetLast()->offset || retries > 5)
							break;
						retries++;
						next = cursor;
					}
				} else {
					next = m_index.Previous();
					if (next == 0) {
						if (cursor->offset != m_index.GetFirst()->offset || retries > 5)
							break;
						retries++;
						next = cursor;
					}
				}
				if (m_source->Seek(next->offset, BE_STREAM_SEEK_SET) < 0)
					break;
				continue;
			} else {
				frameLeft = cursor->offset + cursor->size - position;
			}
			count = frameLeft;
			if ((int)frameLeft > (int)(wanted - done))
				count = wanted - done;
			got = m_source->Read(data + done, count);
			if (got < 0) {
				if (done != 0)
					break;
				beOsMutexUnlock(m_mutex);
				return got;
			}
			if (count != frameLeft && count == got) {
				skip = frameLeft - count;
				scratch = new char[skip];
				if (scratch) {
					saved = m_source->GetPosition();
					if (m_source->Read(scratch, skip) == skip) {
						m_source->Seek(saved, BE_STREAM_SEEK_SET);
					} else {
						m_source->Seek(-got, BE_STREAM_SEEK_CUR);
						got = 0;
					}
					delete[] scratch;
				} else {
					m_source->Seek(-got, BE_STREAM_SEEK_CUR);
					got = 0;
				}
			}
			if (count != got && got != 0) {
				m_source->Seek(-got, BE_STREAM_SEEK_CUR);
				got = 0;
			}
			if (position >= (SceInt64)cursor->offset &&
			    position + count == cursor->offset + cursor->size && count == got) {
				if (cursor->offset == m_lastFrame.entry.offset &&
				    cursor->size == m_lastFrame.entry.size) {
					m_lastFrame.repeats++;
				} else {
					m_lastFrame.Clear();
					m_lastFrame.entry = *cursor;
				}
			}
			if (got == 0 && m_lastFrame.repeats < 3 && m_lastFrame.entry.IsValid()) {
				if (m_source->Seek(m_lastFrame.entry.offset, BE_STREAM_SEEK_SET) ==
				    (SceInt64)m_lastFrame.entry.offset) {
					count = m_lastFrame.entry.size;
					if (count > wanted - done)
						count = wanted - done;
					position = m_source->Read((char *)buffer + done, count);
					if (position > 0) {
						got = position;
						if (position == m_lastFrame.entry.size)
							m_lastFrame.repeats++;
					}
				}
			}
			if (got % packetSize != 0) {
				excess = got % packetSize;
				m_source->Seek(-excess, BE_STREAM_SEEK_CUR);
				got -= excess;
			}
			if (m_option.transform &&
			    m_option.transform->Process(data + done, (char *)buffer + done, got) != got) {
				delete[] data;
				beOsMutexUnlock(m_mutex);
				return -1;
			}
			done += got;
			if (got == 0)
				break;
		}
		got = done;
	} else {
		got = m_source->Read(data, wanted);
		if (got < 0) {
			if (m_option.transform)
				delete[] data;
			beOsMutexUnlock(m_mutex);
			return got;
		}
		if (got % packetSize != 0) {
			m_source->Seek(-(SceInt64)(got % packetSize), BE_STREAM_SEEK_CUR);
			got -= got % packetSize;
		}
		if (m_option.transform && got > 0 && m_option.transform->Process(data, buffer, got) != got) {
			delete[] data;
			beOsMutexUnlock(m_mutex);
			return -1;
		}
	}
	if (m_option.transform)
		delete[] data;
	if (m_option.sequential || m_headerDone) {
		m_index.SeekCursor(m_source->GetPosition());
	} else {
		m_headerRead += got;
		if (m_headerRead == header->psiSize) {
			m_headerDone = true;
			entry.Clear();
			if (m_index.FindByPts(header->markPts, &entry))
				m_source->Seek(entry.offset, BE_STREAM_SEEK_SET);
		}
	}
	beOsMutexUnlock(m_mutex);
	return got;
}

SceInt64 BeTsIdxStream::Write(const void *buffer, SceUInt32 size)
{
	SceInt64 offset;
	int written;
	SceInt64 total;
	SceInt64 parsed;
	int packetSize;
	const void *data;
	int consumed;

	if (!m_open)
		return -1;
	beOsMutexLock(m_mutex);
	offset = m_source->GetPosition();
	packetSize = GetPacketSize();
	if ((int)size % packetSize != 0) {
		beOsMutexUnlock(m_mutex);
		return 0;
	}
	data = buffer;
	if (m_option.transform)
		data = new char[size];
	if (!m_option.indexOnly) {
		written = m_source->Write(buffer, size);
		size = written;
		if (written < 0) {
			if (m_option.transform)
				delete[] (char *)data;
			beOsMutexUnlock(m_mutex);
			return written;
		}
		if ((int)size % packetSize != 0) {
			m_source->Seek(-(SceInt64)((int)size % packetSize), BE_STREAM_SEEK_CUR);
			size -= (int)size % packetSize;
		}
	}
	if (m_option.transform && (int)size > 0 &&
	    m_option.transform->Process(buffer, (void *)data, size) != (int)size) {
		delete[] (char *)data;
		beOsMutexUnlock(m_mutex);
		return -1;
	}
	total = (int)size;
	if (m_demuxer) {
		for (parsed = 0; parsed < total; parsed += consumed)
			m_demuxer->Parse((const uint8_t *)data + parsed, total - parsed, &consumed, parsed + offset);
	}
	if (m_option.transform)
		delete[] (char *)data;
	beOsMutexUnlock(m_mutex);
	return total;
}

SceInt64 BeTsIdxStream::GetSize()
{
	return m_source->GetSize();
}

SceInt64 BeTsIdxStream::GetPosition()
{
	return m_source->GetPosition();
}

bool BeTsIdxStream::IsAvailable()
{
	return m_open;
}

int BeTsIdxStream::Flush()
{
	if (!m_index.Flush())
		return 0;
	if (m_source == 0)
		return 0;
	return m_source->Flush();
}

SceInt64 BeTsIdxStream::Seek(SceInt64 offset, int whence)
{
	SceInt64 result;

	beOsMutexLock(m_mutex);
	result = m_source->Seek(offset, whence);
	if (result >= 0 && (m_openMode & BE_STREAM_PERM_READ))
		m_index.SeekCursor(m_source->GetPosition());
	beOsMutexUnlock(m_mutex);
	return result;
}

SceInt64 BeTsIdxStream::WriteAt(const void *buffer, SceUInt32 size, SceInt64 offset)
{
	int written;
	SceInt64 total;
	SceInt64 parsed;
	int packetSize;
	const void *data;
	int consumed;

	if (!m_open || m_source == 0)
		return -1;
	if (!m_sourcePositioned)
		return -1;
	packetSize = GetPacketSize();
	if ((int)size % packetSize != 0)
		return 0;
	data = buffer;
	if (m_option.transform)
		data = new char[size];
	if (!m_option.indexOnly) {
		written = m_source->WriteAt(buffer, size, offset);
		size = written;
		if (written < 0) {
			if (m_option.transform)
				delete[] (char *)data;
			return written;
		}
	}
	if ((int)size % packetSize != 0)
		size -= (int)size % packetSize;
	if (m_option.transform && (int)size > 0 &&
	    m_option.transform->Process(buffer, (void *)data, size) != (int)size) {
		delete[] (char *)data;
		return -1;
	}
	total = (int)size;
	if (m_demuxer) {
		for (parsed = 0; parsed < total; parsed += consumed)
			m_demuxer->Parse((const uint8_t *)data + parsed, total - parsed, &consumed, parsed + offset);
	}
	if (m_option.transform)
		delete[] (char *)data;
	return total;
}

SceInt64 BeTsIdxStream::ReadAt(void *buffer, SceUInt32 size, SceInt64 offset)
{
	if (!m_open || m_source == 0 || !m_sourcePositioned)
		return -1;
	return m_source->ReadAt(buffer, size, offset);
}

int BeTsIdxStream::GetSpeed()
{
	return m_speed;
}

bool BeTsIdxStream::FastForward(int speed)
{
	BeTsIndexEntry *cursor;

	if ((m_openMode & BE_STREAM_PERM_READ) == 0)
		return false;
	beOsMutexLock(m_mutex);
	if (speed == 0) {
		if (m_speed > 0)
			m_speed *= 2;
		else
			m_speed = BE_TSIDX_SPEED_FORWARD;
	} else {
		if (speed <= 0) {
			beOsMutexUnlock(m_mutex);
			return false;
		}
		m_speed = speed;
	}
	if (m_speed > BE_TSIDX_SPEED_NORMAL) {
		cursor = m_index.GetCursor();
		if (cursor == 0) {
			m_speed = BE_TSIDX_SPEED_NORMAL;
			beOsMutexUnlock(m_mutex);
			return false;
		}
		m_source->Seek(cursor->offset, BE_STREAM_SEEK_SET);
	}
	m_lastFrame.Clear();
	beOsMutexUnlock(m_mutex);
	return true;
}

bool BeTsIdxStream::Rewind(int speed)
{
	BeTsIndexEntry *cursor;

	if ((m_openMode & BE_STREAM_PERM_READ) == 0)
		return false;
	beOsMutexLock(m_mutex);
	if (speed == 0) {
		if (m_speed < 0)
			m_speed *= 2;
		else
			m_speed = BE_TSIDX_SPEED_REWIND;
	} else {
		if (speed >= 0) {
			beOsMutexUnlock(m_mutex);
			return false;
		}
		m_speed = speed;
	}
	if (m_speed < 0) {
		cursor = m_index.GetCursor();
		if (cursor == 0) {
			m_speed = BE_TSIDX_SPEED_NORMAL;
			beOsMutexUnlock(m_mutex);
			return false;
		}
		m_source->Seek(cursor->offset, BE_STREAM_SEEK_SET);
	}
	m_lastFrame.Clear();
	beOsMutexUnlock(m_mutex);
	return true;
}

bool BeTsIdxStream::RequestStart(int position)
{
	BeTsIndexEntry entry;

	if ((m_openMode & BE_STREAM_PERM_READ) == 0)
		return false;
	entry.Clear();
	beOsMutexLock(m_mutex);
	if (!m_index.FindByTime(position, &entry)) {
		beOsMutexUnlock(m_mutex);
		return false;
	}
	if (m_source->Seek(entry.offset, BE_STREAM_SEEK_SET) != (SceInt64)entry.offset) {
		beOsMutexUnlock(m_mutex);
		return false;
	}
	if (!m_index.MoveCursor(entry.offset)) {
		beOsMutexUnlock(m_mutex);
		return false;
	}
	beOsMutexUnlock(m_mutex);
	m_lastFrame.Clear();
	return true;
}

bool BeTsIdxStream::ResumePlayer()
{
	beOsMutexLock(m_mutex);
	if ((m_openMode & BE_STREAM_PERM_READ) == 0 || (m_playing && m_speed == BE_TSIDX_SPEED_NORMAL)) {
		beOsMutexUnlock(m_mutex);
		return false;
	}
	m_playing = true;
	if (m_speed < 0 || m_speed > BE_TSIDX_SPEED_NORMAL) {
		m_speed = BE_TSIDX_SPEED_NORMAL;
		if (m_index.GetCursor())
			m_source->Seek(m_index.GetCursor()->offset, BE_STREAM_SEEK_SET);
	}
	beOsMutexUnlock(m_mutex);
	return true;
}

bool BeTsIdxStream::PausePlayer()
{
	beOsMutexLock(m_mutex);
	if (m_playing && (m_openMode & BE_STREAM_PERM_READ)) {
		m_playing = false;
		if (m_speed < 0 || m_speed > BE_TSIDX_SPEED_NORMAL) {
			m_speed = BE_TSIDX_SPEED_NORMAL;
			if (m_index.GetCursor())
				m_source->Seek(m_index.GetCursor()->offset, BE_STREAM_SEEK_SET);
		}
		beOsMutexUnlock(m_mutex);
		return true;
	}
	beOsMutexUnlock(m_mutex);
	return false;
}

int BeTsIdxStream::GetCurrentTime()
{
	BeTsIndexHeader *header;
	SceUInt64 pts;
	SceUInt64 first;

	if (!m_open)
		return -1;
	if (m_index.GetHeader() == 0 || m_index.GetCursor() == 0)
		return -1;
	header = m_index.GetHeader();
	pts = m_index.GetCursor()->pts;
	first = header->firstPts;
	if (first > pts)
		pts += BE_TS_INDEX_PTS_WRAP;
	return (pts - first) / BE_TS_INDEX_PTS_PER_MS;
}

int BeTsIdxStream::GetDuration()
{
	BeTsIndexHeader *header;
	SceUInt64 last;
	SceUInt64 first;

	if (!m_open || m_index.GetHeader() == 0)
		return -1;
	header = m_index.GetHeader();
	last = header->lastPts;
	if (!m_index.IsComplete()) {
		if (m_index.GetLast() == 0)
			return -1;
		last = m_index.GetLast()->pts;
	}
	first = header->firstPts;
	if (last < first)
		last += BE_TS_INDEX_PTS_WRAP;
	return (last - first) / BE_TS_INDEX_PTS_PER_MS;
}

int BeTsIdxStream::GetTimeAtOffset(SceUInt64 offset)
{
	BeTsIndexEntry entry;

	if (!m_open || m_index.GetHeader() == 0)
		return -1;
	entry.Clear();
	if (!m_index.FindByOffset(offset, &entry))
		return -1;
	if (entry.pts < m_index.GetHeader()->firstPts)
		entry.pts += BE_TS_INDEX_PTS_WRAP;
	return (entry.pts - m_index.GetHeader()->firstPts) / BE_TS_INDEX_PTS_PER_MS;
}

SceInt64 BeTsIdxStream::GetOffsetAtTime(int time)
{
	BeTsIndexEntry entry;

	entry.Clear();
	if (!m_index.FindByTime(time, &entry))
		return -1;
	return entry.offset;
}

bool BeTsIdxStream::LoadIndex()
{
	if (!m_open)
		return false;
	if (m_capabilities & BE_STREAM_WRITE)
		Flush();
	return m_index.Load(BE_TS_INDEX_LOAD_HEADER | BE_TS_INDEX_LOAD_ENTRIES);
}

bool BeTsIdxStream::SetMarkPts(SceUInt64 pts)
{
	if (!m_open)
		return false;
	return m_index.SetMarkPts(&pts);
}

int BeTsIdxStream::GetIndexedDuration()
{
	BeTsIndexHeader *header;
	SceUInt64 mark;
	SceUInt64 first;

	if (!m_open || m_index.GetHeader() == 0)
		return -1;
	header = m_index.GetHeader();
	if (header->markPts == ~0ULL)
		return -2;
	mark = header->markPts;
	first = header->firstPts;
	if (mark < first)
		mark += BE_TS_INDEX_PTS_WRAP;
	return (int)(mark - first) / BE_TS_INDEX_PTS_PER_MS;
}

bool BeTsIdxStream::IsInSync(BeRandomAccessStream *stream)
{
	BeTsIndexEntry *last;

	if (m_open && (m_openMode & BE_STREAM_PERM_WRITE) && !m_index.IsComplete()) {
		if (m_index.GetHeader()) {
			if (m_index.GetLast()) {
				last = m_index.GetLast();
				beOsMutexLock(m_mutex);
				if (stream->Seek(last->offset + last->size, BE_STREAM_SEEK_SET) ==
					    (SceInt64)(last->offset + last->size) &&
				    m_source->Seek(last->offset + last->size, BE_STREAM_SEEK_SET) ==
					    (SceInt64)(last->offset + last->size)) {
					beOsMutexUnlock(m_mutex);
					return true;
				}
				beOsMutexUnlock(m_mutex);
			}
		} else {
			beOsMutexLock(m_mutex);
			if (stream->Seek(0, BE_STREAM_SEEK_SET) == 0 &&
			    m_source->Seek(0, BE_STREAM_SEEK_SET) == 0) {
				beOsMutexUnlock(m_mutex);
				return true;
			}
			beOsMutexUnlock(m_mutex);
		}
		stream->Seek(0, BE_STREAM_SEEK_END);
		return false;
	}
	stream->Seek(0, BE_STREAM_SEEK_END);
	if (m_index.IsComplete() && m_open)
		m_source->Seek(0, BE_STREAM_SEEK_END);
	return false;
}

int BeTsIdxStream::SetEndOffset(SceUInt64 offset)
{
	if (m_openMode & BE_STREAM_PERM_WRITE) {
		m_endOffset = offset;
		if (m_index.GetHeader()) {
			m_index.SetEndOffset(m_endOffset);
			Flush();
		}
	}
	return 0;
}

int BeTsIdxStream::GetHeaderRange(SceUInt64 *offset)
{
	if (!m_open)
		return -1;
	if (m_index.GetHeader() == 0)
		return -1;
	*offset = m_index.GetHeader()->psiOffset;
	return m_index.GetHeader()->psiSize;
}

int BeTsIdxStream::ReadHeader(void *buffer, int size)
{
	int psiSize;
	SceUInt64 psiOffset;
	SceInt64 position;
	char *data;

	if (!m_open || m_index.GetHeader() == 0)
		return -1;
	beOsMutexLock(m_mutex);
	psiSize = m_index.GetHeader()->psiSize;
	psiOffset = m_index.GetHeader()->psiOffset;
	position = m_source->GetPosition();
	if (size < psiSize) {
		beOsMutexUnlock(m_mutex);
		return -1;
	}
	m_source->Seek(psiOffset, BE_STREAM_SEEK_SET);
	data = (char *)buffer;
	if (m_option.transform)
		data = new char[psiSize];
	if (m_source->Read(data, psiSize) != psiSize) {
		m_source->Seek(position, BE_STREAM_SEEK_SET);
		if (m_option.transform)
			delete[] data;
		beOsMutexUnlock(m_mutex);
		return -1;
	}
	if (m_option.transform) {
		if (m_option.transform->Process(data, buffer, psiSize) != psiSize)
			psiSize = -1;
		delete[] data;
	}
	m_source->Seek(position, BE_STREAM_SEEK_SET);
	beOsMutexUnlock(m_mutex);
	return psiSize;
}

bool BeTsIdxStream::GetFirstPts(SceUInt64 *pts)
{
	if (!m_open)
		return false;
	if (m_index.GetHeader() == 0)
		return false;
	*pts = m_index.GetHeader()->firstPts;
	return true;
}

bool BeTsIdxStream::GetLastPts(SceUInt64 *pts)
{
	if (!m_open)
		return false;
	if (m_index.GetHeader() == 0 || !m_index.IsComplete())
		return false;
	*pts = m_index.GetHeader()->lastPts;
	return true;
}

BeStream *BeTsIdxStream::Create(const char *url)
{
	if (g_beClibStrncmp(url, BE_TSIDX_SCHEME, BE_TSIDX_SCHEME_SIZE) != 0)
		return 0;
	return new BeTsIdxStream();
}

void BeTsIdxStream::PreloadIndex()
{
	m_index.Preload();
}

void BeTsIdxStream::OnDemuxerEvent(int event, BeMp2sysPidInfo *pidInfo)
{
	int packetSize = GetPacketSize();
	BeMp2sysPidInfo *es;
	BeMp2sysPidInfo *next;
	BeMp2sysPidInfo *program;
	bool found;

	switch (event) {
	case BE_MP2SYS_EVENT_PMT_SECTION:
		m_psiFlags |= BE_TSIDX_PSI_PMT_SECTION;
		break;
	case BE_MP2SYS_EVENT_PAT_SECTION:
		m_psiFlags |= BE_TSIDX_PSI_PAT_SECTION;
		if (m_patOffset == ~0ULL)
			m_patOffset = pidInfo->timeStamp;
		break;
	case BE_MP2SYS_EVENT_PMT_PARSED:
		m_psiFlags |= BE_TSIDX_PSI_PMT;
		if ((m_psiFlags & BE_TSIDX_PSI_ALL) == BE_TSIDX_PSI_ALL && m_programPid == pidInfo->programNumber &&
		    m_index.GetHeader() == 0 && m_psiSize == 0)
			m_psiSize = pidInfo->timeStamp + packetSize - m_patOffset;
		es = m_demuxer->FindFirstEs(pidInfo, BE_MP2SYS_AV_STREAM_VIDEO_ANY);
		if (es) {
			for (next = m_demuxer->FindNextEs(pidInfo, es, BE_MP2SYS_AV_STREAM_VIDEO_ANY); next;
			     next = m_demuxer->FindNextEs(pidInfo, next, BE_MP2SYS_AV_STREAM_VIDEO_ANY))
				es = next;
			m_videoStreamType = m_demuxer->GetAvStreamType(es->pid);
			if (m_demuxer->SetPesListener(es->pid, this))
				m_videoPid = es->pid;
		}
		break;
	case BE_MP2SYS_EVENT_PAT_PARSED:
		m_psiFlags |= BE_TSIDX_PSI_PAT;
		program = 0;
		found = false;
		for (next = m_demuxer->GetNextProgram(pidInfo, 0, &found); next; next = m_demuxer->GetNextProgram(pidInfo, next, &found)) {
			if (!found)
				break;
			program = next;
		}
		if (program)
			m_programPid = program->programNumber;
		break;
	}
}

void BeTsIdxStream::OnPesHeader(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo)
{
	int packetSize = GetPacketSize();
	BeTsIndexEntry entry;
	bool keyFrame;
	SceUInt64 pts;
	SceUInt64 wrapped;

	if (pidInfo == 0 || pidInfo->valid != 1 || pidInfo->pid != m_videoPid)
		return;
	entry.Clear();
	if (m_scanner == 0) {
		m_scanner = beTsIndexCreateScanner(m_videoStreamType);
		if (m_scanner == 0)
			return;
	}
	while (m_frames.TakeFrame(&keyFrame, &entry, m_scanner, true)) {
		if (!keyFrame)
			continue;
		if (m_index.GetHeader() == 0 && (m_psiFlags & BE_TSIDX_PSI_ALL) == BE_TSIDX_PSI_ALL)
			m_index.WriteHeader(entry.pts, entry.pts, m_patOffset, m_psiSize,
					    m_endOffset != 0 ? m_endOffset :
							       pidInfo->timeStamp + packetSize);
		m_index.AddEntry(&entry);
		Flush();
	}
	pts = ((SceUInt64)pesInfo->pts.high << 32) | pesInfo->pts.low;
	m_frames.StartFrame(pts, pidInfo->timeStamp);
	if (m_lastPts != (((SceUInt64)pesInfo->pts.high << 32) | pesInfo->pts.low)) {
		wrapped = pts;
		if (wrapped < m_lastPts)
			wrapped += BE_TS_INDEX_PTS_WRAP;
		if ((wrapped - m_lastPts < BE_TS_INDEX_PTS_WINDOW && wrapped != m_lastPts) || m_lastPts == 0)
			m_lastPts = pts;
	}
}

void BeTsIdxStream::OnPesPayload(BeMp2sysPidInfo *pidInfo, BeMp2sysPesInfo *pesInfo, const void *data,
				 int size)
{
	int packetSize = GetPacketSize();
	BeTsIndexEntry entry;
	bool keyFrame;

	if (pidInfo == 0 || pidInfo->valid != 1 || pidInfo->pid != m_videoPid)
		return;
	if (m_frames.Append(data, size, pidInfo->timeStamp))
		return;
	entry.Clear();
	if (m_scanner == 0) {
		m_scanner = beTsIndexCreateScanner(m_videoStreamType);
		if (m_scanner == 0)
			return;
	}
	while (m_frames.TakeFrame(&keyFrame, &entry, m_scanner, false)) {
		if (!keyFrame)
			continue;
		if (m_index.GetHeader() == 0 && (m_psiFlags & BE_TSIDX_PSI_ALL) == BE_TSIDX_PSI_ALL)
			m_index.WriteHeader(entry.pts, entry.pts, m_patOffset, m_psiSize,
					    m_endOffset != 0 ? m_endOffset :
							       pidInfo->timeStamp + packetSize);
		m_index.AddEntry(&entry);
		Flush();
	}
	m_frames.Append(data, size, pidInfo->timeStamp);
}
