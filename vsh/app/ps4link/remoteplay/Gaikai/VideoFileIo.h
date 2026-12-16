#ifndef GAIKAI_VIDEO_FILE_IO_H
#define GAIKAI_VIDEO_FILE_IO_H

#include "BufferedFileWriter.h"
#include "GaikaiTimer.h"

#include <stddef.h>
#include <stdint.h>
#include <string>

class VideoFileWriter {
public:
	VideoFileWriter(GaikaiStopwatch *stopwatch, const char *h264Path, const char *idxPath, const char *yuvPath);
	~VideoFileWriter();

	void writeH264Frame(const void *data, size_t size);
	void writeYuvFrame(const void *data, size_t size);
	void open(uint32_t width, uint32_t height, uint32_t fps);
	void setFormat(uint32_t width, uint32_t height, uint32_t fps);
	void openYuv();

private:
	bool m_idxHeaderWritten;
	bool m_yuvHeaderWritten;
	uint32_t m_width;
	uint32_t m_height;
	uint32_t m_fps;
	BufferedFileWriter *m_h264Writer;
	BufferedFileWriter *m_idxWriter;
	BufferedFileWriter *m_yuvWriter;
	std::string m_h264Path;
	std::string m_idxPath;
	std::string m_yuvPath;
	GaikaiStopwatch *m_stopwatch;
	bool m_yuvOpen;
};

class VideoFileReader {
public:
	VideoFileReader(const char *h264Path, const char *idxPath);
	~VideoFileReader();

	bool readFrame(void **outData, uint32_t *outSize);
	void rewind();

	uint32_t getFrameIndex() const { return m_frameIndex; }
	uint32_t getFrameCount() const { return m_frameCount; }
	float getNextTimestamp() const { return m_nextTimestamp; }
	float getMinTimestamp() const { return m_minTimestamp; }
	uint32_t getWidth() const { return m_width; }
	uint32_t getHeight() const { return m_height; }
	uint32_t getFps() const { return m_fps; }

private:
	uint8_t *m_h264Data;
	uint8_t *m_h264Cur;
	uint8_t *m_idxData;
	size_t m_h264Size;
	size_t m_idxSize;
	uint32_t m_frameIndex;
	float m_nextTimestamp;
	float m_minTimestamp;
	float m_maxTimestamp;
	uint32_t m_frameCount;
	uint32_t m_width;
	uint32_t m_height;
	uint32_t m_fps;
};

#endif
