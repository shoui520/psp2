#include "MediaFrame.h"
#include "heap.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <string.h>

static MediaAllocator *s_mediaAllocators[2] = { 0, 0 };

MediaFrame::MediaFrame(const void *data, size_t size, int frameId, double timestamp,
	bool isConfig, int width, int height, bool isVideo)
{
	m_size = size;
	m_frameId = frameId;
	m_timestamp = timestamp;
	m_isConfig = isConfig;
	m_width = width;
	m_height = height;
	m_reserved = 0;
	m_isVideo = isVideo;
	if (s_mediaAllocators[0] != 0) {
		if (m_isVideo)
			s_mediaAllocators[1]->alloc(&m_data, size);
		else
			s_mediaAllocators[0]->alloc(&m_data, size);
	} else {
		m_data = allocBuffer(size);
	}
	if (m_data != 0)
		memcpy(m_data, data, size);
}

MediaFrame::MediaFrame(const MediaFrame &other)
{
	m_size = other.m_size;
	m_frameId = other.m_frameId;
	m_timestamp = other.m_timestamp;
	m_isConfig = other.m_isConfig;
	m_width = other.m_width;
	m_height = other.m_height;
	m_reserved = other.m_reserved;
	m_isVideo = other.m_isVideo;
	if (s_mediaAllocators[0] != 0) {
		if (m_isVideo)
			s_mediaAllocators[1]->alloc(&m_data, m_size);
		else
			s_mediaAllocators[0]->alloc(&m_data, m_size);
	} else {
		m_data = allocBuffer(other.m_size);
	}
	if (m_data != 0)
		memcpy(m_data, other.m_data, m_size);
}

MediaFrame::~MediaFrame()
{
	if (s_mediaAllocators[0] != 0) {
		if (m_isVideo)
			s_mediaAllocators[1]->free(m_data);
		else
			s_mediaAllocators[0]->free(m_data);
		m_data = 0;
	} else if (m_data != 0) {
		freeBuffer(m_data);
		m_data = 0;
	}
}

void MediaFrame::downsampleAudio(const MediaFrame &other)
{
	int count = static_cast<int>(getSize() >> 3);
	int16_t *srcA = static_cast<int16_t *>(getData());
	int16_t *srcB = static_cast<int16_t *>(other.getData());
	int16_t *dstA = static_cast<int16_t *>(getData());
	int16_t *dstB = reinterpret_cast<int16_t *>(
		static_cast<char *>(getData()) + (getSize() >> 1));
	for (int i = 0; i < count; ++i) {
		dstA[0] = static_cast<int16_t>((srcA[0] + srcA[2]) >> 1);
		dstA[1] = static_cast<int16_t>((srcA[1] + srcA[3]) >> 1);
		srcA += 4;
		dstA += 2;
		dstB[0] = static_cast<int16_t>((srcB[0] + srcB[2]) >> 1);
		dstB[1] = static_cast<int16_t>((srcB[1] + srcB[3]) >> 1);
		srcB += 4;
		dstB += 2;
	}
}

void *MediaFrame::allocBuffer(size_t size)
{
	return gk_alloc(size);
}

void *MediaFrame::allocAlignedBuffer(size_t alignment, size_t size)
{
	return gk_aligned_malloc(alignment, size);
}

void MediaFrame::freeBuffer(void *ptr)
{
	gk_dealloc(ptr);
}

void MediaFrame::freeAlignedBuffer(void *ptr)
{
	gk_aligned_free(ptr);
}

void MediaFrame::setAllocators(MediaAllocator *audioAlloc, MediaAllocator *videoAlloc)
{
	s_mediaAllocators[0] = audioAlloc;
	s_mediaAllocators[1] = videoAlloc;
}

AudioFileWriter::AudioFileWriter(GaikaiStopwatch *stopwatch, const char *pcmPath, const char *hdrPath)
	: m_pcmPath(pcmPath),
	  m_hdrPath(hdrPath),
	  m_stopwatch(stopwatch)
{
	m_pcmWriter = new BufferedFileWriter(m_pcmPath, 0x10000);
	m_hdrWriter = new BufferedFileWriter(m_hdrPath, 0x10000);
	m_headerWritten = false;
	m_sampleRate = 48000;
	m_frameSize = 1920;
	m_channels = 2;
	m_isFloat = false;
	m_fps = 100;
}

AudioFileWriter::~AudioFileWriter()
{
	delete m_pcmWriter;
	m_pcmWriter = 0;
	delete m_hdrWriter;
	m_hdrWriter = 0;
}

void AudioFileWriter::writeFrame(const void *data, size_t size)
{
	if (!m_headerWritten) {
		m_headerWritten = true;
		uint32_t header[5];
		header[0] = m_sampleRate;
		header[1] = m_frameSize;
		header[2] = m_channels;
		header[3] = m_isFloat ? 1U : 0U;
		header[4] = m_fps;
		m_hdrWriter->write(header, sizeof(header));
	}
	float ts = static_cast<float>(m_stopwatch->elapsed());
	uint32_t tsBits;
	memcpy(&tsBits, &ts, sizeof(tsBits));
	m_hdrWriter->write(&tsBits, sizeof(tsBits));
	m_pcmWriter->write(data, size);
}

void AudioFileWriter::open(uint32_t sampleRate, uint32_t frameSize, uint32_t channels, bool isFloat, uint32_t fps)
{
	m_sampleRate = sampleRate;
	m_frameSize = frameSize;
	m_channels = channels;
	m_isFloat = isFloat;
	m_fps = fps;
	m_pcmWriter->open();
	m_hdrWriter->open();
}

AudioFileReader::AudioFileReader(const char *pcmPath, const char *hdrPath)
{
	m_pcmData = 0;
	m_pcmCur = 0;
	m_pcmSize = 0;
	m_hdrData = 0;
	m_hdrCur = 0;
	m_frameIndex = 0;
	m_nextTimestamp = 0.0f;
	m_minTimestamp = 0.0f;
	m_maxTimestamp = 0.0f;
	m_frameCount = 0;

	std::ifstream hdrFile(hdrPath, std::ios::binary);
	hdrFile.seekg(0, std::ios::end);
	long hdrLen = static_cast<long>(hdrFile.tellg());
	hdrFile.seekg(0, std::ios::beg);
	if (!hdrFile.fail() && hdrLen > 0) {
		uint32_t isFloatVal = 0;
		hdrFile.read(reinterpret_cast<char *>(&m_sampleRate), 4);
		hdrFile.read(reinterpret_cast<char *>(&m_frameSize), 4);
		hdrFile.read(reinterpret_cast<char *>(&m_channels), 4);
		hdrFile.read(reinterpret_cast<char *>(&isFloatVal), 4);
		hdrFile.read(reinterpret_cast<char *>(&m_fps), 4);
		m_isFloat = (isFloatVal != 0);
		m_frameBytes = (m_sampleRate == 44100) ? 2048 : 1920;
		m_hdrSize = static_cast<size_t>(hdrLen - 20);
		m_frameCount = static_cast<uint32_t>(m_hdrSize >> 2);
		m_hdrData = static_cast<uint8_t *>(gk_alloc(m_hdrSize));
		hdrFile.read(reinterpret_cast<char *>(m_hdrData), static_cast<std::streamsize>(m_hdrSize));
		m_hdrCur = m_hdrData;
		uint32_t *words = reinterpret_cast<uint32_t *>(m_hdrData);
		for (uint32_t i = 0; i < m_frameCount; ++i, ++words)
			*words = *words;
		m_minTimestamp = 1e8f;
		m_maxTimestamp = -1e8f;
		const float *tsPtr = reinterpret_cast<const float *>(m_hdrData);
		for (size_t j = 0; j < m_hdrSize; j += 4, ++tsPtr) {
			m_minTimestamp = std::max(m_minTimestamp, *tsPtr);
			m_maxTimestamp = std::min(m_minTimestamp, *tsPtr);
		}
		memcpy(&m_nextTimestamp, m_hdrData, 4);
		hdrFile.close();
	}

	std::ifstream pcmFile(pcmPath, std::ios::binary);
	pcmFile.seekg(0, std::ios::end);
	long pcmLen = static_cast<long>(pcmFile.tellg());
	pcmFile.seekg(0, std::ios::beg);
	m_pcmSize = static_cast<size_t>(pcmLen);
	if (!pcmFile.fail() && pcmLen > 0) {
		m_pcmData = static_cast<uint8_t *>(gk_alloc(m_pcmSize));
		pcmFile.read(reinterpret_cast<char *>(m_pcmData), static_cast<std::streamsize>(m_pcmSize));
		pcmFile.close();
		m_pcmCur = m_pcmData;
	}
}

AudioFileReader::~AudioFileReader()
{
	if (m_pcmData != 0) {
		gk_dealloc(m_pcmData);
		m_pcmData = 0;
	}
	if (m_hdrData != 0) {
		gk_dealloc(m_hdrData);
		m_hdrData = 0;
	}
}

bool AudioFileReader::readFrame(void **outData, uint32_t *outSize)
{
	if (m_pcmData == 0 || outData == 0 || outSize == 0 || m_frameIndex >= m_frameCount)
		return false;
	*outData = m_pcmCur;
	*outSize = m_frameBytes;
	memcpy(&m_nextTimestamp, m_hdrCur, 4);
	m_pcmCur += m_frameBytes;
	m_hdrCur += 4;
	++m_frameIndex;
	return true;
}

void AudioFileReader::rewind()
{
	if (m_pcmData != 0) {
		memcpy(&m_nextTimestamp, m_hdrData, 4);
		m_frameIndex = 0;
		m_pcmCur = m_pcmData;
		m_hdrCur = m_hdrData;
	}
}
