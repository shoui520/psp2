/*
 * musiccore_mp3_sub.cpp: MP3 ID3v1/v2, sync-finder, Xing/VBRI/CBR seekers,
 * and frame reader sub-parsers (3.650.011-CEX: 0x811FDBC0..0x811FF92F).
 */
#include "musiccore_mp3_sub.h"
#include "musiccore_mp3_parser.h"
#include <std/string.h>
#include <stddef.h>

static uint32_t bswap32(uint32_t v)
{
	return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
	       ((v & 0x00FF0000u) >> 8) | ((v & 0xFF000000u) >> 24);
}

static __attribute__((noinline)) int isId3v2HeadMagic(const uint8_t *buf)
{
	if (buf == NULL)
		return 0;
	if (sce_paf_memcmp(buf, "ID3", 3u) != 0 && sce_paf_memcmp(buf, "ea3", 3u) != 0)
		return 0;
	int size = 0;
	for (uint8_t i = 0; i < 4; ++i)
		size = (buf[i + 6] & mp3BitMask(7)) | (size << 7);
	return size != 0;
}

static int isId3v2FootMagic(const uint8_t *buf)
{
	if (sce_paf_memcmp(buf, "3DI", 3u) != 0)
		return 0;
	int size = 0;
	for (uint8_t i = 0; i < 4; ++i)
		size = (buf[i + 6] & mp3BitMask(7)) | (size << 7);
	return size != 0;
}

/* 0x811FE0F8 */
__attribute__((noinline)) Mp3Id3v2Header::Mp3Id3v2Header()
{
	valid = 0;
}

/* 0x811FE018 */
int Mp3Id3v2Header::GetTagSize() const
{
	int size = 0;
	for (uint8_t i = 0; i < 4; ++i)
		size = (raw[i + 6] & mp3BitMask(7)) | (size << 7);
	return size;
}

/* 0x811FE0FE */
__attribute__((noinline)) int Mp3Id3v2Header::Parse(const uint8_t *buf)
{
	if (!isId3v2HeadMagic(buf) && !isId3v2FootMagic(buf))
		return 0;
	sce_paf_memcpy(raw, buf, 10u);
	valid = 1;
	return 1;
}

/* 0x811FDBC0 */
Mp3Id3v1Parser::Mp3Id3v1Parser(MusicCoreFileStream *stream)
	: m_stream(stream), m_hasTag(255)
{
}

/* 0x811FDBD8 / 0x811FDBE6 */
Mp3Id3v1Parser::~Mp3Id3v1Parser()
{
}

/* 0x811FDBFC */
int Mp3Id3v1Parser::Parse(int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_hasTag != 255) {
		*outErr = 0;
		return 0;
	}
	int size = m_stream->GetSize();
	if (size < 0) {
		*outErr = size;
		return 0;
	}
	if (size - 128 < 0) {
		*outErr = (int)0x80280016u;
		return 0;
	}
	int err = -1;
	void *buf = m_stream->ReadBlock(size - 128, 3, 0, &err, 0);
	*outErr = err;
	if (buf == NULL)
		return 0;
	m_hasTag = (sce_paf_memcmp(buf, "TAG", 3u) == 0) ? 1 : 0;
	*outErr = 0;
	return 1;
}

/* 0x811FDCC4 */
Mp3Id3v2Parser::Mp3Id3v2Parser(MusicCoreFileStream *stream)
	: m_tagKind(255),
	  m_headerFlags(0),
	  m_flags(0),
	  m_tagOffset(-1),
	  m_headState(255),
	  m_footState(255),
	  m_stream(stream)
{
}

/* 0x811FDCF8 / 0x811FDD14 */
Mp3Id3v2Parser::~Mp3Id3v2Parser()
{
}

/* 0x811FE00C */
__attribute__((noinline)) Mp3Id3v2Header *Mp3Id3v2Parser::GetHeader()
{
	return &m_header;
}

/* 0x811FE0FE */
__attribute__((noinline)) int Mp3Id3v2Header::ParseWithFooter(const uint8_t *buf)
{
	if (buf != NULL &&
	    (sce_paf_memcmp(buf, "ID3", 3u) == 0 || sce_paf_memcmp(buf, "ea3", 3u) == 0)) {
		uint32_t sz = 0;
		for (uint8_t i = 0; i < 4; ++i)
			sz = (buf[i + 6] & mp3BitMask(7u)) | (sz << 7);
		if (sz != 0) {
			sce_paf_memcpy(raw, buf, 10u);
			valid = 1;
			return 1;
		}
	}
	if (buf != NULL && sce_paf_memcmp(buf, "3DI", 3u) == 0) {
		uint32_t sz = 0;
		for (uint8_t i = 0; i < 4; ++i)
			sz = (buf[i + 6] & mp3BitMask(7u)) | (sz << 7);
		if (sz != 0) {
			sce_paf_memcpy(raw, buf, 10u);
			valid = 1;
			return 1;
		}
	}
	return 0;
}

/* 0x811FDED0 */
__attribute__((noinline)) int Mp3Id3v2Parser::HasTag() const
{
	return (m_tagKind == 1 || m_tagKind == 2) ? 1 : 0;
}

/* 0x811FDD34 */
int Mp3Id3v2Parser::ParseTag(uint8_t atStart, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	int err = -1;
	void *buf = NULL;
	if (atStart != 0) {
		if (m_headState == 1) {
			*outErr = 0;
			return 1;
		}
		if (m_headState == 0) {
			*outErr = (int)0x80280018u;
			return 0;
		}
		buf = m_stream->ReadBlock(0, 10, 0, &err, 0);
	} else {
		if (m_footState == 1) {
			*outErr = 0;
			return 1;
		}
		if (m_footState == 0) {
			*outErr = (int)0x80280018u;
			return 0;
		}
		int fileSize = m_stream->GetSize();
		err = fileSize;
		if (fileSize >= 0)
			buf = m_stream->ReadBlock(fileSize - 10, 10, 0, &err, 0);
	}
	*outErr = err;
	if (buf == NULL) {
		if (err == (int)0x8010A007u) {
			if (atStart != 0)
				m_headState = 0;
			else
				m_footState = 0;
			*outErr = (int)0x80280016u;
		}
		return 0;
	}
	int parsed = (atStart != 0)
		? m_header.Parse(static_cast<const uint8_t *>(buf))
		: m_header.ParseWithFooter(static_cast<const uint8_t *>(buf));
	if (parsed != 0) {
		if (atStart != 0) {
			m_headState = 1;
			m_tagKind = 1;
			m_tagOffset = 0;
		} else {
			int fileSize = m_stream->GetSize();
			if (fileSize < 0) {
				*outErr = fileSize;
				return 0;
			}
			m_footState = 1;
			m_tagKind = 2;
			m_tagOffset = fileSize - m_header.GetTagSize() - 20;
		}
		*outErr = 0;
		return 1;
	}
	if (atStart != 0) {
		void *fallbackBuf = m_stream->ReadBlock(128, 10, 0, &err, 0);
		*outErr = err;
		if (fallbackBuf != NULL) {
			if (m_header.Parse(static_cast<const uint8_t *>(fallbackBuf)) != 0) {
				m_tagOffset = 128;
				m_headState = 1;
				m_tagKind = 1;
				*outErr = 0;
				return 1;
			}
		} else if (err != (int)0x8010A007u) {
			return 0;
		}
		m_headState = 0;
	} else {
		m_footState = 0;
	}
	*outErr = (int)0x80280016u;
	return 0;
}

/* 0x811FDEE0 */
int Mp3Id3v2Parser::ProbeTag(uint8_t atStart, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (atStart != 0) {
		if (m_headState != 255) {
			*outErr = 0;
			return 1;
		}
	} else {
		if (m_footState != 255) {
			*outErr = 0;
			return 1;
		}
	}
	int err = -1;
	if (atStart != 0) {
		void *buf = m_stream->ReadBlock(0, 10, 0, &err, 0);
		*outErr = err;
		if (buf == NULL) {
			if (err == (int)0x8010A007u) {
				m_headState = 0;
				*outErr = 0;
				return 1;
			}
			return 0;
		}
		m_headState = isId3v2HeadMagic(static_cast<const uint8_t *>(buf)) ? 1 : 0;
		*outErr = 0;
		return 1;
	}
	int fileSize = m_stream->GetSize();
	if (fileSize < 0) {
		*outErr = fileSize;
		return 0;
	}
	if (fileSize - 10 < 0) {
		*outErr = (int)0x80280016u;
		return 0;
	}
	void *buf = m_stream->ReadBlock(fileSize - 10, 10, 0, &err, 0);
	*outErr = err;
	if (buf == NULL)
		return 0;
	m_footState = isId3v2FootMagic(static_cast<const uint8_t *>(buf)) ? 1 : 0;
	*outErr = 0;
	return 1;
}

/* 0x811FE1B4 */
Mp3CurFrameState::Mp3CurFrameState()
	: m_curOffset(-1)
{
}

/* 0x811FE1D8 */
Mp3CurFrameState::~Mp3CurFrameState()
{
}

/* 0x811FEECC */
int Mp3FrameSyncFinder::FindSync(int startOff, int endOff, const Mp3FrameHeader *refHdr,
				 int verifyDepth, int limitSize, int *outOffset,
				 Mp3FrameHeader *outHdr, int *outDepthReached, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	int reason = 0xFFFF;
	if ((startOff | endOff) < 0) {
		*outErr = (int)0x8010AFF1u;
		return 0;
	}
	uint32_t validBytes = 0;
	int pinToken = 0;
	int err = -1;
	int blockCount = 0;
	int blockSize = 0;
	m_stream->GetCacheParam(&blockCount, &blockSize);

	int off = startOff;
	if (off > endOff) {
		*outErr = (int)0x80280018u;
		return 0;
	}

	const uint8_t *ptr = NULL;
	const uint8_t *base = NULL;
	uint32_t pos = 0;
	int found = 0;
	uint32_t foundWord = 0;

	do {
		if (off >= limitSize) {
			*outDepthReached = 0;
			*outErr = (int)0x8010A007u;
			if (base != NULL)
				m_stream->Prefetch(pinToken, &err);
			return 0;
		}
		if (pos + 4u < validBytes) {
			++ptr;
		} else {
			if (base != NULL) {
				m_stream->Prefetch(pinToken, &err);
				validBytes = 0;
			}
			int reqSize = blockSize;
			if (off + blockSize > limitSize)
				reqSize = limitSize - off;
			void *raw = m_stream->ReadRange(off, reqSize, 1, &pinToken, &err,
							(int)(uintptr_t)&validBytes);
			base = static_cast<const uint8_t *>(raw);
			*outErr = err;
			if (base == NULL)
				return 0;
			if (err == 0)
				validBytes = (uint32_t)reqSize;
			pos = 0;
			ptr = base;
		}
		if (ptr == NULL) {
			if (base != NULL)
				m_stream->Prefetch(pinToken, &err);
			return 0;
		}
		++pos;
		uint32_t word = mp3ReadBe32(ptr);
		if (mp3ValidateFrameHeader(word, &reason) != 0 &&
		    (refHdr == NULL || mp3SameSampleRate(word, refHdr->word) != 0)) {
			uint32_t fbytes = mp3GetFrameBytes(word);
			int nextOff = 0;
			if (verifyDepth == 0) {
				found = 1;
				foundWord = word;
				break;
			}
			if (FindSync(off + (int)fbytes, off + (int)fbytes, refHdr,
				     verifyDepth - 1, limitSize, &nextOff, NULL,
				     outDepthReached, outErr) != 0) {
				(*outDepthReached)++;
				found = 1;
				foundWord = word;
				break;
			}
			if (*outErr == (int)0x8010A007u) {
				found = 1;
				foundWord = word;
				break;
			}
			if (*outErr != (int)0x80280018u) {
				if (base != NULL)
					m_stream->Prefetch(pinToken, &err);
				return 0;
			}
		}
		++off;
	} while (off <= endOff);

	if (base != NULL) {
		m_stream->Prefetch(pinToken, &err);
		validBytes = 0;
	}
	if (found == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	if (outHdr != NULL && outHdr->Parse(foundWord) == 0) {
		*outErr = -1;
		return 0;
	}
	*outOffset = off;
	*outErr = 0;
	return 1;
}

/* 0x811FE1F8 */
Mp3FirstFrameFinder::Mp3FirstFrameFinder(MusicCoreFileStream *stream,
					 Mp3Id3v2Parser *id3v2,
					 Mp3FrameSyncFinder *sync)
	: m_state(255),
	  m_firstOffset(-1),
	  m_stream(stream),
	  m_id3v2(id3v2),
	  m_sync(sync)
{
}

/* 0x811FE234 / 0x811FE252 */
Mp3FirstFrameFinder::~Mp3FirstFrameFinder()
{
}

/* 0x811FE276 */
int Mp3FirstFrameFinder::Find(int limitSize, int *outErr)
{
	if (m_stream == NULL || m_id3v2 == NULL || m_sync == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_state == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	if (m_state == 1) {
		*outErr = 0;
		return 1;
	}
	if (m_id3v2->HasTag() == 0 && m_id3v2->ParseTag(1, outErr) == 0) {
		uint32_t ue = (uint32_t)*outErr;
		if (ue != 0x80280016u && ue != 0x80280018u)
			return 0;
	}
	int foundOff = -1;
	int scanStart = 0;
	if (m_id3v2->m_tagKind == 1)
		scanStart = m_id3v2->m_header.GetTagSize() + 10;

	uint32_t validBytes = 0;
	int blockCount = 0;
	int blockSize = 0;
	m_stream->GetCacheParam(&blockCount, &blockSize);

	Mp3Id3v2Header extraHdr;
	int cacheBase = -1;
	const uint8_t *cachePtr = NULL;
	int err = -1;
	for (int i = 0; i < 128; ++i) {
		int curOff = scanStart + i;
		if (curOff < 0) {
			*outErr = (int)0x80280017u;
			return 0;
		}
		const uint8_t *p;
		if (cacheBase >= 0 && (uint32_t)(curOff + 10) <= (uint32_t)(cacheBase + (int)validBytes)) {
			p = cachePtr + (curOff - cacheBase);
		} else {
			void *raw = m_stream->ReadBlock(curOff, blockSize, 0, &err,
							(int)(uintptr_t)&validBytes);
			cachePtr = static_cast<const uint8_t *>(raw);
			*outErr = err;
			if (cachePtr == NULL) {
				if (err == (int)0x8010A007u)
					*outErr = (int)0x80280018u;
				return 0;
			}
			cacheBase = curOff;
			p = cachePtr;
			if (err == 0)
				validBytes = (uint32_t)blockSize;
		}
		if (extraHdr.Parse(p) == 1) {
			scanStart += extraHdr.GetTagSize();
			i = 0;
		}
	}

	int depth = 0;
	if (m_sync->FindSync(scanStart, scanStart + 14410, NULL, 0, limitSize,
			     &foundOff, &m_firstHeader, &depth, outErr) == 0) {
		m_state = 0;
		if (*outErr == (int)0x8010A007u)
			*outErr = (int)0x80280018u;
		return 0;
	}
	m_state = 1;
	m_firstOffset = foundOff;
	*outErr = 0;
	return 1;
}

/* 0x811FE4B4 */
Mp3SeekerMux::Mp3SeekerMux(Mp3CbrSeeker *cbr, Mp3XingSeeker *xing, Mp3VbriSeeker *vbri)
	: m_cbr(cbr), m_xing(xing), m_vbri(vbri)
{
}

/* 0x811FE4BC */
int Mp3SeekerMux::Seek(uint32_t targetMs, int limitSize, int *outOffset,
		       Mp3FrameHeader *outHdr, uint8_t *outAtEnd, int *outErr)
{
	if (m_cbr == NULL || m_xing == NULL || m_vbri == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_xing->Seek(targetMs, limitSize, outOffset, outHdr, outErr) != 0) {
		*outAtEnd = (limitSize <= *outOffset + (int)mp3GetFrameBytes(outHdr->word)) ? 1 : 0;
		*outErr = 0;
		return 1;
	}
	if (*outErr != (int)0x8010A007u) {
		if (m_vbri->Seek(targetMs, limitSize, outOffset, outHdr, outErr) != 0) {
			*outAtEnd = (limitSize <= *outOffset + (int)mp3GetFrameBytes(outHdr->word)) ? 1 : 0;
			*outErr = 0;
			return 1;
		}
		if (*outErr != (int)0x8010A007u &&
		    m_cbr->Seek(targetMs, limitSize, outOffset, outHdr, outErr) != 0) {
			*outAtEnd = (limitSize <= *outOffset + (int)mp3GetFrameBytes(outHdr->word)) ? 1 : 0;
			*outErr = 0;
			return 1;
		}
	}
	return 0;
}

/* 0x811FE5B4 */
Mp3CbrSeeker::Mp3CbrSeeker(Mp3FirstFrameFinder *first, Mp3FrameSyncFinder *sync)
	: m_first(first), m_sync(sync)
{
}

/* 0x811FE5C8 / 0x811FE5D6 */
Mp3CbrSeeker::~Mp3CbrSeeker()
{
}

/* 0x811FE5EC */
int Mp3CbrSeeker::Seek(uint32_t targetMs, int limitSize, int *outOffset,
		       Mp3FrameHeader *outHdr, int *outErr)
{
	if (m_first == NULL || m_sync == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_first->m_state == 255 && m_first->Find(limitSize, outErr) == 0)
		return 0;
	if (m_first->m_state != 1) {
		*outErr = (int)0x80280017u;
		return 0;
	}
	int bitRate = m_first->m_firstHeader.GetBitRate();
	int startOff = m_first->m_firstOffset +
		       (int)((((float)targetMs * (float)bitRate) * 0.125f) / 1000.0f);
	int depth = 0;
	if (m_sync->FindSync(startOff, startOff + 2881, &m_first->m_firstHeader,
			     3, limitSize, outOffset, outHdr, &depth, outErr) != 0) {
		*outErr = 0;
		return 1;
	}
	*outOffset = -1;
	return 0;
}

/* 0x811FE724 */
Mp3VbriSeeker::Mp3VbriSeeker(Mp3FirstFrameFinder *first, Mp3VbriParser *vbri,
			     Mp3FrameSyncFinder *sync)
	: m_first(first), m_vbri(vbri), m_sync(sync)
{
}

/* 0x811FE73C / 0x811FE74A */
Mp3VbriSeeker::~Mp3VbriSeeker()
{
}

/* 0x811FE760 */
int Mp3VbriSeeker::Seek(uint32_t targetMs, int limitSize, int *outOffset,
			Mp3FrameHeader *outHdr, int *outErr)
{
	if (m_first == NULL || m_vbri == NULL || m_sync == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_vbri->ParseToc(limitSize, outErr) == 0) {
		if (*outErr == (int)0x8010A007u)
			*outErr = (int)0x80280018u;
		return 0;
	}
	if (m_vbri->m_header.GetFramesPerTocEntry() == 0) {
		*outErr = (int)0x80280017u;
		return 0;
	}
	uint32_t totalFrames = m_vbri->m_header.GetFrameCount();
	float totalSamples = (float)(totalFrames * (uint32_t)mp3GetSamplesPerFrame(m_first->m_firstHeader.word));
	float totalMs = (totalSamples / (float)(uint32_t)m_first->m_firstHeader.GetSampleRate()) * 1000.0f;
	if (totalMs == 0.0f) {
		*outErr = (int)0x80280017u;
		return 0;
	}
	if (targetMs > (uint32_t)totalMs) {
		*outErr = (int)0x8010A007u;
		return 0;
	}
	int tocCount = (int)m_vbri->m_header.GetTocEntryCount() + 1;
	float stepMs = totalMs / (float)tocCount;
	float accMs = 0.0f;
	float tgtF = (float)targetMs;
	int byteOff = 0;
	int idx = 0;
	while (idx < tocCount) {
		accMs += stepMs;
		byteOff += m_vbri->m_toc[idx];
		if (accMs >= tgtF)
			break;
		++idx;
	}
	uint32_t fpe = m_vbri->m_header.GetFramesPerTocEntry();
	float frac = ((accMs - tgtF) / stepMs) + (1.0f / ((float)fpe * 2.0f));
	int entryBytes = (idx <= 0) ? m_vbri->m_toc[idx] : m_vbri->m_toc[idx - 1];
	int seekOff = byteOff - (int)(((float)entryBytes * (frac * (float)fpe)) / (float)fpe);
	int depth = 0;
	if (m_sync->FindSync(seekOff, seekOff + 1441, &m_first->m_firstHeader,
			     3, limitSize, outOffset, outHdr, &depth, outErr) != 0) {
		*outErr = 0;
		return 1;
	}
	*outOffset = -1;
	return 0;
}

/* 0x811FE9EC */
Mp3XingSeeker::Mp3XingSeeker(Mp3FirstFrameFinder *first, Mp3XingParser *xing,
			     Mp3FrameSyncFinder *sync)
	: m_first(first), m_xing(xing), m_sync(sync)
{
}

/* 0x811FEA04 / 0x811FEA12 */
Mp3XingSeeker::~Mp3XingSeeker()
{
}

/* 0x811FEA28 */
int Mp3XingSeeker::Seek(uint32_t targetMs, int limitSize, int *outOffset,
			Mp3FrameHeader *outHdr, int *outErr)
{
	if (m_first == NULL || m_xing == NULL || m_sync == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_xing->ParseToc(limitSize, outErr) == 0) {
		if (*outErr == (int)0x8010A007u)
			*outErr = (int)0x80280018u;
		return 0;
	}
	uint8_t flags = m_xing->m_header.data[7];
	if ((flags & 2) == 0 || (flags & 1) == 0 || (flags & 4) == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	uint32_t frameCount = bswap32(*reinterpret_cast<const uint32_t *>(&m_xing->m_header.data[8]));
	float totalSamples = (float)frameCount * (float)(uint32_t)mp3GetSamplesPerFrame(m_first->m_firstHeader.word);
	float totalMs = (totalSamples / (float)(uint32_t)m_first->m_firstHeader.GetSampleRate()) * 1000.0f;
	if (totalMs == 0.0f) {
		*outErr = (int)0x80280016u;
		return 0;
	}
	if (targetMs > (uint32_t)totalMs) {
		*outErr = (int)0x8010A007u;
		return 0;
	}
	float tgtF = (float)targetMs;
	uint8_t pct = (uint8_t)(uint32_t)((tgtF / totalMs) * 100.0f);
	float remMs = tgtF - ((totalMs * (float)pct) / 100.0f);
	float interp = 0.0f;
	if (pct < 99) {
		int diff = (int)m_xing->m_toc[pct + 1] - (int)m_xing->m_toc[pct];
		interp = remMs * ((float)diff / (totalMs / 100.0f));
	}
	int byteCount = (int)bswap32(*reinterpret_cast<const uint32_t *>(&m_xing->m_header.data[12]));
	if (byteCount < 0) {
		*outErr = byteCount;
		return 0;
	}
	float posFrac = (float)m_xing->m_toc[pct] + interp;
	int seekOff = m_first->m_firstOffset + (int)((posFrac * (float)byteCount) * (1.0f / 256.0f));
	int depth = 0;
	if (m_sync->FindSync(seekOff, seekOff + 1441, &m_first->m_firstHeader,
			     3, limitSize, outOffset, outHdr, &depth, outErr) != 0) {
		*outErr = 0;
		return 1;
	}
	*outOffset = -1;
	return 0;
}

/* 0x811FECD0 */
Mp3FrameDataReader::Mp3FrameDataReader(MusicCoreFileStream *stream)
	: m_stream(stream)
{
}

/* 0x811FECE4 / 0x811FECF2 */
Mp3FrameDataReader::~Mp3FrameDataReader()
{
}

/* 0x811FED08 */
int Mp3FrameDataReader::Read(int offset, uint32_t frameBytes, uint16_t sampleRate,
			     uint16_t samplesPerFrame, uint8_t mpegVer, uint8_t chMode,
			     MusicCoreMp3FramePacket *outPkt, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (offset < 0) {
		*outErr = (int)0x80280017u;
		return 0;
	}
	int err = -1;
	void *raw = m_stream->ReadRange(offset, (int)frameBytes, 1,
					reinterpret_cast<int *>(&outPkt->pinToken), &err, 0);
	*outErr = err;
	if (raw == NULL)
		return 0;
	outPkt->data = raw;
	outPkt->size = frameBytes;
	outPkt->sampleRate = sampleRate;
	outPkt->samplesPerFrame = samplesPerFrame;
	outPkt->mpegVersion = mpegVer;
	outPkt->channelMode = chMode;
	*outErr = 0;
	return 1;
}

/* 0x811FEDD4 */
Mp3NextFrameFinder::Mp3NextFrameFinder(Mp3FrameSyncFinder *sync)
	: m_sync(sync)
{
}

/* 0x811FEDE8 / 0x811FEDF6 */
Mp3NextFrameFinder::~Mp3NextFrameFinder()
{
}

/* 0x811FEE0C */
int Mp3NextFrameFinder::FindNext(const Mp3CurFrameState *cur, int limitSize,
				 int *outOffset, Mp3FrameHeader *outHdr,
				 int *outDepthReached, int *outErr)
{
	if (m_sync == NULL) {
		*outErr = -1;
		return 0;
	}
	if (cur->m_curOffset < 0) {
		*outErr = (int)0x80280019u;
		return 0;
	}
	int nextStart = cur->m_curOffset + (int)mp3GetFrameBytes(cur->m_curHeader.word);
	int foundOff = -1;
	if (m_sync->FindSync(nextStart, nextStart + 2881, &cur->m_curHeader,
			     2, limitSize, &foundOff, outHdr, outDepthReached, outErr) != 0) {
		*outOffset = foundOff;
		*outErr = 0;
		return 1;
	}
	return 0;
}

/* 0x811FF140 */
Mp3VbriParser::Mp3VbriParser(MusicCoreFileStream *stream, Mp3FirstFrameFinder *first)
	: m_hdrState(255),
	  m_headerOffset(-1),
	  m_tocState(255),
	  m_toc(NULL),
	  m_stream(stream),
	  m_first(first)
{
}

/* 0x811FF164 / 0x811FF184 */
Mp3VbriParser::~Mp3VbriParser()
{
	if (m_toc != NULL)
		delete[] m_toc;
	m_toc = NULL;
}

/* 0x811FF1A8 */
int Mp3VbriParser::ParseHeader(int limitSize, int *outErr)
{
	if (m_stream == NULL || m_first == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_hdrState == 1) {
		*outErr = 0;
		return 1;
	}
	if (m_hdrState == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	if (m_first->Find(limitSize, outErr) == 0)
		return 0;

	int off = m_first->m_firstOffset + 4;
	uint32_t validBytes = 0;
	int blockCount = 0;
	int blockSize = 0;
	m_stream->GetCacheParam(&blockCount, &blockSize);

	int cacheBase = -1;
	const uint8_t *ptr = NULL;
	for (int i = 0; i < 1441; ++i, ++off) {
		int err = -1;
		if (off < 0) {
			*outErr = (int)0x80280017u;
			return 0;
		}
		if (cacheBase >= 0 && (uint32_t)(off + 26) <= (uint32_t)(cacheBase + (int)validBytes)) {
			++ptr;
		} else {
			void *raw = m_stream->ReadBlock(off, blockSize, 0, &err,
							(int)(uintptr_t)&validBytes);
			*outErr = err;
			if (raw == NULL)
				break;
			cacheBase = off;
			ptr = static_cast<const uint8_t *>(raw);
			if (err == 0)
				validBytes = (uint32_t)blockSize;
		}
		if (m_header.Parse(ptr) != 0) {
			m_headerOffset = off;
			m_hdrState = 1;
			*outErr = 0;
			return 1;
		}
	}
	m_hdrState = 0;
	if (*outErr == (int)0x8010A007u)
		*outErr = (int)0x80280018u;
	return 0;
}

/* 0x811FF2F8 */
int Mp3VbriParser::ParseToc(int limitSize, int *outErr)
{
	if (m_stream == NULL || m_first == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_tocState == 1) {
		*outErr = 0;
		return 1;
	}
	if (m_tocState == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	if (ParseHeader(limitSize, outErr) == 0)
		return 0;
	uint16_t entryBytes = m_header.GetTocEntryBytes();
	if (entryBytes > 4) {
		*outErr = (int)0x80280017u;
		return 0;
	}
	uint16_t count = m_header.GetTocEntryCount();
	m_toc = static_cast<int *>(musicCoreCacheIoAllocU32((size_t)(count + 1)));
	if (m_toc == NULL) {
		*outErr = (int)0x8028001Au;
		return 0;
	}
	int off = m_headerOffset + 26;
	int blockCount = 0;
	int blockSize = 0;
	m_stream->GetCacheParam(&blockCount, &blockSize);

	int cacheBase = -1;
	uint32_t validBytes = 0;
	const uint8_t *ptr = NULL;
	for (uint32_t idx = 0; idx <= (uint32_t)m_header.GetTocEntryCount(); ++idx) {
		int err = -1;
		if (off < 0) {
			*outErr = (int)0x80280017u;
			return 0;
		}
		uint16_t eb = m_header.GetTocEntryBytes();
		if (cacheBase >= 0 && (uint32_t)(off + eb) <= (uint32_t)(cacheBase + (int)validBytes)) {
			ptr += eb;
		} else {
			void *raw = m_stream->ReadBlock(off, blockSize, 0, &err, 0);
			*outErr = err;
			if (raw == NULL) {
				delete[] m_toc;
				m_toc = NULL;
				return 0;
			}
			cacheBase = off;
			ptr = static_cast<const uint8_t *>(raw);
			if (err == 0)
				validBytes = (uint32_t)blockSize;
		}
		uint32_t val;
		if (eb == 1)
			val = *ptr;
		else if (eb == 2)
			val = mp3ReadBe16(ptr);
		else if (eb == 3)
			val = mp3ReadBe24(ptr);
		else if (eb == 4)
			val = mp3ReadBe32(ptr);
		else {
			delete[] m_toc;
			m_toc = NULL;
			*outErr = -1;
			return 0;
		}
		int scaled = (int)(val * m_header.GetTocScale());
		m_toc[idx] = scaled;
		if (scaled < 0) {
			delete[] m_toc;
			m_toc = NULL;
			*outErr = (int)0x80280017u;
			return 0;
		}
		off += m_header.GetTocEntryBytes();
	}
	m_tocState = 1;
	*outErr = 0;
	return 1;
}

/* 0x811FF550 */
Mp3XingParser::Mp3XingParser(MusicCoreFileStream *stream, Mp3FirstFrameFinder *first)
	: m_hdrState(255),
	  m_headerOffset(-1),
	  m_tocState(255),
	  m_toc(NULL),
	  m_stream(stream),
	  m_first(first),
	  m_encoderDelay(-1),
	  m_encoderPadding(-1)
{
}

/* 0x811FF578 / 0x811FF598 */
Mp3XingParser::~Mp3XingParser()
{
	if (m_toc != NULL)
		delete[] m_toc;
	m_toc = NULL;
}

/* 0x811FF5BC */
int Mp3XingParser::ParseHeader(int limitSize, int *outErr)
{
	if (m_stream == NULL || m_first == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_hdrState == 1) {
		*outErr = 0;
		return 1;
	}
	if (m_hdrState == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	if (m_first->Find(limitSize, outErr) == 0)
		return 0;

	int off = m_first->m_firstOffset + 4;
	uint32_t validBytes = 0;
	int blockCount = 0;
	int blockSize = 0;
	m_stream->GetCacheParam(&blockCount, &blockSize);

	int cacheBase = -1;
	const uint8_t *ptr = NULL;
	for (uint8_t i = 0; i < 255; ++i, ++off) {
		if (off < 0) {
			*outErr = (int)0x80280017u;
			return 0;
		}
		int err = -1;
		if (cacheBase >= 0 && (uint32_t)(off + 16) <= (uint32_t)(cacheBase + (int)validBytes)) {
			++ptr;
		} else {
			void *raw = m_stream->ReadBlock(off, blockSize, 0, &err,
							(int)(uintptr_t)&validBytes);
			*outErr = err;
			if (raw == NULL)
				break;
			cacheBase = off;
			ptr = static_cast<const uint8_t *>(raw);
			if (err == 0)
				validBytes = (uint32_t)blockSize;
		}
		if (m_header.Parse(ptr) != 0) {
			m_headerOffset = off;
			m_hdrState = 1;
			*outErr = 0;
			return 1;
		}
	}
	m_hdrState = 0;
	if (*outErr == (int)0x8010A007u)
		*outErr = (int)0x80280018u;
	return 0;
}

/* 0x811FF706 */
int Mp3XingParser::ParseToc(int limitSize, int *outErr)
{
	if (m_stream == NULL || m_first == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_tocState == 1) {
		*outErr = 0;
		return 1;
	}
	if (m_tocState == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	if (ParseHeader(limitSize, outErr) == 0)
		return 0;
	if ((m_header.data[7] & 4) == 0) {
		*outErr = (int)0x80280018u;
		return 0;
	}
	if (m_headerOffset + 16 < 0) {
		*outErr = (int)0x80280017u;
		return 0;
	}
	int err = -1;
	void *raw = m_stream->ReadBlock(m_headerOffset + 16, 100, 0, &err, 0);
	*outErr = err;
	if (raw == NULL)
		return 0;
	m_toc = static_cast<uint8_t *>(musicCoreCacheIoAllocBytes(100));
	if (m_toc == NULL) {
		*outErr = (int)0x8028001Au;
		return 0;
	}
	sce_paf_memcpy(m_toc, raw, 100u);
	m_tocState = 1;
	*outErr = 0;
	return 1;
}

/* 0x811FF7DE */
int Mp3XingParser::ParseLameDelay(int limitSize, int *outErr)
{
	if (m_stream == NULL || m_first == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_encoderDelay >= 0 || m_encoderPadding >= 0) {
		*outErr = 0;
		return 1;
	}
	if (ParseHeader(limitSize, outErr) == 0)
		return 0;
	if (m_headerOffset + 141 < 0) {
		*outErr = (int)0x80280017u;
		return 0;
	}
	int err = -1;
	void *raw = m_stream->ReadBlock(m_headerOffset + 141, 3, 0, &err, 0);
	*outErr = err;
	if (raw == NULL) {
		m_encoderDelay = 0;
		m_encoderPadding = 0;
		*outErr = (int)0x80280018u;
		return 0;
	}
	const uint8_t *b = static_cast<const uint8_t *>(raw);
	m_encoderDelay = (b[1] >> 4) | (b[0] << 4);
	m_encoderPadding = b[2] | ((b[1] & 0xF) << 8);
	*outErr = 0;
	return 1;
}

/* 0x811FF8A0 */
uint16_t Mp3XingParser::GetEncoderDelay(int limitSize)
{
	if (m_encoderDelay >= 0)
		return (uint16_t)m_encoderDelay;
	int err = -1;
	if (ParseLameDelay(limitSize, &err) != 0)
		return (uint16_t)m_encoderDelay;
	return 0;
}

/* 0x811FF8E8 */
uint16_t Mp3XingParser::GetEncoderPadding(int limitSize)
{
	if (m_encoderPadding >= 0)
		return (uint16_t)m_encoderPadding;
	int err = -1;
	if (ParseLameDelay(limitSize, &err) != 0)
		return (uint16_t)m_encoderPadding;
	return 0;
}
