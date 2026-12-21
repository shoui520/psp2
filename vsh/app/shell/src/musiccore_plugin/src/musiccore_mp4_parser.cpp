/*
 * musiccore_mp4_parser.cpp: MusicCoreMp4Parser and MusicCoreMp4Reader
 * (3.650.011-CEX: 0x811EBA70..0x811EDBD3, 0x811F8ED0).
 */
#include "musiccore_mp4_parser.h"
#include "musiccore_track_meta.h"
#include "musiccore_heap.h"
#include <std/new>
#include <std/string.h>
#include <allocator/heap_allocator.h>

/* 0x811F8ED0 */
MusicCoreParserBase *musicCoreCreateMp4Parser(void *factory, const char *path, int srcMode)
{
	(void)factory;
	return new (musicCoreGetAllocator()) MusicCoreMp4Parser(path, srcMode);
}

/* =========================================================================
 * MusicCoreMp4Parser (0x811EBA70..0x811EBCCB, vtable 0x8153349C)
 * ========================================================================= */

/* 0x811EBA70 */
MusicCoreMp4Parser::MusicCoreMp4Parser(const char *path, int srcMode)
	: MusicCoreParserBase(path, 0x204D5034u),
	  m_srcMode(srcMode),
	  m_reader(NULL),
	  m_stream(NULL)
{
	if (srcMode == 16) {
		m_stream = musicCoreCreateFileStreamEx(m_path, 0x4000, 32, 1, 0x4000, 4);
		if (m_stream != NULL) {
			m_reader = new (musicCoreGetAllocator()) MusicCoreMp4Reader(m_stream);
			if (m_reader == NULL) {
				if (m_stream != NULL)
					delete m_stream;
				m_stream = NULL;
			}
		}
	}
}

/* 0x811EBB0E / 0x811EBB4C */
MusicCoreMp4Parser::~MusicCoreMp4Parser()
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

/* 0x811EBB90 */
int MusicCoreMp4Parser::ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam)
{
	(void)extraParam;
	outInfo->hasCodecType = 0;
	outInfo->hasSampleRate = 0;
	outInfo->hasBitsPerSample = 0;
	outInfo->hasDurationMs = 0;
	outInfo->hasChannels = 0;
	outInfo->hasBitRate = 0;

	if (m_reader == NULL)
		return 33;

	int err = 0;
	if (m_reader->ParseHeader(&err) != 0)
		return musicCoreMapMp4Error((uint32_t)err);

	MusicCoreMp4FramePacket pkt;
	if (m_reader->ReadFirstSample(&pkt, &err) == 1) {
		outInfo->bitRate = pkt.channels;
		outInfo->hasBitRate = 1;
		if (m_reader->ReleaseFrame(pkt, &err) == 1) {
			uint32_t durMs = 0;
			int okDur = m_reader->GetDuration(&durMs, &err);
			outInfo->durationMs = (int)durMs;
			outInfo->hasDurationMs = (uint8_t)okDur;
			if (okDur == 1) {
				uint32_t sr = 0;
				int okSr = m_reader->GetSampleRate(&sr, &err);
				outInfo->bitsPerSample = (int)sr;
				outInfo->hasBitsPerSample = (uint8_t)okSr;
				if (okSr == 1) {
					outInfo->sampleRate = 13;
					outInfo->hasSampleRate = 1;
					outInfo->codecType = 4;
					outInfo->hasCodecType = 1;
					err = 0;
				}
			}
		}
	}

	int ret = 0;
	switch ((uint32_t)err) {
	case 0xFFFFFFFFu:
		ret = -1;
		break;
	case 0x80280021u:
		ret = 81;
		break;
	case 0x8010A004u:
		ret = 19;
		break;
	case 0x8010A003u:
		ret = 20;
		break;
	case 0u:
		return 0;
	default:
		ret = musicCoreMapMp4Error((uint32_t)err);
		if (ret == 0)
			return 0;
		break;
	}

	outInfo->hasBitRate = 0;
	outInfo->hasChannels = 0;
	outInfo->hasDurationMs = 0;
	outInfo->hasBitsPerSample = 0;
	outInfo->hasSampleRate = 0;
	outInfo->hasCodecType = 0;
	return ret;
}

/* =========================================================================
 * MusicCoreMp4Reader (0x811EBCCC..0x811EDBD3, vtable 0x815334B0)
 * ========================================================================= */

/* 0x811EBCCC */
MusicCoreMp4Reader::MusicCoreMp4Reader(MusicCoreFileStream *stream)
	: m_stream(stream),
	  m_openResult(-1),
	  m_curSampleIdx(-1),
	  m_mdhdParser(stream, 1),
	  m_stblParser(stream, 1),
	  m_sttsParser(stream, 1),
	  m_stszParser(stream, 2),
	  m_stscParser(stream, 3),
	  m_stcoParser(stream, 4),
	  m_mdhdBox(),
	  m_stblBox(),
	  m_sttsBox(),
	  m_stszBox(),
	  m_stscBox(),
	  m_stcoBox(),
	  m_mp4aBox(),
	  m_esdsBox(),
	  m_sampleTable(&m_sttsParser, &m_stszParser, &m_stscParser, &m_stcoParser)
{
}

/* 0x811EBD90 / 0x811EBE1E */
MusicCoreMp4Reader::~MusicCoreMp4Reader()
{
}

/* 0x811EBE30 */
int MusicCoreMp4Reader::Close()
{
	if (m_stream == NULL)
		return -1;
	if (m_openResult < 0)
		return 0;
	m_stream->Close();
	m_openResult = -1;
	m_curSampleIdx = -1;
	m_mdhdBox.ClearPayloadSize();
	m_stblBox.ClearPayloadSize();
	m_sttsBox.ClearPayloadSize();
	m_stszBox.ClearPayloadSize();
	m_stscBox.ClearPayloadSize();
	m_stcoBox.ClearPayloadSize();
	m_mp4aBox.ClearPayloadSize();
	m_esdsBox.ClearPayloadSize();
	m_sampleTable.ResetState();
	return 0;
}

static inline void mp4NormalizeParseError(int *outErr)
{
	uint32_t e = (uint32_t)*outErr;
	if (e == 0x8010A007u || e == 0x80280028u)
		*outErr = (int)0x80280022u;
}

/* 0x811EBEA2 */
int MusicCoreMp4Reader::ParseHeader(int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return -1;
	}
	if (m_openResult >= 0) {
		*outErr = 0;
		return m_openResult;
	}

	int openRet = m_stream->Open();
	if (openRet < 0) {
		*outErr = (int)0x8010A001u;
		return openRet;
	}
	m_openResult = openRet;

	Mp4MoovBox moovBox;
	Mp4ContainerParser containerParser(m_stream, 1);
	(void)containerParser;
	Mp4MoovParser moovParser(m_stream, 1);
	if (moovParser.Parse(&moovBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	Mp4MvhdBox mvhdBox;
	Mp4MvhdParser mvhdParser(m_stream, 1);
	if (mvhdParser.Parse(&moovBox, &mvhdBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	Mp4TrakBox trakBox;
	Mp4TrakParser trakParser(m_stream, 1);
	Mp4TkhdBox tkhdBox;
	Mp4TkhdParser tkhdParser(m_stream, 1);

	int trackCount = trakParser.CountTracks(&moovBox, outErr);
	if (*outErr != 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	int foundTrack = 0;
	Mp4MdiaBox mdiaBox;
	Mp4MdiaParser mdiaParser(m_stream, 1);
	for (int idx = 1; idx <= trackCount; idx++) {
		if (trakParser.ParseTrackAt(&moovBox, (uint32_t)idx, &trakBox, outErr) == 0) {
			mp4NormalizeParseError(outErr);
			Close();
			return -1;
		}
		if (tkhdParser.Parse(&trakBox, &tkhdBox, outErr) == 0) {
			mp4NormalizeParseError(outErr);
			Close();
			return -1;
		}
		if (!tkhdBox.IsEnabled())
			continue;
		if (mdiaParser.ParseContainer(&trakBox, "mdia", &mdiaBox, outErr) == 0) {
			mp4NormalizeParseError(outErr);
			Close();
			return -1;
		}
		foundTrack = 1;
		break;
	}

	if (!foundTrack) {
		Close();
		*outErr = (int)0x80280021u;
		return -1;
	}

	if (m_mdhdParser.Parse(&mdiaBox, &m_mdhdBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	Mp4MinfBox minfBox;
	Mp4MinfParser minfParser(m_stream, 1);
	if (minfParser.ParseContainer(&mdiaBox, "minf", &minfBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	Mp4AudioSampleBox audioSampleBox;
	Mp4AudioSampleParser audioSampleParser(m_stream, 1);
	if (audioSampleParser.ParseChild(&minfBox, &audioSampleBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}
	if (audioSampleBox.m_boxSize != 36u) {
		*outErr = (int)0x80280022u;
		Close();
		return -1;
	}

	if (m_stblParser.ParseContainer(&minfBox, "stbl", &m_stblBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	Mp4SounBox sounBox;
	Mp4SounParser sounParser(m_stream, 1);
	if (sounParser.Parse(&m_stblBox, &sounBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}
	if (sounBox.m_entryCount != 1u) {
		*outErr = (int)0x80280021u;
		Close();
		return -1;
	}

	Mp4FtypBox ftypBox;
	Mp4FtypParser ftypParser(m_stream, 1);
	uint32_t entryOff = 0;
	uint32_t entrySz = 0;
	if (sounParser.ParseEntry(&sounBox, "soun@", 1u, &entryOff, &entrySz, outErr) == 0) {
		Close();
		return -1;
	}
	(void)ftypParser.Parse(&ftypBox, outErr);

	Mp4HdlrBox hdlrBox;
	Mp4HdlrParser hdlrParser(m_stream, 1);
	if (hdlrParser.Parse(&mdiaBox, &hdlrBox, outErr) == 0) {
		Close();
		return -1;
	}
	uint32_t hdlrEnd = hdlrBox.m_boxOffset + hdlrBox.m_boxSize;
	uint32_t hdlrChildStart = hdlrBox.m_boxOffset + hdlrBox.m_fullPayloadOffset;
	if (hdlrChildStart > hdlrEnd) {
		*outErr = (int)0x80280022u;
		Close();
		return -1;
	}

	Mp4StsdBox stsdBox;
	Mp4StsdParser stsdParser(m_stream, 1);
	if (stsdParser.Parse(&m_stblBox, hdlrChildStart, &stsdBox, outErr) == 0) {
		Close();
		return -1;
	}

	Mp4Mp4aParser mp4aParser(m_stream, 1);
	if (mp4aParser.Parse(&sounBox, sounBox.GetChildOffset(), &m_mp4aBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	uint32_t esdsStart = m_mp4aBox.GetChildOffset();
	uint32_t esdsSize = (m_mp4aBox.m_boxOffset + m_mp4aBox.m_boxSize) - esdsStart;
	Mp4EsdsParser esdsParser(m_stream, 1);
	if (esdsParser.Parse(esdsStart, esdsSize, &m_esdsBox, outErr) == 0) {
		Close();
		return -1;
	}

	if (musicCoreMp4ValidateAudioTrack(&m_mdhdBox, &sounBox, &m_mp4aBox, &m_esdsBox) == 0) {
		Close();
		*outErr = (int)0x80280021u;
		return -1;
	}

	if (m_sttsParser.Parse(&m_stblBox, &m_sttsBox, outErr) == 0 ||
	    m_stszParser.Parse(&m_stblBox, &m_stszBox, outErr) == 0 ||
	    m_stscParser.Parse(&m_stblBox, &m_stscBox, outErr) == 0 ||
	    m_stcoParser.Parse(&m_stblBox, &m_stcoBox, outErr) == 0) {
		mp4NormalizeParseError(outErr);
		Close();
		return -1;
	}

	m_sampleTable.SetSttsBox(&m_sttsBox);
	m_sampleTable.SetStszBox(&m_stszBox);
	m_sampleTable.SetStscBox(&m_stscBox);
	m_sampleTable.SetStcoBox(&m_stcoBox);
	m_curSampleIdx = -1;
	*outErr = 0;
	return openRet;
}

/* 0x811ED282 */
const char *MusicCoreMp4Reader::GetPath()
{
	if (m_stream == NULL)
		return NULL;
	return m_stream->GetPath();
}

/* 0x811ED294 */
int MusicCoreMp4Reader::SetDirection(int dir, int reservedA, int reservedB)
{
	(void)reservedB;
	if (m_stream == NULL)
		return 0;
	m_stream->SetReadAheadMode(dir, reservedA);
	return 1;
}

/* 0x811ED2E8 */
int MusicCoreMp4Reader::GetDuration(uint32_t *outDurationMs, int *outErr)
{
	if (m_stream == NULL || outDurationMs == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0 || m_mdhdBox.m_timescale == 0u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint64_t dur = 0;
	if (m_sampleTable.GetTotalDuration(&dur, outErr) == 0) {
		dur = ((uint64_t)m_mdhdBox.m_durationHi << 32) | (uint64_t)m_mdhdBox.m_durationLo;
	}
	*outDurationMs = (uint32_t)((dur * 1000ull) / (uint64_t)m_mdhdBox.m_timescale);
	*outErr = 0;
	return 1;
}

/* 0x811ED39C */
int MusicCoreMp4Reader::GetSampleRate(uint32_t *outSampleRate, int *outErr)
{
	if (m_stream == NULL || outSampleRate == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0 || !m_esdsBox.m_valid) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outSampleRate = m_esdsBox.GetSampleRate();
	*outErr = 0;
	return 1;
}

/* 0x811ED3F0 */
int MusicCoreMp4Reader::GetSbrSampleRate(uint32_t *outSampleRate, int *outErr)
{
	if (m_stream == NULL || outSampleRate == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0 || !m_esdsBox.m_valid) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outSampleRate = m_esdsBox.GetSbrSampleRate();
	*outErr = 0;
	return 1;
}

/* 0x811ED444 */
int MusicCoreMp4Reader::HasSbr(uint8_t *outHasSbr, int *outErr)
{
	if (m_stream == NULL || outHasSbr == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0 || !m_esdsBox.m_valid) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outHasSbr = m_esdsBox.m_hasSbr;
	*outErr = 0;
	return 1;
}

/* 0x811ED494 */
int MusicCoreMp4Reader::GetFrameSamples(uint16_t *outSamples, int *outErr)
{
	if (m_stream == NULL || outSamples == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0 || !m_esdsBox.m_valid) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outSamples = (m_esdsBox.m_frameLengthFlag != 0u) ? 960u : 1024u;
	*outErr = 0;
	return 1;
}

static inline int mp4FillSamplePacket(MusicCoreMp4Reader *reader, uint32_t sampleIdx,
			       MusicCoreMp4FramePacket *outPkt, int *outErr)
{
	uint32_t fileOff = 0;
	uint32_t sampleSize = 0;
	uint32_t delta = 1024u;
	if (reader->m_sampleTable.GetSampleLocation(sampleIdx, &fileOff, &sampleSize, &delta, outErr) == 0)
		return 0;

	int readErr = 0;
	void *data = reader->m_stream->ReadBlock((int)fileOff, (int)sampleSize, 0, &readErr, 0);
	if (data == NULL) {
		*outErr = (readErr != 0) ? readErr : (int)0x80280022u;
		return 0;
	}

	outPkt->data = data;
	outPkt->size = sampleSize;
	outPkt->sampleRate = reader->m_esdsBox.GetSampleRate();
	outPkt->samplesPerFrame = (reader->m_esdsBox.m_frameLengthFlag != 0u) ? 960u : 1024u;
	outPkt->profile = reader->m_esdsBox.m_objectType;
	outPkt->channels = reader->m_esdsBox.GetChannels();
	outPkt->extraFlags = 0;
	outPkt->pinToken = (void *)(uintptr_t)fileOff;
	outPkt->encoderDelay = 0;
	outPkt->encoderPadding = 0;
	reader->m_curSampleIdx = (int)sampleIdx;
	*outErr = 0;
	return 1;
}

/* 0x811ED4E2 */
int MusicCoreMp4Reader::ReadFirstSample(MusicCoreMp4FramePacket *outPkt, int *outErr)
{
	if (m_stream == NULL || outPkt == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	return mp4FillSamplePacket(this, 0u, outPkt, outErr);
}

/* 0x811ED65A */
int MusicCoreMp4Reader::ReadNextSample(uint32_t skipCount, MusicCoreMp4FramePacket *outPkt,
				       int *outErr)
{
	if (m_stream == NULL || outPkt == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint32_t nextIdx = (m_curSampleIdx < 0) ? 0u : ((uint32_t)m_curSampleIdx + skipCount);
	return mp4FillSamplePacket(this, nextIdx, outPkt, outErr);
}

/* 0x811ED7E0 */
int MusicCoreMp4Reader::ReadPrevSample(uint32_t skipCount, MusicCoreMp4FramePacket *outPkt,
				       int *outErr)
{
	if (m_stream == NULL || outPkt == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	if (m_curSampleIdx <= 0 || (uint32_t)m_curSampleIdx < skipCount) {
		*outErr = (int)0x80280028u;
		return 0;
	}
	uint32_t prevIdx = (uint32_t)m_curSampleIdx - skipCount;
	return mp4FillSamplePacket(this, prevIdx, outPkt, outErr);
}

/* 0x811ED976 */
int MusicCoreMp4Reader::SeekSample(uint32_t targetMs, MusicCoreMp4FramePacket *outPkt,
				   uint32_t *outSampleIdx, int *outErr)
{
	if (m_stream == NULL || outPkt == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (m_openResult < 0 || m_mdhdBox.m_timescale == 0u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint64_t targetTime = ((uint64_t)targetMs * (uint64_t)m_mdhdBox.m_timescale) / 1000ull;
	uint32_t sampleIdx = 0;
	if (m_sampleTable.FindSampleByTime(targetTime, &sampleIdx, outErr) == 0)
		return 0;
	if (outSampleIdx != NULL)
		*outSampleIdx = sampleIdx;
	return mp4FillSamplePacket(this, sampleIdx, outPkt, outErr);
}

/* 0x811EDB70 */
int MusicCoreMp4Reader::ReleaseFrame(MusicCoreMp4FramePacket pkt, int *outErr)
{
	if (m_stream == NULL) {
		*outErr = -1;
		return 0;
	}
	int err = -1;
	if (m_stream->Prefetch((int)pkt.pinToken, &err) != 0) {
		*outErr = 0;
		return 1;
	}
	*outErr = err;
	return 0;
}

/* 0x811ED2BC */
int MusicCoreMp4Reader::SetCacheConfig(int cacheSize, int blockSize, int numBlocks,
				       int readAhead, int preRead, int arg, int flags,
				       int *outErr)
{
	(void)cacheSize;
	(void)blockSize;
	(void)numBlocks;
	(void)readAhead;
	(void)preRead;
	(void)arg;
	(void)flags;
	if (outErr != NULL)
		*outErr = 0;
	return 1;
}
