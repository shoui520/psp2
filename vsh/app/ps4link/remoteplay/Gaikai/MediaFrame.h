#ifndef GAIKAI_MEDIA_FRAME_H
#define GAIKAI_MEDIA_FRAME_H

#include "BufferedFileWriter.h"
#include "GaikaiTimer.h"

#include <stddef.h>
#include <stdint.h>
#include <string>

class MediaAllocator {
public:
	virtual ~MediaAllocator() {}
	virtual void alloc(void **outPtr, size_t size) = 0;
	virtual void free(void *ptr) = 0;
};

class MediaFrame {
public:
	MediaFrame(const void *data, size_t size, int frameId, double timestamp,
		bool isConfig, int width, int height, bool isVideo);
	MediaFrame(const MediaFrame &other);
	~MediaFrame();

	void downsampleAudio(const MediaFrame &other);

	void *getData() const { return m_data; }
	size_t getSize() const { return m_size; }
	int getFrameId() const { return m_frameId; }
	bool isConfig() const { return m_isConfig; }

	static void *allocBuffer(size_t size);
	static void *allocAlignedBuffer(size_t alignment, size_t size);
	static void freeBuffer(void *ptr);
	static void freeAlignedBuffer(void *ptr);
	static void setAllocators(MediaAllocator *audioAlloc, MediaAllocator *videoAlloc);

	bool m_isConfig;
	void *m_data;
	size_t m_size;
	int m_frameId;
	double m_timestamp;
	int m_width;
	int m_height;
	int64_t m_reserved;
	bool m_isVideo;
};

class AudioFileWriter {
public:
	AudioFileWriter(GaikaiStopwatch *stopwatch, const char *pcmPath, const char *hdrPath);
	~AudioFileWriter();

	void writeFrame(const void *data, size_t size);
	void open(uint32_t sampleRate, uint32_t frameSize, uint32_t channels, bool isFloat, uint32_t fps);

private:
	BufferedFileWriter *m_pcmWriter;
	BufferedFileWriter *m_hdrWriter;
	bool m_headerWritten;
	uint32_t m_sampleRate;
	uint32_t m_frameSize;
	uint32_t m_channels;
	bool m_isFloat;
	uint32_t m_fps;
	std::string m_pcmPath;
	std::string m_hdrPath;
	GaikaiStopwatch *m_stopwatch;
};

class AudioFileReader {
public:
	AudioFileReader(const char *pcmPath, const char *hdrPath);
	~AudioFileReader();

	bool readFrame(void **outData, uint32_t *outSize);
	void rewind();

	uint32_t getFrameIndex() const { return m_frameIndex; }
	float getNextTimestamp() const { return m_nextTimestamp; }
	uint32_t getSampleRate() const { return m_sampleRate; }
	uint32_t getFrameSize() const { return m_frameSize; }
	uint32_t getChannels() const { return m_channels; }
	bool isFloat() const { return m_isFloat; }

private:
	uint8_t *m_pcmData;
	uint8_t *m_pcmCur;
	size_t m_pcmSize;
	uint8_t *m_hdrData;
	uint8_t *m_hdrCur;
	size_t m_hdrSize;
	uint32_t m_frameIndex;
	float m_nextTimestamp;
	float m_minTimestamp;
	float m_maxTimestamp;
	uint32_t m_frameCount;
	uint32_t m_frameBytes;
	uint32_t m_sampleRate;
	uint32_t m_frameSize;
	uint32_t m_channels;
	bool m_isFloat;
	uint32_t m_fps;
};

#endif
