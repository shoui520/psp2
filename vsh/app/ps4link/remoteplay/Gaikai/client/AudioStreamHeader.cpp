#include "OpusAudioDecoder.h"
#include "ByteOrder.h"

AudioStreamHeader::AudioStreamHeader(uint8_t ch, uint8_t bps, uint32_t sr, uint32_t fs, uint32_t fpp)
	: channels(ch)
	, bitsPerSample(bps)
	, sampleRate(sr)
	, frameSize(fs)
	, framesPerPacket(fpp)
{
}

AudioStreamHeader::AudioStreamHeader(const uint8_t *data, size_t size)
	: channels(0)
	, bitsPerSample(0)
	, sampleRate(0)
	, frameSize(0)
	, framesPerPacket(0)
{
	if (size >= 14) {
		channels = data[0];
		bitsPerSample = data[1];
		sampleRate = gk_readBE32(data + 2);
		frameSize = gk_readBE32(data + 6);
		framesPerPacket = gk_readBE32(data + 10);
	}
}

size_t gk_serializeAudioStreamHeader(const AudioStreamHeader &hdr, uint8_t *out, size_t maxSize)
{
	if (maxSize < 14)
		return 0;
	out[0] = hdr.channels;
	out[1] = hdr.bitsPerSample;
	gk_writeBE32(out + 2, hdr.sampleRate);
	gk_writeBE32(out + 6, hdr.frameSize);
	gk_writeBE32(out + 10, hdr.framesPerPacket);
	return 14;
}

size_t gk_audioStreamHeaderSize()
{
	return 14;
}
