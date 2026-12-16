#ifndef GAIKAI_CLIENT_OPUS_AUDIO_DECODER_H
#define GAIKAI_CLIENT_OPUS_AUDIO_DECODER_H

#include <stddef.h>
#include <stdint.h>
#include <vector>

struct OpusDecoder;

struct AudioStreamHeader {
	uint8_t channels;
	uint8_t bitsPerSample;
	uint32_t sampleRate;
	uint32_t frameSize;
	uint32_t framesPerPacket;

	AudioStreamHeader(uint8_t ch, uint8_t bps, uint32_t sr, uint32_t fs, uint32_t fpp);
	AudioStreamHeader(const uint8_t *data, size_t size);
};

class OpusAudioDecoder {
public:
	OpusAudioDecoder(const uint8_t *headerData, size_t headerSize);
	~OpusAudioDecoder();

	void destroy();
	bool reinit();

	int decode(
		const uint8_t *inData,
		int inSize,
		int inCapacity,
		int frameNo,
		uint8_t *outData,
		int outCapacity,
		std::vector<int> &outFrameNos,
		std::vector<int> &outFrameSizes);

	int getSampleRate() const { return m_sampleRate; }
	int getFrameSize() const { return m_frameSize; }
	int getChannels() const { return m_channels; }
	int getBytesPerSample() const { return m_bytesPerSample; }
	int getFramesPerPacket() const { return m_framesPerPacket; }
	int getFrameBytes() const { return m_frameBytes; }

private:
	int m_sampleRate;
	int m_frameSize;
	int m_channels;
	int m_bytesPerSample;
	int m_framesPerPacket;
	int m_frameBytes;
	OpusDecoder *m_decoder;
};

#endif
