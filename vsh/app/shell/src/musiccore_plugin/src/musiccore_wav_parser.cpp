/*
 * musiccore_wav_parser.cpp: MusicCoreWavParser and MusicCoreWavReader
 * (3.650.011-CEX: 0x811EDBD4..0x811EE30B, 0x811FA3A4).
 */
#include "musiccore_wav_parser.h"
#include "musiccore_track_meta.h"
#include "musiccore_heap.h"
#include <std/new>
#include <std/string.h>
#include <allocator/heap_allocator.h>

/* 0x811FA3A4 */
MusicCoreParserBase *musicCoreCreateWavParser(void *factory, const char *path)
{
	(void)factory;
	return new (musicCoreGetAllocator()) MusicCoreWavParser(path);
}

/* =========================================================================
 * MusicCoreWavParser (0x811EDBD4..0x811EDE8F, vtable 0x815334C0)
 * ========================================================================= */

/* 0x811EDBD4 */
__attribute__((noinline)) MusicCoreWavParser::MusicCoreWavParser(const char *path)
	: MusicCoreParserBase(path, 0x20574156u),
	  m_reader(NULL)
{
	MusicCoreWavReader *reader =
		new (musicCoreGetAllocator()) MusicCoreWavReader(m_path, 0x10000, 8, 1, 0, 0);
	m_reader = reader;
	if (reader != NULL)
		reader->IsInitialized();
}

/* 0x811EDC38 / 0x811EDC68 */
MusicCoreWavParser::~MusicCoreWavParser()
{
	if (m_reader != NULL) {
		delete m_reader;
		m_reader = NULL;
	}
}

/* 0x811EDC9C */
int MusicCoreWavParser::ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam)
{
	(void)extraParam;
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

	MusicCoreWavFmt fmt;
	fmt.formatTag = 0;
	fmt.channels = 0;
	fmt.sampleRate = 0;
	fmt.avgBytesPerSec = 0;
	fmt.blockAlign = 0;
	fmt.bitsPerSample = 0;

	int err = m_reader->ParseChunks(3u);
	if (err == 0) {
		err = m_reader->ReadFmt(&fmt);
		if (err == 0) {
			if (fmt.avgBytesPerSec == 0) {
				err = (int)0x80280032u;
			} else {
				float bytesPerMs = (float)fmt.avgBytesPerSec * 0.001f;
				if (fmt.formatTag == 1 &&
				    (fmt.sampleRate == 8000u ||
				     fmt.sampleRate == 11025u ||
				     fmt.sampleRate == 12000u ||
				     fmt.sampleRate == 16000u ||
				     fmt.sampleRate == 22050u ||
				     fmt.sampleRate == 24000u ||
				     fmt.sampleRate == 32000u ||
				     fmt.sampleRate == 44100u ||
				     fmt.sampleRate == 48000u) &&
				    ((fmt.channels == 1 && fmt.blockAlign == 1 && fmt.bitsPerSample == 8) ||
				     (fmt.channels == 1 && fmt.blockAlign == 2 && fmt.bitsPerSample == 16) ||
				     (fmt.channels == 2 && fmt.blockAlign == 2 && fmt.bitsPerSample == 8) ||
				     (fmt.channels == 2 && fmt.blockAlign == 4 && fmt.bitsPerSample == 16))) {
					outInfo->bitsPerSample = (int)fmt.sampleRate;
					outInfo->sampleRate = 14;
					outInfo->hasCodecType = 1;
					outInfo->hasChannels = 1;
					outInfo->hasBitRate = 1;
					outInfo->hasDurationMs = 1;
					outInfo->hasSampleRate = 1;
					outInfo->hasBitsPerSample = 1;
					outInfo->bitRate = fmt.channels;
					outInfo->channels = (int)(fmt.sampleRate * fmt.bitsPerSample * fmt.channels);
					outInfo->durationMs = (int)((float)m_reader->m_dataSize / bytesPerMs);
					outInfo->codecType = 10;
					err = 0;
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
 * MusicCoreWavReader (0x811EDE90..0x811EE30B, vtable 0x815334D4)
 * ========================================================================= */

/* 0x811EDE90 */
__attribute__((noinline)) MusicCoreWavReader::MusicCoreWavReader(const char *path, int blockSize, int blockCount,
				       uint8_t cacheFlag, int fixedSize, int fixedCount)
	: MusicCoreFileStream(path, blockSize, blockCount, cacheFlag, fixedSize, fixedCount),
	  m_parsedMask(0),
	  m_fmtOff(0),
	  m_fmtSize(0),
	  m_dataOff(0),
	  m_dataSize(0),
	  m_infoOff(0),
	  m_infoSize(0)
{
}

/* 0x811EDED0 / 0x811EDEEC */
MusicCoreWavReader::~MusicCoreWavReader()
{
}

/* 0x811EDF0C */
int MusicCoreWavReader::SetPath(const char *path)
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
	}
	return ret;
}

/* 0x811EDF2E */
int MusicCoreWavReader::ParseChunks(uint8_t reqMask)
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
			}
			uint32_t step = (chunkSize & 1u) ? (chunkSize + 1u) : chunkSize;
			pos = payloadOff + step;
		}
	}
	return 0;
}

/* 0x811EE18C */
int MusicCoreWavReader::ReadFmt(MusicCoreWavFmt *outFmt)
{
	if (IsOpen() == 0)
		return (int)0x8010A005u;
	if (m_fmtSize < 16u)
		return (int)0x80280032u;

	int readBytes = 0;
	int ioErr = 0;
	const uint8_t *buf = static_cast<const uint8_t *>(
		ReadRange((int)m_fmtOff, 16, 0, &readBytes, &ioErr, 0));
	if (buf == NULL)
		return ioErr;

	outFmt->formatTag = (uint16_t)(buf[0] | (buf[1] << 8));
	outFmt->channels = (uint16_t)(buf[2] | (buf[3] << 8));
	outFmt->sampleRate = (uint32_t)buf[4] | ((uint32_t)buf[5] << 8) |
			     ((uint32_t)buf[6] << 16) | ((uint32_t)buf[7] << 24);
	outFmt->avgBytesPerSec = (uint32_t)buf[8] | ((uint32_t)buf[9] << 8) |
				 ((uint32_t)buf[10] << 16) | ((uint32_t)buf[11] << 24);
	outFmt->blockAlign = (uint16_t)(buf[12] | (buf[13] << 8));
	outFmt->bitsPerSample = (uint16_t)(buf[14] | (buf[15] << 8));
	return 0;
}

/* 0x811EE25C */
int MusicCoreWavReader::ReadData(uint32_t offset, uint32_t size, void **outPtr, uint32_t *outRead)
{
	if (IsOpen() == 0)
		return (int)0x8010A005u;
	if (m_dataSize == 0)
		return (int)0x80280033u;
	if (offset >= m_dataSize || size == 0)
		return (int)0x8010AFF1u;

	int readBytes = 0;
	int ioErr = 0;
	if (m_dataSize < offset + size)
		size = m_dataSize - offset;
	void *ptr = ReadRange((int)(m_dataOff + offset), (int)size, 0, &readBytes, &ioErr, 0);
	*outPtr = ptr;
	if (ptr == NULL)
		return ioErr;
	*outRead = size;
	return 0;
}
