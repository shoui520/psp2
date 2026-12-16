#include "VideoFileIo.h"
#include "H264Util.h"
#include "heap.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string.h>
#include <vector>

VideoFileWriter::VideoFileWriter(GaikaiStopwatch *stopwatch, const char *h264Path, const char *idxPath, const char *yuvPath)
	: m_idxHeaderWritten(false),
	  m_yuvHeaderWritten(false),
	  m_width(1280),
	  m_height(720),
	  m_fps(60),
	  m_h264Writer(0),
	  m_idxWriter(0),
	  m_yuvWriter(0),
	  m_h264Path(h264Path),
	  m_idxPath(idxPath),
	  m_yuvPath(yuvPath),
	  m_stopwatch(stopwatch),
	  m_yuvOpen(false)
{
	m_h264Writer = new BufferedFileWriter(m_h264Path, 0x20000);
	m_idxWriter = new BufferedFileWriter(m_idxPath, 512);
	m_yuvWriter = new BufferedFileWriter(m_yuvPath, 0x200000);
}

VideoFileWriter::~VideoFileWriter()
{
	if (m_h264Writer != 0)
		delete m_h264Writer;
	m_h264Writer = 0;
	if (m_idxWriter != 0)
		delete m_idxWriter;
	m_idxWriter = 0;
	if (m_yuvWriter != 0)
		delete m_yuvWriter;
	m_yuvWriter = 0;
	m_yuvOpen = false;
}

void VideoFileWriter::writeH264Frame(const void *data, size_t size)
{
	if (!m_idxHeaderWritten) {
		m_idxHeaderWritten = true;
		uint32_t header[3];
		header[0] = m_width;
		header[1] = m_height;
		header[2] = m_fps;
		m_idxWriter->write(header, sizeof(header));
	}
	uint32_t frameSize = static_cast<uint32_t>(size);
	m_idxWriter->write(&frameSize, sizeof(frameSize));
	float ts = static_cast<float>(m_stopwatch->elapsed());
	uint32_t tsBits;
	memcpy(&tsBits, &ts, sizeof(tsBits));
	m_idxWriter->write(&tsBits, sizeof(tsBits));
	m_h264Writer->write(data, size);
}

void VideoFileWriter::writeYuvFrame(const void *data, size_t size)
{
	if (!m_yuvHeaderWritten) {
		m_yuvHeaderWritten = true;
		std::stringstream ss;
		ss << "YUV4MPEG2 " << "W" << m_width << " " << "H" << m_height << " " << "F" << m_fps << ":1 " << "C420 \n";
		std::string hdr = ss.str();
		m_yuvWriter->write(hdr.c_str(), hdr.size());
	}
	std::string frameTag("FRAME\n");
	m_yuvWriter->write(frameTag.c_str(), frameTag.size());
	m_yuvWriter->write(data, size);
}

void VideoFileWriter::open(uint32_t width, uint32_t height, uint32_t fps)
{
	m_width = width;
	m_height = height;
	m_fps = fps;
	m_h264Writer->open();
	m_idxWriter->open();
	m_yuvOpen = m_yuvWriter->open();
}

void VideoFileWriter::setFormat(uint32_t width, uint32_t height, uint32_t fps)
{
	m_width = width;
	m_height = height;
	m_fps = fps;
}

void VideoFileWriter::openYuv()
{
	if (!m_yuvOpen)
		m_yuvOpen = m_yuvWriter->open();
}

VideoFileReader::VideoFileReader(const char *h264Path, const char *idxPath)
{
	m_h264Data = 0;
	m_h264Cur = 0;
	m_idxData = 0;
	m_h264Size = 0;
	m_idxSize = 0;
	m_frameIndex = 0;
	m_nextTimestamp = 0.0f;
	m_minTimestamp = 0.0f;
	m_maxTimestamp = 0.0f;
	m_frameCount = 0;

	std::ifstream h264File(h264Path, std::ios::binary);
	h264File.seekg(0, std::ios::end);
	long h264Len = static_cast<long>(h264File.tellg());
	h264File.seekg(0, std::ios::beg);
	if (!h264File.fail() && h264Len > 0) {
		m_h264Size = static_cast<size_t>(h264Len);
		m_h264Data = static_cast<uint8_t *>(gk_alloc(m_h264Size));
		h264File.read(reinterpret_cast<char *>(m_h264Data), static_cast<std::streamsize>(m_h264Size));
		h264File.close();
		m_h264Cur = m_h264Data;
	}

	std::ifstream idxFile(idxPath, std::ios::binary);
	if (!idxFile.good() || idxFile.fail()) {
		m_width = 1280;
		m_height = 720;
		m_fps = 60;
		std::vector<uint32_t> frameSizes;
		const uint8_t *cur = m_h264Data;
		const uint8_t *end = m_h264Data + m_h264Size;
		while (cur < end) {
			int auLen = H264Util::findNextAccessUnit(cur, end);
			if (auLen <= 0)
				break;
			cur += auLen;
			frameSizes.push_back(static_cast<uint32_t>(auLen));
			++m_frameCount;
		}
		m_idxSize = 8 * frameSizes.size();
		m_idxData = static_cast<uint8_t *>(gk_alloc(m_idxSize));
		uint8_t *dst = m_idxData;
		for (size_t i = 0; i < frameSizes.size(); ++i) {
			float zero = 0.0f;
			memcpy(dst, &frameSizes[i], 4);
			dst += 4;
			memcpy(dst, &zero, 4);
			dst += 4;
		}
	} else {
		idxFile.seekg(0, std::ios::end);
		long idxLen = static_cast<long>(idxFile.tellg());
		idxFile.seekg(0, std::ios::beg);
		idxFile.read(reinterpret_cast<char *>(&m_width), 4);
		idxFile.read(reinterpret_cast<char *>(&m_height), 4);
		idxFile.read(reinterpret_cast<char *>(&m_fps), 4);
		m_idxSize = static_cast<size_t>(idxLen - 12);
		m_idxData = static_cast<uint8_t *>(gk_alloc(m_idxSize));
		idxFile.read(reinterpret_cast<char *>(m_idxData), static_cast<std::streamsize>(m_idxSize));
		idxFile.close();
		m_frameCount = static_cast<uint32_t>(m_idxSize >> 3);
		uint32_t *words = reinterpret_cast<uint32_t *>(m_idxData);
		for (uint32_t j = 0; j < m_frameCount; ++j) {
			words[0] = words[0];
			words[1] = words[1];
			words += 2;
		}
		m_minTimestamp = 1e8f;
		m_maxTimestamp = -1e8f;
		const uint8_t *tsPtr = m_idxData + 4;
		for (size_t off = 0; off + 8 <= m_idxSize; off += 8, tsPtr += 8) {
			float ts = 0.0f;
			memcpy(&ts, tsPtr, 4);
			m_minTimestamp = std::max(m_minTimestamp, ts);
			m_maxTimestamp = std::min(m_minTimestamp, ts);
		}
		memcpy(&m_nextTimestamp, m_idxData + 4, 4);
	}
}

VideoFileReader::~VideoFileReader()
{
	if (m_h264Data != 0) {
		gk_dealloc(m_h264Data);
		m_h264Data = 0;
	}
	if (m_idxData != 0) {
		gk_dealloc(m_idxData);
		m_idxData = 0;
	}
}

bool VideoFileReader::readFrame(void **outData, uint32_t *outSize)
{
	if (m_idxData != 0 && m_h264Data != 0 && outData != 0 && outSize != 0) {
		size_t off = static_cast<size_t>(8 * m_frameIndex);
		if (off < m_idxSize) {
			uint32_t frameSize = 0;
			memcpy(&frameSize, m_idxData + off, 4);
			memcpy(&m_nextTimestamp, m_idxData + off + 4, 4);
			*outData = m_h264Cur;
			*outSize = frameSize;
			m_h264Cur += frameSize;
			++m_frameIndex;
			return true;
		}
	}
	return false;
}

void VideoFileReader::rewind()
{
	if (m_h264Data != 0) {
		memcpy(&m_nextTimestamp, m_idxData + 4, 4);
		m_frameIndex = 0;
		m_h264Cur = m_h264Data;
	}
}
