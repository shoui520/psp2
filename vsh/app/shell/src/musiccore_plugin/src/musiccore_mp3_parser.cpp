/*
 * musiccore_mp3_parser.cpp: MusicCoreMp3Parser, MusicCoreMp3Reader, and
 * MP3 frame header utilities (3.650.011-CEX: 0x811EA894..0x811EBA6F, 0x811F78C2).
 */
#include "musiccore_mp3_parser.h"
#include "musiccore_track_meta.h"
#include "musiccore_heap.h"
#include <allocator/heap_allocator.h>
#include <std/string.h>
#include <std/new>
#include <stddef.h>

static const uint32_t kMusicCoreMp3Fourcc = 0x204D5033u; /* "MP3 " */

static const int kMp3Mpeg1L3BitRates[16] = {
	0, 32000, 40000, 48000, 56000, 64000, 80000, 96000,
	112000, 128000, 160000, 192000, 224000, 256000, 320000, 0
};
static const int kMp3Mpeg2L3BitRates[16] = {
	0, 8000, 16000, 24000, 32000, 40000, 48000, 56000,
	64000, 80000, 96000, 112000, 128000, 144000, 160000, 0
};
static const uint16_t kMp3Mpeg1SampleRates[4] = { 44100, 48000, 32000, 0 };
static const uint16_t kMp3Mpeg2SampleRates[4] = { 22050, 24000, 16000, 0 };
static const uint16_t kMp3Mpeg25SampleRates[4] = { 11025, 12000, 8000, 0 };

static uint32_t bswap32(uint32_t v)
{
	return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
	       ((v & 0x00FF0000u) >> 8) | ((v & 0xFF000000u) >> 24);
}

/* 0x811FEDC4 */
__attribute__((noinline)) MusicCoreMp3ReaderBase::MusicCoreMp3ReaderBase()
{
}

MusicCoreMp3ReaderBase::~MusicCoreMp3ReaderBase()
{
}

/* 0x811F78C2 */
MusicCoreParserBase *musicCoreCreateMp3Parser(void *factory, const char *path, int srcMode)
{
	(void)factory;
	return new (musicCoreGetAllocator()) MusicCoreMp3Parser(path, srcMode);
}

/* 0x811EA894 */
__attribute__((noinline)) MusicCoreMp3Parser::MusicCoreMp3Parser(const char *path, int srcMode)
	: MusicCoreParserBase(path, kMusicCoreMp3Fourcc),
	  m_srcMode(srcMode),
	  m_reader(NULL),
	  m_stream(NULL)
{
	if (srcMode == 5)
		m_stream = musicCoreCreateFileStreamEx(m_path, 0x10000, 16, 1, 0x1000, 2);
	else
		m_stream = musicCoreCreateFileStream(m_path, 0x1000, 16, 0);
	if (m_stream != NULL)
		m_reader = new (musicCoreGetAllocator()) MusicCoreMp3Reader(m_stream);
}

/* 0x811EA924 / 0x811EA962 */
MusicCoreMp3Parser::~MusicCoreMp3Parser()
{
	if (m_reader != NULL) {
		delete m_reader;
		m_reader = NULL;
	}
	if (m_stream != NULL) {
		delete m_stream;
		m_stream = NULL;
	}
}

/* 0x811EA9A6 */
int MusicCoreMp3Parser::ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam)
{
	(void)extraParam;
	outInfo->hasCodecType = 0;
	outInfo->hasBitsPerSample = 0;
	outInfo->hasSampleRate = 0;
	outInfo->hasDurationMs = 0;
	outInfo->hasBitRate = 0;
	outInfo->hasChannels = 0;

	if (m_reader == NULL || m_stream == NULL)
		return 33;
	if (m_reader->Open() != 0)
		return 17;

	MusicCoreMp3FramePacket pkt;
	int err = 0;
	if (m_reader->ReadFirstFrame(&pkt, &err) == 1) {
		if (pkt.channelMode <= 2u) {
			outInfo->hasChannels = 1;
			outInfo->channels = 2;
		} else if (pkt.channelMode <= 3u) {
			outInfo->hasChannels = 1;
			outInfo->channels = 1;
		} else {
			err = -1;
		}
		if (err == 0 && m_reader->ReleaseFrame(pkt, &err) == 1) {
			uint32_t durMs = 0;
			int hasDur = m_reader->GetDuration(&durMs, &err);
			outInfo->durationMs = (int)durMs;
			outInfo->hasDurationMs = (uint8_t)hasDur;
			if (hasDur == 1) {
				uint32_t sr = 0;
				int hasSr = m_reader->GetSampleRate(&sr, &err);
				outInfo->sampleRate = (int)sr;
				outInfo->hasSampleRate = (uint8_t)hasSr;
				if (hasSr == 1) {
					outInfo->bitsPerSample = 12;
					outInfo->hasCodecType = 1;
					outInfo->hasBitsPerSample = 1;
					outInfo->codecType = 7;
					err = 0;
				}
			}
		}
	}
	if (err == 0)
		return 0;
	outInfo->hasChannels = 0;
	outInfo->hasBitRate = 0;
	outInfo->hasDurationMs = 0;
	outInfo->hasSampleRate = 0;
	outInfo->hasBitsPerSample = 0;
	outInfo->hasCodecType = 0;
	switch ((uint32_t)err) {
	case 0xFFFFFFFFu: return -1;
	case 0x80280016u: return 81;
	case 0x8010A004u: return 19;
	case 0x8010A003u: return 20;
	default: return musicCoreMapMp3Error((uint32_t)err);
	}
}

/* 0x811EAB1C */
MusicCoreMp3Reader::MusicCoreMp3Reader(MusicCoreFileStream *stream)
	: m_stream(stream),
	  m_openResult(-1),
	  m_id3v1(stream),
	  m_id3v2(stream),
	  m_syncFinder(stream),
	  m_firstFrame(stream, &m_id3v2, &m_syncFinder),
	  m_nextFrame(&m_syncFinder),
	  m_cbrSeeker(&m_firstFrame, &m_syncFinder),
	  m_xingParser(stream, &m_firstFrame),
	  m_xingSeeker(&m_firstFrame, &m_xingParser, &m_syncFinder),
	  m_vbriParser(stream, &m_firstFrame),
	  m_vbriSeeker(&m_firstFrame, &m_vbriParser, &m_syncFinder),
	  m_seekerMux(&m_cbrSeeker, &m_xingSeeker, &m_vbriSeeker),
	  m_frameReader(stream),
	  m_audioDataSize(-1)
{
}

/* 0x811EABF2 / 0x811EAC98 */
MusicCoreMp3Reader::~MusicCoreMp3Reader()
{
	if (m_stream != NULL && m_stream->IsOpen() == 1 && m_stream->Close() >= 0)
		m_openResult = -1;
}

/* 0x811EACA8 */
int MusicCoreMp3Reader::Open()
{
	if (m_stream == NULL)
		return -1;
	if (m_openResult >= 0)
		return m_openResult;
	int ret = m_stream->Open();
	if (ret >= 0)
		m_openResult = ret;
	return ret;
}

/* 0x811EACD0 */
const char *MusicCoreMp3Reader::GetPath()
{
	if (m_stream != NULL)
		return m_stream->GetPath();
	return NULL;
}

/* 0x811EACE2 */
int MusicCoreMp3Reader::SetDirection(int dir, int reservedA, int reservedB)
{
	(void)reservedA;
	(void)reservedB;
	if (m_stream == NULL)
		return 0;
	switch (dir) {
	case 0: m_stream->SetReadAheadMode(0, 0); return 1;
	case 1: m_stream->SetReadAheadMode(1, 0); return 1;
	case 2: m_stream->SetReadAheadMode(2, 0); return 1;
	case 4: m_stream->SetReadAheadMode(3, 0); return 1;
	default: return 0;
	}
}

/* 0x811EAD36 */
int MusicCoreMp3Reader::InitAudioDataSize(int *outErr)
{
	int trim = 0;
	if (m_id3v2.m_footState == 255 && m_id3v2.ProbeTag(0, outErr) == 0)
		return 0;
	if (m_id3v2.m_footState == 1)
		trim = m_id3v2.GetHeader()->GetTagSize() + 10;
	if (m_id3v1.m_hasTag == 255 && m_id3v1.Parse(outErr) == 0)
		return 0;
	if (m_id3v1.m_hasTag == 1)
		trim += 128;
	int fileSize = m_stream->GetSize();
	if (fileSize < 0) {
		*outErr = fileSize;
		return 0;
	}
	m_audioDataSize = fileSize - trim;
	return 1;
}

/* 0x811EADCC */
int MusicCoreMp3Reader::GetDuration(uint32_t *outDurationMs, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stream->IsOpen() == 0) {
		*outErr = (int)0x8010A005u;
		return 0;
	}
	if (m_audioDataSize < 0 && InitAudioDataSize(outErr) == 0)
		return 0;
	if (m_firstFrame.Find(m_audioDataSize, outErr) == 0) {
		if (*outErr == (int)0x80280018u)
			*outErr = (int)0x80280017u;
		return 0;
	}
	if (m_xingParser.ParseHeader(m_audioDataSize, outErr) != 0 &&
	    (m_xingParser.m_header.data[7] & 2) != 0 &&
	    (m_xingParser.m_header.data[7] & 1) != 0) {
		uint32_t frames = bswap32(*reinterpret_cast<const uint32_t *>(&m_xingParser.m_header.data[8]));
		float samples = (float)frames * (float)(uint32_t)mp3GetSamplesPerFrame(m_firstFrame.m_firstHeader.word);
		uint32_t ms = (uint32_t)((samples / (float)(uint32_t)m_firstFrame.m_firstHeader.GetSampleRate()) * 1000.0f);
		*outDurationMs = ms;
		if (ms != 0) {
			*outErr = 0;
			return 1;
		}
	}
	if (m_vbriParser.ParseHeader(m_audioDataSize, outErr) != 0) {
		uint32_t frames = m_vbriParser.m_header.GetFrameCount();
		float samples = (float)frames * (float)(uint32_t)mp3GetSamplesPerFrame(m_firstFrame.m_firstHeader.word);
		uint32_t ms = (uint32_t)((samples / (float)(uint32_t)m_firstFrame.m_firstHeader.GetSampleRate()) * 1000.0f);
		*outDurationMs = ms;
		if (ms != 0) {
			*outErr = 0;
			return 1;
		}
	}
	int audioBytes = m_audioDataSize - m_firstFrame.m_firstOffset;
	*outDurationMs = (uint32_t)((((float)audioBytes * 8.0f) / (float)(uint32_t)m_firstFrame.m_firstHeader.GetBitRate()) * 1000.0f);
	*outErr = 0;
	return 1;
}

/* 0x811EAFB4 */
int MusicCoreMp3Reader::GetSampleRate(uint32_t *outSampleRate, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stream->IsOpen() == 0) {
		*outErr = (int)0x8010A005u;
		return 0;
	}
	if (m_audioDataSize < 0 && InitAudioDataSize(outErr) == 0)
		return 0;
	if (m_firstFrame.Find(m_audioDataSize, outErr) == 0) {
		if (*outErr == (int)0x80280018u)
			*outErr = (int)0x80280017u;
		return 0;
	}
	*outSampleRate = (uint32_t)m_firstFrame.m_firstHeader.GetSampleRate();
	*outErr = 0;
	return 1;
}

/* 0x811EB034 */
int MusicCoreMp3Reader::GetFrameSamples(uint16_t *outSamples, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stream->IsOpen() == 0) {
		*outErr = (int)0x8010A005u;
		return 0;
	}
	if (m_audioDataSize < 0 && InitAudioDataSize(outErr) == 0)
		return 0;
	if (m_firstFrame.Find(m_audioDataSize, outErr) == 0) {
		if (*outErr == (int)0x80280018u)
			*outErr = (int)0x80280017u;
		return 0;
	}
	*outSamples = (uint16_t)mp3GetSamplesPerFrame(m_firstFrame.m_firstHeader.word);
	*outErr = 0;
	return 1;
}

/* 0x811EB0B6 */
int MusicCoreMp3Reader::ReadFirstFrame(MusicCoreMp3FramePacket *outPkt, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stream->IsOpen() == 0) {
		*outErr = (int)0x8010A005u;
		return 0;
	}
	if (m_audioDataSize < 0 && InitAudioDataSize(outErr) == 0)
		return 0;
	if (m_firstFrame.Find(m_audioDataSize, outErr) == 0)
		return 0;

	int foundOff = -1;
	Mp3FrameHeader foundHdr;
	int depth = 0;
	uint16_t delay = 0;

	if (m_xingParser.ParseHeader(m_audioDataSize, outErr) != 0) {
		int startOff = m_firstFrame.m_firstOffset + (int)mp3GetFrameBytes(m_firstFrame.m_firstHeader.word);
		if (m_syncFinder.FindSync(startOff, startOff + 1441, &m_firstFrame.m_firstHeader,
					  3, m_audioDataSize, &foundOff, &foundHdr, &depth, outErr) == 0)
			return 0;
		delay = m_xingParser.GetEncoderDelay(m_audioDataSize);
		uint16_t spf = (uint16_t)mp3GetSamplesPerFrame(foundHdr.word);
		if (delay > spf)
			delay = spf;
		if (delay == 0)
			delay = spf >> 1;
	} else if (m_vbriParser.ParseHeader(m_audioDataSize, outErr) != 0) {
		int startOff = m_firstFrame.m_firstOffset + (int)mp3GetFrameBytes(m_firstFrame.m_firstHeader.word);
		if (m_syncFinder.FindSync(startOff, startOff + 1441, &m_firstFrame.m_firstHeader,
					  3, m_audioDataSize, &foundOff, &foundHdr, &depth, outErr) == 0)
			return 0;
		delay = (uint16_t)(mp3GetSamplesPerFrame(foundHdr.word) >> 1);
	} else {
		foundOff = m_firstFrame.m_firstOffset;
		foundHdr = m_firstFrame.m_firstHeader;
		delay = (uint16_t)(mp3GetSamplesPerFrame(foundHdr.word) >> 1);
	}

	uint32_t fbytes = mp3GetFrameBytes(foundHdr.word);
	uint16_t sr = (uint16_t)foundHdr.GetSampleRate();
	uint16_t spf = (uint16_t)mp3GetSamplesPerFrame(foundHdr.word);
	if (m_frameReader.Read(foundOff, fbytes, sr, spf, (uint8_t)(foundHdr.word & 3u),
			       (uint8_t)((foundHdr.word >> 6) & 3u), outPkt, outErr) == 0)
		return 0;
	m_curOffset = foundOff;
	m_curHeader = foundHdr;
	outPkt->encoderDelay = delay;
	outPkt->encoderPadding = 0;
	return 1;
}

/* 0x811EB38E */
int MusicCoreMp3Reader::ReadNextFrame(MusicCoreMp3FramePacket *outPkt, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stream->IsOpen() == 0) {
		*outErr = (int)0x8010A005u;
		return 0;
	}
	if (m_audioDataSize < 0 && InitAudioDataSize(outErr) == 0)
		return 0;

	int foundOff = -1;
	Mp3FrameHeader foundHdr;
	int depth = 0;
	if (m_nextFrame.FindNext(this, m_audioDataSize, &foundOff, &foundHdr, &depth, outErr) == 0)
		return 0;
	uint32_t fbytes = mp3GetFrameBytes(foundHdr.word);
	uint16_t sr = (uint16_t)foundHdr.GetSampleRate();
	uint16_t spf = (uint16_t)mp3GetSamplesPerFrame(foundHdr.word);
	if (m_frameReader.Read(foundOff, fbytes, sr, spf, (uint8_t)(foundHdr.word & 3u),
			       (uint8_t)((foundHdr.word >> 6) & 3u), outPkt, outErr) == 0)
		return 0;

	if (m_xingParser.ParseHeader(m_audioDataSize, outErr) == 0) {
		outPkt->encoderPadding = 0;
	} else if (depth == 0) {
		uint16_t pad = m_xingParser.GetEncoderPadding(m_audioDataSize);
		outPkt->encoderPadding = (pad > spf) ? spf : pad;
	} else if (depth == 1) {
		if (m_xingParser.ParseHeader(m_audioDataSize, outErr) != 0) {
			uint16_t pad = m_xingParser.GetEncoderPadding(m_audioDataSize);
			outPkt->encoderPadding = pad;
			if (pad > spf) {
				uint16_t rem = (uint16_t)(pad - spf);
				outPkt->encoderPadding = (rem > spf) ? spf : rem;
			}
		}
	} else {
		outPkt->encoderPadding = 0;
	}
	outPkt->encoderDelay = 0;
	m_curOffset = foundOff;
	m_curHeader = foundHdr;
	return 1;
}

/* 0x811EB548 */
int MusicCoreMp3Reader::SeekAndReadFrame(uint32_t targetMs, MusicCoreMp3FramePacket *outPkt,
					 int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stream->IsOpen() == 0) {
		*outErr = (int)0x8010A005u;
		return 0;
	}
	if (targetMs > 0x7FFFFFFFu) {
		*outErr = (int)0x8010AFF1u;
		return 0;
	}
	if (m_audioDataSize < 0 && InitAudioDataSize(outErr) == 0)
		return 0;

	int foundOff = -1;
	Mp3FrameHeader foundHdr;
	uint8_t atEnd = 0;
	if (m_seekerMux.Seek(targetMs, m_audioDataSize, &foundOff, &foundHdr, &atEnd, outErr) == 0)
		return 0;
	uint32_t fbytes = mp3GetFrameBytes(foundHdr.word);
	uint16_t sr = (uint16_t)foundHdr.GetSampleRate();
	uint16_t spf = (uint16_t)mp3GetSamplesPerFrame(foundHdr.word);
	if (m_frameReader.Read(foundOff, fbytes, sr, spf, (uint8_t)(foundHdr.word & 3u),
			       (uint8_t)((foundHdr.word >> 6) & 3u), outPkt, outErr) == 0)
		return 0;

	if (atEnd != 0 && m_xingParser.ParseHeader(m_audioDataSize, outErr) != 0) {
		uint16_t pad = m_xingParser.GetEncoderPadding(m_audioDataSize);
		outPkt->encoderPadding = (pad > spf) ? spf : pad;
	} else {
		outPkt->encoderPadding = 0;
	}
	outPkt->encoderDelay = 0;
	m_curOffset = foundOff;
	m_curHeader = foundHdr;
	return 1;
}

/* 0x811EB6CC */
int MusicCoreMp3Reader::ReleaseFrame(MusicCoreMp3FramePacket pkt, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	int err = -1;
	if (m_stream->Prefetch((int)(uintptr_t)pkt.pinToken, &err) != 0) {
		*outErr = 0;
		return 1;
	}
	*outErr = err;
	return 0;
}

/* =========================================================================
 * MP3 Frame Header & Bitstream Helpers (0x811EB74C..0x811EBA6F)
 * ========================================================================= */

/* 0x811EB74C */
int mp3ValidateFrameHeader(uint32_t hdr, int *outReason)
{
	if ((hdr & 0xFFE00000u) != 0xFFE00000u) {
		*outReason = 1;
		return 0;
	}
	if (((hdr >> 19) & 3u) == 1u || ((hdr >> 17) & 3u) != 1u) {
		*outReason = 2;
		return 0;
	}
	uint32_t brIdx = (hdr >> 12) & 0xFu;
	if (brIdx == 15u || brIdx == 0u || ((hdr >> 10) & 3u) == 3u || (hdr & 3u) == 2u) {
		*outReason = 1;
		return 0;
	}
	*outReason = 0;
	return 1;
}

/* 0x811EB7B6 */
__attribute__((noinline)) int mp3GetBitRate(uint32_t hdr)
{
	if (((hdr >> 17) & 3u) != 1u)
		return 0;
	int ver = 4 - (int)((hdr >> 19) & 3u);
	uint32_t idx = (hdr >> 12) & 0xFu;
	if (ver == 1)
		return kMp3Mpeg1L3BitRates[idx];
	if (ver == 2 || ver == 4)
		return kMp3Mpeg2L3BitRates[idx];
	return 0;
}

/* 0x811EB816 */
__attribute__((noinline)) int mp3GetSampleRate(uint32_t hdr)
{
	if (((hdr >> 17) & 3u) != 1u)
		return 0;
	int ver = 4 - (int)((hdr >> 19) & 3u);
	uint32_t idx = (hdr >> 10) & 3u;
	if (ver == 1)
		return kMp3Mpeg1SampleRates[idx];
	if (ver == 2)
		return kMp3Mpeg2SampleRates[idx];
	if (ver == 4)
		return kMp3Mpeg25SampleRates[idx];
	return 0;
}

/* 0x811EB876 */
int mp3GetSamplesPerFrame(uint32_t hdr)
{
	if (((hdr >> 17) & 3u) != 1u)
		return 0;
	int ver = 4 - (int)((hdr >> 19) & 3u);
	if (ver == 1)
		return 1152;
	if (ver == 2 || ver == 4)
		return 576;
	return 0;
}

/* 0x811EB8B8 */
uint32_t mp3GetFrameBytes(uint32_t hdr)
{
	uint32_t pad = ((hdr & 0x200u) != 0u) ? 1u : 0u;
	uint32_t br = (uint32_t)mp3GetBitRate(hdr);
	uint32_t spf = (uint32_t)mp3GetSamplesPerFrame(hdr);
	uint32_t sr = (uint32_t)mp3GetSampleRate(hdr);
	return pad + ((spf * br) / sr >> 3);
}

/* 0x811EB8F2 */
int mp3SameSampleRate(uint32_t hdrA, uint32_t hdrB)
{
	return (mp3GetSampleRate(hdrA) == mp3GetSampleRate(hdrB)) ? 1 : 0;
}

/* 0x811EB910 */
uint32_t Mp3VbriHeader::GetFrameCount() const
{
	return mp3ReadBe32(data + 14);
}

/* 0x811EB91A */
uint16_t Mp3VbriHeader::GetTocEntryCount() const
{
	return mp3ReadBe16(data + 18);
}

/* 0x811EB924 */
uint16_t Mp3VbriHeader::GetTocScale() const
{
	return mp3ReadBe16(data + 20);
}

/* 0x811EB92E */
uint16_t Mp3VbriHeader::GetTocEntryBytes() const
{
	return mp3ReadBe16(data + 22);
}

/* 0x811EB938 */
uint16_t Mp3VbriHeader::GetFramesPerTocEntry() const
{
	return mp3ReadBe16(data + 24);
}

/* 0x811EB942 */
Mp3FrameHeader::Mp3FrameHeader()
	: word(0), valid(0)
{
}

/* 0x811EB94A */
int Mp3FrameHeader::Parse(uint32_t rawWord)
{
	int reason = 0xFFFF;
	if (mp3ValidateFrameHeader(rawWord, &reason) == 0)
		return 0;
	word = rawWord;
	valid = 1;
	return 1;
}

/* 0x811EB98C */
__attribute__((noinline)) int Mp3FrameHeader::GetBitRate() const
{
	return mp3GetBitRate(word);
}

/* 0x811EB996 */
__attribute__((noinline)) int Mp3FrameHeader::GetSampleRate() const
{
	return mp3GetSampleRate(word);
}

/* 0x811EB9A0 */
int Mp3XingHeader::Parse(const void *buf)
{
	if (sce_paf_memcmp(buf, "Xing", 4u) != 0 && sce_paf_memcmp(buf, "Info", 4u) != 0)
		return 0;
	sce_paf_memcpy(data, buf, 16u);
	valid = 1;
	return 1;
}

/* 0x811EB9E2 */
int Mp3VbriHeader::Parse(const void *buf)
{
	if (sce_paf_memcmp(buf, "VBRI", 4u) != 0)
		return 0;
	sce_paf_memcpy(data, buf, 26u);
	valid = 1;
	return 1;
}

/* 0x811EBA14 */
uint8_t mp3BitMask(uint8_t bits)
{
	return (uint8_t)((1u << bits) - 1u);
}

/* 0x811EBA20 */
uint32_t mp3ReadBe32(const uint8_t *p)
{
	uint32_t val = 0;
	for (uint8_t i = 0; i < 4; ++i)
		val = p[i] | (val << 8);
	return val;
}

/* 0x811EBA3A */
uint32_t mp3ReadBe24(const uint8_t *p)
{
	uint32_t val = 0;
	for (uint8_t i = 0; i < 3; ++i)
		val = p[i] | (val << 8);
	return val;
}

/* 0x811EBA54 */
uint16_t mp3ReadBe16(const uint8_t *p)
{
	uint16_t val = 0;
	for (uint8_t i = 0; i < 2; ++i)
		val = (uint16_t)(p[i] | (val << 8));
	return val;
}
