#ifndef GAIKAI_CLIENT_FRAME_PROCESSOR_H
#define GAIKAI_CLIENT_FRAME_PROCESSOR_H

#include "ClientEventListener.h"
#include "EventMgr.h"
#include "FecFrameCodec.h"
#include "OpusAudioDecoder.h"
#include "tak-p/VideoHeader.h"
#include "tak-p/takion.pb.h"

#include <stddef.h>
#include <stdint.h>
#include <vector>

struct VideoResolutionHeader {
	uint8_t *data;
	size_t size;
	uint32_t width;
	uint32_t height;
};

class FrameProcessor {
public:
	FrameProcessor(
		bool isVideo,
		EventMgrInterface *eventMgr,
		ClientEventListener *listener,
		int streamMode,
		bool enableFakeFrame);
	virtual ~FrameProcessor();

	void resetCorruptRange();
	bool reset();
	int handleDecodeError(int err);
	int decodePayload(
		const uint8_t *inData,
		int inSize,
		int inCapacity,
		int frameNo,
		uint8_t *outData,
		int outCapacity,
		std::vector<int> &outFrameNos,
		std::vector<int> &outFrameSizes);
	int decodeFB(
		uint8_t *outData,
		int outCapacity,
		std::vector<int> &outFrameNos,
		std::vector<int> &outFrameSizes,
		int frameNo,
		bool isKeyFrame);
	int checkCodec(int codec);

	virtual int feedNalu(
		VideoPacketHeader *hdr,
		const uint8_t *payload,
		size_t payloadSize,
		uint8_t *outData,
		int outCapacity,
		uint8_t *outHeader,
		int outHeaderCapacity,
		int *outHeaderSize,
		std::vector<int> &outFrameNos,
		std::vector<int> &outFrameSizes);

	virtual OpusAudioDecoder *initAudioDecoder(const GK::takion::proto::StreamInfoPayload &info);
	virtual void setVideoHeaders(const GK::takion::proto::StreamInfoPayload &info);

	int getAudioSampleRate() const;
	int getAudioBitsPerSample() const;
	bool hasAudioDecoder() const;
	int getAudioChannels() const;
	int getAudioFrameBytes() const;

	int getCorruptStart() const { return m_corruptStart; }
	int getCorruptEnd() const { return m_corruptEnd; }

private:
	std::vector<VideoResolutionHeader> m_videoHeaders;
	bool m_isVideo;
	OpusAudioDecoder *m_audioDecoder;
	int m_codec;
	int m_lastFrameNo;
	int m_lastDecodedFrameNo;
	FecFrameCodec m_fecCodec;
	int m_corruptStart;
	int m_corruptEnd;
	int m_fecErrorFrameNo;
	int m_streamMode;
	int m_currentStreamIndex;
	bool m_enableFakeFrame;
	EventMgrInterface *m_eventMgr;
	ClientEventListener *m_listener;
	bool m_gotIdr;
};

#endif
