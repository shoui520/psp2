#include "OpusAudioDecoder.h"

#include "GaikaiLog.h"
#include "GaikaiProfiler.h"
#include "opus.h"

static GaikaiLog *s_opusLog = GaikaiLog::getLogger(8);

void OpusAudioDecoder::destroy()
{
	if (m_decoder != 0) {
		opus_decoder_destroy(m_decoder);
		m_decoder = 0;
	}
}

bool OpusAudioDecoder::reinit()
{
	destroy();
	int err = 0;
	m_decoder = opus_decoder_create(m_sampleRate, m_channels, &err);
	if (m_decoder != 0 && err == 0)
		return true;

	s_opusLog->error("opus_decoder_create failed, nrchannels %d, errorstr: %s",
		m_channels, opus_strerror(err));
	destroy();
	return false;
}

OpusAudioDecoder::OpusAudioDecoder(const uint8_t *headerData, size_t headerSize)
	: m_sampleRate(0)
	, m_frameSize(0)
	, m_channels(0)
	, m_bytesPerSample(0)
	, m_framesPerPacket(0)
	, m_frameBytes(0)
	, m_decoder(0)
{
	AudioStreamHeader hdr(headerData, headerSize);
	m_sampleRate = static_cast<int>(hdr.sampleRate);
	m_frameSize = static_cast<int>(hdr.frameSize);
	m_channels = static_cast<int>(hdr.channels);
	m_bytesPerSample = static_cast<int>(hdr.bitsPerSample >> 3);
	m_framesPerPacket = static_cast<int>(hdr.framesPerPacket);
	m_frameBytes = m_frameSize * m_channels * m_bytesPerSample;
	reinit();
}

OpusAudioDecoder::~OpusAudioDecoder()
{
	destroy();
}

int OpusAudioDecoder::decode(
	const uint8_t *inData,
	int inSize,
	int /*inCapacity*/,
	int frameNo,
	uint8_t *outData,
	int outCapacity,
	std::vector<int> &outFrameNos,
	std::vector<int> &outFrameSizes)
{
	GaikaiProfilerScope scope(GaikaiProfiler::getInstance(), GaikaiProfiler::Category_AudioDecode, frameNo);

	outFrameNos.clear();
	outFrameSizes.clear();

	if (m_decoder == 0) {
		s_opusLog->error("DECODER FAILED TO INITIALIZE");
		return -1;
	}

	int totalOut = m_framesPerPacket * m_frameBytes;
	if (totalOut > outCapacity) {
		s_opusLog->error("output buffer is too small, required: %d bytes, provided: %d", totalOut, outCapacity);
		return -1;
	}

	int pktSize = inSize / m_framesPerPacket;
	for (int i = 0; i < m_framesPerPacket; ++i) {
		int res = opus_decode(
			m_decoder,
			inData + i * pktSize,
			pktSize,
			reinterpret_cast<opus_int16 *>(outData + i * m_frameBytes),
			m_frameSize,
			0);
		if (res < 0) {
			s_opusLog->error("opus_decode failed, packetsize %d, errorstr: %s", inSize, opus_strerror(res));
			return -1;
		}
	}

	outFrameNos.push_back(frameNo);
	outFrameSizes.push_back(m_framesPerPacket * m_frameBytes);
	return m_framesPerPacket * m_frameBytes;
}
