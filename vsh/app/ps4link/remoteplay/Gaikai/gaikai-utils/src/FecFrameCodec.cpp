#include "FecFrameCodec.h"
#include "heap.h"

#include <cmath>
#include <string.h>

void FecFrameCodec::ensureBuffer(size_t size, bool preserveData)
{
	if (size > m_bufferCapacity) {
		if (m_buffer != 0) {
			if (preserveData) {
				uint8_t *newBuf = new uint8_t[size];
				memcpy(newBuf, m_buffer, m_bufferCapacity);
				delete[] m_buffer;
				m_buffer = newBuf;
			} else {
				delete[] m_buffer;
				m_buffer = new uint8_t[size];
			}
		} else {
			m_buffer = new uint8_t[size];
		}
		m_bufferCapacity = size;
	}
}

FecFrameCodec::FecFrameCodec()
	: m_packetSize(0)
	, m_dataPacketCount(0)
	, m_fecPacketCount(0)
	, m_receivedDataCount(0)
	, m_receivedFecCount(0)
	, m_sliceCount(0)
	, m_bufferCapacity(0)
	, m_buffer(0)
	, m_predecErc(0)
	, m_maxFrameNum(-1)
	, m_lastFrameNum(-1)
	, m_multiSlice(false)
{
	ensureBuffer(150000, false);
}

void FecFrameCodec::freePredecErc()
{
	if (m_predecErc != 0) {
		predec_erc_free(m_predecErc);
		m_predecErc = 0;
	}
}

FecFrameCodec::~FecFrameCodec()
{
	if (m_buffer != 0)
		delete[] m_buffer;
	freePredecErc();
}

const char *FecFrameCodec::errorToString(ErrorResult err)
{
	switch (err) {
	case Error_BadHeader:
		return "Error_BadHeader";
	case Error_None:
		return "Error_None";
	case Error_CorrectFailed:
		return "Error_CorrectFailed";
	case Error_PreDecFailed:
		return "Error_PreDecFailed";
	case Error_PreDecSuccess:
		return "Error_PreDecSuccess";
	default:
		return "Invalid/Unknown FEC ErrorResult";
	}
}

void FecFrameCodec::reset(uint32_t packetSize, uint32_t dataPacketCount, uint32_t fecPacketCount, bool multiSlice)
{
	m_packetSize = packetSize;
	m_dataPacketCount = dataPacketCount;
	if (fecPacketCount == 0)
		fecPacketCount = 1;
	m_fecPacketCount = fecPacketCount;
	m_receivedDataCount = 0;
	m_receivedFecCount = 0;
	m_sliceCount = dataPacketCount;
	m_multiSlice = multiSlice;

	ensureBuffer(packetSize * (dataPacketCount + fecPacketCount), false);

	m_packetSizes.clear();
	m_packetSizes.resize(m_dataPacketCount + m_fecPacketCount, 0);

	m_mbCounts.clear();
	m_mbCounts.resize(m_dataPacketCount + m_fecPacketCount, 0);

	if (m_multiSlice) {
		m_sliceInfos.clear();
		m_sliceInfos.resize(m_dataPacketCount + m_fecPacketCount);
	}
}

void FecFrameCodec::addPacket(const void *data, size_t size, uint32_t index, int mbCount, const FecSliceInfo *sliceInfo)
{
	if (m_packetSizes[index] != 0)
		return;

	m_packetSizes[index] = size;
	m_mbCounts[index] = mbCount;

	if (m_multiSlice && sliceInfo != 0) {
		m_sliceInfos[index] = *sliceInfo;
		m_sliceCount = sliceInfo->sliceCount;
	}

	memcpy(m_buffer + index * m_packetSize, data, size);
	if (size < m_packetSize)
		memset(m_buffer + index * m_packetSize + size, 0, m_packetSize - size);

	if (index < m_dataPacketCount + m_fecPacketCount && index < m_dataPacketCount)
		m_receivedDataCount++;
	else
		m_receivedFecCount++;
}

void FecFrameCodec::setEncodePacket(const void *data, size_t size, uint32_t index)
{
	m_packetSizes[index] = size + 2;
	uint8_t *dst = m_buffer + index * m_packetSize;
	m_fecCodec.writeBE16(dst, (uint16_t)(m_packetSize - size - 2));
	memcpy(dst + 2, data, size);
	if (size < m_packetSize)
		memset(dst + 2 + size, 0, m_packetSize - size);
}

FecFrameCodec::ErrorResult FecFrameCodec::assembleFrame(bool readLengthHeader, size_t *outSize)
{
	size_t totalSize = 0;
	for (uint32_t i = 0; i < m_dataPacketCount; ++i) {
		if (readLengthHeader) {
			m_packetSizes[i] = m_packetSize - m_fecCodec.readBE16(m_buffer + i * m_packetSize);
		}
		if (m_packetSizes[i] != 0) {
			int payloadSize = (int)m_packetSizes[i] - 2;
			if (payloadSize < 0)
				return Error_BadHeader;
			if (m_buffer + totalSize + payloadSize > m_buffer + m_bufferCapacity)
				return Error_BadHeader;
			memmove(m_buffer + totalSize, m_buffer + i * m_packetSize + 2, (size_t)payloadSize);
			totalSize += (size_t)payloadSize;
		}
	}
	*outSize = totalSize;
	return Error_None;
}

bool FecFrameCodec::collectPackets(std::vector<uint8_t *> &packets, std::vector<int> &sizes,
	std::vector<uint32_t> &missingIndices)
{
	for (uint32_t i = 0; i < m_dataPacketCount; ++i) {
		if (m_packetSizes[i] != 0) {
			sizes.push_back((int)m_packetSizes[i] - 2);
			packets.push_back(m_buffer + i * m_packetSize + 2);
		} else {
			sizes.push_back(0);
			packets.push_back(0);
			missingIndices.push_back(i);
			if (i >= m_mbCounts.size())
				m_mbCounts.push_back(0);
		}
	}
	return true;
}

bool FecFrameCodec::collectMultiSlicePackets(std::vector<uint8_t *> &packets, std::vector<int> &sizes,
	std::vector<uint32_t> &missingIndices, uint32_t sliceCount)
{
	uint32_t pktIdx = 0;
	uint32_t curSlice = 0;
	for (uint32_t slice = 0; slice < sliceCount; ++slice) {
		uint8_t *sliceStart = m_buffer + pktIdx * m_packetSize + 2;
		int sliceSize = 0;
		bool broken = true;
		if (m_packetSizes[pktIdx] != 0) {
			broken = (m_sliceInfos[pktIdx].isStart == 0);
			curSlice = m_sliceInfos[pktIdx].sliceIndex;
		}
		bool complete = false;
		if (curSlice == slice) {
			while (pktIdx < m_dataPacketCount) {
				if (!broken) {
					if (sliceSize != 0) {
						memmove(sliceStart + sliceSize, m_buffer + pktIdx * m_packetSize + 2, m_packetSizes[pktIdx] - 2);
					}
					sliceSize += (int)m_packetSizes[pktIdx] - 2;
					m_mbCounts[curSlice] = m_mbCounts[pktIdx];
					if (m_sliceInfos[pktIdx].isEnd != 0)
						complete = true;
				}
				pktIdx++;
				if (pktIdx < m_dataPacketCount) {
					while (m_packetSizes[pktIdx] == 0) {
						pktIdx++;
						broken = true;
						if (pktIdx >= m_dataPacketCount)
							break;
					}
					if (pktIdx < m_dataPacketCount)
						curSlice = m_sliceInfos[pktIdx].sliceIndex;
				}
				if (curSlice != slice)
					break;
			}
		}

		if (complete) {
			sizes.push_back(sliceSize);
			packets.push_back(sliceStart);
		} else {
			sizes.push_back(0);
			packets.push_back(0);
			missingIndices.push_back(slice);
			if (slice >= m_mbCounts.size())
				m_mbCounts.push_back(0);
		}
	}
	return true;
}

FecFrameCodec::ErrorResult FecFrameCodec::decodeFec()
{
	std::vector<uint8_t *> dataPtrs;
	std::vector<uint8_t *> codingPtrs;
	std::vector<int> erasures;

	ErrorResult res = Error_CorrectFailed;
	for (uint32_t i = 0; i < m_dataPacketCount + m_fecPacketCount; ++i) {
		if (i < m_dataPacketCount + m_fecPacketCount && i < m_dataPacketCount)
			dataPtrs.push_back(m_buffer + i * m_packetSize);
		if (i < m_dataPacketCount + m_fecPacketCount && i >= m_dataPacketCount)
			codingPtrs.push_back(m_buffer + i * m_packetSize);
		if (m_packetSizes[i] == 0)
			erasures.push_back((int)i);
	}
	erasures.push_back(-1);

	if (m_fecCodec.init((int)m_dataPacketCount, (int)m_packetSize, (int)m_fecPacketCount)) {
		if (m_fecCodec.decode(&dataPtrs[0], &codingPtrs[0], &erasures[0]))
			res = Error_None;
	}
	return res;
}

FecFrameCodec::ErrorResult FecFrameCodec::decodeFrame(size_t *outSize)
{
	ErrorResult res = Error_None;
	bool fecDecoded = false;

	if (m_receivedDataCount + m_receivedFecCount >= m_dataPacketCount && m_receivedFecCount != 0) {
		res = decodeFec();
		fecDecoded = (res == Error_None);
	}

	uint32_t sliceCount = m_sliceCount;
	if (res == Error_CorrectFailed || m_receivedDataCount + m_receivedFecCount < m_dataPacketCount) {
		std::vector<uint8_t *> packets;
		std::vector<int> sizes;
		std::vector<uint32_t> missingIndices;

		packets.reserve(sliceCount);
		sizes.reserve(sliceCount);
		missingIndices.reserve(sliceCount);

		if (m_multiSlice)
			collectMultiSlicePackets(packets, sizes, missingIndices, sliceCount);
		else
			collectPackets(packets, sizes, missingIndices);

		if (m_predecErc != 0) {
			res = Error_PreDecFailed;
			for (size_t i = 0; i < missingIndices.size(); ++i)
				m_mbCounts[missingIndices[i]] = 0;

			if (missingIndices.size() == sliceCount) {
				res = Error_CorrectFailed;
			} else {
				if (predec_erc_conceal(m_predecErc, &packets[0], &sizes[0], &m_mbCounts[0], (int)sliceCount) == 0)
					res = Error_PreDecSuccess;
			}
		}

		size_t totalSize = 0;
		size_t missPos = 0;
		for (uint32_t i = 0; i < sliceCount; ++i) {
			uint32_t missIdx = (missPos != missingIndices.size()) ? missingIndices[missPos] : (uint32_t)-1;
			if (i == missIdx) {
				if (m_predecErc != 0 && sizes[i] > 0 && packets[i] != 0) {
					if (res == Error_PreDecSuccess) {
						memcpy(m_buffer + totalSize, packets[i], (size_t)sizes[i]);
						totalSize += (size_t)sizes[i];
					}
					gk_free(packets[i]);
					packets[i] = 0;
				}
				missPos++;
			} else {
				memmove(m_buffer + totalSize, packets[i], (size_t)sizes[i]);
				totalSize += (size_t)sizes[i];
			}
		}
		*outSize = totalSize;
		return res;
	}

	return assembleFrame(fecDecoded, outSize);
}

FecFrameCodec::ErrorResult FecFrameCodec::concealMissingFrames(size_t *inOutSize, int frameIndex,
	std::vector<uint32_t> &outFrameIndices, std::vector<size_t> &outFrameSizes)
{
	ErrorResult res = Error_None;
	if (m_predecErc == 0)
		return Error_None;

	int nalUnitType = 0;
	int frameNum = predec_erc_get_frame_num(m_predecErc, m_buffer, &nalUnitType);
	if (frameNum < 0)
		return Error_PreDecFailed;

	if (nalUnitType == 5)
		m_lastFrameNum = -1;

	if (frameNum != -1 && m_lastFrameNum != -1 && frameNum != m_lastFrameNum) {
		int expected = m_lastFrameNum + 1;
		if (expected >= m_maxFrameNum)
			expected = 0;

		if (frameNum != expected) {
			std::vector<int> missingFrameNums;
			if (frameNum > expected) {
				outFrameIndices.clear();
				int idx = frameIndex - (frameNum - expected);
				for (int f = expected; f < frameNum; ++f) {
					missingFrameNums.push_back(f);
					outFrameIndices.push_back((uint32_t)idx++);
				}
			} else if (frameNum < expected) {
				outFrameIndices.clear();
				int idx = frameIndex - (m_maxFrameNum - expected) - frameNum;
				for (int f = expected; f < m_maxFrameNum; ++f) {
					missingFrameNums.push_back(f);
					outFrameIndices.push_back((uint32_t)idx++);
				}
				for (int f = 0; f < frameNum; ++f) {
					missingFrameNums.push_back(f);
					outFrameIndices.push_back((uint32_t)idx++);
				}
			}

			std::vector<uint8_t *> concealedFrames;
			if (!missingFrameNums.empty())
				outFrameSizes.clear();

			size_t totalConcealedSize = 0;
			for (size_t i = 0; i < missingFrameNums.size(); ++i) {
				uint8_t *pkt = 0;
				int pktSize = 0;
				int mbCount = 0;
				if (predec_erc_conceal_frame(m_predecErc, missingFrameNums[i], &pkt, &pktSize, &mbCount, 0) < 0) {
					outFrameIndices.clear();
					outFrameSizes.clear();
					for (size_t j = 0; j < concealedFrames.size(); ++j) {
						if (concealedFrames[j] != 0) {
							gk_free(concealedFrames[j]);
							concealedFrames[j] = 0;
							outFrameSizes[j] = 0;
						}
					}
					concealedFrames.clear();
					outFrameSizes.clear();
					return Error_PreDecFailed;
				}
				outFrameSizes.push_back((size_t)pktSize);
				concealedFrames.push_back(pkt);
				totalConcealedSize += (size_t)pktSize;
				res = Error_PreDecSuccess;
			}

			if (totalConcealedSize != 0) {
				ensureBuffer(*inOutSize + totalConcealedSize, true);
				memmove(m_buffer + totalConcealedSize, m_buffer, *inOutSize);
				size_t offset = 0;
				for (size_t i = 0; i < concealedFrames.size(); ++i) {
					memcpy(m_buffer + offset, concealedFrames[i], outFrameSizes[i]);
					gk_free(concealedFrames[i]);
					offset += outFrameSizes[i];
				}
				outFrameSizes.push_back(*inOutSize);
				outFrameIndices.push_back((uint32_t)frameIndex);
				*inOutSize += totalConcealedSize;
			}
		}
	}

	m_lastFrameNum = frameNum;
	return res;
}

bool FecFrameCodec::encodeFrame()
{
	std::vector<uint8_t *> dataPtrs;
	std::vector<uint8_t *> codingPtrs;

	for (uint32_t i = 0; i < m_dataPacketCount + m_fecPacketCount; ++i) {
		if (i < m_dataPacketCount + m_fecPacketCount && i < m_dataPacketCount)
			dataPtrs.push_back(m_buffer + i * m_packetSize);
		if (i < m_dataPacketCount + m_fecPacketCount && i >= m_dataPacketCount) {
			m_packetSizes[i] = m_packetSize;
			codingPtrs.push_back(m_buffer + i * m_packetSize);
		}
	}

	if (!m_fecCodec.init((int)m_dataPacketCount, (int)m_packetSize, (int)m_fecPacketCount))
		return false;
	if (!m_fecCodec.encode(&dataPtrs[0], &codingPtrs[0]))
		return false;
	return true;
}

size_t FecFrameCodec::getBufferCapacity() const
{
	return m_bufferCapacity;
}

size_t FecFrameCodec::align4Pad(size_t size)
{
	size_t rem = size & 3;
	return rem ? (4 - rem) : 0;
}

bool FecFrameCodec::initPredecErc(uint8_t *spsPpsData, int dataSize)
{
	if (m_predecErc != 0)
		return true;

	for (int i = 4; i < dataSize - 3; ++i) {
		if (spsPpsData[i] == 0 && spsPpsData[i + 1] == 0 && spsPpsData[i + 2] == 0 && spsPpsData[i + 3] == 1) {
			uint8_t *pps = spsPpsData + i;
			if (pps != 0) {
				m_predecErc = predec_erc_init(spsPpsData, pps);
				if (m_predecErc != 0) {
					m_maxFrameNum = predec_erc_get_log2_max_frame_num(m_predecErc);
					if (m_maxFrameNum > 0)
						m_maxFrameNum = (int)std::pow(2.0f, m_maxFrameNum);
					return true;
				}
			}
			return false;
		}
	}
	return false;
}

bool FecFrameCodec::appendConcealedFrame(size_t *inOutSize, std::vector<size_t> &frameSizes)
{
	if (m_predecErc == 0 || frameSizes.empty())
		return false;

	size_t offset = 0;
	uint8_t *lastFrame = m_buffer;
	for (std::vector<size_t>::iterator it = frameSizes.begin(); it != frameSizes.end(); ++it) {
		lastFrame = m_buffer + offset;
		offset += *it;
	}

	int nalUnitType = 0;
	int frameNum = predec_erc_get_frame_num(m_predecErc, lastFrame, &nalUnitType);
	if (frameNum + 1 < 0)
		return false;

	uint8_t *pkt = 0;
	int pktSize = 0;
	int mbCount = 0;
	if (predec_erc_conceal_frame(m_predecErc, (frameNum + 2) % m_maxFrameNum, &pkt, &pktSize, &mbCount, 1) < 0)
		return false;

	ensureBuffer(*inOutSize + (size_t)pktSize, true);
	memcpy(m_buffer + offset, pkt, (size_t)pktSize);
	gk_free(pkt);
	*inOutSize += (size_t)pktSize;
	frameSizes.push_back((size_t)pktSize);
	return true;
}

template void std::vector<int>::resize(size_t, const int &);
