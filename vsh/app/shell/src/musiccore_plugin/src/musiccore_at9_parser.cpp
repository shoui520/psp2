/*
 * musiccore_at9_parser.cpp: MusicCoreAt9Parser and MusicCoreAt9Reader
 * (3.650.011-CEX: 0x811EE30C..0x811EEC3F, 0x811FB0AA).
 */
#include "musiccore_at9_parser.h"
#include "musiccore_track_meta.h"
#include "musiccore_heap.h"
#include <std/new>
#include <std/string.h>
#include <string.h>
#include <allocator/heap_allocator.h>

static const uint8_t kAt9SubFormatGuid[16] = {
	0xD2, 0x42, 0xE1, 0x47, 0xBA, 0x36, 0x8D, 0x4D,
	0x88, 0xFC, 0x61, 0x65, 0x4F, 0x8C, 0x83, 0x6C
};

/* 0x811FB0AA */
MusicCoreParserBase *musicCoreCreateAtracParser(void *factory, const char *path, int mode)
{
	(void)factory;
	return new (musicCoreGetAllocator()) MusicCoreAt9Parser(path, mode);
}

/* =========================================================================
 * MusicCoreAt9Parser (0x811EE30C..0x811EE6DB, vtable 0x81533524)
 * ========================================================================= */

/* 0x811EE30C */
__attribute__((noinline)) MusicCoreAt9Parser::MusicCoreAt9Parser(const char *path, int mode)
	: MusicCoreParserBase(path, 0x20415439u),
	  m_mode(mode),
	  m_reader(NULL)
{
	MusicCoreAt9Reader *reader =
		new (musicCoreGetAllocator()) MusicCoreAt9Reader(m_path, 0x4000, 32, 1, 0, 0);
	m_reader = reader;
	if (reader != NULL)
		reader->IsInitialized();
}

/* 0x811EE378 / 0x811EE3A8 */
MusicCoreAt9Parser::~MusicCoreAt9Parser()
{
	if (m_reader != NULL) {
		delete m_reader;
		m_reader = NULL;
	}
}

/* 0x811EE3DC */
int MusicCoreAt9Parser::ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam)
{
	outInfo->hasCodecType = 0;
	outInfo->hasSampleRate = 0;
	outInfo->hasBitsPerSample = 0;
	outInfo->hasDurationMs = 0;
	outInfo->hasChannels = 0;
	outInfo->hasBitRate = 0;

	if (m_reader == NULL)
		return 0x21;
	if (m_reader->IsOpen() != 1 && m_reader->Open() != 0)
		return 0x11;

	MusicCoreAt9Fmt fmt;
	fmt.formatTag = 0;
	fmt.channels = 0;
	fmt.sampleRate = 0;
	fmt.avgBytesPerSec = 0;
	fmt.blockAlign = 0;
	fmt.bitsPerSample = 16;
	fmt.cbSize = 0;
	fmt.samplesPerBlock = 0;
	fmt.channelMask = 0;
	fmt.versionInfo = 0;
	sce_paf_memset(fmt.subFormat, 0, 16u);
	sce_paf_memset(fmt.configData, 0, 4u);

	int err = m_reader->ParseChunks(3u);
	if (err == 0) {
		err = m_reader->ReadFmt(&fmt);
		if (err == 0) {
			if (fmt.avgBytesPerSec == 0) {
				err = (int)0x80280032u;
			} else {
				float bytesPerMs = (float)fmt.avgBytesPerSec * 0.001f;
				uint8_t expectedGuid[16];
				memcpy(expectedGuid, kAt9SubFormatGuid, 16u);
				if (fmt.formatTag == 0xFFFEu &&
				    sce_paf_memcmp(expectedGuid, fmt.subFormat, 16u) == 0 &&
				    fmt.sampleRate == 48000u &&
				    ((fmt.channels == 1 && fmt.bitsPerSample == 16) ||
				     (fmt.channels == 2 && fmt.bitsPerSample == 16))) {
					outInfo->bitsPerSample = (int)fmt.sampleRate;
					outInfo->hasSampleRate = 1;
					outInfo->hasBitsPerSample = 1;
					outInfo->sampleRate = 29;

					MusicCoreAt9LoopInfo loop;
					loop.loopStart = 0;
					loop.loopEnd = 0;
					err = m_reader->ReadSmpl(&loop);
					if (err == 0) {
						outInfo->hasDurationMs = 1;
						uint32_t durMs = (uint32_t)(int)((float)m_reader->m_dataSize / bytesPerMs);
						outInfo->durationMs = (int)durMs;
						if (loop.loopStart != 0 && loop.loopEnd != 0) {
							uint32_t loopMs = ((loop.loopEnd - loop.loopStart) * 1000u) / fmt.sampleRate;
							outInfo->durationMs = (int)(durMs + loopMs);
						}
						if (extraParam == -1)
							outInfo->durationMs = -2;

						outInfo->bitRate = fmt.channels;
						outInfo->hasBitRate = 1;
						outInfo->hasChannels = 1;

						uint32_t frameSize = fmt.blockAlign;
						if (fmt.samplesPerBlock == 0x400u)
							frameSize = (uint32_t)((int)frameSize / 4);
						switch (frameSize) {
						case 0x28u: outInfo->channels = 60; break;
						case 0x30u: outInfo->channels = 72; break;
						case 0x38u: outInfo->channels = 84; break;
						case 0x40u: outInfo->channels = 96; break;
						case 0x50u: outInfo->channels = 120; break;
						case 0x60u: outInfo->channels = 144; break;
						case 0x70u: outInfo->channels = 168; break;
						case 0x80u: outInfo->channels = 192; break;
						default:
							outInfo->hasChannels = 0;
							break;
						}
						outInfo->hasCodecType = 1;
						outInfo->codecType = 13;
					}
				} else {
					err = (int)0x80280031u;
				}
			}
		}
	}

	int ret;
	switch ((uint32_t)err) {
	case 0u:
		return 0;
	case 0x80280032u:
		ret = 0x5F;
		break;
	case 0x80280031u:
		ret = 0x51;
		break;
	case 0x8010A004u:
		ret = 0x13;
		break;
	case 0x8010A003u:
		ret = 0x14;
		break;
	default:
		ret = -1;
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
 * MusicCoreAt9Reader (0x811EE6DC..0x811EEC3F, vtable 0x81533538)
 * ========================================================================= */

/* 0x811EE6DC */
__attribute__((noinline)) MusicCoreAt9Reader::MusicCoreAt9Reader(const char *path, int blockSize, int blockCount,
				       uint8_t cacheFlag, int fixedSize, int fixedCount)
	: MusicCoreFileStream(path, blockSize, blockCount, cacheFlag, fixedSize, fixedCount),
	  m_parsedMask(0),
	  m_fmtOff(0),
	  m_fmtSize(0),
	  m_dataOff(0),
	  m_dataSize(0),
	  m_infoOff(0),
	  m_infoSize(0),
	  m_smplOff(0),
	  m_smplSize(0)
{
}

/* 0x811EE720 / 0x811EE74C */
MusicCoreAt9Reader::~MusicCoreAt9Reader()
{
	if (MusicCoreFileStream::IsOpen() != 0)
		MusicCoreFileStream::Close();
}

/* 0x811EE77C */
int MusicCoreAt9Reader::SetPath(const char *path)
{
	int ret = MusicCoreFileStream::SetPath(path);
	if (ret >= 0) {
		m_parsedMask = 0;
		m_fmtOff = 0;
		m_fmtSize = 0;
		m_dataOff = 0;
		m_dataSize = 0;
		m_infoOff = 0;
		m_infoSize = 0;
		m_smplOff = 0;
		m_smplSize = 0;
	}
	return ret;
}

/* 0x811EE7A2 */
int MusicCoreAt9Reader::ParseChunks(uint8_t reqMask)
{
	if (IsOpen() == 0)
		return (int)0x8010A005u;
	if (reqMask == (uint8_t)(reqMask & m_parsedMask))
		return 0;

	int readBytes = 0;
	int ioErr = 0;
	int fileSize = GetSize();
	if (fileSize < 0)
		return -1;
	if ((uint32_t)fileSize <= 4u)
		return (int)0x80280032u;

	const char *riff = static_cast<const char *>(ReadRange(0, 4, 0, &readBytes, &ioErr, 0));
	if (riff == NULL)
		return ioErr;
	if (sce_paf_strncmp(riff, "RIFF", 4u) != 0)
		return (int)0x80280032u;
	if ((uint32_t)fileSize <= 12u)
		return (int)0x80280032u;

	const char *wave = static_cast<const char *>(ReadRange(8, 4, 0, &readBytes, &ioErr, 0));
	if (wave == NULL)
		return ioErr;
	if (sce_paf_strncmp(wave, "WAVE", 4u) != 0)
		return (int)0x80280032u;

	uint32_t pos = 12u;
	while (pos < (uint32_t)fileSize) {
		uint32_t chunkStart = pos;
		if (reqMask == (uint8_t)(reqMask & m_parsedMask) || (uint32_t)fileSize <= pos + 4u)
			break;
		const char *fourcc = static_cast<const char *>(
			ReadRange((int)pos, 4, 0, &readBytes, &ioErr, 0));
		if (fourcc == NULL)
			return ioErr;
		uint32_t payloadOff = pos + 8u;
		if ((uint32_t)fileSize <= payloadOff)
			return 0;
		const uint8_t *szBuf = static_cast<const uint8_t *>(
			ReadRange((int)(pos + 4u), 4, 0, &readBytes, &ioErr, 0));
		if (szBuf == NULL)
			return ioErr;
		uint32_t chunkSize = (uint32_t)szBuf[0] |
				     ((uint32_t)szBuf[1] << 8) |
				     ((uint32_t)szBuf[2] << 16) |
				     ((uint32_t)szBuf[3] << 24);
		pos = payloadOff;
		if (chunkSize != 0) {
			if ((uint32_t)fileSize < payloadOff + chunkSize)
				chunkSize = (uint32_t)fileSize - payloadOff;
			if (sce_paf_strncmp(fourcc, "fmt ", 4u) == 0) {
				m_fmtOff = payloadOff;
				m_fmtSize = chunkSize;
				m_parsedMask |= 1u;
			} else if (sce_paf_strncmp(fourcc, "data", 4u) == 0) {
				m_dataOff = payloadOff;
				m_dataSize = chunkSize;
				m_parsedMask |= 2u;
			} else if (sce_paf_strncmp(fourcc, "LIST", 4u) == 0) {
				if ((uint32_t)fileSize <= chunkStart + 12u)
					return 0;
				const char *listType = static_cast<const char *>(
					ReadRange((int)payloadOff, 4, 0, &readBytes, &ioErr, 0));
				if (listType == NULL)
					return ioErr;
				if (sce_paf_strncmp(listType, "INFO", 4u) == 0) {
					m_infoOff = chunkStart + 12u;
					m_infoSize = chunkSize - 4u;
					m_parsedMask |= 4u;
				}
			} else if (sce_paf_strncmp(fourcc, "smpl", 4u) == 0) {
				m_smplOff = payloadOff;
				m_smplSize = chunkSize;
				m_parsedMask |= 5u;
			}
			uint32_t step = (chunkSize & 1u) ? (chunkSize + 1u) : chunkSize;
			pos = payloadOff + step;
		}
	}
	return 0;
}

/* 0x811EEA3C */
int MusicCoreAt9Reader::ReadFmt(MusicCoreAt9Fmt *outFmt)
{
	if (IsOpen() == 0)
		return (int)0x8010A005u;
	if (m_fmtSize < 0x34u)
		return (int)0x80280032u;

	int readBytes = 0;
	int ioErr = 0;
	const uint8_t *buf = static_cast<const uint8_t *>(
		ReadRange((int)m_fmtOff, 52, 0, &readBytes, &ioErr, 0));
	if (buf == NULL)
		return ioErr;

	outFmt->formatTag = (uint16_t)(buf[0] | (buf[1] << 8));
	outFmt->channels = (uint16_t)(buf[2] | (buf[3] << 8));
	outFmt->sampleRate = (uint32_t)buf[4] | ((uint32_t)buf[5] << 8) |
			     ((uint32_t)buf[6] << 16) | ((uint32_t)buf[7] << 24);
	outFmt->avgBytesPerSec = (uint32_t)buf[8] | ((uint32_t)buf[9] << 8) |
				 ((uint32_t)buf[10] << 16) | ((uint32_t)buf[11] << 24);
	outFmt->blockAlign = (uint16_t)(buf[12] | (buf[13] << 8));
	outFmt->cbSize = (uint16_t)(buf[16] | (buf[17] << 8));
	outFmt->samplesPerBlock = (uint16_t)(buf[18] | (buf[19] << 8));
	outFmt->channelMask = (uint32_t)buf[20] | ((uint32_t)buf[21] << 8) |
			      ((uint32_t)buf[22] << 16) | ((uint32_t)buf[23] << 24);
	sce_paf_memcpy(outFmt->subFormat, buf + 24, 16u);
	outFmt->versionInfo = (uint32_t)buf[40] | ((uint32_t)buf[41] << 8) |
			      ((uint32_t)buf[42] << 16) | ((uint32_t)buf[43] << 24);
	sce_paf_memcpy(outFmt->configData, buf + 44, 4u);
	return 0;
}

/* 0x811EEB64 */
int MusicCoreAt9Reader::ReadSmpl(MusicCoreAt9LoopInfo *outLoop)
{
	if (IsOpen() == 0)
		return (int)0x8010A005u;
	if (m_smplSize == 0)
		return 0;
	if (m_smplSize < 0x3Cu)
		return (int)0x80280032u;

	int readBytes = 0;
	int ioErr = 0;
	const uint8_t *buf = static_cast<const uint8_t *>(
		ReadRange((int)m_smplOff, 60, 0, &readBytes, &ioErr, 0));
	if (buf == NULL)
		return ioErr;

	uint32_t start = (uint32_t)buf[44] | ((uint32_t)buf[45] << 8) |
			 ((uint32_t)buf[46] << 16) | ((uint32_t)buf[47] << 24);
	uint32_t end = (uint32_t)buf[48] | ((uint32_t)buf[49] << 8) |
		       ((uint32_t)buf[50] << 16) | ((uint32_t)buf[51] << 24);
	outLoop->loopStart = (start == 256u) ? 0u : (start - 257u);
	outLoop->loopEnd = (end == 256u) ? 0u : (end - 257u);
	return 0;
}
