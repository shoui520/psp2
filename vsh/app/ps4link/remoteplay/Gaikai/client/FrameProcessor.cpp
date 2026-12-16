#include "FrameProcessor.h"

#include "GaikaiLog.h"
#include "GaikaiProfiler.h"
#include "JsonUtil.h"
#include "cJSON.h"
#include "tak-p/Quantizer.h"

#include <iostream>
#include <string.h>
#include <string>

static Quantizer s_frameQuantizer(0.0f, 0.0f, 9);
static GaikaiLog *s_fpLog = GaikaiLog::getLogger(8);

void FrameProcessor::resetCorruptRange()
{
	m_corruptStart = -1;
	m_corruptEnd = -1;
	m_fecErrorFrameNo = -1;
}

FrameProcessor::FrameProcessor(
	bool isVideo,
	EventMgrInterface *eventMgr,
	ClientEventListener *listener,
	int streamMode,
	bool enableFakeFrame)
	: m_videoHeaders()
	, m_isVideo(isVideo)
	, m_audioDecoder(0)
	, m_codec(255)
	, m_lastFrameNo(-1)
	, m_lastDecodedFrameNo(-1)
	, m_fecCodec()
	, m_corruptStart(-1)
	, m_corruptEnd(-1)
	, m_fecErrorFrameNo(-1)
	, m_streamMode(streamMode)
	, m_currentStreamIndex(-1)
	, m_enableFakeFrame(enableFakeFrame)
	, m_eventMgr(eventMgr)
	, m_listener(listener)
	, m_gotIdr(false)
{
}

FrameProcessor::~FrameProcessor()
{
	for (size_t i = 0; i < m_videoHeaders.size(); ++i) {
		delete[] m_videoHeaders[i].data;
		m_videoHeaders[i].data = 0;
	}
	m_videoHeaders.clear();
	if (m_audioDecoder != 0) {
		delete m_audioDecoder;
		m_audioDecoder = 0;
	}
}

bool FrameProcessor::reset()
{
	if (m_audioDecoder != 0 && !m_audioDecoder->reinit())
		return false;
	m_lastFrameNo = -1;
	m_lastDecodedFrameNo = -1;
	return true;
}

int FrameProcessor::handleDecodeError(int err)
{
	if (m_codec == 5 && err < 0 && reset())
		return 0;
	return err;
}

int FrameProcessor::decodePayload(
	const uint8_t *inData,
	int inSize,
	int inCapacity,
	int frameNo,
	uint8_t *outData,
	int outCapacity,
	std::vector<int> &outFrameNos,
	std::vector<int> &outFrameSizes)
{
	if (m_isVideo) {
		if (inSize > outCapacity)
			return -inSize;
		memcpy(outData, inData, static_cast<size_t>(inSize));
		return inSize;
	}
	if (m_audioDecoder == 0)
		return 0;
	int res = m_audioDecoder->decode(inData, inSize, inCapacity, frameNo, outData, outCapacity, outFrameNos, outFrameSizes);
	return handleDecodeError(res);
}

int FrameProcessor::decodeFB(
	uint8_t *outData,
	int outCapacity,
	std::vector<int> &outFrameNos,
	std::vector<int> &outFrameSizes,
	int frameNo,
	bool isKeyFrame)
{
	size_t decodedSize = 0;
	FecFrameCodec::ErrorResult err;
	{
		GaikaiProfilerScope scope(
			GaikaiProfiler::getInstance(),
			isKeyFrame ? GaikaiProfiler::Category_VideoFecCorrection : GaikaiProfiler::Category_AudioFecCorrection,
			frameNo);
		err = m_fecCodec.decodeFrame(&decodedSize);
		if (err == FecFrameCodec::Error_None || err == FecFrameCodec::Error_PreDecSuccess) {
			outFrameSizes.push_back(static_cast<int>(decodedSize));
			outFrameNos.push_back(frameNo);
		}
	}

	uint32_t received = m_fecCodec.m_receivedDataCount + m_fecCodec.m_receivedFecCount;
	uint32_t expected = m_fecCodec.m_dataPacketCount;
	if (received < expected || err != FecFrameCodec::Error_None) {
		m_fecErrorFrameNo = frameNo;
		s_fpLog->debug(
			" %s : Fec error was %s and %s able to correct. frameno=%d, cfReceived=%d, cfExpected=%d",
			"decodeFB",
			FecFrameCodec::errorToString(err),
			received >= expected ? "was " : "was not",
			frameNo,
			static_cast<int>(received),
			static_cast<int>(expected + m_fecCodec.m_fecPacketCount));
		if (err == FecFrameCodec::Error_None || err == FecFrameCodec::Error_PreDecSuccess) {
			GaikaiProfilerScope scope(
				GaikaiProfiler::getInstance(),
				isKeyFrame ? GaikaiProfiler::Category_VideoConcealedFrames : GaikaiProfiler::Category_AudioConcealedFrames,
				frameNo);
			std::vector<uint32_t> frameIdxVec;
			std::vector<size_t> frameSzVec;
			err = m_fecCodec.concealMissingFrames(&decodedSize, frameNo, frameIdxVec, frameSzVec);
			if (err == FecFrameCodec::Error_PreDecSuccess) {
				for (size_t i = 0; i < outFrameNos.size(); ++i) {
					if (outFrameNos[i] != frameNo && GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
						GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoFrameLifetime, outFrameNos[i]);
				}
			}
		}
	}

	m_lastDecodedFrameNo = frameNo;
	if (err != FecFrameCodec::Error_None && err != FecFrameCodec::Error_PreDecSuccess) {
		s_fpLog->debug(
			" %s : Fec error was %s and unable to error conceal frames. frameno=%d, cfReceived=%d, cfExpected=%d",
			"decodeFB",
			FecFrameCodec::errorToString(err),
			frameNo,
			static_cast<int>(m_fecCodec.m_receivedDataCount + m_fecCodec.m_receivedFecCount),
			static_cast<int>(m_fecCodec.m_dataPacketCount + m_fecCodec.m_fecPacketCount));
		return 0;
	}

	if (m_isVideo && m_enableFakeFrame) {
		std::vector<size_t> fakeSizes;
		if (m_fecCodec.appendConcealedFrame(&decodedSize, fakeSizes)) {
			int fakeFrameNo = -frameNo;
			outFrameNos.push_back(fakeFrameNo);
			if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
				GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoFrameLifetime, fakeFrameNo);
		} else {
			s_fpLog->warn("creating fake frame failed");
		}
	}

	if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0) {
		GaikaiProfiler::getInstance()->markEvent(
			isKeyFrame ? GaikaiProfiler::Category_VideoFrameNalusComplete : GaikaiProfiler::Category_AudioFrameNalusComplete,
			frameNo);
	}

	int result = decodePayload(
		m_fecCodec.m_buffer,
		static_cast<int>(decodedSize),
		static_cast<int>(m_fecCodec.getBufferCapacity()),
		frameNo,
		outData,
		outCapacity,
		outFrameNos,
		outFrameSizes);
	if (result < 0)
		s_fpLog->warn("decoder failed!!!");

	if (isKeyFrame && !m_gotIdr) {
		int nalOff = (outData[2] == 0) ? 4 : 3;
		if ((outData[nalOff] & 0x1F) == 5) {
			m_gotIdr = true;
		} else {
			result = 0;
			outFrameNos.clear();
			outFrameSizes.clear();
		}
	}
	return result;
}

int FrameProcessor::checkCodec(int codec)
{
	if (codec == 255)
		return -1;
	if (m_codec != codec) {
		m_codec = codec;
		reset();
	}
	return 1;
}

int FrameProcessor::feedNalu(
	VideoPacketHeader *hdr,
	const uint8_t *payload,
	size_t payloadSize,
	uint8_t *outData,
	int outCapacity,
	uint8_t *outHeader,
	int outHeaderCapacity,
	int *outHeaderSize,
	std::vector<int> &outFrameNos,
	std::vector<int> &outFrameSizes)
{
	static int s_minFrame = 0;
	static int s_maxFrame = 0xFFFF;
	static int s_rolloverHigh = static_cast<int>(static_cast<double>(s_maxFrame) * 0.75);
	static int s_rolloverLow = static_cast<int>(static_cast<double>(s_maxFrame) * 0.25);

	resetCorruptRange();

	if (checkCodec(hdr->getFlags()) < 0) {
		s_fpLog->warn("%s : checkCodec failed!", "feedNalu");
		return 0;
	}

	int frameNo = static_cast<int>(hdr->getFrameIndex());
	FecSliceInfo sliceInfo;
	const FecSliceInfo *slicePtr = 0;
	if (hdr->isExtended()) {
		sliceInfo.sliceIndex = hdr->getSliceUnitIndex();
		sliceInfo.sliceCount = hdr->getSliceTotalUnits();
		sliceInfo.isStart = hdr->isFirstUnit() ? 1 : 0;
		sliceInfo.isEnd = hdr->isLastUnit() ? 1 : 0;
		slicePtr = &sliceInfo;
	}

	size_t packetSize = payloadSize;
	uint16_t unitIndex = hdr->getUnitIndex();
	uint16_t dataUnits = static_cast<uint16_t>(hdr->getTotalUnits() - hdr->getFecUnitCount());
	if (unitIndex < dataUnits)
		packetSize = payloadSize + m_fecCodec.m_fecCodec.readBE16(payload);

	bool rolledOver = false;
	if (m_lastFrameNo > s_rolloverHigh && frameNo < s_rolloverLow) {
		s_fpLog->warn("rolling over lastFrameNo:%d, currentFrameNo:%d lastDecoded:%d",
			m_lastFrameNo, frameNo, m_lastDecodedFrameNo);
		rolledOver = true;
	} else if (frameNo < m_lastFrameNo) {
		return 0;
	}

	if (frameNo == m_lastFrameNo && m_fecCodec.m_packetSizes[hdr->getUnitIndex()] > 0) {
		s_fpLog->debug("Duplicate nalu received, ignoring");
		return 0;
	}

	if (m_codec == 3) {
		int streamIdx = static_cast<int>(hdr->getCodec());
		if (streamIdx != m_currentStreamIndex) {
			if (static_cast<size_t>(streamIdx) >= m_videoHeaders.size()) {
				s_fpLog->warn("Invalid adaptive stream index: %d (max: %zd)",
					streamIdx, m_videoHeaders.size() - 1);
				return 0;
			}
			int prevIdx = m_currentStreamIndex;
			m_currentStreamIndex = streamIdx;
			if (streamIdx >= 0) {
				s_fpLog->info("Changing to resolution %d (%dx%d)",
					streamIdx,
					m_videoHeaders[streamIdx].width,
					m_videoHeaders[streamIdx].height);
				if (m_eventMgr != 0) {
					cJSON *obj = cJSON_CreateObject();
					cJSON_AddItemToObject(obj, "width", cJSON_CreateNumber(m_videoHeaders[streamIdx].width));
					cJSON_AddItemToObject(obj, "height", cJSON_CreateNumber(m_videoHeaders[streamIdx].height));
					std::string jsonStr = cJSON_ToString(obj, false);
					m_eventMgr->sendEvent(0x00160032u, obj, "");
					if (m_listener != 0)
						m_listener->onEvent(0x00160032u, jsonStr);
				}
			}
			if (prevIdx >= 0 && m_streamMode != 2) {
				int hdrSz = static_cast<int>(m_videoHeaders[m_currentStreamIndex].size);
				if (hdrSz > outHeaderCapacity) {
					s_fpLog->warn("Output header buffer size too small (%d < %d)", outHeaderCapacity, hdrSz);
					return 0;
				}
				*outHeaderSize = hdrSz;
				s_fpLog->info("Output header size %d, used %d", outHeaderCapacity, hdrSz);
				memcpy(outHeader, m_videoHeaders[m_currentStreamIndex].data, static_cast<size_t>(hdrSz));
				m_fecCodec.freePredecErc();
				if (!m_fecCodec.initPredecErc(m_videoHeaders[m_currentStreamIndex].data, hdrSz))
					s_fpLog->warn("Predec init failed");
			}
		}
	}

	int result = 0;
	if (frameNo != m_lastDecodedFrameNo && frameNo == m_lastFrameNo) {
		m_fecCodec.addPacket(payload, payloadSize, hdr->getUnitIndex(), hdr->getKeyFrameId(), slicePtr);
	}

	bool emittedPrevious = false;
	if (frameNo > m_lastFrameNo || rolledOver) {
		if (m_lastDecodedFrameNo != m_lastFrameNo) {
			result = decodeFB(outData, outCapacity, outFrameNos, outFrameSizes, m_lastFrameNo, hdr->isKeyFrame());
			if (result > 0)
				emittedPrevious = true;
		}
		m_fecCodec.reset(
			static_cast<uint32_t>(packetSize),
			static_cast<uint32_t>(hdr->getTotalUnits() - hdr->getFecUnitCount()),
			static_cast<uint32_t>(hdr->getFecUnitCount()),
			hdr->isExtended());
		m_fecCodec.addPacket(payload, payloadSize, hdr->getUnitIndex(), hdr->getKeyFrameId(), slicePtr);

		if (hdr->isKeyFrame()) {
			if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
				GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoTimeBetweenFrames, -1);
			if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
				GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoFrameLifetime, frameNo);
			if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
				GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoFrameNalusComplete, frameNo);
		} else {
			if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
				GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_AudioTimeBetweenFrames, -1);
			if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
				GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_AudioFrameLifetime, frameNo);
			if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
				GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_AudioFrameNalusComplete, frameNo);
		}
	}

	if (frameNo != m_lastDecodedFrameNo) {
		uint32_t totalRecvd = m_fecCodec.m_receivedDataCount + m_fecCodec.m_receivedFecCount;
		if (totalRecvd >= m_fecCodec.m_dataPacketCount) {
			if (emittedPrevious) {
				int prevBytes = 0;
				for (size_t i = 0; i < outFrameNos.size(); ++i)
					prevBytes += outFrameSizes[i];
				result = decodeFB(outData + prevBytes, outCapacity, outFrameNos, outFrameSizes, frameNo, hdr->isKeyFrame()) + prevBytes;
			} else {
				result = decodeFB(outData, outCapacity, outFrameNos, outFrameSizes, frameNo, hdr->isKeyFrame());
			}
		}
	}

	if ((frameNo > m_lastFrameNo + 1 && m_lastFrameNo >= 0) ||
		m_fecErrorFrameNo != -1 ||
		(rolledOver && (m_lastFrameNo != s_maxFrame || frameNo != s_minFrame)) ||
		(m_lastFrameNo == -1 && frameNo > 1)) {
		if (m_lastFrameNo == -1)
			m_corruptStart = 1;
		else if (m_fecErrorFrameNo == m_lastFrameNo)
			m_corruptStart = m_lastFrameNo;
		else
			m_corruptStart = m_lastFrameNo + 1;
		m_corruptStart %= (s_maxFrame + 1);

		if (m_lastFrameNo == frameNo)
			m_corruptEnd = frameNo;
		else
			m_corruptEnd = (frameNo == 0) ? s_maxFrame : (frameNo - 1);

		s_fpLog->warn("Missing/Corrupt frame detected! cfStart:%d cfEnd:%d", m_corruptStart, m_corruptEnd);
	}

	m_lastFrameNo = frameNo;
	return result;
}

int FrameProcessor::getAudioSampleRate() const
{
	return m_audioDecoder != 0 ? m_audioDecoder->getSampleRate() : 0;
}

int FrameProcessor::getAudioBitsPerSample() const
{
	return m_audioDecoder != 0 ? (8 * m_audioDecoder->getBytesPerSample()) : 0;
}

bool FrameProcessor::hasAudioDecoder() const
{
	return m_audioDecoder != 0;
}

int FrameProcessor::getAudioChannels() const
{
	return m_audioDecoder != 0 ? m_audioDecoder->getChannels() : 0;
}

int FrameProcessor::getAudioFrameBytes() const
{
	return m_audioDecoder != 0 ? (m_audioDecoder->getFramesPerPacket() * m_audioDecoder->getFrameBytes()) : 0;
}

OpusAudioDecoder *FrameProcessor::initAudioDecoder(const GK::takion::proto::StreamInfoPayload &info)
{
	if (m_audioDecoder == 0) {
		const std::string &hdr = info.audioheader();
		m_audioDecoder = new OpusAudioDecoder(
			reinterpret_cast<const uint8_t *>(hdr.data()), hdr.size());
	}
	return m_audioDecoder;
}

void FrameProcessor::setVideoHeaders(const GK::takion::proto::StreamInfoPayload &info)
{
	if (!m_videoHeaders.empty())
		return;
	int count = info.resolution_size();
	m_videoHeaders.reserve(static_cast<size_t>(count));
	for (int i = 0; i < count; ++i) {
		const GK::takion::proto::ResolutionPayload &res = info.resolution(i);
		VideoResolutionHeader item;
		item.width = res.width();
		item.height = res.height();
		item.size = res.videoheader().size();
		item.data = new uint8_t[item.size];
		memcpy(item.data, res.videoheader().data(), item.size);
		m_videoHeaders.push_back(item);
	}
}
